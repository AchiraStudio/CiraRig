// Tests for CiraCore/CiraBody.h. Included by CoreTests.cpp.
#pragma once

// A mannequin-sized character facing +X with slightly bent legs.
static BodyPose MakeBody()
{
	BodyPose Pose;
	Pose.Pelvis = { 0.0, 0.0, 95.0 };
	const double Heights[4] = { 100.0, 112.0, 125.0, 138.0 };
	Pose.SpineCount = 4;
	for (int I = 0; I < 4; ++I) { Pose.Spine[I] = { 0.0, 0.0, Heights[I] }; Pose.SpineShare[I] = 1.0; }
	Pose.ArmCount = 2;
	Pose.LegCount = 2;
	for (int S = 0; S < 2; ++S)
	{
		const double Side = S == 0 ? -1.0 : 1.0; // left, right
		Pose.Arms[S].Shoulder = { 0.0, 18.0 * Side, 145.0 };
		Pose.Arms[S].Length = 56.0;
		Pose.Legs[S].Hip = { 0.0, 10.0 * Side, 92.0 };
		Pose.Legs[S].Foot = { 0.0, 12.0 * Side, 8.0 };
		Pose.Legs[S].Length = 86.0;
	}
	return Pose;
}

struct BodyRun
{
	BodyPose Pose = MakeBody();
	BodySettings Settings;
	BodyState State;
	BodyResult Out;
	bool bHasLast = false;
	double FootSlip = 0.0;   // largest move of a planted foot in one frame
	double PelvisJump = 0.0; // largest pelvis move in one frame
	double ShoulderJump = 0.0;
	double KickX = 0.0, KickZ = 0.0;
	double Jerk = 0.0;       // largest change of pelvis speed in one frame, cm/s
	double FootJerk = 0.0;
	Vec3 PelvisSpeed, FootSpeed[2];
	int Frames = 0;
	double LegOver = 0.0;    // furthest a planted leg is past its length
	int Steps = 0;

	void Frame(double Dt = 1.0 / 60.0)
	{
		const BodyResult Last = Out;
		Out = StepBody(Pose, Settings, State, Dt, FlatGround{ Pose.Root.z });
		for (int L = 0; L < Pose.LegCount; ++L)
		{
			if (Out.FootLift[L] == 0.0)
			{
				const Vec3 Hip = Out.Pelvis + Rotate(Out.Turn, Pose.Legs[L].Hip - Pose.Pelvis);
				LegOver = std::fmax(LegOver, Length(Out.Foot[L] - Hip) - Pose.Legs[L].Length);
			}
			if (!bHasLast) { continue; }
			if (Out.FootLift[L] == 0.0 && Last.FootLift[L] == 0.0 && Out.HeelLift[L] == 0.0 && Last.HeelLift[L] == 0.0) { FootSlip = std::fmax(FootSlip, Length(Out.Foot[L] - Last.Foot[L])); }
			if (Out.FootLift[L] > 0.0 && Last.FootLift[L] == 0.0) { ++Steps; }
		}
		if (bHasLast)
		{
			PelvisJump = std::fmax(PelvisJump, Length(Out.Pelvis - Last.Pelvis));
			ShoulderJump = std::fmax(ShoulderJump, Length(Out.Shoulder[1] - Last.Shoulder[1]));
		}
		if (bHasLast)
		{
			const Vec3 Speed = (Out.Pelvis - Last.Pelvis) * (1.0 / Dt);
			if (Frames > 1) { KickX = std::fmax(KickX, FlatLength(Speed - PelvisSpeed)); KickZ = std::fmax(KickZ, std::fabs(Speed.z - PelvisSpeed.z)); Jerk = std::fmax(Jerk, Length(Speed - PelvisSpeed)); }
			PelvisSpeed = Speed;
			for (int L = 0; L < 2; ++L)
			{
				const Vec3 Move = (Out.Foot[L] - Last.Foot[L]) * (1.0 / Dt);
				if (Frames > 1) { FootJerk = std::fmax(FootJerk, Length(Move - FootSpeed[L])); }
				FootSpeed[L] = Move;
			}
		}
		++Frames;
		bHasLast = true;
	}
	void Pull(const Vec3& Target, double Seconds)
	{
		Pose.Arms[1].Target = Target;
		Pose.Arms[1].Weight = 1.0;
		for (double T = 0.0; T < Seconds; T += 1.0 / 60.0) { Frame(); }
	}
	double Gap() const { return Length(Pose.Arms[1].Target - Out.Shoulder[1]) - Pose.Arms[1].Length; }
	double Bend() const { return AngleOf(Out.SpineTurn[Pose.SpineCount - 1]); }
};

// A person walking changes hip speed by a few cm/s per frame, never by a sudden kick.
static void TestBodyIsSmooth()
{
	for (const double Speed : { 40.0, 80.0, 140.0 })
	{
		BodyRun Run;
		double SwingMin = 0.0, SwingMax = 0.0, Side = 0.0;
		for (int F = 0; F < 600; ++F)
		{
			const double T = F / 60.0;
			// Eases in, walks a curve, eases out.
			const double S = 50.0 + Speed * 8.0 * SmoothStep(T / 8.0);
			Run.Pull({ S, 18.0 + 60.0 * std::sin(S * 0.006), 125.0 }, 1e-9);
			SwingMin = std::fmin(SwingMin, Run.Out.ArmSwing[0]);
			SwingMax = std::fmax(SwingMax, Run.Out.ArmSwing[0]);
			Side = std::fmax(Side, Length(Run.Out.Pelvis - Run.Out.Anchor - Vec3{ 0.0, 0.0, Run.Out.Pelvis.z }));
		}
		std::printf("smooth %.0f cm/s: pelvis kick %.1f (flat %.1f, up %.1f), foot kick %.1f cm/s per frame, free arm %.0f..%.0f deg, sway %.1f cm\n",
			Speed, Run.Jerk, Run.KickX, Run.KickZ, Run.FootJerk, ToDegrees(SwingMin), ToDegrees(SwingMax), Side);
		EXPECT(Run.Jerk < 40.0);
		EXPECT(Run.FootJerk < 100.0 + Speed);
		EXPECT(SwingMin < -0.03 && SwingMax > 0.03);
		EXPECT(Side < 15.0);
	}
}

static void TestBodyStages()
{
	// No pull: nothing moves.
	BodyRun Rest;
	for (int I = 0; I < 60; ++I) { Rest.Frame(); }
	EXPECT(Near(Rest.Out.Pelvis, Rest.Pose.Pelvis, 1e-9));
	EXPECT(Near(Rest.Out.Shoulder[1], Rest.Pose.Arms[1].Shoulder, 1e-9));
	EXPECT(Rest.Out.Stage == BodyStage::Rest);

	const Vec3 Shoulder = Rest.Pose.Arms[1].Shoulder;
	const BodyStage Wanted[4] = { BodyStage::Arm, BodyStage::Torso, BodyStage::Hips, BodyStage::Step };
	const double Distance[4] = { 40.0, 65.0, 92.0, 250.0 };
	for (int I = 0; I < 4; ++I)
	{
		BodyRun Run;
		BodyStage Highest = BodyStage::Rest;
		Run.Pose.Arms[1].Target = Shoulder + Vec3{ Distance[I], 0.0, 0.0 };
		Run.Pose.Arms[1].Weight = 1.0;
		for (int F = 0; F < 240; ++F) { Run.Frame(); if (Run.Out.Stage > Highest) { Highest = Run.Out.Stage; } }
		std::printf("pull %.0f cm: stage %d, torso %.1f deg, hips moved %.1f cm, %d steps, gap %.2f\n", Distance[I],
			static_cast<int>(Highest), ToDegrees(Run.Bend()), FlatLength(Run.Out.Pelvis - Run.Pose.Pelvis), Run.Steps, Run.Gap());
		EXPECT(Highest == Wanted[I]);
		EXPECT(Run.Gap() <= 1e-3); // the hand always gets there
		EXPECT(Run.FootSlip < 1e-9);
		EXPECT(Run.LegOver < 1e-3);
		if (I < 3) { EXPECT(Run.Steps == 0); }
	}
}

static void TestBodyWalks()
{
	// Drag steadily forwards for four seconds.
	for (const double Speed : { 40.0, 80.0, 140.0 })
	{
		BodyRun Run;
		double WorstGap = 0.0;
		for (int F = 0; F < 480; ++F)
		{
			Run.Pull({ 50.0 + Speed * F / 60.0, 18.0, 130.0 }, 1e-9);
			WorstGap = std::fmax(WorstGap, Run.Gap());
		}
		std::printf("drag %.0f cm/s: %d steps, walked %.0f cm, worst gap %.1f, pelvis %.2f cm/frame, shoulder %.2f\n", Speed,
			Run.Steps, FlatLength(Run.Out.Pelvis), WorstGap, Run.PelvisJump, Run.ShoulderJump);
		EXPECT(Run.Steps >= 6);
		EXPECT(Run.FootSlip < 1e-9);
		EXPECT(Run.LegOver < 1.0);
		EXPECT(WorstGap < 8.0); // starts from a standstill, so it trails for a moment
		EXPECT(Run.PelvisJump < 3.0 * Speed / 60.0 + 1.0);
		EXPECT(Run.ShoulderJump < 3.0 * Speed / 60.0 + 2.0);

		// Then stand still: walking ends with the feet under the body.
		Run.Pull(Run.Pose.Arms[1].Target, 3.0);
		const int Before = Run.Steps;
		Run.Pull(Run.Pose.Arms[1].Target, 2.0);
		EXPECT(Run.Steps == Before);
		EXPECT(Run.Out.Stage != BodyStage::Step);
		EXPECT(std::fabs(Run.Out.Foot[1].y - Run.Out.Foot[0].y) > 15.0);
		EXPECT(std::fabs(Run.Out.Foot[1].x - Run.Out.Foot[0].x) < 8.0);
	}
}

static void TestBodyEverywhere()
{
	// Any target, any time: ends up reached, planted, still, and finite.
	int Missed = 0, Restless = 0;
	for (int Trial = 0; Trial < 300; ++Trial)
	{
		BodyRun Run;
		Run.Pull({ Random(-400.0, 400.0), Random(-400.0, 400.0), Random(40.0, 190.0) }, 9.0);
		if (Run.Gap() > 0.1) { ++Missed; std::printf("missed (%.0f %.0f %.0f) by %.2f\n", Run.Pose.Arms[1].Target.x, Run.Pose.Arms[1].Target.y, Run.Pose.Arms[1].Target.z, Run.Gap()); }
		const Vec3 Pelvis = Run.Out.Pelvis;
		Run.Pull(Run.Pose.Arms[1].Target, 1.0);
		if (!Near(Pelvis, Run.Out.Pelvis, 0.1)) { ++Restless; }
		EXPECT(Run.FootSlip < 1e-9);
		EXPECT(Run.LegOver < 1.0);
		EXPECT(Run.PelvisJump < 15.0);
	}
	EXPECT(Missed == 0);
	EXPECT(Restless == 0);
}

static void TestBodyFollowsRoot()
{
	// If the game moves the character to Out.Anchor, the walked pose must not change.
	BodyRun Run;
	Run.Pull({ 250.0, 18.0, 130.0 }, 5.0);
	const BodyResult Before = Run.Out;
	const Vec3 Move = Before.Anchor - Run.Pose.Root;
	const Quat Turn = Before.Turn;
	auto Carry = [&](Vec3& P) { P = Before.Anchor + Rotate(Turn, P - (Before.Anchor - Move)); };
	BodyPose& P = Run.Pose;
	Carry(P.Pelvis);
	for (int I = 0; I < P.SpineCount; ++I) { Carry(P.Spine[I]); }
	for (int S = 0; S < 2; ++S) { Carry(P.Arms[S].Shoulder); Carry(P.Legs[S].Hip); Carry(P.Legs[S].Foot); }
	P.Root = Before.Anchor;
	P.RootYaw = Before.Yaw;
	Run.Frame();
	EXPECT(Near(Run.Out.Pelvis, Before.Pelvis, 0.05));
	EXPECT(Near(Run.Out.Shoulder[1], Before.Shoulder[1], 0.05));
	EXPECT(Near(Run.Out.Foot[0], Before.Foot[0], 1e-6));
	EXPECT(AngleOf(Run.Out.Turn) < 1e-3);
}

static void TestBodyFixedFeet()
{
	// With steps off the legs stretch to their limit and the feet never move.
	BodyRun Run;
	Run.Settings.bAllowSteps = false;
	Run.Pull({ 400.0, 100.0, 120.0 }, 4.0);
	EXPECT(Run.Steps == 0);
	EXPECT(Near(Run.Out.Foot[0], Run.Pose.Legs[0].Foot, Run.Out.HeelLift[0] + 1e-9)); // only the heel may rise
	EXPECT(Run.LegOver < 0.5);
	EXPECT(FlatLength(Run.Out.Pelvis) > 20.0);
	EXPECT(Run.Gap() > 50.0);
}

static void TestBodyReturnsHome()
{
	BodyRun Run;
	Run.Pull({ -150.0, 200.0, 130.0 }, 5.0);
	EXPECT(FlatLength(Run.Out.Anchor) > 100.0);
	Run.Pose.Arms[1].Weight = 0.0;
	for (int F = 0; F < 480; ++F) { Run.Frame(); }
	EXPECT(FlatLength(Run.Out.Anchor) < 5.0);
	EXPECT(AngleOf(Run.Out.Turn) < ToRadians(8.0));
	EXPECT(Run.FootSlip < 1e-9);
	EXPECT(Run.Out.Stage != BodyStage::Step);
}

static void TestMeleeLands()
{
	// Fast settings, target ahead at chest height. The fist must be there on time.
	for (const double Distance : { 70.0, 90.0, 110.0, 130.0, 150.0 })
	{
		double Miss[2] = {};
		for (int Pass = 0; Pass < 2; ++Pass) // without and with a warning of the strike
		{
			BodyRun Run;
			Run.Settings.BodySpring.Strength = 3.5;
			Run.Settings.TorsoSpring.Strength = 7.0;
			Run.Settings.StepTime = 0.26;
			Run.Settings.MinStepTime = 0.14;
			PresetKey Preset[kMaxPresetKeys];
			int Hit = 0;
			const int Count = MakeMelee(Preset, MeleeStyle::Jab, 1.0, 60.0, 0.3, 0.11, 0.5, Hit);
			const Vec3 Strike{ Distance, 5.0, 142.0 };
			ActionKey Keys[kMaxPresetKeys];
			for (int I = 0; I < Count; ++I)
			{
				Keys[I].Time = Preset[I].Time;
				Keys[I].Arrive = Preset[I].Arrive;
				Keys[I].Position = I == Hit ? Strike : I == Hit - 1 ? Vec3{ 12.0, 16.0, 150.0 } : Vec3{ 24.0, 11.0, 146.0 };
			}
			BodyArm& Arm = Run.Pose.Arms[1];
			Arm.Weight = 1.0;
			Arm.Ahead = Strike;
			for (double T = 0.0; T <= Keys[Hit].Time; T += 1.0 / 120.0)
			{
				Arm.Target = EvaluateAction(Keys, Count, T).Position;
				Arm.AheadWeight = Pass;
				Arm.bStriking = Pass == 1 && T >= Keys[Hit - 1].Time;
				Run.Frame(1.0 / 120.0);
			}
			Arm.Target = Strike;
			Miss[Pass] = std::fmax(0.0, Run.Gap());
		}
		std::printf("jab at %.0f cm: misses by %.1f cm, with warning %.1f cm\n", Distance, Miss[0], Miss[1]);
		if (Distance <= 130.0) { EXPECT(Miss[1] < 1.0); }
		EXPECT(Miss[1] <= Miss[0]);
	}
}
