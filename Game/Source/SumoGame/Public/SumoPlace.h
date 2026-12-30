#pragma once

#include "CoreMinimal.h"

// The arenas to pick from. Art/arena has a script for each.
enum class ESumoPlace : uint8
{
	Hall,
	Cookie,
	Count,
};

namespace SumoPlace
{
// What the screen calls it.
SUMOGAME_API FString NameOf(ESumoPlace Place);
// What it's called in the names of its models, and when a pick is saved.
SUMOGAME_API FString IdOf(ESumoPlace Place);
// False when there's no such place, and then Place stays as it is.
SUMOGAME_API bool FromId(const FString& Id, ESumoPlace& Place);
// The one after it, or before it for -1.
SUMOGAME_API ESumoPlace Next(ESumoPlace Place, int32 By);
}
