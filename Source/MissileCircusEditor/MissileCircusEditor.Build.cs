using UnrealBuildTool;

public class MissileCircusEditor : ModuleRules
{
	public MissileCircusEditor(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicIncludePaths.Add(ModuleDirectory);
		PrivateDependencyModuleNames.AddRange(new string[] {
			"Core", "CoreUObject", "Engine", "UnrealEd", "MaterialEditor", "AssetRegistry",
			"MeshDescription", "StaticMeshDescription", "MissileCircus"
		});
	}
}
