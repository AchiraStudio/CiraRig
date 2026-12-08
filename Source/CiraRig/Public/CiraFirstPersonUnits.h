// First-person nodes: camera effects, matching the body to the camera, and the aim trace.
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Units/RigUnit.h"
#include "CiraRigTypes.h"
#include "CiraFirstPersonUnits.generated.h"

// Defaults match CiraCore/CiraView.h.
USTRUCT(BlueprintType)
struct CIRARIG_API FCiraCameraSettings
{
	GENERATED_BODY()

	// Spring on the camera position (crouching, steps). 0 turns it off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Smoothing", meta = (Input))
	float SmoothingStrength = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Smoothing", meta = (Input))
	float SmoothingDamping = 1.f;

	// How far the camera moves forward and up when looking down.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LookingDown", meta = (Input))
	float CompensationForward = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LookingDown", meta = (Input))
	float CompensationUp = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LookingDown", meta = (Input))
	float CompensationStartPitch = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LookingDown", meta = (Input))
	float CompensationFullPitch = 80.f;

	// Seconds for two steps. Match your walk cycle.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HeadBob", meta = (Input))
	float StridePeriod = 0.7f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HeadBob", meta = (Input))
	float BobMinSpeed = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HeadBob", meta = (Input))
	float BobMaxSpeed = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HeadBob", meta = (Input))
	float BobVertical = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HeadBob", meta = (Input))
	float BobHorizontal = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HeadBob", meta = (Input))
	float BobPitch = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "HeadBob", meta = (Input))
	float BobRoll = 0.3f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IdleSway", meta = (Input))
	float SwayFrequency = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IdleSway", meta = (Input))
	float SwayVertical = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IdleSway", meta = (Input))
	float SwayPitch = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IdleSway", meta = (Input))
	float SwayYaw = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IdleSway", meta = (Input))
	float SwayFadeSpeed = 150.f;

	// Falling speed needed for a dip, and the speed that gives the deepest one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LandingDip", meta = (Input))
	float LandingMinSpeed = 200.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LandingDip", meta = (Input))
	float LandingMaxSpeed = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LandingDip", meta = (Input))
	float LandingMinDip = 2.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LandingDip", meta = (Input))
	float LandingMaxDip = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "LandingDip", meta = (Input))
	float LandingPeakTime = 0.12f;
};

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraCameraCollision
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bEnabled = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	float Radius = 8.f;

	// A point inside the character, in rig space, for the second sweep.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FVector SafeOrigin = FVector::ZeroVector;

	// 0 uses the safe origin's height, 1 the camera's height.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "1"))
	float CameraHeightFraction = 0.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	TEnumAsByte<ECollisionChannel> Channel = ECC_Camera;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bIgnorePawns = true;
};

// Mirrors cira::CameraState so that it survives between evaluations.
USTRUCT()
struct CIRARIG_API FCiraCameraState
{
	GENERATED_BODY()

	UPROPERTY()
	bool bStarted = false;

	UPROPERTY()
	FVector SmoothedPosition = FVector::ZeroVector;

	UPROPERTY()
	FVector SmoothedVelocity = FVector::ZeroVector;

	UPROPERTY()
	double StridePhase = 0.0;

	UPROPERTY()
	double BobIntensity = 0.0;

	UPROPERTY()
	double SwayTime = 0.0;

	UPROPERTY()
	double SwayIntensity = 0.0;

	UPROPERTY()
	bool bWasInAir = false;

	UPROPERTY()
	double FallSpeed = 0.0;

	// X is the age of a landing, Y its depth.
	UPROPERTY()
	TArray<FVector2D> Landings;
};

// Adds bob, sway, landing dip, smoothing and wall collision to the raw view.
USTRUCT(meta = (DisplayName = "Cira First Person Camera", Category = "CiraRig", Keywords = "FPS,Camera,Bob"))
struct CIRARIG_API FRigUnit_CiraFirstPersonCamera : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	// The raw view in rig space: eye position and look direction (X forward).
	UPROPERTY(meta = (Input))
	FTransform InputCamera = FTransform(FRotator(0.0, 90.0, 0.0), FVector(0.0, 10.0, 165.0));

	UPROPERTY(meta = (Input))
	float HorizontalSpeed = 0.f;

	UPROPERTY(meta = (Input))
	float VerticalSpeed = 0.f;

	UPROPERTY(meta = (Input))
	bool bInAir = false;

	UPROPERTY(meta = (Input))
	FCiraCameraSettings Settings;

	UPROPERTY(meta = (Input))
	FCiraCameraCollision Collision;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	UPROPERTY(meta = (Output))
	FTransform OutputCamera;

	UPROPERTY(transient)
	FCiraCameraState State;
};

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraViewBone
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Bone;

	// Share of the remaining rotation. The last bone always takes all of it.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Fraction = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0", ClampMax = "180"))
	float MaxAngleDegrees = 25.f;
};

// Bends and moves the body so that the camera point on it matches the wanted view.
USTRUCT(meta = (DisplayName = "Cira First Person View", Category = "CiraRig", Keywords = "FPS,Camera,Body"))
struct CIRARIG_API FRigUnit_CiraFirstPersonView : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	FTransform DesiredCamera = FTransform(FRotator(0.0, 90.0, 0.0), FVector(0.0, 10.0, 165.0));

	// A camera socket/null under the head, or the head itself with Camera Offset.
	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey CameraElement;

	// Camera relative to Camera Element. Its X must point forward and Z up.
	UPROPERTY(meta = (Input))
	FTransform CameraOffset = FTransform::Identity;

	// Parent first, usually pelvis to head.
	UPROPERTY(meta = (Input, ExpandByDefault))
	TArray<FCiraViewBone> Bones;

	// How far the whole body may shift to reach the camera position.
	UPROPERTY(meta = (Input))
	float MaxBodyOffset = 60.f;

	UPROPERTY(meta = (Input))
	TArray<FCiraLimb> Limbs;

	UPROPERTY(meta = (Input))
	FCiraLimbSettings LimbSettings;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	// Where the camera point ended up.
	UPROPERTY(meta = (Output))
	FTransform FinalCamera;

	UPROPERTY(meta = (Output))
	float PositionError = 0.f;
};

// Finds what the camera is looking at, for use as an aim target.
USTRUCT(meta = (DisplayName = "Cira First Person Aim Target", Category = "CiraRig", Keywords = "FPS,Aim,Trace"))
struct CIRARIG_API FRigUnit_CiraFirstPersonAimTarget : public FRigUnit
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	FTransform Camera = FTransform(FRotator(0.0, 90.0, 0.0), FVector(0.0, 10.0, 165.0));

	UPROPERTY(meta = (Input))
	FVector LocalAxis = FVector(1.0, 0.0, 0.0);

	UPROPERTY(meta = (Input))
	float StartDistance = 20.f;

	UPROPERTY(meta = (Input))
	float MaxDistance = 5000.f;

	// 0 traces a line instead of a sphere.
	UPROPERTY(meta = (Input))
	float TraceRadius = 0.f;

	UPROPERTY(meta = (Input))
	TEnumAsByte<ECollisionChannel> Channel = ECC_Visibility;

	UPROPERTY(meta = (Input))
	bool bTraceComplex = false;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	UPROPERTY(meta = (Output))
	FVector AimTarget = FVector::ZeroVector;

	UPROPERTY(meta = (Output))
	bool bHit = false;
};
