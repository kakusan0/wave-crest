using UnrealBuildTool;

public class MyProject : ModuleRules
{
	public MyProject(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Each .cpp keeps its own anonymous-namespace constants (G, KnToMs, DataDir...), so compile files separately (no unity blobs).
		bUseUnity = false;

		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "UMG", "Water", "Niagara", "EnhancedInput", "RenderCore", "RHI", "OceanFFTShaders", "HTTP", "Json", "AudioCaptureCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "Slate", "SlateCore" });
	}
}
