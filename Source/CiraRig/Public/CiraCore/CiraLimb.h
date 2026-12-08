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
		double UpperScale = 1.0; // segment length multipliers, above 1 only with stretch
		double LowerScale = 1.0;
	};

	struct LimbOptions
	{
		double MinBend = 0.0;          // radians kept at the joint when reaching far
		bool bForceMinBend = false;    // bend even if the incoming pose is straighter
		bool bAllowStretch = false;
		double LowerStretchRatio = 0.5;
	};

	// Twist about the root-to-end line that brings the end rotation closer to Wanted.
	inline Quat LimbTwist(const Vec3& Axis, const Quat& Solved, const Quat& Wanted,
		double Weight, double MaxPositive, double MaxNegative)
	{
		const Vec3 N = Normalized(Axis);
		const Quat Delta = Wanted * Inverse(Solved);
		const double Sign = Delta.w < 0.0 ? -1.0 : 1.0;
		const double Along = Dot({ Delta.x * Sign, Delta.y * Sign, Delta.z * Sign }, N);
		const double Angle = 2.0 * std::atan2(Along, Delta.w * Sign);
		return FromAxisAngle(N, ClampValue(Angle * ClampValue(Weight, 0.0, 1.0), -MaxNegative, MaxPositive));
	}

	// Bends Root-Mid-End so that End reaches Goal. The joint stays on the side of Pole.
	inline LimbSolve SolveLimb(const Vec3& Root, const Vec3& Mid, const Vec3& End, const Vec3& Goal, const Vec3& Pole,
		const LimbOptions& Options = LimbOptions{})
	{
		LimbSolve Result;
		double UpperLength = Length(Mid - Root);
		double LowerLength = Length(End - Mid);
		if (UpperLength <= kTiny || LowerLength <= kTiny) { return Result; }

		const Vec3 ToGoal = Goal - Root;
		const Vec3 Dir = Normalized(ToGoal, Normalized(End - Root));

		// Furthest the limb may extend before it counts as over-reaching.
		const double Natural = UpperLength + LowerLength;
		const double Product = 2.0 * UpperLength * LowerLength;
		const double Soft = std::sqrt(ClampValue(UpperLength * UpperLength + LowerLength * LowerLength
			+ Product * std::cos(Options.MinBend), 0.0, Natural * Natural));
		double Limit = Soft;
		if (!Options.bForceMinBend)
		{
			const double Incoming = ClampValue(Length(End - Root), 0.0, Natural);
			Limit = Incoming > Soft ? Incoming : Soft;
		}

		const double Wanted = Length(ToGoal);
		if (Options.bAllowStretch && Wanted > Limit)
		{
			// Find the extra length that reaches the goal at the same joint angle.
			const double Cosine = ClampValue((Limit * Limit - UpperLength * UpperLength - LowerLength * LowerLength) / Product, -1.0, 1.0);
			const double Ratio = ClampValue(Options.LowerStretchRatio, 0.0, 1.0);
			double Low = 0.0;
			double High = 4.0 * Wanted + Natural;
			for (int Step = 0; Step < 80; ++Step)
			{
				const double Extra = 0.5 * (Low + High);
				const double A = UpperLength + Extra * (1.0 - Ratio);
				const double B = LowerLength + Extra * Ratio;
				if (std::sqrt(A * A + B * B + 2.0 * A * B * Cosine) < Wanted) { Low = Extra; }
				else { High = Extra; }
			}
			const double NewUpper = UpperLength + High * (1.0 - Ratio);
			const double NewLower = LowerLength + High * Ratio;
			Result.UpperScale = NewUpper / UpperLength;
			Result.LowerScale = NewLower / LowerLength;
			UpperLength = NewUpper;
			LowerLength = NewLower;
			Limit = Wanted;
		}

		double Reach = ClampValue(Wanted, std::fabs(UpperLength - LowerLength), Limit);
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
