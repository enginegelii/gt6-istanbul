// ISTANBUL - A LIVING CITY. Original project code.

#include "Crowd/IstanbulPedestrian.h"

#include "Characters/IstanbulBodyComponent.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Crowd/PedestrianWorldSubsystem.h"
#include "Economy/EconomySubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/IstanbulCharacter.h"
#include "Vehicles/IstanbulCar.h"

#define LOCTEXT_NAMESPACE "IstanbulPedestrian"

namespace PedestrianLines
{
	static const TCHAR* Resident[] = { TEXT("Kolay gelsin."), TEXT("Bugün trafik çok yoğun."), TEXT("Yağmur başlayacak galiba."), TEXT("Hayırlı işler."),
		TEXT("Galata'ya mı? Şu yokuştan yukarı çık, kuleyi görürsün."), TEXT("Vapur iskelesi köprünün hemen yanında."), TEXT("Buralar eskiden çok daha sakindi."),
		TEXT("Köprüden karşıya geçersen Eminönü'ne varırsın."), TEXT("Merhaba, hoş geldin."), TEXT("Akşam Boğaz'da hava bir başka güzel oluyor.") };
	static const TCHAR* Tourist[] = { TEXT("Şu manzaraya bak."), TEXT("Abi buradan Galata'ya nasıl giderim?"), TEXT("Bir fotoğrafımızı çeker misiniz?"), TEXT("Kadıköy vapuru buradan mı kalkıyor?"),
		TEXT("Ayasofya'ya yürüyerek gidilir mi?"), TEXT("İstanbul gerçekten çok güzel."), TEXT("Kız Kulesi şuradaki mi?") };
	static const TCHAR* Worker[] = { TEXT("Kusura bakma, işe geç kaldım."), TEXT("Vapur kaçta kalkıyor?"), TEXT("Toplantıya yetişmem lazım."), TEXT("Akşam trafiği yine kilit."), TEXT("Kolay gelsin.") };
	static const TCHAR* Student[] = { TEXT("Sınav haftası, hiç sorma."), TEXT("Karaköy'de güzel bir kahveci var, gittin mi?"), TEXT("Akşam Kadıköy'e geçeceğiz."), TEXT("Selam!") };
	static const TCHAR* Elderly[] = { TEXT("Evladım, şu yokuş beni çok yoruyor."), TEXT("Eskiden bu sahilde balık tutardık."), TEXT("Allah kolaylık versin."), TEXT("Bir çay içsek ne güzel olurdu.") };
	static const TCHAR* Jogger[] = { TEXT("Sahilde koşmak gibisi yok."), TEXT("Durmayayım, nabzım düşmesin."), TEXT("Kolay gelsin!") };
	static const TCHAR* Fisherman[] = { TEXT("Bugün istavrit iyi vuruyor."), TEXT("Sabahtan beri bir kova doldu."), TEXT("Rüzgâr lodosa döndü, balık kaçar."), TEXT("Oltayı köprüden atacaksın, en iyisi orası.") };
	static const TCHAR* Bumped[] = { TEXT("Dikkat etsene!"), TEXT("Pardon!"), TEXT("Yavaş kardeşim."), TEXT("Önüne baksana.") };

	template <int32 N>
	const TCHAR* Pick(const TCHAR* const (&Lines)[N], int32& Last)
	{
		int32 Index = FMath::RandRange(0, N - 1);
		if (Index == Last)
		{
			Index = (Index + 1) % N;
		}
		Last = Index;
		return Lines[Index];
	}
}

AIstanbulPedestrian::AIstanbulPedestrian()
{
	PrimaryActorTick.bCanEverTick = false;
	GetCapsuleComponent()->InitCapsuleSize(30.f, 90.f);
	GetCapsuleComponent()->SetNotifyRigidBodyCollision(true);
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	GetMesh()->bEnableUpdateRateOptimizations = true;
	BodyVisual = CreateDefaultSubobject<UIstanbulBodyComponent>(TEXT("BodyVisual"));

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bRunPhysicsWithNoController = true;
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 300.f, 0.f);
	Move->MaxAcceleration = 500.f;
	Move->BrakingDecelerationWalking = 700.f;
	Move->MaxStepHeight = 45.f;
	Move->SetWalkableFloorAngle(50.f);
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 220.f;
	Move->AvoidanceWeight = 0.5f;
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
}

void AIstanbulPedestrian::BeginPlay()
{
	Super::BeginPlay();
	const TCHAR* MeshPath = BodyVariant == 0 ? TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple") : TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple");
	if (USkeletalMesh* Body = LoadObject<USkeletalMesh>(nullptr, MeshPath))
	{
		GetMesh()->SetSkeletalMeshAsset(Body);
		if (UClass* Anim = LoadClass<UAnimInstance>(nullptr, TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")))
		{
			GetMesh()->SetAnimInstanceClass(Anim);
		}
	}
	// Every pedestrian gets its own clothing colours and build from a stable seed.
	BodyVisual->Setup(GetMesh(), 1 + int32(GetTypeHash(GetActorLocation().ToCompactString()) & 0x7fffff), false);
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &AIstanbulPedestrian::OnCapsuleHit);
	LastLocation = GetActorLocation();
	if (bStationary)
	{
		if (UPedestrianWorldSubsystem* Crowd = GetWorld()->GetSubsystem<UPedestrianWorldSubsystem>())
		{
			Crowd->RegisterStationary(this);
		}
	}
}

FText AIstanbulPedestrian::GetInteractionPrompt_Implementation(AActor* Interactor) const
{
	if (PedRole == EPedestrianRole::SimitVendor)
	{
		return LOCTEXT("BuySimit", "Simit al (15 TL)");
	}
	return LOCTEXT("Talk", "Selam ver");
}

bool AIstanbulPedestrian::CanInteract_Implementation(AActor* Interactor) const
{
	return !bDown;
}

void AIstanbulPedestrian::Say(const FText& Text) const
{
	if (UPedestrianWorldSubsystem* Crowd = GetWorld()->GetSubsystem<UPedestrianWorldSubsystem>())
	{
		Crowd->ShowLine(Text, 4.f);
	}
}

void AIstanbulPedestrian::Interact_Implementation(AActor* Interactor)
{
	PauseTime = 5.f;
	if (Interactor)
	{
		const FVector To = (Interactor->GetActorLocation() - GetActorLocation()).GetSafeNormal2D();
		if (!To.IsNearlyZero())
		{
			SetActorRotation(To.Rotation());
		}
	}
	if (PedRole == EPedestrianRole::SimitVendor)
	{
		UEconomySubsystem* Economy = GetGameInstance() ? GetGameInstance()->GetSubsystem<UEconomySubsystem>() : nullptr;
		if (Economy && Economy->TrySpend(15))
		{
			Say(FText::Format(LOCTEXT("SimitSold", "Simitçi: Buyur abi, taze simit. Afiyet olsun!  (Kalan: {0} TL)"), FText::AsNumber(Economy->GetBalance())));
		}
		else
		{
			Say(LOCTEXT("SimitNoMoney", "Simitçi: Paran yetmiyor abi, sonra gel."));
		}
		return;
	}
	using namespace PedestrianLines;
	const TCHAR* Spoken = nullptr;
	switch (PedRole)
	{
	case EPedestrianRole::Tourist: Spoken = Pick(Tourist, LastLineIndex); break;
	case EPedestrianRole::OfficeWorker: Spoken = Pick(Worker, LastLineIndex); break;
	case EPedestrianRole::Student: Spoken = Pick(Student, LastLineIndex); break;
	case EPedestrianRole::Elderly: Spoken = Pick(Elderly, LastLineIndex); break;
	case EPedestrianRole::Jogger: Spoken = Pick(Jogger, LastLineIndex); break;
	case EPedestrianRole::Fisherman: Spoken = Pick(Fisherman, LastLineIndex); break;
	default: Spoken = Pick(Resident, LastLineIndex); break;
	}
	Say(FText::FromString(Spoken));
}

void AIstanbulPedestrian::OnCapsuleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	if (bDown || !OtherActor)
	{
		return;
	}
	if (const AIstanbulCar* Car = Cast<AIstanbulCar>(OtherActor))
	{
		const FVector Velocity = Car->GetActorForwardVector() * Car->GetForwardSpeed();
		if (Velocity.Size() > 280.f)
		{
			KnockDown(Velocity * 0.6f + FVector(0.f, 0.f, 220.f));
		}
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (OtherActor->IsA<AIstanbulCharacter>() && Now > NextComplaint && OtherActor->GetVelocity().Size() > 250.f)
	{
		NextComplaint = Now + 6.f;
		PauseTime = FMath::Max(PauseTime, 1.2f);
		Say(FText::FromString(PedestrianLines::Pick(PedestrianLines::Bumped, LastLineIndex)));
	}
}

void AIstanbulPedestrian::KnockDown(const FVector& Impulse)
{
	if (bDown)
	{
		return;
	}
	bDown = true;
	DownTime = 0.f;
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetCollisionProfileName(TEXT("Ragdoll"));
	Body->SetSimulatePhysics(true);
	Body->AddImpulse(Impulse, NAME_None, true);
}

void AIstanbulPedestrian::UpdateDown(float DeltaSeconds)
{
	DownTime += DeltaSeconds;
	USkeletalMeshComponent* Body = GetMesh();
	if (DownTime < 7.f || Body->GetPhysicsLinearVelocity().Size() > 40.f)
	{
		return;
	}
	// Get back up where the body came to rest.
	const FVector Rest = Body->GetSocketLocation(TEXT("pelvis"));
	Body->SetSimulatePhysics(false);
	Body->SetCollisionProfileName(TEXT("CharacterMesh"));
	Body->AttachToComponent(GetCapsuleComponent(), FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	SetActorLocation(Rest + FVector(0.f, 0.f, 95.f), false, nullptr, ETeleportType::TeleportPhysics);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	bDown = false;
	PauseTime = 2.f;
}

void AIstanbulPedestrian::FaceTowards(const FVector& Target, float DeltaSeconds)
{
	const FVector To = (Target - GetActorLocation()).GetSafeNormal2D();
	if (!To.IsNearlyZero())
	{
		SetActorRotation(FMath::RInterpTo(GetActorRotation(), To.Rotation(), DeltaSeconds, 5.f));
	}
}

#undef LOCTEXT_NAMESPACE
