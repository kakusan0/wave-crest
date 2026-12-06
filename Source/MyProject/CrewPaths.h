// Installer stage I-b (2026-12-06): where the AI crew pack lives.
// Paths in [CrewAI] / [CrewVoice] (DefaultGame.ini) may use %CREWAI% (the pack folder) and %INSTALLDIR% (the install folder,
// FPaths::RootDir() in a packaged build). The pack folder is, in order:
//   1. -CrewAIDir=<dir> on the command line
//   2. the first line of <Game>/CrewAIDir.txt (the installer writes it when the pack goes somewhere else)
//   3. editor builds only: [CrewAI] PackDir in DefaultEditor.ini (a developer's own copy; not shipped)
//   4. <Game>/CrewAI
#pragma once

#include "CoreMinimal.h"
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

	inline FString PackDir()
	{
		FString Dir;
		if (!FParse::Value(FCommandLine::Get(), TEXT("-CrewAIDir="), Dir) || Dir.IsEmpty())
		{
			FString Text;
			if (FFileHelper::LoadFileToString(Text, *(GameDir() / TEXT("CrewAIDir.txt"))))
			{
				TArray<FString> Lines;
				Text.ParseIntoArrayLines(Lines, true);
				Dir = Lines.Num() > 0 ? Lines[0].TrimStartAndEnd() : FString();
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
		return TEXT("AI 乗員パックなし（インストーラで追加できます）");
	}
}
