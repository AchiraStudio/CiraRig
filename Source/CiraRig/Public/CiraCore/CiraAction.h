// Hand paths for reloads, melee and other actions. No engine dependency.
// A path is a list of timed keys. Each key is a place relative to something that may
// itself be moving (a magazine, a pouch, the chest, a hit target).
#pragma once

#include "CiraMath.h"

namespace cira
{
	enum class KeyArrive
	{
		Settle, // comes to rest at the key
		Flow,   // passes through without stopping
		Strike  // arrives at high speed
	};

	// A key already resolved to where it is this frame.
	struct ActionKey
	{
		double Time = 0.0;
		Vec3 Position;
		Quat Rotation;
		KeyArrive Arrive = KeyArrive::Settle;
		Vec3 Arc; // bows the way to this key outwards by this much
	};

	struct ActionPose
	{
		Vec3 Position;
		Quat Rotation;
		int Key = -1;       // last key passed, -1 before the first
		double Alpha = 0.0; // progress to the next key
		bool bFinished = false;
	};

	inline double Hermite(double T, double A, double SlopeA, double B, double SlopeB)
	{
		const double T2 = T * T;
		const double T3 = T2 * T;
		return A * (2.0 * T3 - 3.0 * T2 + 1.0) + SlopeA * (T3 - 2.0 * T2 + T)
			+ B * (3.0 * T2 - 2.0 * T3) + SlopeB * (T3 - T2);
	}

	// Speed through a key, per second. First and last keys are always at rest.
	inline Vec3 KeyVelocity(const ActionKey* Keys, int Count, int Index)
	{
		if (Index <= 0 || Index >= Count - 1 || Keys[Index].Arrive != KeyArrive::Flow) { return Vec3{}; }
		const double Span = Keys[Index + 1].Time - Keys[Index - 1].Time;
		return Span > kTiny ? (Keys[Index + 1].Position - Keys[Index - 1].Position) * (1.0 / Span) : Vec3{};
	}

	// Keys must be ordered by time.
	inline ActionPose EvaluateAction(const ActionKey* Keys, int Count, double Time)
	{
		ActionPose Out;
		if (Count <= 0) { Out.bFinished = true; return Out; }
		if (Time < Keys[0].Time || Count == 1)
		{
			Out.Position = Keys[0].Position;
			Out.Rotation = Keys[0].Rotation;
			Out.Key = Time < Keys[0].Time ? -1 : 0;
			Out.bFinished = Count == 1 && Time >= Keys[0].Time;
			return Out;
		}
		if (Time >= Keys[Count - 1].Time)
		{
			Out.Position = Keys[Count - 1].Position;
			Out.Rotation = Keys[Count - 1].Rotation;
			Out.Key = Count - 1;
			Out.bFinished = true;
			return Out;
		}

		int From = 0;
		while (From + 2 < Count && Time >= Keys[From + 1].Time) { ++From; }
		const ActionKey& A = Keys[From];
		const ActionKey& B = Keys[From + 1];
		const double Span = B.Time - A.Time;
		const double T = Span > kTiny ? ClampValue((Time - A.Time) / Span, 0.0, 1.0) : 1.0;

		const Vec3 Leave = KeyVelocity(Keys, Count, From) * Span;
		const Vec3 Arrive = B.Arrive == KeyArrive::Strike ? (B.Position - A.Position) * 2.0
			: KeyVelocity(Keys, Count, From + 1) * Span;
		const double Bow = 4.0 * T * (1.0 - T);
		Out.Position = Vec3{
			Hermite(T, A.Position.x, Leave.x, B.Position.x, Arrive.x),
			Hermite(T, A.Position.y, Leave.y, B.Position.y, Arrive.y),
			Hermite(T, A.Position.z, Leave.z, B.Position.z, Arrive.z) } + B.Arc * (Bow * Bow);

		const double LeaveTurn = From > 0 && A.Arrive == KeyArrive::Flow ? 1.0 : 0.0;
		const double ArriveTurn = B.Arrive == KeyArrive::Strike ? 2.0
			: B.Arrive == KeyArrive::Flow && From + 2 < Count ? 1.0 : 0.0;
		Out.Rotation = Slerp(A.Rotation, B.Rotation, Hermite(T, 0.0, LeaveTurn, 1.0, ArriveTurn));
		Out.Key = From;
		Out.Alpha = T;
		return Out;
	}

	// ------------------------------------------------------------------- presets

	enum class KeySpace { Animation, Magazine, MagazineOut, Pouch, Bolt, Body, Target };

	struct PresetKey
	{
		double Time = 0.0;
		KeySpace Space = KeySpace::Animation;
		Vec3 Offset;       // X forward, Y right, Z up
		KeyArrive Arrive = KeyArrive::Settle;
		Vec3 Arc;
		bool bHold = false; // the item is in the hand from here to the next key
	};

	constexpr int kMaxPresetKeys = 10;

	// Hand leaves the weapon, swaps the magazine, optionally works the bolt and returns.
	// Times are fractions of the whole, scaled by Duration.
	inline int MakeReload(PresetKey (&Out)[kMaxPresetKeys], double Duration, bool bWorkBolt)
	{
		const double Scale = Duration * (bWorkBolt ? 1.0 : 1.0 / 0.78);
		int Count = 0;
		auto Add = [&](double Time, KeySpace Space, Vec3 Offset, KeyArrive Arrive, Vec3 Arc, bool bHold)
		{
			Out[Count++] = { Time * Scale, Space, Offset, Arrive, Arc, bHold };
		};
		Add(0.00, KeySpace::Animation, {}, KeyArrive::Settle, {}, false);
		Add(0.12, KeySpace::Magazine, {}, KeyArrive::Settle, { 0.0, 0.0, -4.0 }, true);
		Add(0.22, KeySpace::MagazineOut, {}, KeyArrive::Flow, {}, true);
		Add(0.36, KeySpace::Pouch, {}, KeyArrive::Settle, {}, true);
		Add(0.54, KeySpace::MagazineOut, {}, KeyArrive::Settle, { 6.0, 0.0, 0.0 }, true);
		Add(0.62, KeySpace::Magazine, {}, KeyArrive::Strike, {}, false);
		if (bWorkBolt)
		{
			Add(0.76, KeySpace::Bolt, {}, KeyArrive::Settle, { 0.0, 0.0, 5.0 }, false);
			Add(0.82, KeySpace::Bolt, { -7.0, 0.0, 0.0 }, KeyArrive::Strike, {}, false);
			Add(1.00, KeySpace::Animation, {}, KeyArrive::Settle, {}, false);
		}
		else { Add(0.78, KeySpace::Animation, {}, KeyArrive::Settle, {}, false); }
		return Count;
	}

	enum class MeleeStyle { Jab, Hook, Overhead, Thrust };

	// Offsets are from the chest for a reach of Range. Side is +1 for the right hand and
	// -1 for the left. The strike key uses the hit target.
	inline int MakeMelee(PresetKey (&Out)[kMaxPresetKeys], MeleeStyle Style, double Side, double Range,
		double WindUp, double Strike, double Recover, int& OutStrikeKey)
	{
		const double Size = Range / 60.0;
		int Count = 0;
		double Time = 0.0;
		auto Add = [&](double Step, KeySpace Space, Vec3 Offset, KeyArrive Arrive, Vec3 Arc = {})
		{
			Time += Step;
			Out[Count++] = { Time, Space, Vec3{ Offset.x, Offset.y * Side, Offset.z } * Size, Arrive,
				Vec3{ Arc.x, Arc.y * Side, Arc.z } * Size, false };
		};
		Add(0.0, KeySpace::Animation, {}, KeyArrive::Settle);
		Vec3 Follow{ 52.0, 0.0, 6.0 };
		switch (Style)
		{
		case MeleeStyle::Jab:
			Add(WindUp, KeySpace::Body, { 12.0, 16.0, 10.0 }, KeyArrive::Settle);
			Add(Strike, KeySpace::Target, { 60.0, 0.0, 8.0 }, KeyArrive::Strike);
			break;
		case MeleeStyle::Hook:
			Add(WindUp, KeySpace::Body, { -8.0, 42.0, 2.0 }, KeyArrive::Settle);
			Add(Strike, KeySpace::Target, { 45.0, -4.0, 8.0 }, KeyArrive::Strike, { 0.0, 22.0, 0.0 });
			Follow = { 30.0, -28.0, 4.0 };
			break;
		case MeleeStyle::Overhead:
			Add(WindUp, KeySpace::Body, { -6.0, 20.0, 48.0 }, KeyArrive::Settle);
			Add(Strike, KeySpace::Target, { 50.0, 0.0, 0.0 }, KeyArrive::Strike, { 12.0, 0.0, 14.0 });
			Follow = { 36.0, -8.0, -32.0 };
			break;
		case MeleeStyle::Thrust:
			Add(WindUp, KeySpace::Body, { -18.0, 26.0, -14.0 }, KeyArrive::Settle);
			Add(Strike, KeySpace::Target, { 60.0, 0.0, 0.0 }, KeyArrive::Strike);
			break;
		}
		OutStrikeKey = Count - 1;
		Add(Recover * 0.35, KeySpace::Body, Follow, KeyArrive::Settle);
		Add(Recover * 0.65, KeySpace::Animation, {}, KeyArrive::Settle);
		return Count;
	}
}
