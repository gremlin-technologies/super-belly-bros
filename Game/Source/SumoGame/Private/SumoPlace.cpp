#include "SumoPlace.h"

namespace
{
constexpr int32 PlaceCount = static_cast<int32>(ESumoPlace::Count);
}

FString SumoPlace::NameOf(ESumoPlace Place)
{
	return Place == ESumoPlace::Cookie ? TEXT("Milk and cookie") : TEXT("Basic ring");
}

FString SumoPlace::IdOf(ESumoPlace Place)
{
	return Place == ESumoPlace::Cookie ? TEXT("Cookie") : TEXT("Hall");
}

bool SumoPlace::FromId(const FString& Id, ESumoPlace& Place)
{
	for (int32 Index = 0; Index < PlaceCount; ++Index)
	{
		if (Id == IdOf(static_cast<ESumoPlace>(Index)))
		{
			Place = static_cast<ESumoPlace>(Index);
			return true;
		}
	}
	return false;
}

ESumoPlace SumoPlace::Next(ESumoPlace Place, int32 By)
{
	return static_cast<ESumoPlace>(((static_cast<int32>(Place) + By) % PlaceCount + PlaceCount) % PlaceCount);
}
