#include "SumoSynth.h"

namespace
{
constexpr double Turn = 2.0 * UE_DOUBLE_PI;

// Builds a sound from Wave(time, seconds since the last sample), and fades the last 10 ms so
// it never ends in a click.
template <typename FWave>
TArray<int16> Render(double Seconds, double Volume, FWave&& Wave)
{
	const double Step = 1.0 / SumoSynth::SampleRate;
	const int32 Count = FMath::Max(FMath::RoundToInt32(Seconds * SumoSynth::SampleRate), 1);
	TArray<int16> Samples;
	Samples.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const double Fade = FMath::Min((Count - Index) * Step / 0.01, 1.0);
		const double Value = FMath::Clamp(Wave(Index * Step, Step) * Volume * Fade, -1.0, 1.0);
		Samples.Add(static_cast<int16>(FMath::RoundToInt32(Value * 32767.0)));
	}
	return Samples;
}

// The same hiss every time.
struct FNoise
{
	uint32 State = 0x1234567;
	double Next()
	{
		State = State * 1664525u + 1013904223u;
		return (State >> 8) / 8388608.0 - 1.0;
	}
};

double Decay(double Time, double Seconds)
{
	return FMath::Exp(-Time / Seconds);
}
}

TArray<int16> SumoSynth::Hit(double Strength, double Volume, double Pitch, double Boing)
{
	const double Size = FMath::Clamp(Strength, 0.0, 1.6);
	const double Low = (95.0 - 30.0 * Size) * Pitch;
	const double Length = 0.12 + 0.22 * Size;
	FNoise Noise;
	double Body = 0.0;
	double Spring = 0.0;
	double Smooth = 0.0;
	return Render(3.0 * Length + 0.1, Volume * (0.35 + 0.4 * Size), [=](double Time, double Step) mutable
	{
		// A drum: a low note that starts high and drops fast.
		Body += Turn * Low * (1.0 + 2.2 * Decay(Time, 0.02 + 0.02 * Size)) * Step;
		// The slap of skin, softened so it doesn't hiss.
		Smooth += 0.25 * (Noise.Next() - Smooth);
		// It comes in over two milliseconds, or it would start with a click.
		const double Slap = Smooth * (1.2 + Size) * Decay(Time, 0.012 + 0.01 * Size) * FMath::Min(Time / 0.002, 1.0);
		// A spring whose pitch wobbles, louder in big hits.
		Spring += Turn * Low * 2.6 * (1.0 + 0.35 * FMath::Sin(Turn * 13.0 * Time)) * Step;
		const double Bounce = Boing * (0.3 + 0.7 * Size) * FMath::Sin(Spring) * Decay(Time, 0.16) *
			FMath::Min(Time / 0.02, 1.0);
		// Pressed into a soft limit, which makes a big one sound big.
		return FMath::Tanh((1.0 + 1.5 * Size) * (FMath::Sin(Body) * Decay(Time, Length) + Slap)) * 0.8 + 0.5 * Bounce;
	});
}

TArray<int16> SumoSynth::Charge(double Seconds, double Volume, double Pitch)
{
	double Phase = 0.0;
	return Render(FMath::Clamp(Seconds, 0.05, 3.0), Volume * 0.16, [=](double Time, double Step) mutable
	{
		const double Share = Time / FMath::Max(Seconds, 0.05);
		Phase += Turn * (90.0 + 190.0 * Share * Share) * Pitch * Step;
		const double Creak = 0.7 + 0.3 * FMath::Sin(Turn * (11.0 + 14.0 * Share) * Time);
		return (FMath::Sin(Phase) + 0.35 * FMath::Sin(2.0 * Phase)) * Creak * FMath::Min(Time / 0.03, 1.0);
	});
}

TArray<int16> SumoSynth::Launch(double Strength, double Volume, double Pitch)
{
	const double Size = FMath::Clamp(Strength, 0.0, 1.0);
	FNoise Noise;
	double Low = 0.0;
	double Lower = 0.0;
	return Render(0.16 + 0.14 * Size, Volume * (0.35 + 0.5 * Size), [=](double Time, double) mutable
	{
		// Wind: noise through a filter that opens and closes again.
		const double Share = Time / (0.16 + 0.14 * Size);
		const double Open = FMath::Clamp((0.03 + 0.12 * FMath::Sin(UE_DOUBLE_PI * Share)) * Pitch, 0.01, 0.6);
		Low += Open * (Noise.Next() - Low);
		Lower += 0.02 * (Low - Lower);
		return 2.2 * (Low - Lower) * FMath::Sin(UE_DOUBLE_PI * Share);
	});
}

TArray<int16> SumoSynth::Fall(double Volume, double Pitch)
{
	constexpr double Seconds = 0.9;
	double Phase = 0.0;
	return Render(Seconds, Volume * 0.22, [=](double Time, double Step) mutable
	{
		const double Share = Time / Seconds;
		const double Note = FMath::Lerp(1150.0, 260.0, Share) * (1.0 + 0.012 * FMath::Sin(Turn * 7.0 * Time));
		Phase += Turn * Note * Pitch * Step;
		return FMath::Sin(Phase) * FMath::Min(Time / 0.03, 1.0) * (1.0 - 0.6 * Share);
	});
}

TArray<int16> SumoSynth::Chirp(double Volume, double Pitch)
{
	double Phase = 0.0;
	return Render(0.2, Volume * 0.25, [=](double Time, double Step) mutable
	{
		const bool bSecond = Time > 0.07;
		Phase += Turn * (bSecond ? 1318.5 : 880.0) * Pitch * Step;
		return FMath::Sin(Phase) * Decay(bSecond ? Time - 0.07 : Time, 0.06);
	});
}
