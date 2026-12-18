using UnrealBuildTool;

public class IstanbulLivingCityTarget : TargetRules
{
	public IstanbulLivingCityTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("IstanbulLivingCity");
	}
}
