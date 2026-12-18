// ISTANBUL - A LIVING CITY. Original project code.

#include "Marine/IstanbulWaterVolume.h"

#include "Components/BoxComponent.h"
#include "Components/BrushComponent.h"
#include "Engine/World.h"
#include "Marine/IstanbulWaterSubsystem.h"
#include "IstanbulLivingCity.h"

AIstanbulWaterVolume::AIstanbulWaterVolume(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	bWaterVolume = true;
	FluidFriction = 0.3f;
	Priority = 1;

	// The engine brush stays (empty); a box component provides bounds and pawn overlaps.
	WaterBox = CreateDefaultSubobject<UBoxComponent>(TEXT("WaterBox"));
	WaterBox->InitBoxExtent(FVector(50.f));
	WaterBox->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	WaterBox->SetCollisionObjectType(ECC_WorldStatic);
	WaterBox->SetCollisionResponseToAllChannels(ECR_Ignore);
	WaterBox->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	WaterBox->SetGenerateOverlapEvents(true); // required: primitive physics-volume detection uses overlap events
	WaterBox->SetCanEverAffectNavigation(false);
	WaterBox->SetMobility(EComponentMobility::Static);
	RootComponent = WaterBox;

	if (UBrushComponent* BrushComp = GetBrushComponent())
	{
		BrushComp->SetupAttachment(WaterBox);
		BrushComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
}

void AIstanbulWaterVolume::BeginPlay()
{
	Super::BeginPlay();
	if (UIstanbulWaterSubsystem* Water = UIstanbulWaterSubsystem::Get(this))
	{
		Water->RegisterWater(this);
	}
}

void AIstanbulWaterVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UIstanbulWaterSubsystem* Water = UIstanbulWaterSubsystem::Get(this))
	{
		Water->UnregisterWater(this);
	}
	Super::EndPlay(EndPlayReason);
}

float AIstanbulWaterVolume::GetSurfaceZ() const
{
	return WaterBox->Bounds.Origin.Z + WaterBox->Bounds.BoxExtent.Z;
}

bool AIstanbulWaterVolume::ContainsXY(const FVector& WorldLocation) const
{
	const FVector Local = WaterBox->GetComponentTransform().InverseTransformPosition(WorldLocation);
	const FVector Extent = WaterBox->GetUnscaledBoxExtent();
	return FMath::Abs(Local.X) <= Extent.X && FMath::Abs(Local.Y) <= Extent.Y;
}

bool AIstanbulWaterVolume::IsOverlapInVolume(const USceneComponent& TestComponent) const
{
	return TestComponent.GetComponentLocation().Z < GetSurfaceZ() - SwimCenterDepth;
}
