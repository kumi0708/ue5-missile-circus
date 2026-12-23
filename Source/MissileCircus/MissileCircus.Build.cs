using UnrealBuildTool;

public class MissileCircus : ModuleRules
{
	public MissileCircus(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PublicDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "InputCore", "RenderCore", "RHI", "Slate", "SlateCore",
			"CinematicCamera", "AudioMixer", "ApplicationCore", "Json", "ImageCore", "ImageWrapper", "MissileCircusRender"
		});
	}
}
