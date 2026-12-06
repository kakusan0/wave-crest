#include "CrewAISubsystem.h"
#include "CrewPaths.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "HttpModule.h"
#include "Interfaces/IHttpRequest.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformMisc.h"
#include "HAL/IConsoleManager.h"

UCrewAISubsystem* UCrewAISubsystem::Get(const UObject* WorldContext)
{
	const UWorld* W = WorldContext ? WorldContext->GetWorld() : nullptr;
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UCrewAISubsystem>() : nullptr;
}

void UCrewAISubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	const TCHAR* Sec = TEXT("CrewAI");
	GConfig->GetString(Sec, TEXT("Server"), ServerExe, GGameIni);
	GConfig->GetString(Sec, TEXT("Model"), ModelPath, GGameIni);
	GConfig->GetInt(Sec, TEXT("Port"), Port, GGameIni);
	GConfig->GetInt(Sec, TEXT("GpuLayers"), GpuLayers, GGameIni);
	GConfig->GetInt(Sec, TEXT("Context"), Context, GGameIni);
	GConfig->GetFloat(Sec, TEXT("TimeoutS"), TimeoutS, GGameIni);
	GConfig->GetFloat(Sec, TEXT("CapFps"), CapFps, GGameIni);
	// installer I-b: {CrewAI} / {Game} in the paths (CrewPaths.h)
	ServerExe = CrewPaths::Expand(ServerExe);
	ModelPath = CrewPaths::Expand(ModelPath);
	FString Arg;
	if (FParse::Value(FCommandLine::Get(), TEXT("-AICrew="), Arg) && Arg.Equals(TEXT("off"), ESearchCase::IgnoreCase))
	{
		bEnabled = false;
	}
	FParse::Value(FCommandLine::Get(), TEXT("-AICrewModel="), ModelPath);
	Url = FString::Printf(TEXT("http://127.0.0.1:%d"), Port);
	if (FParse::Value(FCommandLine::Get(), TEXT("-AICrewUrl="), Arg) && !Arg.IsEmpty())
	{
		Url = Arg;
		bOwnServer = false;
	}
}

void UCrewAISubsystem::Deinitialize()
{
	CapFrameRate(false);
	if (HealthTick.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(HealthTick);
		HealthTick.Reset();
	}
	if (Proc.IsValid())
	{
		// the server goes with the game
		FPlatformProcess::TerminateProc(Proc, true);
		FPlatformProcess::CloseProc(Proc);
		UE_LOG(LogTemp, Log, TEXT("CrewAI: llama-server stopped"));
	}
	Super::Deinitialize();
}

FString UCrewAISubsystem::FindServerExe() const
{
	if (!ServerExe.IsEmpty() && FPaths::FileExists(ServerExe))
	{
		return ServerExe;
	}
	// not in the pack: one on PATH (a developer's own llama.cpp)
	const FString Path = FPlatformMisc::GetEnvironmentVariable(TEXT("PATH"));
	TArray<FString> Dirs;
	Path.ParseIntoArray(Dirs, TEXT(";"), true);
	for (const FString& D : Dirs)
	{
		const FString Exe = FPaths::Combine(D, TEXT("llama-server.exe"));
		if (FPaths::FileExists(Exe))
		{
			return Exe;
		}
	}
	return FString();
}

FString UCrewAISubsystem::StateText() const
{
	switch (State)
	{
	case EState::Starting: return TEXT("AI の乗員：起動中（モデルを読み込んでいます）");
	case EState::Ready: return TEXT("AI の乗員：準備よし");
	case EState::Failed: return FString::Printf(TEXT("AI の乗員：使えません（%s）。キー操作と決まった号令は使えます"), *FailReason);
	default: return bEnabled ? TEXT("AI の乗員：未起動") : TEXT("AI の乗員：切（-AICrew=off）");
	}
}

void UCrewAISubsystem::EnsureStarted()
{
	if (!bEnabled || State == EState::Starting || State == EState::Ready)
	{
		return;
	}
	FailReason.Reset();
	if (bOwnServer)
	{
		const FString Exe = FindServerExe();
		if (Exe.IsEmpty())
		{
			State = EState::Failed;
			FailReason = CrewPaths::HasPack() ? TEXT("llama-server.exe が見つからない") : CrewPaths::NoPackText();
			UE_LOG(LogTemp, Warning, TEXT("CrewAI: %s"), *StateText());
			return;
		}
		if (ModelPath.IsEmpty() || !FPaths::FileExists(ModelPath))
		{
			State = EState::Failed;
			FailReason = CrewPaths::HasPack() ? FString::Printf(TEXT("モデルがない：%s"), *ModelPath) : FString(CrewPaths::NoPackText());
			UE_LOG(LogTemp, Warning, TEXT("CrewAI: %s"), *StateText());
			return;
		}
		const FString LogFile = FPaths::ConvertRelativePathToFull(FPaths::ProjectLogDir() / TEXT("llama-server.log"));
		const FString Args = FString::Printf(TEXT("-m \"%s\" --host 127.0.0.1 --port %d -c %d -ngl %d -np 1 --reasoning off --no-webui --log-file \"%s\""),
			*ModelPath, Port, Context, GpuLayers, *LogFile);
		Proc = FPlatformProcess::CreateProc(*Exe, *Args, false, true, true, nullptr, 0, nullptr, nullptr);
		UE_LOG(LogTemp, Log, TEXT("CrewAI: starting %s %s (%s)"), *Exe, *Args, Proc.IsValid() ? TEXT("ok") : TEXT("FAILED"));
		if (!Proc.IsValid())
		{
			State = EState::Failed;
			FailReason = TEXT("llama-server を起動できない");
			return;
		}
	}
	State = EState::Starting;
	StartT = FPlatformTime::Seconds();
	HealthTick = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &UCrewAISubsystem::PollHealth), 1.f);
}

bool UCrewAISubsystem::PollHealth(float)
{
	if (State != EState::Starting)
	{
		HealthTick.Reset();
		return false;
	}
	const double Elapsed = FPlatformTime::Seconds() - StartT;
	if (Elapsed > 180.0)
	{
		State = EState::Failed;
		FailReason = TEXT("3 分待っても準備ができない");
		UE_LOG(LogTemp, Warning, TEXT("CrewAI: %s"), *StateText());
		HealthTick.Reset();
		return false;
	}
	if (bHealthPending)
	{
		return true;
	}
	bHealthPending = true;
	TWeakObjectPtr<UCrewAISubsystem> Self(this);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
	R->SetURL(Url + TEXT("/health"));
	R->SetVerb(TEXT("GET"));
	R->SetTimeout(2.f);
	R->OnProcessRequestComplete().BindLambda([Self, Elapsed](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
	{
		UCrewAISubsystem* S = Self.Get();
		if (!S)
		{
			return;
		}
		S->bHealthPending = false;
		if (S->State != EState::Starting)
		{
			return;
		}
		if (bOk && Resp.IsValid() && Resp->GetResponseCode() == 200)
		{
			S->State = EState::Ready;
			UE_LOG(LogTemp, Log, TEXT("CrewAI: ready after %.1f s (%s)"), Elapsed, *S->Url);
			if (!S->WarmSystem.IsEmpty())
			{
				S->Chat(S->WarmSystem, TEXT("（準備の確認。号令はまだない）"), S->WarmSchema, [](bool, const FString&, double Ms)
				{
					UE_LOG(LogTemp, Log, TEXT("CrewAI: warm-up done in %.0f ms"), Ms);
				});
			}
			return;
		}
		if (S->bOwnServer && S->Proc.IsValid() && !FPlatformProcess::IsProcRunning(S->Proc) && !(bOk && Resp.IsValid()))
		{
			// it exited and nothing answers on the port
			S->State = EState::Failed;
			S->FailReason = TEXT("llama-server が止まった（Saved/Logs/llama-server.log）");
			UE_LOG(LogTemp, Warning, TEXT("CrewAI: %s"), *S->StateText());
		}
	});
	R->ProcessRequest();
	return true;
}

void UCrewAISubsystem::Chat(const FString& System, const FString& User, const FString& JsonSchema, TFunction<void(bool, const FString&, double)> Done)
{
	if (!IsReady())
	{
		Done(false, StateText(), 0.0);
		return;
	}
	// the request body: OpenAI-style chat, low temperature, the reply bound by the schema, no thinking
	const TSharedRef<FJsonObject> Body = MakeShared<FJsonObject>();
	Body->SetStringField(TEXT("model"), TEXT("crew"));
	TArray<TSharedPtr<FJsonValue>> Msgs;
	for (const TPair<const TCHAR*, const FString*>& M : { TPair<const TCHAR*, const FString*>(TEXT("system"), &System), TPair<const TCHAR*, const FString*>(TEXT("user"), &User) })
	{
		const TSharedRef<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("role"), M.Key);
		O->SetStringField(TEXT("content"), *M.Value);
		Msgs.Add(MakeShared<FJsonValueObject>(O));
	}
	Body->SetArrayField(TEXT("messages"), Msgs);
	Body->SetNumberField(TEXT("temperature"), 0.2);
	Body->SetNumberField(TEXT("max_tokens"), 400);
	TSharedPtr<FJsonObject> Schema;
	if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonSchema), Schema) && Schema.IsValid())
	{
		const TSharedRef<FJsonObject> JS = MakeShared<FJsonObject>();
		JS->SetStringField(TEXT("name"), TEXT("crew_orders"));
		JS->SetObjectField(TEXT("schema"), Schema);
		const TSharedRef<FJsonObject> RF = MakeShared<FJsonObject>();
		RF->SetStringField(TEXT("type"), TEXT("json_schema"));
		RF->SetObjectField(TEXT("json_schema"), JS);
		Body->SetObjectField(TEXT("response_format"), RF);
	}
	const TSharedRef<FJsonObject> Kw = MakeShared<FJsonObject>();
	Kw->SetBoolField(TEXT("enable_thinking"), false);
	Body->SetObjectField(TEXT("chat_template_kwargs"), Kw);
	FString Text;
	FJsonSerializer::Serialize(Body, TJsonWriterFactory<>::Create(&Text));

	FPending P{ MoveTemp(Text), MoveTemp(Done) };
	if (bBusy)
	{
		if (Waiting.IsSet() && Waiting->Done)
		{
			Waiting->Done(false, TEXT("（次の号令に替わった）"), 0.0);
		}
		Waiting = MoveTemp(P);
		return;
	}
	Send(MoveTemp(P));
}

void UCrewAISubsystem::CapFrameRate(bool bOn)
{
	IConsoleVariable* CV = IConsoleManager::Get().FindConsoleVariable(TEXT("t.MaxFPS"));
	if (!CV || CapFps <= 0.f)
	{
		return;
	}
	if (bOn && SavedMaxFps < 0.f)
	{
		SavedMaxFps = CV->GetFloat();
		if (SavedMaxFps <= 0.f || SavedMaxFps > CapFps)
		{
			CV->Set(CapFps, ECVF_SetByCode);
		}
	}
	else if (!bOn && SavedMaxFps >= 0.f)
	{
		CV->Set(SavedMaxFps, ECVF_SetByCode);
		SavedMaxFps = -1.f;
	}
}

void UCrewAISubsystem::HoldFrameRate(bool bOn)
{
	FpsHolds = FMath::Max(0, FpsHolds + (bOn ? 1 : -1));
	if (bOn)
	{
		CapFrameRate(true);
	}
	else if (FpsHolds == 0 && !bBusy)
	{
		CapFrameRate(false);
	}
}

void UCrewAISubsystem::Send(FPending&& P)
{
	bBusy = true;
	CapFrameRate(true);   // the model and the game share the GPU: leave it room while it thinks
	const double T0 = FPlatformTime::Seconds();
	TWeakObjectPtr<UCrewAISubsystem> Self(this);
	TFunction<void(bool, const FString&, double)> Done = MoveTemp(P.Done);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> R = FHttpModule::Get().CreateRequest();
	R->SetURL(Url + TEXT("/v1/chat/completions"));
	R->SetVerb(TEXT("POST"));
	R->SetHeader(TEXT("Content-Type"), TEXT("application/json; charset=utf-8"));
	R->SetContentAsString(P.Body);
	R->SetTimeout(TimeoutS);
	R->OnProcessRequestComplete().BindLambda([Self, Done, T0](FHttpRequestPtr, FHttpResponsePtr Resp, bool bOk)
	{
		const double Ms = (FPlatformTime::Seconds() - T0) * 1000.0;
		FString Content;
		bool bGood = false;
		if (bOk && Resp.IsValid() && Resp->GetResponseCode() == 200)
		{
			TSharedPtr<FJsonObject> Root;
			if (FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Resp->GetContentAsString()), Root) && Root.IsValid())
			{
				const TArray<TSharedPtr<FJsonValue>>* Choices = nullptr;
				if (Root->TryGetArrayField(TEXT("choices"), Choices) && Choices->Num() > 0)
				{
					const TSharedPtr<FJsonObject>* Msg = nullptr;
					if ((*Choices)[0]->AsObject()->TryGetObjectField(TEXT("message"), Msg))
					{
						bGood = (*Msg)->TryGetStringField(TEXT("content"), Content);
					}
				}
			}
		}
		if (!bGood)
		{
			Content = Resp.IsValid() ? FString::Printf(TEXT("HTTP %d"), Resp->GetResponseCode()) : FString(TEXT("応答なし"));
		}
		UE_LOG(LogTemp, Log, TEXT("CrewAI: reply in %.0f ms (%s): %s"), Ms, bGood ? TEXT("ok") : TEXT("failed"), *Content.Left(300));
		Done(bGood, Content, Ms);
		if (UCrewAISubsystem* S = Self.Get())
		{
			S->bBusy = false;
			if (S->Waiting.IsSet())
			{
				FPending Next = MoveTemp(S->Waiting.GetValue());
				S->Waiting.Reset();
				S->Send(MoveTemp(Next));
			}
			else if (S->FpsHolds == 0)
			{
				S->CapFrameRate(false);
			}
		}
	});
	R->ProcessRequest();
}
