#include "MyProject.h"
#include "Modules/ModuleManager.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"

namespace
{
	// v0.34 (2026-12-12, the user: 「セーブを全部やめる」): the game keeps no saves. The C++ systems no longer write any;
	// the cruise ship's Blueprint still keeps its loadout (weather, time, money) in a slot while the game runs, so the
	// save folder is emptied when the game starts and when it closes: every start is a fresh game.
	void ClearSaves(const TCHAR* When)
	{
		IFileManager& FM = IFileManager::Get();
		const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()) / TEXT("SaveGames");
		TArray<FString> Files;
		FM.FindFiles(Files, *(Dir / TEXT("*.sav*")), true, false);
		int32 N = 0;
		for (const FString& F : Files)
		{
			N += FM.Delete(*(Dir / F), false, true, true) ? 1 : 0;
		}
		if (N > 0)
		{
			UE_LOG(LogTemp, Log, TEXT("NoSaves: cleared %d save files (%s)"), N, When);
		}
	}

	class FWaveCrestGameModule : public FDefaultGameModuleImpl
	{
	public:
		virtual void StartupModule() override
		{
			ClearSaves(TEXT("start"));
		}
		virtual void ShutdownModule() override
		{
			ClearSaves(TEXT("close"));
		}
	};
}

IMPLEMENT_PRIMARY_GAME_MODULE(FWaveCrestGameModule, MyProject, "WaveCrest");
