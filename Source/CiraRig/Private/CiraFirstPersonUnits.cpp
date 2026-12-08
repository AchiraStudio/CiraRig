#include "CiraFirstPersonUnits.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "CollisionQueryParams.h"

#include "CiraRigShared.h"
#include "CiraCore/CiraView.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CiraFirstPersonUnits)

namespace CiraFirstPersonPrivate
{
	// Traces ignore the character and everything attached to it, such as a weapon.
	static FCollisionQueryParams MakeQueryParams(const AActor* Owner, bool bTraceComplex)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(CiraRig), bTraceComplex);
		if (Owner)
		{
			Params.AddIgnoredActor(Owner);
			TArray<AActor*> Attached;
			Owner->GetAttachedActors(Attached, true, true);
			Params.AddIgnoredActors(Attached);
		}
		return Params;
	}

	// Moves To back along From->To until the sphere no longer overlaps anything.
	static void SweepCamera(const UWorld* World, const FVector& From, FVector& To, const FCiraCameraCollision& Collision,
		const FCollisionQueryParams& Params)
	{
		FCollisionResponseParams Response;
		if (Collision.bIgnorePawns)
		{
			Response.CollisionResponse.SetResponse(ECC_Pawn, ECR_Ignore);
		}

		FHitResult Hit;
		if (World->SweepSingleByChannel(Hit, From, To, FQuat::Identity, Collision.Channel,
			FCollisionShape::MakeSphere(Collision.Radius), Params, Response) && !Hit.bStartPenetrating)
		{
			To = Hit.Location;
		}
	}

	static cira::CameraSettings ToCore(const FCiraCameraSettings& In)
	{
		cira::CameraSettings Out;
		Out.SmoothingStrength = In.SmoothingStrength;
		Out.SmoothingDamping = In.SmoothingDamping;
		Out.CompensationForward = In.CompensationForward;
		Out.CompensationUp = In.CompensationUp;
		Out.CompensationStartPitch = In.CompensationStartPitch;
		Out.CompensationFullPitch = In.CompensationFullPitch;
		Out.StridePeriod = In.StridePeriod;
		Out.BobMinSpeed = In.BobMinSpeed;
		Out.BobMaxSpeed = In.BobMaxSpeed;
		Out.BobVertical = In.BobVertical;
		Out.BobHorizontal = In.BobHorizontal;
		Out.BobPitch = In.BobPitch;
		Out.BobRoll = In.BobRoll;
		Out.SwayFrequency = In.SwayFrequency;
		Out.SwayVertical = In.SwayVertical;
		Out.SwayPitch = In.SwayPitch;
		Out.SwayYaw = In.SwayYaw;
		Out.SwayFadeSpeed = In.SwayFadeSpeed;
		Out.LandingMinSpeed = In.LandingMinSpeed;
		Out.LandingMaxSpeed = In.LandingMaxSpeed;
		Out.LandingMinDip = In.LandingMinDip;
		Out.LandingMaxDip = In.LandingMaxDip;
		Out.LandingPeakTime = In.LandingPeakTime;
		return Out;
	}
}

FRigUnit_CiraFirstPersonCamera_Execute()
{
	using namespace CiraRigPrivate;

	if (Weight <= UE_KINDA_SMALL_NUMBER)
	{
		State = FCiraCameraState();
		OutputCamera = InputCamera;
		return;
	}

	cira::CameraState Core;
	Core.bStarted = State.bStarted;
	Core.SmoothedPosition = ToCore(State.SmoothedPosition);
	Core.SmoothedVelocity = ToCore(State.SmoothedVelocity);
	Core.StridePhase = State.StridePhase;
	Core.BobIntensity = State.BobIntensity;
	Core.SwayTime = State.SwayTime;
	Core.SwayIntensity = State.SwayIntensity;
	Core.bWasInAir = State.bWasInAir;
	Core.FallSpeed = State.FallSpeed;
	for (int32 Index = 0; Index < FMath::Min(State.Landings.Num(), cira::kMaxLandings); ++Index)
	{
		Core.LandingAge[Index] = State.Landings[Index].X;
		Core.LandingDepth[Index] = State.Landings[Index].Y;
	}

	cira::CharacterMotion Motion;
	Motion.HorizontalSpeed = HorizontalSpeed;
	Motion.VerticalSpeed = VerticalSpeed;
	Motion.bInAir = bInAir;

	const cira::ViewPose Raw{ ToCore(InputCamera.GetLocation()), ToCore(InputCamera.GetRotation()) };
	const cira::ViewPose Shaped = cira::ApplyCameraEffects(Raw, CiraFirstPersonPrivate::ToCore(Settings), Motion,
		ExecuteContext.GetDeltaTime<float>(), Core);

	State.bStarted = Core.bStarted;
	State.SmoothedPosition = ToEngine(Core.SmoothedPosition);
	State.SmoothedVelocity = ToEngine(Core.SmoothedVelocity);
	State.StridePhase = Core.StridePhase;
	State.BobIntensity = Core.BobIntensity;
	State.SwayTime = Core.SwayTime;
	State.SwayIntensity = Core.SwayIntensity;
	State.bWasInAir = Core.bWasInAir;
	State.FallSpeed = Core.FallSpeed;
	State.Landings.SetNum(cira::kMaxLandings);
	for (int32 Index = 0; Index < cira::kMaxLandings; ++Index)
	{
		State.Landings[Index] = FVector2D(Core.LandingAge[Index], Core.LandingDepth[Index]);
	}

	const double Alpha = FMath::Min(Weight, 1.f);
	FVector Position = FMath::Lerp(InputCamera.GetLocation(), ToEngine(Shaped.Position), Alpha);
	const FQuat Rotation = FQuat::Slerp(InputCamera.GetRotation(), ToEngine(Shaped.Rotation), Alpha);

	const UWorld* World = ExecuteContext.GetWorld();
	if (Collision.bEnabled && World)
	{
		const FTransform ToWorld = ExecuteContext.GetToWorldSpaceTransform();
		const FCollisionQueryParams Params =
			CiraFirstPersonPrivate::MakeQueryParams(ExecuteContext.GetOwningActor(), false);

		FVector Desired = ToWorld.TransformPosition(Position);
		// First from the raw eye position, then from a point inside the body, which
		// catches walls the raw position has already passed through.
		CiraFirstPersonPrivate::SweepCamera(World, ToWorld.TransformPosition(InputCamera.GetLocation()), Desired, Collision, Params);

		FVector Safe = Collision.SafeOrigin;
		Safe.Z = FMath::Lerp(Safe.Z, Position.Z, Collision.CameraHeightFraction);
		CiraFirstPersonPrivate::SweepCamera(World, ToWorld.TransformPosition(Safe), Desired, Collision, Params);

		Position = ToWorld.InverseTransformPosition(Desired);
	}

	OutputCamera = FTransform(Rotation, Position);

	if (bDebug)
	{
		DrawDebugSegment(ExecuteContext, InputCamera.GetLocation(), Position, FLinearColor::White);
		DrawDebugSegment(ExecuteContext, Position, Position + Rotation.GetForwardVector() * 30.0, FLinearColor::Red);
	}
}

FRigUnit_CiraFirstPersonView_Execute()
{
	using namespace CiraRigPrivate;

	URigHierarchy* Hierarchy = ExecuteContext.Hierarchy;
	if (!Hierarchy)
	{
		return;
	}

	PositionError = 0.f;
	FinalCamera = DesiredCamera;
	const int32 Count = Bones.Num();
	if (Weight <= UE_KINDA_SMALL_NUMBER || Count == 0)
	{
		return;
	}

	if (!Hierarchy->Contains(CameraElement))
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira First Person View: Camera Element is not set or does not exist."));
		return;
	}
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FRigElementKey& Next = Index + 1 < Count ? Bones[Index + 1].Bone : CameraElement;
		if (!Hierarchy->Contains(Bones[Index].Bone) || !IsSelfOrAncestor(Hierarchy, Bones[Index].Bone, Next))
		{
			UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira First Person View: each bone must exist and be a parent of the next bone and of the Camera Element."));
			return;
		}
	}

	TArray<FCiraCapturedLimb> Captured;
	if (!CaptureLimbs(Hierarchy, Limbs, Captured))
	{
		UE_CONTROLRIG_RIGUNIT_REPORT_WARNING(TEXT("Cira First Person View: a limb has a missing element and was skipped."));
	}

	const auto CameraNow = [&]()
	{
		return CameraOffset * Hierarchy->GetGlobalTransform(CameraElement);
	};

	TArray<cira::ChainBone> Chain;
	Chain.SetNum(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FTransform Transform = Hierarchy->GetGlobalTransform(Bones[Index].Bone);
		Chain[Index].Position = ToCore(Transform.GetLocation());
		Chain[Index].Rotation = ToCore(Transform.GetRotation());
		Chain[Index].Fraction = Bones[Index].Fraction;
		Chain[Index].MaxAngle = cira::ToRadians(Bones[Index].MaxAngleDegrees);
	}

	const FTransform Start = CameraNow();
	cira::ViewPose Camera{ ToCore(Start.GetLocation()), ToCore(Start.GetRotation()) };
	TArray<cira::Quat> Deltas;
	Deltas.SetNum(Count);
	cira::SolveViewRotation(Chain.GetData(), Count, Camera, ToCore(DesiredCamera.GetRotation()), Deltas.GetData());

	const float Alpha = FMath::Min(Weight, 1.f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FQuat Weighted = FQuat::Slerp(FQuat::Identity, ToEngine(Deltas[Index]), Alpha);
		const FQuat Current = Hierarchy->GetGlobalTransform(Bones[Index].Bone).GetRotation();
		SetGlobalRotation(Hierarchy, Bones[Index].Bone, Current * Weighted);
	}

	// Shift the whole body so the camera point reaches the wanted position.
	const FVector Offset = ToEngine(cira::BodyOffset(
		ToCore(CameraNow().GetLocation()), ToCore(DesiredCamera.GetLocation()), MaxBodyOffset)) * Alpha;
	const FVector RootLocation = Hierarchy->GetGlobalTransform(Bones[0].Bone).GetLocation();
	SetGlobalLocation(Hierarchy, Bones[0].Bone, RootLocation + Offset);

	for (const FCiraCapturedLimb& Limb : Captured)
	{
		RestoreLimb(Hierarchy, Limb, LimbSettings, 1.f);
	}

	FinalCamera = CameraNow();
	PositionError = static_cast<float>(FVector::Distance(FinalCamera.GetLocation(), DesiredCamera.GetLocation()));

	if (bDebug)
	{
		const FVector At = FinalCamera.GetLocation();
		DrawDebugSegment(ExecuteContext, At, At + FinalCamera.GetRotation().GetForwardVector() * 30.0, FLinearColor::Red);
		DrawDebugSegment(ExecuteContext, At, DesiredCamera.GetLocation(), FLinearColor::Yellow);
	}
}

FRigUnit_CiraFirstPersonAimTarget_Execute()
{
	using namespace CiraRigPrivate;

	const FVector Direction = Camera.GetRotation().RotateVector(LocalAxis).GetSafeNormal();
	const FVector From = Camera.GetLocation() + Direction * StartDistance;
	AimTarget = Camera.GetLocation() + Direction * MaxDistance;
	bHit = false;

	if (const UWorld* World = ExecuteContext.GetWorld())
	{
		const FTransform ToWorld = ExecuteContext.GetToWorldSpaceTransform();
		const FCollisionQueryParams Params =
			CiraFirstPersonPrivate::MakeQueryParams(ExecuteContext.GetOwningActor(), bTraceComplex);
		const FVector WorldFrom = ToWorld.TransformPosition(From);
		const FVector WorldTo = ToWorld.TransformPosition(AimTarget);

		FHitResult Hit;
		bHit = TraceRadius > 0.f
			? World->SweepSingleByChannel(Hit, WorldFrom, WorldTo, FQuat::Identity, Channel,
				FCollisionShape::MakeSphere(TraceRadius), Params)
			: World->LineTraceSingleByChannel(Hit, WorldFrom, WorldTo, Channel, Params);
		if (bHit)
		{
			AimTarget = ToWorld.InverseTransformPosition(Hit.ImpactPoint);
		}
	}

	if (bDebug)
	{
		DrawDebugSegment(ExecuteContext, From, AimTarget, bHit ? FLinearColor::Red : FLinearColor(0.3f, 0.7f, 1.f));
	}
}
