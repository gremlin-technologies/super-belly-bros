#pragma once

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"
#include "Styling/SlateBrush.h"
#include "UObject/StrongObjectPtr.h"

class UTexture2D;
struct FCompositeFont;

// The drawings and the letters for the screen, read from Content/Screen. Art/screen makes them.
class SUMOGAME_API FSumoInk
{
public:
	enum class EPicture : uint8
	{
		// A perfect block, dodge or bump: still to earn, earned, and while a mega belly lasts.
		BurstEmpty,
		BurstFull,
		BurstMega,
		// A round to win, and one that is won.
		BellyEmpty,
		BellyFull,
		Clock,
		ClockHot,
		// Behind the line that is chosen.
		Marker,
		// White, to be dyed.
		Blot,
		// Behind the name of the game.
		Title,
		Count,
	};

	// How letters look on what is behind them.
	enum class EStyle : uint8
	{
		// Cut out of paper, so they read on anything.
		CutOut,
		// Only an ink edge, for on top of a drawing or a card.
		Edged,
		// Plain ink on a card.
		Plain,
	};

	FSumoInk();

	static FString Folder();
	// Whether every drawing and the letters are there.
	bool IsComplete() const { return bComplete; }
	const FSlateBrush* Get(EPicture Picture) const { return &Pictures[static_cast<int32>(Picture)]; }
	const FSlateBrush* GetCard() const { return &Card; }
	const FSlateBrush* GetShadow() const { return &Shadow; }
	// The letters, with nothing around them for Plain.
	FSlateFontInfo GetFont(int32 Size, EStyle Style) const;
	// What lies behind letters that are cut out.
	FSlateFontInfo GetPaperFont(int32 Size) const;

	static const FLinearColor Ink;
	static const FLinearColor Paper;
	static const FLinearColor Gold;

private:
	FSlateBrush Pictures[static_cast<int32>(EPicture::Count)];
	FSlateBrush Card;
	FSlateBrush Shadow;
	// Unreal would clean them up otherwise.
	TArray<TStrongObjectPtr<UTexture2D>> Textures;
	TSharedPtr<const FCompositeFont> Letters;
	bool bComplete = true;
};
