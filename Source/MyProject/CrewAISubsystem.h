#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "HAL/PlatformProcess.h"
#include "Containers/Ticker.h"
#include "CrewAISubsystem.generated.h"

/**
 * Phase 21c: the local AI behind the submarine's crew. Starts llama.cpp's llama-server as a child process when the
 * submarine is taken over (stopped with the game), waits until the model is loaded, and sends chat requests to it
 * (OpenAI-compatible /v1/chat/completions, the reply bound by a JSON schema). Nothing leaves this computer.
 *
 * Settings: Config/DefaultGame.ini [CrewAI] Server (llama-server.exe; empty = search PATH), Model (GGUF path), Port,
 * GpuLayers, Context, TimeoutS, CapFps (the game's frame rate limit while the AI is thinking, so the game and the model
 * share the GPU; 0 = none). Command line: -AICrew=off, -AICrewUrl=http://host:port (use a server already running,
 * start none), -AICrewModel=<gguf>.
 */
UCLASS()
class MYPROJECT_API UCrewAISubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	static UCrewAISubsystem* Get(const UObject* WorldContext);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	enum class EState : uint8 { Off, Starting, Ready, Failed };

	/** start (or find) the server; harmless when it is already up */
	void EnsureStarted();
	EState GetState() const { return State; }
	bool IsReady() const { return State == EState::Ready; }
	/** others that share the GPU (speech recognition) hold the same frame-rate cap while they work */
	void HoldFrameRate(bool bOn);
	/** 「AI：準備よし」 etc., for the crew to say */
	FString StateText() const;

	/** One chat turn. Done runs on the game thread: bOk, the reply's content (JSON text), milliseconds taken.
	 *  Only one request is in flight; a newer one replaces a waiting one (the old one gets bOk = false). */
	void Chat(const FString& System, const FString& User, const FString& JsonSchema, TFunction<void(bool, const FString&, double)> Done);
	bool IsBusy() const { return bBusy; }
	/** the system prompt and schema the game will use: sent once as soon as the model is loaded, so the server keeps
	 *  them in its cache and the first real order does not wait for the long prompt to be read */
	void SetWarmup(const FString& System, const FString& JsonSchema) { WarmSystem = System; WarmSchema = JsonSchema; }

private:
	bool bEnabled = true;
	bool bOwnServer = true;      // false with -AICrewUrl: someone else runs it
	FString Url;                 // http://127.0.0.1:<port>
	FString ServerExe;
	FString ModelPath;
	int32 Port = 8471;
	int32 GpuLayers = 99;
	int32 Context = 4096;
	float TimeoutS = 20.f;
	float CapFps = 60.f;
	float SavedMaxFps = -1.f;    // t.MaxFPS before the cap (-1 = not capped now)
	void CapFrameRate(bool bOn);
	int32 FpsHolds = 0;
	FString WarmSystem, WarmSchema;

	EState State = EState::Off;
	FString FailReason;
	FProcHandle Proc;
	double StartT = 0.0;
	FTSTicker::FDelegateHandle HealthTick;
	bool bHealthPending = false;
	bool PollHealth(float);

	bool bBusy = false;
	struct FPending
	{
		FString Body;
		TFunction<void(bool, const FString&, double)> Done;
	};
	TOptional<FPending> Waiting;
	void Send(FPending&& P);

	FString FindServerExe() const;
};
