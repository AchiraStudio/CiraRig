// Control Rig nodes. The math lives in CiraCore/; these only move data in and out.
#pragma once

#include "CoreMinimal.h"
#include "Units/RigUnit.h"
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

	// Seconds to cover half the remaining distance. 0 is instant.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0"))
	float SmoothingHalfLife = 0.f;
};

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraLimb
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Upper;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Lower;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey End;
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
	FVector AimAxis = FVector(0.0, 1.0, 0.0);

	// Parent first.
	UPROPERTY(meta = (Input, ExpandByDefault))
	TArray<FCiraAimBone> Bones;

	// Limbs whose end stays where the incoming pose put it, normally the legs.
	UPROPERTY(meta = (Input))
	TArray<FCiraLimb> Limbs;

	UPROPERTY(meta = (Input))
	FVector WorldUp = FVector(0.0, 0.0, 1.0);

	UPROPERTY(meta = (Input))
	float UprightFadeDegrees = 20.f;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;

	UPROPERTY(meta = (Output))
	float AimErrorDegrees = 0.f;

	// State kept between evaluations.
	UPROPERTY(transient)
	TArray<FQuat> SmoothedDeltas;
};
