// Tests for CiraCore/CiraMotion.h and the limb options. Included by CoreTests.cpp.
#pragma once

static void TestViewAngles()
{
	for (int Trial = 0; Trial < 2000; ++Trial)
	{
		const Quat Q = ViewOffsetRotation(Random(-89.0, 89.0), Random(-180.0, 180.0), Random(-180.0, 180.0));
		const ViewAngles A = ToViewAngles(Q);
		EXPECT(AngleOf(Inverse(Q) * ViewOffsetRotation(A.Pitch, A.Yaw, A.Roll)) < 1e-6);
	}
}

static void TestRotationLimits()
{
	RotationLimit Euler;
	Euler.Mode = LimitMode::Euler;
	const ViewAngles E = ToViewAngles(ClampRotation(ViewOffsetRotation(80.0, -150.0, 40.0), Euler));
	EXPECT(std::fabs(E.Pitch - 45.0) < 1e-6);
	EXPECT(std::fabs(E.Yaw + 90.0) < 1e-6);
	EXPECT(std::fabs(E.Roll - 10.0) < 1e-6);

	RotationLimit SwingTwist;
	SwingTwist.Mode = LimitMode::SwingTwist;
	SwingTwist.MaxTwist = 30.0;
	SwingTwist.MaxSwing = 20.0;
	for (int Trial = 0; Trial < 2000; ++Trial)
	{
		Quat Swing;
		const double Twist = SplitSwingTwist(ClampRotation(RandomQuat(), SwingTwist), Swing);
		EXPECT(std::fabs(Twist) <= ToRadians(30.0) + 1e-6);
		EXPECT(AngleOf(Swing) <= ToRadians(20.0) + 1e-6);
	}

	const Quat Small = ViewOffsetRotation(5.0, 5.0, 0.0);
	EXPECT(AngleOf(Inverse(Small) * ClampRotation(Small, Euler)) < 1e-6);
}

static void TestSprings()
{
	for (const double Damping : { 0.4, 1.0, 2.0 })
	{
		// Same result after one second at 30 and 120 fps, and it settles.
		double Slow = 0.0, SlowV = 0.0, Fast = 0.0, FastV = 0.0, Peak = 0.0;
		for (int Frame = 0; Frame < 30; ++Frame) { SpringScalar(Slow, SlowV, 1.0, MakeSpringStep(1.5, Damping, 1.0 / 30.0)); }
		for (int Frame = 0; Frame < 120; ++Frame) { SpringScalar(Fast, FastV, 1.0, MakeSpringStep(1.5, Damping, 1.0 / 120.0)); }
		EXPECT(std::fabs(Slow - Fast) < 1e-9);
		for (int Frame = 0; Frame < 1200; ++Frame)
		{
			SpringScalar(Fast, FastV, 1.0, MakeSpringStep(1.5, Damping, 1.0 / 120.0));
			Peak = Fast > Peak ? Fast : Peak;
		}
		EXPECT(std::fabs(Fast - 1.0) < 1e-3);
		if (Damping >= 1.0) { EXPECT(Peak <= 1.0 + 1e-9); }
	}

	SpringSettings Spring;
	Spring.bEnabled = true;
	QuatSpringState State;
	SpringQuat(State, Quat{}, Spring, 1.0 / 60.0);
	const Quat Goal = ViewOffsetRotation(30.0, 60.0, 0.0);
	for (int Frame = 0; Frame < 240; ++Frame) { SpringQuat(State, Goal, Spring, 1.0 / 60.0); }
	EXPECT(AngleOf(Inverse(State.Value) * Goal) < 1e-4);

	// From -170 to +170 yaw inside a +-175 limit must go the long way, through 0.
	RotationLimit Limit;
	Limit.Mode = LimitMode::Euler;
	Limit.YawMin = -175.0;
	Limit.YawMax = 175.0;
	ClampedSpringState Clamped;
	SpringClampedRotation(Clamped, ViewOffsetRotation(0.0, -170.0, 0.0), Limit, Spring, 1.0 / 60.0);
	bool bPassedFront = false;
	bool bPassedBehind = false;
	for (int Frame = 0; Frame < 240; ++Frame)
	{
		const double Yaw = ToViewAngles(SpringClampedRotation(Clamped, ViewOffsetRotation(0.0, 170.0, 0.0), Limit, Spring, 1.0 / 60.0)).Yaw;
		bPassedFront = bPassedFront || std::fabs(Yaw) < 20.0;
		bPassedBehind = bPassedBehind || std::fabs(Yaw) > 175.0 + 1e-6;
	}
	EXPECT(bPassedFront);
	EXPECT(!bPassedBehind);
}

static void TestEyes()
{
	const Eye Eyes[2] = { { { 0.0, -3.0, 0.0 }, { 1.0, 0.0, 0.0 } }, { { 0.0, 3.0, 0.0 }, { 1.0, 0.0, 0.0 } } };
	const double Max = ToRadians(35.0);
	const Vec3 Side{ 20.0, 200.0, 0.0 };
	const Vec3 Shared = ClampGazeTarget(Eyes, 2, Side, Max);
	for (const Eye& One : Eyes)
	{
		const Vec3 Gaze = Rotate(SolveEye(One, Shared, 10.0, Max), One.Forward);
		EXPECT(Length(Cross(Gaze, Normalized(Shared - One.Position))) < 1e-3); // both reach the same point
	}

	const Vec3 Ahead{ 300.0, 0.0, 0.0 };
	EXPECT(Near(ClampGazeTarget(Eyes, 2, Ahead, Max), Ahead, 1e-9));

	SaccadeSettings Settings;
	SaccadeState A, B;
	for (int Frame = 0; Frame < 600; ++Frame)
	{
		StepSaccade(A, Settings, 1.0 / 60.0);
		StepSaccade(B, Settings, 1.0 / 60.0);
		EXPECT(std::fabs(A.Yaw) <= Settings.Yaw && std::fabs(A.Pitch) <= Settings.Pitch);
		EXPECT(A.Yaw == B.Yaw); // same seed, same motion
	}
}

static void TestToggle()
{
	double Alpha = 0.0;
	EXPECT(StepToggle(Alpha, true, 10.0, 5.0, 0.05) == 0.5);
	EXPECT(StepToggle(Alpha, true, 10.0, 5.0, 1.0) == 1.0);
	StepToggle(Alpha, false, 10.0, 5.0, 0.1);
	EXPECT(std::fabs(Alpha - 0.5) < 1e-12);
}

static void TestLimbOptions()
{
	const Vec3 Root{ 0.0, 0.0, 0.0 }, Mid{ 20.0, 0.0, -20.0 }, End{ 0.0, 0.0, -40.0 };
	const Vec3 Far{ 0.0, 0.0, -100.0 };
	auto EndOf = [&](const LimbSolve& S)
	{
		return Root + Rotate(S.UpperDelta, Mid - Root) * S.UpperScale
			+ Rotate(S.LowerDelta * S.UpperDelta, End - Mid) * S.LowerScale;
	};

	LimbOptions Soft;
	Soft.MinBend = ToRadians(20.0);
	const double Segment = Length(Mid - Root);
	const double SoftReach = 2.0 * Segment * std::cos(ToRadians(10.0));
	EXPECT(std::fabs(Length(EndOf(SolveLimb(Root, Mid, End, Far, Mid, Soft)) - Root) - SoftReach) < 1e-6);

	for (const double Ratio : { 0.0, 0.5, 1.0 })
	{
		LimbOptions Stretch = Soft;
		Stretch.bAllowStretch = true;
		Stretch.LowerStretchRatio = Ratio;
		const LimbSolve Solve = SolveLimb(Root, Mid, End, Far, Mid, Stretch);
		EXPECT(Near(EndOf(Solve), Far, 1e-6));
		if (Ratio == 0.0) { EXPECT(Solve.LowerScale == 1.0 && Solve.UpperScale > 1.0); }
	}

	const Vec3 Axis{ 0.0, 0.0, -1.0 };
	const Quat Wanted = FromAxisAngle(Axis, ToRadians(80.0));
	EXPECT(std::fabs(AngleOf(LimbTwist(Axis, Quat{}, Wanted, 1.0, kPi, kPi)) - ToRadians(80.0)) < 1e-6);
	EXPECT(std::fabs(AngleOf(LimbTwist(Axis, Quat{}, Wanted, 1.0, ToRadians(30.0), kPi)) - ToRadians(30.0)) < 1e-6);
}
