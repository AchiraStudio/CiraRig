// Springs, rotation limits, eye gaze and toggles. No engine dependency.
// Frames used here are X = forward, Y = right, Z = up.
#pragma once

#include <cstdint>

#include "CiraMath.h"

namespace cira
{
	// ---------------------------------------------------------------- view angles

	// Positive angles look up, turn right and tilt right.
	inline Quat ViewOffsetRotation(double PitchDeg, double YawDeg, double RollDeg)
	{
		const Quat Yaw = FromAxisAngle({ 0.0, 0.0, 1.0 }, ToRadians(YawDeg));
		const Quat Pitch = FromAxisAngle({ 0.0, 1.0, 0.0 }, -ToRadians(PitchDeg));
		const Quat Roll = FromAxisAngle({ 1.0, 0.0, 0.0 }, -ToRadians(RollDeg));
		return Yaw * Pitch * Roll;
	}

	struct ViewAngles
	{
		double Pitch = 0.0;
		double Yaw = 0.0;
		double Roll = 0.0;
	};

	// Inverse of ViewOffsetRotation. Degrees.
	inline ViewAngles ToViewAngles(const Quat& Q)
	{
		const Vec3 Forward = Rotate(Q, { 1.0, 0.0, 0.0 });
		ViewAngles Angles;
		Angles.Yaw = ToDegrees(std::atan2(Forward.y, Forward.x));
		Angles.Pitch = ToDegrees(std::asin(ClampValue(Forward.z, -1.0, 1.0)));
		const Quat Rest = Inverse(ViewOffsetRotation(Angles.Pitch, Angles.Yaw, 0.0)) * Q;
		const double Sign = Rest.w < 0.0 ? -1.0 : 1.0;
		Angles.Roll = -ToDegrees(2.0 * std::atan2(Rest.x * Sign, Rest.w * Sign));
		return Angles;
	}

	// ------------------------------------------------------------- rotation limits

	enum class LimitMode { None, SwingTwist, Euler };

	struct RotationLimit
	{
		LimitMode Mode = LimitMode::None;
		// SwingTwist, degrees. Twist is around Z.
		double MaxTwist = 90.0;
		double MaxSwing = 90.0;
		// Euler, degrees.
		double PitchMin = -45.0, PitchMax = 45.0;
		double YawMin = -90.0, YawMax = 90.0;
		double RollMin = -10.0, RollMax = 10.0;
	};

	// Twist angle about Z in radians, and the swing that remains.
	inline double SplitSwingTwist(const Quat& Q, Quat& OutSwing)
	{
		const double Sign = Q.w < 0.0 ? -1.0 : 1.0;
		const Quat Twist = Normalized(Quat{ 0.0, 0.0, Q.z * Sign, Q.w * Sign });
		OutSwing = Normalized(Q * Inverse(Twist));
		return 2.0 * std::atan2(Twist.z, Twist.w);
	}

	inline Quat ClampRotation(const Quat& Q, const RotationLimit& Limit)
	{
		if (Limit.Mode == LimitMode::SwingTwist)
		{
			Quat Swing;
			const double Max = ToRadians(Limit.MaxTwist);
			const double Twist = ClampValue(SplitSwingTwist(Q, Swing), -Max, Max);
			return Normalized(LimitAngle(Swing, ToRadians(Limit.MaxSwing)) * FromAxisAngle({ 0.0, 0.0, 1.0 }, Twist));
		}
		if (Limit.Mode == LimitMode::Euler)
		{
			const ViewAngles A = ToViewAngles(Q);
			return ViewOffsetRotation(
				ClampValue(A.Pitch, Limit.PitchMin, Limit.PitchMax),
				ClampValue(A.Yaw, Limit.YawMin, Limit.YawMax),
				ClampValue(A.Roll, Limit.RollMin, Limit.RollMax));
		}
		return Q;
	}

	// Clamps a rotation whose limits are described in Frame.
	inline Quat ClampRotationInFrame(const Quat& Q, const Quat& Frame, const RotationLimit& Limit)
	{
		if (Limit.Mode == LimitMode::None) { return Q; }
		return Normalized(Frame * ClampRotation(Normalized(Inverse(Frame) * Q * Frame), Limit) * Inverse(Frame));
	}

	// --------------------------------------------------------------------- springs

	struct SpringSettings
	{
		bool bEnabled = false;
		double Strength = 4.0; // oscillation frequency in Hz when undamped
		double Damping = 1.0;  // 1 = no overshoot
	};

	// Exact step of a damped spring: x' = A x + B v, v' = C x + D v.
	struct SpringStep
	{
		double A = 1.0, B = 0.0, C = 0.0, D = 1.0;
	};

	inline SpringStep MakeSpringStep(double Strength, double Damping, double Dt)
	{
		SpringStep Step;
		const double W = 2.0 * kPi * Strength;
		if (Dt <= 0.0 || W <= 0.0) { return Step; }
		const double Z = Damping > 0.0 ? Damping : 0.0;
		if (Z < 1.0 - 1e-4)
		{
			const double Wd = W * std::sqrt(1.0 - Z * Z);
			const double E = std::exp(-Z * W * Dt);
			const double Cos = std::cos(Wd * Dt);
			const double Sin = std::sin(Wd * Dt);
			Step.A = E * (Cos + Z * W / Wd * Sin);
			Step.B = E * Sin / Wd;
			Step.C = -E * W * W / Wd * Sin;
			Step.D = E * (Cos - Z * W / Wd * Sin);
		}
		else if (Z <= 1.0 + 1e-4)
		{
			const double E = std::exp(-W * Dt);
			Step.A = E * (1.0 + W * Dt);
			Step.B = E * Dt;
			Step.C = -E * W * W * Dt;
			Step.D = E * (1.0 - W * Dt);
		}
		else
		{
			const double Root = std::sqrt(Z * Z - 1.0);
			const double R1 = -W * (Z - Root);
			const double R2 = -W * (Z + Root);
			const double E1 = std::exp(R1 * Dt);
			const double E2 = std::exp(R2 * Dt);
			Step.A = (R1 * E2 - R2 * E1) / (R1 - R2);
			Step.B = (E1 - E2) / (R1 - R2);
			Step.C = R1 * R2 * (E2 - E1) / (R1 - R2);
			Step.D = (R1 * E1 - R2 * E2) / (R1 - R2);
		}
		return Step;
	}

	inline void SpringScalar(double& Value, double& Velocity, double Target, const SpringStep& Step)
	{
		const double Error = Value - Target;
		Value = Target + Step.A * Error + Step.B * Velocity;
		Velocity = Step.C * Error + Step.D * Velocity;
	}

	inline Vec3 ToRotationVector(const Quat& Q)
	{
		const double Sign = Q.w < 0.0 ? -1.0 : 1.0;
		const Vec3 V{ Q.x * Sign, Q.y * Sign, Q.z * Sign };
		const double Sine = Length(V);
		if (Sine <= kTiny) { return Vec3{}; }
		return V * (2.0 * std::atan2(Sine, Q.w * Sign) / Sine);
	}

	inline Quat FromRotationVector(const Vec3& V) { return FromAxisAngle(V, Length(V)); }

	struct QuatSpringState
	{
		bool bStarted = false;
		Quat Value;
		Vec3 Velocity;
	};

	// Moves State towards Target. The first call, or a disabled spring, snaps.
	inline Quat SpringQuat(QuatSpringState& State, const Quat& Target, const SpringSettings& Spring, double Dt)
	{
		if (!State.bStarted || !Spring.bEnabled)
		{
			State.bStarted = true;
			State.Value = Target;
			State.Velocity = Vec3{};
			return Target;
		}
		const SpringStep Step = MakeSpringStep(Spring.Strength, Spring.Damping, Dt);
		const Vec3 Error = ToRotationVector(State.Value * Inverse(Target));
		const Vec3 NewError = Error * Step.A + State.Velocity * Step.B;
		State.Velocity = Error * Step.C + State.Velocity * Step.D;
		State.Value = Normalized(FromRotationVector(NewError) * Target);
		return State.Value;
	}

	// A spring whose whole path stays inside the limits: the limited angles are
	// sprung as plain numbers, so it never takes a short cut through a forbidden side.
	struct ClampedSpringState
	{
		bool bStarted = false;
		double Value[3] = {};
		double Velocity[3] = {};
	};

	inline Quat SpringClampedRotation(ClampedSpringState& State, const Quat& Target,
		const RotationLimit& Limit, const SpringSettings& Spring, double Dt)
	{
		const Quat Clamped = ClampRotation(Target, Limit);
		double Wanted[3] = {};
		if (Limit.Mode == LimitMode::Euler)
		{
			const ViewAngles A = ToViewAngles(Clamped);
			Wanted[0] = A.Pitch; Wanted[1] = A.Yaw; Wanted[2] = A.Roll;
		}
		else
		{
			Quat Swing;
			Wanted[0] = SplitSwingTwist(Clamped, Swing);
			const Vec3 S = ToRotationVector(Swing); // lies in the XY plane
			Wanted[1] = S.x; Wanted[2] = S.y;
		}

		const bool bSnap = !State.bStarted || !Spring.bEnabled;
		const SpringStep Step = MakeSpringStep(Spring.Strength, Spring.Damping, Dt);
		for (int Index = 0; Index < 3; ++Index)
		{
			if (bSnap) { State.Value[Index] = Wanted[Index]; State.Velocity[Index] = 0.0; }
			else { SpringScalar(State.Value[Index], State.Velocity[Index], Wanted[Index], Step); }
		}
		State.bStarted = true;

		const Quat Result = Limit.Mode == LimitMode::Euler
			? ViewOffsetRotation(State.Value[0], State.Value[1], State.Value[2])
			: Normalized(FromRotationVector({ State.Value[1], State.Value[2], 0.0 })
				* FromAxisAngle({ 0.0, 0.0, 1.0 }, State.Value[0]));
		return ClampRotation(Result, Limit); // a bouncy spring may overshoot
	}

	// ------------------------------------------------------------------------ eyes

	struct Eye
	{
		Vec3 Position;
		Vec3 Forward; // resting gaze direction, unit length
	};

	// Moves Target until every eye can reach it, so the eyes keep converging.
	inline Vec3 ClampGazeTarget(const Eye* Eyes, int Count, Vec3 Target, double MaxAngle)
	{
		for (int Pass = 0; Pass < 16; ++Pass)
		{
			for (int Index = 0; Index < Count; ++Index)
			{
				const Vec3 To = Target - Eyes[Index].Position;
				const Quat Turn = Between(Eyes[Index].Forward, To);
				if (AngleOf(Turn) > MaxAngle)
				{
					Target = Eyes[Index].Position + Rotate(LimitAngle(Turn, MaxAngle), Eyes[Index].Forward) * Length(To);
				}
			}
		}
		return Target;
	}

	// World-space rotation that turns one eye towards Target.
	inline Quat SolveEye(const Eye& One, const Vec3& Target, double MinDistance, double MaxAngle)
	{
		Vec3 To = Target - One.Position;
		if (Length(To) < MinDistance) { To = Normalized(To, One.Forward) * MinDistance; }
		return LimitAngle(Between(One.Forward, To), MaxAngle);
	}

	struct SaccadeSettings
	{
		std::uint32_t Seed = 1;
		double IntervalMin = 0.4, IntervalMax = 2.0; // seconds
		double Pitch = 1.5; // degrees either way
		double Yaw = 2.5;
	};

	struct SaccadeState
	{
		std::uint32_t Random = 0;
		double TimeLeft = 0.0;
		double Pitch = 0.0;
		double Yaw = 0.0;
	};

	inline double NextUnit(std::uint32_t& Random)
	{
		Random ^= Random << 13;
		Random ^= Random >> 17;
		Random ^= Random << 5;
		return static_cast<double>(Random) / 4294967295.0;
	}

	inline void StepSaccade(SaccadeState& State, const SaccadeSettings& Settings, double Dt)
	{
		if (State.Random == 0) { State.Random = Settings.Seed != 0 ? Settings.Seed : 1; }
		State.TimeLeft -= Dt > 0.0 ? Dt : 0.0;
		if (State.TimeLeft > 0.0) { return; }
		State.TimeLeft = Settings.IntervalMin + (Settings.IntervalMax - Settings.IntervalMin) * NextUnit(State.Random);
		State.Pitch = Settings.Pitch * (2.0 * NextUnit(State.Random) - 1.0);
		State.Yaw = Settings.Yaw * (2.0 * NextUnit(State.Random) - 1.0);
	}

	// ---------------------------------------------------------------------- toggle

	inline double EaseCubicInOut(double T)
	{
		T = ClampValue(T, 0.0, 1.0);
		if (T < 0.5) { return 4.0 * T * T * T; }
		const double U = -2.0 * T + 2.0;
		return 1.0 - U * U * U / 2.0;
	}

	// Moves Alpha towards 1 or 0 at a constant rate and returns the eased weight.
	inline double StepToggle(double& Alpha, bool bOn, double SpeedUp, double SpeedDown, double Dt)
	{
		const double Step = (bOn ? SpeedUp : SpeedDown) * (Dt > 0.0 ? Dt : 0.0);
		Alpha = ClampValue(Alpha + (bOn ? Step : -Step), 0.0, 1.0);
		return EaseCubicInOut(Alpha);
	}
}
