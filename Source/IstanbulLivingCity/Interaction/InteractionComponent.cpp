// ISTANBUL - A LIVING CITY. Original project code.

#include "Interaction/InteractionComponent.h"

#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Interaction/IstanbulInteractable.h"
#include "IstanbulLivingCity.h"
#include "TimerManager.h"

UInteractionComponent::UInteractionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UInteractionComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().SetTimer(UpdateTimer, this, &UInteractionComponent::UpdateFocus, UpdateInterval, true, FMath::FRand() * UpdateInterval);
	}
}

void UInteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(UpdateTimer);
	}
	Super::EndPlay(EndPlayReason);
}

FVector UInteractionComponent::GetViewDirection() const
{
	const AActor* Owner = GetOwner();
	if (const APawn* Pawn = Cast<APawn>(Owner))
	{
		FRotator View = Pawn->GetViewRotation();
		View.Pitch = 0.f;
		return View.Vector();
	}
	return Owner ? Owner->GetActorForwardVector() : FVector::ForwardVector;
}

void UInteractionComponent::UpdateFocus()
{
	AActor* Best = FindBestInteractable(nullptr);
	if (Best != FocusedActor.Get())
	{
		FocusedActor = Best;
		OnFocusChanged.Broadcast(Best);
	}
}

bool UInteractionComponent::TryInteractWith(TSubclassOf<UInterface> RequiredInterface)
{
	AActor* Owner = GetOwner();
	AActor* Target = FindBestInteractable(RequiredInterface);
	if (!Target || !Owner)
	{
		return false;
	}
	UE_LOG(LogIstanbul, Log, TEXT("%s interacts with %s"), *Owner->GetName(), *Target->GetName());
	IIstanbulInteractable::Execute_Interact(Target, Owner);
	UpdateFocus();
	return true;
}

AActor* UInteractionComponent::FindBestInteractable(TSubclassOf<UInterface> RequiredInterface) const
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World)
	{
		return nullptr;
	}

	const FVector Origin = Owner->GetActorLocation();

	FCollisionObjectQueryParams ObjectParams;
	ObjectParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectParams.AddObjectTypesToQuery(ECC_WorldDynamic);
	ObjectParams.AddObjectTypesToQuery(ECC_PhysicsBody);
	ObjectParams.AddObjectTypesToQuery(ECC_Pawn);
	ObjectParams.AddObjectTypesToQuery(ECC_Vehicle);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(IstanbulInteraction), false, Owner);

	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Origin, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(InteractionRadius), QueryParams);

	const FVector ViewDir = GetViewDirection();
	AActor* Best = nullptr;
	float BestScore = -FLT_MAX;

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Candidate = Overlap.GetActor();
		if (!Candidate || Candidate == Owner || !Candidate->Implements<UIstanbulInteractable>())
		{
			continue;
		}
		if (RequiredInterface && !Candidate->GetClass()->ImplementsInterface(RequiredInterface))
		{
			continue;
		}
		if (!IIstanbulInteractable::Execute_CanInteract(Candidate, Owner))
		{
			continue;
		}

		FVector ToTarget = Candidate->GetActorLocation() - Origin;
		const float Distance = ToTarget.Size();
		ToTarget.Z = 0.f;
		const float Facing = ToTarget.IsNearlyZero() ? 1.f : FVector::DotProduct(ViewDir, ToTarget.GetSafeNormal());
		if (Facing < MinFacingDot)
		{
			continue;
		}

		// Prefer targets that are in front and close.
		const float Score = Facing * 2.f - Distance / InteractionRadius;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}

	return Best;
}

bool UInteractionComponent::TryInteract()
{
	UpdateFocus();

	AActor* Target = FocusedActor.Get();
	AActor* Owner = GetOwner();
	if (!Target || !Owner || !IIstanbulInteractable::Execute_CanInteract(Target, Owner))
	{
		return false;
	}

	UE_LOG(LogIstanbul, Log, TEXT("%s interacts with %s"), *Owner->GetName(), *Target->GetName());
	IIstanbulInteractable::Execute_Interact(Target, Owner);
	UpdateFocus();
	return true;
}

FText UInteractionComponent::GetFocusPrompt() const
{
	AActor* Target = FocusedActor.Get();
	if (!Target)
	{
		return FText::GetEmpty();
	}
	return IIstanbulInteractable::Execute_GetInteractionPrompt(Target, GetOwner());
}
