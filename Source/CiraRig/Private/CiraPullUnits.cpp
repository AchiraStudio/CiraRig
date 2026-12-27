#include "CiraPullUnits.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

#include "CiraRigShared.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CiraPullUnits)

namespace CiraPullPrivate
{
	static cira::BodySettings ToCore(const FCiraPullSettings& In)
	{
		cira::BodySettings Out;
		Out.ArmComfort = In.ArmComfort;
		Out.ArmFull = FMath::Max(In.ArmFull, In.ArmComfort);
		Out.MaxTwist = In.MaxTwist;
		Out.MaxLean = In.MaxLean;
		Out.MaxCrouch = In.MaxCrouch;
		Out.bAllowSteps = In.bAllowSteps;
		Out.bAllowTurn = In.bAllowTurn;
		Out.bReturnHome = In.bReturnHome;
		Out.TurnDeadZone = In.TurnDeadZone;
		Out.StepTrigger = In.StepTrigger;
		Out.StepTurnTrigger = In.StepTurnTrigger;
		Out.MaxStep = In.MaxStep;
		Out.MaxSpeed = In.MaxSpeed;
		Out.StepHeight = In.StepHeight;
		Out.StepTime = In.StepTime;
		Out.MinStepTime = In.MinStepTime;
		Out.BodySpring = { In.BodySpeed > 0.f, In.BodySpeed, In.Damping };
		Out.TorsoSpring = { In.TorsoSpeed > 0.f, In.TorsoSpeed, In.Damping };
		Out.Overlap = In.Overlap;
		Out.WeightShift = In.WeightShift;
		Out.Balance = In.Balance;
		Out.FootRoll = In.FootRoll;
		Out.ArmSwing = In.ArmSwing;
		return Out;
	}

	static bool HasLimb(const URigHierarchy* Hierarchy, const FCiraPullLimb& Limb)
	{
		return Hierarchy->Contains(Limb.Upper) && Hierarchy->Contains(Limb.Lower) && Hierarchy->Contains(Limb.End);
	}

	static double LimbLength(const FVector& Upper, const FVector& Lower, const FVector& End)
	{
		return FVector::Distance(Upper, Lower) + FVector::Distance(Lower, End);
	}

	// Bends a limb from its current pose so that its end reaches Goal.
	static void Reach(URigHierarchy* Hierarchy, const FCiraPullLimb& Limb, const FVector& Location, const FQuat& Rotation)
	{
		FCiraLimb Keys;
		Keys.Upper = Limb.Upper;
		Keys.Lower = Limb.Lower;
		Keys.End = Limb.End;
		CiraRigPrivate::SolveLimbTo(Hierarchy, Keys, Hierarchy->GetGlobalTransform(Limb.Upper),
			Hierarchy->GetGlobalTransform(Limb.Lower), Hierarchy->GetGlobalTransform(Limb.End),
			Location, Rotation, FCiraLimbSettings());
	}

	static void WriteCurve(URigHierarchy* Hierarchy, const TCHAR* Name, double Value)
	{
		const FRigElementKey Key(Name, ERigElementType::Curve);
		if (Hierarchy->Contains(Key))
		{
			Hierarchy->SetCurveValue(Key, static_cast<float>(Value));
		}
	}
}

FRigUnit_CiraBodyPull_Execute()
{
	using namespace CiraRigPrivate;

	URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy)
	{
		return;
	}

	WalkOffset = FVector::ZeroVector;
	WalkYaw = 0.f;
	Stage = ECiraPullStage::Rest;
	const float Blend = FMath::Clamp(Weight, 0.f, 1.f);
	if (Blend <= UE_KINDA_SMALL_NUMBER)
	{
		cira::ResetBody(State.Core);
		CiraPullPrivate::WriteCurve(Hierarchy, TEXT("CiraWalkX"), 0.0);
		CiraPullPrivate::WriteCurve(Hierarchy, TEXT("CiraWalkY"), 0.0);
		CiraPullPrivate::WriteCurve(Hierarchy, TEXT("CiraWalkYaw"), 0.0);
		return;
	}

	bool bValid = Hierarchy->Contains(Pelvis) && Spine.Num() > 0 && Spine.Num() <= cira::kMaxSpine
		&& Legs.Num() >= 2 && Legs.Num() <= cira::kMaxLegs
		&& CiraPullPrivate::HasLimb(Hierarchy, RightArm) && CiraPullPrivate::HasLimb(Hierarchy, LeftArm);
	for (int32 Index = 0; bValid && Index < Spine.Num(); ++Index)
	{
		const FRigElementKey& Next = Index + 1 < Spine.Num() ? Spine[Index + 1].Bone : RightArm.Upper;
		bValid = Hierarchy->Contains(Spine[Index].Bone) && IsSelfOrAncestor(Hierarchy, Spine[Index].Bone, Next);
	}
	for (int32 Index = 0; bValid && Index < Legs.Num(); ++Index)
	{
		bValid = CiraPullPrivate::HasLimb(Hierarchy, Legs[Index]);
	}
	if (!bValid)
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira Body Pull: a bone is missing or out of order. Needs a pelvis, 1-8 spine bones parent first, both arms and 2-4 legs."));
		return;
	}

	// Solve in world space, so feet stay planted when the character itself moves.
	const FTransform ToWorld = ExecuteContext.GetToWorldSpaceTransform();
	const auto WorldPoint = [&](const FRigElementKey& Key)
	{
		return ToWorld.TransformPosition(Hierarchy->GetGlobalTransform(Key).GetLocation());
	};
	const FQuat WorldTurn = ToWorld.GetRotation();
	const FVector Forward = WorldTurn.RotateVector(Facing.RotateVector(FVector::ForwardVector));

	cira::BodyPose Pose;
	Pose.Root = ToCore(ToWorld.GetLocation());
	Pose.RootYaw = FMath::Atan2(Forward.Y, Forward.X);
	Pose.Pelvis = ToCore(WorldPoint(Pelvis));
	Pose.SpineCount = Spine.Num();
	for (int32 Index = 0; Index < Spine.Num(); ++Index)
	{
		Pose.Spine[Index] = ToCore(WorldPoint(Spine[Index].Bone));
		Pose.SpineShare[Index] = FMath::Max(Spine[Index].Share, 0.f);
	}
	const FCiraPullLimb* Arms[2] = { &RightArm, &LeftArm };
	const FTransform* Targets[2] = { &RightTarget, &LeftTarget };
	const float ArmWeights[2] = { FMath::Clamp(RightWeight, 0.f, 1.f), FMath::Clamp(LeftWeight, 0.f, 1.f) };
	Pose.ArmCount = 2;
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const FVector Upper = WorldPoint(Arms[Index]->Upper);
		Pose.Arms[Index].Shoulder = ToCore(Upper);
		Pose.Arms[Index].Length = CiraPullPrivate::LimbLength(Upper, WorldPoint(Arms[Index]->Lower), WorldPoint(Arms[Index]->End));
		Pose.Arms[Index].Target = ToCore(ToWorld.TransformPosition(Targets[Index]->GetLocation()));
		Pose.Arms[Index].Weight = ArmWeights[Index];
		const FCiraAhead& Ahead = Index == 0 ? RightAhead : LeftAhead;
		Pose.Arms[Index].Ahead = ToCore(ToWorld.TransformPosition(Ahead.Point));
		Pose.Arms[Index].AheadWeight = Ahead.Weight;
		Pose.Arms[Index].bStriking = Ahead.bStriking;
	}
	TArray<FQuat, TInlineAllocator<4>> FootRotations;
	TArray<FVector, TInlineAllocator<4>> FootLocations;
	Pose.LegCount = Legs.Num();
	for (int32 Index = 0; Index < Legs.Num(); ++Index)
	{
		const FVector Hip = WorldPoint(Legs[Index].Upper);
		const FVector Foot = WorldPoint(Legs[Index].End);
		Pose.Legs[Index].Hip = ToCore(Hip);
		Pose.Legs[Index].Foot = ToCore(Foot);
		Pose.Legs[Index].Length = CiraPullPrivate::LimbLength(Hip, WorldPoint(Legs[Index].Lower), Foot);
		const FTransform Transform = Hierarchy->GetGlobalTransform(Legs[Index].End);
		FootRotations.Add(Transform.GetRotation());
		FootLocations.Add(Transform.GetLocation());
	}

	const UWorld* World = bTraceGround ? ExecuteContext.GetWorld() : nullptr;
	const AActor* Owner = ExecuteContext.GetOwningActor();
	const auto Ground = [&](const cira::Vec3& Point) -> double
	{
		const FVector At = ToEngine(Point);
		if (World)
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(CiraBodyPull), false);
			if (Owner)
			{
				Params.AddIgnoredActor(Owner);
			}
			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, At + FVector(0.0, 0.0, 50.0), At - FVector(0.0, 0.0, 60.0), GroundChannel, Params)
				&& !Hit.bStartPenetrating)
			{
				return Hit.ImpactPoint.Z;
			}
		}
		return Pose.Root.z;
	};

	const cira::BodyResult Solved = cira::StepBody(Pose, CiraPullPrivate::ToCore(Settings), State.Core,
		ExecuteContext.GetDeltaTime<float>(), Ground);

	// World turns, expressed in rig space.
	const auto RigTurn = [&](const cira::Quat& Turn)
	{
		return WorldTurn.Inverse() * ToEngine(Turn) * WorldTurn;
	};
	const auto RigPoint = [&](const cira::Vec3& Point)
	{
		return ToWorld.InverseTransformPosition(ToEngine(Point));
	};

	// Hips, then spine. Incoming rotations are read before anything moves.
	const FQuat Turn = RigTurn(Solved.Turn);
	TArray<FQuat, TInlineAllocator<cira::kMaxSpine>> SpineRotations;
	for (const FCiraPullBone& Entry : Spine)
	{
		SpineRotations.Add(Hierarchy->GetGlobalTransform(Entry.Bone).GetRotation());
	}
	FTransform Hips = Hierarchy->GetGlobalTransform(Pelvis);
	Hips.SetLocation(FMath::Lerp(Hips.GetLocation(), RigPoint(Solved.Pelvis), Blend));
	Hips.SetRotation(FQuat::Slerp(Hips.GetRotation(), Turn * Hips.GetRotation(), Blend).GetNormalized());
	Hierarchy->SetGlobalTransform(Pelvis, Hips, false, true);
	for (int32 Index = 0; Index < Spine.Num(); ++Index)
	{
		const FQuat Wanted = RigTurn(Solved.SpineTurn[Index]) * Turn * SpineRotations[Index];
		SetGlobalRotation(Hierarchy, Spine[Index].Bone, FQuat::Slerp(SpineRotations[Index], Wanted, Blend));
	}

	for (int32 Index = 0; Index < Legs.Num(); ++Index)
	{
		CiraPullPrivate::Reach(Hierarchy, Legs[Index],
			FMath::Lerp(FootLocations[Index], RigPoint(Solved.Foot[Index]), Blend),
			FQuat::Slerp(FootRotations[Index], RigTurn(Solved.FootTurn[Index]) * FootRotations[Index], Blend));
	}
	for (int32 Index = 0; Index < 2; ++Index)
	{
		// The swing is already faded out for pulled arms.
		const FQuat Swing = Turn * RigTurn(cira::FromAxisAngle(Solved.Right, -Solved.ArmSwing[Index])) * Turn.Inverse();
		SetGlobalRotation(Hierarchy, Arms[Index]->Upper, FQuat::Slerp(FQuat::Identity, Swing, Blend)
			* Hierarchy->GetGlobalTransform(Arms[Index]->Upper).GetRotation());

		const float Alpha = ArmWeights[Index] * Blend;
		if (Alpha > UE_KINDA_SMALL_NUMBER)
		{
			const FTransform Now = Hierarchy->GetGlobalTransform(Arms[Index]->End);
			CiraPullPrivate::Reach(Hierarchy, *Arms[Index],
				FMath::Lerp(Now.GetLocation(), Targets[Index]->GetLocation(), Alpha),
				FQuat::Slerp(Now.GetRotation(), Targets[Index]->GetRotation(), Alpha * FMath::Clamp(HandRotationWeight, 0.f, 1.f)));
		}
	}

	WalkOffset = RigPoint(Solved.Anchor);
	WalkYaw = static_cast<float>(cira::ToDegrees(Solved.Yaw - Pose.RootYaw));
	Stage = static_cast<ECiraPullStage>(Solved.Stage);
	CiraPullPrivate::WriteCurve(Hierarchy, TEXT("CiraWalkX"), WalkOffset.X);
	CiraPullPrivate::WriteCurve(Hierarchy, TEXT("CiraWalkY"), WalkOffset.Y);
	CiraPullPrivate::WriteCurve(Hierarchy, TEXT("CiraWalkYaw"), WalkYaw);

	if (bDebug)
	{
		for (int32 Index = 0; Index < Legs.Num(); ++Index)
		{
			const FVector At = RigPoint(Solved.Foot[Index]);
			DrawDebugSegment(ExecuteContext, At, At + FVector(0.0, 0.0, 15.0),
				Solved.FootLift[Index] > 0.0 ? FLinearColor::Yellow : FLinearColor::Green);
		}
		for (int32 Index = 0; Index < 2; ++Index)
		{
			if (ArmWeights[Index] > 0.f)
			{
				DrawDebugSegment(ExecuteContext, RigPoint(Solved.Shoulder[Index]), Targets[Index]->GetLocation(), FLinearColor::Red);
			}
		}
	}
}
