#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "SumoActing.h"
#include "SumoControls.h"
#include "SumoLaunchOptions.h"
#include "SumoPlace.h"
#include "SumoShow.h"
#include "SumoTuning.h"
#include "SumoWardrobe.h"

#include "sumo/LocalMatch.h"
#include "sumo/LockstepMatch.h"
#include "sumo/Session.h"
#include "sumo/Transport.h"

#include "SumoGameMode.generated.h"

class ASumoArena;
class ASumoDust;
class ASumoSpeaker;
class ASumoWords;
class SSumoScreens;
class SWidget;
class ASumoWrestler;

// Builds the scene in code when play starts, so the project needs no map of its own.
// Then, every frame: read the controls, let the core run its ticks, show the result.
UCLASS()
class SUMOGAME_API ASumoGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ASumoGameMode();

	virtual void StartPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	// For showing only. Nothing outside the core can change a match.
	const sumo::SimState& GetMatchState() const;
	// Where a wrestler is in the match now, between two ticks.
	FVector GetShownLocation(int32 Player) const;
	// Where their feet are drawn: also in the air, over the edge, or on the bench.
	FVector GetFeet(int32 Player) const;
	// What the player should know about the link, or nothing when all is well.
	FString GetLinkMessage() const;
	// What's wrong with the tuning files, or nothing.
	FString GetTuningProblem() const;
	FString GetPresetName() const;
	// Everyone stands still and picks what they wear.
	bool IsDressing() const { return Session.IsDressing(); }
	// The numbers this match is played with.
	sumo::SimTuning GetRules() const;

private:
	void StartLink();
	void StartTuning();
	void StartControls();
	void HearButtons();
	void HearDressing(const TArray<int32>& Guards, const TArray<FSumoControls::FSteps>& Steps);
	void Do(sumo::Session::Action Action);
	void OnDeviceChanged(EInputDeviceConnectionState State, FPlatformUserId User, FInputDeviceId Device);
	void UseTuning();
	// A new match for everyone who has joined.
	void StartMatch();
	void TogglePanel();
	void Advance(int64 Nanoseconds);
	void OnEvent(const sumo::SimEvent& Event);
	void ShowMatch(double Seconds);
	// Both say where the camera is.
	FSumoCameraPose ShowPlaying(double Seconds, double Aspect);
	FSumoCameraPose ShowDressing(double Seconds, double Aspect);
	FSumoLook GetLook(int32 Player) const;
	ESumoPlace GetPlace() const;
	void ShowArena(double Seconds);
	void ReportHashes();
	void TakePicture();
	void HoldKeys();
	void ReportPositions();

	FSumoLaunchOptions Options;

	TUniquePtr<FSumoTuning> Tuning;
	// The place whose dust flies.
	ESumoPlace ShownPlace = ESumoPlace::Hall;
	FSumoShow Show;
	FSumoActing Acting;
	// The tuning panel, while it is open.
	TSharedPtr<SWidget> Panel;

	TSharedPtr<FSumoControls> Controls;
	sumo::Session Session;
	FSumoWardrobe Wardrobe;
	TSharedPtr<SSumoScreens> Screens;

	// Play on this machine only.
	sumo::LocalMatch LocalMatch;

	// Play with another copy. The match uses the link, so the link goes first.
	TUniquePtr<sumo::Transport> Link;
	TUniquePtr<sumo::LockstepMatch> LinkedMatch;

	// The next tick whose hash goes to the log.
	uint32 NextReportTick = 0;

	bool bAskedForPicture = false;
	bool bHoldingKeys = false;

	UPROPERTY(Transient)
	TObjectPtr<ASumoArena> Arena;

	UPROPERTY(Transient)
	TObjectPtr<ASumoDust> Dust;

	UPROPERTY(Transient)
	TObjectPtr<ASumoWords> Words;

	UPROPERTY(Transient)
	TObjectPtr<ASumoSpeaker> Speaker;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ASumoWrestler>> Wrestlers;
};
