// Helper nodes: eyes, blend toggle, limb and item placement, smoothed rotation.
#pragma once

#include "CoreMinimal.h"
#include "Units/RigUnit.h"
#include "CiraRigTypes.h"
#include "CiraHelperUnits.generated.h"

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraEye
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Element;

	// The eye's forward direction in its own space.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FVector Axis = FVector(0.0, 1.0, 0.0);
};

// Points the eyes at a target, with optional small gaze jumps.
USTRUCT(meta = (DisplayName = "Cira Aim Eyes", Category = "CiraRig", Keywords = "Eyes,Look,Saccade"))
struct CIRARIG_API FRigUnit_CiraAimEyes : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input, ExpandByDefault))
	TArray<FCiraEye> Eyes;

	UPROPERTY(meta = (Input))
	FVector Target = FVector(0.0, 500.0, 165.0);

	UPROPERTY(meta = (Input))
	float MinDistance = 15.f;

	UPROPERTY(meta = (Input))
	float MaxAngleDegrees = 35.f;

	// Limit the shared target so both eyes always meet at one point.
	UPROPERTY(meta = (Input))
	bool bKeepEyesFocused = true;

	// Whether eyelids and other children follow the eye.
	UPROPERTY(meta = (Input))
	bool bPropagateToChildren = true;

	UPROPERTY(meta = (Input))
	bool bSaccades = true;

	UPROPERTY(meta = (Input))
	int32 SaccadeSeed = 1;

	// Shortest and longest time between jumps, in seconds.
	UPROPERTY(meta = (Input))
	FVector2D SaccadeInterval = FVector2D(0.4, 2.0);

	UPROPERTY(meta = (Input))
	float SaccadePitchDegrees = 1.5f;

	UPROPERTY(meta = (Input))
	float SaccadeYawDegrees = 2.5f;

	UPROPERTY(meta = (Input))
	FCiraSpring Smoothing;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	UPROPERTY(transient)
	TArray<FCiraSpringState> Springs;

	UPROPERTY(transient)
	int32 Random = 0;

	UPROPERTY(transient)
	double TimeLeft = 0.0;

	// X is pitch, Y is yaw.
	UPROPERTY(transient)
	FVector2D Jump = FVector2D::ZeroVector;
};

// Turns a bool into a weight that eases in and out.
USTRUCT(meta = (DisplayName = "Cira Smooth Toggle", Category = "CiraRig", Keywords = "Blend,Weight,Bool"))
struct CIRARIG_API FRigUnit_CiraSmoothToggle : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	bool bOn = false;

	UPROPERTY(meta = (Input))
	float SpeedUp = 10.f;

	UPROPERTY(meta = (Input))
	float SpeedDown = 5.f;

	UPROPERTY(meta = (Output))
	float Weight = 0.f;

	UPROPERTY(transient)
	double Alpha = 0.0;
};

// Bends a limb so that an effector on it matches a transform.
USTRUCT(meta = (DisplayName = "Cira Adjust Limb", Category = "CiraRig", Keywords = "IK,Arm,Leg"))
struct CIRARIG_API FRigUnit_CiraAdjustLimb : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input, ExpandByDefault))
	FCiraLimb Limb;

	// The element to place. Unset means the limb's end; it may also be a child of it.
	UPROPERTY(meta = (Input))
	FRigElementKey Effector;

	UPROPERTY(meta = (Input))
	FTransform DesiredEffector;

	UPROPERTY(meta = (Input))
	FCiraLimbSettings Settings;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;
};

// Records limbs. Put it before the nodes that move the body.
USTRUCT(meta = (DisplayName = "Cira Capture Limbs", Category = "CiraRig", Keywords = "Preserve,Hand,Foot"))
struct CIRARIG_API FRigUnit_CiraCaptureLimbs : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input, ExpandByDefault))
	TArray<FCiraLimb> Limbs;

	UPROPERTY(meta = (Output))
	TArray<FCiraCapturedLimb> Captured;
};

// Brings captured limbs back. Put it after the nodes that move the body.
USTRUCT(meta = (DisplayName = "Cira Restore Limbs", Category = "CiraRig", Keywords = "Preserve,Hand,Foot"))
struct CIRARIG_API FRigUnit_CiraRestoreLimbs : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	TArray<FCiraCapturedLimb> Captured;

	UPROPERTY(meta = (Input))
	FCiraLimbSettings Settings;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;
};

// Records one element, such as a holstered prop.
USTRUCT(meta = (DisplayName = "Cira Capture Item", Category = "CiraRig", Keywords = "Preserve,Prop"))
struct CIRARIG_API FRigUnit_CiraCaptureItem : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey Item;

	UPROPERTY(meta = (Input))
	ECiraLimbMode Mode = ECiraLimbMode::KeepInPlace;

	UPROPERTY(meta = (Input))
	FRigElementKey Reference;

	// Global transform, or the offset from Reference in the relative mode.
	UPROPERTY(meta = (Output))
	FTransform Captured;
};

USTRUCT(meta = (DisplayName = "Cira Restore Item", Category = "CiraRig", Keywords = "Preserve,Prop"))
struct CIRARIG_API FRigUnit_CiraRestoreItem : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey Item;

	UPROPERTY(meta = (Input))
	ECiraLimbMode Mode = ECiraLimbMode::KeepInPlace;

	UPROPERTY(meta = (Input))
	FRigElementKey Reference;

	UPROPERTY(meta = (Input))
	FTransform Captured;

	UPROPERTY(meta = (Input))
	bool bPropagateToChildren = true;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;
};

// A smoothed rotation offset that never leaves its limits, even while moving.
USTRUCT(meta = (DisplayName = "Cira Spring Rotation Clamped", Category = "CiraRig", Keywords = "Spring,Smooth,Limit"))
struct CIRARIG_API FRigUnit_CiraSpringRotation : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	// Rotation the offset is applied to. Its changes are followed immediately.
	UPROPERTY(meta = (Input))
	FQuat BaseRotation = FQuat::Identity;

	UPROPERTY(meta = (Input))
	FQuat LocalOffset = FQuat::Identity;

	UPROPERTY(meta = (Input))
	FCiraRotationLimit Limit;

	UPROPERTY(meta = (Input))
	FCiraSpring Smoothing;

	UPROPERTY(meta = (Output))
	FQuat Result = FQuat::Identity;

	UPROPERTY(transient)
	bool bStarted = false;

	UPROPERTY(transient)
	FVector Values = FVector::ZeroVector;

	UPROPERTY(transient)
	FVector Velocities = FVector::ZeroVector;
};
