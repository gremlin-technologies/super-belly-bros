#include "SumoWardrobe.h"

#include "Misc/ConfigCacheIni.h"
#include "SumoShow.h"

#include "sumo/Seats.h"

namespace
{
const TCHAR* const SavedLooks = TEXT("SumoLooks");
const TCHAR* const SavedArena = TEXT("SumoArena");
const TCHAR* const SavedPlace = TEXT("Place");
// In centimeters.
constexpr double Apart = 200.0;
constexpr double CameraAway = 900.0;
constexpr double CameraHeight = 190.0;
// What the camera looks at. Low, so the wrestlers stand in the upper part of the picture.
constexpr double LookAtHeight = 42.0;
// The width of the picture where they stand, on a screen of 16 by 9.
constexpr double PictureWidth = 880.0;
constexpr double UsualAspect = 16.0 / 9.0;

FString KeyOf(int32 Device)
{
	return FString::Printf(TEXT("Device%d"), Device);
}
}

void FSumoWardrobe::Enter(int32 Device, int32 Seat)
{
	if (FPerson* Known = People.Find(Device))
	{
		Known->Line = ESumoPick::Head;
		return;
	}
	FPerson Person;
	Person.Look = FSumoLook::Starting(Seat);
	FString Saved;
	if (GConfig && GConfig->GetString(SavedLooks, *KeyOf(Device), Saved, GGameUserSettingsIni))
	{
		FromText(Saved, Person.Look);
	}
	People.Add(Device, Person);
}

void FSumoWardrobe::TakeOver(int32 Device, int32 From)
{
	const FPerson Person = {LookOf(From), ESumoPick::Head};
	People.Add(Device, Person);
}

bool FSumoWardrobe::Move(int32 Device, int32 Right, int32 Down)
{
	FPerson* Person = People.Find(Device);
	if (!Person)
	{
		return false;
	}
	constexpr int32 Lines = FSumoLook::PickCount + 1;
	Person->Line = static_cast<ESumoPick>(((static_cast<int32>(Person->Line) + Down) % Lines + Lines) % Lines);
	if (Person->Line == ESumoPick::Count)
	{
		Place = SumoPlace::Next(Place, Right);
		return false;
	}
	if (Right != 0)
	{
		Person->Look.Change(Person->Line, Right);
	}
	return Right != 0;
}

void FSumoWardrobe::Shuffle(int32 Device)
{
	if (FPerson* Person = People.Find(Device))
	{
		for (int32 Index = 0; Index < FSumoLook::PickCount; ++Index)
		{
			// Never the same as now, so every press shows.
			const ESumoPick Pick = static_cast<ESumoPick>(Index);
			Person->Look.Change(Pick, FMath::RandRange(1, FSumoLook::CountOf(Pick) - 1));
		}
	}
}

void FSumoWardrobe::Save(int32 Device) const
{
	if (GConfig && People.Contains(Device))
	{
		GConfig->SetString(SavedLooks, *KeyOf(Device), *ToText(LookOf(Device)), GGameUserSettingsIni);
		GConfig->SetString(SavedArena, SavedPlace, *SumoPlace::IdOf(Place), GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
}

void FSumoWardrobe::LoadPlace()
{
	FString Saved;
	if (GConfig && GConfig->GetString(SavedArena, SavedPlace, Saved, GGameUserSettingsIni))
	{
		SumoPlace::FromId(Saved, Place);
	}
}

const FSumoLook& FSumoWardrobe::LookOf(int32 Device) const
{
	static const FSumoLook Nobody;
	const FPerson* Person = People.Find(Device);
	return Person ? Person->Look : Nobody;
}

ESumoPick FSumoWardrobe::LineOf(int32 Device) const
{
	const FPerson* Person = People.Find(Device);
	return Person ? Person->Line : ESumoPick::Head;
}

FString FSumoWardrobe::ToText(const FSumoLook& Look)
{
	// The names, not the numbers, so a longer list doesn't dress anyone differently.
	TArray<FString> Names;
	for (int32 Index = 0; Index < FSumoLook::PickCount; ++Index)
	{
		const ESumoPick Pick = static_cast<ESumoPick>(Index);
		Names.Add(FSumoLook::IdOf(Pick, Look.Get(Pick)));
	}
	return FString::Join(Names, TEXT(" "));
}

bool FSumoWardrobe::FromText(const FString& Text, FSumoLook& Look)
{
	TArray<FString> Names;
	Text.ParseIntoArray(Names, TEXT(" "));
	if (Names.Num() != FSumoLook::PickCount)
	{
		return false;
	}
	FSumoLook Read;
	for (int32 Index = 0; Index < FSumoLook::PickCount; ++Index)
	{
		const ESumoPick Pick = static_cast<ESumoPick>(Index);
		int32 Choice = 0;
		while (Choice < FSumoLook::CountOf(Pick) && Names[Index] != FSumoLook::IdOf(Pick, Choice))
		{
			++Choice;
		}
		if (Choice == FSumoLook::CountOf(Pick))
		{
			return false;
		}
		Read.Picks[Index] = Choice;
	}
	Look = Read;
	return true;
}

FSumoPose FSumoWardrobe::Spot(int32 Seat)
{
	FSumoPose Pose;
	const double Middle = 0.5 * (static_cast<double>(sumo::Seats::kSeats) - 1.0);
	Pose.Location = FVector((Seat - Middle) * Apart, 0.0, 0.0);
	// A wrestler faces along X, and the camera is at Y.
	Pose.Rotation = FQuat(FVector(0.0, 0.0, 1.0), 0.5 * UE_DOUBLE_PI);
	return Pose;
}

FSumoCameraPose FSumoWardrobe::Camera(double Aspect)
{
	FSumoCameraPose Pose;
	Pose.Location = FVector(0.0, CameraAway, CameraHeight);
	Pose.Rotation = (FVector(0.0, 0.0, LookAtHeight) - Pose.Location).Rotation();
	// The lists keep to 16 by 9 in the middle of a wider screen, and the wrestlers have to stay
	// over them. A narrower screen shows more above and below.
	const double Wide = 0.5 * PictureWidth * FMath::Max(Aspect / UsualAspect, 1.0);
	const double Far = FMath::Sqrt(FMath::Square(CameraAway) + FMath::Square(CameraHeight - LookAtHeight));
	Pose.FieldOfView = 2.0 * FMath::RadiansToDegrees(FMath::Atan(Wide / Far));
	return Pose;
}
