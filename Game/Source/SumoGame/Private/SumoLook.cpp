#include "SumoLook.h"

namespace
{
struct FChoice
{
	// The name of the model, or of the dance.
	const TCHAR* Id;
	const TCHAR* Name;
};

// Art/wrestler has a script for each.
const FChoice Heads[] = {{TEXT("Block"), TEXT("Quiff")}, {TEXT("Pear"), TEXT("Puffs")}, {TEXT("Wedge"), TEXT("Palm tree")},
	{TEXT("Loaf"), TEXT("One hair")}, {TEXT("Pebble"), TEXT("Waves")}, {TEXT("Anvil"), TEXT("Spikes")},
	{TEXT("Bean"), TEXT("Bowl cut")}, {TEXT("Bulb"), TEXT("Curls")}};
const FChoice Bodies[] = {{TEXT("BellyShirt"), TEXT("Belly shirt")}, {TEXT("Overalls"), TEXT("Overalls")},
	{TEXT("Sailor"), TEXT("Stripes")}, {TEXT("Tutu"), TEXT("Tutu")}, {TEXT("Puffer"), TEXT("Puffer vest")},
	{TEXT("Robe"), TEXT("Bathrobe")}};
const FChoice Shoes[] = {{TEXT("Boots"), TEXT("Big boots")}, {TEXT("Sneakers"), TEXT("Sneakers")},
	{TEXT("Claws"), TEXT("Monster feet")}, {TEXT("Bunnies"), TEXT("Bunny slippers")}, {TEXT("Flippers"), TEXT("Flippers")},
	{TEXT("Skates"), TEXT("Roller skates")}};
// In the order of ESumoDance.
const FChoice Dances[] = {{TEXT("Pump"), TEXT("Fist pump")}, {TEXT("Drum"), TEXT("Belly drum")},
	{TEXT("Chicken"), TEXT("Chicken")}, {TEXT("Twist"), TEXT("Twist")}};
static_assert(UE_ARRAY_COUNT(Dances) == static_cast<int32>(ESumoDance::Count));

const TCHAR* const Skins[] = {TEXT("F6BD97"), TEXT("8A5638"), TEXT("FFD8BD"), TEXT("D1935F"), TEXT("5F3A28"),
	TEXT("C79A6B"), TEXT("9BD48A"), TEXT("8FB8F0")};
const TCHAR* const Hairs[] = {TEXT("4A2A1A"), TEXT("E86AA6"), TEXT("2A9D9A"), TEXT("22202C"), TEXT("C2492A"),
	TEXT("6A3FD0"), TEXT("F0B83A"), TEXT("E9E4DA")};

FLinearColor ToColor(const TCHAR* Code)
{
	return FLinearColor(FColor::FromHex(Code));
}

// Nothing for a color.
const FChoice* Find(ESumoPick Pick, int32 Choice)
{
	switch (Pick)
	{
	case ESumoPick::Head:
		return &Heads[Choice];
	case ESumoPick::Body:
		return &Bodies[Choice];
	case ESumoPick::Shoes:
		return &Shoes[Choice];
	case ESumoPick::Dance:
		return &Dances[Choice];
	default:
		return nullptr;
	}
}
}

int32 FSumoLook::CountOf(ESumoPick Pick)
{
	switch (Pick)
	{
	case ESumoPick::Head:
		return UE_ARRAY_COUNT(Heads);
	case ESumoPick::Body:
		return UE_ARRAY_COUNT(Bodies);
	case ESumoPick::Shoes:
		return UE_ARRAY_COUNT(Shoes);
	case ESumoPick::Skin:
		return UE_ARRAY_COUNT(Skins);
	case ESumoPick::Hair:
		return UE_ARRAY_COUNT(Hairs);
	case ESumoPick::Dance:
		return UE_ARRAY_COUNT(Dances);
	case ESumoPick::Count:
		break;
	}
	return 1;
}

void FSumoLook::Change(ESumoPick Pick, int32 By)
{
	const int32 Count = CountOf(Pick);
	int32& Now = Picks[static_cast<int32>(Pick)];
	Now = ((Now + By) % Count + Count) % Count;
}

FLinearColor FSumoLook::GetSkin() const
{
	return ToColor(Skins[Get(ESumoPick::Skin)]);
}

FLinearColor FSumoLook::GetHair() const
{
	return ToColor(Hairs[Get(ESumoPick::Hair)]);
}

double FSumoLook::GetClothes() const
{
	constexpr double Thick[] = {2.5, 4.6, 2.5, 4.0, 7.5, 5.8};
	static_assert(UE_ARRAY_COUNT(Thick) == UE_ARRAY_COUNT(Bodies), "One for each body");
	return Thick[Get(ESumoPick::Body)];
}

double FSumoLook::GetSleeves() const
{
	constexpr double Thick[] = {0.0, 0.0, 4.2, 0.0, 0.0, 6.4};
	static_assert(UE_ARRAY_COUNT(Thick) == UE_ARRAY_COUNT(Bodies), "One for each body");
	return Thick[Get(ESumoPick::Body)];
}

FSumoLook FSumoLook::Starting(int32 Seat)
{
	// The lists start with four that go well together, so every seat takes its own.
	FSumoLook Look;
	for (int32 Index = 0; Index < PickCount; ++Index)
	{
		Look.Picks[Index] = Seat % CountOf(static_cast<ESumoPick>(Index));
	}
	return Look;
}

bool FSumoLook::operator==(const FSumoLook& Other) const
{
	for (int32 Index = 0; Index < PickCount; ++Index)
	{
		if (Picks[Index] != Other.Picks[Index])
		{
			return false;
		}
	}
	return true;
}

FString FSumoLook::NameOf(ESumoPick Pick, int32 Choice)
{
	const FChoice* Found = Find(Pick, Choice);
	return Found ? FString(Found->Name) : FString::Printf(TEXT("%d of %d"), Choice + 1, CountOf(Pick));
}

FString FSumoLook::TitleOf(ESumoPick Pick)
{
	static const TCHAR* const Titles[] = {TEXT("Head"), TEXT("Body"), TEXT("Shoes"), TEXT("Skin"), TEXT("Hair"), TEXT("Dance")};
	static_assert(UE_ARRAY_COUNT(Titles) == PickCount);
	return Titles[static_cast<int32>(Pick)];
}

FString FSumoLook::IdOf(ESumoPick Pick, int32 Choice)
{
	const FChoice* Found = Find(Pick, Choice);
	return Found ? FString(Found->Id) : FString((Pick == ESumoPick::Skin ? Skins : Hairs)[Choice]);
}

FString FSumoLook::ModelPath(ESumoPick Pick, int32 Choice)
{
	const TCHAR* Kind = Pick == ESumoPick::Head ? TEXT("Head") : (Pick == ESumoPick::Body ? TEXT("Body") : TEXT("Shoes"));
	const FString Name = FString::Printf(TEXT("SK_%s_%s"), Kind, *IdOf(Pick, Choice));
	return FString::Printf(TEXT("/Game/Art/%s.%s"), *Name, *Name);
}
