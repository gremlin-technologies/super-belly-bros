#pragma once

#include "CoreMinimal.h"

#include "sumo/ShowTuning.h"
#include "sumo/Sim.h"

// What everything looks like on top of a match: squash, jiggle, hops, falls and the camera.
// It hears about the match and never changes it. Lengths are in centimeters.

// Something that wobbles back to 0 after a push.
struct SUMOGAME_API FSumoSpring
{
	double Value = 0.0;
	double Speed = 0.0;

	// Hertz is wobbles per second. Damping 1 is no wobble at all.
	void Update(double Seconds, double Hertz, double Damping);
};

// How to draw one wrestler.
struct SUMOGAME_API FSumoPose
{
	FVector Location = FVector::ZeroVector;
	// Turned toward another wrestler, and tipped.
	FQuat Rotation = FQuat::Identity;
	// Along the way they face, 1 is normal, less is flat. The other two make up for it.
	FVector Scale = FVector::OneVector;
	double BellySize = 1.0;
	// How far they are into a mega belly, 0 to 1 and a little beyond when it pops up.
	double Mega = 0.0;
	// How many times as big all of them is. Scale has it already.
	double Size = 1.0;
	// How far the belly hangs out of place, seen from the body.
	FVector BellyShift = FVector::ZeroVector;
	// 0 is their own color, 1 is white.
	double Flash = 0.0;
	// How much of the belly is in the colors of a mega belly, and which one, in degrees
	// around the color wheel.
	double Rainbow = 0.0;
	double Hue = 0.0;
};

struct SUMOGAME_API FSumoCameraPose
{
	FVector Location = FVector::ZeroVector;
	FRotator Rotation = FRotator::ZeroRotator;
	// Across the screen, in degrees.
	double FieldOfView = 55.0;
};

// What's around the ring, for whoever goes over the edge. The match has no part in it: there, out is out.
struct SUMOGAME_API FSumoSurroundings
{
	// They fall this far, and go on below it when it's a liquid.
	double Floor = -1500.0;
	bool bLiquid = true;
	// Nobody flies further out than this. The nearer they get, the slower they're drawn going there.
	double Furthest = 1.0e6;
};

// Someone who went over the edge just came down.
struct SUMOGAME_API FSumoLanding
{
	int32 Player = 0;
	FVector Spot = FVector::ZeroVector;
	// In centimeters a second.
	double Speed = 0.0;
};

class SUMOGAME_API FSumoShow
{
public:
	void SetTuning(const sumo::ShowTuning& InTuning, const sumo::SimTuning& InRules);
	void SetSurroundings(const FSumoSurroundings& InAround) { Around = InAround; }

	// Everyone upright and still, as at the start of a round. Call it when a match starts over.
	void Reset();
	void OnEvent(const sumo::SimEvent& Event, const sumo::SimState& State);
	// Shown is where each wrestler is right now, between two ticks.
	void Update(double Seconds, const sumo::SimState& State, TConstArrayView<FVector> Shown);

	const FSumoPose& GetPose(int32 Player) const { return Bodies[Player].Pose; }
	// Out, and not on the bench. They're falling, or lying there.
	bool IsDown(int32 Player) const { return Bodies[Player].bDown; }
	// Who came down since the last call.
	TArray<FSumoLanding> TakeLandings() { return MoveTemp(Landings); }
	// Someone who's out pressed the belly button. They jump on the bench, if they're there yet.
	void Cheer(int32 Player);
	// Aspect is the width of the picture over its height.
	FSumoCameraPose GetCamera(double Aspect) const;

	// The camera without any effects, for a ring this wide in centimeters. It stays put for
	// rings up to the usual size and backs off for wider ones.
	static FSumoCameraPose RestingCamera(double RingRadius = 0.0);

	// Behind the ring is a bench for whoever is out while others play on. This is the middle
	// of its top.
	static FVector BenchMiddle(double RingRadius);
	// The field of view that keeps all points well inside the picture, and at least Wanted.
	static double FitFieldOfView(const FSumoCameraPose& Camera, double Wanted, double Aspect,
		TConstArrayView<FVector> Points);

private:
	struct FBody
	{
		FSumoPose Pose;
		FSumoSpring Squash;
		FSumoSpring Mega;
		FSumoSpring Belly;
		// In degrees, on the ring floor's x and y.
		FSumoSpring LeanX;
		FSumoSpring LeanY;
		double Yaw = 0.0;
		double Height = 0.0;
		double ClimbSpeed = 0.0;
		double Steps = 0.0;
		double Tumble = 0.0;
		bool bDown = false;
		// Where the ring ended when they went out. It can get smaller after that.
		double Edge = 0.0;
		// How far someone who is out has slipped on past where the match left them.
		double Slip = 0.0;
		// They came down outside the ring, this fast.
		bool bLanded = false;
		double LandedAt = 0.0;
		double Flash = 0.0;
		double Rainbow = 0.0;
		// 1 while they brace for a hit.
		double Braced = 0.0;
		// Nothing came to block or dodge, so they hang there until they have control again.
		bool bCaughtOut = false;
		// How flat to stay for as long as the hit pause lasts.
		double PressedFlat = 0.0;
		FVector LastVelocity = FVector::ZeroVector;
		// Seconds since they went out.
		double OutFor = 0.0;
		// Who they look at.
		int32 Rival = INDEX_NONE;
	};

	// The nearest one who still stands. It takes someone clearly nearer to change that, so
	// nobody's head goes back and forth.
	static int32 PickRival(int32 Player, int32 Now, const sumo::SimState& State, TConstArrayView<FVector> Shown);

	void UpdateBody(FBody& Body, double Seconds, const sumo::Wrestler& Wrestler, const FVector& InMatch,
		const FVector& LookAt) const;
	// The next moment of a fall, and of lying there afterward.
	void Fall(FBody& Body, double Seconds, double Size) const;
	void UpdateWatcher(FBody& Body, int32 Player, double Seconds, double RingRadius) const;

	sumo::ShowTuning Tuning;
	sumo::SimTuning Rules;
	FSumoSurroundings Around;
	TArray<FSumoLanding> Landings;
	FBody Bodies[sumo::kMostPlayers];

	double Time = 0.0;
	double WidestRing = 0.0;
	double Zoom = 0.0;
	double Shake = 0.0;
	FVector HitSpot = FVector::ZeroVector;
	// The wrestlers the camera has to keep in the picture.
	TArray<FVector> InPicture;
};
