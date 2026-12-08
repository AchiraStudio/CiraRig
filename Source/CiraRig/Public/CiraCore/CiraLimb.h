// Two-bone limb solver. No engine dependency.
#pragma once

#include "CiraMath.h"

namespace cira
{
	struct LimbSolve
	{
		// Global-space rotations to apply to the given pose, in this order:
		// UpperDelta turns the whole limb about Root, then LowerDelta turns the lower
		// part about the new Mid.
		Quat UpperDelta;
		Quat LowerDelta;
	};

	// Bends Root-Mid-End so that End reaches Goal. The joint stays on the side of Pole.
	inline LimbSolve SolveLimb(const Vec3& Root, const Vec3& Mid, const Vec3& End, const Vec3& Goal, const Vec3& Pole)
	{
		LimbSolve Result;
		const double UpperLength = Length(Mid - Root);
		const double LowerLength = Length(End - Mid);
		if (UpperLength <= kTiny || LowerLength <= kTiny) { return Result; }

		const Vec3 ToGoal = Goal - Root;
		const Vec3 Dir = Normalized(ToGoal, Normalized(End - Root));

		double Reach = ClampValue(Length(ToGoal), std::fabs(UpperLength - LowerLength), UpperLength + LowerLength);
		if (Reach <= kTiny) { Reach = kTiny; }

		Vec3 Bend = Reject(Pole - Root, Dir);
		if (Length(Bend) <= 1e-6) { Bend = Reject(Mid - Root, Dir); }
		Bend = Normalized(Bend, AnyPerpendicular(Dir));

		const double Along = ClampValue(
			(UpperLength * UpperLength - LowerLength * LowerLength + Reach * Reach) / (2.0 * Reach),
			-UpperLength, UpperLength);
		const double Out = std::sqrt(ClampValue(UpperLength * UpperLength - Along * Along, 0.0, UpperLength * UpperLength));

		const Vec3 NewMid = Root + Dir * Along + Bend * Out;
		const Vec3 NewEnd = Root + Dir * Reach;

		Result.UpperDelta = Between(Mid - Root, NewMid - Root);
		Result.LowerDelta = Between(Rotate(Result.UpperDelta, End - Mid), NewEnd - NewMid);
		return Result;
	}
}
