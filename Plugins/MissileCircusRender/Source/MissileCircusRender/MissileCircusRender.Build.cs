using UnrealBuildTool;

public class MissileCircusRender : ModuleRules
{
	public MissileCircusRender(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "Engine" });
		PrivateDependencyModuleNames.AddRange(new string[] { "CoreUObject", "Projects", "RenderCore", "Renderer", "RHI" });
	}
}
