// Tests for CiraCore/CiraAction.h. Included by CoreTests.cpp.
#pragma once

static void TestActionPath()
{
	ActionKey Keys[4];
	const Vec3 Points[4] = { { 0, 0, 0 }, { 10, 0, 0 }, { 20, 10, 0 }, { 20, 10, 5 } };
	for (int I = 0; I < 4; ++I) { Keys[I].Time = 0.2 * I; Keys[I].Position = Points[I]; Keys[I].Rotation = RandomQuat(); }
	Keys[1].Arrive = KeyArrive::Flow;
	Keys[2].Arrive = KeyArrive::Strike;
	Keys[2].Arc = { 0.0, 0.0, 3.0 };

	for (int I = 0; I < 4; ++I)
	{
		const ActionPose P = EvaluateAction(Keys, 4, Keys[I].Time);
		EXPECT(Near(P.Position, Points[I], 1e-9));
		EXPECT(AngleOf(Inverse(P.Rotation) * Keys[I].Rotation) < 1e-6);
	}
	auto Speed = [&](double Time)
	{
		return Length(EvaluateAction(Keys, 4, Time + 1e-5).Position - EvaluateAction(Keys, 4, Time).Position) / 1e-5;
	};
	EXPECT(Speed(0.0) < 0.1);
	EXPECT(std::fabs(Speed(0.2 - 1.1e-5) - Speed(0.2)) < 0.5); // flows through
	EXPECT(Speed(0.2) > 20.0);
	EXPECT(Speed(0.4 - 1.1e-5) > 100.0); // hits hard
	EXPECT(EvaluateAction(Keys, 4, -1.0).Key == -1);
	EXPECT(EvaluateAction(Keys, 4, 0.5).Key == 2);
	EXPECT(EvaluateAction(Keys, 4, 9.0).bFinished);
	EXPECT(EvaluateAction(Keys, 0, 0.0).bFinished);
}

static void TestActionPresets()
{
	PresetKey Keys[kMaxPresetKeys];
	for (const bool bBolt : { false, true })
	{
		const int Count = MakeReload(Keys, 2.0, bBolt);
		EXPECT(Count == (bBolt ? 9 : 7));
		EXPECT(Keys[0].Space == KeySpace::Animation && Keys[Count - 1].Space == KeySpace::Animation);
		EXPECT(std::fabs(Keys[Count - 1].Time - 2.0) < 1e-9);
		for (int I = 1; I < Count; ++I) { EXPECT(Keys[I].Time > Keys[I - 1].Time); }
	}
	for (const MeleeStyle Style : { MeleeStyle::Jab, MeleeStyle::Hook, MeleeStyle::Overhead, MeleeStyle::Thrust })
	{
		int Hit = -1;
		const int Count = MakeMelee(Keys, Style, -1.0, 60.0, 0.2, 0.1, 0.4, Hit);
		EXPECT(Hit > 0 && Hit < Count && Keys[Hit].Space == KeySpace::Target && Keys[Hit].Arrive == KeyArrive::Strike);
		EXPECT(std::fabs(Keys[Hit].Time - 0.3) < 1e-9);
		EXPECT(std::fabs(Keys[Count - 1].Time - 0.7) < 1e-9);
	}
}
