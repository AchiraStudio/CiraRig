// Reload and melee nodes. The math lives in CiraCore/CiraAction.h.
#pragma once

#include "CoreMinimal.h"
#include "Units/RigUnit.h"
#include "CiraRigTypes.h"
#include "CiraActionUnits.generated.h"

UENUM(BlueprintType)
enum class ECiraKeyArrive : uint8
{
	// Comes to rest at the key.
	Settle,
	// Passes through without stopping.
	Flow,
	// Arrives at high speed, for hits and for slamming things in.
	Strike
};

UENUM(BlueprintType)
enum class ECiraMeleeStyle : uint8
{
	Jab,
	Hook,
	Overhead,
	Thrust
};

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraActionKey
{
	GENERATED_BODY()

	// Shows up as Current Key while the hand is between this key and the next.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FName Name;

	// Seconds from the start. Keep the keys in order.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	float Time = 0.f;

	// What the key is attached to. Unset means the hand's place in the animation.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FRigElementKey Space;

	// Where the hand is, relative to Space.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FTransform Offset;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	ECiraKeyArrive Arrive = ECiraKeyArrive::Settle;

	// Bows the way to this key outwards, in rig space.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	FVector Arc = FVector::ZeroVector;

	// Leave the hand's rotation to the animation instead of using Offset.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bAnimatedRotation = true;

	// The item is in the hand from this key to the next.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bHold = false;

	// Go to the node's Hit Target when it has one.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig", meta = (Input))
	bool bUseHitTarget = false;
};

// Runs a clock from 0 to Duration each time Play turns on.
USTRUCT(meta = (DisplayName = "Cira Action Timer", Category = "CiraRig", Keywords = "Reload,Melee,Play"))
struct CIRARIG_API FRigUnit_CiraActionTimer : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	bool bPlay = false;

	UPROPERTY(meta = (Input))
	float Duration = 2.f;

	UPROPERTY(meta = (Input))
	float Speed = 1.f;

	// Start over at the end while Play is on. Useful while tuning.
	UPROPERTY(meta = (Input))
	bool bLoop = false;

	UPROPERTY(meta = (Output))
	float Time = 0.f;

	UPROPERTY(meta = (Output))
	bool bActive = false;

	UPROPERTY(transient)
	bool bWasPlaying = false;

	UPROPERTY(transient)
	bool bRunning = false;

	UPROPERTY(transient)
	double Clock = 0.0;
};

// Moves a hand through a list of keys. Feed Target and Weight to Cira Body Pull.
USTRUCT(meta = (DisplayName = "Cira Action Path", Category = "CiraRig", Keywords = "Reload,Melee,Hand,Keys"))
struct CIRARIG_API FRigUnit_CiraActionPath : public FRigUnitMutable
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey Hand = FRigElementKey(TEXT("hand_l"), ERigElementType::Bone);

	UPROPERTY(meta = (Input))
	TArray<FCiraActionKey> Keys;

	UPROPERTY(meta = (Input))
	bool bActive = true;

	UPROPERTY(meta = (Input))
	float Time = 0.f;

	// Rig-space point to strike, for keys with Use Hit Target.
	UPROPERTY(meta = (Input))
	FVector HitTarget = FVector::ZeroVector;

	UPROPERTY(meta = (Input))
	bool bHasHitTarget = false;

	UPROPERTY(meta = (Input))
	bool bDebug = false;

	UPROPERTY(meta = (Output))
	FTransform Target;

	// 1 while the path runs, otherwise 0.
	UPROPERTY(meta = (Output))
	float Weight = 0.f;

	// The coming hit, for the Ahead inputs of Cira Body Pull.
	UPROPERTY(meta = (Output))
	FCiraAhead Ahead;

	UPROPERTY(meta = (Output))
	FName CurrentKey;

	UPROPERTY(meta = (Output))
	bool bHolding = false;

	UPROPERTY(meta = (Output))
	bool bFinished = false;
};

// Builds the keys of a magazine reload.
USTRUCT(meta = (DisplayName = "Cira Reload Keys", Category = "CiraRig", Keywords = "Reload,Magazine,Preset"))
struct CIRARIG_API FRigUnit_CiraReloadKeys : public FRigUnit
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	// The place on the weapon where the magazine sits. Not the magazine itself, which
	// moves with the hand.
	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey MagazineWell;

	// Hand relative to the well when gripping a seated magazine.
	UPROPERTY(meta = (Input))
	FTransform MagazineGrip;

	// Added to the grip, in the well's space, when the magazine is clear of the weapon.
	UPROPERTY(meta = (Input))
	FVector PullOut = FVector(0.0, 0.0, -15.0);

	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey Pouch = FRigElementKey(TEXT("pelvis"), ERigElementType::Bone);

	UPROPERTY(meta = (Input))
	FTransform PouchGrip;

	// Leave unset to skip the bolt.
	UPROPERTY(meta = (Input, ExpandByDefault))
	FRigElementKey Bolt;

	UPROPERTY(meta = (Input))
	FTransform BoltGrip;

	// Bolt travel in the bolt's space.
	UPROPERTY(meta = (Input))
	FVector BoltPull = FVector(-7.0, 0.0, 0.0);

	// Use the grips' rotations instead of the animated hand rotation.
	UPROPERTY(meta = (Input))
	bool bUseGripRotation = false;

	UPROPERTY(meta = (Input))
	float Duration = 2.f;

	UPROPERTY(meta = (Input))
	FRotator Facing = FRotator(0.0, 90.0, 0.0);

	UPROPERTY(meta = (Output))
	TArray<FCiraActionKey> Keys;
};

// Builds the keys of a melee attack.
USTRUCT(meta = (DisplayName = "Cira Melee Keys", Category = "CiraRig", Keywords = "Melee,Punch,Knife,Preset"))
struct CIRARIG_API FRigUnit_CiraMeleeKeys : public FRigUnit
{
	GENERATED_BODY()

	RIGVM_METHOD()
	virtual void Execute() override;

	UPROPERTY(meta = (Input))
	ECiraMeleeStyle Style = ECiraMeleeStyle::Jab;

	UPROPERTY(meta = (Input))
	bool bLeftHand = false;

	// The attack is described around this bone.
	UPROPERTY(meta = (Input))
	FRigElementKey Chest = FRigElementKey(TEXT("spine_05"), ERigElementType::Bone);

	// Reach when there is no hit target, in centimetres.
	UPROPERTY(meta = (Input))
	float Range = 60.f;

	UPROPERTY(meta = (Input))
	float WindUp = 0.22f;

	UPROPERTY(meta = (Input))
	float Strike = 0.1f;

	UPROPERTY(meta = (Input))
	float Recover = 0.45f;

	UPROPERTY(meta = (Input))
	FRotator Facing = FRotator(0.0, 90.0, 0.0);

	UPROPERTY(meta = (Output))
	TArray<FCiraActionKey> Keys;

	// Time of contact and of the whole attack, for the timer and for damage.
	UPROPERTY(meta = (Output))
	float HitTime = 0.f;

	UPROPERTY(meta = (Output))
	float Duration = 0.f;
};
