using UnrealBuildTool;

// Carries packets between the two players.
public class SumoNet : ModuleRules
{
	public SumoNet(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		PublicDependencyModuleNames.AddRange(new string[] { "Core", "SumoCore" });
		PrivateDependencyModuleNames.Add("Sockets");
	}
}
