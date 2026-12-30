#pragma once

#include "Animation/MorphTarget.h"
#include "CoreMinimal.h"

PRAGMA_DISABLE_DEPRECATION_WARNINGS
// How far each point goes for a shape, whichever way this engine hands that out.
template <typename MorphType, typename Visitor>
void VisitShape(const MorphType& Shape, Visitor&& Visit)
{
	if constexpr (requires(int32 Count) { Shape.GetMorphTargetDelta(0, Count)->SourceIdx; })
	{
		int32 Count = 0;
		const auto* Moves = Shape.GetMorphTargetDelta(0, Count);
		for (int32 Index = 0; Moves && Index < Count; ++Index)
		{
			Visit(Moves[Index].SourceIdx, FVector(Moves[Index].PositionDelta));
		}
	}
	else
	{
		for (const auto& Move : const_cast<MorphType&>(Shape).GetMorphLODModels()[0].Vertices)
		{
			Visit(Move.SourceIdx, FVector(Move.PositionDelta));
		}
	}
}
PRAGMA_ENABLE_DEPRECATION_WARNINGS
