#include "CiraHelperUnits.h"

#include "CiraRigShared.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CiraHelperUnits)

FRigUnit_CiraAimEyes_Execute()
{
	using namespace CiraRigPrivate;

	URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy)
	{
		return;
	}
	if (Weight <= UE_KINDA_SMALL_NUMBER)
	{
		Springs.Reset();
		return;
	}

	TArray<cira::Eye> Gazes;
	TArray<FRigElementKey> Keys;
	FVector Centre = FVector::ZeroVector;
	for (const FCiraEye& Entry : Eyes)
	{
		if (!Hierarchy->Contains(Entry.Element))
		{
			UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Aim Eyes: an eye element is missing and was skipped."));
			continue;
		}
		const FTransform Transform = Hierarchy->GetGlobalTransform(Entry.Element);
		cira::Eye& One = Gazes.AddDefaulted_GetRef();
		One.Position = ToCore(Transform.GetLocation());
		One.Forward = ToCore(Transform.GetRotation().RotateVector(Entry.Axis).GetSafeNormal());
		Keys.Add(Entry.Element);
		Centre += Transform.GetLocation();
	}
	if (Gazes.IsEmpty())
	{
		return;
	}
	Centre /= Gazes.Num();

	const double DeltaTime = ExecuteContext.GetDeltaTime<float>();
	FVector Look = Target;
	if (bSaccades)
	{
		cira::SaccadeSettings Config;
		Config.Seed = static_cast<uint32>(SaccadeSeed);
		Config.IntervalMin = SaccadeInterval.X;
		Config.IntervalMax = SaccadeInterval.Y;
		Config.Pitch = SaccadePitchDegrees;
		Config.Yaw = SaccadeYawDegrees;

		cira::SaccadeState State;
		State.Random = static_cast<uint32>(Random);
		State.TimeLeft = TimeLeft;
		State.Pitch = Jump.X;
		State.Yaw = Jump.Y;
		cira::StepSaccade(State, Config, DeltaTime);
		Random = static_cast<int32>(State.Random);
		TimeLeft = State.TimeLeft;
		Jump = FVector2D(State.Pitch, State.Yaw);

		// Offset the shared target so both eyes jump together.
		const FVector To = Look - Centre;
		const FVector Right = FVector::CrossProduct(FVector::UpVector, To).GetSafeNormal();
		const FQuat Yaw(FVector::UpVector, FMath::DegreesToRadians(Jump.Y));
		const FQuat Pitch(Right.IsNearlyZero() ? FVector::RightVector : Right, -FMath::DegreesToRadians(Jump.X));
		Look = Centre + (Yaw * Pitch).RotateVector(To);
	}

	const double MaxAngle = cira::ToRadians(MaxAngleDegrees);
	cira::Vec3 Shared = ToCore(Look);
	if (bKeepEyesFocused)
	{
		Shared = cira::ClampGazeTarget(Gazes.GetData(), Gazes.Num(), Shared, MaxAngle);
	}

	if (Springs.Num() != Gazes.Num())
	{
		Springs.Reset();
		Springs.SetNum(Gazes.Num());
	}

	for (int32 Index = 0; Index < Gazes.Num(); ++Index)
	{
		const FTransform Transform = Hierarchy->GetGlobalTransform(Keys[Index]);
		// Smooth in the eye's own space so that head motion is not lagged.
		const FQuat World = ToEngine(cira::SolveEye(Gazes[Index], Shared, MinDistance, MaxAngle));
		const FQuat Local = Transform.GetRotation().Inverse() * World * Transform.GetRotation();
		const FQuat Smoothed = StepSpring(Springs[Index], Local, Smoothing, DeltaTime);

		FTransform Updated = Transform;
		Updated.SetRotation((Transform.GetRotation()
			* FQuat::Slerp(FQuat::Identity, Smoothed, FMath::Min(Weight, 1.f))).GetNormalized());
		Hierarchy->SetGlobalTransform(Keys[Index], Updated, false, bPropagateToChildren);

		if (bDebug)
		{
			DrawDebugSegment(ExecuteContext, ToEngine(Gazes[Index].Position), ToEngine(Shared), FLinearColor::Green);
		}
	}
}

FRigUnit_CiraSmoothToggle_Execute()
{
	double Current = Alpha;
	Weight = static_cast<float>(cira::StepToggle(Current, bOn, SpeedUp, SpeedDown, ExecuteContext.GetDeltaTime<float>()));
	Alpha = Current;
}

FRigUnit_CiraAdjustLimb_Execute()
{
	using namespace CiraRigPrivate;

	URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy || Weight <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	if (!Hierarchy->Contains(Limb.Upper) || !Hierarchy->Contains(Limb.Lower) || !Hierarchy->Contains(Limb.End))
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Adjust Limb: the limb has a missing element."));
		return;
	}

	const FTransform Upper = Hierarchy->GetGlobalTransform(Limb.Upper);
	const FTransform Lower = Hierarchy->GetGlobalTransform(Limb.Lower);
	const FTransform End = Hierarchy->GetGlobalTransform(Limb.End);

	// Work out where the limb's end must be for the effector to match.
	FTransform Goal = DesiredEffector;
	if (Hierarchy->Contains(Effector) && Effector != Limb.End)
	{
		Goal = Hierarchy->GetGlobalTransform(Effector).GetRelativeTransform(End).Inverse() * DesiredEffector;
	}

	const double Alpha = FMath::Min(Weight, 1.f);
	SolveLimbTo(Hierarchy, Limb, Upper, Lower, End,
		FMath::Lerp(End.GetLocation(), Goal.GetLocation(), Alpha),
		FQuat::Slerp(End.GetRotation(), Goal.GetRotation(), Alpha), Settings);
}

FRigUnit_CiraCaptureLimbs_Execute()
{
	using namespace CiraRigPrivate;

	Captured.Reset();
	if (const URigHierarchy* Hierarchy = ExecuteContext.Hierarchy)
	{
		if (!CaptureLimbs(Hierarchy, Limbs, Captured))
		{
			UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Capture Limbs: a limb has a missing element and was skipped."));
		}
	}
}

FRigUnit_CiraRestoreLimbs_Execute()
{
	using namespace CiraRigPrivate;

	URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy || Weight <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}
	for (const FCiraCapturedLimb& Limb : Captured)
	{
		RestoreLimb(Hierarchy, Limb, Settings, Weight);
	}
}

FRigUnit_CiraCaptureItem_Execute()
{
	const URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy || !Hierarchy->Contains(Item))
	{
		return;
	}
	Captured = Hierarchy->GetGlobalTransform(Item);
	if (Mode == ECiraLimbMode::KeepRelativeToReference && Hierarchy->Contains(Reference))
	{
		Captured = Captured.GetRelativeTransform(Hierarchy->GetGlobalTransform(Reference));
	}
}

FRigUnit_CiraRestoreItem_Execute()
{
	URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy || !Hierarchy->Contains(Item) || Mode == ECiraLimbMode::Disabled || Weight <= UE_KINDA_SMALL_NUMBER)
	{
		return;
	}

	FTransform Goal = Captured;
	if (Mode != ECiraLimbMode::KeepInPlace)
	{
		if (!Hierarchy->Contains(Reference))
		{
			UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Restore Item: Reference is missing."));
			return;
		}
		const FTransform Now = Hierarchy->GetGlobalTransform(Reference);
		Goal = Mode == ECiraLimbMode::PinToReference ? Now : Captured * Now;
	}

	FTransform Result;
	Result.Blend(Hierarchy->GetGlobalTransform(Item), Goal, FMath::Min(Weight, 1.f));
	Hierarchy->SetGlobalTransform(Item, Result, false, bPropagateToChildren);
}

FRigUnit_CiraSpringRotation_Execute()
{
	using namespace CiraRigPrivate;

	cira::ClampedSpringState State;
	State.bStarted = bStarted;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		State.Value[Index] = Values[Index];
		State.Velocity[Index] = Velocities[Index];
	}

	const FQuat Offset = ToEngine(cira::SpringClampedRotation(State, ToCore(LocalOffset), ToCore(Limit),
		ToCore(Smoothing), ExecuteContext.GetDeltaTime<float>()));
	Result = (BaseRotation * Offset).GetNormalized();

	bStarted = State.bStarted;
	for (int32 Index = 0; Index < 3; ++Index)
	{
		Values[Index] = State.Value[Index];
		Velocities[Index] = State.Velocity[Index];
	}
}
