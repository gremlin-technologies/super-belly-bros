#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SumoHUD.generated.h"

// Shows ticks per second and the match's hash in a corner, for testing.
UCLASS()
class SUMOGAME_API ASumoHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	double MeasuredSince = 0.0;
	uint32 TickThen = 0;
	double TicksPerSecond = 0.0;
};
