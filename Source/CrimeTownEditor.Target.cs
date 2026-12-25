using UnrealBuildTool;

public class CrimeTownEditorTarget : TargetRules
{
	public CrimeTownEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("CrimeTown");
	}
}
