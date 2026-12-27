// Full-body pull solver: arm, then torso, then hips and legs, then steps.
// No engine dependency. Everything is in one space where Z is up and which does not
// move with the character (world space in the engine), so planted feet stay planted.
#pragma once

#include "CiraMotion.h"

namespace cira
{
	constexpr int kMaxSpine = 8;
	constexpr int kMaxArms = 4;
	constexpr int kMaxLegs = 4;

	struct BodyArm
	{
		Vec3 Shoulder;
		double Length = 0.0; // upper plus lower segment
		Vec3 Target;         // where the hand is pulled to
		double Weight = 0.0;
		// Where the hand is about to go. The hips and feet head there early.
		Vec3 Ahead;
		double AheadWeight = 0.0;
		bool bStriking = false; // the torso drives there too
	};

	inline Vec3 BodyGoal(const BodyArm& Arm)
	{
		return Arm.Target + (Arm.Ahead - Arm.Target) * ClampValue(Arm.AheadWeight, 0.0, 1.0);
	}

	struct BodyLeg
	{
		Vec3 Hip;
		Vec3 Foot;
		double Length = 0.0;
	};

	// The incoming animated pose.
	struct BodyPose
	{
		Vec3 Root;            // point on the ground under the character
		double RootYaw = 0.0; // radians, direction the character faces
		Vec3 Pelvis;
		Vec3 Spine[kMaxSpine]; // parent first
		double SpineShare[kMaxSpine] = {}; // share of the torso limits
		int SpineCount = 0;
		BodyArm Arms[kMaxArms];
		int ArmCount = 0;
		BodyLeg Legs[kMaxLegs];
		int LegCount = 0;
	};

	// Angles in degrees, lengths in centimetres, times in seconds.
	struct BodySettings
	{
		double ArmComfort = 0.85; // share of the arm length used before the torso helps
		double ArmFull = 0.97;    // share of the arm length used before the hips help
		double MaxTwist = 45.0;   // whole torso
		double MaxLean = 40.0;    // whole torso
		double MaxCrouch = 35.0;
		bool bAllowSteps = true;
		bool bAllowTurn = true;
		bool bReturnHome = true;  // step back to the incoming root once nothing pulls
		double TurnDeadZone = 40.0;
		double StepTrigger = 20.0;     // hips may shift this far before a foot moves
		double StepTurnTrigger = 30.0;
		double MaxStep = 55.0;         // how far a foot lands ahead of the standing one
		double MaxSpeed = 350.0;       // body speed limit
		double StepHeight = 12.0;
		double StepTime = 0.45;
		double MinStepTime = 0.28;     // used when the pull is far ahead
		double WalkTorsoShare = 0.4;   // torso use to settle at after walking
		double LegReach = 0.985;       // share of the leg length a planted leg may use
		// Human touches, 0 = off, 1 = normal.
		double WeightShift = 1.0; // hips sway over the standing foot
		double Balance = 1.0;     // hips move against a torso lean
		double FootRoll = 1.0;    // heel leaves first, toes land last
		double ArmSwing = 1.0;    // free arms swing against the legs
		double Overlap = 0.35;    // how much the lower back trails the chest
		SpringSettings BodySpring{ true, 1.6, 1.0 };
		SpringSettings TorsoSpring{ true, 3.0, 1.0 };
	};

	struct BodyFoot
	{
		Vec3 Start, Goal; // equal while planted
		double StartYaw = 0.0, GoalYaw = 0.0;
		double Time = 1.0; // 0..1, 1 is planted
		double Duration = 0.4;
	};

	struct BodyState
	{
		bool bStarted = false;
		bool bWalking = false;
		double Anchor[3] = {}, AnchorVelocity[3] = {}; // where the character root has got to
		double Yaw = 0.0, YawVelocity = 0.0;
		double Drop = 0.0, DropVelocity = 0.0;
		Vec3 LastPull, PullVelocity;
		bool bPulled = false;
		BodyFoot Feet[kMaxLegs];
		int FootCount = 0;
		double Sway[2] = {}, SwayVelocity[2] = {};
		double Heel[kMaxLegs] = {}, HeelVelocity[kMaxLegs] = {};
		double Swing[kMaxArms] = {}, SwingVelocity[kMaxArms] = {};
		double Torso[kMaxSpine][3] = {}, TorsoVelocity[kMaxSpine][3] = {}; // twist, lean x, lean y
	};

	enum class BodyStage { Rest, Arm, Torso, Hips, Step };

	struct BodyResult
	{
		Vec3 Anchor;           // new ground point under the character
		double Yaw = 0.0;      // new facing, radians
		Quat Turn;             // rotation from the incoming facing to the new one
		Vec3 Pelvis;
		Quat SpineTurn[kMaxSpine]; // NewRotation = SpineTurn * Turn * IncomingRotation
		Vec3 Spine[kMaxSpine];
		Vec3 Shoulder[kMaxArms];
		Vec3 Foot[kMaxLegs];
		Quat FootTurn[kMaxLegs];   // applied to the incoming foot rotation
		double FootLift[kMaxLegs] = {}; // 0 planted, 1 top of a step
		double HeelLift[kMaxLegs] = {}; // a trailing foot peels off, in centimetres
		double ArmSwing[kMaxArms] = {}; // radians, positive swings a free hand forward
		Vec3 Right; // side axis of the incoming facing, for ArmSwing
		BodyStage Stage = BodyStage::Rest;
	};

	struct FlatGround
	{
		double Height = 0.0;
		double operator()(const Vec3&) const { return Height; }
	};

	inline double WrapAngle(double Radians) { return std::remainder(Radians, 2.0 * kPi); }
	inline double SmoothStep(double T) { T = ClampValue(T, 0.0, 1.0); return T * T * (3.0 - 2.0 * T); }
	inline Quat YawTurn(double Radians) { return FromAxisAngle({ 0.0, 0.0, 1.0 }, Radians); }
	inline double Bump(double T) { const double S = std::sin(kPi * ClampValue(T, 0.0, 1.0)); return S * S; }
	inline double FlatLength(const Vec3& V) { return std::sqrt(V.x * V.x + V.y * V.y); }

	namespace body
	{
		constexpr double kHeelRise = 9.0;
		constexpr double kFootLength = 17.0; // ankle to ball

		// Share of the chest's sideways travel that the hips take the other way.
		constexpr double kBalance = 0.14;

		struct Torso
		{
			double Twist[kMaxSpine] = {};
			Vec3 Lean[kMaxSpine]; // rotation vectors with no Z part
		};

		// Rebuilds the chain. Shoulder arrives in the resting pose and leaves posed.
		inline void PoseTorso(const Vec3* Rest, int Count, const Torso& T, Vec3* OutSpine, Quat* OutTurn,
			Vec3* Shoulders, int ShoulderCount)
		{
			Quat Total;
			for (int I = 0; I < Count; ++I)
			{
				OutSpine[I] = I == 0 ? Rest[0] : OutSpine[I - 1] + Rotate(Total, Rest[I] - Rest[I - 1]);
				Total = Normalized(Total * FromRotationVector(T.Lean[I]) * YawTurn(T.Twist[I]));
				OutTurn[I] = Total;
			}
			for (int A = 0; Count > 0 && A < ShoulderCount; ++A)
			{
				Shoulders[A] = OutSpine[Count - 1] + Rotate(Total, Shoulders[A] - Rest[Count - 1]);
			}
		}

		// Bends the torso until the shoulders are within Comfort of their targets, or the
		// limits stop it. A fixed number of passes keeps the result smooth over time.
		inline Torso SolveTorso(const Vec3* Rest, const BodyPose& Pose, const Vec3* RestShoulders,
			const BodySettings& Settings, double LimitScale)
		{
			Torso T;
			double WeightSum = 0.0;
			for (int A = 0; A < Pose.ArmCount; ++A) { WeightSum += ClampValue(Pose.Arms[A].Weight, 0.0, 1.0); }
			double ShareSum = 0.0;
			for (int I = 0; I < Pose.SpineCount; ++I) { ShareSum += Pose.SpineShare[I]; }
			if (WeightSum <= kTiny || ShareSum <= kTiny) { return T; }
			const double Divide = WeightSum > 1.0 ? WeightSum : 1.0;

			for (int Pass = 0; Pass < 12; ++Pass)
			{
				for (int I = 0; I < Pose.SpineCount; ++I)
				{
					Vec3 Spine[kMaxSpine];
					Quat Turn[kMaxSpine];
					Vec3 Shoulders[kMaxArms];
					for (int A = 0; A < Pose.ArmCount; ++A) { Shoulders[A] = RestShoulders[A]; }
					PoseTorso(Rest, Pose.SpineCount, T, Spine, Turn, Shoulders, Pose.ArmCount);
					const Quat ToParent = I == 0 ? Quat{} : Inverse(Turn[I - 1]);

					double AddTwist = 0.0;
					Vec3 AddLean;
					for (int A = 0; A < Pose.ArmCount; ++A)
					{
						const double Weight = ClampValue(Pose.Arms[A].Weight, 0.0, 1.0) / Divide;
						const Vec3 To = Pose.Arms[A].Target - Shoulders[A];
						const double Excess = Length(To) - Settings.ArmComfort * Pose.Arms[A].Length;
						if (Weight <= 0.0 || Excess <= 0.0) { continue; }
						const Vec3 Goal = Shoulders[A] + Normalized(To) * Excess;
						const Vec3 Now = Rotate(ToParent, Shoulders[A] - Spine[I]);
						const Vec3 Wanted = Rotate(ToParent, Goal - Spine[I]);

						// Twisting means little when the goal is right above or below the bone.
						const double NowFlat = FlatLength(Now);
						const double WantedFlat = FlatLength(Wanted);
						if (NowFlat > 1e-3 && WantedFlat > 1e-6)
						{
							const double Fade = ClampValue(WantedFlat / NowFlat, 0.0, 1.0);
							AddTwist += Weight * Fade * std::atan2(Now.x * Wanted.y - Now.y * Wanted.x,
								Now.x * Wanted.x + Now.y * Wanted.y);
						}
						AddLean = AddLean + ToRotationVector(Between(Now, Wanted)) * Weight;
					}

					const double Share = Pose.SpineShare[I] / ShareSum * LimitScale;
					const double MaxTwist = ToRadians(Settings.MaxTwist) * Share;
					const double MaxLean = ToRadians(Settings.MaxLean) * Share;
					T.Twist[I] = ClampValue(T.Twist[I] + 0.3 * AddTwist, -MaxTwist, MaxTwist);
					Vec3 Lean = T.Lean[I] + Vec3{ AddLean.x, AddLean.y, 0.0 } * 0.3;
					const double Size = Length(Lean);
					if (Size > MaxLean) { Lean = Lean * (MaxLean / Size); }
					T.Lean[I] = Lean;
				}
			}
			return T;
		}
	}

	// Advances the character by one frame. Ground(Point) returns the floor height there.
	template <typename GroundFunction>
	inline BodyResult StepBody(const BodyPose& Pose, const BodySettings& Settings, BodyState& State, double Dt,
		const GroundFunction& Ground)
	{
		BodyResult Out;
		if (Dt < 0.0) { Dt = 0.0; }
		Out.Right = { -std::sin(Pose.RootYaw), std::cos(Pose.RootYaw), 0.0 };

		if (!State.bStarted || State.FootCount != Pose.LegCount)
		{
			State = BodyState{};
			State.bStarted = true;
			State.Anchor[0] = Pose.Root.x; State.Anchor[1] = Pose.Root.y; State.Anchor[2] = Pose.Root.z;
			State.Yaw = Pose.RootYaw;
			State.FootCount = Pose.LegCount;
			for (int L = 0; L < Pose.LegCount; ++L)
			{
				State.Feet[L].Start = State.Feet[L].Goal = Pose.Legs[L].Foot;
				State.Feet[L].StartYaw = State.Feet[L].GoalYaw = Pose.RootYaw;
			}
		}
		State.Yaw = Pose.RootYaw + WrapAngle(State.Yaw - Pose.RootYaw);

		auto Place = [&](const Vec3& Point, const Vec3& Root, double Yaw)
		{
			return Root + Rotate(YawTurn(Yaw - Pose.RootYaw), Point - Pose.Root);
		};

		// ---- Where the feet say the character is standing.
		Vec3 Stand{ State.Anchor[0], State.Anchor[1], State.Anchor[2] };
		double StandYaw = State.Yaw;
		if (Pose.LegCount > 0)
		{
			Stand = Vec3{};
			double Offset = 0.0;
			for (int L = 0; L < Pose.LegCount; ++L)
			{
				const BodyFoot& Foot = State.Feet[L];
				Stand = Stand + (Foot.Goal - Rotate(YawTurn(Foot.GoalYaw - Pose.RootYaw), Pose.Legs[L].Foot - Pose.Root))
					* (1.0 / Pose.LegCount);
				Offset += WrapAngle(Foot.GoalYaw - State.Yaw) / Pose.LegCount;
			}
			StandYaw = State.Yaw + Offset;
		}

		// ---- How far the body must move for the arms to reach from there.
		// While walking, or ahead of a strike the torso would be late for, plan on less lean.
		double Early = State.bWalking ? 1.0 : 0.0;
		for (int A = 0; A < Pose.ArmCount; ++A)
		{
			const double Weight = ClampValue(Pose.Arms[A].AheadWeight, 0.0, 1.0) * ClampValue(Pose.Arms[A].Weight, 0.0, 1.0);
			if (Weight > Early) { Early = Weight; }
		}
		const double TorsoScale = 1.0 + (ClampValue(Settings.WalkTorsoShare, 0.0, 1.0) - 1.0) * Early;
		double WeightSum = 0.0;
		Vec3 PullPoint;
		for (int A = 0; A < Pose.ArmCount; ++A)
		{
			const double Weight = ClampValue(Pose.Arms[A].Weight, 0.0, 1.0);
			WeightSum += Weight;
			PullPoint = PullPoint + BodyGoal(Pose.Arms[A]) * Weight;
		}
		if (WeightSum <= kTiny) { State.bPulled = false; State.PullVelocity = Vec3{}; }
		Vec3 Shift;
		double Crouch = 0.0;
		double Turn = 0.0;
		double WorstExcess = -1.0;
		if (WeightSum > kTiny)
		{
			PullPoint = PullPoint * (1.0 / WeightSum);

			// A spring trails a moving goal by a known time, so aim that far ahead.
			if (State.bPulled && Dt > 1e-5)
			{
				Vec3 Speed = (PullPoint - State.LastPull) * (1.0 / Dt);
				const double Size = Length(Speed);
				if (Size > Settings.MaxSpeed) { Speed = Speed * (Settings.MaxSpeed / Size); }
				State.PullVelocity = State.PullVelocity + (Speed - State.PullVelocity) * (1.0 - std::pow(0.5, Dt / 0.1));
			}
			State.LastPull = PullPoint;
			State.bPulled = true;
			const double Lag = Settings.BodySpring.bEnabled && Settings.BodySpring.Strength > 0.01
				? Settings.BodySpring.Damping / (kPi * Settings.BodySpring.Strength) : 0.0;
			Vec3 Lead{ State.PullVelocity.x * Lag, State.PullVelocity.y * Lag, 0.0 };
			const double LeadSize = Length(Lead);
			if (LeadSize > Settings.MaxStep) { Lead = Lead * (Settings.MaxStep / LeadSize); }

			Vec3 Rest[kMaxSpine], Spine[kMaxSpine], Shoulders[kMaxArms];
			Quat SpineTurn[kMaxSpine];
			for (int I = 0; I < Pose.SpineCount; ++I) { Rest[I] = Place(Pose.Spine[I], Stand, StandYaw); }
			for (int A = 0; A < Pose.ArmCount; ++A) { Shoulders[A] = Place(Pose.Arms[A].Shoulder, Stand, StandYaw); }
			BodyPose Plan = Pose;
			for (int A = 0; A < Pose.ArmCount; ++A) { Plan.Arms[A].Target = BodyGoal(Pose.Arms[A]); }
			const body::Torso Reach = body::SolveTorso(Rest, Plan, Shoulders, Settings, TorsoScale);
			body::PoseTorso(Rest, Pose.SpineCount, Reach, Spine, SpineTurn, Shoulders, Pose.ArmCount);

			// The hips will move against the lean, so reach that much less.
			if (Pose.SpineCount > 0)
			{
				const Vec3 Travel = (Spine[Pose.SpineCount - 1] - Rest[Pose.SpineCount - 1]) * (body::kBalance * Settings.Balance);
				for (int A = 0; A < Pose.ArmCount; ++A) { Shoulders[A] = Shoulders[A] - Vec3{ Travel.x, Travel.y, 0.0 }; }
			}

			const double Divide = WeightSum > 1.0 ? WeightSum : 1.0;
			for (int A = 0; A < Pose.ArmCount; ++A)
			{
				const double Weight = ClampValue(Pose.Arms[A].Weight, 0.0, 1.0);
				if (Weight <= 0.0) { continue; }
				const Vec3 To = BodyGoal(Pose.Arms[A]) + Lead - Shoulders[A];
				const double Reachable = Settings.ArmFull * Pose.Arms[A].Length;
				const double Flat = FlatLength(To);

				// Low targets are met by crouching first, then by moving closer.
				const double Near = Flat < 0.6 * Reachable ? Flat : 0.6 * Reachable;
				const double Down = ClampValue(-To.z - std::sqrt(Reachable * Reachable - Near * Near), 0.0, Settings.MaxCrouch);
				const double Vertical = To.z + Down;
				const double Allowed = std::sqrt(ClampValue(Reachable * Reachable - Vertical * Vertical, 0.0, Reachable * Reachable));
				if (Flat > Allowed)
				{
					Shift = Shift + Vec3{ To.x, To.y, 0.0 } * ((Flat - Allowed) / Flat * Weight / Divide);
				}
				Crouch += Down * Weight / Divide;
				const double Excess = Length(To) - Reachable;
				if (Excess > WorstExcess) { WorstExcess = Excess; }
			}

			// Turn towards the pull once it leaves the front.
			const Vec3 Ahead = PullPoint - Stand;
			if (Settings.bAllowTurn && FlatLength(Ahead) > 1.0)
			{
				const double Angle = WrapAngle(std::atan2(Ahead.y, Ahead.x) - StandYaw);
				const double Dead = ToRadians(Settings.TurnDeadZone) * (State.bWalking ? 0.4 : 1.0);
				const double Over = Angle > Dead ? Angle - Dead : (Angle < -Dead ? Angle + Dead : 0.0);
				// Fades in with distance: no turning for things right at the body.
				Turn = Over * SmoothStep((FlatLength(Ahead) - 25.0) / 35.0) * ClampValue(WeightSum, 0.0, 1.0);
			}
		}

		if (Settings.bReturnHome && Settings.bAllowSteps)
		{
			const double Home = 1.0 - ClampValue(WeightSum, 0.0, 1.0);
			Shift = Shift + (Pose.Root - Stand) * Home;
			Turn += WrapAngle(Pose.RootYaw - StandYaw) * Home;
		}

		const double MaxLead = Settings.bAllowSteps ? Settings.MaxStep : 1e6; // the legs limit it otherwise
		const double ShiftSize = FlatLength(Shift);
		if (ShiftSize > MaxLead) { Shift = Shift * (MaxLead / ShiftSize); }
		if (!Settings.bAllowSteps) { Turn = ClampValue(Turn, -ToRadians(Settings.StepTurnTrigger), ToRadians(Settings.StepTurnTrigger)); }
		const Vec3 Wanted = Stand + Shift;
		const double WantedYaw = StandYaw + Turn;

		// ---- Body follows as a spring.
		if (Settings.BodySpring.bEnabled)
		{
			const SpringStep Step = MakeSpringStep(Settings.BodySpring.Strength, Settings.BodySpring.Damping, Dt);
			const double Before[2] = { State.Anchor[0], State.Anchor[1] };
			SpringScalar(State.Anchor[0], State.AnchorVelocity[0], Wanted.x, Step);
			SpringScalar(State.Anchor[1], State.AnchorVelocity[1], Wanted.y, Step);
			SpringScalar(State.Anchor[2], State.AnchorVelocity[2], Wanted.z, Step);
			SpringScalar(State.Yaw, State.YawVelocity, WantedYaw, Step);

			const double Moved = FlatLength({ State.Anchor[0] - Before[0], State.Anchor[1] - Before[1], 0.0 });
			if (Moved > Settings.MaxSpeed * Dt && Moved > kTiny)
			{
				const double Keep = Settings.MaxSpeed * Dt / Moved;
				for (int K = 0; K < 2; ++K)
				{
					State.Anchor[K] = Before[K] + (State.Anchor[K] - Before[K]) * Keep;
					State.AnchorVelocity[K] = ClampValue(State.AnchorVelocity[K], -Settings.MaxSpeed, Settings.MaxSpeed);
				}
			}
		}
		else
		{
			State.Anchor[0] = Wanted.x; State.Anchor[1] = Wanted.y; State.Anchor[2] = Wanted.z;
			State.Yaw = WantedYaw;
		}

		// ---- Feet.
		int Swinging = 0;
		for (int L = 0; L < Pose.LegCount; ++L)
		{
			BodyFoot& Foot = State.Feet[L];
			if (Foot.Time >= 1.0) { continue; }
			Foot.Time += Dt / (Foot.Duration > 1e-3 ? Foot.Duration : 1e-3);
			if (Foot.Time >= 1.0)
			{
				Foot.Time = 1.0;
				Foot.Start = Foot.Goal;
				Foot.StartYaw = Foot.GoalYaw;
			}
			else { ++Swinging; }
		}
		if (Settings.bAllowSteps && Pose.LegCount > 0)
		{
			int Best = -1;
			double BestScore = 0.0;
			double BestDistance = 0.0;
			bool bSettled = true;
			for (int L = 0; L < Pose.LegCount; ++L)
			{
				const BodyFoot& Foot = State.Feet[L];
				if (Foot.Time < 1.0) { bSettled = false; continue; }
				const double Distance = FlatLength(Place(Pose.Legs[L].Foot, Wanted, WantedYaw) - Foot.Goal);
				const double Angle = std::fabs(WrapAngle(WantedYaw - Foot.GoalYaw));
				const double Score = Distance / (Settings.StepTrigger > 0.1 ? Settings.StepTrigger : 0.1)
					+ Angle / ToRadians(Settings.StepTurnTrigger > 0.1 ? Settings.StepTurnTrigger : 0.1);
				if (Score > 0.2) { bSettled = false; }
				if (Score > BestScore) { Best = L; BestScore = Score; BestDistance = Distance; }
			}
			if (bSettled) { State.bWalking = false; }
			const int MaxSwinging = Pose.LegCount > 2 ? Pose.LegCount / 2 : 1;
			if (Best >= 0 && Swinging < MaxSwinging && BestScore > (State.bWalking ? 0.2 : 1.0) && Pose.LegCount > 1)
			{
				State.bWalking = true;
				BodyFoot& Foot = State.Feet[Best];
				Foot.Start = Foot.Goal;
				Foot.StartYaw = Foot.GoalYaw;
				Foot.Time = 0.0;
				const double Urgency = ClampValue(BestDistance / (Settings.MaxStep > 1.0 ? Settings.MaxStep : 1.0), 0.0, 1.0);
				Foot.Duration = Settings.StepTime + (Settings.MinStepTime - Settings.StepTime) * Urgency;
				// Faster walking needs quicker steps, or the standing leg runs out of length.
				const double Speed = FlatLength({ State.AnchorVelocity[0], State.AnchorVelocity[1], 0.0 });
				if (Speed > 1.0)
				{
					const double Keep = 0.75 * Settings.MaxStep / Speed;
					if (Keep < Foot.Duration) { Foot.Duration = Keep > 0.14 ? Keep : 0.14; }
				}
			}
			// Aim swinging feet at their place under the body until shortly before landing.
			for (int L = 0; L < Pose.LegCount; ++L)
			{
				BodyFoot& Foot = State.Feet[L];
				if (Foot.Time >= 0.6) { continue; }
				// Land within one step of where the other feet stand.
				Vec3 Others;
				int Count = 0;
				for (int M = 0; M < Pose.LegCount; ++M)
				{
					if (M == L) { continue; }
					Others = Others + State.Feet[M].Goal
						- Rotate(YawTurn(State.Feet[M].GoalYaw - Pose.RootYaw), Pose.Legs[M].Foot - Pose.Root);
					++Count;
				}
				Others = Others * (1.0 / Count);
				Vec3 Move = Wanted - Others;
				const double Size = FlatLength(Move);
				if (Size > Settings.MaxStep) { Move = Move * (Settings.MaxStep / Size); }
				// Corrections fade out through the swing, so the foot never changes course sharply.
				const double Follow = Foot.Time <= 0.0 ? 1.0 : 1.0 - SmoothStep((Foot.Time - 0.1) / 0.5);
				Foot.Goal = Foot.Goal + (Place(Pose.Legs[L].Foot, Others + Move, WantedYaw) - Foot.Goal) * Follow;
				Foot.Goal.z = Ground(Foot.Goal) + (Pose.Legs[L].Foot.z - Pose.Root.z);
				Foot.GoalYaw += WrapAngle(WantedYaw - Foot.GoalYaw) * Follow;
			}
		}
		for (int L = 0; L < Pose.LegCount; ++L)
		{
			const BodyFoot& Foot = State.Feet[L];
			const double Alpha = SmoothStep(Foot.Time);
			const double Lift = std::sin(kPi * Alpha); // leaves and lands softly
			Out.FootLift[L] = Foot.Time < 1.0 ? Lift : 0.0;
			Out.Foot[L] = Foot.Start + (Foot.Goal - Foot.Start) * Alpha + Vec3{ 0.0, 0.0, Settings.StepHeight * Out.FootLift[L] };
			// Heel up first, toes up before landing. Longer steps roll more.
			const double Stride = ClampValue(FlatLength(Foot.Goal - Foot.Start) / (Settings.MaxStep > 1.0 ? Settings.MaxStep : 1.0), 0.0, 1.0);
			const Vec3 Along = Foot.Goal - Foot.Start;
			const double Facing = Stride > 0.01 ? (Along.x * std::cos(State.Yaw) + Along.y * std::sin(State.Yaw)) / FlatLength(Along) : 0.0;
			const double Roll = Foot.Time < 1.0
				? ToRadians(30.0 * Bump(Foot.Time / 0.6) - 14.0 * Bump((Foot.Time - 0.5) / 0.5)) * Stride * Facing * Settings.FootRoll : 0.0;
			Out.FootTurn[L] = YawTurn(Foot.StartYaw + (Foot.GoalYaw - Foot.StartYaw) * Alpha - Pose.RootYaw)
				* FromAxisAngle(Out.Right, Roll);
		}

		// ---- Keep the hips where the standing legs can reach the ground.
		// First let the hips sway: over the standing foot, and against the torso's lean.
		const SpringStep TorsoStep = MakeSpringStep(Settings.TorsoSpring.Strength, Settings.TorsoSpring.Damping, Dt);
		Vec3 Sway;
		{
			const Vec3 Side{ -std::sin(State.Yaw), std::cos(State.Yaw), 0.0 };
			for (int L = 0; L < Pose.LegCount; ++L)
			{
				const Vec3 Away = Rotate(YawTurn(State.Yaw - Pose.RootYaw), Pose.Legs[L].Hip - Pose.Pelvis);
				const double Lift = Out.FootLift[L];
				Sway = Sway - Side * ((Dot(Away, Side) > 0.0 ? 3.5 : -3.5) * Lift * Lift * Settings.WeightShift);
			}
			if (Pose.SpineCount > 0)
			{
				body::Torso Now;
				for (int I = 0; I < Pose.SpineCount; ++I)
				{
					Now.Twist[I] = State.Torso[I][0];
					Now.Lean[I] = { State.Torso[I][1], State.Torso[I][2], 0.0 };
				}
				Vec3 Resting[kMaxSpine], Posed[kMaxSpine];
				Quat Turns[kMaxSpine];
				for (int I = 0; I < Pose.SpineCount; ++I) { Resting[I] = Place(Pose.Spine[I], Pose.Root, State.Yaw); }
				body::PoseTorso(Resting, Pose.SpineCount, Now, Posed, Turns, nullptr, 0);
				Sway = Sway - (Posed[Pose.SpineCount - 1] - Resting[Pose.SpineCount - 1]) * (body::kBalance * Settings.Balance);
			}
			SpringScalar(State.Sway[0], State.SwayVelocity[0], Sway.x, TorsoStep);
			SpringScalar(State.Sway[1], State.SwayVelocity[1], Sway.y, TorsoStep);
			Sway = { State.Sway[0], State.Sway[1], 0.0 };
		}
		Vec3 Anchor = Vec3{ State.Anchor[0], State.Anchor[1], State.Anchor[2] } + Sway;

		// Bend the knees before a leg runs out of length, as people do.
		double Prepare = 0.0;
		for (int L = 0; L < Pose.LegCount; ++L)
		{
			const BodyFoot& Foot = State.Feet[L];
			const double Soft = Settings.LegReach * 0.95 * Pose.Legs[L].Length;
			auto Need = [&](const Vec3& Hip, const Vec3& Point)
			{
				const Vec3 To = Point - Hip;
				const double Flat = FlatLength(To);
				const double Behind = -(To.x * std::cos(State.Yaw) + To.y * std::sin(State.Yaw));
				const double Reach = Soft + body::kHeelRise * SmoothStep(Behind / 25.0) * ClampValue(Settings.FootRoll, 0.0, 1.0);
				return Hip.z - Point.z - std::sqrt(ClampValue(Reach * Reach - Flat * Flat, 0.0, Reach * Reach));
			};
			// While a foot swings, plan for where it stands and then for where it lands.
			const Vec3 Hip = Place(Pose.Legs[L].Hip, Anchor, State.Yaw);
			const double Blend = SmoothStep(Foot.Time);
			const double Bend = Need(Hip, Foot.Start) * (1.0 - Blend) + Need(Hip, Foot.Goal) * Blend;
			const double AtRest = Need(Pose.Legs[L].Hip, Pose.Legs[L].Foot);
			const double Extra = Bend - (AtRest > 0.0 ? AtRest : 0.0);
			if (Extra > Prepare) { Prepare = Extra; }
		}
		if (Prepare > Settings.MaxCrouch) { Prepare = Settings.MaxCrouch; }
		if (Crouch > Prepare) { Prepare = Crouch; }
		if (Settings.BodySpring.bEnabled)
		{
			SpringScalar(State.Drop, State.DropVelocity, Prepare,
				MakeSpringStep(Settings.BodySpring.Strength * 1.5, Settings.BodySpring.Damping, Dt));
		}
		else { State.Drop = Prepare; }

		double Needed = 0.0;
		const double DropLimit = Settings.MaxCrouch > State.Drop ? Settings.MaxCrouch : State.Drop;
		for (int Pass = 0; Pass < 6; ++Pass)
		{
			Needed = 0.0;
			for (int L = 0; L < Pose.LegCount; ++L)
			{
				const BodyFoot& Foot = State.Feet[L];
				// A foot lets go gradually as it lifts and takes hold as it comes down.
				const bool bLeaving = Foot.Time < 0.5;
				const Vec3 Hold = bLeaving ? Foot.Start : Foot.Goal;
				const double Grip = Foot.Time >= 1.0 ? 1.0
					: bLeaving ? 1.0 - SmoothStep(Foot.Time / 0.4) : SmoothStep((Foot.Time - 0.5) * 2.0);
				if (Grip <= 0.0) { continue; }
				const Vec3 Hip = Place(Pose.Legs[L].Hip, Anchor, State.Yaw);
				const Vec3 To = Hold - Hip;
				// A foot left behind rises onto its toes, which lengthens the leg.
				const double Behind = -(To.x * std::cos(State.Yaw) + To.y * std::sin(State.Yaw));
				const double Reach = Settings.LegReach * Pose.Legs[L].Length
					+ body::kHeelRise * SmoothStep(Behind / 25.0) * ClampValue(Settings.FootRoll, 0.0, 1.0);
				const double Height = ClampValue(Hip.z - Hold.z - DropLimit, 0.0, Reach);
				const double Allowed = std::sqrt(Reach * Reach - Height * Height);
				const double Flat = FlatLength(To);
				if (Flat > Allowed && Flat > kTiny)
				{
					Anchor = Anchor + Vec3{ To.x, To.y, 0.0 } * ((Flat - Allowed) / Flat * Grip);
				}
				const double Within = Flat < Allowed ? Flat : Allowed;
				const double Drop = (Hip.z - Hold.z - std::sqrt(Reach * Reach - Within * Within)) * Grip;
				if (Drop > Needed) { Needed = Drop; }
			}
		}
		State.Anchor[0] = Anchor.x - Sway.x; State.Anchor[1] = Anchor.y - Sway.y;
		if (Needed > DropLimit) { Needed = DropLimit; }
		if (Needed > State.Drop)
		{
			State.Drop = Needed;
			if (State.DropVelocity < 0.0) { State.DropVelocity = 0.0; }
		}

		// ---- Final body and torso.
		Out.Anchor = Anchor - Sway;
		Out.Yaw = State.Yaw;
		Out.Turn = YawTurn(State.Yaw - Pose.RootYaw);
		const Vec3 Lower{ 0.0, 0.0, -State.Drop };
		for (int L = 0; L < Pose.LegCount; ++L)
		{
			const Vec3 To = Place(Pose.Legs[L].Hip, Anchor, State.Yaw) + Lower - Out.Foot[L];
			const double Rise = ClampValue(Length(To) - Settings.LegReach * Pose.Legs[L].Length, 0.0, body::kHeelRise);
			// Up at once when the leg needs it, down gently.
			SpringScalar(State.Heel[L], State.HeelVelocity[L], Rise, MakeSpringStep(4.0, 1.0, Dt));
			if (Rise > State.Heel[L]) { State.Heel[L] = Rise; State.HeelVelocity[L] = 0.0; }
			if (State.Heel[L] < 1e-6) { State.Heel[L] = 0.0; }
			Out.HeelLift[L] = State.Heel[L] * ClampValue(Settings.FootRoll, 0.0, 1.0);
			Out.Foot[L] = Out.Foot[L] + Normalized(To) * Out.HeelLift[L];
			Out.FootTurn[L] = Out.FootTurn[L] * FromAxisAngle(Out.Right, std::asin(Out.HeelLift[L] / body::kFootLength));
		}
		Out.Pelvis = Place(Pose.Pelvis, Anchor, State.Yaw) + Lower;
		Vec3 Rest[kMaxSpine];
		for (int I = 0; I < Pose.SpineCount; ++I) { Rest[I] = Place(Pose.Spine[I], Anchor, State.Yaw) + Lower; }
		for (int A = 0; A < Pose.ArmCount; ++A) { Out.Shoulder[A] = Place(Pose.Arms[A].Shoulder, Anchor, State.Yaw) + Lower; }

		BodyPose Drive = Pose;
		for (int A = 0; A < Pose.ArmCount; ++A)
		{
			if (Pose.Arms[A].bStriking) { Drive.Arms[A].Target = BodyGoal(Pose.Arms[A]); }
		}
		body::Torso Bend = body::SolveTorso(Rest, Drive, Out.Shoulder, Settings, 1.0);
		for (int I = 0; I < Pose.SpineCount; ++I)
		{
			// The pull arrives through the arm, so the chest reacts first.
			const double Below = Pose.SpineCount > 1 ? 1.0 - static_cast<double>(I) / (Pose.SpineCount - 1) : 0.0;
			const SpringStep BoneStep = MakeSpringStep(Settings.TorsoSpring.Strength * (1.0 - ClampValue(Settings.Overlap, 0.0, 0.9) * Below),
				Settings.TorsoSpring.Damping, Dt);
			const double Goal[3] = { Bend.Twist[I], Bend.Lean[I].x, Bend.Lean[I].y };
			for (int K = 0; K < 3; ++K)
			{
				if (Settings.TorsoSpring.bEnabled) { SpringScalar(State.Torso[I][K], State.TorsoVelocity[I][K], Goal[K], BoneStep); }
				else { State.Torso[I][K] = Goal[K]; }
			}
			Bend.Twist[I] = State.Torso[I][0];
			Bend.Lean[I] = { State.Torso[I][1], State.Torso[I][2], 0.0 };
		}
		body::PoseTorso(Rest, Pose.SpineCount, Bend, Out.Spine, Out.SpineTurn, Out.Shoulder, Pose.ArmCount);

		// Free arms swing with the opposite leg.
		for (int A = 0; A < Pose.ArmCount; ++A)
		{
			const double ArmSide = Dot(Pose.Arms[A].Shoulder - Pose.Pelvis, Out.Right);
			double Forward = 0.0;
			for (int L = 0; L < Pose.LegCount; ++L)
			{
				const Vec3 Home = Place(Pose.Legs[L].Foot, Out.Anchor, State.Yaw);
				const Vec3 Off = Out.Foot[L] - Home;
				const double Ahead = Off.x * std::cos(State.Yaw) + Off.y * std::sin(State.Yaw);
				const bool bSameSide = Dot(Pose.Legs[L].Hip - Pose.Pelvis, Out.Right) * ArmSide > 0.0;
				Forward += (bSameSide ? -Ahead : Ahead) / Pose.LegCount;
			}
			const double Goal = ClampValue(Forward * 0.018, -0.6, 0.6) * Settings.ArmSwing
				* (1.0 - ClampValue(Pose.Arms[A].Weight, 0.0, 1.0));
			SpringScalar(State.Swing[A], State.SwingVelocity[A], Goal, TorsoStep);
			Out.ArmSwing[A] = State.Swing[A];
		}

		double Bent = 0.0;
		for (int I = 0; I < Pose.SpineCount; ++I) { Bent += std::fabs(Bend.Twist[I]) + Length(Bend.Lean[I]); }
		Out.Stage = State.bWalking ? BodyStage::Step
			: ShiftSize > 0.5 || Crouch > 0.5 ? BodyStage::Hips
			: Bent > ToRadians(0.5) ? BodyStage::Torso
			: WeightSum > kTiny ? BodyStage::Arm : BodyStage::Rest;
		return Out;
	}

	// Forgets the walk. Call when the solver has no weight.
	inline void ResetBody(BodyState& State) { State = BodyState{}; }
}
