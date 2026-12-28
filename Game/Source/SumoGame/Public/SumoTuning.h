#pragma once

#include "CoreMinimal.h"

#include "sumo/ShowTuning.h"
#include "sumo/TuningFile.h"

// The values in a Tuning folder. While the game runs it looks at the files again and
// again, so a saved change counts right away. A file with a mistake changes nothing.
class SUMOGAME_API FSumoTuning
{
public:
	// Next to the project in the repo, inside it in a packaged game.
	static FString DefaultFolder();

	// Reads the files for the first time.
	explicit FSumoTuning(const FString& Folder);

	// Looks at most four times a second. True when there are new values to use.
	bool Update(double Seconds);

	// What decides a match, from default.json.
	const sumo::SimTuning& GetRules() const { return Rules; }
	// What it looks and sounds like, from show.json.
	const sumo::ShowTuning& GetShow() const { return Show; }
	// What's wrong with the files, for whoever edited them, or nothing.
	FString GetProblem() const;

private:
	struct FFile
	{
		FString Path;
		TArray<uint8> LastRead;
		FString Problem;
	};

	template <typename FValues>
	static bool Read(FFile& File, FValues& Values);

	FFile RulesFile;
	FFile ShowFile;
	sumo::SimTuning Rules;
	sumo::ShowTuning Show;
	double NextLook = 0.0;
};
