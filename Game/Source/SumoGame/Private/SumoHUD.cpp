#include "SumoHUD.h"

#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/World.h"
#include "SumoGameMode.h"

void ASumoHUD::DrawHUD()
{
	Super::DrawHUD();

	const ASumoGameMode* Game = GetWorld()->GetAuthGameMode<ASumoGameMode>();
	if (!Game)
	{
		return;
	}
#if !UE_BUILD_SHIPPING
	DrawText(FString::Printf(TEXT("Feel: %s   F2 next   F1 sliders"), *Game->GetPresetName()), FLinearColor::White, 24.0f,
		Canvas->ClipY - 40.0f, GEngine->GetMediumFont());
#endif

	const FString Message = Game->GetLinkMessage();
	if (!Message.IsEmpty())
	{
		DrawText(Message, FLinearColor::Yellow, 24.0f, 48.0f, GEngine->GetLargeFont());
	}
	const FString Problem = Game->GetTuningProblem();
	if (!Problem.IsEmpty())
	{
		DrawText(Problem, FLinearColor::Yellow, 24.0f, 80.0f, GEngine->GetLargeFont());
	}
}
