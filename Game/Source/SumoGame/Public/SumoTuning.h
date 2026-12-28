#pragma once

#include "CoreMinimal.h"

#include "sumo/TuningFile.h"

// The values in a Tuning folder. While the game runs it looks at the files again and
// again, so a saved change counts right away. A file with a mistake changes nothing.
class SUMOGAME_API FSumoTuning
{
public:
	// Next to the project in the repo, inside it in a packaged game.
	static FString DefaultFolder();

	// Reads the files for the first time.
	explicit FSumoTuning(const FString& InFolder);

	// Looks at most four times a second. True when there are new values to use.
	bool Update(double Seconds);

	const sumo::SimTuning& GetValues() const { return Values; }
	// What's wrong with the files, for whoever edited them, or nothing.
	const FString& GetProblem() const { return Problem; }

private:
	bool Read();

	FString File;
	TArray<uint8> LastRead;
	sumo::SimTuning Values;
	FString Problem;
	double NextLook = 0.0;
};
