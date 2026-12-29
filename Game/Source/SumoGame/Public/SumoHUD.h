#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "SumoHUD.generated.h"

// Says when something is wrong, and which preset is on. Everything a player looks at is in
// SSumoScreens.
UCLASS()
class SUMOGAME_API ASumoHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;
};
