#pragma once

#include "CoreMinimal.h"
#include "SumoScreen.h"
#include "Widgets/SCompoundWidget.h"

class STextBlock;

// Draws an FSumoScreen over the whole picture. Everything is laid out on 1920 by 1080 and scaled
// to fit, so it looks the same on a small window and on a big television.
class SUMOGAME_API SSumoScreens : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSumoScreens) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	void Show(const FSumoScreen& InScreen) { Screen = InScreen; }
	// How wide the widest line is, out of 1920. For checking that everything fits.
	float MeasureWidest();
	// How high the lists under the wrestlers are, and how wide the widest one, out of 1080 and 1920.
	FVector2f MeasureColumns();
	// How far the wider corner at the top reaches in from the side, out of 1920.
	float MeasureCorner();

private:
	TSharedRef<SWidget> MakeLine(int32 Size, TFunction<FString()> Text, TFunction<FLinearColor()> Color = nullptr);
	TSharedRef<SWidget> MakeChip(int32 Player, bool bLeft);
	TSharedRef<SWidget> MakeCorner(bool bLeft);
	TSharedRef<SWidget> MakeClock(bool bBench);
	TSharedRef<SWidget> MakePauseMenu();
	TSharedRef<SWidget> MakeColumn(int32 Seat);
	TSharedRef<SWidget> MakePick(int32 Seat, int32 Index);

	FSumoScreen Screen;
	TArray<TSharedRef<STextBlock>> Lines;
	TArray<TSharedRef<SWidget>> Corners;
	TArray<TSharedRef<SWidget>> Columns;
};
