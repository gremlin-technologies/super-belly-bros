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
		string Tuning = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../Tuning"));
		foreach (string Source in Directory.GetFiles(Tuning, "*.json", SearchOption.AllDirectories))
		{
			RuntimeDependencies.Add("$(ProjectDir)/Tuning/" + Path.GetRelativePath(Tuning, Source).Replace('\\', '/'), Source,
				StagedFileType.NonUFS);
		}
		// The drawings and the letters for the screen. They aren't Unreal's own files, so a packaged game
		// only has them when it is told to.
		string Screen = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../Content/Screen"));
		foreach (string Source in Directory.GetFiles(Screen))
		{
			RuntimeDependencies.Add("$(ProjectDir)/Content/Screen/" + Path.GetFileName(Source), StagedFileType.NonUFS);
		}
	}
}
