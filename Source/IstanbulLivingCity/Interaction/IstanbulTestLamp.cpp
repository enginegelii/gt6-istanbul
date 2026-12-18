// ISTANBUL - A LIVING CITY. Original project code.

#include "Interaction/IstanbulTestLamp.h"

#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "IstanbulLivingCity.h"
#include "UObject/ConstructorHelpers.h"

#define LOCTEXT_NAMESPACE "IstanbulTestLamp"

AIstanbulTestLamp::AIstanbulTestLamp()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	Pole = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Pole"));
	RootComponent = Pole;
	if (CylinderMesh.Succeeded())
	{
		Pole->SetStaticMesh(CylinderMesh.Object);
	}
	// Engine cylinder is 100 x 100 x 100 cm centred on its origin: make a 12 cm x 300 cm pole.
	Pole->SetRelativeScale3D(FVector(0.12f, 0.12f, 3.0f));
	Pole->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);

	Head = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Head"));
	Head->SetupAttachment(Pole);
	if (SphereMesh.Succeeded())
	{
		Head->SetStaticMesh(SphereMesh.Object);
	}
	Head->SetUsingAbsoluteScale(true);
	Head->SetWorldScale3D(FVector(0.35f));
	Head->SetRelativeLocation(FVector(0.f, 0.f, 55.f));
	Head->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Head);
	Light->SetUsingAbsoluteScale(true);
	Light->SetLightColor(FLinearColor(1.f, 0.78f, 0.52f));
	Light->SetAttenuationRadius(1200.f);
	Light->SetIntensityUnits(ELightUnits::Candelas);
}

void AIstanbulTestLamp::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyState();
}

FText AIstanbulTestLamp::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return bIsOn ? LOCTEXT("TurnOff", "Lambayı söndür") : LOCTEXT("TurnOn", "Lambayı yak");
}

bool AIstanbulTestLamp::CanInteract_Implementation(AActor* Interactor) const
{
	return true;
}

void AIstanbulTestLamp::Interact_Implementation(AActor* Interactor)
{
	bIsOn = !bIsOn;
	++InteractionCount;
	ApplyState();
	UE_LOG(LogIstanbul, Log, TEXT("Test lamp %s is now %s"), *GetName(), bIsOn ? TEXT("ON") : TEXT("OFF"));
}

void AIstanbulTestLamp::ApplyState()
{
	Light->SetIntensity(bIsOn ? OnIntensity : 0.f);
	Light->SetVisibility(bIsOn);
}

#undef LOCTEXT_NAMESPACE
