#pragma once

#include "CoreMinimal.h"
#include "SumoLook.h"

#include "sumo/Sim.h"

struct FSumoPose;

// Everything about one wrestler that can be mixed: halfway between two of these is a pose too.
// Along the model's own axes: X is its left, Y the way it faces and Z up. Angles are in degrees,
// lengths in centimeters.
struct SUMOGAME_API FSumoFigure
{
	// Where the arms point, first the left one. X is outward for both.
	FVector UpperArm[2] = {FVector(0.9, 0.05, -0.45), FVector(0.9, 0.05, -0.45)};
	FVector LowerArm[2] = {FVector(0.45, 0.35, -0.75), FVector(0.45, 0.35, -0.75)};
	// How far each foot is from where it stands at rest, and how far its toes point down.
	FVector Foot[2] = {FVector::ZeroVector, FVector::ZeroVector};
	FVector FootPitch = FVector::ZeroVector;
	// The body: up, forward, to its left, and turned to its left.
	double Rise = 0.0;
	double Bend = 0.0;
	double Tip = 0.0;
	double Turn = 0.0;
	// Everything, feet included, turned to its left on the spot.
	double Spin = 0.0;
	// The head on top of that. Nod is down, and Face is a turn to its left.
	double Nod = 0.0;
	double Face = 0.0;
	double Tilt = 0.0;
	// Eyelids: 0 is open, 1 is shut. Angry pulls the inner ends down.
	double UpperLid = 0.1;
	double LowerLid = 0.0;
	double Angry = 0.0;
	// Where the eyes look, from -1 to 1: to their left, and up.
	double LookLeft = 0.0;
	double LookUp = 0.0;
	double EyeSize = 1.0;
	double SmallPupils = 0.0;
	double Cheeks = 0.0;
	// How far the belly stands out, on top of what the show does with it.
	double Belly = 0.0;

	void MoveToward(const FSumoFigure& Wanted, double Share);
};

// What the model's bones do, and how much of each shape it has.
struct SUMOGAME_API FSumoAct
{
	TMap<FName, FTransform> Bones;
	TMap<FName, float> Shapes;
};

// Plays the wrestlers: arms, feet, faces, and everything that dangles. The show says where a
// wrestler is and how it leans, and this fills in the rest. It hears about the match and never
// changes it.
class SUMOGAME_API FSumoActing
{
public:
	// The faces a model has. Each is a mouth on a bone of its own.
	enum class EMouth : uint8
	{
		Calm,
		Smug,
		Pressed,
		Grit,
		Worry,
		Shock,
		Laugh,
		Mad,
	};
	enum class EEyes : uint8
	{
		Open,
		Happy,
		Ouch,
	};

	// Where some bones start when nothing moves. The model in Art/wrestler has to have them there.
	static const FVector PelvisStart;
	static const FVector HipStart;
	static const FVector AnkleStart;
	static const FVector ShoulderStart;
	static const FVector ElbowStart;
	static const FVector HandStart;
	static FName MouthBone(EMouth Mouth);

	// How much damage it takes until more of it shows: first a plaster, messy hair and a tuft that
	// stands up, then a lump and a black eye, then big plasters, another lump and a missing tooth,
	// and last the stars around their head.
	static constexpr int32 Bruises = 4;
	static constexpr double BruisedAt[Bruises] = {0.25, 0.5, 0.8, 1.15};

	void Reset();
	// What they wear, which says how they celebrate and how much room their arms have. It stays
	// until it is set again.
	void SetLook(int32 Player, const FSumoLook& Look) { Actors[Player].Look = Look; }
	void OnEvent(const sumo::SimEvent& Event, const sumo::SimState& State);
	// Call it after the show's own update. Poses has one for each wrestler in the match.
	void Update(double Seconds, const sumo::SimState& State, const sumo::SimTuning& Rules,
		TConstArrayView<const FSumoPose*> Poses);

	// Outside a match, while they get dressed: everyone stands and looks at the camera, or dances.
	void Dress(double Seconds, TConstArrayView<const FSumoPose*> Poses, TConstArrayView<bool> Dancing);
	// Likes what they put on.
	void Admire(int32 Player);

	const FSumoAct& GetAct(int32 Player) const { return Actors[Player].Act; }
	EMouth GetMouth(int32 Player) const { return Actors[Player].Mouth; }
	EEyes GetEyes(int32 Player) const { return Actors[Player].Eyes; }
	// How much of each stage of damage shows, from 0 to 1 and a little beyond as it pops up.
	double GetBruise(int32 Player, int32 Stage) const { return Actors[Player].Bruise[Stage]; }

private:
	// Something that hangs loose, and swings when what holds it moves.
	struct FDangle
	{
		FVector Value = FVector::ZeroVector;
		FVector Speed = FVector::ZeroVector;

		void Update(double Seconds, const FVector& Push, double Hertz, double Damping, double Most);
	};

	// How the last hit went for someone, until they have control again.
	enum class EHit : uint8
	{
		None,
		Drove,
		Held,
		Bounced,
		Thrown,
	};

	struct FActor
	{
		FSumoLook Look;
		FSumoFigure Figure;
		EMouth Mouth = EMouth::Calm;
		EEyes Eyes = EEyes::Open;
		// Seconds since the face changed. A new one pops in.
		double FaceFor = 1.0;
		// Counts steps by how far they walked, two for each time around.
		double Steps = 0.0;
		// Seconds left of each.
		double Proud = 0.0;
		double Sore = 0.0;
		double OutFor = 0.0;
		double BlinkIn = 2.0;
		EHit Hit = EHit::None;
		// Whose block or bump already said how the hit went. The hit itself comes right after.
		int32 DecidedBy = INDEX_NONE;

		// How the body moves in the world, to make loose things swing.
		FVector LastSpot = FVector::ZeroVector;
		FVector LastSpeed = FVector::ZeroVector;
		bool bKnowsSpot = false;
		FDangle Hair;
		// Where each arm pointed in the last frame, the upper and the lower half, seen from the body.
		FVector ArmWays[2][2];
		bool bKnowsArms = false;

		// What the hits so far did to them.
		double Damage = 0.0;
		double Bruise[Bruises] = {};
		double BruiseSpeed[Bruises] = {};

		FSumoAct Act;
	};

	void Play(FActor& Actor, double Seconds, const sumo::SimState& State, int32 Player,
		const sumo::SimTuning& Rules, const FSumoPose& Pose) const;
	// Goes a share of the way to the wanted figure. A calm face also blinks now and then.
	void Settle(FActor& Actor, const FSumoFigure& Wanted, double Quickness, double Seconds, double Own) const;
	static void SetFace(FActor& Actor, EMouth Mouth, EEyes Eyes = EEyes::Open);
	// Puts them in the middle of a dance. Returns how far the body is turned to the left.
	static double Dance(FSumoFigure& Wanted, ESumoDance Dance, double Time, double Own);
	// Lets the damage show or takes it away, softly.
	static void Hurt(FActor& Actor, double Damage, double Seconds);
	void Bend(FActor& Actor, const FSumoPose& Pose, double Seconds) const;

	FActor Actors[sumo::kMostPlayers];
	double Time = 0.0;
};
