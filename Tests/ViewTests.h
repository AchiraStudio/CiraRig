// Tests for CiraCore/CiraView.h. Included by CoreTests.cpp after its helpers.
#pragma once

static void TestViewDirections()
{
	const Vec3 Forward{ 1.0, 0.0, 0.0 }, Up{ 0.0, 0.0, 1.0 };
	EXPECT(Rotate(ViewOffsetRotation(30.0, 0.0, 0.0), Forward).z > 0.49);  // looks up
	EXPECT(Rotate(ViewOffsetRotation(0.0, 30.0, 0.0), Forward).y > 0.49);  // turns right
	EXPECT(Rotate(ViewOffsetRotation(0.0, 0.0, 30.0), Up).y > 0.49);       // tilts right
	EXPECT(std::fabs(LookDownDegrees(ViewOffsetRotation(-40.0, 70.0, 0.0)) - 40.0) < 1e-6);
}

static void TestViewMatchesCamera()
{
	for (int Trial = 0; Trial < 2000; ++Trial)
	{
		ChainBone Bones[6];
		AimSource Unused;
		BuildChain(Bones, Unused, 0.0);
		for (ChainBone& Bone : Bones) { Bone.MaxAngle = ToRadians(20.0); }

		ViewPose Camera{ { 9.0, 0.0, 168.0 }, Quat{} };
		const Quat Wanted = ViewOffsetRotation(Random(-85.0, 85.0), Random(-90.0, 90.0), 0.0);

		Quat Deltas[6];
		SolveViewRotation(Bones, 6, Camera, Wanted, Deltas);
		EXPECT(AngleOf(Inverse(Camera.Rotation) * Wanted) < 1e-6);
		for (int Index = 0; Index < 5; ++Index) { EXPECT(AngleOf(Deltas[Index]) <= ToRadians(20.0) + 1e-9); }

		// Moving the body by the offset puts the camera exactly where it was wanted.
		const Vec3 Position{ Random(-10.0, 10.0), Random(-10.0, 10.0), Random(150.0, 180.0) };
		const Vec3 Offset = BodyOffset(Camera.Position, Position, 1000.0);
		EXPECT(Near(Camera.Position + Offset, Position, 1e-9));
		EXPECT(Length(BodyOffset(Camera.Position, Position, 5.0)) <= 5.0 + 1e-9);
	}
}

static CameraSettings QuietSettings()
{
	CameraSettings Settings;
	Settings.SmoothingStrength = 0.0;
	Settings.CompensationForward = 0.0;
	Settings.BobVertical = Settings.BobHorizontal = Settings.BobPitch = Settings.BobRoll = 0.0;
	Settings.SwayVertical = Settings.SwayPitch = Settings.SwayYaw = 0.0;
	return Settings;
}

static void TestCameraEffects()
{
	const ViewPose Input{ { 0.0, 0.0, 165.0 }, Quat{} };
	const double Dt = 1.0 / 60.0;

	// Everything off: the view passes through unchanged.
	{
		CameraState State;
		const ViewPose Out = ApplyCameraEffects(Input, QuietSettings(), CharacterMotion{}, Dt, State);
		EXPECT(Near(Out.Position, Input.Position, 1e-9));
		EXPECT(AngleOf(Out.Rotation) < 1e-6);
	}

	// Looking down moves the camera forward; level does not.
	{
		CameraSettings Settings = QuietSettings();
		Settings.CompensationForward = 12.0;
		CameraState State;
		const ViewPose Down{ Input.Position, ViewOffsetRotation(-85.0, 0.0, 0.0) };
		const ViewPose Out = ApplyCameraEffects(Down, Settings, CharacterMotion{}, Dt, State);
		EXPECT(Near(Out.Position, Input.Position + Vec3{ 12.0, 0.0, 0.0 }, 1e-6));
	}

	// Bob stays within its amplitude and actually moves while running.
	{
		CameraSettings Settings = QuietSettings();
		Settings.BobVertical = 2.0;
		CameraState State;
		CharacterMotion Run;
		Run.HorizontalSpeed = 400.0;
		double Biggest = 0.0;
		for (int Frame = 0; Frame < 240; ++Frame)
		{
			const double Rise = ApplyCameraEffects(Input, Settings, Run, Dt, State).Position.z - Input.Position.z;
			Biggest = std::fabs(Rise) > Biggest ? std::fabs(Rise) : Biggest;
		}
		EXPECT(Biggest > 1.5);
		EXPECT(Biggest <= 2.0 + 1e-9);
	}

	// A hard landing dips the camera and then recovers. A soft one does nothing.
	for (const double FallSpeed : { 100.0, 1200.0 })
	{
		const CameraSettings Settings = QuietSettings();
		CameraState State;
		CharacterMotion Falling;
		Falling.bInAir = true;
		Falling.VerticalSpeed = -FallSpeed;
		ApplyCameraEffects(Input, Settings, Falling, Dt, State);

		double Lowest = 0.0;
		double Last = 0.0;
		for (int Frame = 0; Frame < 180; ++Frame)
		{
			Last = ApplyCameraEffects(Input, Settings, CharacterMotion{}, Dt, State).Position.z - Input.Position.z;
			Lowest = Last < Lowest ? Last : Lowest;
		}
		if (FallSpeed < Settings.LandingMinSpeed) { EXPECT(Lowest == 0.0); }
		else { EXPECT(Lowest < -11.0); EXPECT(Lowest >= -12.0 - 1e-9); }
		EXPECT(std::fabs(Last) < 0.05);
	}

	// Smoothing follows a crouch gradually but snaps on a teleport.
	{
		CameraSettings Settings = QuietSettings();
		Settings.SmoothingStrength = 5.0;
		CameraState State;
		ApplyCameraEffects(Input, Settings, CharacterMotion{}, Dt, State);
		const ViewPose Crouched{ { 0.0, 0.0, 120.0 }, Quat{} };
		const double AfterOneFrame = ApplyCameraEffects(Crouched, Settings, CharacterMotion{}, Dt, State).Position.z;
		EXPECT(AfterOneFrame < 165.0 && AfterOneFrame > 150.0);
		const ViewPose Far{ { 5000.0, 0.0, 165.0 }, Quat{} };
		EXPECT(Near(ApplyCameraEffects(Far, Settings, CharacterMotion{}, Dt, State).Position, Far.Position, 1e-9));
	}
}
