using UnrealBuildTool;
using System.Collections.Generic;

public class AgeOfAetherTarget : TargetRules
{
	public AgeOfAetherTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.V8;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("AgeOfAether");
	}
}
