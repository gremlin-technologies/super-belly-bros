#include "SumoTuning.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoTuning, Log, All);

namespace
{
constexpr double SecondsBetweenLooks = 0.25;

FString ToText(const std::string& Text)
{
	return FString(UTF8_TO_TCHAR(Text.c_str()));
}

std::string_view ToView(const TArray<uint8>& Bytes)
{
	return std::string_view(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
}

double Number(sumo::Fixed Value)
{
	return static_cast<double>(Value.Raw()) / sumo::Fixed::kOneRaw;
}

// 1, 2 or 5 times a power of ten, so that a slider has 100 to 250 stops.
double RoundStep(double Range)
{
	const double Rough = FMath::Max(Range, 0.001) / 250.0;
	const double Power = FMath::Pow(10.0, FMath::FloorToDouble(FMath::LogX(10.0, Rough)));
	for (const double Times : {1.0, 2.0, 5.0})
	{
		if (Times * Power >= Rough * 0.999)
		{
			return Times * Power;
		}
	}
	return 10.0 * Power;
}

template <typename FList>
auto Find(FList& List, const std::string& Name) -> decltype(List.data())
{
	for (auto& One : List)
	{
		if (One.name == Name)
		{
			return &One;
		}
	}
	return nullptr;
}
}

FString FSumoTuning::DefaultFolder()
{
	const FString Project = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	const FString InRepo = FPaths::ConvertRelativePathToFull(Project / TEXT("../Tuning"));
	return IFileManager::Get().DirectoryExists(*InRepo) ? InRepo : Project / TEXT("Tuning");
}

FSumoTuning::FSumoTuning(const FString& InFolder) : Folder(InFolder)
{
	RulesFile.Path = Folder / TEXT("default.json");
	ShowFile.Path = Folder / TEXT("show.json");
	Read<sumo::SimTuning>(RulesFile);
	Read<sumo::ShowTuning>(ShowFile);
	Combine();
}

bool FSumoTuning::Update(double Seconds)
{
	if (Seconds < NextLook)
	{
		return false;
	}
	NextLook = Seconds + SecondsBetweenLooks;
	const bool bRules = Read<sumo::SimTuning>(RulesFile);
	const bool bShow = Read<sumo::ShowTuning>(ShowFile);
	const bool bPreset = ReadPreset();
	if (!bRules && !bShow && !bPreset)
	{
		return false;
	}
	Combine();
	return true;
}

FString FSumoTuning::GetProblem() const
{
	if (!RulesFile.Problem.IsEmpty())
	{
		return RulesFile.Problem;
	}
	return ShowFile.Problem.IsEmpty() ? PresetProblem : ShowFile.Problem;
}

template <typename FValues>
bool FSumoTuning::Read(FFile& File)
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File.Path, FILEREAD_Silent))
	{
		// Some editors remove a file for a moment while they save it. Forgetting what was
		// read makes the next look read it in full.
		File.LastRead.Reset();
		File.Problem = FString::Printf(TEXT("Can't read %s"), *File.Path);
		return false;
	}
	if (Bytes == File.LastRead)
	{
		return false;
	}
	File.LastRead = Bytes;

	std::vector<sumo::TuningEntry> Found;
	FValues Values;
	std::string Error;
	if (!sumo::ParseTuningFile(ToView(Bytes), Found, Error) || !sumo::ApplyTuning(Found, Values, Error))
	{
		File.Problem = FString::Printf(TEXT("%s: %s. Still using the last good values"),
			*FPaths::GetCleanFilename(File.Path), *ToText(Error));
		UE_LOG(LogSumoTuning, Warning, TEXT("%s"), *File.Problem);
		return false;
	}
	File.Entries = MoveTemp(Found);
	File.Problem.Reset();
	UE_LOG(LogSumoTuning, Display, TEXT("Sumo read its tuning from %s"), *File.Path);
	return true;
}

bool FSumoTuning::ReadPreset()
{
	if (Preset.IsEmpty())
	{
		return false;
	}
	TArray<uint8> Bytes;
	const FString File = Folder / TEXT("presets") / Preset + TEXT(".json");
	if (!FFileHelper::LoadFileToArray(Bytes, *File, FILEREAD_Silent) || Bytes == PresetLastRead)
	{
		return false;
	}
	PresetLastRead = Bytes;
	std::string Error;
	std::vector<sumo::PresetValue> Found;
	bool bGood = sumo::ParsePreset(ToView(Bytes), Found, Error);
	for (const sumo::PresetValue& One : Found)
	{
		const sumo::TuningEntry* Entry = Find(Entries, One.name);
		if (!Entry)
		{
			Error = "The game has no value called " + One.name;
			bGood = false;
		}
		else if (One.value < Entry->min || One.value > Entry->max)
		{
			Error = One.name + " has to be from " + sumo::FormatDecimal(Entry->min) + " to " +
				sumo::FormatDecimal(Entry->max);
			bGood = false;
		}
	}
	if (!bGood)
	{
		PresetProblem = FString::Printf(TEXT("%s.json: %s"), *Preset, *ToText(Error));
		UE_LOG(LogSumoTuning, Warning, TEXT("%s"), *PresetProblem);
		return false;
	}
	PresetProblem.Reset();
	PresetValues = MoveTemp(Found);
	return true;
}

void FSumoTuning::Combine()
{
	if (RulesFile.Entries.empty() || ShowFile.Entries.empty())
	{
		// One of the files was never good. Use what there is.
		std::string Ignored;
		sumo::ApplyTuning(RulesFile.Entries, Rules, Ignored);
		sumo::ApplyTuning(ShowFile.Entries, Show, Ignored);
		Entries.clear();
		return;
	}
	Entries = RulesFile.Entries;
	Entries.insert(Entries.end(), ShowFile.Entries.begin(), ShowFile.Entries.end());
	for (const std::vector<sumo::PresetValue>* Layer : {&PresetValues, &ByHand})
	{
		for (const sumo::PresetValue& One : *Layer)
		{
			if (sumo::TuningEntry* Entry = Find(Entries, One.name))
			{
				Entry->value = sumo::Clamp(One.value, Entry->min, Entry->max);
			}
		}
	}
	const auto Middle = Entries.begin() + static_cast<std::ptrdiff_t>(RulesFile.Entries.size());
	std::string Error;
	if (!sumo::ApplyTuning(std::vector<sumo::TuningEntry>(Entries.begin(), Middle), Rules, Error) ||
		!sumo::ApplyTuning(std::vector<sumo::TuningEntry>(Middle, Entries.end()), Show, Error))
	{
		UE_LOG(LogSumoTuning, Error, TEXT("%s"), *ToText(Error));
	}
}

void FSumoTuning::SetShare(int32 Entry, double Share)
{
	if (Entry < 0 || Entry >= static_cast<int32>(Entries.size()))
	{
		return;
	}
	const sumo::TuningEntry One = Entries[Entry];
	const double Least = Number(One.min);
	const double Most = Number(One.max);
	const double Step = RoundStep(Most - Least);
	const double Wanted = Least + FMath::Clamp(Share, 0.0, 1.0) * (Most - Least);
	// Through text, so it is exactly the number that the panel shows and a preset saves.
	const FString Text = FString::Printf(TEXT("%.4f"), FMath::RoundToDouble(Wanted / Step) * Step);
	sumo::Fixed Value;
	if (!sumo::ParseDecimal(TCHAR_TO_ANSI(*Text), Value))
	{
		return;
	}
	Value = sumo::Clamp(Value, One.min, One.max);
	if (sumo::PresetValue* Before = Find(ByHand, One.name))
	{
		Before->value = Value;
	}
	else
	{
		ByHand.push_back({One.name, Value});
	}
	Combine();
}

double FSumoTuning::GetShare(int32 Entry) const
{
	if (Entry < 0 || Entry >= static_cast<int32>(Entries.size()))
	{
		return 0.0;
	}
	const sumo::TuningEntry& One = Entries[Entry];
	return One.max > One.min ? Number(One.value - One.min) / Number(One.max - One.min) : 0.0;
}

bool FSumoTuning::IsChanged(int32 Entry) const
{
	if (Entry < 0 || Entry >= static_cast<int32>(Entries.size()))
	{
		return false;
	}
	const std::size_t Index = static_cast<std::size_t>(Entry);
	const std::size_t RuleCount = RulesFile.Entries.size();
	const sumo::TuningEntry& InFile =
		Index < RuleCount ? RulesFile.Entries[Index] : ShowFile.Entries[Index - RuleCount];
	return InFile.value != Entries[Index].value;
}

void FSumoTuning::NextPreset()
{
	TArray<FString> Names;
	IFileManager::Get().FindFiles(Names, *(Folder / TEXT("presets") / TEXT("*.json")), true, false);
	Names.Sort();
	const int32 Now = Names.IndexOfByKey(Preset + TEXT(".json"));
	// Without a preset Now is INDEX_NONE, one before the first.
	Preset = Names.IsValidIndex(Now + 1) ? FPaths::GetBaseFilename(Names[Now + 1]) : FString();
	PresetLastRead.Reset();
	PresetValues.clear();
	PresetProblem.Reset();
	ByHand.clear();
	ReadPreset();
	Combine();
}

FString FSumoTuning::GetPresetName() const
{
	return (Preset.IsEmpty() ? FString(TEXT("default")) : Preset) + (ByHand.empty() ? TEXT("") : TEXT("*"));
}

void FSumoTuning::Undo()
{
	ByHand.clear();
	Combine();
}

FString FSumoTuning::SavePreset()
{
	std::vector<sumo::PresetValue> Changes;
	for (int32 Index = 0; Index < static_cast<int32>(Entries.size()); ++Index)
	{
		if (IsChanged(Index))
		{
			Changes.push_back({Entries[Index].name, Entries[Index].value});
		}
	}
	// The first number that's free, so saving never replaces anything.
	const auto PathOf = [this](const FString& Name) { return Folder / TEXT("presets") / Name + TEXT(".json"); };
	FString Name;
	for (int32 Count = 1; Name.IsEmpty() || IFileManager::Get().FileExists(*PathOf(Name)); ++Count)
	{
		Name = FString::Printf(TEXT("mine-%d"), Count);
	}
	const FString Text = ToText(sumo::FormatPreset(Changes));
	if (!FFileHelper::SaveStringToFile(Text, *PathOf(Name), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		return FString();
	}
	Preset = Name;
	PresetLastRead.Reset();
	ByHand.clear();
	ReadPreset();
	Combine();
	return Name;
}

FString FSumoTuning::DescribeChanges() const
{
	FString Text = FString::Printf(TEXT("Preset: %s\n"), *GetPresetName());
	for (int32 Index = 0; Index < static_cast<int32>(Entries.size()); ++Index)
	{
		if (IsChanged(Index))
		{
			const sumo::TuningEntry& One = Entries[Index];
			Text += FString::Printf(TEXT("- %s: %s %s\n"), *ToText(One.name), *ToText(sumo::FormatDecimal(One.value)),
				*ToText(One.unit));
		}
	}
	return Text;
}
