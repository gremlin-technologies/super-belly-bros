using UnrealBuildTool;

public class SumoTarget : TargetRules
{
	public SumoTarget(TargetInfo Target) : base(Target)
	{
		Type = TargetType.Game;
		DefaultBuildSettings = BuildSettingsVersion.Latest;
		IncludeOrderVersion = EngineIncludeOrderVersion.Latest;
		ExtraModuleNames.AddRange(new string[] { "SumoCore", "SumoNet", "SumoGame" });
	}
}
