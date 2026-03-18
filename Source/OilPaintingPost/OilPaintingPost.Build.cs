using UnrealBuildTool;

public class OilPaintingPost : ModuleRules
{
	public OilPaintingPost(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(
			new[]
			{
				"Core",
				"Engine",
				"RenderCore",
				"RHI"
			}
		);

		PrivateDependencyModuleNames.AddRange(
			new[]
			{
				"CoreUObject",
				"Projects",
				"Renderer"
			}
		);

		// Register plugin shader directory
		// (OilPaintingPostModule will also call AddShaderSourceDirectoryMapping at runtime)
		PrivateIncludePaths.Add("OilPaintingPost/Private");
	}
}

