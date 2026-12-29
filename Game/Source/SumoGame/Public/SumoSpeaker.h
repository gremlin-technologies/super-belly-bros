#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

#include "sumo/ShowTuning.h"
#include "sumo/Sim.h"

#include "SumoSpeaker.generated.h"

class UAudioComponent;
class USoundWaveProcedural;

// Plays the match's sounds. Each voice runs all the time and is silent until it gets
// something to play, so a thud starts without delay.
UCLASS()
class SUMOGAME_API ASumoSpeaker : public AActor
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;

	void OnEvent(const sumo::SimEvent& Event, const sumo::ShowTuning& Tuning, const sumo::SimTuning& Rules);

private:
	// One charge for each player, which stops when they let go, and the rest in turns.
	static constexpr int32 FirstSharedVoice = sumo::kMostPlayers;
	static constexpr int32 VoiceCount = FirstSharedVoice + 5;

	void Play(int32 Voice, const TArray<int16>& Samples);
	void PlayNext(const TArray<int16>& Samples);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USoundWaveProcedural>> Waves;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAudioComponent>> Voices;

	int32 NextVoice = 0;
};
