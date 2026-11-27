using UnrealBuildTool;

// Compute shaders for the FFT ocean. Loaded at PostConfigInit so the shader directory mapping exists before shaders compile.
public class OceanFFTShaders : ModuleRules
{
	public OceanFFTShaders(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "RenderCore", "RHI" });
		PrivateDependencyModuleNames.AddRange(new string[] { "CoreUObject", "Projects" });
	}
}
