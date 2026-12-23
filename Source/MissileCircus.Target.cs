using UnrealBuildTool;

public class MissileCircusTarget : TargetRules
{
	public MissileCircusTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "MissileCircus" });
	}
}
