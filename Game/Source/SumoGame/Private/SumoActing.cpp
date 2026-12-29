#include "SumoActing.h"

#include "SumoShow.h"

const FVector FSumoActing::PelvisStart(0.0, 0.0, 45.0);
const FVector FSumoActing::HipStart(19.0, 0.0, 46.0);
const FVector FSumoActing::AnkleStart(21.0, -2.0, 15.0);
const FVector FSumoActing::ShoulderStart(31.0, -3.0, 113.0);
const FVector FSumoActing::ElbowStart(55.7, -3.0, 103.0);
const FVector FSumoActing::HandStart(77.3, 2.5, 92.0);

namespace
{
constexpr double Tau = 2.0 * UE_DOUBLE_PI;
// A bone this small can't be seen. Nothing at all would upset the lighting.
constexpr double Gone = 0.001;
// Long enough to see someone tumble off. After that they watch from the bench.
constexpr double FallTime = 1.3;
// How far a body and the face on it turn toward the camera, in degrees.
constexpr double MostTurn = 24.0;
constexpr double MostFace = 32.0;
const FVector Left(1.0, 0.0, 0.0);
const FVector Front(0.0, 1.0, 0.0);
const FVector Up(0.0, 0.0, 1.0);

double ToNumber(sumo::Fixed Value)
{
	return static_cast<double>(Value.Raw()) / sumo::Fixed::kOneRaw;
}

FQuat Turn(const FVector& Axis, double Degrees)
{
	return FQuat(Axis, FMath::DegreesToRadians(Degrees));
}

// Up and down, from -1 to 1, this many times a second.
double Wave(double Time, double PerSecond, double Start = 0.0)
{
	return FMath::Sin(Tau * (Time * PerSecond + Start));
}

double Smooth(double Value, double Low, double High)
{
	const double Share = FMath::Clamp((Value - Low) / (High - Low), 0.0, 1.0);
	return Share * Share * (3.0 - 2.0 * Share);
}

// How much room a body takes, as two eggs that melt together: the belly and the chest. They are the
// ones from Art/wrestler/model.py, with the clothes on top. The arms stay outside.
struct FBody
{
	// Where a belly starts, and how far it reaches when nothing happens to it.
	FVector Middle = FVector(0.0, 19.0, 80.0);
	FVector Radii = FVector(53.0, 56.0, 47.0);
	double Clothes = 0.0;

	static double ToEgg(const FVector& Point, const FVector& Middle, const FVector& Radii)
	{
		const FVector Near = (Point - Middle) / Radii;
		const double Size = Near.Size();
		return Size * (Size - 1.0) / FMath::Max((Near / Radii).Size(), 1e-6);
	}
	// In centimeters. Less than 0 is inside.
	double Distance(const FVector& Point) const
	{
		constexpr double Soft = 13.0;
		const double Belly = ToEgg(Point, Middle, Radii);
		const double Chest = ToEgg(Point, FVector(0.0, -5.0, 109.0), FVector(31.0, 24.0, 22.0));
		const double Near = FMath::Max(Soft - FMath::Abs(Belly - Chest), 0.0) / Soft;
		return FMath::Min(Belly, Chest) - Near * Near * Near * Soft / 6.0 - Clothes;
	}
	// The shortest way out.
	FVector Out(const FVector& Point) const
	{
		constexpr double Step = 0.5;
		const FVector Ways(Distance(Point + Step * Left) - Distance(Point - Step * Left),
			Distance(Point + Step * Front) - Distance(Point - Step * Front), Distance(Point + Step * Up) - Distance(Point - Step * Up));
		return Ways.GetSafeNormal();
	}
};

// From one way toward another, by so many degrees at the most.
FVector TurnToward(const FVector& From, const FVector& To, double Most)
{
	const double Between = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(From, To), -1.0, 1.0)));
	if (Between <= Most)
	{
		return To;
	}
	return FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(From, To), Most / Between).RotateVector(From).GetSafeNormal();
}

// Points an arm as close to where it's wanted as the body lets it. Both ways are seen from the body,
// and so are the turns that come out. Sleeve is how thick the clothes are around the elbow.
//
// Around a big belly there can be two ways out that are about as short, over it or past it. So it
// starts where the arm was, in Ways, and goes the wanted way by the most it may turn. Or a tiny
// change would flip it from the one to the other.
void PutArm(const FBody& Body, const FVector& Mirror, double Sleeve, const FVector& WantedUpper, const FVector& WantedLower,
	FVector (&Ways)[2], double Most, FQuat& Upper, FQuat& Lower)
{
	const FVector Shoulder = FSumoActing::ShoulderStart * Mirror;
	const FVector UpperRest = (FSumoActing::ElbowStart - FSumoActing::ShoulderStart) * Mirror;
	const FVector LowerRest = (FSumoActing::HandStart - FSumoActing::ElbowStart) * Mirror;
	const double UpperLength = UpperRest.Size();
	const double LowerLength = LowerRest.Size();
	// Where the thumb is, and the flat side of the hand.
	const FVector LowerRestWay = LowerRest / LowerLength;
	const FVector ThumbRest = (Front - LowerRestWay * LowerRestWay.Y).GetSafeNormal();
	const FVector PalmRest = FVector::CrossProduct(LowerRestWay, ThumbRest);

	FVector UpperWay = TurnToward(Ways[0], WantedUpper.GetSafeNormal(), Most);
	FVector LowerWay = TurnToward(Ways[1], WantedLower.GetSafeNormal(), Most);
	constexpr int32 Rounds = 26;
	constexpr int32 RoundsForAll = 14;
	for (int32 Round = 0; Round < Rounds; ++Round)
	{
		// The spot that's in the deepest gets pushed out, until none is in. Right at the shoulder there
		// may be no way out, so the last rounds are for the lower arm and the hand alone.
		double Deepest = 0.05;
		double Reach = 0.0;
		bool bLower = false;
		FVector Out = FVector::ZeroVector;
		const auto Check = [&](const FVector& Point, double Thick, double Along, bool bIsLower)
		{
			const double Deep = Thick - Body.Distance(Point);
			if (Deep > Deepest && (bIsLower || Round < RoundsForAll))
			{
				Deepest = Deep;
				Reach = Along;
				bLower = bIsLower;
				Out = Body.Out(Point);
			}
		};
		const FVector Elbow = Shoulder + UpperWay * UpperLength;
		Check(Shoulder + UpperWay * (0.7 * UpperLength), 6.8 + 0.7 * Sleeve, 0.7 * UpperLength, false);
		Check(Elbow, 6.8 + Sleeve, UpperLength, false);
		Check(Elbow + LowerWay * (0.25 * LowerLength), 6.6 + Sleeve, 0.25 * LowerLength, true);
		Check(Elbow + LowerWay * (0.6 * LowerLength), 6.5, 0.6 * LowerLength, true);
		Check(Elbow + LowerWay * LowerLength, 6.5, LowerLength, true);

		// Close to the body the hand lies flat on it, whichever side of it is nearer. Halfway between
		// the two it does neither, so it never flips.
		const FVector Hand = Elbow + LowerWay * (LowerLength + 6.5);
		Lower = FQuat::FindBetweenVectors(LowerRest, LowerWay);
		const FVector Palm = Lower.RotateVector(PalmRest);
		const FVector Flat = Body.Out(Hand);
		double Twist = FMath::RadiansToDegrees(FMath::Atan2(
			FVector::DotProduct(FVector::CrossProduct(Palm, Flat), LowerWay), FVector::DotProduct(Palm, Flat)));
		Twist -= 180.0 * FMath::RoundToDouble(Twist / 180.0);
		Twist *= (1.0 - FMath::Pow(FMath::Abs(Twist) / 90.0, 6.0)) * (1.0 - Smooth(Body.Distance(Hand), 9.0, 24.0));
		Lower = Turn(LowerWay, Twist) * Lower;

		const FVector Thumb = Lower.RotateVector(ThumbRest);
		Check(Hand, 6.4, LowerLength + 6.5, true);
		for (const double Finger : {-9.8, 0.0, 9.8})
		{
			Check(Hand + Thumb * Finger + LowerWay * 14.5, 4.2, LowerLength + 21.0, true);
		}
		Check(Hand + Thumb * 17.0 + LowerWay * 2.5, 4.0, LowerLength + 9.0, true);
		if (Reach == 0.0)
		{
			break;
		}
		FVector& Turned = bLower ? LowerWay : UpperWay;
		Turned = (Turned + Out * (1.1 * Deepest / Reach)).GetSafeNormal();
	}
	Upper = FQuat::FindBetweenVectors(UpperRest, UpperWay);
	Ways[0] = UpperWay;
	Ways[1] = LowerWay;
}

template <typename Visitor>
void VisitFigures(FSumoFigure& A, const FSumoFigure& B, Visitor&& Visit)
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Visit(A.UpperArm[Side], B.UpperArm[Side]);
		Visit(A.LowerArm[Side], B.LowerArm[Side]);
		Visit(A.Foot[Side], B.Foot[Side]);
	}
	Visit(A.FootPitch, B.FootPitch);
	Visit(A.Rise, B.Rise);
	Visit(A.Bend, B.Bend);
	Visit(A.Tip, B.Tip);
	Visit(A.Turn, B.Turn);
	Visit(A.Spin, B.Spin);
	Visit(A.Nod, B.Nod);
	Visit(A.Face, B.Face);
	Visit(A.Tilt, B.Tilt);
	Visit(A.UpperLid, B.UpperLid);
	Visit(A.LowerLid, B.LowerLid);
	Visit(A.Angry, B.Angry);
	Visit(A.LookLeft, B.LookLeft);
	Visit(A.LookUp, B.LookUp);
	Visit(A.EyeSize, B.EyeSize);
	Visit(A.SmallPupils, B.SmallPupils);
	Visit(A.Cheeks, B.Cheeks);
	Visit(A.Belly, B.Belly);
}

void SetArms(FSumoFigure& Figure, const FVector& Upper, const FVector& Lower)
{
	for (int32 Side = 0; Side < 2; ++Side)
	{
		Figure.UpperArm[Side] = Upper;
		Figure.LowerArm[Side] = Lower;
	}
}
}

void FSumoFigure::MoveToward(const FSumoFigure& Wanted, double Share)
{
	VisitFigures(*this, Wanted, [Share](auto& Now, const auto& Then) { Now += (Then - Now) * Share; });
}

FName FSumoActing::MouthBone(EMouth Mouth)
{
	static const FName Names[] = {TEXT("mouth_calm"), TEXT("mouth_smug"), TEXT("mouth_pressed"), TEXT("mouth_grit"),
		TEXT("mouth_worry"), TEXT("mouth_shock"), TEXT("mouth_laugh"), TEXT("mouth_mad")};
	return Names[static_cast<int32>(Mouth)];
}

void FSumoActing::FDangle::Update(double Seconds, const FVector& Push, double Hertz, double Damping, double Most)
{
	constexpr double LongestStep = 1.0 / 240.0;
	const double Pull = Tau * Hertz;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt32(Seconds / LongestStep), 1, 60);
	const double Step = FMath::Min(Seconds, 0.25) / Steps;
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		Speed += (Push - Value * (Pull * Pull) - Speed * (2.0 * Damping * Pull)) * Step;
		Value += Speed * Step;
	}
	const double Size = Value.Size();
	if (Size > Most)
	{
		Value *= Most / Size;
		Speed *= 0.5;
	}
}

void FSumoActing::Reset()
{
	for (FActor& Actor : Actors)
	{
		const FSumoLook Look = Actor.Look;
		Actor = FActor();
		Actor.Look = Look;
	}
}

void FSumoActing::OnEvent(const sumo::SimEvent& Event, const sumo::SimState& State)
{
	using EType = sumo::SimEvent::Type;
	FActor& Actor = Actors[Event.player];
	switch (Event.type)
	{
	case EType::kLaunched:
	case EType::kMissed:
	case EType::kGuardMissed:
		Actor.Hit = EHit::None;
		break;
	case EType::kPerfectBump:
	case EType::kBlocked:
	case EType::kPerfectBlock:
	{
		// The hit that comes next calls the launcher the one who drove it, also when they bounce off.
		FActor& Other = Actors[Event.other];
		const bool bPerfect = Event.type != EType::kBlocked;
		Actor.Hit = Event.type == EType::kPerfectBump ? EHit::Drove : EHit::Held;
		Actor.DecidedBy = Event.player;
		Actor.Proud = bPerfect ? 0.9 : Actor.Proud;
		Actor.Sore = 0.0;
		Other.Hit = bPerfect ? EHit::Thrown : EHit::Bounced;
		Other.DecidedBy = Event.player;
		break;
	}
	case EType::kBellyHit:
	{
		FActor& Other = Actors[Event.other];
		if (Actor.DecidedBy == INDEX_NONE || Actor.DecidedBy != Other.DecidedBy)
		{
			Actor.Hit = EHit::Drove;
			Other.Hit = EHit::Thrown;
		}
		for (FActor* Each : {&Actor, &Other})
		{
			Each->DecidedBy = INDEX_NONE;
			if (Each->Hit == EHit::Thrown || Each->Hit == EHit::Bounced)
			{
				Each->Proud = 0.0;
				Each->Sore = 0.25 + 0.5 * FMath::Min(ToNumber(Event.strength), 1.5);
			}
		}
		break;
	}
	case EType::kPerfectDodge:
		Actor.Proud = 0.9;
		Actor.Sore = 0.0;
		break;
	case EType::kSaved:
		Actor.Proud = 0.6;
		break;
	case EType::kRoundStarted:
		Reset();
		break;
	default:
		break;
	}
}

void FSumoActing::SetFace(FActor& Actor, EMouth Mouth, EEyes Eyes)
{
	if (Actor.Mouth != Mouth || Actor.Eyes != Eyes)
	{
		Actor.Mouth = Mouth;
		Actor.Eyes = Eyes;
		Actor.FaceFor = 0.0;
	}
}

void FSumoActing::Update(double Seconds, const sumo::SimState& State, const sumo::SimTuning& Rules,
	TConstArrayView<const FSumoPose*> Poses)
{
	Time += Seconds;
	for (int32 Player = 0; Player < Poses.Num(); ++Player)
	{
		FActor& Actor = Actors[Player];
		const FSumoPose& Pose = *Poses[Player];

		// What the body does pushes everything loose the other way.
		if (Seconds > 0.0)
		{
			const FVector Speed = Actor.bKnowsSpot ? (Pose.Location - Actor.LastSpot) / Seconds : FVector::ZeroVector;
			const FVector Jolt = Actor.bKnowsSpot ? (Speed - Actor.LastSpeed) / Seconds : FVector::ZeroVector;
			// The pose faces along X with its left at -Y, the model along Y with its left at X.
			const FVector Felt = Pose.Rotation.Inverse().RotateVector(Jolt);
			const FVector Push = FVector(Felt.Y, -Felt.X, -Felt.Z).GetClampedToMaxSize(40000.0);
			Actor.Hair.Update(Seconds, Push * 0.9, 3.4, 0.16, 30.0);
			Actor.LastSpot = Pose.Location;
			Actor.LastSpeed = Speed;
			Actor.bKnowsSpot = true;
		}
		Hurt(Actor, ToNumber(sumo::Damage(State.wrestlers[Player])), Seconds);
		Play(Actor, Seconds, State, Player, Rules, Pose);
		Bend(Actor, Pose, Seconds);
	}
}

void FSumoActing::Play(FActor& Actor, double Seconds, const sumo::SimState& State, int32 Player,
	const sumo::SimTuning& Rules, const FSumoPose& Pose) const
{
	const sumo::Wrestler& Wrestler = State.wrestlers[Player];
	Actor.FaceFor += Seconds;
	Actor.Proud = FMath::Max(Actor.Proud - Seconds, 0.0);
	if (Wrestler.pause == 0)
	{
		Actor.Sore = FMath::Max(Actor.Sore - Seconds, 0.0);
	}
	Actor.OutFor = Wrestler.out != 0 ? Actor.OutFor + Seconds : 0.0;
	if (Wrestler.recover == 0 && Wrestler.pause == 0 && Wrestler.out == 0)
	{
		Actor.Hit = EHit::None;
	}
	const bool bBeaten = Actor.Hit == EHit::Thrown || Actor.Hit == EHit::Bounced;
	const bool bPleased = Actor.Hit == EHit::Drove || Actor.Hit == EHit::Held;

	// How they move, seen from the body. Everyone breathes and blinks in their own time.
	const FVector Flat(ToNumber(Wrestler.velocity.x), ToNumber(Wrestler.velocity.y), 0.0);
	const FVector Seen = Pose.Rotation.Inverse().RotateVector(Flat);
	const FVector Way = FVector(-Seen.Y, Seen.X, 0.0);
	const double Speed = Way.Size();
	const double Own = 0.37 * Player;
	const double Charge = ToNumber(sumo::ChargeShare(Wrestler, Rules));
	const bool bWon = static_cast<int32>(State.won_by) == Player + 1;
	const bool bRoundOver = State.reset > 0 && Wrestler.out == 0;
	bool bCelebrates = false;
	double DanceTurn = 0.0;
	const bool bMega = Wrestler.mega > 0 || Wrestler.mega_launch != 0;

	FSumoFigure Wanted;
	// Shares of the way to the wanted figure in a second.
	double Quickness = 16.0;

	// Arms crossed on the belly, eyes nearly shut.
	const auto Brace = [&Actor, &Wanted]
	{
		SetFace(Actor, EMouth::Pressed);
		SetArms(Wanted, FVector(0.35, 0.75, 0.6), FVector(-0.2, 0.85, -0.5));
		Wanted.Foot[0] = FVector(9.0, 6.0, 0.0);
		Wanted.Foot[1] = FVector(-9.0, 6.0, 0.0);
		Wanted.Rise = -7.0;
		Wanted.Nod = 8.0;
		Wanted.UpperLid = 0.55;
		Wanted.LowerLid = 0.3;
		Wanted.Angry = 14.0;
		Wanted.Cheeks = 0.8;
	};

	if (Wrestler.out != 0 && (Actor.OutFor < FallTime || State.players == 2))
	{
		// Over the edge, with arms and legs everywhere.
		SetFace(Actor, EMouth::Shock);
		const double Flap = Wave(Time, 5.0, Own);
		Wanted.UpperArm[0] = FVector(0.7, 0.2, 0.5 + 0.7 * Flap);
		Wanted.LowerArm[0] = FVector(0.6, 0.2, 0.6 + 0.8 * Flap);
		Wanted.UpperArm[1] = FVector(0.7, 0.2, 0.5 - 0.7 * Flap);
		Wanted.LowerArm[1] = FVector(0.6, 0.2, 0.6 - 0.8 * Flap);
		Wanted.Foot[0] = FVector(8.0, 14.0 + 18.0 * Flap, 10.0);
		Wanted.Foot[1] = FVector(-8.0, 14.0 - 18.0 * Flap, 10.0);
		Wanted.EyeSize = 1.18;
		Wanted.SmallPupils = 1.0;
		Wanted.UpperLid = 0.0;
		Quickness = 30.0;
	}
	else if (Wrestler.out != 0)
	{
		// On the bench. They cheer when they jump, and that shows as a pose in the air.
		const bool bJumps = Actor.LastSpeed.Z > 40.0 || Actor.LastSpeed.Z < -40.0;
		SetFace(Actor, bJumps ? EMouth::Laugh : EMouth::Calm, bJumps ? EEyes::Happy : EEyes::Open);
		if (bJumps)
		{
			SetArms(Wanted, FVector(0.62, 0.0, 0.9), FVector(0.25, 0.1, 0.95));
		}
		Wanted.LookLeft = 0.7 * Wave(Time, 0.23, Own);
	}
	else if (Wrestler.pause > 0)
	{
		// Belly against belly.
		if (Actor.Hit == EHit::Drove)
		{
			SetFace(Actor, bMega ? EMouth::Mad : EMouth::Grit);
			Wanted.Cheeks = bMega ? 0.0 : 1.0;
			Wanted.Angry = 18.0;
			Wanted.UpperLid = 0.3;
			SetArms(Wanted, FVector(0.6, -0.8, 0.1), FVector(0.5, -0.7, 0.3));
		}
		else if (Actor.Hit == EHit::Held)
		{
			Brace();
		}
		else
		{
			// Bouncing off a block hurts less than it surprises.
			SetFace(Actor, EMouth::Shock, Actor.Hit == EHit::Bounced ? EEyes::Open : EEyes::Ouch);
			SetArms(Wanted, FVector(0.7, 0.7, 0.2), FVector(0.3, 0.9, 0.2));
			Wanted.Foot[0] = FVector(4.0, 14.0, 4.0);
			Wanted.Foot[1] = FVector(-4.0, 14.0, 4.0);
			Wanted.FootPitch = FVector(-25.0, -25.0, 0.0);
			Wanted.EyeSize = 1.2;
			Wanted.SmallPupils = 1.0;
			Wanted.UpperLid = 0.0;
		}
		Quickness = 45.0;
	}
	else if (Wrestler.teeter > 0)
	{
		// Windmills on one leg.
		SetFace(Actor, EMouth::Worry);
		const double Round = Time * 2.6 + Own;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double Spin = Wave(Round, 1.0, 0.5 * Side);
			const double Lift = Wave(Round, 1.0, 0.5 * Side + 0.25);
			Wanted.UpperArm[Side] = FVector(0.7, 0.7 * Spin, 0.9 * Lift);
			Wanted.LowerArm[Side] = FVector(0.45, 0.8 * Spin, 0.9 * Lift);
		}
		const int32 Raised = Way.X > 0.0 ? 1 : 0;
		Wanted.Foot[Raised] = FVector(Raised == 0 ? 26.0 : -26.0, 22.0, 24.0 + 7.0 * Wave(Time, 3.4));
		Wanted.FootPitch[Raised] = -25.0;
		Wanted.Tip = 6.0 * Wave(Time, 1.7, Own);
		Wanted.LookUp = -0.8;
		Wanted.EyeSize = 1.12;
		Wanted.SmallPupils = 0.8;
		Wanted.UpperLid = 0.0;
		Quickness = 28.0;
	}
	else if (bWon || (bRoundOver && !bBeaten))
	{
		// Arms up, and nothing they still press matters. Whoever won the match dances on.
		bCelebrates = true;
		SetFace(Actor, EMouth::Laugh, EEyes::Happy);
		DanceTurn = Dance(Wanted, Actors[Player].Look.GetDance(), Time, Own);
	}
	else if (Wrestler.launch > 0)
	{
		// Belly first, and the rest comes after.
		SetFace(Actor, bMega ? EMouth::Mad : EMouth::Grit);
		Wanted.Cheeks = bMega ? 0.0 : 0.6;
		SetArms(Wanted, FVector(0.75, -0.75, 0.25), FVector(0.45, -0.9, 0.35));
		Wanted.Foot[0] = FVector(2.0, -26.0, 12.0);
		Wanted.Foot[1] = FVector(-2.0, -26.0, 12.0);
		Wanted.FootPitch = FVector(40.0, 40.0, 0.0);
		Wanted.Bend = -8.0;
		Wanted.Angry = 20.0;
		Wanted.UpperLid = 0.28;
		Wanted.EyeSize = bMega ? 1.15 : 1.0;
		Quickness = 40.0;
	}
	else if (Wrestler.recover > 0 && Actor.Hit == EHit::Thrown)
	{
		// Sent flying, tongue out.
		SetFace(Actor, EMouth::Shock);
		const double Flap = Wave(Time, 4.0, Own);
		SetArms(Wanted, FVector(0.8, 0.65, 0.1 + 0.3 * Flap), FVector(0.3, 0.85, 0.2 + 0.3 * Flap));
		const double Fly = FMath::Min(Speed / 5.0, 1.0);
		Wanted.Foot[0] = Fly * FVector(8.0, 38.0, 16.0 + 6.0 * Flap);
		Wanted.Foot[1] = Fly * FVector(-8.0, 38.0, 16.0 - 6.0 * Flap);
		Wanted.FootPitch = Fly * FVector(-40.0, -40.0, 0.0);
		Wanted.Rise = 4.0 * Fly;
		Wanted.Nod = 12.0;
		Wanted.EyeSize = 1.2;
		Wanted.SmallPupils = 1.0;
		Wanted.UpperLid = 0.0;
		Quickness = 30.0;
	}
	else if (Wrestler.recover > 0 && !bPleased)
	{
		// Nothing was there, or a block that didn't give. Flails to a stop.
		SetFace(Actor, EMouth::Worry);
		const double Flap = Wave(Time, 5.0, Own);
		Wanted.UpperArm[0] = FVector(0.95, 0.3, 0.3 + 0.5 * Flap);
		Wanted.UpperArm[1] = FVector(0.95, 0.3, 0.3 - 0.5 * Flap);
		Wanted.LowerArm[0] = FVector(0.7, 0.4, 0.4 + 0.6 * Flap);
		Wanted.LowerArm[1] = FVector(0.7, 0.4, 0.4 - 0.6 * Flap);
		Wanted.Foot[0] = FVector(4.0, 16.0, 0.0);
		Wanted.Foot[1] = FVector(-4.0, 6.0, 0.0);
		Wanted.EyeSize = 1.08;
		Wanted.SmallPupils = 0.5;
		Wanted.LookLeft = 0.5 * Flap;
		Quickness = 24.0;
	}
	else if (Wrestler.Blocks())
	{
		Brace();
		Quickness = 45.0;
	}
	else if (Wrestler.Steps())
	{
		// Slides aside with a look at whoever flies past.
		SetFace(Actor, EMouth::Smug);
		const double Side = Way.X >= 0.0 ? 1.0 : -1.0;
		SetArms(Wanted, FVector(0.8, -0.2, 0.35), FVector(0.55, 0.1, 0.8));
		Wanted.Foot[Side > 0.0 ? 0 : 1] = FVector(22.0 * Side, 0.0, 2.0);
		Wanted.Foot[Side > 0.0 ? 1 : 0] = FVector(-4.0 * Side, 0.0, 9.0);
		Wanted.Tip = -9.0 * Side;
		Wanted.LookLeft = -0.9 * Side;
		Wanted.UpperLid = 0.35;
		Quickness = 40.0;
	}
	else if (Wrestler.charge > 0)
	{
		// Winds up: down, back, and shaking when there's no more room.
		SetFace(Actor, bMega ? EMouth::Mad : EMouth::Grit);
		const double Shake = Charge >= 1.0 ? Wave(Time, 14.0) : 0.0;
		SetArms(Wanted, FVector(0.75, -0.55 * Charge - 0.1, -0.1), FVector(0.4, 0.35 - 0.5 * Charge, -0.7 + 0.5 * Charge));
		Wanted.Foot[0] = Charge * FVector(9.0, -3.0, 0.0);
		Wanted.Foot[1] = Charge * FVector(-9.0, -3.0, 0.0);
		Wanted.Rise = -13.0 * Charge + 0.7 * Shake;
		Wanted.Bend = -7.0 * Charge;
		Wanted.Tip = 1.2 * Shake;
		Wanted.Nod = 14.0 * Charge;
		Wanted.UpperLid = 0.2 + 0.16 * Charge;
		Wanted.LowerLid = 0.22 * Charge;
		Wanted.Angry = 20.0;
		Wanted.SmallPupils = 0.35 * Charge;
		Wanted.Cheeks = bMega ? 0.0 : 0.4 + 0.6 * Charge;
	}
	else
	{
		// Stands or waddles. The feet follow the way they go, and the arms swing along.
		Actor.Steps += Speed * Seconds * 1.3;
		const double Stride = FMath::Min(Speed / 3.0, 1.0);
		const FVector Ahead = Speed > 0.1 ? Way / Speed : FVector::ZeroVector;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double Swing = Wave(Actor.Steps, 1.0, 0.5 * Side);
			const double Lift = FMath::Max(Wave(Actor.Steps, 1.0, 0.5 * Side + 0.25), 0.0);
			Wanted.Foot[Side] = Stride * (Ahead * (15.0 * Swing) + FVector(0.0, 0.0, 13.0 * Lift));
			Wanted.UpperArm[Side] = FVector(0.9, 0.05 - 0.45 * Stride * Swing, -0.45 + 0.35 * Stride);
			Wanted.LowerArm[Side] = FVector(0.5, 0.35 - 0.5 * Stride * Swing, -0.7 + 0.5 * Stride);
		}
		const double Breath = Wave(Time, 0.55, Own);
		Wanted.Rise = 1.2 * Breath * (1.0 - Stride);
		Wanted.Tilt = 3.0 * Wave(Actor.Steps, 1.0) * Stride;
		// Looks around a little, in jumps like real eyes.
		Wanted.LookLeft = 0.35 * FMath::RoundToDouble(1.4 * Wave(Time, 0.31, 2.0 * Own));
		if (Actor.Proud > 0.0)
		{
			SetFace(Actor, EMouth::Smug, EEyes::Happy);
			SetArms(Wanted, FVector(0.95, -0.1, -0.15), FVector(-0.35, 0.3, -0.75));
		}
		else if (Actor.Sore > 0.0)
		{
			SetFace(Actor, EMouth::Worry);
			Wanted.UpperLid = 0.3;
			Wanted.Angry = -16.0;
		}
		else if (bPleased)
		{
			// Slides back from a hit that went their way.
			SetFace(Actor, EMouth::Smug);
			SetArms(Wanted, FVector(0.95, 0.1, -0.05), FVector(0.6, 0.2, -0.3));
		}
		else if (bMega)
		{
			// Can hardly hold it in.
			SetFace(Actor, EMouth::Mad);
			Wanted.EyeSize = 1.12;
			Wanted.SmallPupils = 0.9;
			Wanted.UpperLid = 0.0;
			Wanted.LookLeft = 0.8 * Wave(Time, 2.7, Own);
			Wanted.LookUp = 0.8 * Wave(Time, 2.7, Own + 0.25);
			Wanted.Tip += 2.5 * Wave(Time, 7.0);
		}
		else
		{
			// Someone who took a lot has a hard time smiling.
			SetFace(Actor, Actor.Damage >= BruisedAt[2] ? EMouth::Worry : EMouth::Calm);
		}
	}
	if (!bCelebrates && Wrestler.out == 0)
	{
		// The more it hurts, the more they sway and slump.
		const double Tired = FMath::SmoothStep(0.4, 1.3, Actor.Damage);
		Wanted.Tip += 5.0 * Tired * Wave(Time, 0.45, Own);
		Wanted.Tilt += 8.0 * Tired * Wave(Time, 0.45, Own + 0.15);
		Wanted.Bend += 3.0 * Tired;
		Wanted.Nod += 5.0 * Tired;
	}

	// The camera sees most of a match from the side, so everyone turns toward it a little, as in
	// a play. The face does more of it, but not all: the belly below it would twist.
	const FVector Camera = Pose.Rotation.Inverse().RotateVector(FVector(0.0, 1.0, 0.0));
	const double Aside = FMath::RadiansToDegrees(FMath::Atan2(-Camera.Y, Camera.X));
	// Someone with their back to it keeps looking ahead.
	const double Turned = FMath::Clamp((150.0 - FMath::Abs(Aside)) / 40.0, 0.0, 1.0);
	// Belly to belly, they have to face each other.
	const bool bTouches = Wrestler.pause > 0 || Wrestler.launch > 0;
	Wanted.Turn = Turned * (bTouches ? 0.4 : 1.0) * FMath::Clamp(0.27 * Aside, -MostTurn, MostTurn);
	Wanted.Face = Turned * FMath::Clamp(0.36 * Aside, -MostFace, MostFace);
	Wanted.Nod -= 7.0 * Turned;
	if (bCelebrates)
	{
		// The best face of the match is for the people on the couch, so all of them turns to it. The
		// short way around, and never back the other way from there.
		Wanted.Spin = Aside;
		Wanted.Spin += 360.0 * FMath::RoundToDouble((Actor.Figure.Spin - Aside) / 360.0);
		Wanted.Turn = DanceTurn;
		Wanted.Face = 0.0;
	}

	Settle(Actor, Wanted, Quickness, Seconds, Own);
}

void FSumoActing::Settle(FActor& Actor, const FSumoFigure& Wanted, double Quickness, double Seconds, double Own) const
{
	// A blink now and then, but not in the middle of something.
	Actor.BlinkIn -= Seconds;
	if (Actor.BlinkIn < -0.12)
	{
		Actor.BlinkIn = 2.3 + 1.1 * Wave(Time, 0.17, Own);
	}
	const bool bCalm = Actor.Mouth == EMouth::Calm || Actor.Mouth == EMouth::Smug;
	if (Actor.BlinkIn < 0.0 && bCalm)
	{
		Actor.Figure.UpperLid = 0.62;
		Actor.Figure.LowerLid = 0.45;
	}
	else
	{
		Actor.Figure.MoveToward(Wanted, 1.0 - FMath::Exp(-Quickness * Seconds));
	}
}

void FSumoActing::Admire(int32 Player)
{
	Actors[Player].Proud = 0.7;
	Actors[Player].Hair.Speed += FVector(220.0, 60.0, 0.0);
}

void FSumoActing::Dress(double Seconds, TConstArrayView<const FSumoPose*> Poses, TConstArrayView<bool> Dancing)
{
	Time += Seconds;
	for (int32 Player = 0; Player < Poses.Num(); ++Player)
	{
		FActor& Actor = Actors[Player];
		const double Own = 0.37 * Player;
		Actor.FaceFor += Seconds;
		Actor.Proud = FMath::Max(Actor.Proud - Seconds, 0.0);
		Actor.Hair.Update(Seconds, FVector::ZeroVector, 3.4, 0.16, 30.0);
		Hurt(Actor, 0.0, Seconds);

		FSumoFigure Wanted;
		if (Dancing[Player])
		{
			SetFace(Actor, EMouth::Laugh, EEyes::Happy);
			Wanted.Turn = Dance(Wanted, Actors[Player].Look.GetDance(), Time, Own);
		}
		else
		{
			const double Breath = Wave(Time, 0.55, Own);
			Wanted.Rise = 1.2 * Breath;
			Wanted.LookLeft = 0.35 * FMath::RoundToDouble(1.4 * Wave(Time, 0.31, 2.0 * Own));
			SetFace(Actor, Actor.Proud > 0.0 ? EMouth::Laugh : EMouth::Calm);
			if (Actor.Proud > 0.0)
			{
				// Shows off the new thing, with a little hop.
				SetArms(Wanted, FVector(0.9, 0.2, 0.25), FVector(0.55, 0.3, 0.75));
				Wanted.Rise = 14.0 * FMath::Max(FMath::Sin(2.2 * UE_DOUBLE_PI * Actor.Proud), 0.0);
				Wanted.Foot[0].Z = Wanted.Foot[1].Z = 0.6 * Wanted.Rise;
				Wanted.EyeSize = 1.08;
			}
		}
		Settle(Actor, Wanted, 16.0, Seconds, Own);
		Bend(Actor, *Poses[Player], Seconds);
	}
}

double FSumoActing::Dance(FSumoFigure& Wanted, ESumoDance Dance, double Time, double Own)
{
	switch (Dance)
	{
	case ESumoDance::Drum:
	{
		// The hands take turns, and the belly gives a little under each.
		const double Beat = Wave(Time, 2.6, Own);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double Hits = Side == 0 ? Beat : -Beat;
			Wanted.UpperArm[Side] = FVector(0.35, 0.75, 0.6 + 0.2 * Hits);
			Wanted.LowerArm[Side] = FVector(-0.2, 0.85, -0.05 + 0.65 * Hits);
			Wanted.Foot[Side] = FVector(Side == 0 ? 6.0 : -6.0, 0.0, 7.0 * FMath::Max(-Hits, 0.0));
		}
		Wanted.Belly = 0.55 * FMath::Abs(Beat);
		Wanted.Tip = 5.0 * Beat;
		Wanted.Bend = -7.0;
		Wanted.Rise = -4.0 + 3.0 * FMath::Abs(Beat);
		return 8.0 * Beat;
	}
	case ESumoDance::Chicken:
	{
		const double Flap = Wave(Time, 3.2, Own);
		const double Step = Wave(Time, 1.6, Own);
		// The hands stay on the chest, and the elbows are the wings.
		SetArms(Wanted, FVector(0.95, 0.15, 0.25 + 0.6 * Flap), FVector(-0.75, 0.5, -0.1 - 0.7 * Flap));
		Wanted.Foot[0] = FVector(4.0, 10.0 * FMath::Max(Step, 0.0), 15.0 * FMath::Max(Step, 0.0));
		Wanted.Foot[1] = FVector(-4.0, 10.0 * FMath::Max(-Step, 0.0), 15.0 * FMath::Max(-Step, 0.0));
		Wanted.FootPitch = FVector(25.0 * FMath::Max(Step, 0.0), 25.0 * FMath::Max(-Step, 0.0), 0.0);
		Wanted.Bend = 9.0;
		Wanted.Nod = 8.0 + 14.0 * Flap;
		Wanted.Tip = -6.0 * Step;
		return 14.0 * Step;
	}
	case ESumoDance::Twist:
	{
		const double Swing = Wave(Time, 1.5, Own);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double Way = Side == 0 ? Swing : -Swing;
			Wanted.UpperArm[Side] = FVector(0.95, 0.35 * Way, -0.1);
			Wanted.LowerArm[Side] = FVector(-0.25, 0.85, 0.35 + 0.25 * Way);
			Wanted.Foot[Side] = FVector(Side == 0 ? 7.0 : -7.0, 7.0 * Way, 0.0);
		}
		Wanted.Rise = -9.0 + 6.0 * Wave(Time, 0.4, Own);
		Wanted.Tilt = 8.0 * Swing;
		return 34.0 * Swing;
	}
	default:
	{
		const double Pump = Wave(Time, 2.2, Own);
		Wanted.UpperArm[0] = FVector(0.62, 0.05, 0.75 + 0.25 * Pump);
		Wanted.UpperArm[1] = FVector(0.62, 0.05, 0.75 - 0.25 * Pump);
		Wanted.LowerArm[0] = FVector(0.25, 0.1, 0.9);
		Wanted.LowerArm[1] = FVector(0.25, 0.1, 0.9);
		Wanted.Foot[0] = FVector(3.0, 4.0, 16.0 * FMath::Max(Pump, 0.0));
		Wanted.Foot[1] = FVector(-3.0, 4.0, 16.0 * FMath::Max(-Pump, 0.0));
		Wanted.Rise = 4.0 * FMath::Abs(Pump);
		Wanted.Tip = 7.0 * Pump;
		Wanted.Nod = -4.0;
		return 0.0;
	}
	}
}

void FSumoActing::Hurt(FActor& Actor, double Damage, double Seconds)
{
	Actor.Damage = Damage;
	for (int32 Stage = 0; Stage < Bruises; ++Stage)
	{
		const double Wanted = Damage >= BruisedAt[Stage] ? 1.0 : 0.0;
		// It pops up past its size, and shrinks without that.
		const double Pull = Wanted > 0.0 ? 420.0 : 900.0;
		const double Drag = Wanted > 0.0 ? 14.0 : 60.0;
		double& Value = Actor.Bruise[Stage];
		double& Speed = Actor.BruiseSpeed[Stage];
		for (double Rest = FMath::Min(Seconds, 0.25); Rest > 0.0; Rest -= 1.0 / 120.0)
		{
			const double Step = FMath::Min(Rest, 1.0 / 120.0);
			Speed += Step * (Pull * (Wanted - Value) - Drag * Speed);
			Value += Step * Speed;
		}
		Value = FMath::Clamp(Value, 0.0, 1.5);
	}
}

void FSumoActing::Bend(FActor& Actor, const FSumoPose& Pose, double Seconds) const
{
	const FSumoFigure& Figure = Actor.Figure;
	TMap<FName, FTransform>& Bones = Actor.Act.Bones;
	const auto Set = [&Bones](const TCHAR* Bone, const FQuat& Rotation, const FVector& Shift = FVector::ZeroVector,
		double Size = 1.0) { Bones.Add(FName(Bone), FTransform(Rotation, Shift, FVector(Size))); };

	const FQuat Body = Turn(Front, Figure.Tip) * Turn(Left, -Figure.Bend) * Turn(Up, -Figure.Turn);
	const FVector Rise(0.0, 0.0, Figure.Rise);
	Set(TEXT("root"), Turn(Up, -Figure.Spin));
	Set(TEXT("pelvis"), Body, Rise);
	Set(TEXT("head"), Turn(Up, -Figure.Face) * Turn(Front, Figure.Tilt) * Turn(Left, -Figure.Nod));

	// What a hit or a stop does to the belly, on top of the squash of the whole body.
	const double Swollen = FMath::Max(Pose.BellySize - 1.0, 0.0) + 0.2 * Figure.Belly;
	Set(TEXT("belly"), FQuat::Identity, FVector(-Pose.BellyShift.Y, Pose.BellyShift.X, Pose.BellyShift.Z),
		1.0 + 0.12 * Swollen);

	const double Bulge = FMath::Min(Swollen / 0.33, 2.0);
	FBody Room;
	Room.Clothes = Actor.Look.GetClothes();
	const FVector Shift = Bones[TEXT("belly")].GetTranslation();
	Room.Middle += FVector(0.45 * Shift.X, 0.5 * Shift.Y + 2.0 * Bulge, 0.45 * Shift.Z);
	Room.Radii += FVector(9.0 * Bulge, 0.35 * FMath::Max(Shift.Y, 0.0) + 12.0 * Bulge, 5.0 * Bulge);
	Room.Middle += Pose.Mega * FVector(0.0, 4.0, -10.0);
	Room.Radii += Pose.Mega * FVector(27.0, 13.0, 8.0);

	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bLeft = Side == 0;
		const FVector Mirror(bLeft ? 1.0 : -1.0, 1.0, 1.0);
		const FQuat FromBody = Body.Inverse();

		// Arms: each bone gets turned from where it points at rest to where it should.
		FQuat Upper, Lower;
		// Fast enough for a launch, and too slow to flicker.
		PutArm(Room, Mirror, Actor.Look.GetSleeves(), Figure.UpperArm[Side] * Mirror, Figure.LowerArm[Side] * Mirror,
			Actor.ArmWays[Side], Actor.bKnowsArms ? 1500.0 * Seconds : 360.0, Upper, Lower);
		Set(bLeft ? TEXT("upperarm_l") : TEXT("upperarm_r"), Upper);
		Set(bLeft ? TEXT("lowerarm_l") : TEXT("lowerarm_r"), Upper.Inverse() * Lower);

		// Legs: they stretch to wherever the foot is.
		const FVector Hip = PelvisStart + Rise + Body.RotateVector(HipStart * Mirror - PelvisStart);
		const FVector Ankle = AnkleStart * Mirror + Figure.Foot[Side];
		const FVector Rest = (AnkleStart - HipStart) * Mirror;
		const FQuat Leg = FQuat::FindBetweenVectors(Rest, Ankle - Hip);
		Set(bLeft ? TEXT("thigh_l") : TEXT("thigh_r"), FromBody * Leg);
		Set(bLeft ? TEXT("foot_l") : TEXT("foot_r"), Leg.Inverse() * Turn(Left, -Figure.FootPitch[Side]),
			Leg.Inverse().RotateVector(Ankle - Hip) - Rest);
	}

	Actor.bKnowsArms = true;

	// Loose ends lean the way they swing.
	const auto Swing = [](const FVector& Value, double Share)
	{
		return Turn(Front, FMath::Clamp(Value.X * Share, -70.0, 70.0)) * Turn(Left, -FMath::Clamp(Value.Y * Share, -70.0, 70.0));
	};
	Set(TEXT("hair"), Swing(Actor.Hair.Value, 1.1), FVector(0.0, 0.0, FMath::Clamp(0.2 * Actor.Hair.Value.Z, -5.0, 5.0)));
	// The tongue hangs down, so it turns the other way.
	Set(TEXT("tongue"), Swing(-Actor.Hair.Value, 1.0));

	// The face. A new one starts too big and settles.
	const double Settle = FMath::Exp(-14.0 * Actor.FaceFor);
	const double Pop = 1.0 + 0.35 * Settle * FMath::Cos(40.0 * Actor.FaceFor);
	for (int32 Index = 0; Index <= static_cast<int32>(EMouth::Mad); ++Index)
	{
		const EMouth Mouth = static_cast<EMouth>(Index);
		Bones.Add(MouthBone(Mouth), FTransform(FQuat::Identity, FVector::ZeroVector, FVector(Mouth == Actor.Mouth ? Pop : Gone)));
	}
	Set(TEXT("happy"), FQuat::Identity, FVector::ZeroVector, Actor.Eyes == EEyes::Happy ? 1.0 : Gone);
	Set(TEXT("ouch"), FQuat::Identity, FVector::ZeroVector, Actor.Eyes == EEyes::Ouch ? 1.0 : Gone);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const bool bLeft = Side == 0;
		const double Out = bLeft ? 1.0 : -1.0;
		Set(bLeft ? TEXT("eye_l") : TEXT("eye_r"), FQuat::Identity, FVector::ZeroVector,
			Actor.Eyes == EEyes::Open ? Figure.EyeSize * (1.0 + 0.5 * (Pop - 1.0)) : Gone);
		// Both look a little inward, or they'd seem to stare past you.
		Set(bLeft ? TEXT("gaze_l") : TEXT("gaze_r"),
			Turn(Up, -40.0 * Figure.LookLeft + 8.0 * Out) * Turn(Left, 40.0 * Figure.LookUp));
		// The black eye doesn't open all the way.
		const double Upper = bLeft ? Figure.UpperLid : FMath::Max(Figure.UpperLid, 0.42 * FMath::Min(Actor.Bruise[1], 1.0));
		// At rest the lids meet in the middle. Open, they are rolled up behind the eye.
		Set(bLeft ? TEXT("lidup_l") : TEXT("lidup_r"),
			Turn(Front, -Figure.Angry * Out) * Turn(Left, 75.0 - 150.0 * Upper));
		Set(bLeft ? TEXT("liddown_l") : TEXT("liddown_r"),
			Turn(Front, 0.3 * Figure.Angry * Out) * Turn(Left, -75.0 + 150.0 * Figure.LowerLid));
		// The brows go up with big eyes and down with angry ones.
		const double Raised = 20.0 * (Figure.EyeSize - 1.0) - 0.12 * FMath::Max(Figure.Angry, 0.0) + (Actor.Eyes == EEyes::Happy ? 2.5 : 0.0);
		Set(bLeft ? TEXT("brow_l") : TEXT("brow_r"), Turn(Front, -0.9 * Figure.Angry * Out), FVector(0.0, 0.0, Raised));
	}

	// What the hits did to them. Every head and body has all of it, and most of it is tucked away.
	const auto Grow = [&Set](const TCHAR* Bone, double Size, const FQuat& Rotation = FQuat::Identity)
	{ Set(Bone, Rotation, FVector::ZeroVector, FMath::Max(Size, Gone)); };
	// Lumps keep growing.
	const double More = 0.85 + 0.25 * FMath::Clamp(Actor.Damage, 0.0, 1.5);
	Grow(TEXT("nose_plaster"), Actor.Bruise[0]);
	Grow(TEXT("cowlick"), Actor.Bruise[0], Swing(Actor.Hair.Value, 0.9));
	Grow(TEXT("lump_l"), Actor.Bruise[1] * More);
	Grow(TEXT("black_eye"), Actor.Bruise[1]);
	Grow(TEXT("lump_r"), Actor.Bruise[2] * More);
	Grow(TEXT("stars"), Actor.Bruise[3], Turn(Front, 9.0 * Wave(Time, 0.9)) * Turn(Up, 210.0 * Time));
	const double Tooth = Actor.Bruise[2] > 0.5 ? Gone : 1.0;
	Grow(TEXT("tooth_grit"), Tooth);
	Grow(TEXT("tooth_worry"), Tooth);
	Grow(TEXT("tooth_mad"), Tooth);

	TMap<FName, float>& Shapes = Actor.Act.Shapes;
	Shapes.Add(TEXT("messy"), static_cast<float>(FMath::Clamp((Actor.Damage - 0.1) / 0.7, 0.0, 1.0) * FMath::Min(Actor.Bruise[0], 1.0)));
	Shapes.Add(TEXT("no_strip"), static_cast<float>(1.0 - FMath::Min(Actor.Bruise[0], 1.1)));
	Shapes.Add(TEXT("no_cross"), static_cast<float>(1.0 - FMath::Min(Actor.Bruise[2], 1.1)));
	Shapes.Add(TEXT("belly_bulge"), static_cast<float>(Bulge));
	Shapes.Add(TEXT("belly_mega"), static_cast<float>(Pose.Mega));
	Shapes.Add(TEXT("belly_squash"), static_cast<float>(FMath::Clamp(0.8 * (1.0 - Pose.Scale.X / Pose.Size), 0.0, 0.5)));
	Shapes.Add(TEXT("cheeks"), static_cast<float>(Figure.Cheeks));
	Shapes.Add(TEXT("small_pupils"), static_cast<float>(Figure.SmallPupils));
}
