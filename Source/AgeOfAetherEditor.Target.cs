using UnrealBuildTool;
using System.Collections.Generic;

public class AgeOfAetherEditorTarget : TargetRules
{
	public AgeOfAetherEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("AgeOfAether");
	}
}
