using UnrealBuildTool;

// Carries packets between the two players. SUMO-07 adds the direct link.
public class SumoNet : ModuleRules
{
	public SumoNet(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "SumoCore" });
	}
}
