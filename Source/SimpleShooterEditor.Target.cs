using UnrealBuildTool;

public class SimpleShooterEditorTarget : TargetRules
{
	public SimpleShooterEditorTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Editor;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.Add("SimpleShooter");
	}
}
