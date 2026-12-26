// ISTANBUL - A LIVING CITY. Original project code.

#include "Environment/StreetPropSubsystem.h"

#include "Audio/IstanbulAudioSubsystem.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "IstanbulLivingCity.h"
#include "Player/IstanbulCharacter.h"
#include "UObject/UObjectIterator.h"
#include "Vehicles/IstanbulCar.h"

#define LOCTEXT_NAMESPACE "IstanbulProps"

// ------------------------------------------------------------------ loose prop

AIstanbulStreetProp::AIstanbulStreetProp()
{
	PrimaryActorTick.bCanEverTick = false;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	Box->SetCollisionProfileName(UCollisionProfile::PhysicsActor_ProfileName);
	// Wheel rays (visibility channel) and cameras pass through, so a car never climbs onto a toppled bin.
	Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Box->SetCanEverAffectNavigation(false);
	Box->SetNotifyRigidBodyCollision(true);
	Box->SetLinearDamping(0.05f);
	Box->SetAngularDamping(0.4f);
	RootComponent = Box;

	Visual = CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Box);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetCanEverAffectNavigation(false);
}

void AIstanbulStreetProp::Init(UStaticMesh* Mesh, const FTransform& InstanceWorld, TConstArrayView<float> CustomData, float MassKg, float PoleRadius)
{
	Mass = MassKg;
	const FBoxSphereBounds Bounds = Mesh->GetBounds();
	const FVector Scale = InstanceWorld.GetScale3D();
	FVector Extent = Bounds.BoxExtent * Scale * 0.96f;
	FVector Origin = Bounds.Origin * Scale;
	if (PoleRadius > 0.f)
	{
		Extent.X = Extent.Y = PoleRadius;
		Origin.X = Origin.Y = 0.f;
	}
	Box->SetBoxExtent(Extent.ComponentMax(FVector(4.f)), false);
	SetActorLocationAndRotation(InstanceWorld.GetLocation() + InstanceWorld.GetRotation().RotateVector(Origin), InstanceWorld.GetRotation(), false, nullptr, ETeleportType::ResetPhysics);
	Visual->SetStaticMesh(Mesh);
	Visual->NumCustomDataFloats = CustomData.Num();
	const int32 Index = Visual->AddInstance(FTransform(FQuat::Identity, -Origin, Scale));
	if (CustomData.Num() > 0)
	{
		Visual->SetCustomData(Index, CustomData, true);
	}
	Box->SetMassOverrideInKg(NAME_None, MassKg, true);
	Box->SetSimulatePhysics(true);
	Box->OnComponentHit.AddDynamic(this, &AIstanbulStreetProp::OnHit);
}

void AIstanbulStreetProp::OnHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	const float DeltaV = NormalImpulse.Size() / FMath::Max(Mass, 1.f);
	const double Now = FPlatformTime::Seconds();
	if (DeltaV > 140.f && Now - LastSound > 0.3)
	{
		LastSound = Now;
		// Light things clatter, heavy things thud.
		const float Pitch = FMath::GetMappedRangeValueClamped(FVector2D(5.f, 90.f), FVector2D(1.45f, 0.75f), Mass) * FMath::FRandRange(0.9f, 1.1f);
		UIstanbulAudioSubsystem::PlayAt(this, TEXT("SFX_Impact"), Hit.ImpactPoint, FMath::Clamp(DeltaV / 900.f, 0.15f, 0.9f), Pitch);
	}
}

// ------------------------------------------------------------------ seat spot

AIstanbulSeatSpot::AIstanbulSeatSpot()
{
	PrimaryActorTick.bCanEverTick = false;
	Sphere = CreateDefaultSubobject<USphereComponent>(TEXT("Sphere"));
	Sphere->InitSphereRadius(85.f);
	Sphere->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Sphere->SetCollisionObjectType(ECC_WorldDynamic);
	Sphere->SetCollisionResponseToAllChannels(ECR_Overlap);
	Sphere->SetCanEverAffectNavigation(false);
	Sphere->SetGenerateOverlapEvents(false);
	RootComponent = Sphere;
}

FText AIstanbulSeatSpot::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	return LOCTEXT("Sit", "Banka otur");
}

bool AIstanbulSeatSpot::CanInteract_Implementation(AActor* Interactor) const
{
	const AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(Interactor);
	return Character && !Character->IsSitting() && !Character->GetCurrentVehicle();
}

void AIstanbulSeatSpot::Interact_Implementation(AActor* Interactor)
{
	if (AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(Interactor))
	{
		Character->SitDownAt(SeatLocation, SeatFacing, PelvisHeight);
	}
}

// ------------------------------------------------------------------ subsystem

bool UStreetPropSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UStreetPropSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Kit pieces that can be knocked over (Tools/City/kit.py). Masses in kg.
	static const FKind Kinds[] = {
		{ TEXT("SM_Kit_ST_bin"), 11.f, 0.f },
		{ TEXT("SM_Kit_ST_container"), 85.f, 0.f },
		{ TEXT("SM_Kit_ST_table"), 9.f, 0.f },
		{ TEXT("SM_Kit_ST_umbrella"), 7.f, 9.f },
		{ TEXT("SM_Kit_ST_simit"), 48.f, 0.f },
	};
	for (TObjectIterator<UInstancedStaticMeshComponent> It; It; ++It)
	{
		UInstancedStaticMeshComponent* Comp = *It;
		if (Comp->GetWorld() != &InWorld || !Comp->GetStaticMesh() || Comp->GetOwner() == nullptr || Comp->GetOwner()->IsA<AIstanbulStreetProp>())
		{
			continue;
		}
		const FString MeshName = Comp->GetStaticMesh()->GetName();
		if (MeshName.StartsWith(TEXT("SM_Kit_TREE_")))
		{
			// Trunk radius at chest height, Tools/City/trees.py (plane 36 cm, street tree 17, cypress foliage to the ground, 26).
			const float Radius = MeshName.EndsWith(TEXT("_0")) ? 34.f : MeshName.EndsWith(TEXT("_1")) ? 16.f : MeshName.EndsWith(TEXT("_2")) ? 45.f : 24.f;
			for (int32 i = 0; i < Comp->GetInstanceCount(); ++i)
			{
				FTransform T;
				Comp->GetInstanceTransform(i, T, true);
				TreeGrid.FindOrAdd(Cell(T.GetLocation())).Add(Trees.Add({ T.GetLocation(), float(Radius * T.GetScale3D().X) }));
			}
			continue;
		}
		if (MeshName == TEXT("SM_Kit_ST_bench"))
		{
			for (int32 i = 0; i < Comp->GetInstanceCount(); ++i)
			{
				FTransform T;
				Comp->GetInstanceTransform(i, T, true);
				BenchGrid.FindOrAdd(Cell(T.GetLocation())).Add(Benches.Add(T));
			}
			continue;
		}
		for (const FKind& Kind : Kinds)
		{
			if (MeshName == Kind.Mesh)
			{
				const int32 CompIndex = Components.Add(Comp);
				ComponentKinds.Add(Kind);
				for (int32 i = 0; i < Comp->GetInstanceCount(); ++i)
				{
					FTransform T;
					Comp->GetInstanceTransform(i, T, true);
					Grid.FindOrAdd(Cell(T.GetLocation())).Add(Props.Add({ CompIndex, i, T.GetLocation(), false }));
				}
				break;
			}
		}
	}
	if (Benches.Num() > 0)
	{
		SeatSpot = InWorld.SpawnActor<AIstanbulSeatSpot>(FVector(0.f, 0.f, -100000.f), FRotator::ZeroRotator);
	}
	if (Trees.Num() > 0)
	{
		TrunkActor = InWorld.SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
		USceneComponent* Root = NewObject<USceneComponent>(TrunkActor, TEXT("Root"));
		TrunkActor->SetRootComponent(Root);
		Root->RegisterComponent();
		for (int32 i = 0; i < 24; ++i)
		{
			UCapsuleComponent* Capsule = NewObject<UCapsuleComponent>(TrunkActor);
			Capsule->SetupAttachment(Root);
			Capsule->InitCapsuleSize(20.f, 160.f);
			Capsule->SetCollisionProfileName(TEXT("BlockAll"));
			Capsule->SetCanEverAffectNavigation(false);
			Capsule->SetWorldLocation(FVector(0.f, 0.f, -100000.f - i * 500.f));
			Capsule->RegisterComponent();
			Trunks.Add(Capsule);
		}
	}
	UE_LOG(LogIstanbul, Log, TEXT("Props: %d knockable street objects in %d groups, %d benches, %d trees"), Props.Num(), Components.Num(), Benches.Num(), Trees.Num());
}

bool UStreetPropSubsystem::FindNearestTree(const FVector& Location, float MaxDistance, FVector& OutLocation) const
{
	float Best = FMath::Square(MaxDistance);
	bool bFound = false;
	for (const FTree& Tree : Trees)
	{
		const float D = FVector::DistSquared(Tree.Location, Location);
		if (D < Best)
		{
			Best = D;
			OutLocation = Tree.Location;
			bFound = true;
		}
	}
	return bFound;
}

void UStreetPropSubsystem::UpdateTrunks(const FVector& Focus)
{
	if (Trunks.IsEmpty() || FVector::DistSquared2D(Focus, LastTrunkFocus) < FMath::Square(150.f))
	{
		return;
	}
	LastTrunkFocus = Focus;
	// The nearest trees get the solid trunks.
	TArray<TPair<float, int32>> Near;
	const FIntPoint C = Cell(Focus);
	for (int32 X = -1; X <= 1; ++X)
	{
		for (int32 Y = -1; Y <= 1; ++Y)
		{
			if (const TArray<int32>* List = TreeGrid.Find(C + FIntPoint(X, Y)))
			{
				for (const int32 Index : *List)
				{
					Near.Emplace(FVector::DistSquared2D(Trees[Index].Location, Focus), Index);
				}
			}
		}
	}
	Near.Sort([](const TPair<float, int32>& A, const TPair<float, int32>& B) { return A.Key < B.Key; });
	for (int32 i = 0; i < Trunks.Num(); ++i)
	{
		if (i < Near.Num())
		{
			const FTree& Tree = Trees[Near[i].Value];
			const float HalfHeight = FMath::Max(170.f, Tree.Radius + 1.f);
			Trunks[i]->SetCapsuleSize(Tree.Radius, HalfHeight, false);
			Trunks[i]->SetWorldLocation(Tree.Location + FVector(0.f, 0.f, HalfHeight - 20.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
		else
		{
			Trunks[i]->SetWorldLocation(FVector(0.f, 0.f, -100000.f - i * 500.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

bool UStreetPropSubsystem::FindNearestProp(const FVector& Location, float MaxDistance, FVector& OutLocation) const
{
	float Best = FMath::Square(MaxDistance);
	bool bFound = false;
	for (const FProp& Prop : Props)
	{
		const float D = FVector::DistSquared(Prop.Location, Location);
		if (!Prop.bLoose && D < Best)
		{
			Best = D;
			OutLocation = Prop.Location;
			bFound = true;
		}
	}
	return bFound;
}

bool UStreetPropSubsystem::FindNearestBench(const FVector& Location, float MaxDistance, FVector& OutSeat, FRotator& OutFacing) const
{
	float Best = FMath::Square(MaxDistance);
	int32 Found = INDEX_NONE;
	const FIntPoint C = Cell(Location);
	const int32 R = FMath::CeilToInt(MaxDistance / 1500.f);
	for (int32 X = C.X - R; X <= C.X + R; ++X)
	{
		for (int32 Y = C.Y - R; Y <= C.Y + R; ++Y)
		{
			if (const TArray<int32>* List = BenchGrid.Find(FIntPoint(X, Y)))
			{
				for (int32 Index : *List)
				{
					const float D = FVector::DistSquared(Benches[Index].GetLocation(), Location);
					if (D < Best)
					{
						Best = D;
						Found = Index;
					}
				}
			}
		}
	}
	if (Found == INDEX_NONE)
	{
		return false;
	}
	// Bench mesh (kit.py ST_bench): seat planks 46 cm high, backrest on the local -Y side, so a sitter faces local +Y.
	const FTransform& T = Benches[Found];
	OutSeat = T.TransformPositionNoScale(FVector(0.f, -5.f, 56.f));
	OutFacing = (T.GetRotation() * FRotator(0.f, 90.f, 0.f).Quaternion()).Rotator();
	return true;
}

AIstanbulStreetProp* UStreetPropSubsystem::KnockLoose(int32 PropIndex)
{
	FProp& Prop = Props[PropIndex];
	UInstancedStaticMeshComponent* Comp = Components[Prop.Component].Get();
	if (Prop.bLoose || !Comp || !Comp->IsValidInstance(Prop.Instance))
	{
		return nullptr;
	}
	FTransform T;
	Comp->GetInstanceTransform(Prop.Instance, T, true);
	TArray<float> Custom;
	const int32 N = Comp->NumCustomDataFloats;
	if (N > 0 && Comp->PerInstanceSMCustomData.IsValidIndex(Prop.Instance * N + N - 1))
	{
		Custom.Append(&Comp->PerInstanceSMCustomData[Prop.Instance * N], N);
	}
	AIstanbulStreetProp* Actor = GetWorld()->SpawnActor<AIstanbulStreetProp>(T.GetLocation(), T.Rotator());
	if (!Actor)
	{
		return nullptr;
	}
	const FKind& Kind = ComponentKinds[Prop.Component];
	Actor->Init(Comp->GetStaticMesh(), T, Custom, Kind.MassKg, Kind.PoleRadius);
	// The static instance leaves the scene (indices of the other instances stay valid).
	Comp->UpdateInstanceTransform(Prop.Instance, FTransform(FQuat::Identity, T.GetLocation() - FVector(0.f, 0.f, 50000.f), FVector(0.001f)), true, true, true);
	Prop.bLoose = true;
	++NumKnocked;
	Loose.Add(Actor);
	while (Loose.Num() > MaxLoose)
	{
		if (Loose[0])
		{
			Loose[0]->Destroy();
		}
		Loose.RemoveAt(0);
	}
	return Actor;
}

int32 UStreetPropSubsystem::KnockLooseAround(const FVector& Location, float Radius)
{
	int32 Count = 0;
	const FIntPoint C = Cell(Location);
	const int32 R = FMath::CeilToInt(Radius / 1500.f);
	for (int32 X = C.X - R; X <= C.X + R; ++X)
	{
		for (int32 Y = C.Y - R; Y <= C.Y + R; ++Y)
		{
			if (const TArray<int32>* List = Grid.Find(FIntPoint(X, Y)))
			{
				for (int32 Index : *List)
				{
					const FProp& Prop = Props[Index];
					if (!Prop.bLoose && FVector::DistSquaredXY(Prop.Location, Location) < FMath::Square(Radius) && FMath::Abs(Prop.Location.Z - Location.Z) < 400.f)
					{
						Count += KnockLoose(Index) ? 1 : 0;
					}
				}
			}
		}
	}
	return Count;
}

void UStreetPropSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Props.IsEmpty() && Benches.IsEmpty() && Trees.IsEmpty())
	{
		return;
	}
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	APawn* Pawn = PC ? PC->GetPawn() : nullptr;
	if (!Pawn)
	{
		return;
	}
	UpdateTrunks(Pawn->GetActorLocation() + Pawn->GetVelocity() * 0.5f);
	if (const AIstanbulCar* Car = Cast<AIstanbulCar>(Pawn))
	{
		// A moving vehicle frees everything it is about to reach (look ahead a little so the body exists before the contact).
		const float Speed = Car->GetBody()->GetPhysicsLinearVelocity().Size();
		if (Speed > 120.f)
		{
			const FVector Ahead = Car->GetActorLocation() + Car->GetBody()->GetPhysicsLinearVelocity() * 0.12f - FVector(0.f, 0.f, Car->GetSpec().BodyCenterZ);
			KnockLooseAround(Ahead, Car->GetSpec().BodyExtent.X + 130.f + Speed * 0.06f);
		}
	}
	else if (const AIstanbulCharacter* Character = Cast<AIstanbulCharacter>(Pawn))
	{
		const FVector Feet = Character->GetActorLocation() - FVector(0.f, 0.f, 90.f);
		if (!Character->IsSitting() && Character->GetVelocity().SizeSquared2D() > FMath::Square(150.f))
		{
			KnockLooseAround(Feet + Character->GetVelocity().GetSafeNormal2D() * 45.f, 95.f);
		}
		if (SeatSpot)
		{
			FVector Seat;
			FRotator Facing;
			if (!Character->IsSitting() && FindNearestBench(Feet, 260.f, Seat, Facing))
			{
				SeatSpot->SeatLocation = Seat;
				SeatSpot->SeatFacing = Facing;
				SeatSpot->SetActorLocation(Seat + Facing.Vector() * 35.f);
			}
			else if (!Character->IsSitting())
			{
				SeatSpot->SetActorLocation(FVector(0.f, 0.f, -100000.f));
			}
		}
	}
}

#undef LOCTEXT_NAMESPACE
