#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SumoHUD.generated.h"

// Puts a name over each head, and says when something is wrong. The score and the menus are in
// SSumoScreens.
UCLASS()
class SUMOGAME_API ASumoHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

private:
	void DrawCentered(const FString& Text, float Top, float Middle, const FLinearColor& Color = FLinearColor::White);
};
