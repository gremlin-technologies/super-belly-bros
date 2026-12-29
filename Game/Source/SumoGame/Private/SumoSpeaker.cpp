#include "SumoSpeaker.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "SumoSynth.h"

namespace
{
double Number(sumo::Fixed Value)
{
	return static_cast<double>(Value.Raw()) / sumo::Fixed::kOneRaw;
}
}

void ASumoSpeaker::BeginPlay()
{
	Super::BeginPlay();

	for (int32 Index = 0; Index < VoiceCount; ++Index)
	{
		USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(this);
		Wave->SetSampleRate(SumoSynth::SampleRate);
		Wave->NumChannels = 1;
		Wave->Duration = INDEFINITELY_LOOPING_DURATION;
		Wave->SoundGroup = SOUNDGROUP_Default;
		Wave->bLooping = false;
		// Nothing comes back without a sound device, as on a build machine.
		UAudioComponent* Voice = UGameplayStatics::CreateSound2D(this, Wave, 1.0f, 1.0f, 0.0f, nullptr, false, false);
		if (Voice)
		{
			Voice->Play();
		}
		Waves.Add(Wave);
		Voices.Add(Voice);
	}
}

void ASumoSpeaker::OnEvent(const sumo::SimEvent& Event, const sumo::ShowTuning& Tuning, const sumo::SimTuning& Rules)
{
	using EType = sumo::SimEvent::Type;
	const double Volume = Number(Tuning.show) < 0.5 ? 0.0 : Number(Tuning.volume);
	if (Volume <= 0.0)
	{
		return;
	}
	// Never quite the same twice.
	const double Pitch = Number(Tuning.pitch) * FMath::FRandRange(0.94, 1.06);
	const double Strength = Number(Event.strength);
	switch (Event.type)
	{
	case EType::kChargeStarted:
		Play(Event.player, SumoSynth::Charge(Number(Rules.charge_time), Volume, Pitch));
		break;
	case EType::kLaunched:
		Play(Event.player, {});
		PlayNext(SumoSynth::Launch(Strength, Volume, Pitch));
		break;
	case EType::kBellyHit:
		// Their charge sounds stop. Everyone else goes on charging.
		Play(Event.player, {});
		Play(Event.other, {});
		PlayNext(SumoSynth::Hit(Strength, Volume, Pitch, Number(Tuning.boing)));
		break;
	case EType::kGuardStarted:
		// Tapping gives up the charge, and its sound.
		Play(Event.player, {});
		PlayNext(SumoSynth::Launch(0.0, 0.7 * Volume, 1.5 * Pitch));
		break;
	case EType::kGuardMissed:
		PlayNext(SumoSynth::Chirp(0.6 * Volume, 0.35 * Pitch));
		break;
	case EType::kBlocked:
		PlayNext(SumoSynth::Hit(0.5, 0.7 * Volume, 1.7 * Pitch, 0.0));
		break;
	case EType::kDodged:
		PlayNext(SumoSynth::Launch(0.4, Volume, 1.3 * Pitch));
		break;
	case EType::kPerfectBlock:
	case EType::kPerfectDodge:
		PlayNext(SumoSynth::Chirp(1.3 * Volume, 1.25 * Pitch));
		break;
	case EType::kSuperStarted:
		PlayNext(SumoSynth::Charge(0.5, Volume, 1.6 * Pitch));
		PlayNext(SumoSynth::Chirp(Volume, 1.5 * Pitch));
		break;
	case EType::kSuperEnded:
		PlayNext(SumoSynth::Fall(0.5 * Volume, 0.6 * Pitch));
		break;
	case EType::kSuperLaunched:
		PlayNext(SumoSynth::Launch(1.0, Volume, 0.6 * Pitch));
		break;
	case EType::kSuperHit:
		PlayNext(SumoSynth::Chirp(Volume, 0.6 * Pitch));
		break;
	case EType::kEdgeWarning:
		PlayNext(SumoSynth::Hit(0.4, 0.7 * Volume, 0.5 * Pitch, 0.0));
		break;
	case EType::kEdgeDropped:
		PlayNext(SumoSynth::Hit(1.2, 0.9 * Volume, 0.45 * Pitch, 0.0));
		break;
	case EType::kMatchWon:
		PlayNext(SumoSynth::Launch(1.0, Volume, 1.3 * Pitch));
		PlayNext(SumoSynth::Chirp(Volume, 0.8 * Pitch));
		break;
	case EType::kPerfectBump:
	case EType::kSaved:
	case EType::kGo:
	case EType::kReady:
		PlayNext(SumoSynth::Chirp(Volume, Pitch));
		break;
	case EType::kTeeterStarted:
		Play(Event.player, {});
		break;
	case EType::kRingOut:
		PlayNext(SumoSynth::Fall(Volume, Pitch));
		break;
	default:
		break;
	}
}

void ASumoSpeaker::Play(int32 Voice, const TArray<int16>& Samples)
{
	if (!Voices.IsValidIndex(Voice) || !Voices[Voice])
	{
		return;
	}
	Waves[Voice]->ResetAudio();
	if (!Samples.IsEmpty())
	{
		Waves[Voice]->QueueAudio(reinterpret_cast<const uint8*>(Samples.GetData()), Samples.Num() * sizeof(int16));
	}
}

void ASumoSpeaker::PlayNext(const TArray<int16>& Samples)
{
	Play(FirstSharedVoice + NextVoice, Samples);
	NextVoice = (NextVoice + 1) % (VoiceCount - FirstSharedVoice);
}
