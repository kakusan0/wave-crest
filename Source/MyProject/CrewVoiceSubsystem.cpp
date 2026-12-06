#include "CrewVoiceSubsystem.h"
#include "CrewMath.h"
#include "CrewPaths.h"
#include "AudioCaptureCore.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/FileHelper.h"
#include "HAL/FileManager.h"
#include "CrewAISubsystem.h"

namespace
{
	constexpr int32 SttRate = 16000;

	void PutU32(TArray<uint8>& B, uint32 V) { for (int32 I = 0; I < 4; ++I) { B.Add(uint8(V >> (8 * I))); } }
	void PutU16(TArray<uint8>& B, uint16 V) { B.Add(uint8(V)); B.Add(uint8(V >> 8)); }
	uint32 GetU32(const uint8* P) { return uint32(P[0]) | (uint32(P[1]) << 8) | (uint32(P[2]) << 16) | (uint32(P[3]) << 24); }
	uint16 GetU16(const uint8* P) { return uint16(P[0] | (P[1] << 8)); }

	/** 16 kHz mono floats -> a 16-bit PCM WAV file */
	TArray<uint8> MakeWav(const TArray<float>& Mono)
	{
		TArray<uint8> B;
		const uint32 DataBytes = uint32(Mono.Num()) * 2;
		B.Append((const uint8*)"RIFF", 4); PutU32(B, 36 + DataBytes); B.Append((const uint8*)"WAVE", 4);
		B.Append((const uint8*)"fmt ", 4); PutU32(B, 16); PutU16(B, 1); PutU16(B, 1); PutU32(B, SttRate); PutU32(B, SttRate * 2); PutU16(B, 2); PutU16(B, 16);
		B.Append((const uint8*)"data", 4); PutU32(B, DataBytes);
		for (float S : Mono)
		{
			PutU16(B, uint16(int16(FMath::Clamp(S, -1.f, 1.f) * 32767.f)));
		}
		return B;
	}

	/** finds the format and the PCM data of a WAV file */
	bool ParseWav(const TArray<uint8>& Bytes, int32& Rate, int32& Channels, int32& Bits, int32& DataOffset, int32& DataBytes)
	{
		if (Bytes.Num() < 44 || FMemory::Memcmp(Bytes.GetData(), "RIFF", 4) != 0 || FMemory::Memcmp(Bytes.GetData() + 8, "WAVE", 4) != 0)
		{
			return false;
		}
		Rate = Channels = Bits = DataOffset = DataBytes = 0;
		for (int32 P = 12; P + 8 <= Bytes.Num();)
		{
			const uint8* C = Bytes.GetData() + P;
			const int32 Size = int32(GetU32(C + 4));
			if (FMemory::Memcmp(C, "fmt ", 4) == 0 && P + 8 + 16 <= Bytes.Num())
			{
				Channels = GetU16(C + 10);
				Rate = int32(GetU32(C + 12));
				Bits = GetU16(C + 22);
			}
			else if (FMemory::Memcmp(C, "data", 4) == 0)
			{
				DataOffset = P + 8;
				DataBytes = FMath::Min(Size, Bytes.Num() - DataOffset);
				break;
			}
			P += 8 + Size + (Size & 1);
		}
		return Rate > 0 && Channels > 0 && Bits == 16 && DataBytes > 0;
	}

	/** box-filtered resampling to 16 kHz (speech only needs up to 8 kHz) */
	TArray<float> To16k(const TArray<float>& In, int32 Rate)
	{
		if (Rate == SttRate)
		{
			return In;
		}
		const double Ratio = double(Rate) / SttRate;
		TArray<float> Out;
		Out.Reserve(int32(In.Num() / Ratio) + 1);
		for (double Pos = 0.0; Pos + Ratio <= In.Num(); Pos += Ratio)
		{
			const int32 A = int32(Pos), B = FMath::Max(A + 1, int32(Pos + Ratio));
			float Sum = 0.f;
			for (int32 I = A; I < B; ++I) { Sum += In[I]; }
			Out.Add(Sum / float(B - A));
		}
		return Out;
	}

	bool IsLiteralChar(TCHAR C)
	{
		// kept as written: numbers, S3, punctuation (only Japanese runs are read and fixed)
		if (C < 128)
		{
			return true;
		}
		// を too: the engine reads it オ, and を追い would read like 方位
		static const TCHAR* Lit = TEXT("０１２３４５６７８９ＳｓＡＢＣＤ〇一二三四五六七八九十百、。，．・「」！？　（）を");
		return FCString::Strchr(Lit, C) != nullptr;
	}

	FString JsonText(const TSharedRef<FJsonObject>& O)
	{
		FString S;
		FJsonSerializer::Serialize(O, TJsonWriterFactory<TCHAR, TCondensedJsonPrintPolicy<TCHAR>>::Create(&S));
		return S;
	}
}

UCrewVoiceSubsystem* UCrewVoiceSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UCrewVoiceSubsystem>() : nullptr;
}

void UCrewVoiceSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const TCHAR* Sec = TEXT("CrewVoice");
	GConfig->GetString(Sec, TEXT("WhisperServer"), WhisperExe, GGameIni);
	GConfig->GetString(Sec, TEXT("WhisperModel"), WhisperModel, GGameIni);
	GConfig->GetInt(Sec, TEXT("WhisperPort"), WhisperPort, GGameIni);
	GConfig->GetString(Sec, TEXT("AivisEngine"), AivisExe, GGameIni);
	GConfig->GetInt(Sec, TEXT("AivisPort"), AivisPort, GGameIni);
	GConfig->GetString(Sec, TEXT("Prompt"), Prompt, GGameIni);
	GConfig->GetFloat(Sec, TEXT("Volume"), Volume, GGameIni);
	TArray<FString> VoiceLines;
	GConfig->GetArray(Sec, TEXT("Voice"), VoiceLines, GGameIni);
	GConfig->GetString(Sec, TEXT("VoiceModels"), VoiceModelsDir, GGameIni);
	// installer I-b: {CrewAI} / {Game} in the paths (CrewPaths.h)
	WhisperExe = CrewPaths::Expand(WhisperExe);
	WhisperModel = CrewPaths::Expand(WhisperModel);
	AivisExe = CrewPaths::Expand(AivisExe);
	VoiceModelsDir = CrewPaths::Expand(VoiceModelsDir);
	for (const FString& L : VoiceLines)
	{
		// <role>:<voice name>:<pitch>:<speed>
		TArray<FString> P;
		L.ParseIntoArray(P, TEXT(":"), false);
		if (P.Num() >= 2)
		{
			FRoleVoice V;
			V.Name = P[1].TrimStartAndEnd();
			V.Pitch = P.Num() > 2 ? FCString::Atof(*P[2]) : 0.f;
			V.Speed = P.Num() > 3 ? FCString::Atof(*P[3]) : 1.f;
			Roles.Add(P[0].TrimStartAndEnd(), V);
		}
	}
	FString Arg;
	if (FParse::Value(FCommandLine::Get(), TEXT("-CrewVoice="), Arg) && Arg.Equals(TEXT("off"), ESearchCase::IgnoreCase))
	{
		bEnabled = false;
	}
	WhisperUrl = FString::Printf(TEXT("http://127.0.0.1:%d"), WhisperPort);
	AivisUrl = FString::Printf(TEXT("http://127.0.0.1:%d"), AivisPort);
}

void UCrewVoiceSubsystem::Deinitialize()
{
	CloseMic();
	for (FTSTicker::FDelegateHandle* H : { &HealthTick, &MicTick, &SpeakTick })
	{
		if (H->IsValid())
		{
			FTSTicker::GetCoreTicker().RemoveTicker(*H);
			H->Reset();
		}
	}
	for (FProcHandle* P : { &WhisperProc, &AivisProc })
	{
		if (P->IsValid())
		{
			FPlatformProcess::TerminateProc(*P, true);
			FPlatformProcess::CloseProc(*P);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("CrewVoice: servers stopped"));
	Super::Deinitialize();
}

FString UCrewVoiceSubsystem::StateText() const
{
	if (!bEnabled)
	{
		return TEXT("声：切（-CrewVoice=off）");
	}
	if (!HasEars() && !FPaths::FileExists(AivisExe))
	{
		return FString::Printf(TEXT("声：%s"), CrewPaths::NoPackText());
	}
	return FString::Printf(TEXT("声：聞き取り %s・乗員の声 %s"), bEarsReady ? TEXT("よし") : TEXT("準備中"), CanSpeak() ? TEXT("よし") : TEXT("準備中"));
}

void UCrewVoiceSubsystem::EnsureStarted()
{
	if (!bEnabled || bStarted)
	{
		return;
	}
	bStarted = true;
	auto Launch = [](const FString& Exe, const FString& Args, const TCHAR* What) -> FProcHandle
	{
		if (Exe.IsEmpty() || !FPaths::FileExists(Exe))
		{
			UE_LOG(LogTemp, Warning, TEXT("CrewVoice: %s not found (%s)"), What, *Exe);
			return FProcHandle();
		}
		const FString Dir = FPaths::GetPath(Exe);
		FProcHandle P = FPlatformProcess::CreateProc(*Exe, *Args, true, true, true, nullptr, 0, *Dir, nullptr);   // detached: not tied to the console the game was started from
		UE_LOG(LogTemp, Log, TEXT("CrewVoice: starting %s %s (%s)"), *Exe, *Args, P.IsValid() ? TEXT("ok") : TEXT("FAILED"));
		return P;
	};
	if (!WhisperModel.IsEmpty() && FPaths::FileExists(WhisperModel))
	{
		WhisperProc = Launch(WhisperExe, FString::Printf(TEXT("-m \"%s\" -l ja --host 127.0.0.1 --port %d -t 4"), *WhisperModel, WhisperPort), TEXT("whisper-server"));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("CrewVoice: whisper model not found (%s)"), *WhisperModel);
	}
	AivisProc = Launch(AivisExe, FString::Printf(TEXT("--host 127.0.0.1 --port %d --output_log_utf8"), AivisPort), TEXT("AivisSpeech Engine"));
	StartT = FPlatformTime::Seconds();
	HealthTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UCrewVoiceSubsystem::PollHealth), 1.f);
}

bool UCrewVoiceSubsystem::PollHealth(float)
{
	if (bEarsReady && bVoiceReady)
	{
		HealthTick.Reset();
		return false;
	}
	if (FPlatformTime::Seconds() - StartT > 240.0)
	{
		UE_LOG(LogTemp, Warning, TEXT("CrewVoice: gave up waiting (%s)"), *StateText());
		HealthTick.Reset();
		return false;
	}
	TWeakObjectPtr<UCrewVoiceSubsystem> Self(this);
	for (int32 K = 0; K < 2; ++K)
	{
		if ((K == 0 ? bEarsReady : bVoiceReady) || bHealthPending[K])
		{
			continue;
		}
		bHealthPending[K] = true;
		const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
		R->SetURL(K == 0 ? WhisperUrl + TEXT("/") : AivisUrl + TEXT("/version"));
		R->SetVerb(TEXT("GET"));
		R->SetTimeout(2.f);
		R->OnProcessRequestComplete().BindLambda([Self, K](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
		{
			UCrewVoiceSubsystem* S = Self.Get();
			if (!S)
			{
				return;
			}
			S->bHealthPending[K] = false;
			if (!(bOk && Resp.IsValid() && Resp->GetResponseCode() == 200))
			{
				return;
			}
			const double Took = FPlatformTime::Seconds() - S->StartT;
			if (K == 0 && !S->bEarsReady)
			{
				S->bEarsReady = true;
				UE_LOG(LogTemp, Log, TEXT("CrewVoice: whisper-server ready after %.1f s"), Took);
			}
			else if (K == 1 && !S->bVoiceReady)
			{
				UE_LOG(LogTemp, Log, TEXT("CrewVoice: AivisSpeech Engine ready after %.1f s"), Took);
				S->LoadSpeakers();
			}
		});
		R->ProcessRequest();
	}
	return true;
}

void UCrewVoiceSubsystem::LoadSpeakers()
{
	TWeakObjectPtr<UCrewVoiceSubsystem> Self(this);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
	R->SetURL(AivisUrl + TEXT("/speakers"));
	R->SetVerb(TEXT("GET"));
	R->SetTimeout(10.f);
	R->OnProcessRequestComplete().BindLambda([Self](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
	{
		UCrewVoiceSubsystem* S = Self.Get();
		if (!S || !bOk || !Resp.IsValid())
		{
			return;
		}
		TArray<TSharedPtr<FJsonValue>> List;
		if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Resp->GetContentAsString()), List))
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& V : List)
		{
			const TSharedPtr<FJsonObject> O = V->AsObject();
			const TArray<TSharedPtr<FJsonValue>>* StylesArr = nullptr;
			if (O.IsValid() && O->TryGetArrayField(TEXT("styles"), StylesArr) && StylesArr->Num() > 0)
			{
				const int64 Id = int64((*StylesArr)[0]->AsObject()->GetNumberField(TEXT("id")));
				S->Styles.Add(O->GetStringField(TEXT("name")), Id);
				if (S->AnyStyle < 0)
				{
					S->AnyStyle = Id;
				}
			}
		}
		FString Missing;
		for (TPair<FString, FRoleVoice>& P : S->Roles)
		{
			if (const int64* Id = S->Styles.Find(P.Value.Name))
			{
				P.Value.Style = *Id;
			}
			else
			{
				Missing += P.Value.Name + TEXT(" ");
			}
		}
		UE_LOG(LogTemp, Log, TEXT("CrewVoice: %d voices, %d roles%s"), S->Styles.Num(), S->Roles.Num(), Missing.IsEmpty() ? TEXT("") : *(TEXT(", missing: ") + Missing));
		if (!S->bVoiceReady)
		{
			S->bVoiceReady = true;   // readings (audio_query) work with any voice
			S->Warm();
		}
		// the engine does not have the crew's voices: install them from VoiceModels (its own API, once)
		if (!Missing.IsEmpty() && !S->bInstallTried && !S->VoiceModelsDir.IsEmpty())
		{
			S->InstallVoices();
			return;
		}
		// the engine may still be loading the crew's voice models: ask again (every 10 s, for 3 minutes)
		if (!Missing.IsEmpty() && ++S->SpeakerTries < 18)
		{
			TWeakObjectPtr<UCrewVoiceSubsystem> W(S);
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([W](float)
			{
				if (UCrewVoiceSubsystem* S2 = W.Get())
				{
					S2->Styles.Reset();
					S2->LoadSpeakers();
				}
				return false;
			}), 10.f);
		}
		else if (!Missing.IsEmpty())
		{
			UE_LOG(LogTemp, Warning, TEXT("CrewVoice: the crew's voices did not load (check %%APPDATA%%/AivisSpeech-Engine/Models)"));
		}
	});
	R->ProcessRequest();
}

void UCrewVoiceSubsystem::InstallVoices()
{
	bInstallTried = true;
	TArray<FString> Files;
	IFileManager::Get().FindFiles(Files, *FPaths::Combine(VoiceModelsDir, TEXT("*.aivmx")), true, false);
	if (Files.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("CrewVoice: no voice models (*.aivmx) in %s"), *VoiceModelsDir);
		LoadSpeakers();
		return;
	}
	TSharedRef<int32> Left = MakeShared<int32>(Files.Num());
	TWeakObjectPtr<UCrewVoiceSubsystem> Self(this);
	for (const FString& F : Files)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *FPaths::Combine(VoiceModelsDir, F)))
		{
			if (--*Left == 0) { LoadSpeakers(); }
			continue;
		}
		const FString B = FString::Printf(TEXT("----aivm%08x"), FMath::Rand());
		TArray<uint8> Body;
		auto Add = [&Body](const FString& S) { FTCHARToUTF8 U(*S); Body.Append((const uint8*)U.Get(), U.Length()); };
		Add(FString::Printf(TEXT("--%s\r\nContent-Disposition: form-data; name=\"file\"; filename=\"%s\"\r\nContent-Type: application/octet-stream\r\n\r\n"), *B, *F));
		Body.Append(Bytes);
		Add(FString::Printf(TEXT("\r\n--%s--\r\n"), *B));
		const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
		R->SetURL(AivisUrl + TEXT("/aivm_models/install"));
		R->SetVerb(TEXT("POST"));
		R->SetHeader(TEXT("Content-Type"), TEXT("multipart/form-data; boundary=") + B);
		R->SetContent(MoveTemp(Body));
		R->SetTimeout(120.f);
		R->OnProcessRequestComplete().BindLambda([Self, Left, F](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
		{
			UE_LOG(LogTemp, Log, TEXT("CrewVoice: install %s: %d"), *F, (bOk && Resp.IsValid()) ? Resp->GetResponseCode() : 0);
			if (--*Left == 0)
			{
				if (UCrewVoiceSubsystem* S = Self.Get())
				{
					S->Styles.Reset();
					S->LoadSpeakers();
				}
			}
		});
		R->ProcessRequest();
	}
}

// ---------------------------------------------------------------------------------------------- ears

bool UCrewVoiceSubsystem::StartListening()
{
	if (!bEnabled)
	{
		return false;
	}
	if (!Capture.IsValid())
	{
		Capture = MakeUnique<Audio::FAudioCapture>();
		Audio::FAudioCaptureDeviceParams Params;
		Audio::FOnAudioCaptureFunction OnAudio = [this](const void* Data, int32 Frames, int32 Channels, int32 Rate, double, bool)
		{
			const float* In = static_cast<const float*>(Data);
			FScopeLock Lock(&CaptureLock);
			CaptureRate = Rate > 0 ? Rate : CaptureRate;
			TArray<float>& To = bListening ? Heard : PreRoll;
			const int32 Start = To.Num();
			To.AddUninitialized(Frames);
			// the loudest channel, not the average: an interface (AG06 and the like) often has the mic on one channel only
			int32 Best = 0;
			float BestE = -1.f;
			for (int32 C = 0; C < Channels; ++C)
			{
				float E = 0.f;
				for (int32 F = 0; F < Frames; ++F) { E += FMath::Square(In[F * Channels + C]); }
				if (E > BestE) { BestE = E; Best = C; }
			}
			for (int32 F = 0; F < Frames; ++F)
			{
				To[Start + F] = In[F * FMath::Max(1, Channels) + Best];
			}
			const int32 Keep = CaptureRate * 2 / 5;   // 0.4 s before Q
			if (!bListening && PreRoll.Num() > Keep * 2)
			{
				PreRoll.RemoveAt(0, PreRoll.Num() - Keep, EAllowShrinking::No);
			}
		};
		if (!Capture->OpenAudioCaptureStream(Params, MoveTemp(OnAudio), 1024) || !Capture->StartStream())
		{
			UE_LOG(LogTemp, Warning, TEXT("CrewVoice: no microphone (could not open the capture stream)"));
			Capture.Reset();
			return false;
		}
		Audio::FCaptureDeviceInfo Info;
		if (Capture->GetCaptureDeviceInfo(Info))
		{
			UE_LOG(LogTemp, Log, TEXT("CrewVoice: microphone open: %s (%d Hz, %d ch)"), *Info.DeviceName, Info.PreferredSampleRate, Info.InputChannels);
		}
		if (!MicTick.IsValid())
		{
			MicTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UCrewVoiceSubsystem::TickMic), 1.f);
		}
	}
	FScopeLock Lock(&CaptureLock);
	const int32 Keep = FMath::Min(PreRoll.Num(), CaptureRate * 2 / 5);
	Heard = TArray<float>(PreRoll.GetData() + PreRoll.Num() - Keep, Keep);
	PreRoll.Reset();
	bListening = true;
	LastUseT = FPlatformTime::Seconds();
	return true;
}

void UCrewVoiceSubsystem::StopListening(TFunction<void(bool, const FString&, const FString&, double)> Done)
{
	if (!bListening)
	{
		Done(false, TEXT("（聞いていない）"), FString(), 0.0);
		return;
	}
	// a short tail: the end of the last word comes after the key is let go
	TWeakObjectPtr<UCrewVoiceSubsystem> Self(this);
	const double T0 = FPlatformTime::Seconds();
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Self, Done, T0](float) mutable
	{
		UCrewVoiceSubsystem* S = Self.Get();
		if (!S)
		{
			return false;
		}
		TArray<float> Mono;
		int32 Rate = 48000;
		{
			FScopeLock Lock(&S->CaptureLock);
			S->bListening = false;
			Mono = MoveTemp(S->Heard);
			S->Heard.Reset();
			Rate = S->CaptureRate;
		}
		S->LastUseT = FPlatformTime::Seconds();
		const float Secs = float(Mono.Num()) / float(FMath::Max(1, Rate));
		float Peak = 0.f;
		for (float V : Mono) { Peak = FMath::Max(Peak, FMath::Abs(V)); }
		UE_LOG(LogTemp, Log, TEXT("CrewVoice: heard %.2f s at %d Hz (peak %.3f)"), Secs, Rate, Peak);
		if (Secs < 0.35f || Peak < 0.003f)
		{
			Done(false, Secs < 0.35f ? TEXT("（短すぎて聞き取れません）") : TEXT("（声が小さくて聞き取れません。マイクを確かめてください）"), FString(), 0.0);
			return false;
		}
		// a quiet microphone is brought up to a usual level (peak 0.5, at most x30) before recognition
		const float Gain = FMath::Clamp(0.5f / Peak, 1.f, 30.f);
		if (Gain > 1.01f)
		{
			for (float& V : Mono) { V *= Gain; }
		}
		S->Recognise(To16k(Mono, Rate), T0, MoveTemp(Done));
		return false;
	}), 0.25f);
}

bool UCrewVoiceSubsystem::TickMic(float)
{
	// the microphone is closed again 10 s after the last use
	if (Capture.IsValid() && !bListening && FPlatformTime::Seconds() - LastUseT > 10.0)
	{
		CloseMic();
	}
	if (!Capture.IsValid())
	{
		MicTick.Reset();
		return false;
	}
	return true;
}

void UCrewVoiceSubsystem::CloseMic()
{
	if (Capture.IsValid())
	{
		Capture->StopStream();
		Capture->CloseStream();
		Capture.Reset();
		FScopeLock Lock(&CaptureLock);
		PreRoll.Reset();
		Heard.Reset();
		bListening = false;
		UE_LOG(LogTemp, Log, TEXT("CrewVoice: microphone closed"));
	}
}

void UCrewVoiceSubsystem::HearSamples(TArray<float>&& Mono16k, TFunction<void(bool, const FString&, const FString&, double)> Done)
{
	Recognise(MoveTemp(Mono16k), FPlatformTime::Seconds(), MoveTemp(Done));
}

bool UCrewVoiceSubsystem::DecodeWav(const TArray<uint8>& Bytes, TArray<float>& OutMono16k)
{
	int32 Rate, Ch, Bits, Off, Len;
	if (!ParseWav(Bytes, Rate, Ch, Bits, Off, Len))
	{
		return false;
	}
	const int32 Frames = Len / (2 * Ch);
	TArray<float> Mono;
	Mono.SetNumUninitialized(Frames);
	const int16* P = reinterpret_cast<const int16*>(Bytes.GetData() + Off);
	for (int32 F = 0; F < Frames; ++F)
	{
		float Sum = 0.f;
		for (int32 C = 0; C < Ch; ++C) { Sum += P[F * Ch + C] / 32768.f; }
		Mono[F] = Sum / float(Ch);
	}
	OutMono16k = To16k(Mono, Rate);
	return true;
}

void UCrewVoiceSubsystem::Recognise(TArray<float>&& Mono16k, double T0, TFunction<void(bool, const FString&, const FString&, double)> Done)
{
	if (!bEarsReady)
	{
		Done(false, TEXT("（聞き取りの準備ができていません）"), FString(), 0.0);
		return;
	}
	// while an order is being recognised: no new crew lines are read (the engine reads the order next) and the game
	// keeps to the AI's frame-rate cap (whisper shares the GPU with it)
	++Hearing;
	UCrewAISubsystem* AI = GetGameInstance() ? GetGameInstance()->GetSubsystem<UCrewAISubsystem>() : nullptr;
	if (AI)
	{
		AI->HoldFrameRate(true);
	}
	TWeakObjectPtr<UCrewVoiceSubsystem> SelfW(this);
	TWeakObjectPtr<UCrewAISubsystem> AIW(AI);
	Done = [SelfW, AIW, Inner = MoveTemp(Done)](bool bOk, const FString& Heard, const FString& Fixed, double Ms)
	{
		if (UCrewAISubsystem* A = AIW.Get())
		{
			A->HoldFrameRate(false);
		}
		if (UCrewVoiceSubsystem* S = SelfW.Get())
		{
			S->Hearing = FMath::Max(0, S->Hearing - 1);
			S->PumpSynth();
		}
		Inner(bOk, Heard, Fixed, Ms);
	};
	// multipart form: the WAV, plus the words of the orders as a hint (it only works when sent with each request)
	const FString B = FString::Printf(TEXT("----crew%08x"), FMath::Rand());
	TArray<uint8> Body;
	auto Add = [&Body](const FString& S) { FTCHARToUTF8 U(*S); Body.Append((const uint8*)U.Get(), U.Length()); };
	Add(FString::Printf(TEXT("--%s\r\nContent-Disposition: form-data; name=\"file\"; filename=\"order.wav\"\r\nContent-Type: audio/wav\r\n\r\n"), *B));
	Body.Append(MakeWav(Mono16k));
	Add(TEXT("\r\n"));
	for (const TPair<FString, FString>& F : { TPair<FString, FString>(TEXT("response_format"), TEXT("json")), TPair<FString, FString>(TEXT("temperature"), TEXT("0")), TPair<FString, FString>(TEXT("prompt"), Prompt) })
	{
		Add(FString::Printf(TEXT("--%s\r\nContent-Disposition: form-data; name=\"%s\"\r\n\r\n%s\r\n"), *B, *F.Key, *F.Value));
	}
	Add(FString::Printf(TEXT("--%s--\r\n"), *B));

	TWeakObjectPtr<UCrewVoiceSubsystem> Self(this);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
	R->SetURL(WhisperUrl + TEXT("/inference"));
	R->SetVerb(TEXT("POST"));
	R->SetHeader(TEXT("Content-Type"), TEXT("multipart/form-data; boundary=") + B);
	R->SetContent(MoveTemp(Body));
	R->SetTimeout(20.f);
	R->OnProcessRequestComplete().BindLambda([Self, Done, T0](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
	{
		UCrewVoiceSubsystem* S = Self.Get();
		if (!S)
		{
			return;
		}
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (bOk && Resp.IsValid() && Resp->GetResponseCode() == 200
			&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Resp->GetContentAsString()), Root) && Root.IsValid())
		{
			Text = Root->GetStringField(TEXT("text")).TrimStartAndEnd();
		}
		// what Whisper writes for silence or noise
		Text.RemoveFromEnd(TEXT("。"));
		const bool bJunk = Text.IsEmpty() || Text.Contains(TEXT("ご視聴")) || Text.Contains(TEXT("字幕")) || Text.Contains(TEXT("♪")) || Text.StartsWith(TEXT("("));
		UE_LOG(LogTemp, Log, TEXT("CrewVoice: whisper %.0f ms: 「%s」%s"), (FPlatformTime::Seconds() - T0) * 1000.0, *Text, bJunk ? TEXT(" (dropped)") : TEXT(""));
		if (bJunk)
		{
			Done(false, TEXT("（聞き取れませんでした）"), FString(), (FPlatformTime::Seconds() - T0) * 1000.0);
			return;
		}
		// an order that is understood as it was heard needs no reading (and no wait for the engine)
		CrewMath::FCmd Cmds[8];
		bool bWhole = false;
		if (CrewMath::ParseQuick(*Text, Cmds, 8, &bWhole) > 0 && bWhole)
		{
			Done(true, Text, Text, (FPlatformTime::Seconds() - T0) * 1000.0);
			return;
		}
		S->FixHeard(Text, [Done, Text, T0](const FString& Fixed)
		{
			const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
			UE_LOG(LogTemp, Log, TEXT("CrewVoice: heard 「%s」 -> 「%s」 (%.0f ms)"), *Text, *Fixed, Ms);
			Done(true, Text, Fixed, Ms);
		});
	});
	R->ProcessRequest();
}

namespace
{
	struct FRun { FString S; bool bJa = false; };

	/** a run written in kana only can be read without the speech engine (katakana, as the engine reads) */
	bool KanaOnly(const FString& S, FString& OutKata)
	{
		OutKata.Reset();
		for (TCHAR C : S)
		{
			if (C >= 0x3041 && C <= 0x3096) { OutKata.AppendChar(TCHAR(C + 0x60)); }
			else if ((C >= 0x30A1 && C <= 0x30FA) || C == TEXT('ー')) { OutKata.AppendChar(C); }
			else { return false; }
		}
		return !OutKata.IsEmpty();
	}

	/** put misheard order words of run K back, from its reading */
	void FixRun(TArray<FRun>& Runs, int32 K, const FString& Kana)
	{
		const bool bDigitAfter = K + 1 < Runs.Num() && !Runs[K + 1].S.IsEmpty() && FChar::IsDigit(Runs[K + 1].S[0]);
		bool bChanged = false;
		const std::wstring Fixed = CrewMath::FixByReading(std::wstring(TCHAR_TO_WCHAR(*Kana)), bDigitAfter, &bChanged);
		if (bChanged || CrewMath::AddsOrderWord(std::wstring(TCHAR_TO_WCHAR(*Runs[K].S)), Fixed))
		{
			Runs[K].S = WCHAR_TO_TCHAR(Fixed.c_str());   // only runs with a misheard word change; the rest keep their kanji
		}
	}
}

void UCrewVoiceSubsystem::FixHeard(const FString& Text, TFunction<void(const FString&)> Done)
{
	// cut into runs: Japanese (read and fixed) and the rest (numbers, S3, punctuation: kept)
	TSharedRef<TArray<FRun>> Runs = MakeShared<TArray<FRun>>();
	const FString T = FString(CrewMath::SailorDigits(std::wstring(TCHAR_TO_WCHAR(*Text.Replace(TEXT("一杯"), TEXT("いっぱい"))))).c_str());
	for (TCHAR C : T)
	{
		const bool bJa = !IsLiteralChar(C);
		if (Runs->Num() == 0 || Runs->Last().bJa != bJa)
		{
			Runs->Add({ FString(), bJa });
		}
		Runs->Last().S.AppendChar(C);
	}
	// runs in kana only are read here at once (おもかし -> 面舵); runs with kanji need the speech engine's reading
	for (int32 K = 0; K < Runs->Num(); ++K)
	{
		FString Kata;
		if ((*Runs)[K].bJa && KanaOnly((*Runs)[K].S, Kata))
		{
			FixRun(*Runs, K, Kata);
			(*Runs)[K].bJa = false;
		}
	}
	if (!bVoiceReady || AnyStyle < 0)
	{
		FString Out;   // no reader yet (the engine is still starting): only the kana runs were fixed
		for (const FRun& R : *Runs) { Out += R.S; }
		Done(Out);
		return;
	}
	// read each Japanese run with the speech engine's own analysis, one after another
	TSharedRef<int32> Next = MakeShared<int32>(0);
	// each request keeps the next step alive; the step itself only holds a weak pointer to itself
	TSharedRef<TFunction<void()>> Step = MakeShared<TFunction<void()>>();
	TWeakPtr<TFunction<void()>> WeakStep = Step;
	TWeakObjectPtr<UCrewVoiceSubsystem> Self(this);
	*Step = [Self, Runs, Next, WeakStep, Done]()
	{
		UCrewVoiceSubsystem* S = Self.Get();
		while (*Next < Runs->Num() && !(*Runs)[*Next].bJa)
		{
			++*Next;
		}
		if (!S || *Next >= Runs->Num())
		{
			FString Out;
			for (const FRun& R : *Runs) { Out += R.S; }
			Done(Out);
			return;
		}
		const int32 K = *Next;
		TSharedPtr<TFunction<void()>> Step = WeakStep.Pin();
		const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
		R->SetURL(FString::Printf(TEXT("%s/audio_query?speaker=%lld&text=%s"), *S->AivisUrl, S->AnyStyle, *FGenericPlatformHttp::UrlEncode((*Runs)[K].S)));
		R->SetVerb(TEXT("POST"));
		R->SetTimeout(5.f);
		R->OnProcessRequestComplete().BindLambda([Runs, Next, Step, K](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
		{
			TSharedPtr<FJsonObject> Q;
			if (bOk && Resp.IsValid() && Resp->GetResponseCode() == 200
				&& FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Resp->GetContentAsString()), Q) && Q.IsValid())
			{
				FString Kana;
				const TArray<TSharedPtr<FJsonValue>>* Phrases = nullptr;
				if (Q->TryGetArrayField(TEXT("accent_phrases"), Phrases))
				{
					for (const TSharedPtr<FJsonValue>& P : *Phrases)
					{
						for (const TSharedPtr<FJsonValue>& M : P->AsObject()->GetArrayField(TEXT("moras")))
						{
							Kana += M->AsObject()->GetStringField(TEXT("text"));
						}
					}
				}
				FixRun(*Runs, K, Kana);
			}
			++*Next;
			if (Step.IsValid() && *Step)
			{
				(*Step)();
			}
		});
		R->ProcessRequest();
	};
	(*Step)();
}

// ---------------------------------------------------------------------------------------------- voices

FString UCrewVoiceSubsystem::SpokenText(const FString& Line)
{
	// leave out what is in brackets (explanations for the screen), read three-figure bearings the sailor's way
	FString S;
	int32 Depth = 0;
	for (TCHAR C : Line)
	{
		if (C == TEXT('（') || C == TEXT('(')) { ++Depth; continue; }
		if (C == TEXT('）') || C == TEXT(')')) { Depth = FMath::Max(0, Depth - 1); continue; }
		if (Depth == 0) { S.AppendChar(C); }
	}
	static const TCHAR* Digit[] = { TEXT("マル"), TEXT("ヒト"), TEXT("フタ"), TEXT("サン"), TEXT("ヨン"), TEXT("ゴ"), TEXT("ロク"), TEXT("ナナ"), TEXT("ハチ"), TEXT("キュウ") };
	FString Out;
	for (int32 I = 0; I < S.Len();)
	{
		int32 J = I;
		while (J < S.Len() && FChar::IsDigit(S[J])) { ++J; }
		if (J - I == 3 && S[I] == TEXT('0') && (I == 0 || !FChar::IsDigit(S[I - 1])))
		{
			for (int32 K = I; K < J; ++K) { Out += Digit[S[K] - TEXT('0')]; }
			I = J;
			continue;
		}
		Out.AppendChar(S[I]);
		++I;
	}
	Out.ReplaceInline(TEXT("："), TEXT("、"));
	return Out.TrimStartAndEnd();
}

void UCrewVoiceSubsystem::Speak(const FString& Role, const FString& Text, const UObject* WorldContext)
{
	if (!CanSpeak())
	{
		return;
	}
	const FRoleVoice* V = Roles.Find(Role);
	if (!V)
	{
		V = Roles.Find(TEXT("副長"));
	}
	const FString Spoken = SpokenText(Text);
	if (!V || V->Style < 0 || Spoken.IsEmpty())
	{
		return;
	}
	if (WorldContext && WorldContext->GetWorld())
	{
		PlayWorld = WorldContext->GetWorld();
	}
	TSharedPtr<FLine> L = MakeShared<FLine>();
	L->Text = Spoken;
	L->Role = Role;
	L->Style = V->Style;
	L->Pitch = V->Pitch;
	L->Speed = V->Speed;
	L->QueuedT = FPlatformTime::Seconds();
	// spoken lines go before the warm-up lines
	int32 At = Lines.Num();
	while (At > 0 && Lines[At - 1]->bWarm) { --At; }
	Lines.Insert(L, At);
	PumpSynth();
	if (!SpeakTick.IsValid())
	{
		SpeakTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UCrewVoiceSubsystem::TickSpeak), 0.f);
	}
}

void UCrewVoiceSubsystem::Warm()
{
	// the lines that come often: read them now, so they play at once later
	TArray<TPair<FString, FString>> Common;
	for (int32 N = 1; N <= 4; ++N)
	{
		for (const TCHAR* F : { TEXT("注水"), TEXT("均圧よし"), TEXT("前扉開放"), TEXT("魚雷発射"), TEXT("装填よし") })
		{
			Common.Add({ TEXT("水雷員"), FString::Printf(TEXT("%d 番管 %s"), N, F) });
		}
	}
	for (const TCHAR* T : { TEXT("魚雷 発射はじめ"), TEXT("デコイ用意") }) { Common.Add({ TEXT("水雷員"), T }); }
	for (const TCHAR* T : { TEXT("アクティブ・ソナー、発信用意"), TEXT("パッシブに戻します") }) { Common.Add({ TEXT("ソナー員"), T }); }
	for (const TCHAR* T : { TEXT("潜望鏡深度へ"), TEXT("浮上、メインタンク・ブロー"), TEXT("緊急浮上、メインタンク全ブロー") }) { Common.Add({ TEXT("潜舵員"), T }); }
	for (const TCHAR* T : { TEXT("前進微速"), TEXT("前進半速"), TEXT("前進全速"), TEXT("停止"), TEXT("後進微速"), TEXT("後進半速"), TEXT("後進全速") }) { Common.Add({ TEXT("機関員"), T }); }
	for (const TCHAR* T : { TEXT("艦長、撃ちますか？"), TEXT("艦長、具体的な指示をください") }) { Common.Add({ TEXT("副長"), T }); }
	for (const TPair<FString, FString>& C : Common)
	{
		const FRoleVoice* V = Roles.Find(C.Key);
		if (V && V->Style >= 0)
		{
			TSharedPtr<FLine> L = MakeShared<FLine>();
			L->Text = SpokenText(C.Value);
			L->Style = V->Style;
			L->Pitch = V->Pitch;
			L->Speed = V->Speed;
			L->bWarm = true;
			L->QueuedT = FPlatformTime::Seconds();
			Lines.Add(L);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("CrewVoice: reading %d common lines ahead"), Common.Num());
	PumpSynth();
	if (!SpeakTick.IsValid())
	{
		SpeakTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UCrewVoiceSubsystem::TickSpeak), 0.f);
	}
}

void UCrewVoiceSubsystem::PumpSynth()
{
	if (bSynthBusy || Hearing > 0)
	{
		return;
	}
	for (const TSharedPtr<FLine>& L : Lines)
	{
		if (L->bReady || L->bFailed)
		{
			continue;
		}
		const FString Key = FString::Printf(TEXT("%lld|%.2f|%.2f|%s"), L->Style, L->Pitch, L->Speed, *L->Text);
		if (const TArray<uint8>* Hit = Cache.Find(Key))
		{
			L->Wav = *Hit;
			L->bReady = true;
			continue;
		}
		bSynthBusy = true;
		TWeakObjectPtr<UCrewVoiceSubsystem> Self(this);
		TWeakPtr<FLine> Weak = L;
		const double T0 = FPlatformTime::Seconds();
		const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Q = FHttpModule::Get().CreateRequest();
		Q->SetURL(FString::Printf(TEXT("%s/audio_query?speaker=%lld&text=%s"), *AivisUrl, L->Style, *FGenericPlatformHttp::UrlEncode(L->Text)));
		Q->SetVerb(TEXT("POST"));
		Q->SetTimeout(15.f);
		Q->OnProcessRequestComplete().BindLambda([Self, Weak, Key, T0](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
		{
			UCrewVoiceSubsystem* S = Self.Get();
			TSharedPtr<FLine> L = Weak.Pin();
			auto Fail = [S, L]()
			{
				if (L) { L->bFailed = true; }
				if (S) { S->bSynthBusy = false; S->PumpSynth(); }
			};
			TSharedPtr<FJsonObject> Query;
			if (!S || !L || !bOk || !Resp.IsValid() || Resp->GetResponseCode() != 200
				|| !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Resp->GetContentAsString()), Query) || !Query.IsValid())
			{
				Fail();
				return;
			}
			Query->SetNumberField(TEXT("pitchScale"), L->Pitch);
			Query->SetNumberField(TEXT("speedScale"), L->Speed);
			Query->SetNumberField(TEXT("outputSamplingRate"), 24000);
			const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Syn = FHttpModule::Get().CreateRequest();
			Syn->SetURL(FString::Printf(TEXT("%s/synthesis?speaker=%lld"), *S->AivisUrl, L->Style));
			Syn->SetVerb(TEXT("POST"));
			Syn->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
			Syn->SetContentAsString(JsonText(Query.ToSharedRef()));
			Syn->SetTimeout(30.f);
			Syn->OnProcessRequestComplete().BindLambda([Self, Weak, Key, T0](FHttpRequestPtr, FHttpResponsePtr R2, bool bOk2)
			{
				UCrewVoiceSubsystem* S2 = Self.Get();
				TSharedPtr<FLine> L2 = Weak.Pin();
				if (!S2)
				{
					return;
				}
				S2->bSynthBusy = false;
				if (L2)
				{
					if (bOk2 && R2.IsValid() && R2->GetResponseCode() == 200)
					{
						L2->Wav = R2->GetContent();
						L2->bReady = true;
						if (S2->Cache.Num() < 300)
						{
							S2->Cache.Add(Key, L2->Wav);
						}
						UE_LOG(LogTemp, Verbose, TEXT("CrewVoice: read 「%s」 in %.0f ms"), *L2->Text, (FPlatformTime::Seconds() - T0) * 1000.0);
					}
					else
					{
						L2->bFailed = true;
					}
				}
				S2->PumpSynth();
			});
			Syn->ProcessRequest();
		});
		Q->ProcessRequest();
		return;
	}
}

bool UCrewVoiceSubsystem::TickSpeak(float)
{
	const double Now = FPlatformTime::Seconds();
	// the warm-up lines only fill the cache; lines that waited too long are not worth saying any more
	Lines.RemoveAll([Now](const TSharedPtr<FLine>& L)
	{
		return L->bFailed || (L->bWarm && L->bReady) || (!L->bWarm && Now - L->QueuedT > 10.0);
	});
	// when a crew member talks faster than he can be heard, his line that waited 5 s gives way to his newer one
	// (the tube drill and the sonar reports run ahead; answers to the captain from the others are all said)
	for (int32 I = 0; I + 1 < Lines.Num(); )
	{
		const bool bNewerBehind = Lines.ContainsByPredicate([&](const TSharedPtr<FLine>& O) { return !O->bWarm && O->Role == Lines[I]->Role && O->QueuedT > Lines[I]->QueuedT; });
		if (!Lines[I]->bWarm && Now - Lines[I]->QueuedT > 5.0 && bNewerBehind)
		{
			UE_LOG(LogTemp, Log, TEXT("CrewVoice: skip 「%s」 (waited %.1f s)"), *Lines[I]->Text, Now - Lines[I]->QueuedT);
			Lines.RemoveAt(I);
			continue;
		}
		++I;
	}
	if (Lines.Num() > 0 && !Lines[0]->bWarm && Lines[0]->bReady && Now >= PlayEndT)
	{
		const TSharedPtr<FLine> L = Lines[0];
		Lines.RemoveAt(0);
		int32 Rate, Ch, Bits, Off, Len;
		UWorld* W = PlayWorld.Get();
		if (W && ParseWav(L->Wav, Rate, Ch, Bits, Off, Len))
		{
			USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
			Wave->SetSampleRate(Rate);
			Wave->NumChannels = Ch;
			Wave->Duration = float(Len) / float(Rate * Ch * 2);
			Wave->SoundGroup = SOUNDGROUP_Voice;
			Wave->bLooping = false;
			Wave->QueueAudio(L->Wav.GetData() + Off, Len);
			UGameplayStatics::PlaySound2D(W, Wave, Volume);
			Playing.Add(Wave);
			if (Playing.Num() > 4)
			{
				Playing.RemoveAt(0);
			}
			PlayEndT = Now + Wave->Duration + 0.12;
			UE_LOG(LogTemp, Log, TEXT("CrewVoice: say 「%s」 (%.1f s, waited %.2f s)"), *L->Text, Wave->Duration, Now - L->QueuedT);
		}
	}
	if (Lines.Num() == 0 && Now >= PlayEndT)
	{
		SpeakTick.Reset();
		return false;
	}
	return true;
}
