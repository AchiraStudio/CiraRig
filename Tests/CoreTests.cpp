// Standalone tests for the engine-independent solvers. Run with Tests/RunTests.ps1.
#include <cstdio>
#include <random>

#include "CiraCore/CiraAction.h"
#include "CiraCore/CiraAim.h"
#include "CiraCore/CiraBody.h"
#include "CiraCore/CiraLimb.h"
#include "CiraCore/CiraView.h"

using namespace cira;

static int GFailures = 0;
static int GChecks = 0;

#define EXPECT(Condition) \
	do { ++GChecks; if (!(Condition)) { ++GFailures; std::printf("FAIL line %d: %s\n", __LINE__, #Condition); } } while (0)

static std::mt19937 GRandom(1234);

static double Random(double Low, double High)
{
	return std::uniform_real_distribution<double>(Low, High)(GRandom);
}

static Vec3 RandomVec(double Size) { return { Random(-Size, Size), Random(-Size, Size), Random(-Size, Size) }; }
static Quat RandomQuat() { return FromAxisAngle(RandomVec(1.0), Random(-kPi, kPi)); }
static bool Near(const Vec3& A, const Vec3& B, double Tolerance) { return Length(A - B) <= Tolerance; }

static void TestAimRotationIsExact()
{
	double Worst = 0.0;
	for (int Trial = 0; Trial < 5000; ++Trial)
	{
		const Vec3 Pivot = RandomVec(50.0);
		const Vec3 Origin = Pivot + RandomVec(30.0);
		const Vec3 Direction = Normalized(RandomVec(1.0));
		const Vec3 Target = Pivot + Normalized(RandomVec(1.0)) * Random(100.0, 3000.0);

		const Quat Delta = SolveAimRotation(Pivot, Origin, Direction, Target);
		AimSource Aim;
		Aim.Position = Pivot + Rotate(Delta, Origin - Pivot);
		Aim.LocalAxis = Rotate(Delta, Direction);
		const double Error = AimError(Aim, Target);
		if (Error > Worst) { Worst = Error; }
	}
	EXPECT(Worst < 1e-6);
}

// A simple upright character: pelvis, three spine bones, neck, head. X is forward.
static void BuildChain(ChainBone (&Bones)[6], AimSource& Aim, double Upright)
{
	const double Heights[6] = { 95.0, 105.0, 118.0, 132.0, 150.0, 160.0 };
	for (int Index = 0; Index < 6; ++Index)
	{
		Bones[Index] = ChainBone{};
		Bones[Index].Position = { 0.0, 0.0, Heights[Index] };
		Bones[Index].Rotation = RandomQuat(); // bone axes are arbitrary in real rigs
		Bones[Index].Fraction = Index == 5 ? 1.0 : 0.25;
		Bones[Index].UprightWeight = Upright;
	}
	Aim = AimSource{};
	Aim.Position = { 8.0, 0.0, 168.0 };
	Aim.Rotation = RandomQuat();
	Aim.LocalAxis = Rotate(Inverse(Aim.Rotation), { 1.0, 0.0, 0.0 });
}

static void TestChainHitsTarget()
{
	for (int Trial = 0; Trial < 2000; ++Trial)
	{
		ChainBone Bones[6];
		AimSource Aim;
		BuildChain(Bones, Aim, Trial % 2 == 0 ? 0.0 : 1.0);
		const Vec3 Target{ Random(150.0, 1000.0), Random(-1000.0, 1000.0), Random(-200.0, 500.0) };

		ChainBone Input[6];
		for (int Index = 0; Index < 6; ++Index) { Input[Index] = Bones[Index]; }
		const AimSource InputAim = Aim;

		Quat Deltas[6];
		SolveAimChain(Bones, 6, Aim, Target, { 0.0, 0.0, 1.0 }, ToRadians(20.0), Deltas);
		EXPECT(AimError(Aim, Target) < 1e-6);

		// Replaying the local deltas on the input pose must give the same result.
		// This is what the Control Rig node does.
		AimSource Replay = InputAim;
		for (int Index = 0; Index < 6; ++Index)
		{
			const Quat World = Input[Index].Rotation * Deltas[Index] * Inverse(Input[Index].Rotation);
			const Vec3 Pivot = Input[Index].Position;
			for (int Child = Index; Child < 6; ++Child)
			{
				Input[Child].Position = Pivot + Rotate(World, Input[Child].Position - Pivot);
				Input[Child].Rotation = Normalized(World * Input[Child].Rotation);
			}
			Replay.Position = Pivot + Rotate(World, Replay.Position - Pivot);
			Replay.Rotation = Normalized(World * Replay.Rotation);
		}
		EXPECT(Near(Replay.Position, Aim.Position, 1e-6));
		EXPECT(Near(AimDirection(Replay), AimDirection(Aim), 1e-6));
	}
}

static void TestChainRespectsLimits()
{
	ChainBone Bones[6];
	AimSource Aim;
	BuildChain(Bones, Aim, 0.0);
	for (ChainBone& Bone : Bones) { Bone.MaxAngle = ToRadians(5.0); }
	Quat Deltas[6];
	const Vec3 Target{ 0.0, 500.0, 160.0 }; // 90 degrees to the side
	SolveAimChain(Bones, 6, Aim, Target, { 0.0, 0.0, 1.0 }, 0.0, Deltas);
	for (const Quat& Delta : Deltas) { EXPECT(AngleOf(Delta) <= ToRadians(5.0) + 1e-9); }
	EXPECT(AimError(Aim, Target) > ToRadians(30.0));
}

static double Tilt(const AimSource& Aim, const Vec3& LocalUp)
{
	const Vec3 Forward = AimDirection(Aim);
	const Vec3 Level = Normalized(Reject({ 0.0, 0.0, 1.0 }, Forward));
	return std::fabs(SignedAngle(Level, Normalized(Reject(Rotate(Aim.Rotation, LocalUp), Forward)), Forward));
}

static void TestUprightReducesTilt()
{
	const Vec3 Target{ 200.0, 500.0, 450.0 }; // off to the side and up
	double Result[2] = {};
	for (int Pass = 0; Pass < 2; ++Pass)
	{
		ChainBone Bones[6];
		AimSource Aim;
		BuildChain(Bones, Aim, Pass == 0 ? 0.0 : 1.0);
		const Vec3 LocalUp = Rotate(Inverse(Aim.Rotation), { 0.0, 0.0, 1.0 });
		Quat Deltas[6];
		SolveAimChain(Bones, 6, Aim, Target, { 0.0, 0.0, 1.0 }, ToRadians(20.0), Deltas);
		Result[Pass] = Tilt(Aim, LocalUp);
		EXPECT(AimError(Aim, Target) < 1e-6);
	}
	std::printf("head tilt without upright: %.2f deg, with: %.3f deg\n", ToDegrees(Result[0]), ToDegrees(Result[1]));
	EXPECT(Result[0] > ToRadians(5.0));
	EXPECT(Result[1] < ToRadians(0.5));
}

static void TestTargetClamp()
{
	const Vec3 Origin{ 0.0, 0.0, 150.0 };
	const Quat Frame = FromAxisAngle({ 0.0, 0.0, 1.0 }, ToRadians(90.0)); // forward is +Y
	int Side = 0;
	auto At = [&](double YawDeg)
	{
		return Origin + Rotate(Frame, { std::cos(ToRadians(YawDeg)) * 500.0, std::sin(ToRadians(YawDeg)) * 500.0, 0.0 });
	};
	auto Run = [&](double YawDeg)
	{
		return ClampAimTarget(Origin, Frame, At(YawDeg), -110.0, 110.0, -60.0, 60.0, 150.0, Side);
	};

	EXPECT(Near(Run(40.0), At(40.0), 1e-6));   // inside the range: unchanged
	EXPECT(Near(Run(140.0), At(110.0), 1e-6)); // clamped to the right limit
	EXPECT(Near(Run(179.0), At(110.0), 1e-6));
	EXPECT(Near(Run(-179.0), At(110.0), 1e-6)); // crossing behind keeps the side
	EXPECT(Near(Run(-100.0), At(-100.0), 1e-6)); // coming back round switches side
	EXPECT(Near(Run(179.0), At(-110.0), 1e-6));

	const Vec3 High = ClampAimTarget(Origin, Frame, Origin + Vec3{ 0.0, 1.0, 100.0 }, -110.0, 110.0, -60.0, 60.0, 150.0, Side);
	EXPECT(std::fabs(ToDegrees(std::asin((High.z - Origin.z) / Length(High - Origin))) - 60.0) < 1e-6);
}

static void TestLimb()
{
	for (int Trial = 0; Trial < 5000; ++Trial)
	{
		const Vec3 Root = RandomVec(20.0);
		const Vec3 Mid = Root + Normalized(RandomVec(1.0)) * 42.0;
		const Vec3 End = Mid + Normalized(RandomVec(1.0)) * 40.0;
		const Vec3 Goal = Root + Normalized(RandomVec(1.0)) * Random(5.0, 120.0);

		const LimbSolve Solve = SolveLimb(Root, Mid, End, Goal, Mid);
		const Vec3 NewMid = Root + Rotate(Solve.UpperDelta, Mid - Root);
		const Vec3 NewEnd = NewMid + Rotate(Solve.LowerDelta * Solve.UpperDelta, End - Mid);

		EXPECT(std::fabs(Length(NewMid - Root) - 42.0) < 1e-6);
		EXPECT(std::fabs(Length(NewEnd - NewMid) - 40.0) < 1e-6);

		const double Wanted = ClampValue(Length(Goal - Root), 2.0, 82.0);
		EXPECT(Near(NewEnd, Root + Normalized(Goal - Root) * Wanted, 1e-5));
	}

	// An unmoved goal must leave the limb exactly as it was.
	const Vec3 Hip{ 0.0, 10.0, 95.0 }, Knee{ 6.0, 10.0, 52.0 }, Foot{ 0.0, 10.0, 8.0 };
	const LimbSolve Same = SolveLimb(Hip, Knee, Foot, Foot, Knee);
	EXPECT(AngleOf(Same.UpperDelta) < 1e-6);
	EXPECT(AngleOf(Same.LowerDelta) < 1e-6);
}

static void TestSmoothing()
{
	EXPECT(SmoothingAlpha(0.0, 0.016) == 1.0);
	EXPECT(SmoothingAlpha(0.1, 0.0) == 0.0);
	EXPECT(std::fabs(SmoothingAlpha(0.1, 0.1) - 0.5) < 1e-12);

	// One second of smoothing must land in the same place at 30 and 120 fps.
	const Quat Goal = FromAxisAngle({ 0.0, 0.0, 1.0 }, ToRadians(90.0));
	Quat Slow, Fast;
	for (int Frame = 0; Frame < 30; ++Frame) { Slow = Slerp(Slow, Goal, SmoothingAlpha(0.25, 1.0 / 30.0)); }
	for (int Frame = 0; Frame < 120; ++Frame) { Fast = Slerp(Fast, Goal, SmoothingAlpha(0.25, 1.0 / 120.0)); }
	EXPECT(AngleOf(Inverse(Slow) * Fast) < 1e-6);
}

#include "ViewTests.h"
#include "MotionTests.h"
#include "BodyTests.h"
#include "ActionTests.h"

int main()
{
	TestViewDirections();
	TestViewMatchesCamera();
	TestCameraEffects();
	TestViewAngles();
	TestRotationLimits();
	TestSprings();
	TestEyes();
	TestToggle();
	TestLimbOptions();
	TestAimRotationIsExact();
	TestChainHitsTarget();
	TestChainRespectsLimits();
	TestUprightReducesTilt();
	TestTargetClamp();
	TestLimb();
	TestSmoothing();
	TestBodyIsSmooth();
	TestBodyStages();
	TestBodyWalks();
	TestBodyEverywhere();
	TestBodyFollowsRoot();
	TestBodyFixedFeet();
	TestBodyReturnsHome();
	TestActionPath();
	TestMeleeLands();
	TestActionPresets();
	std::printf("%d checks, %d failed\n", GChecks, GFailures);
	return GFailures == 0 ? 0 : 1;
}
