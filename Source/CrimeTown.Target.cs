using UnrealBuildTool;

public class CrimeTownTarget : TargetRules
{
	public CrimeTownTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CrimeTown");
	}
}
