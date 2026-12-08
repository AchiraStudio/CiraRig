#include "CiraRigUnits.h"

#include "CiraRigShared.h"
#include "CiraCore/CiraAim.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CiraRigUnits)

FRigUnit_CiraClampAimTarget_Execute()
{
	using namespace CiraRigPrivate;

	if (bReset)
	{
		Side = 0;
	}

	FVector Input = Target;
	if (bDemoMode)
	{
		// Slow figure that reaches past every limit.
		const double Time = ExecuteContext.GetAbsoluteTime<float>();
		const double Yaw = cira::ToRadians(FMath::Sin(Time * 0.7) * FMath::Max(FMath::Abs(YawRange.X), FMath::Abs(YawRange.Y)));
		const double Pitch = cira::ToRadians(FMath::Sin(Time * 1.9) * FMath::Max(FMath::Abs(PitchRange.X), FMath::Abs(PitchRange.Y)));
		const FVector Local(FMath::Cos(Pitch) * FMath::Cos(Yaw), FMath::Cos(Pitch) * FMath::Sin(Yaw), FMath::Sin(Pitch));
		Input = Space.GetLocation() + Space.GetRotation().RotateVector(Local * 200.0);
	}

	int CurrentSide = Side;
	Result = ToEngine(cira::ClampAimTarget(
		ToCore(Space.GetLocation()), ToCore(Space.GetRotation()), ToCore(Input),
		YawRange.X, YawRange.Y, PitchRange.X, PitchRange.Y,
		HysteresisDegrees, CurrentSide));
	Side = CurrentSide;

	if (bDebug)
	{
		DrawDebugSegment(ExecuteContext, Space.GetLocation(), Result, FLinearColor::Yellow);
		DrawDebugSegment(ExecuteContext, Result, Input, FLinearColor::Red);
	}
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
		Springs.Reset();
		LockedDeltas.Reset();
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

	TArray<FCiraCapturedLimb> Captured;
	if (!CaptureLimbs(Hierarchy, Limbs, Captured))
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Aim Chain: a limb has a missing element and was skipped."));
	}

	TArray<cira::ChainBone> Chain;
	Chain.SetNum(Count);
	const cira::Quat Frame = ToCore(LimitFrame.Quaternion());
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FTransform Transform = Hierarchy->GetGlobalTransform(Bones[Index].Bone);
		Chain[Index].Position = ToCore(Transform.GetLocation());
		Chain[Index].Rotation = ToCore(Transform.GetRotation());
		Chain[Index].Fraction = Bones[Index].Fraction;
		Chain[Index].MaxAngle = cira::ToRadians(Bones[Index].MaxAngleDegrees);
		Chain[Index].UprightWeight = Bones[Index].UprightWeight;
		Chain[Index].Limit = ToCore(Bones[Index].Limit);
		Chain[Index].LimitFrame = Frame;
	}

	const FTransform AimTransform = Hierarchy->GetGlobalTransform(AimElement);
	cira::AimSource Aim;
	Aim.Position = ToCore(AimTransform.GetLocation());
	Aim.Rotation = ToCore(AimTransform.GetRotation());
	Aim.LocalOffset = ToCore(AimOffset);
	Aim.LocalAxis = ToCore(AimAxis);
	if (AimMode == ECiraAimMode::ReferenceTarget)
	{
		const cira::Vec3 Direction = ToCore(ReferenceTarget) - cira::AimOrigin(Aim);
		Aim.LocalAxis = cira::Rotate(cira::Inverse(Aim.Rotation), cira::Normalized(Direction));
	}

	TArray<cira::Quat> Deltas;
	Deltas.SetNum(Count);
	cira::SolveAimChain(Chain.GetData(), Count, Aim, ToCore(Target), ToCore(WorldUp),
		cira::ToRadians(UprightFadeDegrees), Deltas.GetData());

	// A changed chain restarts the springs, which snap on their first step.
	if (Springs.Num() != Count)
	{
		Springs.Reset();
		Springs.SetNum(Count);
		LockedDeltas.Reset();
	}

	const double DeltaTime = ExecuteContext.GetDeltaTime<float>();
	TArray<FQuat> Smoothed;
	Smoothed.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Smoothed[Index] = StepSpring(Springs[Index], ToEngine(Deltas[Index]), Bones[Index].Smoothing, DeltaTime);
	}

	// Aim lock: remember the correction from the moment the lock began.
	if (AimLockWeight <= UE_KINDA_SMALL_NUMBER)
	{
		LockedDeltas.Reset();
	}
	else if (LockedDeltas.Num() != Count)
	{
		LockedDeltas = Smoothed;
	}

	for (int32 Index = 0; Index < Count; ++Index)
	{
		FQuat Delta = Smoothed[Index];
		if (LockedDeltas.Num() == Count)
		{
			Delta = FQuat::Slerp(Delta, LockedDeltas[Index], FMath::Min(AimLockWeight, 1.f));
		}
		const FQuat Weighted = FQuat::Slerp(FQuat::Identity, Delta, FMath::Min(Weight, 1.f));
		const FQuat Current = Hierarchy->GetGlobalTransform(Bones[Index].Bone).GetRotation();
		SetGlobalRotation(Hierarchy, Bones[Index].Bone, Current * Weighted);
	}

	for (const FCiraCapturedLimb& Limb : Captured)
	{
		RestoreLimb(Hierarchy, Limb, LimbSettings, 1.f);
	}

	const FTransform FinalAim = Hierarchy->GetGlobalTransform(AimElement);
	Aim.Position = ToCore(FinalAim.GetLocation());
	Aim.Rotation = ToCore(FinalAim.GetRotation());
	AimErrorDegrees = static_cast<float>(cira::ToDegrees(cira::AimError(Aim, ToCore(Target))));

	if (bDebug)
	{
		const FVector Origin = ToEngine(cira::AimOrigin(Aim));
		const FVector Ray = ToEngine(cira::AimDirection(Aim));
		DrawDebugSegment(ExecuteContext, Origin, Origin + Ray * FVector::Distance(Origin, Target), FLinearColor::Red);
		DrawDebugSegment(ExecuteContext, Origin, Target, FLinearColor::Yellow);
	}
}
