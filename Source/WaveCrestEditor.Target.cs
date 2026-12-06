using UnrealBuildTool;
using System.Collections.Generic;

public class WaveCrestEditorTarget : TargetRules
{
	public WaveCrestEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V7;
		IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_8;
		ExtraModuleNames.Add("MyProject");
	}
}
