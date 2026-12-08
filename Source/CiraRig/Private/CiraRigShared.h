// Helpers shared by the node implementations. Engine calls that are most likely to
// change between versions (drawing, world access) are kept here.
#pragma once

#include "CiraRigTypes.h"
#include "Rigs/RigHierarchy.h"
#include "Units/RigUnitContext.h"

#include "CiraCore/CiraLimb.h"
#include "CiraCore/CiraMotion.h"

namespace CiraRigPrivate
{
	inline cira::Vec3 ToCore(const FVector& V) { return { V.X, V.Y, V.Z }; }
	inline cira::Quat ToCore(const FQuat& Q) { return { Q.X, Q.Y, Q.Z, Q.W }; }
	inline FVector ToEngine(const cira::Vec3& V) { return FVector(V.x, V.y, V.z); }
	inline FQuat ToEngine(const cira::Quat& Q) { return FQuat(Q.x, Q.y, Q.z, Q.w); }

	inline cira::SpringSettings ToCore(const FCiraSpring& In)
	{
		cira::SpringSettings Out;
		Out.bEnabled = In.bEnabled;
		Out.Strength = In.Strength;
		Out.Damping = In.Damping;
		return Out;
	}

	inline cira::RotationLimit ToCore(const FCiraRotationLimit& In)
	{
		cira::RotationLimit Out;
		Out.Mode = In.Mode == ECiraLimitMode::SwingTwist ? cira::LimitMode::SwingTwist
			: In.Mode == ECiraLimitMode::Euler ? cira::LimitMode::Euler : cira::LimitMode::None;
		Out.MaxTwist = In.MaxTwistDegrees;
		Out.MaxSwing = In.MaxSwingDegrees;
		Out.PitchMin = In.PitchRange.X; Out.PitchMax = In.PitchRange.Y;
		Out.YawMin = In.YawRange.X; Out.YawMax = In.YawRange.Y;
		Out.RollMin = In.RollRange.X; Out.RollMax = In.RollRange.Y;
		return Out;
	}

	// Runs one spring step on state stored in a UPROPERTY.
	inline FQuat StepSpring(FCiraSpringState& State, const FQuat& Target, const FCiraSpring& Spring, double DeltaTime)
	{
		cira::QuatSpringState Core;
		Core.bStarted = State.bStarted;
		Core.Value = ToCore(State.Value);
		Core.Velocity = ToCore(State.Velocity);
		const FQuat Result = ToEngine(cira::SpringQuat(Core, ToCore(Target), ToCore(Spring), DeltaTime));
		State.bStarted = Core.bStarted;
		State.Value = ToEngine(Core.Value);
		State.Velocity = ToEngine(Core.Velocity);
		return Result;
	}

	inline void DrawDebugSegment(const FControlRigExecuteContext& Context, const FVector& From, const FVector& To,
		const FLinearColor& Color)
	{
		if (FRigVMDrawInterface* Draw = Context.GetDrawInterface())
		{
			Draw->DrawLine(FTransform::Identity, From, To, Color, 0.5f);
		}
	}

	// True when Ancestor is Element itself or one of its parents.
	inline bool IsSelfOrAncestor(const URigHierarchy* Hierarchy, const FRigElementKey& Ancestor, FRigElementKey Element)
	{
		for (int32 Depth = 0; Element.IsValid() && Depth < 512; ++Depth)
		{
			if (Element == Ancestor)
			{
				return true;
			}
			Element = Hierarchy->GetFirstParent(Element);
		}
		return false;
	}

	// Replaces an element's global rotation and lets its children follow.
	inline void SetGlobalRotation(URigHierarchy* Hierarchy, const FRigElementKey& Key, const FQuat& Rotation)
	{
		FTransform Transform = Hierarchy->GetGlobalTransform(Key);
		Transform.SetRotation(Rotation.GetNormalized());
		Hierarchy->SetGlobalTransform(Key, Transform, false, true);
	}

	inline void SetGlobalLocation(URigHierarchy* Hierarchy, const FRigElementKey& Key, const FVector& Location)
	{
		FTransform Transform = Hierarchy->GetGlobalTransform(Key);
		Transform.SetLocation(Location);
		Hierarchy->SetGlobalTransform(Key, Transform, false, true);
	}

	// Records the limbs before anything moves. Returns false if one was skipped.
	inline bool CaptureLimbs(const URigHierarchy* Hierarchy, const TArray<FCiraLimb>& Limbs, TArray<FCiraCapturedLimb>& Out)
	{
		bool bAllFound = true;
		Out.Reset();
		for (const FCiraLimb& Limb : Limbs)
		{
			if (Limb.Mode == ECiraLimbMode::Disabled)
			{
				continue;
			}
			const bool bNeedsReference = Limb.Mode != ECiraLimbMode::KeepInPlace;
			if (!Hierarchy->Contains(Limb.Upper) || !Hierarchy->Contains(Limb.Lower) || !Hierarchy->Contains(Limb.End)
				|| (bNeedsReference && !Hierarchy->Contains(Limb.Reference)))
			{
				bAllFound = false;
				continue;
			}
			FCiraCapturedLimb& Captured = Out.AddDefaulted_GetRef();
			Captured.Keys = Limb;
			Captured.Upper = Hierarchy->GetGlobalTransform(Limb.Upper);
			Captured.Lower = Hierarchy->GetGlobalTransform(Limb.Lower);
			Captured.End = Hierarchy->GetGlobalTransform(Limb.End);
			if (bNeedsReference)
			{
				Captured.ReferenceOffset = Captured.End.GetRelativeTransform(Hierarchy->GetGlobalTransform(Limb.Reference));
			}
		}
		return bAllFound;
	}

	// Bends a limb from the pose Upper/Lower/End (moved to the current root) so that the
	// end reaches Goal.
	inline void SolveLimbTo(URigHierarchy* Hierarchy, const FCiraLimb& Keys, const FTransform& Upper,
		const FTransform& Lower, const FTransform& End, const FVector& GoalLocation, const FQuat& GoalRotation,
		const FCiraLimbSettings& Settings)
	{
		const FVector Root = Hierarchy->GetGlobalTransform(Keys.Upper).GetLocation();
		const FVector Mid = Root + (Lower.GetLocation() - Upper.GetLocation());
		const FVector Tip = Root + (End.GetLocation() - Upper.GetLocation());

		cira::LimbOptions Options;
		Options.MinBend = cira::ToRadians(Settings.MinBendDegrees);
		Options.bForceMinBend = Settings.bForceMinBend;
		Options.bAllowStretch = Settings.bAllowStretch;
		Options.LowerStretchRatio = Settings.LowerStretchRatio;

		const cira::LimbSolve Solve = cira::SolveLimb(
			ToCore(Root), ToCore(Mid), ToCore(Tip), ToCore(GoalLocation), ToCore(Mid), Options);

		FQuat UpperDelta = ToEngine(Solve.UpperDelta);
		const FQuat LowerDelta = ToEngine(Solve.LowerDelta);
		FQuat Twist = FQuat::Identity;
		if (Settings.TwistWeight > 0.f)
		{
			const FQuat SolvedEnd = LowerDelta * UpperDelta * End.GetRotation();
			Twist = ToEngine(cira::LimbTwist(ToCore(GoalLocation - Root), ToCore(SolvedEnd), ToCore(GoalRotation),
				Settings.TwistWeight, cira::ToRadians(Settings.MaxTwistPositiveDegrees),
				cira::ToRadians(Settings.MaxTwistNegativeDegrees)));
		}

		SetGlobalRotation(Hierarchy, Keys.Upper, Twist * UpperDelta * Upper.GetRotation());
		if (Solve.UpperScale != 1.0)
		{
			const FVector Moved = Root + (Twist * UpperDelta).RotateVector(Mid - Root) * Solve.UpperScale;
			SetGlobalLocation(Hierarchy, Keys.Lower, Moved);
		}
		SetGlobalRotation(Hierarchy, Keys.Lower, Twist * LowerDelta * UpperDelta * Lower.GetRotation());
		if (Solve.LowerScale != 1.0)
		{
			const FVector NewMid = Hierarchy->GetGlobalTransform(Keys.Lower).GetLocation();
			const FVector Moved = NewMid + (Twist * LowerDelta * UpperDelta).RotateVector(Tip - Mid) * Solve.LowerScale;
			SetGlobalLocation(Hierarchy, Keys.End, Moved);
		}
		SetGlobalRotation(Hierarchy, Keys.End, GoalRotation);
	}

	// Brings a captured limb back. Weight blends from where the limb is now.
	inline void RestoreLimb(URigHierarchy* Hierarchy, const FCiraCapturedLimb& Limb,
		const FCiraLimbSettings& Settings, float Weight)
	{
		FTransform Goal = Limb.End;
		if (Limb.Keys.Mode == ECiraLimbMode::KeepRelativeToReference)
		{
			Goal = Limb.ReferenceOffset * Hierarchy->GetGlobalTransform(Limb.Keys.Reference);
		}
		else if (Limb.Keys.Mode == ECiraLimbMode::PinToReference)
		{
			Goal = Hierarchy->GetGlobalTransform(Limb.Keys.Reference);
		}

		const FTransform Now = Hierarchy->GetGlobalTransform(Limb.Keys.End);
		const double Alpha = FMath::Clamp(Weight, 0.f, 1.f);
		const FVector GoalLocation = FMath::Lerp(Now.GetLocation(), Goal.GetLocation(), Alpha);
		const FQuat GoalRotation = FQuat::Slerp(Now.GetRotation(), Goal.GetRotation(), Alpha);

		SolveLimbTo(Hierarchy, Limb.Keys, Limb.Upper, Limb.Lower, Limb.End, GoalLocation, GoalRotation, Settings);
	}
}
