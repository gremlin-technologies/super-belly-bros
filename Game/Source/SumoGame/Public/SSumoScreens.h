#pragma once

#include "CoreMinimal.h"
#include "SumoInk.h"
#include "SumoScreen.h"
#include "Widgets/SCompoundWidget.h"

class SImage;
class STextBlock;

// Draws an FSumoScreen over the whole picture, in ink and marker. Everything is laid out on 1920 by
// 1080 and scaled to fit, so it looks the same on a small window and on a big television.
class SUMOGAME_API SSumoScreens : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SSumoScreens) {}
	SLATE_END_ARGS()

	void Construct(const FArguments& Args);

	void Show(const FSumoScreen& InScreen);
	const FSumoInk& GetInk() const { return Ink; }
	// How wide the widest line is, out of 1920. For checking that everything fits.
	float MeasureWidest();
	// How high the lists under the wrestlers are, and how wide the widest one, out of 1080 and 1920.
	FVector2f MeasureColumns();
	// How far the wider corner at the top reaches in from the side, out of 1920.
	float MeasureCorner();

private:
	using EPicture = FSumoInk::EPicture;
	using EStyle = FSumoInk::EStyle;

	// Something that jumps up when it changes, and settles.
	struct FPop
	{
		double Since = -1000.0;
		void Start();
		// How big it is now. Someone who looks away for a second misses nothing.
		float Size() const;
	};

	TSharedRef<SWidget> MakeLine(int32 Size, TFunction<FString()> Text, EStyle Style = EStyle::CutOut,
		TFunction<FLinearColor()> Color = nullptr);
	// Leans a little, in degrees, and jumps when that changes.
	TSharedRef<SWidget> MakeLoose(TSharedRef<SWidget> Inside, float Lean, const FPop* Pop = nullptr);
	TSharedRef<SWidget> MakePicture(TFunction<EPicture()> Picture, float Size, TFunction<bool()> Shows);
	// Paper with an ink edge.
	TSharedRef<SWidget> MakeCard(TSharedRef<SWidget> Inside, const FMargin& Padding, TFunction<bool()> Shows);
	TSharedRef<SWidget> MakeBursts(TFunction<const FSumoScreen::FBursts&()> Bursts, const FPop& Pop, float Size);
	TSharedRef<SWidget> MakeTitle();
	TSharedRef<SWidget> MakeChip(int32 Player, bool bLeft);
	TSharedRef<SWidget> MakeCorner(bool bLeft);
	TSharedRef<SWidget> MakeClock(bool bBench);
	TSharedRef<SWidget> MakeTags();
	TSharedRef<SWidget> MakePauseMenu();
	TSharedRef<SWidget> MakeColumn(int32 Seat);
	TSharedRef<SWidget> MakePick(int32 Seat, int32 Index);

	FSumoInk Ink;
	FSumoScreen Screen;
	FPop BannerPop;
	FPop BurstPops[sumo::kMostPlayers];
	FPop WinPops[sumo::kMostPlayers];
	TArray<TSharedRef<STextBlock>> Lines;
	TArray<TSharedRef<SWidget>> Corners;
	TArray<TSharedRef<SWidget>> Columns;
};
