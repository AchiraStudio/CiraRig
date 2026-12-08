// Small vector/quaternion math with no engine dependency, so the solvers can be
// compiled and tested without Unreal. The quaternion convention matches FQuat:
// (A * B) applies B first, then A.
#pragma once

#include <cmath>

namespace cira
{
	constexpr double kPi = 3.14159265358979323846;
	constexpr double kTiny = 1e-9;

	inline double ClampValue(double Value, double Low, double High)
	{
		return Value < Low ? Low : (Value > High ? High : Value);
	}

	inline double ToRadians(double Degrees) { return Degrees * kPi / 180.0; }
	inline double ToDegrees(double Radians) { return Radians * 180.0 / kPi; }

	struct Vec3
	{
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
	};

	inline Vec3 operator+(const Vec3& A, const Vec3& B) { return { A.x + B.x, A.y + B.y, A.z + B.z }; }
	inline Vec3 operator-(const Vec3& A, const Vec3& B) { return { A.x - B.x, A.y - B.y, A.z - B.z }; }
	inline Vec3 operator*(const Vec3& A, double S) { return { A.x * S, A.y * S, A.z * S }; }

	inline double Dot(const Vec3& A, const Vec3& B) { return A.x * B.x + A.y * B.y + A.z * B.z; }
	inline Vec3 Cross(const Vec3& A, const Vec3& B)
	{
		return { A.y * B.z - A.z * B.y, A.z * B.x - A.x * B.z, A.x * B.y - A.y * B.x };
	}
	inline double Length(const Vec3& A) { return std::sqrt(Dot(A, A)); }

	inline Vec3 Normalized(const Vec3& A, const Vec3& Fallback = { 1.0, 0.0, 0.0 })
	{
		const double Len = Length(A);
		return Len > kTiny ? A * (1.0 / Len) : Fallback;
	}

	// The part of A that is perpendicular to the unit vector Axis.
	inline Vec3 Reject(const Vec3& A, const Vec3& Axis) { return A - Axis * Dot(A, Axis); }

	inline Vec3 AnyPerpendicular(const Vec3& A)
	{
		const Vec3 Other = std::fabs(A.x) < 0.9 ? Vec3{ 1.0, 0.0, 0.0 } : Vec3{ 0.0, 1.0, 0.0 };
		return Normalized(Cross(A, Other));
	}

	struct Quat
	{
		double x = 0.0;
		double y = 0.0;
		double z = 0.0;
		double w = 1.0;
	};

	inline Quat Normalized(const Quat& Q)
	{
		const double Len = std::sqrt(Q.x * Q.x + Q.y * Q.y + Q.z * Q.z + Q.w * Q.w);
		if (Len <= kTiny) { return Quat{}; }
		return { Q.x / Len, Q.y / Len, Q.z / Len, Q.w / Len };
	}

	inline Quat operator*(const Quat& A, const Quat& B)
	{
		return {
			A.w * B.x + A.x * B.w + A.y * B.z - A.z * B.y,
			A.w * B.y - A.x * B.z + A.y * B.w + A.z * B.x,
			A.w * B.z + A.x * B.y - A.y * B.x + A.z * B.w,
			A.w * B.w - A.x * B.x - A.y * B.y - A.z * B.z
		};
	}

	inline Quat Inverse(const Quat& Q) { return { -Q.x, -Q.y, -Q.z, Q.w }; }

	inline Vec3 Rotate(const Quat& Q, const Vec3& V)
	{
		const Vec3 Axis{ Q.x, Q.y, Q.z };
		const Vec3 T = Cross(Axis, V) * 2.0;
		return V + T * Q.w + Cross(Axis, T);
	}

	inline Quat FromAxisAngle(const Vec3& Axis, double Radians)
	{
		const Vec3 Unit = Normalized(Axis);
		const double S = std::sin(Radians * 0.5);
		return { Unit.x * S, Unit.y * S, Unit.z * S, std::cos(Radians * 0.5) };
	}

	// Shortest rotation that turns direction From into direction To.
	inline Quat Between(const Vec3& From, const Vec3& To)
	{
		if (Length(From) <= kTiny || Length(To) <= kTiny) { return Quat{}; }
		const Vec3 A = Normalized(From);
		const Vec3 B = Normalized(To);
		const Vec3 C = Cross(A, B);
		const double Sine = Length(C);
		const double Cosine = Dot(A, B);
		if (Sine <= kTiny)
		{
			return Cosine > 0.0 ? Quat{} : FromAxisAngle(AnyPerpendicular(A), kPi);
		}
		return FromAxisAngle(C, std::atan2(Sine, Cosine));
	}

	// Rotation angle in radians, in [0, pi].
	inline double AngleOf(const Quat& Q)
	{
		return 2.0 * std::atan2(Length(Vec3{ Q.x, Q.y, Q.z }), std::fabs(Q.w));
	}

	// Q scaled along its shortest arc: 0 gives identity, 1 gives Q.
	inline Quat Scale(const Quat& Q, double Alpha)
	{
		const double Sign = Q.w < 0.0 ? -1.0 : 1.0;
		const Vec3 V{ Q.x * Sign, Q.y * Sign, Q.z * Sign };
		const double Sine = Length(V);
		if (Sine <= kTiny) { return Quat{}; }
		const double Angle = 2.0 * std::atan2(Sine, Q.w * Sign);
		return FromAxisAngle(V, Angle * Alpha);
	}

	inline Quat Slerp(const Quat& A, const Quat& B, double Alpha)
	{
		return Normalized(A * Scale(Inverse(A) * B, Alpha));
	}

	inline Quat LimitAngle(const Quat& Q, double MaxRadians)
	{
		const double Angle = AngleOf(Q);
		if (Angle <= MaxRadians || Angle <= kTiny) { return Q; }
		return Scale(Q, MaxRadians / Angle);
	}

	// Signed angle from A to B around the unit vector Axis.
	inline double SignedAngle(const Vec3& A, const Vec3& B, const Vec3& Axis)
	{
		return std::atan2(Dot(Cross(A, B), Axis), Dot(A, B));
	}
}
