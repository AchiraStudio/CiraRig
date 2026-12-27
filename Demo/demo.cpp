// Browser demo: a stick character driven by the plugin's own solver headers.
#include "CiraCore/CiraAction.h"
#include "CiraCore/CiraBody.h"
#include "CiraCore/CiraLimb.h"

using namespace cira;

#define EXPORT(Name) __attribute__((export_name(#Name)))

// Clang may turn struct copies into these calls.
extern "C" void* memcpy(void* To, const void* From, unsigned long Size)
{
	for (unsigned long I = 0; I < Size; ++I) { static_cast<volatile char*>(To)[I] = static_cast<const char*>(From)[I]; }
	return To;
}
extern "C" void* memset(void* To, int Value, unsigned long Size)
{
	for (unsigned long I = 0; I < Size; ++I) { static_cast<volatile char*>(To)[I] = static_cast<char>(Value); }
	return To;
}

namespace
{
	enum Mode { Drag, Reload, Melee };
	Mode GMode = Drag;
	BodyState GState;
	BodySettings GSettings;
	BodyResult GOut;
	Vec3 GTarget[2];          // 0 right, 1 left
	double GWeight[2] = {};
	Vec3 GStrike{ 75.0, 0.0, 145.0 };
	double GClock = -1.0;     // action time, negative when idle
	double GSpan = 0.0;
	MeleeStyle GStyle = MeleeStyle::Jab;
	double GPoints[40][3];
	double GInfo[8];

	const Vec3 kPelvis{ 0.0, 0.0, 95.0 };
	const Vec3 kSpine[5] = { { 0, 0, 100 }, { 0, 0, 108 }, { 0, 0, 117 }, { 0, 0, 127 }, { 0, 0, 137 } };
	const Vec3 kNeck{ 0.0, 0.0, 152.0 }, kHead{ 3.0, 0.0, 166.0 };
	const Vec3 kWell{ 38.0, 6.0, 126.0 }, kPouch{ 6.0, -17.0, 98.0 }, kBolt{ 32.0, 5.0, 137.0 };

	double Side(int Arm) { return Arm == 0 ? 1.0 : -1.0; }
	Vec3 Shoulder(int Arm) { return { 0.0, 18.0 * Side(Arm), 145.0 }; }
	Vec3 RestHand(int Arm)
	{
		if (GMode == Reload) { return Arm == 0 ? Vec3{ 27.0, 8.0, 127.0 } : Vec3{ 48.0, 2.0, 133.0 }; }
		if (GMode == Melee) { return { Arm == 0 ? 24.0 : 32.0, 11.0 * Side(Arm), 146.0 }; }
		return { 8.0, 26.0 * Side(Arm), 95.0 };
	}

	void Put(int Index, const Vec3& P) { GPoints[Index][0] = P.x; GPoints[Index][1] = P.y; GPoints[Index][2] = P.z; }

	// Bends an arm or leg and stores its middle and end.
	void Limb(int Index, const Vec3& Root, const Vec3& Goal, const Vec3& Pole, double Upper, double Lower)
	{
		const Vec3 Mid = Root + Normalized(Pole - Root) * Upper;
		const Vec3 End = Mid + Normalized(Goal - Mid) * Lower;
		const LimbSolve S = SolveLimb(Root, Mid, End, Goal, Pole);
		const Vec3 NewMid = Root + Rotate(S.UpperDelta, Mid - Root);
		Put(Index, Root);
		Put(Index + 1, NewMid);
		Put(Index + 2, NewMid + Rotate(S.LowerDelta * S.UpperDelta, End - Mid));
	}

	Vec3 Placed(const Vec3& P) { return GOut.Anchor + Rotate(GOut.Turn, P); }
	Vec3 OnChest(const Vec3& P) { return GOut.Spine[4] + Rotate(GOut.SpineTurn[4] * GOut.Turn, P - kSpine[4]); }
}

extern "C"
{
	EXPORT(points) double* Points() { return &GPoints[0][0]; }
	EXPORT(info) double* Info() { return GInfo; }

	EXPORT(reset) void Reset(int NewMode)
	{
		GMode = static_cast<Mode>(NewMode);
		ResetBody(GState);
		GOut = BodyResult{};
		GClock = -1.0;
		GWeight[0] = GWeight[1] = 0.0;
		GSettings.bReturnHome = GMode != Drag;
	}
	EXPORT(allowSteps) void AllowSteps(int On) { GSettings.bAllowSteps = On != 0; }
	EXPORT(target) void Target(int Arm, double X, double Y, double Z, double Weight)
	{
		GTarget[Arm] = { X, Y, Z };
		GWeight[Arm] = Weight;
	}
	EXPORT(strikeAt) void StrikeAt(double X, double Y, double Z) { GStrike = { X, Y, Z }; }
	EXPORT(play) void Play(int Style) { GStyle = static_cast<MeleeStyle>(Style); GClock = 0.0; }

	EXPORT(step) void Step(double Dt)
	{
		BodyPose Pose;
		Pose.Pelvis = kPelvis;
		Pose.SpineCount = 5;
		for (int I = 0; I < 5; ++I) { Pose.Spine[I] = kSpine[I]; Pose.SpineShare[I] = 1.0; }
		Pose.ArmCount = Pose.LegCount = 2;

		// Reload and melee drive the targets from a key path.
		bool bHolding = false;
		int Key = -1;
		bool bAhead = false;
		bool bStriking = false;
		if (GMode != Drag)
		{
			GWeight[0] = GWeight[1] = 0.0;
			const int Arm = GMode == Reload ? 1 : 0;
			if (GClock >= 0.0)
			{
				PresetKey Preset[kMaxPresetKeys];
				int Hit = 0;
				const int Count = GMode == Reload ? MakeReload(Preset, 2.4, true)
					: MakeMelee(Preset, GStyle, 1.0, 60.0, 0.3, 0.11, 0.5, Hit);
				ActionKey Keys[kMaxPresetKeys];
				for (int I = 0; I < Count; ++I)
				{
					const PresetKey& P = Preset[I];
					Keys[I].Time = P.Time;
					Keys[I].Arrive = P.Arrive;
					Keys[I].Arc = Rotate(GOut.Turn, P.Arc);
					switch (P.Space)
					{
					case KeySpace::Animation: Keys[I].Position = GMode == Reload ? Placed(RestHand(Arm)) : OnChest(RestHand(Arm)); break;
					case KeySpace::Magazine: Keys[I].Position = Placed(kWell + Vec3{ 0, 0, -9 }); break;
					case KeySpace::MagazineOut: Keys[I].Position = Placed(kWell + Vec3{ -3, 0, -24 }); break;
					case KeySpace::Pouch: Keys[I].Position = Placed(kPouch); break;
					case KeySpace::Bolt: Keys[I].Position = Placed(kBolt + P.Offset); break;
					case KeySpace::Body: Keys[I].Position = Placed(Vec3{ 0, 0, 140 } + P.Offset); break;
					case KeySpace::Target: Keys[I].Position = GStrike; break;
					}
				}
				const ActionPose At = EvaluateAction(Keys, Count, GClock);
				GTarget[Arm] = At.Position;
				GWeight[Arm] = 1.0;
				Key = At.Key;
				bAhead = GMode == Melee && At.Key < Hit;
				bStriking = bAhead && At.Key == Hit - 1;
				bHolding = At.Key >= 0 && Preset[At.Key].bHold;
				GSpan = Keys[Count - 1].Time;
				GClock += Dt;
				if (At.bFinished) { GClock = -1.0; GWeight[Arm] = 0.0; }
			}
		}

		if (GMode == Reload)
		{
			// The weapon hand is locked, so the weapon stays put while the body moves.
			GTarget[0] = Placed(RestHand(0));
			GWeight[0] = 1.0;
			if (GClock < 0.0) { GTarget[1] = Placed(RestHand(1)); GWeight[1] = 1.0; }
		}

		for (int A = 0; A < 2; ++A)
		{
			Pose.Arms[A].Shoulder = Shoulder(A);
			Pose.Arms[A].Length = 58.0;
			Pose.Arms[A].Target = GTarget[A];
			Pose.Arms[A].Weight = GWeight[A];
			Pose.Arms[A].Ahead = GStrike;
			Pose.Arms[A].AheadWeight = bAhead && A == 0 ? 1.0 : 0.0;
			Pose.Arms[A].bStriking = bStriking && A == 0;
			Pose.Legs[A].Hip = { 0.0, 10.0 * Side(A), 92.0 };
			Pose.Legs[A].Foot = { GMode == Drag ? 0.0 : -12.0 * Side(A), 13.0 * Side(A), 9.0 };
			Pose.Legs[A].Length = 87.0;
		}
		BodySettings Settings = GSettings;
		if (GMode == Melee) { Settings.BodySpring.Strength = 3.5; Settings.TorsoSpring.Strength = 7.0; Settings.MinStepTime = 0.14; Settings.StepTime = 0.26; }
		if (GMode == Reload) { Settings.bAllowSteps = false; Settings.MaxTwist = 12.0; Settings.MaxLean = 10.0; Settings.MaxCrouch = 6.0; }
		GOut = StepBody(Pose, Settings, GState, Dt, FlatGround{});

		Put(0, GOut.Pelvis);
		for (int I = 0; I < 5; ++I) { Put(1 + I, GOut.Spine[I]); }
		Put(6, OnChest(kNeck));
		Put(7, OnChest(kHead));
		for (int A = 0; A < 2; ++A)
		{
			const Vec3 Hang = RestHand(A) - Shoulder(A);
			const Vec3 Rest = OnChest(Shoulder(A) + Rotate(FromAxisAngle(GOut.Right, -GOut.ArmSwing[A]), Hang));
			const Vec3 Hand = Rest + (GTarget[A] - Rest) * GWeight[A];
			const Vec3 Back = Rotate(GOut.SpineTurn[4] * GOut.Turn, { -14.0, 14.0 * Side(A), -26.0 });
			Limb(8 + 3 * A, GOut.Shoulder[A], Hand, GOut.Shoulder[A] + Back, 30.0, 28.0);
			const Vec3 Hip = GOut.Pelvis + Rotate(GOut.Turn, Pose.Legs[A].Hip - kPelvis);
			const Vec3 Ahead = Rotate(GOut.Turn, { 30.0, 3.0 * Side(A), -30.0 });
			Limb(14 + 4 * A, Hip, GOut.Foot[A], Hip + Ahead, 44.0, 43.0);
			Put(17 + 4 * A, GOut.Foot[A] + Rotate(GOut.FootTurn[A], { 17.0, 2.0 * Side(A), -6.0 }));
		}
		// Weapon: stock, muzzle, well, magazine top and bottom.
		Put(22, Placed({ 8.0, 9.0, 136.0 }));
		Put(23, Placed({ 66.0, 4.0, 134.0 }));
		Put(24, Placed(kWell + Vec3{ 0, 0, 8 }));
		Put(25, Placed(kWell));
		const Vec3 Grip = bHolding ? GTarget[1] + Vec3{ 0, 0, 9 } : Placed(kWell);
		Put(26, Grip);
		Put(27, Grip + Rotate(GOut.Turn, { -3.0, 0.0, -17.0 }));
		Put(28, GStrike);
		Put(29, GOut.Anchor);
		Put(30, Placed(kPouch));

		GInfo[0] = static_cast<double>(static_cast<int>(GOut.Stage));
		GInfo[1] = GClock >= 0.0 && GSpan > 0.0 ? GClock / GSpan : -1.0;
		GInfo[2] = Key;
		GInfo[3] = GOut.FootLift[0];
		GInfo[4] = GOut.FootLift[1];
	}
}
