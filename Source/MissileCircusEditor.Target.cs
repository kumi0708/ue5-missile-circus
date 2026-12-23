using UnrealBuildTool;

public class MissileCircusEditorTarget : TargetRules
{
	public MissileCircusEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "MissileCircus","MissileCircusEditor" });
	}
}
