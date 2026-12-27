// Blueprint functions that feed the rig. Call them on the game thread.
#pragma once

#include "CoreMinimal.h"
#include "Engine/EngineTypes.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CiraRigLibrary.generated.h"

class APawn;

USTRUCT(BlueprintType)
struct CIRARIG_API FCiraFocalSettings
{
	GENERATED_BODY()

	// Sockets or bones tried, in order, on the actor an AI is focusing.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig")
	TArray<FName> FocusSockets = { TEXT("pov"), TEXT("camera"), TEXT("head") };

	// Look a player in the camera if it is this close to the chosen socket. 0 = off.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig")
	float CameraSnapDistance = 50.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig")
	TEnumAsByte<ECollisionChannel> TraceChannel = ECC_Visibility;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig")
	float TraceDistance = 10000.f;

	// Used for pawns without a player or AI focus.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig")
	float DistanceInFront = 500.f;

	// Used when there is no pawn, as in the editor preview.
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "CiraRig")
	FVector PreviewPoint = FVector(0.0, 500.0, 165.0);
};

class USkeletalMeshComponent;

UCLASS()
class CIRARIG_API UCiraRigLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	// World-space point the pawn should look or aim at.
	UFUNCTION(BlueprintPure, Category = "CiraRig", meta = (AutoCreateRefTerm = "Settings"))
	static FVector GetFocalPoint(const APawn* Pawn, const FCiraFocalSettings& Settings);

	// World-space eye position and look direction: the input for first person.
	UFUNCTION(BlueprintPure, Category = "CiraRig", meta = (AutoCreateRefTerm = "PreviewTransform"))
	static FTransform GetPawnViewTransform(const APawn* Pawn, const FTransform& PreviewTransform);

	// Sets control rotation to the camera's pitch and yaw. Call it just before an
	// animation-driven camera blends out.
	UFUNCTION(BlueprintCallable, Category = "CiraRig")
	static void SyncControlRotationToPlayerView(APawn* Pawn);

	// Moves the pawn to where Cira Body Pull has walked its body, using the curves
	// CiraWalkX, CiraWalkY and CiraWalkYaw. Call it every tick while pulling. The feet
	// stay planted because the node works in world space. Returns the distance moved.
	UFUNCTION(BlueprintCallable, Category = "CiraRig")
	static float ApplyBodyWalk(APawn* Pawn, USkeletalMeshComponent* Mesh);
};
