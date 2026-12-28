#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SumoHUD.generated.h"

// Shows the score, and for testing the ticks per second and the match's hash in a corner.
UCLASS()
class SUMOGAME_API ASumoHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawCentered(const FString& Text, float Top, float Middle, const FLinearColor& Color = FLinearColor::White);

	double MeasuredSince = 0.0;
	uint32 TickThen = 0;
	double TicksPerSecond = 0.0;
};
