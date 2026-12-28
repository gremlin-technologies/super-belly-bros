#pragma once

#include "CoreMinimal.h"

#include "sumo/Vec2.h"

// The core works in meters with whole numbers, Unreal in centimeters. These only read
// the core's numbers, for showing them.
namespace SumoUnits
{
constexpr double CentimetersPerMeter = 100.0;

inline double ToCentimeters(sumo::Fixed Meters)
{
	return Meters.Raw() * CentimetersPerMeter / sumo::Fixed::kOneRaw;
}

// A spot on the ring floor. The floor is at height 0.
inline FVector ToWorld(const sumo::Vec2& Meters)
{
	return FVector(ToCentimeters(Meters.x), ToCentimeters(Meters.y), 0.0);
}
}
