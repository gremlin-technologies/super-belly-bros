#pragma once

#include "CoreMinimal.h"

#include "sumo/ShowTuning.h"
#include "sumo/TuningFile.h"

// The values the game plays with, in three layers: the files in a Tuning folder, then a
// preset, then whatever was changed by hand in the panel.
//
// While the game runs it looks at the files again and again, so a saved change counts right
// away. A file with a mistake changes nothing.
class SUMOGAME_API FSumoTuning
{
public:
	// Next to the project in the repo, inside it in a packaged game.
	static FString DefaultFolder();

	// Reads the files for the first time.
	explicit FSumoTuning(const FString& InFolder);

	// Looks at most four times a second. True when there are new values to use.
	bool Update(double Seconds);

	// What decides a match, from default.json.
	const sumo::SimTuning& GetRules() const { return Rules; }
	// What it looks and sounds like, from show.json.
	const sumo::ShowTuning& GetShow() const { return Show; }
	// What's wrong with the files, for whoever edited them, or nothing.
	FString GetProblem() const;

	// Every value as it is now, with its group, range, unit and note.
	const std::vector<sumo::TuningEntry>& GetEntries() const { return Entries; }
	// Changes one by hand. Share goes from 0 at its least to 1 at its most, and lands on a
	// round number.
	void SetShare(int32 Entry, double Share);
	double GetShare(int32 Entry) const;
	bool IsChanged(int32 Entry) const;

	// The next preset in presets/, or none after the last. Drops changes made by hand.
	void NextPreset();
	// "default" without a preset, and with a star when something was changed by hand.
	FString GetPresetName() const;
	// Drops the changes made by hand.
	void Undo();
	// Saves everything that differs from the files as a preset of its own and switches to
	// it. Returns its name, or nothing when the file couldn't be written.
	FString SavePreset();
	// The same as text, for an issue.
	FString DescribeChanges() const;

private:
	struct FFile
	{
		FString Path;
		TArray<uint8> LastRead;
		std::vector<sumo::TuningEntry> Entries;
		FString Problem;
	};

	template <typename FValues>
	static bool Read(FFile& File);
	bool ReadPreset();
	// Puts the three layers together.
	void Combine();

	FString Folder;
	FFile RulesFile;
	FFile ShowFile;

	FString Preset;
	TArray<uint8> PresetLastRead;
	std::vector<sumo::PresetValue> PresetValues;
	FString PresetProblem;
	std::vector<sumo::PresetValue> ByHand;

	std::vector<sumo::TuningEntry> Entries;
	sumo::SimTuning Rules;
	sumo::ShowTuning Show;
	double NextLook = 0.0;
};
