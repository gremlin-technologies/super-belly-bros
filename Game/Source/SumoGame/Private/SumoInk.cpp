#include "SumoInk.h"

#include "Brushes/SlateRoundedBoxBrush.h"
#include "Engine/Texture2D.h"
#include "Fonts/CompositeFont.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Misc/Paths.h"
#include "Styling/CoreStyle.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumoInk, Log, All);

const FLinearColor FSumoInk::Ink = FLinearColor(FColor(28, 20, 32));
const FLinearColor FSumoInk::Paper = FLinearColor(FColor(255, 250, 240));
const FLinearColor FSumoInk::Gold = FLinearColor(FColor(255, 210, 63));

namespace
{
// The files are twice as big as they stand on a screen 1080 high.
constexpr float PixelsPerUnit = 2.0f;

int32 EdgeOf(int32 Size)
{
	return FMath::Max(FMath::RoundToInt32(Size / 9.0), 3);
}
}

FSumoInk::FSumoInk()
	: Card(FSlateRoundedBoxBrush(Paper, 20.0f, Ink, 5.0f, FVector2f(16.0f, 16.0f)))
	, Shadow(FSlateRoundedBoxBrush(Ink, 20.0f, Ink, 0.0f, FVector2f(16.0f, 16.0f)))
{
	const TCHAR* const Names[] = {TEXT("BurstEmpty"), TEXT("BurstFull"), TEXT("BurstMega"), TEXT("BellyEmpty"),
		TEXT("BellyFull"), TEXT("Clock"), TEXT("ClockHot"), TEXT("Marker"), TEXT("Blot"), TEXT("Title")};
	static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(EPicture::Count));
	for (int32 Index = 0; Index < static_cast<int32>(EPicture::Count); ++Index)
	{
		FSlateBrush& Picture = Pictures[Index];
		Picture.DrawAs = ESlateBrushDrawType::NoDrawType;
		const FString Path = Folder() / Names[Index] + TEXT(".png");
		UTexture2D* Texture = FImageUtils::ImportFileAsTexture2D(Path);
		if (!Texture)
		{
			UE_LOG(LogSumoInk, Error, TEXT("Sumo has no picture at %s."), *Path);
			bComplete = false;
			continue;
		}
		Textures.Emplace(Texture);
		Picture.SetResourceObject(Texture);
		Picture.ImageSize = FVector2f(Texture->GetSizeX(), Texture->GetSizeY()) / PixelsPerUnit;
		Picture.DrawAs = ESlateBrushDrawType::Image;
	}
	const FString Path = Folder() / TEXT("Ink.ttf");
	if (IFileManager::Get().FileExists(*Path))
	{
		Letters = MakeShared<FStandaloneCompositeFont>(NAME_None, Path, EFontHinting::None, EFontLoadingPolicy::LazyLoad);
	}
	else
	{
		UE_LOG(LogSumoInk, Error, TEXT("Sumo has no letters at %s."), *Path);
		bComplete = false;
	}
}

FString FSumoInk::Folder()
{
	return FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()) / TEXT("Screen");
}

FSlateFontInfo FSumoInk::GetFont(int32 Size, EStyle Style) const
{
	FSlateFontInfo Font = Letters ? FSlateFontInfo(Letters, static_cast<float>(Size))
		: FCoreStyle::GetDefaultFontStyle("Bold", Size);
	if (Style != EStyle::Plain)
	{
		Font.OutlineSettings = FFontOutlineSettings(EdgeOf(Size), Ink);
	}
	return Font;
}

FSlateFontInfo FSumoInk::GetPaperFont(int32 Size) const
{
	FSlateFontInfo Font = GetFont(Size, EStyle::Edged);
	Font.OutlineSettings = FFontOutlineSettings(FMath::RoundToInt32(1.8 * EdgeOf(Size)), Paper);
	return Font;
}
