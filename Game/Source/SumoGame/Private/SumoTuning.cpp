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

FSumoTuning::FSumoTuning(const FString& InFolder) : File(InFolder / TEXT("default.json"))
{
	Read();
}

bool FSumoTuning::Update(double Seconds)
{
	if (Seconds < NextLook)
	{
		return false;
	}
	NextLook = Seconds + SecondsBetweenLooks;
	return Read();
}

bool FSumoTuning::Read()
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *File, FILEREAD_Silent))
	{
		// Some editors remove a file for a moment while they save it. Forgetting what was
		// read makes the next look read it in full.
		LastRead.Reset();
		Problem = FString::Printf(TEXT("Can't read %s"), *File);
		return false;
	}
	if (Bytes == LastRead)
	{
		return false;
	}
	LastRead = Bytes;

	const std::string_view Text(reinterpret_cast<const char*>(Bytes.GetData()), Bytes.Num());
	std::vector<sumo::TuningEntry> Entries;
	std::string Error;
	if (!sumo::ParseTuningFile(Text, Entries, Error) || !sumo::ApplyTuning(Entries, Values, Error))
	{
		Problem = FString::Printf(TEXT("%s: %s. Still using the last good values"), *FPaths::GetCleanFilename(File),
			UTF8_TO_TCHAR(Error.c_str()));
		UE_LOG(LogSumoTuning, Warning, TEXT("%s"), *Problem);
		return false;
	}
	Problem.Reset();
	UE_LOG(LogSumoTuning, Display, TEXT("Sumo read its tuning from %s"), *File);
	return true;
}
