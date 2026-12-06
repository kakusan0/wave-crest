#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"
#include "HAL/CriticalSection.h"
#include "Containers/Ticker.h"
#include "AudioCaptureCore.h"
#include "CrewVoiceSubsystem.generated.h"

class USoundWaveProcedural;

/**
 * Phase 21e: the crew's ears and voices. Everything stays on this computer.
 *  - Ears: the captain holds Q and speaks; the microphone is open only while Q is held (and closed 10 s after the
 *    last use). The sound goes to whisper.cpp's whisper-server (Whisper large-v3-turbo), which writes it down.
 *    Misheard words of the orders are then put back by their reading (CrewMath::FixByReading; the reading comes from
 *    the speech engine's own Japanese analysis).
 *  - Voices: AivisSpeech Engine (VOICEVOX-style HTTP API) reads each crew line in that crew member's voice; lines are
 *    played one after another, stale ones are dropped, and common lines are cached.
 * Both servers are started hidden when the submarine is taken over and stopped with the game.
 *
 * Settings: Config/DefaultGame.ini [CrewVoice] WhisperServer, WhisperModel, WhisperPort, AivisEngine, AivisPort,
 * Prompt (words for the recogniser), +Voice=<role>:<voice name>:<pitch>:<speed>, Volume. Command line: -CrewVoice=off.
 */
UCLASS()
class MYPROJECT_API UCrewVoiceSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UCrewVoiceSubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** start both servers (or find them already running); harmless when they are up */
	void EnsureStarted();
	bool CanHear() const { return bEarsReady; }
	/** the recogniser and its model are installed (installer I-b: they come with the AI crew pack) */
	bool HasEars() const { return FPaths::FileExists(WhisperExe) && FPaths::FileExists(WhisperModel); }
	bool CanSpeak() const { return bVoiceReady && Styles.Num() > 0; }
	FString StateText() const;

	// ------------------------------------------------------------------ ears
	/** opens the microphone (if needed) and starts keeping what it hears */
	bool StartListening();
	bool IsListening() const { return bListening; }
	/** stops after a short tail, writes the words down and puts back misheard order words:
	 *  Done(bOk, heard text, fixed text, milliseconds from release to text) */
	void StopListening(TFunction<void(bool, const FString&, const FString&, double)> Done);
	/** the same for a sound already recorded (16 kHz mono floats), e.g. Crew.Hear <wav> */
	void HearSamples(TArray<float>&& Mono16k, TFunction<void(bool, const FString&, const FString&, double)> Done);
	/** WAV file bytes (PCM 16-bit, any rate and channels) to 16 kHz mono floats */
	static bool DecodeWav(const TArray<uint8>& Bytes, TArray<float>& OutMono16k);

	// ------------------------------------------------------------------ voices
	/** says a crew member's line (Role: 副長, 操舵員, ソナー員, 水雷員, 潜舵員, 機関員, 艦長AI) */
	void Speak(const FString& Role, const FString& Text, const UObject* WorldContext);

private:
	bool bEnabled = true;
	FString WhisperExe, WhisperModel, AivisExe, Prompt;
	int32 WhisperPort = 8472;
	int32 AivisPort = 10101;
	float Volume = 1.f;
	FString WhisperUrl, AivisUrl;

	FProcHandle WhisperProc, AivisProc;
	bool bStarted = false;
	bool bEarsReady = false;
	bool bVoiceReady = false;
	bool bHealthPending[2] = { false, false };
	double StartT = 0.0;
	FTSTicker::FDelegateHandle HealthTick;
	bool PollHealth(float);
	void LoadSpeakers();

	// role -> voice
	struct FRoleVoice { FString Name; float Pitch = 0.f; float Speed = 1.f; int64 Style = -1; };
	TMap<FString, FRoleVoice> Roles;
	TMap<FString, int64> Styles;   // voice name -> first style id
	int64 AnyStyle = -1;

	// microphone (the capture callback runs on another thread)
	TUniquePtr<Audio::FAudioCapture> Capture;
	FCriticalSection CaptureLock;
	TArray<float> Heard;           // mono at CaptureRate while listening
	TArray<float> PreRoll;         // the last 0.4 s before Q, while the stream is open
	int32 CaptureRate = 48000;
	bool bListening = false;
	double LastUseT = 0.0;
	FTSTicker::FDelegateHandle MicTick;
	bool TickMic(float);
	void CloseMic();

	void Recognise(TArray<float>&& Mono16k, double T0, TFunction<void(bool, const FString&, const FString&, double)> Done);
	void FixHeard(const FString& Text, TFunction<void(const FString&)> Done);

	// speaking: in order, one at a time
	struct FLine
	{
		FString Text;
		int64 Style = -1;
		float Pitch = 0.f;
		float Speed = 1.f;
		double QueuedT = 0.0;
		bool bReady = false;
		bool bFailed = false;
		bool bWarm = false;        // only for the cache, not played
		FString Role;
		TArray<uint8> Wav;
	};
	TArray<TSharedPtr<FLine>> Lines;
	bool bSynthBusy = false;
	int32 Hearing = 0;          // orders being recognised: the engine is kept free for their readings, the GPU for whisper
	int32 SpeakerTries = 0;
	/** crew voice models (.aivmx) that the game installs into the engine when it does not have them */
	FString VoiceModelsDir;
	bool bInstallTried = false;
	void InstallVoices();
	double PlayEndT = 0.0;
	TWeakObjectPtr<UWorld> PlayWorld;
	TMap<FString, TArray<uint8>> Cache;
	UPROPERTY(Transient) TArray<TObjectPtr<USoundWaveProcedural>> Playing;
	FTSTicker::FDelegateHandle SpeakTick;
	bool TickSpeak(float);
	void PumpSynth();
	void Warm();
	static FString SpokenText(const FString& Line);
};
