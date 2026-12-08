// First-person solvers: camera effects and bending a body so that a camera point on
// it matches the wanted view. No engine dependency.
//
// A view rotation uses X = forward, Y = right, Z = up.
#pragma once

#include "CiraAim.h"

namespace cira
{
	// How far the view points below level, in degrees (negative when looking up).
	inline double LookDownDegrees(const Quat& View)
	{
		const Vec3 Forward = Rotate(View, { 1.0, 0.0, 0.0 });
		return ToDegrees(std::asin(ClampValue(-Forward.z, -1.0, 1.0)));
	}

	// 0 at or below Low, 1 at or above High, smooth in between.
	inline double SmoothRamp(double Value, double Low, double High)
	{
		if (High <= Low) { return Value >= High ? 1.0 : 0.0; }
		const double T = ClampValue((Value - Low) / (High - Low), 0.0, 1.0);
		return T * T * (3.0 - 2.0 * T);
	}

	// Shape of a landing dip: starts at rest, reaches 1 at PeakTime, then recovers.
	inline double LandingEnvelope(double Age, double PeakTime)
	{
		if (Age <= 0.0 || PeakTime <= 0.0) { return 0.0; }
		const double T = Age / PeakTime;
		return T * T * std::exp(2.0 * (1.0 - T));
	}

	struct CameraSettings
	{
		double SmoothingStrength = 5.0;  // spring frequency in Hz, 0 = off
		double SmoothingDamping = 1.0;
		double TeleportDistance = 100.0; // a bigger jump skips smoothing

		// Move the camera off the face and chest when looking down.
		double CompensationForward = 10.0;
		double CompensationUp = 0.0;
		double CompensationStartPitch = 20.0;
		double CompensationFullPitch = 80.0;

		double StridePeriod = 0.7; // seconds for two steps
		double BobMinSpeed = 10.0;
		double BobMaxSpeed = 400.0;
		double BobVertical = 1.5;
		double BobHorizontal = 1.0;
		double BobPitch = 0.3;
		double BobRoll = 0.3;

		double SwayFrequency = 0.25;
		double SwayVertical = 0.25;
		double SwayPitch = 0.2;
		double SwayYaw = 0.2;
		double SwayFadeSpeed = 150.0; // sway is gone at this speed

		double LandingMinSpeed = 200.0;
		double LandingMaxSpeed = 1000.0;
		double LandingMinDip = 2.0;
		double LandingMaxDip = 12.0;
		double LandingPeakTime = 0.12;

		double IntensityHalfLife = 0.12; // how fast bob and sway fade in and out
	};

	struct CharacterMotion
	{
		double HorizontalSpeed = 0.0;
		double VerticalSpeed = 0.0;
		bool bInAir = false;
	};

	constexpr int kMaxLandings = 4;

	struct CameraState
	{
		bool bStarted = false;
		Vec3 SmoothedPosition;
		Vec3 SmoothedVelocity;
		double StridePhase = 0.0;
		double BobIntensity = 0.0;
		double SwayTime = 0.0;
		double SwayIntensity = 0.0;
		bool bWasInAir = false;
		double FallSpeed = 0.0;
		double LandingAge[kMaxLandings] = {};
		double LandingDepth[kMaxLandings] = {};
	};

	struct ViewPose
	{
		Vec3 Position;
		Quat Rotation;
	};

	inline void AddLanding(CameraState& State, double Depth)
	{
		int Slot = 0;
		for (int Index = 1; Index < kMaxLandings; ++Index)
		{
			// Reuse an empty slot, otherwise the oldest.
			const bool bSlotFree = State.LandingDepth[Slot] <= 0.0;
			const bool bFree = State.LandingDepth[Index] <= 0.0;
			if (!bSlotFree && (bFree || State.LandingAge[Index] > State.LandingAge[Slot])) { Slot = Index; }
		}
		State.LandingAge[Slot] = 0.0;
		State.LandingDepth[Slot] = Depth;
	}

	// Turns the raw view into the wanted camera pose. World collision is not included.
	inline ViewPose ApplyCameraEffects(const ViewPose& Input, const CameraSettings& Settings,
		const CharacterMotion& Motion, double DeltaSeconds, CameraState& State)
	{
		const double Dt = DeltaSeconds > 0.0 ? DeltaSeconds : 0.0;

		// Smoothing of the incoming position (crouching, steps).
		if (!State.bStarted || Length(Input.Position - State.SmoothedPosition) > Settings.TeleportDistance)
		{
			State.SmoothedPosition = Input.Position;
			State.SmoothedVelocity = Vec3{};
			State.bStarted = true;
		}
		else if (Settings.SmoothingStrength <= 0.0)
		{
			State.SmoothedPosition = Input.Position;
			State.SmoothedVelocity = Vec3{};
		}
		else
		{
			const SpringStep Step = MakeSpringStep(Settings.SmoothingStrength, Settings.SmoothingDamping, Dt);
			SpringScalar(State.SmoothedPosition.x, State.SmoothedVelocity.x, Input.Position.x, Step);
			SpringScalar(State.SmoothedPosition.y, State.SmoothedVelocity.y, Input.Position.y, Step);
			SpringScalar(State.SmoothedPosition.z, State.SmoothedVelocity.z, Input.Position.z, Step);
		}

		ViewPose Out{ State.SmoothedPosition, Input.Rotation };

		// Level axes that follow the view's heading.
		const Vec3 Up{ 0.0, 0.0, 1.0 };
		const Vec3 Right = Normalized(Reject(Rotate(Input.Rotation, { 0.0, 1.0, 0.0 }), Up), { 0.0, 1.0, 0.0 });
		const Vec3 Forward = Cross(Right, Up);

		// Looking-down compensation.
		const double Down = SmoothRamp(LookDownDegrees(Input.Rotation),
			Settings.CompensationStartPitch, Settings.CompensationFullPitch);
		Out.Position = Out.Position + Forward * (Settings.CompensationForward * Down) + Up * (Settings.CompensationUp * Down);

		// Head bob while moving on the ground.
		const double Speed = Motion.HorizontalSpeed;
		const double WantedBob = Motion.bInAir ? 0.0 :
			ClampValue((Speed - Settings.BobMinSpeed) / (Settings.BobMaxSpeed - Settings.BobMinSpeed + kTiny), 0.0, 1.0);
		const double Fade = SmoothingAlpha(Settings.IntensityHalfLife, Dt);
		State.BobIntensity += (WantedBob - State.BobIntensity) * Fade;
		if (Settings.StridePeriod > 0.0 && State.BobIntensity > 1e-3)
		{
			State.StridePhase = std::fmod(State.StridePhase + 2.0 * kPi * Dt / Settings.StridePeriod, 2.0 * kPi);
		}
		const double Stride = std::sin(State.StridePhase);        // once per two steps
		const double Step = std::sin(2.0 * State.StridePhase);    // once per step
		const double Bob = State.BobIntensity;

		// Idle sway. The frequency ratios are irrational, so it does not loop.
		const double WantedSway = Motion.bInAir || Settings.SwayFadeSpeed <= 0.0 ? 0.0 :
			1.0 - ClampValue(Speed / Settings.SwayFadeSpeed, 0.0, 1.0);
		State.SwayIntensity += (WantedSway - State.SwayIntensity) * Fade;
		State.SwayTime += Dt;
		const double Base = 2.0 * kPi * Settings.SwayFrequency * State.SwayTime;
		const double Sway = State.SwayIntensity;

		Out.Position = Out.Position
			+ Up * (Settings.BobVertical * Bob * Step + Settings.SwayVertical * Sway * std::sin(Base))
			+ Right * (Settings.BobHorizontal * Bob * Stride);

		const double Pitch = Settings.BobPitch * Bob * Step + Settings.SwayPitch * Sway * std::sin(Base * 1.6180339887);
		const double Yaw = Settings.SwayYaw * Sway * std::sin(Base * 0.7071067812);
		const double Roll = Settings.BobRoll * Bob * Stride;
		Out.Rotation = Normalized(Out.Rotation * ViewOffsetRotation(Pitch, Yaw, Roll));

		// Landing dip, detected from the in-air flag.
		if (Motion.bInAir)
		{
			State.FallSpeed = -Motion.VerticalSpeed > 0.0 ? -Motion.VerticalSpeed : 0.0;
		}
		for (int Index = 0; Index < kMaxLandings; ++Index)
		{
			if (State.LandingDepth[Index] > 0.0)
			{
				State.LandingAge[Index] += Dt;
				if (State.LandingAge[Index] > Settings.LandingPeakTime * 8.0) { State.LandingDepth[Index] = 0.0; }
			}
		}
		if (State.bWasInAir && !Motion.bInAir && State.FallSpeed >= Settings.LandingMinSpeed)
		{
			const double Hardness = ClampValue((State.FallSpeed - Settings.LandingMinSpeed)
				/ (Settings.LandingMaxSpeed - Settings.LandingMinSpeed + kTiny), 0.0, 1.0);
			AddLanding(State, Settings.LandingMinDip + (Settings.LandingMaxDip - Settings.LandingMinDip) * Hardness);
		}
		State.bWasInAir = Motion.bInAir;

		double Dip = 0.0;
		for (int Index = 0; Index < kMaxLandings; ++Index)
		{
			Dip += State.LandingDepth[Index] * LandingEnvelope(State.LandingAge[Index], Settings.LandingPeakTime);
		}
		Out.Position.z -= ClampValue(Dip, 0.0, Settings.LandingMaxDip);

		return Out;
	}

	// Shares the rotation needed to match WantedRotation over a chain ordered parent
	// first. The last bone takes whatever is left, with no limit, so the view always
	// matches. Bones and Camera are updated; OutLocalDeltas is as in SolveAimChain.
	inline void SolveViewRotation(ChainBone* Bones, int Count, ViewPose& Camera, const Quat& WantedRotation,
		Quat* OutLocalDeltas)
	{
		for (int Index = 0; Index < Count; ++Index)
		{
			const Vec3 Pivot = Bones[Index].Position;
			const Quat BoneRotation = Bones[Index].Rotation;

			Quat Delta = Normalized(WantedRotation * Inverse(Camera.Rotation));
			if (Index + 1 < Count)
			{
				Delta = Scale(Delta, ClampValue(Bones[Index].Fraction, 0.0, 1.0));
				Delta = LimitAngle(Delta, Bones[Index].MaxAngle);
			}

			OutLocalDeltas[Index] = Normalized(Inverse(BoneRotation) * Delta * BoneRotation);

			for (int Child = Index; Child < Count; ++Child)
			{
				Bones[Child].Position = Pivot + Rotate(Delta, Bones[Child].Position - Pivot);
				Bones[Child].Rotation = Normalized(Delta * Bones[Child].Rotation);
			}
			Camera.Position = Pivot + Rotate(Delta, Camera.Position - Pivot);
			Camera.Rotation = Normalized(Delta * Camera.Rotation);
		}
	}

	// How far to move the whole body so the camera reaches the wanted position.
	inline Vec3 BodyOffset(const Vec3& CameraPosition, const Vec3& WantedPosition, double MaxDistance)
	{
		const Vec3 Offset = WantedPosition - CameraPosition;
		const double Distance = Length(Offset);
		if (Distance <= MaxDistance || Distance <= kTiny) { return Offset; }
		return Offset * (MaxDistance / Distance);
	}
}
