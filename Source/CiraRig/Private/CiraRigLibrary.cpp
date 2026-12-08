#include "CiraRigLibrary.h"

#include "AIController.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

#include UE_INLINE_GENERATED_CPP_BY_NAME(CiraRigLibrary)

namespace CiraLibraryPrivate
{
	// First matching socket or bone on any skeletal mesh of the actor.
	static bool FindFocusSocket(const AActor* Actor, const TArray<FName>& Names, FVector& Out)
	{
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
		for (const FName& Name : Names)
		{
			for (const USkeletalMeshComponent* Mesh : Meshes)
			{
				if (Mesh->DoesSocketExist(Name))
				{
					Out = Mesh->GetSocketLocation(Name);
					return true;
				}
			}
		}
		return false;
	}
}

FVector UCiraRigLibrary::GetFocalPoint(const APawn* Pawn, const FCiraFocalSettings& Settings)
{
	if (!Pawn)
	{
		return Settings.PreviewPoint;
	}

	if (const AAIController* AI = Cast<AAIController>(Pawn->GetController()))
	{
		if (const AActor* Focus = AI->GetFocusActor())
		{
			FVector Point;
			if (CiraLibraryPrivate::FindFocusSocket(Focus, Settings.FocusSockets, Point))
			{
				const APawn* Other = Cast<APawn>(Focus);
				const APlayerController* Player = Other ? Cast<APlayerController>(Other->GetController()) : nullptr;
				if (Player && Player->PlayerCameraManager && Settings.CameraSnapDistance > 0.f)
				{
					const FVector Camera = Player->PlayerCameraManager->GetCameraLocation();
					if (FVector::Distance(Camera, Point) <= Settings.CameraSnapDistance)
					{
						return Camera;
					}
				}
				return Point;
			}
		}
		const FVector Focal = AI->GetFocalPoint();
		if (FAISystem::IsValidLocation(Focal))
		{
			return Focal;
		}
	}
	else if (const APlayerController* Player = Cast<APlayerController>(Pawn->GetController()))
	{
		FVector Location;
		FRotator Rotation;
		Player->GetPlayerViewPoint(Location, Rotation);
		const FVector Direction = Rotation.Vector();

		// Start level with the character so a third-person camera does not pick up
		// things behind it.
		const double Skip = FMath::Max(0.0, FVector::DotProduct(Pawn->GetActorLocation() - Location, Direction));
		const FVector From = Location + Direction * Skip;
		const FVector To = Location + Direction * (Skip + Settings.TraceDistance);

		if (const UWorld* World = Pawn->GetWorld())
		{
			FCollisionQueryParams Params(SCENE_QUERY_STAT(CiraFocalPoint), false, Pawn);
			TArray<AActor*> Attached;
			Pawn->GetAttachedActors(Attached, true, true);
			Params.AddIgnoredActors(Attached);

			FHitResult Hit;
			if (World->LineTraceSingleByChannel(Hit, From, To, Settings.TraceChannel, Params))
			{
				return Hit.ImpactPoint;
			}
		}
		return To;
	}

	FVector Eyes;
	FRotator View;
	Pawn->GetActorEyesViewPoint(Eyes, View);
	return Eyes + View.Vector() * Settings.DistanceInFront;
}

FTransform UCiraRigLibrary::GetPawnViewTransform(const APawn* Pawn, const FTransform& PreviewTransform)
{
	if (!Pawn)
	{
		return PreviewTransform;
	}
	FVector Location;
	FRotator Rotation;
	Pawn->GetActorEyesViewPoint(Location, Rotation);
	return FTransform(Rotation, Location);
}

void UCiraRigLibrary::SyncControlRotationToPlayerView(APawn* Pawn)
{
	APlayerController* Player = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!Player)
	{
		return;
	}
	FVector Location;
	FRotator Rotation;
	Player->GetPlayerViewPoint(Location, Rotation);
	Rotation.Roll = 0.0;
	Player->SetControlRotation(Rotation);
}
