// Aim nodes. The math lives in CiraCore/; these only move data in and out.
#pragma once

#include "CoreMinimal.h"
#include "Units/RigUnit.h"
#include "CiraRigTypes.h"
#include "CiraRigUnits.generated.h"

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraAimBone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Bone;

	// Share of the remaining correction this bone takes. Use 1 on the last bone.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Fraction = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "180"))
	float MaxAngleDegrees = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "1"))
	float UprightWeight = 1.f;

	// Optional extra limit, described in the node's Limit Frame.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FCiraRotationLimit Limit;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FCiraSpring Smoothing;
};

// Keeps an aim target inside a yaw/pitch range.
USTRUCT(meta = (DisplayName = "Cira Clamp Aim Target", Category = "CiraRig", Keywords = "Aim,Look,Limit"))
struct CIRARIG_API FRigUnit_CiraClampAimTarget : public FRigUnit
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	FVector Target = FVector::ZeroVector;

	// Origin and forward (X) of the allowed range, in rig space.
	UPROPERTY(meta = (Input))
	FTransform Space = FTransform(FRotator(0.0, 90.0, 0.0), FVector(0.0, 0.0, 150.0));

	// X is the minimum, Y the maximum.
	UPROPERTY(meta = (Input))
	FVector2D YawRange = FVector2D(-110.0, 110.0);

	UPROPERTY(meta = (Input))
	FVector2D PitchRange = FVector2D(-60.0, 60.0);

	UPROPERTY(meta = (Input))
	float HysteresisDegrees = 150.f;

	UPROPERTY(meta = (Input))
	bool bReset = false;

	// Ignore Target and sweep around the allowed range, to preview the limits.
	UPROPERTY(meta = (Input))
	bool bDemoMode = false;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	UPROPERTY(meta = (Output))
	FVector Result = FVector::ZeroVector;

	// State kept between evaluations.
	UPROPERTY(transient)
	int32 Side = 0;
};

// Rotates a bone chain so the aim element points at the target.
USTRUCT(meta = (DisplayName = "Cira Aim Chain", Category = "CiraRig", Keywords = "Aim,Look,Spine"))
struct CIRARIG_API FRigUnit_CiraAimChain : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	FVector Target = FVector(0.0, 500.0, 150.0);

	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey AimElement;

	UPROPERTY(meta = (Input))
	FVector AimOffset = FVector::ZeroVector;

	UPROPERTY(meta = (Input))
	ECiraAimMode AimMode = ECiraAimMode::LocalAxis;

	UPROPERTY(meta = (Input))
	FVector AimAxis = FVector(0.0, 1.0, 0.0);

	// Rig-space point used by the Reference Target aim mode.
	UPROPERTY(meta = (Input))
	FVector ReferenceTarget = FVector(0.0, 100.0, 165.0);

	// Parent first.
	UPROPERTY(meta = (Input, ExpandByDefault))
	TArray<FCiraAimBone> Bones;

	// Frame of the per-bone limits. The default suits a character facing +Y.
	UPROPERTY(meta = (Input))
	FRotator LimitFrame = FRotator(0.0, 90.0, 0.0);

	// Limbs to restore after aiming, normally the legs.
	UPROPERTY(meta = (Input))
	TArray<FCiraLimb> Limbs;

	UPROPERTY(meta = (Input))
	FCiraLimbSettings LimbSettings;

	UPROPERTY(meta = (Input))
	FVector WorldUp = FVector(0.0, 0.0, 1.0);

	UPROPERTY(meta = (Input))
	float UprightFadeDegrees = 20.f;

	// Above 0 holds the correction from when it left 0, so reload or recoil animation shows.
	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float AimLockWeight = 0.f;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	UPROPERTY(meta = (Output))
	float AimErrorDegrees = 0.f;

	// State kept between evaluations.
	UPROPERTY(transient)
	TArray<FCiraSpringState> Springs;

	UPROPERTY(transient)
	TArray<FQuat> LockedDeltas;
};
