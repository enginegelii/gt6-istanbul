using UnrealBuildTool;

public class IstanbulLivingCity : ModuleRules
{
	public IstanbulLivingCity(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicIncludePaths.Add(ModuleDirectory);

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"InputCore",
			"EnhancedInput",
			"GameplayTags",
			"SlateCore",
			"Landscape"
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"GeoReferencing"
		});
	}
}
