#include "SumoGameMode.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/PlayerController.h"
#include "HAL/PlatformMisc.h"
#include "HAL/PlatformTime.h"
#include "InputCoreTypes.h"
#include "Misc/CommandLine.h"
#include "SSumoScreens.h"
#include "SumoArena.h"
#include "SumoControls.h"
#include "SumoDust.h"
#include "SumoHUD.h"
#include "SumoSpeaker.h"
#include "SumoStage.h"
#include "SumoTuningPanel.h"
#include "SumoUnits.h"
#include "SumoWords.h"
#include "SumoWrestler.h"
#include "UnrealClient.h"
#include "UdpTransport.h"

#include "sumo/KnownHashes.h"

DEFINE_LOG_CATEGORY_STATIC(LogSumo, Log, All);

namespace
{
constexpr uint32 TicksBetweenReports = 1000;
// After its last tick a copy plays on for three seconds, so the other one can finish too.
constexpr uint32 ExtraTicks = 180;
constexpr uint32 PictureTick = 60;
// The game has settled by then, and nobody has moved yet. Late enough that tools/ci's check
// ends before the two meet.
constexpr uint32 HoldKeysTick = 15;
}

ASumoGameMode::ASumoGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// The wrestlers live in the core's match state, not in pawns.
	DefaultPawnClass = nullptr;
	HUDClass = ASumoHUD::StaticClass();
}

void ASumoGameMode::StartPlay()
{
	Super::StartPlay();

	Options = FSumoLaunchOptions::Parse(FCommandLine::Get());
	StartLink();
	StartControls();

	UWorld* World = GetWorld();
	Arena = World->SpawnActor<ASumoArena>();
	if (!Options.bPlain)
	{
		Arena->LoadStages();
	}
	Wardrobe.LoadPlace();
	Dust = World->SpawnActor<ASumoDust>();
	Speaker = World->SpawnActor<ASumoSpeaker>();
	Words = World->SpawnActor<ASumoWords>();
	if (!Options.bPlain)
	{
		Words->LoadModels();
	}
	StartTuning();
	if (Options.bScripted && !LinkedMatch)
	{
		LocalMatch.Restart(static_cast<uint32>(Options.Players));
	}

	for (int32 Player = 0; Player < static_cast<int32>(sumo::kMostPlayers); ++Player)
	{
		if (ASumoWrestler* Wrestler = World->SpawnActor<ASumoWrestler>())
		{
			Wrestler->SetPlayer(Player);
			Wrestlers.Add(Wrestler);
		}
	}
	Screens = SNew(SSumoScreens);
	if (UGameViewportClient* Viewport = World->GetGameViewport())
	{
		Viewport->AddViewportWidgetContent(Screens.ToSharedRef(), 5);
	}
	ShowMatch(0.0);

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
	{
		APlayerController* Player = It->Get();
		if (Player && Arena)
		{
			Player->bAutoManageActiveCameraTarget = false;
			Player->SetViewTarget(Arena);
		}
	}
}

void ASumoGameMode::StartLink()
{
	if (Options.Link == FSumoLaunchOptions::ELink::None)
	{
		return;
	}
	const bool bHost = Options.Link == FSumoLaunchOptions::ELink::Host;
	Link = bHost ? FUdpTransport::Host(Options.HostPort) : FUdpTransport::Join(Options.JoinAddress);
	LinkedMatch = MakeUnique<sumo::LockstepMatch>(*Link, bHost ? 0 : 1);
}

void ASumoGameMode::EndPlay(const EEndPlayReason::Type Reason)
{
	if (UGameViewportClient* Viewport = GetWorld()->GetGameViewport(); Viewport && Screens)
	{
		Viewport->RemoveViewportWidgetContent(Screens.ToSharedRef());
	}
	Screens.Reset();
	if (Panel)
	{
		// It uses the tuning, which goes away with this.
		TogglePanel();
	}
	if (Controls && FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().UnregisterInputPreProcessor(Controls);
		FSlateApplication::Get().OnApplicationActivationStateChanged().RemoveAll(this);
	}
	IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().RemoveAll(this);
	Super::EndPlay(Reason);
}

void ASumoGameMode::StartControls()
{
	Controls = MakeShared<FSumoControls>();
	if (FSlateApplication::IsInitialized())
	{
		FSlateApplication::Get().RegisterInputPreProcessor(Controls);
		// Without this a key held while switching windows would stay held.
		FSlateApplication::Get().OnApplicationActivationStateChanged().AddWeakLambda(this,
			[this](const bool) { Controls->Release(); });
	}
	IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddUObject(this,
		&ASumoGameMode::OnDeviceChanged);
	if (!Options.HeldKeys.IsEmpty())
	{
		// The check of the controls uses the keyboard for both.
		Session.PressBelly(FSumoControls::LeftKeys, LocalMatch.Current());
		Session.PressBelly(FSumoControls::RightKeys, LocalMatch.Current());
		Wardrobe.Enter(FSumoControls::LeftKeys, 0);
		Wardrobe.Enter(FSumoControls::RightKeys, 1);
	}
	if (!Options.HeldKeys.IsEmpty() || Options.bScripted || LinkedMatch)
	{
		Session.SkipJoining();
	}
}

void ASumoGameMode::OnDeviceChanged(EInputDeviceConnectionState State, FPlatformUserId User, FInputDeviceId Device)
{
	const int32 Controller = FSumoControls::FirstController + Device.GetId();
	if (State == EInputDeviceConnectionState::Disconnected)
	{
		// Its last buttons would stay held, because nobody hears them come up.
		Controls->Forget(Controller);
		if (!LinkedMatch)
		{
			Do(Session.Unplug(Controller));
		}
	}
	else if (State == EInputDeviceConnectionState::Connected)
	{
		Session.PlugIn(Controller);
	}
}

void ASumoGameMode::HearButtons()
{
	const TArray<int32> Bellies = Controls->TakeBellyPresses();
	const TArray<int32> Menus = Controls->TakeMenuPresses();
	const int32 MenuSteps = Controls->TakeMenuSteps();
	const TArray<int32> Guards = Controls->TakeGuardPresses();
	const TArray<FSumoControls::FSteps> Steps = Controls->TakeSteps();
	if (LinkedMatch || Options.bScripted)
	{
		return;
	}
	Session.Move(MenuSteps);
	if (Session.IsDressing())
	{
		HearDressing(Guards, Steps);
	}
	for (const int32 Device : Menus)
	{
		Do(Session.PressMenu(Device));
	}
	for (const int32 Device : Bellies)
	{
		// The press that picks something doesn't go on into the ring.
		const bool bInMenu = Session.GetStage() == sumo::Session::Stage::kPaused || Session.IsDressing();
		const bool bWasHere = Session.GetSeats().SeatOf(Device) < sumo::Seats::kSeats;
		const sumo::Seats Before = Session.GetSeats();
		Do(Session.PressBelly(Device, LocalMatch.Current()));
		const std::size_t Seat = Session.GetSeats().SeatOf(Device);
		if (Session.GetStage() == sumo::Session::Stage::kJoin && Seat < sumo::Seats::kSeats)
		{
			if (!bWasHere)
			{
				Wardrobe.Enter(Device, static_cast<int32>(Seat));
			}
			else if (bInMenu)
			{
				Wardrobe.Save(Device);
			}
		}
		else if (!bWasHere && Seat < sumo::Seats::kSeats)
		{
			// Another controller for someone in the middle of a match. The wrestler stays the same.
			Wardrobe.TakeOver(Device, Before.DeviceOf(Seat));
		}
		if (bInMenu)
		{
			Controls->LetGoOfButtons();
			continue;
		}
		if (Seat < sumo::Seats::kSeats)
		{
			Show.Cheer(static_cast<int32>(Seat));
		}
	}
}

void ASumoGameMode::HearDressing(const TArray<int32>& Guards, const TArray<FSumoControls::FSteps>& Steps)
{
	const auto SeatOf = [this](int32 Device)
	{
		const std::size_t Seat = Session.GetSeats().SeatOf(Device);
		return Seat < sumo::Seats::kSeats && !Session.GetSeats().IsReady(Seat) ? static_cast<int32>(Seat) : INDEX_NONE;
	};
	for (const FSumoControls::FSteps& Step : Steps)
	{
		const int32 Seat = SeatOf(Step.Device);
		if (Seat != INDEX_NONE && Wardrobe.Move(Step.Device, Step.Right, Step.Down))
		{
			Acting.Admire(Seat);
		}
	}
	for (const int32 Device : Guards)
	{
		if (const int32 Seat = SeatOf(Device); Seat != INDEX_NONE)
		{
			Wardrobe.Shuffle(Device);
			Acting.Admire(Seat);
		}
	}
}

FSumoLook ASumoGameMode::GetLook(int32 Player) const
{
	// Automatic checks and linked copies have nobody who picks.
	const int32 Device = Session.GetSeats().DeviceOf(Player);
	return LinkedMatch || Options.bScripted || Device == sumo::Seats::kNobody ? FSumoLook::Starting(Player)
		: Wardrobe.LookOf(Device);
}

ESumoPlace ASumoGameMode::GetPlace() const
{
	if (Options.Arena)
	{
		return *Options.Arena;
	}
	return LinkedMatch || Options.bScripted || !Options.HeldKeys.IsEmpty() ? ESumoPlace::Hall : Wardrobe.GetPlace();
}

void ASumoGameMode::Do(sumo::Session::Action Action)
{
	switch (Action)
	{
	case sumo::Session::Action::kNone:
		break;
	case sumo::Session::Action::kWarmUp:
	case sumo::Session::Action::kStartMatch:
	{
		StartMatch();
		sumo::SimEvent Chirp;
		Chirp.type = sumo::SimEvent::Type::kReady;
		Speaker->OnEvent(Chirp, Tuning->GetShow(), Tuning->GetRules());
		break;
	}
	case sumo::Session::Action::kQuit:
		FPlatformMisc::RequestExit(false);
		break;
	}
}

void ASumoGameMode::StartTuning()
{
	Tuning = MakeUnique<FSumoTuning>(
		Options.TuningFolder.IsEmpty() ? FSumoTuning::DefaultFolder() : Options.TuningFolder);
	UseTuning();
	if (Options.StopAtTick != 0 && !Tuning->GetProblem().IsEmpty())
	{
		// An automatic check must not pass on a build that lost its tuning.
		UE_LOG(LogSumo, Error, TEXT("%s"), *Tuning->GetProblem());
		FPlatformMisc::RequestExitWithStatus(false, 1);
	}
}

void ASumoGameMode::UseTuning()
{
	const sumo::SimTuning Rules = GetRules();
	Show.SetTuning(Tuning->GetShow(), Rules);
	LocalMatch.SetTuning(Rules);
}

sumo::SimTuning ASumoGameMode::GetRules() const
{
	// Linked copies keep the numbers built into the core, so they can't differ. Online
	// play gets its own check of the files later.
	sumo::SimTuning Rules = LinkedMatch ? sumo::SimTuning() : Tuning->GetRules();
	if (Session.GetStage() == sumo::Session::Stage::kJoin)
	{
		// Bumping around until the match starts. There's nothing to win and no hurry.
		Rules.wins_needed = sumo::Fixed();
		Rules.countdown_time = sumo::Fixed();
		Rules.countdown_first = sumo::Fixed();
		Rules.shrink_after = sumo::Fixed();
	}
	return Rules;
}

void ASumoGameMode::StartMatch()
{
	// The rules first, because the countdown is one of them.
	UseTuning();
	LocalMatch.Restart(static_cast<uint32>(Options.bScripted ? Options.Players : static_cast<int32>(Session.GetSeats().Count())));
	Show.Reset();
	Acting.Reset();
}

void ASumoGameMode::TogglePanel()
{
#if !UE_BUILD_SHIPPING
	UGameViewportClient* Viewport = GEngine ? GEngine->GameViewport : nullptr;
	APlayerController* Player = GetWorld()->GetFirstPlayerController();
	if (!Viewport || !Player)
	{
		return;
	}
	if (Panel)
	{
		Viewport->RemoveViewportWidgetContent(Panel.ToSharedRef());
		Panel.Reset();
		Player->SetShowMouseCursor(false);
		Player->SetInputMode(FInputModeGameOnly());
		return;
	}
	Panel = SNew(SSumoTuningPanel, Tuning.Get()).OnChanged_UObject(this, &ASumoGameMode::UseTuning);
	Viewport->AddViewportWidgetContent(Panel.ToSharedRef(), 10);
	Player->SetShowMouseCursor(true);
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Player->SetInputMode(Mode);
#endif
}

FString ASumoGameMode::GetPresetName() const
{
	return Tuning ? Tuning->GetPresetName() : FString();
}

FString ASumoGameMode::GetTuningProblem() const
{
	return Tuning ? Tuning->GetProblem() : FString();
}

void ASumoGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	bool bNewTuning = Tuning->Update(FPlatformTime::Seconds());
	if (Controls->TakePresetPress())
	{
		Tuning->NextPreset();
		bNewTuning = true;
	}
	if (bNewTuning)
	{
		UseTuning();
	}
	if (Controls->TakePanelPress())
	{
		TogglePanel();
	}
	HoldKeys();
	Advance(FMath::RoundToInt64(static_cast<double>(DeltaSeconds) * 1.0e9));
	ShowMatch(DeltaSeconds);
	ReportHashes();
	ReportPositions();
	TakePicture();
}

void ASumoGameMode::Advance(int64 Nanoseconds)
{
	HearButtons();
	const bool bScripted = Options.bScripted;
	if (LinkedMatch)
	{
		const std::size_t Local = LinkedMatch->LocalPlayer();
		LinkedMatch->Advance(Nanoseconds, [this, Local, bScripted](uint32 Tick)
		{
			return bScripted ? sumo::ScriptedInputs(Tick)[Local] : Controls->ReadAny();
		});
		return;
	}
	Do(Session.Advance(Nanoseconds));
	if (Session.IsHeld())
	{
		return;
	}
	LocalMatch.Advance(Nanoseconds, [this, bScripted](uint32 Tick) -> sumo::SimInputs
	{
		if (bScripted)
		{
			return sumo::ScriptedInputs(Tick);
		}
		sumo::SimInputs Inputs;
		if (Session.IsDressing())
		{
			return Inputs;
		}
		for (std::size_t Player = 0; Player < sumo::Seats::kSeats; ++Player)
		{
			Inputs[Player] = Controls->Read(Session.GetSeats().DeviceOf(Player));
		}
		return Inputs;
	}, [this](const sumo::SimEvent& Event) { OnEvent(Event); });
}

void ASumoGameMode::OnEvent(const sumo::SimEvent& Event)
{
	Show.OnEvent(Event, LocalMatch.Current());
	Acting.OnEvent(Event, LocalMatch.Current());
	Speaker->OnEvent(Event, Tuning->GetShow(), Tuning->GetRules());
	if (Event.type == sumo::SimEvent::Type::kEdgeDropped)
	{
		const double Inner = SumoUnits::ToCentimeters(Event.strength);
		Arena->DropEdge(Inner);
		if (Arena->GetStage() && Tuning->GetShow().show >= sumo::Fixed::FromRatio(1, 2))
		{
			// Crumbs and dust from the break, all around.
			for (int32 Spot = 0; Spot < 10; ++Spot)
			{
				Dust->Puff(FRotator(0.0, 36.0 * Spot, 0.0).Vector() * (Inner + 25.0), 0.45);
			}
		}
	}
	if (Event.type == sumo::SimEvent::Type::kBellyHit)
	{
		Arena->Excite(0.8 * Event.strength.Raw() / sumo::Fixed::kOneRaw);
	}
	else if (Event.type == sumo::SimEvent::Type::kRingOut)
	{
		Arena->Excite(1.4);
	}
	const double Amount = Tuning->GetShow().dust.Raw() * 1.0 / sumo::Fixed::kOneRaw;
	const bool bShow = Tuning->GetShow().show >= sumo::Fixed::FromRatio(1, 2);
	if (bShow)
	{
		Words->OnEvent(Event);
	}
	if (bShow && Event.type == sumo::SimEvent::Type::kBellyHit)
	{
		Dust->Puff(SumoUnits::ToWorld(Event.position), Amount * Event.strength.Raw() / sumo::Fixed::kOneRaw);
	}
	else if (bShow && Event.type == sumo::SimEvent::Type::kLaunched)
	{
		Dust->Puff(SumoUnits::ToWorld(Event.position), 0.35 * Amount);
	}
}

const sumo::SimState& ASumoGameMode::GetMatchState() const
{
	return LinkedMatch ? LinkedMatch->Current() : LocalMatch.Current();
}

FString ASumoGameMode::GetLinkMessage() const
{
	if (!LinkedMatch)
	{
		return FString();
	}
	switch (LinkedMatch->GetStatus())
	{
	case sumo::LockstepMatch::Status::kWaiting:
		return TEXT("Waiting for the other player");
	case sumo::LockstepMatch::Status::kOutOfStep:
		return TEXT("The two copies no longer agree, so the match has stopped");
	case sumo::LockstepMatch::Status::kLinkFailed:
		return TEXT("Can't connect. Check the address, or whether another copy is already hosting");
	case sumo::LockstepMatch::Status::kPlaying:
		break;
	}
	return FString();
}

FVector ASumoGameMode::GetFeet(int32 Player) const
{
	return Show.GetPose(Player).Location;
}

FVector ASumoGameMode::GetShownLocation(int32 Player) const
{
	return SumoUnits::ToWorld(LinkedMatch ? LinkedMatch->ShownPosition(Player) : LocalMatch.ShownPosition(Player));
}

void ASumoGameMode::ShowMatch(double Seconds)
{
	int32 Width = 0;
	int32 Height = 0;
	if (const APlayerController* Player = GetWorld()->GetFirstPlayerController())
	{
		Player->GetViewportSize(Width, Height);
	}
	const double Aspect = Width > 0 && Height > 0 ? static_cast<double>(Width) / Height : 16.0 / 9.0;

	// A match has two at least. While they dress, only those who are here show.
	const int32 Players = static_cast<int32>(Session.IsDressing() ? Session.GetSeats().Count() : GetMatchState().players);
	for (int32 Index = 0; Index < Wrestlers.Num(); ++Index)
	{
		Wrestlers[Index]->SetActorHiddenInGame(Index >= Players);
		if (Index < Players && !Options.bPlain)
		{
			const FSumoLook Look = GetLook(Index);
			Wrestlers[Index]->Wear(Look);
			Acting.SetLook(Index, Look);
		}
	}
	// Before the wrestlers move, since it says what they fall on.
	ShowArena(Seconds);
	const FSumoCameraPose Camera = Session.IsDressing() ? ShowDressing(Seconds, Aspect) : ShowPlaying(Seconds, Aspect);
	Dust->Update(static_cast<float>(Seconds));

	const sumo::SimTuning Rules = GetRules();
	if (Screens)
	{
		// A linked match has no seats, so its screen only shows the score and the rounds.
		FSumoScreen Screen = FSumoScreen::Describe(Session, GetMatchState(), Rules, &Wardrobe);
		for (int32 Player = 0; Player < Players && !Session.IsDressing(); ++Player)
		{
			Screen.AddTag(Player, GetMatchState(), Rules, GetFeet(Player), Show.IsDown(Player), Camera, Aspect);
		}
		Screens->Show(Screen);
	}
	Arena->ShowCamera(Camera);
	Words->Update(Seconds, Camera);
}

void ASumoGameMode::ShowArena(double Seconds)
{
	const sumo::SimTuning Rules = GetRules();
	const sumo::SimState& State = GetMatchState();
	const sumo::Fixed WholeRing = sumo::RingRadius(State.players, Rules);
	Arena->SetPlace(GetPlace());
	Arena->FitAround(WholeRing);
	Arena->ShowRing(sumo::RingNow(State, Rules), GetWorld()->GetTimeSeconds());
	Arena->ShowBench(State.players > 2 && !Session.IsDressing(), WholeRing);
	Arena->Update(Seconds);
	if (const ASumoStage* Stage = Arena->GetStage(); Stage && ShownPlace != Stage->GetPlace())
	{
		ShownPlace = Stage->GetPlace();
		Dust->SetColor(ASumoStage::GetDustColor(ShownPlace));
	}
	if (Arena->GetStage())
	{
		Show.SetSurroundings(ASumoStage::GetSurroundings(ShownPlace, SumoUnits::ToCentimeters(WholeRing)));
	}
}

FSumoCameraPose ASumoGameMode::ShowPlaying(double Seconds, double Aspect)
{
	const int32 Players = static_cast<int32>(GetMatchState().players);
	TArray<FVector, TInlineAllocator<sumo::kMostPlayers>> Shown;
	for (int32 Player = 0; Player < Players; ++Player)
	{
		Shown.Add(GetShownLocation(Player));
	}
	Show.Update(Seconds, GetMatchState(), Shown);
	for (const FSumoLanding& Landing : Show.TakeLandings())
	{
		Arena->OnLanding(Landing);
		if (Arena->GetStage() && Arena->GetStage()->GetPlace() == ESumoPlace::Hall && Tuning->GetShow().show >= sumo::Fixed::FromRatio(1, 2))
		{
			Dust->Puff(Landing.Spot, 1.0);
		}
	}
	TArray<const FSumoPose*, TInlineAllocator<sumo::kMostPlayers>> Poses;
	for (int32 Player = 0; Player < Players; ++Player)
	{
		Poses.Add(&Show.GetPose(Player));
	}
	Acting.Update(Seconds, GetMatchState(), GetRules(), Poses);
	for (int32 Index = 0; Index < FMath::Min(Players, Wrestlers.Num()); ++Index)
	{
		Wrestlers[Index]->ShowPose(Show.GetPose(Index), Acting.GetAct(Index));
	}
	return Show.GetCamera(Aspect);
}

FSumoCameraPose ASumoGameMode::ShowDressing(double Seconds, double Aspect)
{
	const int32 Players = FMath::Min(static_cast<int32>(Session.GetSeats().Count()), Wrestlers.Num());
	TArray<FSumoPose, TInlineAllocator<sumo::kMostPlayers>> Spots;
	TArray<const FSumoPose*, TInlineAllocator<sumo::kMostPlayers>> Poses;
	TArray<bool, TInlineAllocator<sumo::kMostPlayers>> Dancing;
	for (int32 Player = 0; Player < Players; ++Player)
	{
		Spots.Add(FSumoWardrobe::Spot(Player));
		Poses.Add(&Spots[Player]);
		// Whoever is ready shows their dance, and so does whoever picks one.
		Dancing.Add(Session.GetSeats().IsReady(Player) ||
			Wardrobe.LineOf(Session.GetSeats().DeviceOf(Player)) == ESumoPick::Dance);
	}
	Acting.Dress(Seconds, Poses, Dancing);
	for (int32 Player = 0; Player < Players; ++Player)
	{
		Wrestlers[Player]->ShowPose(Spots[Player], Acting.GetAct(Player));
	}
	return FSumoWardrobe::Camera(Aspect);
}

void ASumoGameMode::ReportHashes()
{
	if (!LinkedMatch || Options.StopAtTick == 0)
	{
		return;
	}
	const uint32 Tick = LinkedMatch->Current().tick;
	std::uint64_t Hash = 0;
	while (NextReportTick <= Options.StopAtTick && LinkedMatch->FindHash(NextReportTick, Hash))
	{
		UE_LOG(LogSumo, Display, TEXT("Sumo tick %u hash %016llX"), NextReportTick,
			static_cast<unsigned long long>(Hash));
		NextReportTick += TicksBetweenReports;
	}
	const bool bDone = Tick >= Options.StopAtTick + ExtraTicks;
	if (bDone || LinkedMatch->GetStatus() == sumo::LockstepMatch::Status::kOutOfStep ||
		LinkedMatch->GetStatus() == sumo::LockstepMatch::Status::kLinkFailed)
	{
		UE_LOG(LogSumo, Display, TEXT("Sumo stopped at tick %u. %s"), Tick, *GetLinkMessage());
		FPlatformMisc::RequestExit(false);
	}
}

void ASumoGameMode::TakePicture()
{
	if (Options.PictureFile.IsEmpty() || GetMatchState().tick < PictureTick)
	{
		return;
	}
	if (!bAskedForPicture)
	{
		bAskedForPicture = true;
		FScreenshotRequest::RequestScreenshot(Options.PictureFile, true, false);
		return;
	}
	// Unreal takes the picture at the end of a frame and writes it right after.
	if (!FScreenshotRequest::IsScreenshotRequested())
	{
		UE_LOG(LogSumo, Display, TEXT("Sumo saved a picture to %s"), *Options.PictureFile);
		FPlatformMisc::RequestExit(false);
	}
}

void ASumoGameMode::HoldKeys()
{
	if (bHoldingKeys || Options.HeldKeys.IsEmpty() || GetMatchState().tick < HoldKeysTick)
	{
		return;
	}
	bHoldingKeys = true;
	for (const FString& Name : Options.HeldKeys)
	{
		const FKey Key(*Name);
		if (!Key.IsValid())
		{
			UE_LOG(LogSumo, Error, TEXT("There's no key called %s."), *Name);
			continue;
		}
		// The way a real key press arrives from the window.
		FSlateApplication::Get().ProcessKeyDownEvent(FKeyEvent(Key, FModifierKeysState(), 0, false, 0, 0));
	}
}

void ASumoGameMode::ReportPositions()
{
	if (LinkedMatch || Options.StopAtTick == 0 || GetMatchState().tick < Options.StopAtTick)
	{
		return;
	}
	for (int32 Index = 0; Index < static_cast<int32>(GetMatchState().players); ++Index)
	{
		const FVector InMatch = SumoUnits::ToWorld(GetMatchState().wrestlers[Index].position);
		const FVector Shown = Wrestlers[Index]->GetActorLocation();
		UE_LOG(LogSumo, Display, TEXT("Sumo wrestler %d match %.1f %.1f shown %.1f %.1f"), Index, InMatch.X, InMatch.Y,
			Shown.X, Shown.Y);
	}
	// Once is enough: the game may run another frame before it quits.
	Options.StopAtTick = 0;
	FPlatformMisc::RequestExit(false);
}
