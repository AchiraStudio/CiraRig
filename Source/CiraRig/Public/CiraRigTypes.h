// Settings structs shared by several nodes.
#pragma once

#include "CoreMinimal.h"
#include "Rigs/RigHierarchyDefines.h"
#include "CiraRigTypes.generated.h"

UENUM(BlueprintType)
enum class ECiraLimitMode : uint8
{
	None,
	SwingTwist,
	Euler
};

UENUM(BlueprintType)
enum class ECiraLimbMode : uint8
{
	Disabled,
	// The end stays where the incoming pose put it.
	KeepInPlace,
	// The end keeps its offset from the reference element.
	KeepRelativeToReference,
	// The end is pulled onto the reference element.
	PinToReference
};

UENUM(BlueprintType)
enum class ECiraAimMode : uint8
{
	// Aim a fixed local axis of the aim element.
	LocalAxis,
	// Aim the direction that points at Reference Target in the incoming pose.
	ReferenceTarget
};

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraSpring
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bEnabled = false;

	// Oscillation frequency in Hz when undamped. Higher is snappier.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0"))
	float Strength = 4.f;

	// 1 reaches the target without overshooting.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0"))
	float Damping = 1.f;
};

// Limits described in a frame where X = forward, Y = right, Z = up.
USTRUCT(BlueprintType)
struct CIRARIG_API FCiraRotationLimit
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	ECiraLimitMode Mode = ECiraLimitMode::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	float MaxTwistDegrees = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	float MaxSwingDegrees = 90.f;

	// For the Euler ranges X is the minimum and Y the maximum, in degrees.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FVector2D PitchRange = FVector2D(-45.0, 45.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FVector2D YawRange = FVector2D(-90.0, 90.0);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FVector2D RollRange = FVector2D(-10.0, 10.0);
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

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	ECiraLimbMode Mode = ECiraLimbMode::KeepInPlace;

	// Used by the two reference modes.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Reference;
};

// How limbs behave near full extension and how much they twist.
USTRUCT(BlueprintType)
struct CIRARIG_API FCiraLimbSettings
{
	GENERATED_BODY()

	// Joint angle kept when reaching far, to avoid snapping straight.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "90"))
	float MinBendDegrees = 0.f;

	// Bend even when the incoming pose is straighter than MinBendDegrees.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bForceMinBend = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bAllowStretch = false;

	// 0 stretches only the upper segment, 1 only the lower.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "1"))
	float LowerStretchRatio = 0.5f;

	// Turn the limb about its root-to-end line to help the end rotation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "1"))
	float TwistWeight = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	float MaxTwistPositiveDegrees = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	float MaxTwistNegativeDegrees = 90.f;
};

// A limb as it was before something moved it.
USTRUCT(BlueprintType)
struct CIRARIG_API FCiraCapturedLimb
{
	GENERATED_BODY()

	UPROPERTY()
	FCiraLimb Keys;

	UPROPERTY()
	FTransform Upper;

	UPROPERTY()
	FTransform Lower;

	UPROPERTY()
	FTransform End;

	// End relative to the reference element at capture time.
	UPROPERTY()
	FTransform ReferenceOffset;
};

// Where a hand is about to go. Made by Cira Action Path for Cira Body Pull.
USTRUCT(BlueprintType)
struct CIRARIG_API FCiraAhead
{
	GENERATED_BODY()

	// Rig space.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, Output))
	FVector Point = FVector::ZeroVector;

	// How much the hips and feet head there before the hand does.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, Output))
	float Weight = 0.f;

	// The hand is on its way, so the torso drives there too.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, Output))
	bool bStriking = false;
};

// Spring state kept between evaluations.
USTRUCT()
struct CIRARIG_API FCiraSpringState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bStarted = false;

	UPROPERTY()
	FQuat Value = FQuat::Identity;

	UPROPERTY()
	FVector Velocity = FVector::ZeroVector;
};
