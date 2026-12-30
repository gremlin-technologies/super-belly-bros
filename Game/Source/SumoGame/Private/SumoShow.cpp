#include "SumoShow.h"

#include "SumoUnits.h"

namespace
{
constexpr double Gravity = 2000.0;
// With the hat.
constexpr double TopOfHead = 285.0;
// How much further a mega belly reaches than one that only grew with the rest, in centimeters
// before growing. Art/wrestler/model.py has the shape.
constexpr double MegaReach = 16.5;
constexpr double LowestFall = -1500.0;
// Of a wrestler, for lying on the floor.
constexpr double Tall = 215.0;
constexpr double HalfThick = 60.0;
// Long enough to see someone tumble off before they turn up on the bench.
constexpr double FallTime = 1.3;
constexpr double BetweenSeats = 150.0;
// How high a jump on the bench goes, and how fast it has to start for that.
constexpr double BenchJump = 68.0;
const double BenchJumpSpeed = FMath::Sqrt(2.0 * Gravity * BenchJump);
// The ring this camera was set up for.
constexpr double UsualRing = 455.0;
// Far enough back to show the whole ring.
const FVector CameraRest(0.0, 1250.0, 760.0);
const FVector LookAtRest(0.0, 0.0, 60.0);

double Number(sumo::Fixed Value)
{
	return static_cast<double>(Value.Raw()) / sumo::Fixed::kOneRaw;
}

FVector Flat(const sumo::Vec2& Value)
{
	return FVector(Number(Value.x), Number(Value.y), 0.0);
}

// A share of the way there each second, the same at any frame rate.
double Toward(double From, double To, double PerSecond, double Seconds)
{
	return To + (From - To) * FMath::Exp(-PerSecond * Seconds);
}
}

void FSumoSpring::Update(double Seconds, double Hertz, double Damping)
{
	constexpr double LongestStep = 1.0 / 480.0;
	const double Pull = 2.0 * UE_DOUBLE_PI * Hertz;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt32(Seconds / LongestStep), 1, 480);
	const double Step = FMath::Min(Seconds, 1.0) / Steps;
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		Speed -= (Pull * Pull * Value + 2.0 * Damping * Pull * Speed) * Step;
		Value += Speed * Step;
	}
}

void FSumoShow::SetTuning(const sumo::ShowTuning& InTuning, const sumo::SimTuning& InRules)
{
	Tuning = InTuning;
	Rules = InRules;
	if (Tuning.show < sumo::Fixed::FromRatio(1, 2))
	{
		Tuning = sumo::ShowTuning();
	}
}

void FSumoShow::Reset()
{
	for (FBody& Body : Bodies)
	{
		Body = FBody();
	}
	Zoom = 0.0;
	Shake = 0.0;
	Landings.Reset();
}

void FSumoShow::OnEvent(const sumo::SimEvent& Event, const sumo::SimState& State)
{
	using EType = sumo::SimEvent::Type;
	const double Strength = Number(Event.strength);
	FBody& Body = Bodies[Event.player];
	switch (Event.type)
	{
	case EType::kLaunched:
		// Stretches out as it goes.
		Body.Squash.Speed += (0.4 + Strength) * 9.0 * Number(Tuning.squash);
		break;
	case EType::kBellyHit:
	{
		const double Size = FMath::Min(Strength, 1.6);
		Zoom = FMath::Max(Zoom, FMath::Min(Size, 1.2));
		Shake = FMath::Max(Shake, Size);
		HitSpot = SumoUnits::ToWorld(Event.position);
		for (const uint8 Player : {Event.player, Event.other})
		{
			FBody& Hit = Bodies[Player];
			const double Knock = Flat(State.wrestlers[Player].velocity).Size();
			Hit.PressedFlat = Number(Tuning.squash) * FMath::Pow(Size, 0.6);
			Hit.Flash = FMath::Max(Hit.Flash, FMath::Clamp(1.5 * Size - 0.5, 0.0, 1.0));
			Hit.bCaughtOut = false;
			// High enough to come down at about the hop's height for a 10 m/s knock.
			const double Hop = 100.0 * Number(Tuning.hop) * FMath::Square(Knock / 10.0);
			Hit.ClimbSpeed = FMath::Sqrt(2.0 * Gravity * Hop);
		}
		break;
	}
	case EType::kGuardStarted:
		if (Event.direction == sumo::Vec2())
		{
			Body.Squash.Speed -= 5.0 * Number(Tuning.squash);
		}
		else
		{
			// A little hop aside.
			Body.ClimbSpeed = FMath::Sqrt(2.0 * Gravity * 14.0 * FMath::Max(Number(Tuning.hop), 0.0));
		}
		break;
	case EType::kGuardMissed:
		Body.bCaughtOut = true;
		break;
	case EType::kPerfectBlock:
	case EType::kPerfectDodge:
		Body.Flash = 1.0;
		Zoom = FMath::Max(Zoom, 0.5);
		HitSpot = SumoUnits::ToWorld(Event.position);
		break;
	case EType::kSaved:
		Body.Squash.Speed -= 6.0 * Number(Tuning.squash);
		break;
	case EType::kRoundStarted:
		Reset();
		break;
	default:
		break;
	}
}

void FSumoShow::Update(double Seconds, const sumo::SimState& State, TConstArrayView<FVector> Shown)
{
	Time += Seconds;
	const int32 Players = static_cast<int32>(State.players);
	bool bAnyonePaused = false;
	for (int32 Player = 0; Player < Players; ++Player)
	{
		bAnyonePaused = bAnyonePaused || State.wrestlers[Player].pause > 0;
	}
	if (!bAnyonePaused)
	{
		Zoom = Toward(Zoom, 0.0, 6.0, Seconds);
	}
	const double ShakeTime = FMath::Max(Number(Tuning.shake_time), 0.01);
	Shake = FMath::Max(Shake - Seconds / ShakeTime, 0.0);

	InPicture.Reset();
	const double RingRadius = SumoUnits::ToCentimeters(sumo::RingRadius(State.players, Rules));
	WidestRing = RingRadius;
	const double Edge = SumoUnits::ToCentimeters(sumo::RingNow(State, Rules).radius);
	for (int32 Player = 0; Player < Players; ++Player)
	{
		const sumo::Wrestler& Wrestler = State.wrestlers[Player];
		FBody& Body = Bodies[Player];
		Body.Rival = PickRival(Player, Body.Rival, State, Shown);
		FVector LookAt = Shown[Body.Rival];
		if (Players > 2 && Wrestler.launch > 0)
		{
			// With more than one to go for, the launch shows who it is.
			LookAt = Shown[Player] + 100.0 * Flat(Wrestler.velocity).GetSafeNormal2D();
		}
		if (static_cast<int32>(State.won_by) == Player + 1 && Body.Height == 0.0 && Body.ClimbSpeed == 0.0)
		{
			// Whoever won the match can't stand still.
			Body.ClimbSpeed = 480.0 * FMath::Min(Number(Tuning.show), 1.0);
		}
		Body.OutFor = Wrestler.out != 0 && Players > 2 ? Body.OutFor + Seconds : 0.0;
		const bool bWatches = Body.OutFor > FallTime;
		if (Wrestler.out == 0 || !(Body.bDown || bWatches))
		{
			Body.Edge = Edge;
		}
		Body.bDown = Wrestler.out != 0 && !bWatches;
		if (bWatches)
		{
			UpdateWatcher(Body, Player, Seconds, RingRadius);
			// The camera makes room for their hat at the top of a jump, so it doesn't move with
			// each one. It takes half a second to get there.
			const double Share = FMath::Min((Body.OutFor - FallTime) / 0.5, 1.0);
			FVector Hat = Body.Pose.Location;
			Hat.Z = BenchMiddle(RingRadius).Z + Share * (TopOfHead + BenchJump);
			InPicture.Add(Hat);
			continue;
		}
		const bool bHadLanded = Body.bLanded;
		UpdateBody(Body, Seconds, Wrestler, Shown[Player], LookAt);
		if (Body.bLanded && !bHadLanded)
		{
			Landings.Add({Player, FVector(Body.Pose.Location.X, Body.Pose.Location.Y, Around.Floor), Body.LandedAt});
		}
		if (Wrestler.out == 0)
		{
			InPicture.Add(Shown[Player]);
			InPicture.Add(Bodies[Player].Pose.Location + FVector(0.0, 0.0, TopOfHead * Bodies[Player].Pose.Size));
		}
	}
}

int32 FSumoShow::PickRival(int32 Player, int32 Now, const sumo::SimState& State, TConstArrayView<FVector> Shown)
{
	constexpr double ClearlyNearer = 60.0;
	int32 Best = INDEX_NONE;
	double Least = 0.0;
	for (int32 Other = 0; Other < static_cast<int32>(State.players); ++Other)
	{
		if (Other == Player)
		{
			continue;
		}
		// Whoever is out only counts when nobody else is left.
		const double Far = FVector::Dist2D(Shown[Player], Shown[Other]) - (Other == Now ? ClearlyNearer : 0.0) +
			(State.wrestlers[Other].out != 0 ? 1.0e6 : 0.0);
		if (Best == INDEX_NONE || Far < Least)
		{
			Best = Other;
			Least = Far;
		}
	}
	return Best;
}

void FSumoShow::UpdateBody(FBody& Body, double Seconds, const sumo::Wrestler& Wrestler, const FVector& InMatch,
	const FVector& LookAt) const
{
	const double Edge = Body.Edge;
	const bool bPaused = Wrestler.pause > 0;
	if (Wrestler.out != 0 && !bPaused && InMatch.Size2D() + Body.Slip < Edge + 40.0)
	{
		// Out without any speed, as at the end of a teeter. They still have to go over.
		Body.Slip += 220.0 * Seconds;
	}
	FVector Shown = InMatch + InMatch.GetSafeNormal2D() * Body.Slip;
	if (const double Past = Shown.Size2D() - Edge; Wrestler.out != 0 && Past > 0.0)
	{
		const double Room = FMath::Max(Around.Furthest - Edge, 1.0);
		Shown = Shown.GetSafeNormal2D() * (Edge + Room * (1.0 - FMath::Exp(-Past / Room)));
	}
	const FVector Velocity = Flat(Wrestler.velocity);
	const double Speed = Velocity.Size();
	const FVector Way = Speed > 0.1 ? Velocity / Speed : FVector::ZeroVector;
	const FVector Ahead = (LookAt - Shown).GetSafeNormal2D(1.0, FVector(1.0, 0.0, 0.0));
	const bool bShow = Tuning.show > sumo::Fixed();

	// Belly first, always. Someone who's out has other worries.
	if (Wrestler.out == 0)
	{
		const double WantedYaw = FMath::RadiansToDegrees(FMath::Atan2(Ahead.Y, Ahead.X));
		const double Turn = FMath::FindDeltaAngleDegrees(Body.Yaw, WantedYaw);
		Body.Yaw += Body.LastVelocity.IsZero() && Speed < 0.01 ? Turn : Turn * (1.0 - FMath::Exp(-18.0 * Seconds));
	}

	const double Hertz = FMath::Max(Number(Tuning.spring), 0.1);
	const double Damping = Number(Tuning.damping);
	if (bPaused)
	{
		// Pressed flat against each other for as long as the freeze lasts.
		Body.Squash.Value = Toward(Body.Squash.Value, -Body.PressedFlat, 60.0, Seconds);
		Body.Squash.Speed = 0.0;
		// Belly to belly, not head to head.
		Body.LeanX.Value = Toward(Body.LeanX.Value, 0.0, 40.0, Seconds);
		Body.LeanY.Value = Toward(Body.LeanY.Value, 0.0, 40.0, Seconds);
	}
	else
	{
		Body.PressedFlat = 0.0;
		Body.Squash.Update(Seconds, Hertz, Damping);

		// The belly lags behind whenever the body speeds up or stops.
		const double Jolt = FVector::DotProduct(Velocity - Body.LastVelocity, Ahead);
		Body.Belly.Speed -= Jolt * 2.0 * Number(Tuning.jiggle);
		Body.Belly.Update(Seconds, 0.8 * Hertz, Damping);
		Body.LastVelocity = Velocity;

		// Up in the air after a hit, or down past the edge of the ring.
		const bool bOverEdge = Wrestler.out != 0 &&
			Shown.Size2D() > Edge + 30.0;
		if (bOverEdge)
		{
			Fall(Body, Seconds, Number(sumo::MegaSize(Wrestler, Rules)));
		}
		else if (Body.Height != 0.0 || Body.ClimbSpeed != 0.0)
		{
			Body.ClimbSpeed -= Gravity * Seconds;
			Body.Height = FMath::Max(Body.Height + Body.ClimbSpeed * Seconds, LowestFall);
			if (Body.Height <= 0.0)
			{
				// Lands with a wobble.
				Body.Squash.Speed += Body.ClimbSpeed * 0.012 * Number(Tuning.squash);
				Body.Height = 0.0;
				Body.ClimbSpeed = 0.0;
			}
		}
	}
	Body.Flash = FMath::Max(Body.Flash - 8.0 * Seconds, 0.0);

	// Which way to tip, in degrees.
	FVector Lean = FVector::ZeroVector;
	const double MostLean = Number(Tuning.lean);
	Body.bCaughtOut = Body.bCaughtOut && Wrestler.recover > 0;
	const FVector Aside(-Ahead.Y, Ahead.X, 0.0);
	if (Wrestler.Steps())
	{
		Lean = Way * MostLean * 1.2;
	}
	else if (Wrestler.Blocks())
	{
		// Back a little, with the belly out in front.
		Lean = -Ahead * MostLean * 0.4;
	}
	else if (Body.bCaughtOut)
	{
		// Hangs forward and sways, so everyone can see that now is the time.
		Lean = MostLean * (0.8 * Ahead + 0.5 * FMath::Sin(Time * 14.0) * Aside);
	}
	else if (Wrestler.stumble != 0 && Wrestler.recover > 0)
	{
		// Went past someone, and can't stop.
		Lean = MostLean * (1.2 * Way + 0.6 * FMath::Sin(Time * 26.0) * Aside);
	}
	else if (Wrestler.launch > 0 || Wrestler.recover > 0)
	{
		// Belly first in a launch, and thrown back by a hit. Both are the way they fly.
		Lean = Way * MostLean * FMath::Min(Speed / 9.0, 1.3);
	}
	else if (Wrestler.teeter > 0)
	{
		const FVector Outward = Shown.GetSafeNormal2D();
		Lean = Outward * MostLean * (0.7 + 0.5 * FMath::Sin(Time * 22.0));
	}
	else
	{
		Body.Steps += bPaused ? 0.0 : Speed * Seconds * 2.6;
		const FVector Side(-Way.Y, Way.X, 0.0);
		Lean = Side * Number(Tuning.waddle) * FMath::Sin(Body.Steps * UE_DOUBLE_PI) * FMath::Min(Speed / 2.0, 1.0);
	}
	if (!bPaused)
	{
		// The spring pulls toward the wanted lean, so it can overshoot a little.
		const auto Tip = [Seconds](FSumoSpring& Spring, double Wanted)
		{
			Spring.Value -= Wanted;
			Spring.Update(Seconds, 5.0, 0.6);
			Spring.Value += Wanted;
		};
		Tip(Body.LeanX, Lean.X);
		Tip(Body.LeanY, Lean.Y);
	}

	const double Long = FMath::Clamp(1.0 + Body.Squash.Value, 0.25, 1.9);
	FSumoPose& Pose = Body.Pose;
	Pose.Size = Number(sumo::MegaSize(Wrestler, Rules));
	const double Biggest = FMath::Max(Number(Rules.mega_size) - 1.0, 0.01);
	// It pops up past its size and settles, like everything else that's soft.
	const double WantedMega = FMath::Clamp((Pose.Size - 1.0) / Biggest, 0.0, 1.0);
	Body.Mega.Value -= WantedMega;
	Body.Mega.Update(bPaused ? 0.0 : Seconds, 3.2, 0.3);
	Body.Mega.Value += WantedMega;
	Pose.Mega = FMath::Clamp(Body.Mega.Value, 0.0, 1.3);
	// Someone who gets flat still reaches as far forward, so the bellies keep touching. And a mega
	// belly doesn't reach further than the match says, so the rest of them stands back.
	const double Forward = FMath::Max(1.0 - Long, 0.0) * SumoUnits::ToCentimeters(sumo::BellyReach(Wrestler, Rules)) -
		MegaReach * Pose.Mega * Pose.Size * FMath::Min(Long, 1.0);
	Pose.Location = Shown + Ahead * Forward + FVector(0.0, 0.0, Body.Height);

	FVector Tilt(Body.LeanX.Value, Body.LeanY.Value, 0.0);
	if (Body.Tumble > 0.0)
	{
		Tilt += Shown.GetSafeNormal2D() * Body.Tumble;
	}
	const double Angle = Tilt.Size();
	const FQuat Facing(FVector::UpVector, FMath::DegreesToRadians(Body.Yaw));
	Pose.Rotation = Facing;
	if (bShow && Angle > 0.01)
	{
		// Turning about this axis tips the head toward Tilt.
		const FVector Axis = FVector::CrossProduct(FVector::UpVector, Tilt / Angle);
		Pose.Rotation = FQuat(Axis, FMath::DegreesToRadians(Angle)) * Facing;
	}

	// Everyone has to see a mega belly coming.
	const bool bMega = Wrestler.mega > 0 || Wrestler.mega_launch != 0;
	Body.Rainbow = Toward(Body.Rainbow, bMega && Wrestler.out == 0 ? 1.0 : 0.0, 10.0, Seconds);
	Pose.Rainbow = Body.Rainbow;
	Pose.Hue = FMath::Fmod(Time * 300.0, 360.0);

	Body.Braced = Toward(Body.Braced, bShow && Wrestler.Blocks() ? 1.0 : 0.0, 40.0, Seconds);
	const double Charge = Number(sumo::ChargeShare(Wrestler, Rules));
	// Squats a little while charging, and trembles once full.
	const double Squat = Number(Tuning.swell) * 0.35 * Charge;
	// What goes away in front comes back mostly at the sides. That reads as fat, not tall.
	Pose.Scale = FVector(Long, FMath::Pow(Long, -0.75), FMath::Pow(Long, -0.25) * (1.0 - FMath::Min(Squat, 0.4)));
	Pose.Scale *= FVector(1.0, 1.0 + 0.10 * Body.Braced, 1.0 - 0.16 * Body.Braced);
	Pose.Scale *= Pose.Size;
	const double Tremble = Charge >= 1.0 ? 0.03 * FMath::Sin(Time * 70.0) : 0.0;
	Pose.BellySize = 1.0 + Number(Tuning.swell) * (Charge + Tremble) +
		0.18 * Body.Braced + (bShow ? Body.Rainbow * 0.05 * FMath::Sin(Time * 45.0) : 0.0);
	const double Sway = FMath::Clamp(Body.Belly.Value, -1.2, 1.2);
	Pose.BellyShift = FVector(14.0 * Sway, 0.0, -9.0 * FMath::Abs(Sway));
	Pose.Flash = Body.Flash * Number(Tuning.flash);
}

void FSumoShow::Fall(FBody& Body, double Seconds, double Size) const
{
	// How high the feet are when someone lies on the floor, tipped over this far.
	const auto Lying = [Size](double Tumble)
	{
		const double Up = FMath::Cos(FMath::DegreesToRadians(Tumble));
		return Size * (HalfThick - FMath::Min(HalfThick * Up, (Tall - HalfThick) * Up));
	};
	Body.ClimbSpeed -= Gravity * Seconds;
	Body.Height = FMath::Max(Body.Height + Body.ClimbSpeed * Seconds, LowestFall);
	const double Lowest = Around.Floor + (Around.bLiquid ? 0.0 : Lying(Body.Tumble));
	if (Body.Height <= Lowest && !Body.bLanded)
	{
		Body.bLanded = true;
		Body.LandedAt = -Body.ClimbSpeed;
	}
	if (Around.bLiquid || !Body.bLanded)
	{
		Body.Tumble += 300.0 * Seconds;
		return;
	}
	// On their back or on their belly, whichever is nearer. They bounce once or twice, and stay.
	Body.Tumble = Toward(Body.Tumble, 90.0 + 180.0 * FMath::RoundToDouble((Body.Tumble - 90.0) / 180.0), 10.0, Seconds);
	const double Rest = Around.Floor + Lying(Body.Tumble);
	if (Body.Height <= Rest)
	{
		Body.Squash.Speed += Body.ClimbSpeed * 0.008 * Number(Tuning.squash);
		Body.Height = Rest;
		Body.ClimbSpeed = Body.ClimbSpeed < -250.0 ? -0.35 * Body.ClimbSpeed : 0.0;
	}
}

void FSumoShow::Cheer(int32 Player)
{
	FBody& Body = Bodies[Player];
	if (Body.OutFor > FallTime && Body.Height == 0.0)
	{
		Body.ClimbSpeed = BenchJumpSpeed;
		Body.Squash.Speed += 4.0;
	}
}

FVector FSumoShow::BenchMiddle(double RingRadius)
{
	// Away from the camera, and as low as it can be without the ring hiding their feet.
	return FVector(0.0, -RingRadius - 170.0, -60.0);
}

void FSumoShow::UpdateWatcher(FBody& Body, int32 Player, double Seconds, double RingRadius) const
{
	if (Body.OutFor - Seconds <= FallTime)
	{
		// Drops in from above, upright again.
		const double OutFor = Body.OutFor;
		Body = FBody();
		Body.OutFor = OutFor;
		Body.Height = 250.0;
	}
	Body.Squash.Update(Seconds, FMath::Max(Number(Tuning.spring), 0.1), FMath::Max(Number(Tuning.damping), 0.1));
	if (Body.Height != 0.0 || Body.ClimbSpeed != 0.0)
	{
		Body.ClimbSpeed -= Gravity * Seconds;
		Body.Height += Body.ClimbSpeed * Seconds;
		if (Body.Height <= 0.0)
		{
			Body.Squash.Speed -= 4.0 * Number(Tuning.squash);
			Body.Height = 0.0;
			Body.ClimbSpeed = 0.0;
		}
	}
	const double Seat = (Player - 0.5 * (static_cast<double>(sumo::kMostPlayers) - 1.0)) * BetweenSeats;
	FSumoPose& Pose = Body.Pose;
	Pose = FSumoPose();
	Pose.Location = BenchMiddle(RingRadius) + FVector(Seat, 0.0, Body.Height);
	// They watch the ring, so they face the camera.
	Pose.Rotation = FQuat(FVector::UpVector, FMath::DegreesToRadians(90.0));
	const double Long = FMath::Clamp(1.0 + Body.Squash.Value, 0.6, 1.5);
	Pose.Scale = FVector(FMath::Pow(Long, -0.5), FMath::Pow(Long, -0.5), Long);
}

FSumoCameraPose FSumoShow::RestingCamera(double RingRadius)
{
	FSumoCameraPose Camera;
	const double Back = FMath::Max(RingRadius / UsualRing, 1.0);
	Camera.Location = LookAtRest + (CameraRest - LookAtRest) * Back;
	Camera.Rotation = (LookAtRest - CameraRest).Rotation();
	return Camera;
}

FSumoCameraPose FSumoShow::GetCamera(double Aspect) const
{
	FSumoCameraPose Camera = RestingCamera(WidestRing);
	const double Closer = Zoom * Number(Tuning.zoom);
	const FVector LookAt = FMath::Lerp(LookAtRest, HitSpot + FVector(0.0, 0.0, 80.0), FMath::Min(1.5 * Closer, 0.6));
	Camera.Rotation = (LookAt - Camera.Location).Rotation();
	Camera.FieldOfView *= 1.0 - FMath::Min(Closer, 0.6);
	Camera.FieldOfView = FitFieldOfView(Camera, Camera.FieldOfView, Aspect, InPicture);

	// Squared, so it dies down softly. Three speeds that never line up look random.
	const double Size = 100.0 * Number(Tuning.shake) * FMath::Square(FMath::Min(Shake, 1.6) / 1.6) * 1.6;
	const FVector Off(0.4 * FMath::Sin(Time * 61.0), 0.0, 1.0 * FMath::Sin(Time * 83.0 + 1.0));
	Camera.Location += Size * (Off + FVector(0.6 * FMath::Sin(Time * 97.0 + 2.0), 0.0, 0.0));
	return Camera;
}

double FSumoShow::FitFieldOfView(const FSumoCameraPose& Camera, double Wanted, double Aspect,
	TConstArrayView<FVector> Points)
{
	// How much of the half picture may be used, so nobody stands right at the edge.
	constexpr double Usable = 0.88;
	double Widest = FMath::Tan(FMath::DegreesToRadians(0.5 * Wanted));
	const FQuat ToCamera = Camera.Rotation.Quaternion().Inverse();
	for (const FVector& Point : Points)
	{
		const FVector Seen = ToCamera.RotateVector(Point - Camera.Location);
		if (Seen.X > 1.0)
		{
			Widest = FMath::Max3(Widest, FMath::Abs(Seen.Y) / Seen.X / Usable,
				FMath::Abs(Seen.Z) / Seen.X * Aspect / Usable);
		}
	}
	return FMath::Min(2.0 * FMath::RadiansToDegrees(FMath::Atan(Widest)), 120.0);
}
