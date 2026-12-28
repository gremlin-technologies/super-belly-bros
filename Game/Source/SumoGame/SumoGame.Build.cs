using System.IO;
using UnrealBuildTool;

// Runs matches and shows them. Reads the core's state and never writes to it.
public class SumoGame : ModuleRules
{
	public SumoGame(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
		// Each file keeps its own small helpers, so they can't be glued into one.
		bUseUnity = false;
		PublicDependencyModuleNames.AddRange(new string[] { "ApplicationCore", "Core", "CoreUObject", "Engine", "InputCore", "Slate", "SlateCore", "SumoCore" });
		PrivateDependencyModuleNames.AddRange(new string[] { "SumoNet" });

		// Puts the tuning files in a packaged game, as loose files anyone can edit. The
		// build leaves a copy in Game/Tuning on the way.
		foreach (string Source in Directory.GetFiles(Path.Combine(ModuleDirectory, "../../../Tuning"), "*.json"))
		{
			RuntimeDependencies.Add("$(ProjectDir)/Tuning/" + Path.GetFileName(Source), Path.GetFullPath(Source),
				StagedFileType.NonUFS);
		}
	}
}
