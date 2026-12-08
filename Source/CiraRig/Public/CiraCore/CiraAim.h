// Aim chain solver, aim target clamping and smoothing. No engine dependency.
#pragma once

#include "CiraMotion.h"

namespace cira
{
	// Rotation about Pivot that makes the ray (Origin, Direction) pass through Target.
	//
	// A rotation about Pivot keeps distances from Pivot, so we first find the point on
	// the ray that is as far from Pivot as the target is, then turn that point onto
	// the target. This is exact in one step.
	inline Quat SolveAimRotation(const Vec3& Pivot, const Vec3& Origin, const Vec3& Direction, const Vec3& Target)
	{
		const Vec3 Dir = Normalized(Direction);
		const Vec3 ToOrigin = Origin - Pivot;
		const Vec3 ToTarget = Target - Pivot;

		const double Along = Dot(ToOrigin, Dir);
		const double Disc = Along * Along - Dot(ToOrigin, ToOrigin) + Dot(ToTarget, ToTarget);
		if (Disc >= 0.0)
		{
			const double RayDistance = -Along + std::sqrt(Disc);
			if (RayDistance > kTiny)
			{
				return Between(ToOrigin + Dir * RayDistance, ToTarget);
			}
		}

		// The target is too close for an exact answer.
		return Between(Dir, ToTarget);
	}

	// Twist about Axis that brings CurrentUp back towards level. Axis runs from the
	// rotating bone to the target, so twisting about it does not change the aim error.
	inline Quat UprightTwist(const Vec3& Axis, const Vec3& Forward, const Vec3& CurrentUp,
		const Vec3& WorldUp, double Weight, double FadeRadians)
	{
		const Vec3 N = Normalized(Axis);
		const Vec3 F = Normalized(Forward);
		const Vec3 Up = Normalized(WorldUp, { 0.0, 0.0, 1.0 });

		const Vec3 From = Reject(CurrentUp, N);
		const Vec3 To = Reject(Reject(Up, F), N);
		if (Length(From) <= 1e-6 || Length(To) <= 1e-6) { return Quat{}; }

		// "Level" is undefined when looking straight up or down.
		const double FromVertical = std::acos(ClampValue(std::fabs(Dot(F, Up)), 0.0, 1.0));
		const double Fade = FadeRadians > kTiny ? ClampValue(FromVertical / FadeRadians, 0.0, 1.0) : 1.0;

		return FromAxisAngle(N, SignedAngle(From, To, N) * ClampValue(Weight, 0.0, 1.0) * Fade);
	}

	struct ChainBone
	{
		Vec3 Position;
		Quat Rotation;
		double Fraction = 1.0;
		double MaxAngle = kPi; // radians
		double UprightWeight = 0.0;
		RotationLimit Limit;   // extra limit on top of MaxAngle
		Quat LimitFrame;       // frame the extra limit is described in
	};

	struct AimSource
	{
		Vec3 Position;
		Quat Rotation;
		Vec3 LocalOffset;
		Vec3 LocalAxis{ 1.0, 0.0, 0.0 };
	};

	inline Vec3 AimOrigin(const AimSource& Aim) { return Aim.Position + Rotate(Aim.Rotation, Aim.LocalOffset); }
	inline Vec3 AimDirection(const AimSource& Aim) { return Normalized(Rotate(Aim.Rotation, Aim.LocalAxis)); }

	// Angle in radians between the aim ray and the direction to the target.
	inline double AimError(const AimSource& Aim, const Vec3& Target)
	{
		const Vec3 Wanted = Normalized(Target - AimOrigin(Aim));
		const Vec3 Actual = AimDirection(Aim);
		return std::atan2(Length(Cross(Actual, Wanted)), Dot(Actual, Wanted));
	}

	// Solves a chain ordered parent first. Bones and Aim hold the incoming pose and are
	// updated to the solved pose. OutLocalDeltas[i] is the extra rotation for bone i in
	// that bone's own space: NewRotation = RotationAfterParents * OutLocalDeltas[i].
	inline void SolveAimChain(ChainBone* Bones, int Count, AimSource& Aim, const Vec3& Target,
		const Vec3& WorldUp, double UprightFadeRadians, Quat* OutLocalDeltas)
	{
		// Remember which local direction of the aim element is level in the incoming
		// pose, so that any tilt authored in the animation survives.
		const Vec3 Up = Normalized(WorldUp, { 0.0, 0.0, 1.0 });
		const Vec3 InputLevel = Reject(Up, AimDirection(Aim));
		const bool bHasLevel = Length(InputLevel) > 1e-6;
		const Vec3 LocalUp = bHasLevel ? Rotate(Inverse(Aim.Rotation), Normalized(InputLevel)) : Vec3{};

		for (int Index = 0; Index < Count; ++Index)
		{
			const Vec3 Pivot = Bones[Index].Position;
			const Quat BoneRotation = Bones[Index].Rotation;

			Quat Delta = SolveAimRotation(Pivot, AimOrigin(Aim), AimDirection(Aim), Target);
			Delta = Scale(Delta, ClampValue(Bones[Index].Fraction, 0.0, 1.0));
			Delta = LimitAngle(Delta, Bones[Index].MaxAngle);
			Delta = ClampRotationInFrame(Delta, Bones[Index].LimitFrame, Bones[Index].Limit);

			if (bHasLevel && Bones[Index].UprightWeight > 0.0)
			{
				AimSource Moved = Aim;
				Moved.Rotation = Delta * Aim.Rotation;
				const Quat Twist = UprightTwist(Target - Pivot, AimDirection(Moved), Rotate(Moved.Rotation, LocalUp),
					Up, Bones[Index].UprightWeight, UprightFadeRadians);
				Delta = Twist * Delta;
			}

			OutLocalDeltas[Index] = Normalized(Inverse(BoneRotation) * Delta * BoneRotation);

			// Carry the rotation down to everything below this bone.
			for (int Child = Index; Child < Count; ++Child)
			{
				Bones[Child].Position = Pivot + Rotate(Delta, Bones[Child].Position - Pivot);
				Bones[Child].Rotation = Normalized(Delta * Bones[Child].Rotation);
			}
			Aim.Position = Pivot + Rotate(Delta, Aim.Position - Pivot);
			Aim.Rotation = Normalized(Delta * Aim.Rotation);
		}
	}

	// Limits Target to a yaw/pitch range seen from Origin in the given frame.
	// Side is state kept between calls: -1 left, +1 right, 0 not chosen yet.
	inline Vec3 ClampAimTarget(const Vec3& Origin, const Quat& Frame, const Vec3& Target,
		double YawMinDeg, double YawMaxDeg, double PitchMinDeg, double PitchMaxDeg,
		double HysteresisDeg, int& Side)
	{
		const Vec3 Local = Rotate(Inverse(Frame), Target - Origin);
		const double Distance = Length(Local);
		if (Distance <= kTiny) { return Target; }

		double Yaw = ToDegrees(std::atan2(Local.y, Local.x));
		double Pitch = ToDegrees(std::atan2(Local.z, std::sqrt(Local.x * Local.x + Local.y * Local.y)));

		const int YawSide = Yaw < 0.0 ? -1 : 1;
		if (std::fabs(Yaw) < HysteresisDeg || Side == 0)
		{
			Side = YawSide;
		}
		else if (Side != YawSide)
		{
			// Behind the character: stay on the side we were already on.
			Yaw += 360.0 * Side;
		}

		Yaw = ToRadians(ClampValue(Yaw, YawMinDeg, YawMaxDeg));
		Pitch = ToRadians(ClampValue(Pitch, PitchMinDeg, PitchMaxDeg));

		const Vec3 Clamped{
			std::cos(Pitch) * std::cos(Yaw) * Distance,
			std::cos(Pitch) * std::sin(Yaw) * Distance,
			std::sin(Pitch) * Distance
		};
		return Origin + Rotate(Frame, Clamped);
	}

	// Frame-rate independent blend factor for exponential smoothing.
	inline double SmoothingAlpha(double HalfLifeSeconds, double DeltaSeconds)
	{
		if (HalfLifeSeconds <= 0.0) { return 1.0; }
		if (DeltaSeconds <= 0.0) { return 0.0; }
		return 1.0 - std::pow(0.5, DeltaSeconds / HalfLifeSeconds);
	}
}
