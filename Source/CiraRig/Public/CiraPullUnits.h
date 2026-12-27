// Full-body pull node. The math lives in CiraCore/CiraBody.h.
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Units/RigUnit.h"
#include "CiraRigTypes.h"
#include "CiraCore/CiraBody.h"
#include "CiraPullUnits.generated.h"

// How much of the body is helping.
UENUM(BlueprintType)
enum class ECiraPullStage : uint8
{
	Rest,
	Arm,
	Torso,
	Hips,
	Step
};

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraPullBone
{
	GENERATED_BODY()

	FCiraPullBone() = default;
	FCiraPullBone(const FName& Name, float InShare)
		: Bone(Name, ERigElementType::Bone), Share(InShare) {}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Bone;

	// This bone's part of the torso limits, relative to the other bones.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input, ClampMin = "0"))
	float Share = 1.f;
};

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraPullLimb
{
	GENERATED_BODY()

	FCiraPullLimb() = default;
	FCiraPullLimb(const FName& InUpper, const FName& InLower, const FName& InEnd)
		: Upper(InUpper, ERigElementType::Bone), Lower(InLower, ERigElementType::Bone), End(InEnd, ERigElementType::Bone) {}

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Upper;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Lower;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey End;
};

// Angles in degrees, lengths in centimetres, times in seconds.
USTRUCT(BlueprintType)
struct CIRARIG_API FCiraPullSettings
{
	GENERATED_BODY()

	// Share of the arm length used before the torso helps.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arm", meta = (Input, ClampMin = "0.3", ClampMax = "1"))
	float ArmComfort = 0.85f;

	// Share of the arm length used before the hips and legs help.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arm", meta = (Input, ClampMin = "0.3", ClampMax = "1"))
	float ArmFull = 0.97f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Torso", meta = (Input))
	float MaxTwist = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Torso", meta = (Input))
	float MaxLean = 40.f;

	// How far the hips may sink, to reach low or to take a long stance.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float MaxCrouch = 35.f;

	// Off keeps both feet where they are: only stretch, never step.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	bool bAllowSteps = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	bool bAllowTurn = true;

	// Walk back to the character's own place once no arm is pulled.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	bool bReturnHome = true;

	// The pull may go this far off the front before the body turns.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float TurnDeadZone = 40.f;

	// The hips may shift this far before a foot moves.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float StepTrigger = 20.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float StepTurnTrigger = 30.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float MaxStep = 55.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float MaxSpeed = 350.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float StepHeight = 12.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float StepTime = 0.45f;

	// Step time when the pull is far ahead.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Legs", meta = (Input))
	float MinStepTime = 0.28f;

	// Speed of the whole body. Lower feels heavier.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel", meta = (Input))
	float BodySpeed = 1.6f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel", meta = (Input))
	float TorsoSpeed = 3.f;

	// 1 does not overshoot. Lower wobbles.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel", meta = (Input, ClampMin = "0.1"))
	float Damping = 1.f;

	// The lower back trails the chest by this much.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Feel", meta = (Input, ClampMin = "0", ClampMax = "0.9"))
	float Overlap = 0.35f;

	// Hips sway over the standing foot. For this and the next three 0 is off, 1 normal.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Human", meta = (Input, ClampMin = "0"))
	float WeightShift = 1.f;

	// Hips move against a torso lean to keep balance.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Human", meta = (Input, ClampMin = "0"))
	float Balance = 1.f;

	// Heel leaves the ground first and toes land last.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Human", meta = (Input, ClampMin = "0"))
	float FootRoll = 1.f;

	// Hands that are not pulled swing against the legs while walking.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Human", meta = (Input, ClampMin = "0"))
	float ArmSwing = 1.f;
};

// The solver's memory. The content is not reflected, so copies go through C++.
USTRUCT()
struct CIRARIG_API FCiraPullState
{
	GENERATED_BODY()

	cira::BodyState Core;
};

template <>
struct TStructOpsTypeTraits<FCiraPullState> : public TStructOpsTypeTraitsBase2<FCiraPullState>
{
	enum { WithCopy = true };
};

// Pull a hand and the body follows: arm, torso, hips and legs, then steps.
USTRUCT(meta = (DisplayName = "Cira Body Pull", Category = "CiraRig", Keywords = "IK,Full Body,Drag,Reach,Walk,Step"))
struct CIRARIG_API FRigUnit_CiraBodyPull : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	// Where the hands are pulled to, in rig space.
	UPROPERTY(meta = (Input))
	FTransform RightTarget;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float RightWeight = 0.f;

	UPROPERTY(meta = (Input))
	FTransform LeftTarget;

	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float LeftWeight = 0.f;

	// Where a hand is about to go, from Cira Action Path. Lets the feet start early.
	UPROPERTY(meta = (Input))
	FCiraAhead RightAhead;

	UPROPERTY(meta = (Input))
	FCiraAhead LeftAhead;

	// Whether the hands also take the targets' rotation.
	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float HandRotationWeight = 1.f;

	UPROPERTY(meta = (Input))
	FCiraPullSettings Settings;

	// Bone names default to the UE5 mannequin.
	UPROPERTY(meta = (Input))
	FRigElementKey Pelvis = FRigElementKey(TEXT("pelvis"), ERigElementType::Bone);

	// Parent first, at most 8.
	UPROPERTY(meta = (Input))
	TArray<FCiraPullBone> Spine = {
		FCiraPullBone(TEXT("spine_01"), 1.f), FCiraPullBone(TEXT("spine_02"), 1.f), FCiraPullBone(TEXT("spine_03"), 1.f),
		FCiraPullBone(TEXT("spine_04"), 0.7f), FCiraPullBone(TEXT("spine_05"), 0.7f) };

	UPROPERTY(meta = (Input))
	FCiraPullLimb RightArm = FCiraPullLimb(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"));

	UPROPERTY(meta = (Input))
	FCiraPullLimb LeftArm = FCiraPullLimb(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"));

	// Two to four legs.
	UPROPERTY(meta = (Input))
	TArray<FCiraPullLimb> Legs = {
		FCiraPullLimb(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l")),
		FCiraPullLimb(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r")) };

	// Turns X into the character's forward. The default suits a character facing +Y.
	UPROPERTY(meta = (Input))
	FRotator Facing = FRotator(0.0, 90.0, 0.0);

	// Find the floor under each step. Off steps on the plane of the character's root.
	UPROPERTY(meta = (Input))
	bool bTraceGround = true;

	UPROPERTY(meta = (Input))
	TEnumAsByte<ECollisionChannel> GroundChannel = ECC_Visibility;

	// 0 forgets the walk, so set it to 0 while normal locomotion plays.
	UPROPERTY(meta = (Input, ClampMin = "0", ClampMax = "1"))
	float Weight = 1.f;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	// How far the body has walked away from the root, in rig space. Also written to the
	// curves CiraWalkX, CiraWalkY and CiraWalkYaw if the rig has them.
	UPROPERTY(meta = (Output))
	FVector WalkOffset = FVector::ZeroVector;

	UPROPERTY(meta = (Output))
	float WalkYaw = 0.f;

	UPROPERTY(meta = (Output))
	ECiraPullStage Stage = ECiraPullStage::Rest;

	UPROPERTY(transient)
	FCiraPullState State;
};
