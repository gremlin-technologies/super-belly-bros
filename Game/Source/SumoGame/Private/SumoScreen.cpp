#include "SumoScreen.h"

#include "SumoControls.h"
#include "SumoWardrobe.h"
#include "SumoWrestler.h"

namespace
{
constexpr uint32 GoTicks = 45;
constexpr uint32 HintTicks = 4 * sumo::kTicksPerSecond;
const TCHAR* const HowToPlay =
	TEXT("Belly: hold to charge, let go to launch\nBlock: tap as they hit you, or with a direction to dodge");

uint32 ToSeconds(uint32 Ticks)
{
	return (Ticks + sumo::kTicksPerSecond - 1) / sumo::kTicksPerSecond;
}

FString BothButtons(int32 Device)
{
	return FString::Printf(TEXT("Belly: %s\nBlock: %s"), *FSumoScreen::ButtonName(Device), *FSumoScreen::GuardName(Device));
}

FString ChoiceName(sumo::Session::Choice Choice)
{
	switch (Choice)
	{
	case sumo::Session::Choice::kResume:
		return TEXT("Keep playing");
	case sumo::Session::Choice::kWithout:
		return TEXT("Go on without whoever left");
	case sumo::Session::Choice::kRestart:
		return TEXT("Start the match over");
	case sumo::Session::Choice::kDress:
		return TEXT("Change wrestlers");
	case sumo::Session::Choice::kTitle:
		return TEXT("Back to the title");
	case sumo::Session::Choice::kQuit:
		return TEXT("Quit the game");
	}
	return FString();
}

// The buttons that can still join, the keys first.
FString WaysToJoin(const sumo::Seats& Seats, const TCHAR* Between)
{
	FString Buttons;
	for (const int32 Keys : {FSumoControls::LeftKeys, FSumoControls::RightKeys})
	{
		if (Seats.SeatOf(Keys) == sumo::Seats::kSeats)
		{
			Buttons += FSumoScreen::ButtonName(Keys) + Between;
		}
	}
	return Buttons;
}

void DescribeDressing(FSumoScreen& Screen, const sumo::Seats& Seats, const FSumoWardrobe& Wardrobe)
{
	const int32 Here = static_cast<int32>(Seats.Count());
	Screen.Heading = TEXT("Dress your wrestler");
	for (int32 Player = 0; Player < Here; ++Player)
	{
		FSumoScreen::FColumn& Column = Screen.Columns[Player];
		Column.bShow = true;
		Column.Name = Screen.Chips[Player].Name;
		Column.Color = Screen.Chips[Player].Color;
		const int32 Device = Seats.DeviceOf(Player);
		if (Seats.IsReady(Player))
		{
			Column.Name += TEXT("  Ready!");
			Column.Below = FString::Printf(TEXT("%s: change it"), *FSumoScreen::MenuName(Device));
			continue;
		}
		const FSumoLook& Look = Wardrobe.LookOf(Device);
		for (int32 Index = 0; Index < FSumoLook::PickCount; ++Index)
		{
			const ESumoPick Pick = static_cast<ESumoPick>(Index);
			FSumoScreen::FLine& Line = Column.Lines.AddDefaulted_GetRef();
			Line.Title = FSumoLook::TitleOf(Pick);
			Line.Choice = FSumoLook::NameOf(Pick, Look.Get(Pick));
			Line.bChosen = Wardrobe.LineOf(Device) == Pick;
			Line.bSwatch = Pick == ESumoPick::Skin || Pick == ESumoPick::Hair;
			Line.Swatch = Pick == ESumoPick::Skin ? Look.GetSkin() : Look.GetHair();
		}
		Column.Below = FString::Printf(TEXT("%s: ready\n%s: surprise me"), *FSumoScreen::ButtonName(Device),
			*FSumoScreen::GuardName(Device));
	}
	if (Here < static_cast<int32>(sumo::Seats::kSeats))
	{
		FSumoScreen::FColumn& Next = Screen.Columns[Here];
		Next.bShow = true;
		Next.Name = TEXT("Join in");
		Next.Below = WaysToJoin(Seats, TEXT("\n")) + TEXT("Bottom button\non a controller");
	}
}

void DescribeJoining(FSumoScreen& Screen, const sumo::Session& Session)
{
	const sumo::Seats& Seats = Session.GetSeats();
	const uint32 Here = Seats.Count();
	for (uint32 Player = 0; Player < Here; ++Player)
	{
		Screen.Chips[Player].bShow = true;
		Screen.Chips[Player].Below = BothButtons(Seats.DeviceOf(Player));
	}
	if (Here == 0)
	{
		Screen.Title = TEXT("SUPER BELLY BROS");
		Screen.Subtitle = TEXT("Bump them out of the ring. Two to four players, one couch");
	}
	else if (Session.StartsIn() > 0)
	{
		Screen.Banner = FString::Printf(TEXT("Starts in %u"), ToSeconds(Session.StartsIn()));
		Screen.BelowBanner = HowToPlay;
	}
	else
	{
		Screen.Banner = TEXT("One more to start");
		Screen.BelowBanner = HowToPlay;
	}

	if (Seats.IsFull())
	{
		return;
	}
	const FString Buttons = WaysToJoin(Seats, TEXT(", "));
	Screen.Hint = Buttons.IsEmpty() ? FString(TEXT("Join: the bottom button on a controller"))
		: FString::Printf(TEXT("Join: %sor the bottom button on a controller"), *Buttons);
	if (Here > 0)
	{
		Screen.Hint += TEXT(".   Change your wrestler: Esc, Backspace or Menu");
	}
}

void DescribeMatch(FSumoScreen& Screen, const sumo::Session& Session, const sumo::SimState& State,
	const sumo::SimTuning& Rules)
{
	const sumo::Seats& Seats = Session.GetSeats();
	const uint32 Goal = sumo::WinsNeeded(State.players, Rules);
	int32 Standing = INDEX_NONE;
	uint32 Rounds = 0;
	for (int32 Player = 0; Player < static_cast<int32>(State.players); ++Player)
	{
		Screen.Chips[Player].bShow = true;
		Screen.Chips[Player].Score = FString::FromInt(static_cast<int32>(State.wrestlers[Player].wins));
		Rounds += State.wrestlers[Player].wins;
		Standing = State.wrestlers[Player].out == 0 ? Player : Standing;
	}
	const uint32 Needed = sumo::PerfectsNeeded(Rules);
	const uint32 Whole = sumo::RidiculousTicks(Rules);
	for (int32 Player = 0; Player < static_cast<int32>(State.players); ++Player)
	{
		const sumo::Wrestler& Wrestler = State.wrestlers[Player];
		if (Wrestler.ridiculous > 0)
		{
			Screen.Chips[Player].Below = FString::Printf(TEXT("Ridiculous! %u"), ToSeconds(Wrestler.ridiculous));
		}
		else if (Needed > 0)
		{
			Screen.Chips[Player].Below = FString::Printf(TEXT("Perfect: %u of %u"), Wrestler.perfects, Needed);
		}
	}
	const bool bFirstRound = Goal > 0 && Rounds == 0;
	if (bFirstRound && State.reset == 0 && State.clock < HintTicks)
	{
		for (int32 Player = 0; Player < static_cast<int32>(State.players); ++Player)
		{
			Screen.Chips[Player].Below = BothButtons(Seats.DeviceOf(Player));
		}
		Screen.BelowBanner = HowToPlay;
	}

	// For a second from the first launch of it.
	int32 Unleashed = INDEX_NONE;
	for (int32 Player = 0; Player < static_cast<int32>(State.players); ++Player)
	{
		const uint32 Left = State.wrestlers[Player].ridiculous;
		Unleashed = Left < Whole && Left + sumo::kTicksPerSecond > Whole ? Player : Unleashed;
	}

	const sumo::Ring Ring = sumo::RingNow(State, Rules);
	if (Seats.AnyoneUnplugged())
	{
		int32 Missing = 0;
		while (!Seats.IsUnplugged(Missing))
		{
			++Missing;
		}
		Screen.Banner = FString::Printf(TEXT("P%d's controller is unplugged"), Missing + 1);
		Screen.BelowBanner = TEXT("Plug it in, press belly on another one, or use the menu");
	}
	else if (State.won_by > 0)
	{
		const int32 Champion = static_cast<int32>(State.won_by) - 1;
		Screen.Banner = FString::Printf(TEXT("P%d wins the match!"), Champion + 1);
		Screen.BannerColor = FSumoScreen::TextColor(Champion);
		if (State.reset == 0)
		{
			Screen.BelowBanner = TEXT("Belly button for a rematch");
			Screen.Hint = Seats.IsFull() ? TEXT("Esc or Menu to stop")
				: TEXT("Someone new? Press your belly button to join.  Esc or Menu to stop");
			for (int32 Player = 0; Player < static_cast<int32>(State.players); ++Player)
			{
				const bool bReady = (State.ready >> Player & 1u) != 0;
				Screen.Chips[Player].Below = bReady ? FString(TEXT("Ready!")) : FSumoScreen::ButtonName(Seats.DeviceOf(Player));
			}
		}
	}
	else if (State.countdown > 0)
	{
		Screen.Banner = bFirstRound ? FString::Printf(TEXT("First to %u wins"), Goal) : FString(TEXT("Ready?"));
	}
	else if (State.reset > 0)
	{
		Screen.Banner = Standing == INDEX_NONE ? FString(TEXT("Same moment! Again"))
			: FString::Printf(TEXT("P%d wins the round"), Standing + 1);
		Screen.BannerColor = Standing == INDEX_NONE ? FLinearColor::White : FSumoScreen::TextColor(Standing);
	}
	else if (Goal > 0 && State.clock < GoTicks)
	{
		Screen.Banner = TEXT("Bump!");
	}
	else if (Unleashed != INDEX_NONE)
	{
		Screen.Banner = FString::Printf(TEXT("P%d is ridiculous!"), Unleashed + 1);
		Screen.BannerColor = FSumoScreen::TextColor(Unleashed);
	}
	else if (Ring.warns && Ring.radius == sumo::RingRadius(State.players, Rules))
	{
		// Only before the first drop. After that everyone knows, and it would hide the bench.
		Screen.Banner = TEXT("The edge is falling!");
		Screen.BannerColor = FLinearColor(1.0f, 0.45f, 0.2f);
	}
	else if (Ring.drop_in > 0)
	{
		// Not just a number, or it could be someone's score.
		const uint32 Left = ToSeconds(Ring.drop_in);
		Screen.Clock = FString::Printf(TEXT("%u:%02u"), Left / 60, Left % 60);
	}
}
}

FSumoScreen FSumoScreen::Describe(const sumo::Session& Session, const sumo::SimState& State, const sumo::SimTuning& Rules,
	const FSumoWardrobe* Wardrobe)
{
	FSumoScreen Screen;
	for (int32 Player = 0; Player < static_cast<int32>(sumo::kMostPlayers); ++Player)
	{
		Screen.Chips[Player].Name = FString::Printf(TEXT("P%d"), Player + 1);
		Screen.Chips[Player].Color = TextColor(Player);
	}
	if (Session.IsDressing() && Wardrobe)
	{
		DescribeDressing(Screen, Session.GetSeats(), *Wardrobe);
		return Screen;
	}
	if (Session.GetStage() == sumo::Session::Stage::kJoin)
	{
		DescribeJoining(Screen, Session);
		return Screen;
	}
	DescribeMatch(Screen, Session, State, Rules);
	if (Session.GetStage() == sumo::Session::Stage::kPaused)
	{
		for (int32 Line = 0; Line < Session.Choices(); ++Line)
		{
			Screen.Choices.Add(ChoiceName(Session.ChoiceAt(Line)));
		}
		Screen.Chosen = Session.ChosenLine();
		Screen.Banner.Reset();
		Screen.BelowBanner.Reset();
		Screen.Clock.Reset();
		Screen.Hint = TEXT("Up and down to choose, belly button to pick");
	}
	return Screen;
}

int32 FSumoScreen::PlayersShown() const
{
	int32 Shown = 0;
	for (const FChip& Chip : Chips)
	{
		Shown += Chip.bShow ? 1 : 0;
	}
	return Shown;
}

bool FSumoScreen::IsOnTheLeft(int32 Player) const
{
	return Player < (PlayersShown() + 1) / 2;
}

FString FSumoScreen::OverTheHead(int32 Player, const sumo::Wrestler& Wrestler)
{
	if (Wrestler.counter > 0)
	{
		// For as long as it gives them a full charge at once.
		return TEXT("Perfect!");
	}
	return FString::Printf(TEXT("P%d%s"), Player + 1, Wrestler.ridiculous > 0 ? TEXT(" !!!") : TEXT(""));
}

FString FSumoScreen::ButtonName(int32 Device)
{
	if (Device == FSumoControls::LeftKeys)
	{
		return TEXT("Space");
	}
	if (Device == FSumoControls::RightKeys)
	{
		return TEXT("Right Ctrl");
	}
	return Device >= FSumoControls::FirstController ? FString(TEXT("Bottom button")) : FString();
}

FString FSumoScreen::MenuName(int32 Device)
{
	if (Device == FSumoControls::LeftKeys)
	{
		return TEXT("Esc");
	}
	if (Device == FSumoControls::RightKeys)
	{
		return TEXT("Backspace");
	}
	return Device >= FSumoControls::FirstController ? FString(TEXT("Menu")) : FString();
}

FString FSumoScreen::GuardName(int32 Device)
{
	if (Device == FSumoControls::LeftKeys)
	{
		return TEXT("E");
	}
	if (Device == FSumoControls::RightKeys)
	{
		return TEXT("/");
	}
	return Device >= FSumoControls::FirstController ? FString(TEXT("Right button")) : FString();
}

FLinearColor FSumoScreen::TextColor(int32 Player)
{
	// Lighter than on the body, so it reads on a dark background.
	return FMath::Lerp(ASumoWrestler::GetPlayerColor(Player), FLinearColor::White, 0.35f);
}
