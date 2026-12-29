#include "SumoLook.h"

namespace
{
// These are the names of the models. Art/wrestler has a script for each.
const TCHAR* const Heads[] = {TEXT("Block"), TEXT("Pear"), TEXT("Wedge"), TEXT("Loaf"), TEXT("Pebble"), TEXT("Anvil"),
	TEXT("Bean"), TEXT("Bulb")};
const TCHAR* const Bodies[] = {TEXT("BellyShirt"), TEXT("Overalls"), TEXT("Sailor"), TEXT("Tutu"), TEXT("Puffer"),
	TEXT("Robe")};
const TCHAR* const Shoes[] = {TEXT("Boots"), TEXT("Sneakers"), TEXT("Claws"), TEXT("Bunnies"), TEXT("Flippers"),
	TEXT("Skates")};

const TCHAR* const Skins[] = {TEXT("F6BD97"), TEXT("8A5638"), TEXT("FFD8BD"), TEXT("D1935F"), TEXT("5F3A28"),
	TEXT("C79A6B"), TEXT("9BD48A"), TEXT("8FB8F0")};
const TCHAR* const Hairs[] = {TEXT("4A2A1A"), TEXT("E86AA6"), TEXT("2A9D9A"), TEXT("22202C"), TEXT("C2492A"),
	TEXT("6A3FD0"), TEXT("F0B83A"), TEXT("E9E4DA")};

FLinearColor ToColor(const TCHAR* Code)
{
	return FLinearColor(FColor::FromHex(Code));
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
		return static_cast<int32>(ESumoDance::Count);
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

FString FSumoLook::ModelPath(ESumoPick Pick, int32 Choice)
{
	const auto Path = [](const TCHAR* Kind, const TCHAR* Name)
	{ return FString::Printf(TEXT("/Game/Art/SK_%s_%s.SK_%s_%s"), Kind, Name, Kind, Name); };
	switch (Pick)
	{
	case ESumoPick::Head:
		return Path(TEXT("Head"), Heads[Choice]);
	case ESumoPick::Body:
		return Path(TEXT("Body"), Bodies[Choice]);
	case ESumoPick::Shoes:
		return Path(TEXT("Shoes"), Shoes[Choice]);
	default:
		return FString();
	}
}
