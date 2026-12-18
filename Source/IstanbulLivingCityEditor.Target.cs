using UnrealBuildTool;

public class IstanbulLivingCityEditorTarget : TargetRules
{
	public IstanbulLivingCityEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("IstanbulLivingCity");
	}
}
