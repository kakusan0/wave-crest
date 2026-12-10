// Installer stage I-b (2026-12-06) + portable app support (2026-12-10): where the AI crew pack lives.
// Paths in [CrewAI] / [CrewVoice] (DefaultGame.ini) may use %CREWAI% (the pack folder) and %INSTALLDIR% (the install folder,
// FPaths::RootDir() in a packaged build). The pack folder is, in order:
//   1. -CrewAIDir=<dir> on the command line
//   2. the first line of <Game>/CrewAIDir.txt
//   3. the first line of %PUBLIC%/WaveCrest/CrewAIDir.txt (visible even from itch.io app sandbox user)
//   4. %PUBLIC%/WaveCrest/CrewAI if that directory exists (default target of Install_CrewAI.bat)
//   5. the first line of %LOCALAPPDATA%/WaveCrest/CrewAIDir.txt
//   6. %LOCALAPPDATA%/WaveCrest/CrewAI if that directory exists
//   7. editor builds only: [CrewAI] PackDir in DefaultEditor.ini (a developer's own copy; not shipped)
//   8. <Game>/CrewAI
#pragma once

#include "CoreMinimal.h"
#include "HAL/PlatformMisc.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace CrewPaths
{
	inline FString GameDir()
	{
		return FPaths::ConvertRelativePathToFull(FPaths::RootDir());
	}

	inline FString ReadFirstLine(const FString& FilePath)
	{
		FString Text;
		if (FFileHelper::LoadFileToString(Text, *FilePath))
		{
			TArray<FString> Lines;
			Text.ParseIntoArrayLines(Lines, true);
			return Lines.Num() > 0 ? Lines[0].TrimStartAndEnd() : FString();
		}
		return FString();
	}

	inline FString PackDir()
	{
		FString Dir;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-CrewAIDir="), Dir) || Dir.IsEmpty())
		{
			Dir = ReadFirstLine(GameDir() / TEXT("CrewAIDir.txt"));
		}
		const FString PublicDir = FPlatformMisc::GetEnvironmentVariable(TEXT("PUBLIC"));
		if (Dir.IsEmpty() && !PublicDir.IsEmpty())
		{
			Dir = ReadFirstLine(PublicDir / TEXT("WaveCrest/CrewAIDir.txt"));
		}
		if (Dir.IsEmpty() && !PublicDir.IsEmpty())
		{
			const FString PubPack = PublicDir / TEXT("WaveCrest/CrewAI");
			if (FPaths::DirectoryExists(PubPack))
			{
				Dir = PubPack;
			}
		}
		const FString LocalApp = FPlatformMisc::GetEnvironmentVariable(TEXT("LOCALAPPDATA"));
		if (Dir.IsEmpty() && !LocalApp.IsEmpty())
		{
			Dir = ReadFirstLine(LocalApp / TEXT("WaveCrest/CrewAIDir.txt"));
		}
		if (Dir.IsEmpty() && !LocalApp.IsEmpty())
		{
			const FString UserPack = LocalApp / TEXT("WaveCrest/CrewAI");
			if (FPaths::DirectoryExists(UserPack))
			{
				Dir = UserPack;
			}
		}
#if WITH_EDITOR
		if (Dir.IsEmpty())
		{
			GConfig->GetString(TEXT("CrewAI"), TEXT("PackDir"), Dir, GEditorIni);
		}
#endif
		if (Dir.IsEmpty())
		{
			Dir = GameDir() / TEXT("CrewAI");
		}
		return FPaths::ConvertRelativePathToFull(Dir);
	}

	/** %CREWAI% and %INSTALLDIR% in a configured path. */
	inline FString Expand(const FString& In)
	{
		if (!In.Contains(TEXT("%")))
		{
			return In;
		}
		FString Out = In.Replace(TEXT("%CREWAI%"), *PackDir()).Replace(TEXT("%INSTALLDIR%"), *GameDir());
		FPaths::NormalizeFilename(Out);
		return Out;
	}

	/** The pack is there when its folder exists (a part of it may still be missing: the player can pick parts). */
	inline bool HasPack()
	{
		return FPaths::DirectoryExists(PackDir());
	}

	inline const TCHAR* NoPackText()
	{
		return TEXT("AI 乗員パックなし（同梱の Install_CrewAI.bat で追加できます）");
	}
}
