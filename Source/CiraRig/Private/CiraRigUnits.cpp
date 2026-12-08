#include "CiraRigUnits.h"

#include "Units/RigUnitContext.h"
#include "Rigs/RigHierarchy.h"

#include "CiraCore/CiraAim.h"
#include "CiraCore/CiraLimb.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CiraRigUnits)

namespace CiraRigPrivate
{
	static cira::Vec3 ToCore(const FVector& V) { return { V.X, V.Y, V.Z }; }
	static cira::Quat ToCore(const FQuat& Q) { return { Q.X, Q.Y, Q.Z, Q.W }; }
	static FVector ToEngine(const cira::Vec3& V) { return FVector(V.x, V.y, V.z); }
	static FQuat ToEngine(const cira::Quat& Q) { return FQuat(Q.x, Q.y, Q.z, Q.w); }

	// True when Ancestor is Element itself or one of its parents.
	static bool IsSelfOrAncestor(const URigHierarchy* Hierarchy, const FRigElementKey& Ancestor, FRigElementKey Element)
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
	static void SetGlobalRotation(URigHierarchy* Hierarchy, const FRigElementKey& Key, const FQuat& Rotation)
	{
		FTransform Transform = Hierarchy->GetGlobalTransform(Key);
		Transform.SetRotation(Rotation.GetNormalized());
		Hierarchy->SetGlobalTransform(Key, Transform, false, true);
	}

	struct FCapturedLimb
	{
		FCiraLimb Keys;
		FTransform Upper;
		FTransform Lower;
		FTransform End;
	};

	static void RestoreLimb(URigHierarchy* Hierarchy, const FCapturedLimb& Limb)
	{
		const FVector Root = Hierarchy->GetGlobalTransform(Limb.Keys.Upper).GetLocation();

		// Start from the captured limb pose moved to the new root, so that the limb
		// keeps its original twist and bend direction.
		const FVector Mid = Root + (Limb.Lower.GetLocation() - Limb.Upper.GetLocation());
		const FVector End = Root + (Limb.End.GetLocation() - Limb.Upper.GetLocation());

		const cira::LimbSolve Solve = cira::SolveLimb(
			ToCore(Root), ToCore(Mid), ToCore(End), ToCore(Limb.End.GetLocation()), ToCore(Mid));

		const FQuat UpperDelta = ToEngine(Solve.UpperDelta);
		const FQuat LowerDelta = ToEngine(Solve.LowerDelta);

		SetGlobalRotation(Hierarchy, Limb.Keys.Upper, UpperDelta * Limb.Upper.GetRotation());
		SetGlobalRotation(Hierarchy, Limb.Keys.Lower, LowerDelta * UpperDelta * Limb.Lower.GetRotation());
		SetGlobalRotation(Hierarchy, Limb.Keys.End, Limb.End.GetRotation());
	}
}

FRigUnit_CiraClampAimTarget_Execute()
{
	using namespace CiraRigPrivate;

	if (bReset)
	{
		Side = 0;
	}

	int CurrentSide = Side;
	Result = ToEngine(cira::ClampAimTarget(
		ToCore(Space.GetLocation()), ToCore(Space.GetRotation()), ToCore(Target),
		YawRange.X, YawRange.Y, PitchRange.X, PitchRange.Y,
		HysteresisDegrees, CurrentSide));
	Side = CurrentSide;
}

FRigUnit_CiraAimChain_Execute()
{
	using namespace CiraRigPrivate;

	URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy)
	{
		return;
	}

	AimErrorDegrees = 0.f;
	const int32 Count = Bones.Num();
	if (Weight <= UE_KINDA_SMALL_NUMBER || Count == 0)
	{
		SmoothedDeltas.Reset();
		return;
	}

	if (!Hierarchy->Contains(AimElement))
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Aim Chain: Aim Element is not set or does not exist."));
		return;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FRigElementKey& Next = Index + 1 < Count ? Bones[Index + 1].Bone : AimElement;
		if (!Hierarchy->Contains(Bones[Index].Bone) || !IsSelfOrAncestor(Hierarchy, Bones[Index].Bone, Next))
		{
			UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Aim Chain: each bone must exist and be a parent of the next bone and of the Aim Element."));
			return;
		}
	}

	// Record the limbs before anything moves.
	TArray<FCapturedLimb> Captured;
	for (const FCiraLimb& Limb : Limbs)
	{
		if (Hierarchy->Contains(Limb.Upper) && Hierarchy->Contains(Limb.Lower) && Hierarchy->Contains(Limb.End))
		{
			Captured.Add({ Limb,
				Hierarchy->GetGlobalTransform(Limb.Upper),
				Hierarchy->GetGlobalTransform(Limb.Lower),
				Hierarchy->GetGlobalTransform(Limb.End) });
		}
		else
		{
			UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Aim Chain: a limb has a missing element and was skipped."));
		}
	}

	TArray<cira::ChainBone> Chain;
	Chain.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FTransform Transform = Hierarchy->GetGlobalTransform(Bones[Index].Bone);
		Chain[Index].Position = ToCore(Transform.GetLocation());
		Chain[Index].Rotation = ToCore(Transform.GetRotation());
		Chain[Index].Fraction = Bones[Index].Fraction;
		Chain[Index].MaxAngle = cira::ToRadians(Bones[Index].MaxAngleDegrees);
		Chain[Index].UprightWeight = Bones[Index].UprightWeight;
	}

	const FTransform AimTransform = Hierarchy->GetGlobalTransform(AimElement);
	cira::AimSource Aim;
	Aim.Position = ToCore(AimTransform.GetLocation());
	Aim.Rotation = ToCore(AimTransform.GetRotation());
	Aim.LocalOffset = ToCore(AimOffset);
	Aim.LocalAxis = ToCore(AimAxis);

	TArray<cira::Quat> Deltas;
	Deltas.SetNum(Count);
	cira::SolveAimChain(Chain.GetData(), Count, Aim, ToCore(Target), ToCore(WorldUp),
		cira::ToRadians(UprightFadeDegrees), Deltas.GetData());

	// On the first evaluation (or when the chain changes) start at the solved pose.
	const bool bStartFresh = SmoothedDeltas.Num() != Count;
	if (bStartFresh)
	{
		SmoothedDeltas.SetNum(Count);
	}

	const double DeltaTime = ExecuteContext.GetDeltaTime<float>();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FQuat Solved = ToEngine(Deltas[Index]);
		const double Alpha = cira::SmoothingAlpha(Bones[Index].SmoothingHalfLife, DeltaTime);
		SmoothedDeltas[Index] = bStartFresh ? Solved : FQuat::Slerp(SmoothedDeltas[Index], Solved, Alpha).GetNormalized();

		const FQuat Weighted = FQuat::Slerp(FQuat::Identity, SmoothedDeltas[Index], FMath::Min(Weight, 1.f));
		const FQuat Current = Hierarchy->GetGlobalTransform(Bones[Index].Bone).GetRotation();
		SetGlobalRotation(Hierarchy, Bones[Index].Bone, Current * Weighted);
	}

	for (const FCapturedLimb& Limb : Captured)
	{
		RestoreLimb(Hierarchy, Limb);
	}

	const FTransform FinalAim = Hierarchy->GetGlobalTransform(AimElement);
	Aim.Position = ToCore(FinalAim.GetLocation());
	Aim.Rotation = ToCore(FinalAim.GetRotation());
	AimErrorDegrees = static_cast<float>(cira::ToDegrees(cira::AimError(Aim, ToCore(Target))));
}
