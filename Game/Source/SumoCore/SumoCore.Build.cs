using System.IO;
using UnrealBuildTool;

// Compiles the plain C++ core in /Core for Unreal. The code stays there; this module
// only points at it.
public class SumoCore : ModuleRules
{
	public SumoCore(ReadOnlyTargetRules Target) : base(Target)
	{
		// The core's files must build exactly as they do without Unreal.
		PCHUsage = PCHUsageMode.NoPCHs;
		bUseUnity = false;

		PublicDependencyModuleNames.Add("Core");
		PublicIncludePaths.Add(Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../Core/include")));
		PublicDefinitions.Add("SUMO_API=SUMOCORE_API");
	}
}
