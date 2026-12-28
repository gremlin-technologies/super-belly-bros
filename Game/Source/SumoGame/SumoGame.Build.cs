using UnrealBuildTool;

// Runs matches and shows them. Reads the core's state and never writes to it.
public class SumoGame : ModuleRules
{
	public SumoGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "SumoCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "InputCore", "SumoNet" });
	}
}
