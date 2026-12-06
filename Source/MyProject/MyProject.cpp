#include "MyProject.h"
#include "Modules/ModuleManager.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
#include "Misc/Paths.h"

namespace
{
	// Installer I-0 (2026-12-06): the game was renamed MyProject -> WaveCrest, so a packaged build now keeps its saves in
	// %LOCALAPPDATA%/WaveCrest/Saved instead of %LOCALAPPDATA%/MyProject/Saved. On the first start, copy the old saves
	// (money, voyage, home port, weather) and the window settings across. The old folder is left as it is.
	void CopyOldSaves()
	{
		const FString NewSaved = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir());
		const FString OldSaved = FPaths::ConvertRelativePathToFull(
			FPaths::Combine(FPlatformProcess::UserSettingsDir(), TEXT("MyProject"), TEXT("Saved")));
		if (FPaths::IsSamePath(NewSaved, OldSaved))
		{
			return;
		}
		IFileManager& FM = IFileManager::Get();
		const FString OldGames = OldSaved / TEXT("SaveGames");
		const FString NewGames = NewSaved / TEXT("SaveGames");
		TArray<FString> Old;
		FM.FindFiles(Old, *(OldGames / TEXT("*.sav")), true, false);
		TArray<FString> Have;
		FM.FindFiles(Have, *(NewGames / TEXT("*.sav")), true, false);
		if (Old.Num() > 0 && Have.Num() == 0)
		{
			for (const FString& F : Old)
			{
				FM.Copy(*(NewGames / F), *(OldGames / F));
			}
			UE_LOG(LogTemp, Log, TEXT("SaveMigrate: copied %d saves from %s"), Old.Num(), *OldGames);
		}
		const FString OldUser = OldSaved / TEXT("Config/Windows/GameUserSettings.ini");
		const FString NewUser = NewSaved / TEXT("Config/Windows/GameUserSettings.ini");
		if (FM.FileExists(*OldUser) && !FM.FileExists(*NewUser))
		{
			FM.Copy(*NewUser, *OldUser);
		}
	}

	class FWaveCrestGameModule : public FDefaultGameModuleImpl
	{
	public:
		virtual void StartupModule() override
		{
#if !WITH_EDITOR
			CopyOldSaves();
#endif
		}
	};
}

IMPLEMENT_PRIMARY_GAME_MODULE(FWaveCrestGameModule, MyProject, "WaveCrest");
