#include "SumoTuning.h"

#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoTuning, Log, All);

namespace
{
constexpr double SecondsBetweenLooks = 0.25;
}

FString FSumoTuning::DefaultFolder()
{
	const FString Project = FPaths::ConvertRelativePathToFull(FPaths::ProjectDir());
	const FString InRepo = FPaths::ConvertRelativePathToFull(Project / TEXT("../Tuning"));
	return IFileManager::Get().DirectoryExists(*InRepo) ? InRepo : Project / TEXT("Tuning");
}

FSumoTuning::FSumoTuning(const FString& Folder)
{
	RulesFile.Path = Folder / TEXT("default.json");
	ShowFile.Path = Folder / TEXT("show.json");
	Read(RulesFile, Rules);
	Read(ShowFile, Show);
}

bool FSumoTuning::Update(double Seconds)
{
	if (Seconds < NextLook)
	{
		return false;
	}
	NextLook = Seconds + SecondsBetweenLooks;
	const bool bRules = Read(RulesFile, Rules);
	const bool bShow = Read(ShowFile, Show);
	return bRules || bShow;
}

FString FSumoTuning::GetProblem() const
{
	return RulesFile.Problem.IsEmpty() ? ShowFile.Problem : RulesFile.Problem;
}

template <typename FValues>
bool FSumoTuning::Read(FFile& File, FValues& Values)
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

	const std::string_view Text(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
	std::vector<sumo::TuningEntry> Entries;
	std::string Error;
	if (!sumo::ParseTuningFile(Text, Entries, Error) || !sumo::ApplyTuning(Entries, Values, Error))
	{
		File.Problem = FString::Printf(TEXT("%s: %s. Still using the last good values"), *FPaths::GetCleanFilename(File.Path),
			UTF8_TO_TCHAR(Error.c_str()));
		UE_LOG(LogSumoTuning, Warning, TEXT("%s"), *File.Problem);
		return false;
	}
	File.Problem.Reset();
	UE_LOG(LogSumoTuning, Display, TEXT("Sumo read its tuning from %s"), *File.Path);
	return true;
}
