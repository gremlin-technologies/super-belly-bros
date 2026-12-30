#include "SSumoScreens.h"

#include "HAL/PlatformTime.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Images/SImage.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SConstraintCanvas.h"
#include "Widgets/Layout/SScaleBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
constexpr float Width = 1920.0f;
constexpr float Height = 1080.0f;
constexpr float Side = 34.0f;
// The wrestlers stand this far apart while they dress. FSumoWardrobe has the camera for it.
constexpr float ColumnWidth = 436.0f;
constexpr float ColumnInside = 408.0f;
// The most in a row, of the bursts and of the rounds to win.
constexpr int32 MostInRow = 5;
// How much bigger the score and the clock are when only two play.
constexpr float ForTwo = 1.35f;
const FLinearColor Faint = FLinearColor(FColor(104, 88, 110));

EVisibility VisibleIf(bool bVisible)
{
	return bVisible ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
}
}

void SSumoScreens::FPop::Start()
{
	Since = FPlatformTime::Seconds();
}

float SSumoScreens::FPop::Size() const
{
	const double Age = FPlatformTime::Seconds() - Since;
	return Age > 1.0 ? 1.0f : static_cast<float>(1.0 + 0.55 * FMath::Exp(-7.0 * Age) * FMath::Cos(22.0 * Age));
}

void SSumoScreens::Construct(const FArguments& Args)
{
	SetVisibility(EVisibility::HitTestInvisible);

	const TSharedRef<SWidget> Banner = MakeLoose(MakeLine(60, [this]() { return Screen.Banner; }, EStyle::CutOut,
		[this]() { return Screen.BannerColor; }), -2.0f, &BannerPop);
	const TSharedRef<SWidget> BelowBanner = MakeCard(MakeLine(24, [this]() { return Screen.BelowBanner; }, EStyle::Plain),
		FMargin(26.0f, 12.0f), [this]() { return !Screen.BelowBanner.IsEmpty(); });
	const TSharedRef<SWidget> Hint = MakeCard(MakeLine(22, [this]() { return Screen.Hint; }, EStyle::Plain),
		FMargin(26.0f, 10.0f), [this]() { return !Screen.Hint.IsEmpty(); });
	const TSharedRef<SWidget> Heading = MakeLoose(MakeLine(46, [this]() { return Screen.Heading; }, EStyle::CutOut,
		[]() { return FSumoInk::Gold; }), -1.5f);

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
				+ SOverlay::Slot()[MakeTags()]
				+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(Side, 18.0f)[MakeCorner(true)]
				+ SOverlay::Slot().HAlign(HAlign_Right).VAlign(VAlign_Top).Padding(Side, 18.0f)[MakeCorner(false)]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 12.0f)[MakeClock(false)]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 40.0f)[MakeTitle()]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 190.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Banner]
					+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 14.0f)[BelowBanner]
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Top).Padding(0.0f, 20.0f)[Heading]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 16.0f)
				[
					SNew(SHorizontalBox)
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[MakeColumn(0)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[MakeColumn(1)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[MakeColumn(2)]
					+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Top)[MakeColumn(3)]
				]
				+ SOverlay::Slot()[MakePauseMenu()]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0.0f, 0.0f, 0.0f, 48.0f)[Hint]
			]
		]
	];
}

void SSumoScreens::Show(const FSumoScreen& InScreen)
{
	if (InScreen.Banner != Screen.Banner && !InScreen.Banner.IsEmpty())
	{
		BannerPop.Start();
	}
	for (int32 Player = 0; Player < static_cast<int32>(sumo::kMostPlayers); ++Player)
	{
		const FSumoScreen::FChip& Now = InScreen.Chips[Player];
		const FSumoScreen::FChip& Before = Screen.Chips[Player];
		const bool bStarts = Now.Bursts.bMega && !Before.Bursts.bMega;
		if (bStarts || (!Now.Bursts.bMega && Now.Bursts.Earned() > Before.Bursts.Earned()))
		{
			BurstPops[Player].Start();
		}
		if (Now.Wins > Before.Wins)
		{
			WinPops[Player].Start();
		}
	}
	Screen = InScreen;
}

TSharedRef<SWidget> SSumoScreens::MakeLine(int32 Size, TFunction<FString()> Text, EStyle Style, TFunction<FLinearColor()> Color)
{
	const FLinearColor Usual = Style == EStyle::Plain ? FSumoInk::Ink : FSumoInk::Paper;
	const auto Make = [this, Text](const FSlateFontInfo& Font, TFunction<FLinearColor()> Now)
	{
		const TSharedRef<STextBlock> Line = SNew(STextBlock)
			.Font(Font)
			.Justification(ETextJustify::Center)
			.Text_Lambda([Text]() { return FText::FromString(Text()); })
			.ColorAndOpacity_Lambda([Now]() { return FSlateColor(Now()); })
			.Visibility_Lambda([Text]() { return VisibleIf(!Text().IsEmpty()); });
		Lines.Add(Line);
		return Line;
	};
	const TSharedRef<STextBlock> Front = Make(Ink.GetFont(Size, Style), [Color, Usual]() { return Color ? Color() : Usual; });
	if (Style != EStyle::CutOut)
	{
		return Front;
	}
	return SNew(SOverlay)
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Make(Ink.GetPaperFont(Size), []() { return FSumoInk::Paper; })]
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)[Front];
}

TSharedRef<SWidget> SSumoScreens::MakeLoose(TSharedRef<SWidget> Inside, float Lean, const FPop* Pop)
{
	return SNew(SBox)
		.RenderTransformPivot(FVector2D(0.5, 0.5))
		.RenderTransform_Lambda([Lean, Pop]() -> TOptional<FSlateRenderTransform>
		{
			const float Size = Pop ? Pop->Size() : 1.0f;
			return FSlateRenderTransform(Size).Concatenate(FSlateRenderTransform(FQuat2D(FMath::DegreesToRadians(Lean))));
		})
		[
			Inside
		];
}

TSharedRef<SWidget> SSumoScreens::MakePicture(TFunction<EPicture()> Picture, float Size, TFunction<bool()> Shows)
{
	return SNew(SBox)
		.WidthOverride(Size)
		.HeightOverride(Size)
		.Visibility_Lambda([Shows]() { return VisibleIf(Shows()); })
		[
			SNew(SImage).Image_Lambda([this, Picture]() { return Ink.Get(Picture()); })
		];
}

TSharedRef<SWidget> SSumoScreens::MakeCard(TSharedRef<SWidget> Inside, const FMargin& Padding, TFunction<bool()> Shows)
{
	return SNew(SOverlay)
		.Visibility_Lambda([Shows]() { return VisibleIf(Shows()); })
		+ SOverlay::Slot().Padding(7.0f, 8.0f, 0.0f, 0.0f)
		[
			SNew(SImage).Image(Ink.GetShadow())
		]
		+ SOverlay::Slot().Padding(0.0f, 0.0f, 7.0f, 8.0f)
		[
			SNew(SBorder)
			.BorderImage(Ink.GetCard())
			.Padding(Padding)
			.HAlign(HAlign_Fill)
			[
				Inside
			]
		];
}

TSharedRef<SWidget> SSumoScreens::MakeBursts(TFunction<const FSumoScreen::FBursts&()> Bursts, const FPop& Pop, float Size)
{
	const TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Index = 0; Index < MostInRow; ++Index)
	{
		const auto Share = [Bursts, Index]() { return Bursts().Full.IsValidIndex(Index) ? Bursts().Full[Index] : 0.0f; };
		const auto Shows = [Bursts, Index]() { return Bursts().Full.IsValidIndex(Index); };
		// An empty one stays behind, so everyone sees how many are left.
		const TSharedRef<SWidget> Empty = MakePicture([]() { return EPicture::BurstEmpty; }, Size, Shows);
		const TSharedRef<SWidget> Full = MakePicture([Bursts]() { return Bursts().bMega ? EPicture::BurstMega : EPicture::BurstFull; },
			Size, [Share]() { return Share() > 0.0f; });
		Full->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		Full->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda(
			[Bursts, Share, Index, &Pop]() -> TOptional<FSlateRenderTransform>
			{
				// The last one earned jumps, and all of them when a mega belly starts. Then they shrink one by one.
				const bool bJumps = Bursts().bMega || Index == Bursts().Earned() - 1;
				const float Left = Bursts().bMega ? 0.35f + 0.65f * Share() : 1.0f;
				return FSlateRenderTransform((bJumps ? Pop.Size() : 1.0f) * Left);
			}));
		Row->AddSlot().AutoWidth()
		[
			SNew(SOverlay)
			+ SOverlay::Slot()[Empty]
			+ SOverlay::Slot()[Full]
		];
	}
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center)[MakeLine(24, [Bursts]() { return Bursts().Count; })];
	return Row;
}

TSharedRef<SWidget> SSumoScreens::MakeTitle()
{
	const auto Shows = [this]() { return VisibleIf(!Screen.Title.IsEmpty()); };
	return SNew(SVerticalBox)
		.Visibility_Lambda(Shows)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			MakeLoose(SNew(SOverlay)
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
				[
					SNew(SImage).Image(Ink.Get(EPicture::Title))
				]
				+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f, 0.0f, 0.0f, 12.0f)
				[
					MakeLine(86, [this]() { return Screen.Title; }, EStyle::Edged)
				], -3.0f)
		]
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 6.0f)
		[
			MakeCard(MakeLine(24, [this]() { return Screen.Subtitle; }, EStyle::Plain), FMargin(26.0f, 12.0f),
				[this]() { return !Screen.Subtitle.IsEmpty(); })
		];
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
		Corner->AddSlot().AutoWidth()[MakeClock(true)];
	}
	// Two have more room, so theirs is bigger.
	const TSharedRef<SWidget> Scaled = SNew(SScaleBox)
		.Stretch(EStretch::UserSpecified)
		.HAlign(bLeft ? HAlign_Left : HAlign_Right)
		.VAlign(VAlign_Top)
		.UserSpecifiedScale_Lambda([this]() { return Screen.PlayersShown() > 2 ? 1.0f : ForTwo; })
		[
			Corner
		];
	Corners.Add(Scaled);
	return Scaled;
}

TSharedRef<SWidget> SSumoScreens::MakeClock(bool bBench)
{
	// In the middle for two. With more, the bench is there.
	const auto Shows = [this, bBench]() { return (Screen.PlayersShown() > 2) == bBench && !Screen.Clock.IsEmpty(); };
	const float Size = bBench ? 1.0f : ForTwo;
	return SNew(SOverlay)
		.Visibility_Lambda([Shows]() { return VisibleIf(Shows()); })
		+ SOverlay::Slot()
		[
			SNew(SBox).WidthOverride(128.0f * Size).HeightOverride(119.0f * Size)
			[
				SNew(SImage).Image_Lambda([this]() { return Ink.Get(Screen.bClockHot ? EPicture::ClockHot : EPicture::Clock); })
			]
		]
		// The face of the clock is a bit below its middle.
		+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(0.0f, 14.0f * Size, 0.0f, 0.0f)
		[
			MakeLine(FMath::RoundToInt32(30.0f * Size), [this]() { return Screen.Clock; }, EStyle::Plain)
		];
}

TSharedRef<SWidget> SSumoScreens::MakeChip(int32 Player, bool bLeft)
{
	const auto Chip = [this, Player]() -> const FSumoScreen::FChip& { return Screen.Chips[Player]; };
	const TSharedRef<SHorizontalBox> Score = SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 6.0f, 0.0f)
		[
			MakeLine(34, [Chip]() { return Chip().Name; }, EStyle::CutOut, [Chip]() { return Chip().Color; })
		];
	for (int32 Round = 0; Round < MostInRow; ++Round)
	{
		const TSharedRef<SWidget> Belly = MakePicture([Chip, Round]() { return Round < Chip().Wins ? EPicture::BellyFull : EPicture::BellyEmpty; },
			40.0f, [Chip, Round]() { return Round < Chip().Goal; });
		Belly->SetRenderTransformPivot(FVector2D(0.5, 0.5));
		Belly->SetRenderTransform(TAttribute<TOptional<FSlateRenderTransform>>::CreateLambda(
			[this, Chip, Round, Player]() -> TOptional<FSlateRenderTransform>
			{
				return FSlateRenderTransform(Round == Chip().Wins - 1 ? WinPops[Player].Size() : 1.0f);
			}));
		Score->AddSlot().AutoWidth().VAlign(VAlign_Center)[Belly];
	}
	Score->AddSlot().AutoWidth().VAlign(VAlign_Center)
	[
		MakeLine(40, [Chip]() { return Chip().Goal > 0 ? FString() : Chip().Score; })
	];
	return SNew(SBox)
		.MinDesiredWidth(200.0f)
		.Visibility_Lambda([this, Chip, Player, bLeft]() { return VisibleIf(Chip().bShow && Screen.IsOnTheLeft(Player) == bLeft); })
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[Score]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeBursts([Chip]() -> const FSumoScreen::FBursts& { return Chip().Bursts; }, BurstPops[Player], 54.0f)
			]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
			[
				MakeCard(MakeLine(15, [Chip]() { return Chip().Below; }, EStyle::Plain), FMargin(14.0f, 8.0f),
					[Chip]() { return !Chip().Below.IsEmpty(); })
			]
		];
}

TSharedRef<SWidget> SSumoScreens::MakeTags()
{
	const TSharedRef<SConstraintCanvas> Canvas = SNew(SConstraintCanvas);
	for (int32 Player = 0; Player < static_cast<int32>(sumo::kMostPlayers); ++Player)
	{
		const auto Tag = [this, Player]() -> const FSumoScreen::FTag& { return Screen.Tags[Player]; };
		const auto HasBursts = [Tag]() { return !Tag().Bursts.Full.IsEmpty(); };
		Canvas->AddSlot()
			.AutoSize(true)
			.Alignment(FVector2D(0.5, 0.5))
			.Offset(TAttribute<FMargin>::CreateLambda([Tag]() { return FMargin(Tag().Spot.X, Tag().Spot.Y, 0.0f, 0.0f); }))
			[
				SNew(SVerticalBox)
				.Visibility_Lambda([Tag]() { return VisibleIf(Tag().bShow); })
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					MakeLine(28, [Tag, HasBursts]() { return HasBursts() ? FString() : Tag().Name; }, EStyle::CutOut,
						[Tag]() { return Tag().Color; })
				]
				+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
				[
					MakeBursts([Tag]() -> const FSumoScreen::FBursts& { return Tag().Bursts; }, BurstPops[Player], 50.0f)
				]
			];
	}
	return Canvas;
}

TSharedRef<SWidget> SSumoScreens::MakePauseMenu()
{
	const auto Shows = [this]() { return !Screen.Choices.IsEmpty(); };
	const TSharedRef<SVerticalBox> Items = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 0.0f, 0.0f, 22.0f)
		[
			MakeLoose(MakeLine(64, []() { return FString(TEXT("Paused")); }, EStyle::Edged, []() { return FSumoInk::Gold; }), -2.0f)
		];
	for (int32 Choice = 0; Choice < sumo::Session::kMostChoices; ++Choice)
	{
		const auto IsChosen = [this, Choice]() { return Choice == Screen.Chosen && Screen.Choices.IsValidIndex(Choice); };
		Items->AddSlot().AutoHeight().Padding(0.0f, 3.0f)
		[
			SNew(SOverlay)
			+ SOverlay::Slot()
			[
				SNew(SImage)
				.Image(Ink.Get(EPicture::Marker))
				.Visibility_Lambda([IsChosen]() { return VisibleIf(IsChosen()); })
			]
			// A burst on the left helps anyone who can't see the color.
			+ SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Center).Padding(4.0f, 0.0f)
			[
				MakePicture([]() { return EPicture::BurstFull; }, 52.0f, IsChosen)
			]
			+ SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(66.0f, 8.0f)
			[
				MakeLine(32, [this, Choice]() { return Screen.Choices.IsValidIndex(Choice) ? Screen.Choices[Choice] : FString(); },
					EStyle::Plain)
			]
		];
	}
	return SNew(SBorder)
		.Visibility_Lambda([Shows]() { return VisibleIf(Shows()); })
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.01f, 0.008f, 0.015f, 0.55f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			MakeCard(Items, FMargin(48.0f, 30.0f, 48.0f, 34.0f), Shows)
		];
}

TSharedRef<SWidget> SSumoScreens::MakeColumn(int32 Seat)
{
	static_assert(sumo::kMostPlayers == 4, "The row of columns has four");
	const auto Column = [this, Seat]() -> const FSumoScreen::FColumn& { return Screen.Columns[Seat]; };
	const TSharedRef<SVerticalBox> Items = SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
		[
			MakeLine(26, [Column]() { return Column().Name; }, EStyle::Edged, [Column]() { return Column().Color; })
		];
	// What a wrestler looks like, and the arena under it.
	for (int32 Index = 0; Index < FSumoLook::PickCount + 1; ++Index)
	{
		Items->AddSlot().AutoHeight().Padding(0.0f, 1.5f)[MakePick(Seat, Index)];
	}
	Items->AddSlot().AutoHeight().HAlign(HAlign_Center).Padding(0.0f, 4.0f, 0.0f, 0.0f)
	[
		MakeLine(15, [Column]() { return Column().Below; }, EStyle::Plain, []() { return Faint; })
	];
	const TSharedRef<SWidget> Card = MakeCard(Items, FMargin(14.0f, 6.0f), [Column]() { return Column().bShow; });
	Columns.Add(Card);
	// An empty one keeps its place, or the others would no longer be under their wrestlers.
	return SNew(SBox)
		.WidthOverride(ColumnWidth)
		.Padding(FMargin(0.5f * (ColumnWidth - ColumnInside), 0.0f))
		.Visibility_Lambda([this]() { return VisibleIf(!Screen.Heading.IsEmpty()); })
		[
			Card
		];
}

TSharedRef<SWidget> SSumoScreens::MakePick(int32 Seat, int32 Index)
{
	const auto Line = [this, Seat, Index]() -> const FSumoScreen::FLine*
	{
		const FSumoScreen::FColumn& Column = Screen.Columns[Seat];
		return Column.Lines.IsValidIndex(Index) ? &Column.Lines[Index] : nullptr;
	};
	return SNew(SOverlay)
		.Visibility_Lambda([Line]() { return VisibleIf(Line() != nullptr); })
		+ SOverlay::Slot()
		[
			SNew(SImage)
			.Image(Ink.Get(EPicture::Marker))
			.Visibility_Lambda([Line]() { return VisibleIf(Line() && Line()->bChosen); })
			.DesiredSizeOverride(FVector2D::ZeroVector)
		]
		+ SOverlay::Slot().Padding(8.0f, 0.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox)
				.WidthOverride(80.0f)
				.HAlign(HAlign_Left)
				[
					MakeLine(15, [Line]() { return Line() ? Line()->Title : FString(); }, EStyle::Plain)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).HAlign(HAlign_Center).VAlign(VAlign_Center)
			[
				SNew(SHorizontalBox)
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)
				[
					SNew(SBox)
					.WidthOverride(50.0f)
					.HeightOverride(25.0f)
					.Visibility_Lambda([Line]() { return VisibleIf(Line() && Line()->bSwatch); })
					[
						SNew(SImage)
						.Image(Ink.Get(EPicture::Blot))
						.ColorAndOpacity_Lambda([Line]() { return FSlateColor(Line() ? Line()->Swatch : FLinearColor::White); })
					]
				]
				+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
				[
					// The arrows help anyone who can't see the color, and say which way to push.
					MakeLine(17, [Line]()
					{
						return !Line() ? FString() : Line()->bChosen ? FString::Printf(TEXT("< %s >"), *Line()->Choice) : Line()->Choice;
					}, EStyle::Plain)
				]
			]
		];
}

FVector2f SSumoScreens::MeasureColumns()
{
	SlatePrepass(1.0f);
	FVector2f Most(0.0f, 0.0f);
	for (const TSharedRef<SWidget>& Column : Columns)
	{
		Most = FVector2f::Max(Most, FVector2f(Column->GetDesiredSize()));
	}
	return Most;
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
