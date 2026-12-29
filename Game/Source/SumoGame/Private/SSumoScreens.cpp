#include "SSumoScreens.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
constexpr float Width = 1920.0f;
constexpr float Height = 1080.0f;
constexpr float Side = 40.0f;

FSlateFontInfo Font(int32 Size)
{
	FSlateFontInfo Info = FCoreStyle::GetDefaultFontStyle("Bold", Size);
	// Readable on the ring as well as on the dark around it.
	Info.OutlineSettings = FFontOutlineSettings(FMath::Max(Size / 14, 2), FLinearColor(0.0f, 0.0f, 0.0f, 0.9f));
	return Info;
}

EVisibility VisibleIf(bool bVisible)
{
	return bVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}
}

void SSumoScreens::Construct(const FArguments& Args)
{
	SetVisibility(EVisibility::HitTestInvisible);

	ChildSlot
	[
		SNew(SScaleBox)
		.Stretch(EStretch::ScaleToFit)
		[
			SNew(SBox)
			.WidthOverride(Width)
			.HeightOverride(Height)
			[
				SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(Side, 24.0f)[MakeCorner(true)]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(Side, 24.0f)[MakeCorner(false)]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 24.0f)[MakeClock(false)]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 210.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						MakeLine(104, [this]() { return Screen.Title; }, []() { return FLinearColor(1.0f, 0.80f, 0.25f); })
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						MakeLine(32, [this]() { return Screen.Subtitle; })
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						MakeLine(60, [this]() { return Screen.Banner; }, [this]() { return Screen.BannerColor; })
					]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
					[
						MakeLine(32, [this]() { return Screen.BelowBanner; })
					]
				]
				+ SOverlay::Slot()[MakePauseMenu()]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 70.0f)
				[
					MakeLine(28, [this]() { return Screen.Hint; })
				]
			]
		]
	];
}

TSharedRef<SWidget> SSumoScreens::MakeLine(int32 Size, TFunction<FString()> Text, TFunction<FLinearColor()> Color)
{
	const TSharedRef<STextBlock> Line = SNew(STextBlock)
		.Font(Font(Size))
		.Justification(ETextJustify::Center)
		.Text_Lambda([Text]() { return FText::FromString(Text()); })
		.ColorAndOpacity_Lambda([Color]() { return FSlateColor(Color ? Color() : FLinearColor::White); })
		.Visibility_Lambda([Text]() { return VisibleIf(!Text().IsEmpty()); });
	Lines.Add(Line);
	return Line;
}

TSharedRef<SWidget> SSumoScreens::MakeCorner(bool bLeft)
{
	const TSharedRef<SHorizontalBox> Corner = SNew(SHorizontalBox);
	for (int32 Player = 0; Player < static_cast<int32>(sumo::kMostPlayers); ++Player)
	{
		Corner->AddSlot().AutoWidth()[MakeChip(Player, bLeft)];
	}
	if (bLeft)
	{
		Corner->AddSlot().AutoWidth().Padding(10.0f, 14.0f, 0.0f, 0.0f)[MakeClock(true)];
	}
	Corners.Add(Corner);
	return Corner;
}

TSharedRef<SWidget> SSumoScreens::MakeClock(bool bBench)
{
	// In the middle for two. With more, the bench is there.
	return MakeLine(44, [this, bBench]() { return (Screen.PlayersShown() > 2) == bBench ? Screen.Clock : FString(); });
}

TSharedRef<SWidget> SSumoScreens::MakeChip(int32 Player, bool bLeft)
{
	const auto Color = [this, Player]() { return Screen.Chips[Player].Color; };
	return SNew(SBox)
		.MinDesiredWidth(210.0f)
		.Visibility_Lambda([this, Player, bLeft]() { return VisibleIf(Screen.Chips[Player].bShow && Screen.IsOnTheLeft(Player) == bLeft); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 12.0f, 0.0f)
				[
					MakeLine(36, [this, Player]() { return Screen.Chips[Player].Name; }, Color)
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					MakeLine(60, [this, Player]() { return Screen.Chips[Player].Score; })
				]
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeLine(24, [this, Player]() { return Screen.Chips[Player].Below; }, Color)
			]
		];
}

TSharedRef<SWidget> SSumoScreens::MakePauseMenu()
{
	const TSharedRef<SVerticalBox> Items = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 40.0f)
		[
			MakeLine(72, []() { return FString(TEXT("Paused")); })
		];
	for (int32 Choice = 0; Choice < sumo::Session::kMostChoices; ++Choice)
	{
		Items->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 8.0f)
		[
			MakeLine(44, [this, Choice]()
			{
				// The arrows help anyone who can't see the color.
				const FString Name = Screen.Choices.IsValidIndex(Choice) ? Screen.Choices[Choice] : FString();
				return Choice == Screen.Chosen ? FString::Printf(TEXT("> %s <"), *Name) : Name;
			}, [this, Choice]()
			{
				return Choice == Screen.Chosen ? FLinearColor(1.0f, 0.80f, 0.25f) : FLinearColor(0.7f, 0.7f, 0.7f);
			})
		];
	}
	return SNew(SBorder)
		.Visibility_Lambda([this]() { return VisibleIf(!Screen.Choices.IsEmpty()); })
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.65f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			Items
		];
}

float SSumoScreens::MeasureCorner()
{
	SlatePrepass(1.0f);
	return Side + FMath::Max(Corners[0]->GetDesiredSize().X, Corners[1]->GetDesiredSize().X);
}

float SSumoScreens::MeasureWidest()
{
	float Widest = 2.0f * MeasureCorner();
	for (const TSharedRef<STextBlock>& Line : Lines)
	{
		if (Line->GetVisibility() != EVisibility::Collapsed)
		{
			Widest = FMath::Max(Widest, Line->GetDesiredSize().X);
		}
	}
	return Widest;
}
