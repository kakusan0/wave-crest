using UnrealBuildTool;

// Installer I-d: on a PC with no usable GPU the engine quits without a word. This module loads before the renderer
// (LoadingPhase EarliestPossible) and, if no DirectX 12 hardware GPU is found, tells the player and quits.
public class GpuCheck : ModuleRules
{
	public GpuCheck(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PrivateDependencyModuleNames.AddRange(new string[] { "Core" });
	}
}
