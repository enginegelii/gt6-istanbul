// ISTANBUL - A LIVING CITY. Original project code.

#include "Characters/IstanbulBodyComponent.h"

#include "Components/LODSyncComponent.h"
#include "Components/MeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "IstanbulLivingCity.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"

const TCHAR* UIstanbulBodyComponent::RealisticClassPath = TEXT("/Game/MetaHumans/Kellan/BP_Kellan.BP_Kellan_C");

UIstanbulBodyComponent::UIstanbulBodyComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UIstanbulBodyComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The realistic body is a separate actor: it has to leave with its owner (pedestrians are despawned all the time).
	if (RealisticActor)
	{
		RealisticActor->Destroy();
		RealisticActor = nullptr;
	}
	Parts.Reset();
	Super::EndPlay(EndPlayReason);
}

void UIstanbulBodyComponent::Setup(USkeletalMeshComponent* InAnimatedMesh, int32 Seed, bool bIsPlayer)
{
	static const bool bNoRealBody = FParse::Param(FCommandLine::Get(), TEXT("ILCNoRealisticBody")); // profiling switch: mannequin only
	AnimatedMesh = InAnimatedMesh;
	UWorld* World = GetWorld();
	if (!AnimatedMesh || !World || !World->IsGameWorld() || RealisticActor || bNoRealBody)
	{
		return;
	}
	UClass* Class = Cast<UClass>(FSoftObjectPath(RealisticClassPath).TryLoad());
	if (!Class || !Class->IsChildOf(AActor::StaticClass()))
	{
		static bool bLogged = false;
		if (!bLogged)
		{
			bLogged = true;
			UE_LOG(LogIstanbul, Log, TEXT("Body: %s not found, characters keep the mannequin body"), RealisticClassPath);
		}
		return;
	}
	FActorSpawnParameters Params;
	Params.Owner = GetOwner();
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Params.ObjectFlags |= RF_Transient;
	RealisticActor = World->SpawnActor<AActor>(Class, AnimatedMesh->GetComponentTransform(), Params);
	if (!RealisticActor)
	{
		return;
	}
	RealisticActor->SetActorEnableCollision(false);
	RealisticActor->SetActorTickEnabled(false);
	RealisticActor->AttachToComponent(AnimatedMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale);

	TInlineComponentArray<USkeletalMeshComponent*> Found(RealisticActor);
	for (USkeletalMeshComponent* Part : Found)
	{
		// The mannequin skeleton and the MetaHuman body share bone names and proportions: every part simply follows the animated pose.
		Part->SetAnimInstanceClass(nullptr);
		Part->SetDisablePostProcessBlueprint(true);
		Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Part->SetCanEverAffectNavigation(false);
		// The parts keep ticking: that tick is what tells the engine a part is on screen, and without it the skin stops following its leader.
		Part->bUseBoundsFromLeaderPoseComponent = true;
		if (bIsPlayer)
		{
			Part->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
		Parts.Add(Part);
	}
	SetLeader(AnimatedMesh);
	// The hidden mannequin still has to animate: it is the pose source.
	AnimatedMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	AnimatedMesh->SetHiddenInGame(true, false);
	AnimatedMesh->SetCastShadow(false);
	if (!bIsPlayer && Parts.Num() > 0)
	{
		// Pedestrians out of view do not need their hidden pose source animated.
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (AnimatedMesh && Parts.Num() > 0 && Parts[0])
			{
				AnimatedMesh->VisibilityBasedAnimTickOption = Parts[0]->WasRecentlyRendered(0.6f)
					? EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones : EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
			}
		}), 0.3f, true, FMath::FRandRange(0.f, 0.3f));
	}

	if (ULODSyncComponent* Sync = RealisticActor->FindComponentByClass<ULODSyncComponent>())
	{
		// Pedestrians never use the most expensive level (strand hair, full face mesh).
		Sync->MinLOD = bIsPlayer ? 0 : 1;
	}
	ApplyVariation(Seed);
	static bool bLoggedOk = false;
	if (!bLoggedOk)
	{
		bLoggedOk = true;
		UE_LOG(LogIstanbul, Log, TEXT("Body: realistic body active (%d skinned parts)"), Parts.Num());
	}
}

void UIstanbulBodyComponent::ApplyVariation(int32 Seed)
{
	if (!RealisticActor || Seed == 0)
	{
		return;
	}
	FRandomStream Rng(Seed);
	// Muted street-clothes colours.
	static const FLinearColor Tops[] = {
		FLinearColor(0.03f, 0.03f, 0.035f), FLinearColor(0.35f, 0.36f, 0.38f), FLinearColor(0.60f, 0.58f, 0.52f), FLinearColor(0.05f, 0.08f, 0.16f),
		FLinearColor(0.22f, 0.05f, 0.05f), FLinearColor(0.10f, 0.16f, 0.10f), FLinearColor(0.42f, 0.30f, 0.16f), FLinearColor(0.75f, 0.74f, 0.70f),
		FLinearColor(0.12f, 0.22f, 0.32f), FLinearColor(0.30f, 0.12f, 0.20f) };
	static const FLinearColor Bottoms[] = {
		FLinearColor(0.02f, 0.02f, 0.025f), FLinearColor(0.05f, 0.07f, 0.12f), FLinearColor(0.20f, 0.19f, 0.17f), FLinearColor(0.32f, 0.27f, 0.20f),
		FLinearColor(0.10f, 0.13f, 0.20f), FLinearColor(0.14f, 0.14f, 0.15f) };
	const FLinearColor Top = Tops[Rng.RandRange(0, UE_ARRAY_COUNT(Tops) - 1)];
	const FLinearColor Bottom = Bottoms[Rng.RandRange(0, UE_ARRAY_COUNT(Bottoms) - 1)];
	// Second colour of the top (sleeves, hood): light, dark or the same as the body.
	const float Second = Rng.FRand();
	const FLinearColor TopB = Second < 0.4f ? Top : Second < 0.7f ? FLinearColor(0.70f, 0.69f, 0.66f) : FLinearColor(0.05f, 0.05f, 0.055f);
	static const FLinearColor Shoes[] = {
		FLinearColor(0.75f, 0.74f, 0.72f), FLinearColor(0.03f, 0.03f, 0.03f), FLinearColor(0.20f, 0.10f, 0.05f), FLinearColor(0.10f, 0.14f, 0.30f), FLinearColor(0.45f, 0.06f, 0.05f) };
	const FLinearColor Shoe = Shoes[Rng.RandRange(0, UE_ARRAY_COUNT(Shoes) - 1)];
	// Generated by Tools/UnrealPython/create_city_map.py (stage "cloth"). Without it everybody keeps the original outfit.
	static TWeakObjectPtr<UMaterialInterface> ClothMaterial;
	if (!ClothMaterial.IsValid())
	{
		ClothMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/City/Materials/M_ClothTint.M_ClothTint"));
	}
	for (USkeletalMeshComponent* Part : Parts)
	{
		const FString Name = Part->GetName();
		const bool bTop = Name.Contains(TEXT("Torso"));
		const bool bBottom = Name.Contains(TEXT("Legs"));
		const bool bFeet = Name.Contains(TEXT("Feet"));
		if ((!bTop && !bBottom && !bFeet) || !ClothMaterial.IsValid())
		{
			continue;
		}
		for (int32 i = 0; i < Part->GetNumMaterials(); ++i)
		{
			UMaterialInterface* Original = Part->GetMaterial(i);
			UTexture* BaseColor = nullptr;
			UTexture* Normal = nullptr;
			if (!Original || !Original->GetTextureParameterValue(FName(TEXT("BaseColor")), BaseColor) || !BaseColor)
			{
				continue;
			}
			Original->GetTextureParameterValue(FName(TEXT("Normal")), Normal);
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(ClothMaterial.Get(), Part);
			MID->SetTextureParameterValue(TEXT("BaseColor"), BaseColor);
			if (Normal)
			{
				MID->SetTextureParameterValue(TEXT("Normal"), Normal);
			}
			if (bTop)
			{
				MID->SetVectorParameterValue(TEXT("TintA"), Top);
				MID->SetVectorParameterValue(TEXT("TintB"), TopB);
				MID->SetScalarParameterValue(TEXT("Gain"), 1.5f);
				MID->SetScalarParameterValue(TEXT("Lift"), 0.08f);
			}
			else if (bBottom)
			{
				// The source trousers are black: lift them so the colour shows, keep the weave and the folds.
				MID->SetVectorParameterValue(TEXT("TintA"), Bottom);
				MID->SetVectorParameterValue(TEXT("TintB"), Bottom);
				MID->SetScalarParameterValue(TEXT("Gain"), 9.f);
				MID->SetScalarParameterValue(TEXT("Lift"), 0.30f);
			}
			else
			{
				MID->SetVectorParameterValue(TEXT("TintA"), Shoe);
				MID->SetVectorParameterValue(TEXT("TintB"), FLinearColor(0.72f, 0.72f, 0.70f));
				MID->SetScalarParameterValue(TEXT("Gain"), 1.4f);
				MID->SetScalarParameterValue(TEXT("Lift"), 0.05f);
			}
			Part->SetMaterial(i, MID);
			VariationMIDs.Add(MID);
		}
	}
	// A few people are a little taller or shorter, some are clean-shaven.
	const float Height = Rng.FRandRange(0.955f, 1.035f);
	RealisticActor->SetActorRelativeScale3D(FVector(Height * Rng.FRandRange(0.97f, 1.04f), Height * Rng.FRandRange(0.97f, 1.04f), Height));
	const bool bShaven = Rng.FRand() < 0.45f;
	// Hair: most stay dark, some are greying, a few are shaved.
	const float HairRoll = Rng.FRand();
	const float Whiteness = HairRoll > 0.78f ? Rng.FRandRange(0.45f, 0.95f) : 0.f;
	const bool bBald = HairRoll < 0.10f;
	const float HairMelanin = Rng.FRandRange(0.55f, 1.f);
	const float HairRedness = Rng.FRand() < 0.25f ? Rng.FRandRange(0.2f, 0.55f) : Rng.FRandRange(0.f, 0.15f);
	TInlineComponentArray<UPrimitiveComponent*> Prims(RealisticActor);
	for (UPrimitiveComponent* Prim : Prims)
	{
		const FString Name = Prim->GetName();
		if ((bShaven && (Name.Contains(TEXT("Mustache")) || Name.Contains(TEXT("Beard")))) || (bBald && (Name == TEXT("Hair") || Name == TEXT("Fuzz"))))
		{
			Prim->SetVisibility(false);
		}
		const bool bHairy = Name == TEXT("Hair") || Name == TEXT("Beard") || Name == TEXT("Mustache") || Name == TEXT("Eyebrows");
		static bool bLoggedHair = false;
		if (bHairy && !bLoggedHair && Name == TEXT("Hair"))
		{
			bLoggedHair = true;
			FString List;
			if (UMaterialInterface* M = Prim->GetMaterial(0))
			{
				TArray<FMaterialParameterInfo> Infos;
				TArray<FGuid> Ids;
				M->GetAllScalarParameterInfo(Infos, Ids);
				for (const FMaterialParameterInfo& Info : Infos)
				{
					List += TEXT(" ") + Info.Name.ToString();
				}
				UE_LOG(LogIstanbul, Log, TEXT("Body: hair material %s scalar params:%s"), *M->GetName(), *List);
			}
		}
		static const bool bNoHairVariation = FParse::Param(FCommandLine::Get(), TEXT("ILCNoHairVariation")); // profiling switch
		if (bHairy && !bNoHairVariation)
		{
			if (UMeshComponent* Mesh = Cast<UMeshComponent>(Prim))
			{
				// MetaHuman hair shader: melanin 1 is black, 0 is white; redness shifts toward auburn.
				const float Grey = Name == TEXT("Eyebrows") ? Whiteness * 0.5f : Whiteness;
				Mesh->SetScalarParameterValueOnMaterials(TEXT("hairMelanin"), FMath::Lerp(HairMelanin, 0.06f, Grey));
				Mesh->SetScalarParameterValueOnMaterials(TEXT("hairRedness"), Grey > 0.f ? 0.f : HairRedness);
			}
		}
	}
}

FString UIstanbulBodyComponent::Describe() const
{
	FString Out = FString::Printf(TEXT("seated=%d pose=%s"), bSeated ? 1 : 0, *GetNameSafe(PoseMesh));
	if (RealisticActor)
	{
		TInlineComponentArray<USkinnedMeshComponent*> All(RealisticActor);
		for (const USkinnedMeshComponent* C : All)
		{
			const USkeletalMeshComponent* Sk = Cast<USkeletalMeshComponent>(C);
			Out += FString::Printf(TEXT(" | %s leader=%s anim=%s mode=%d cs=%d vis=%d tick=%d"), *C->GetName(), *GetNameSafe(C->LeaderPoseComponent.Get()),
				Sk ? *GetNameSafe(Sk->GetAnimInstance()) : TEXT("-"), Sk ? int32(Sk->GetAnimationMode()) : -1, C->GetNumComponentSpaceTransforms(), C->IsVisible() ? 1 : 0, C->IsComponentTickEnabled() ? 1 : 0);
		}
	}
	return Out;
}

void UIstanbulBodyComponent::SetLeader(USkinnedMeshComponent* Leader)
{
	if (Parts.Num() > 0)
	{
		for (USkeletalMeshComponent* Part : Parts)
		{
			Part->SetLeaderPoseComponent(Leader, true);
		}
	}
	else if (AnimatedMesh)
	{
		// Mannequin fallback: the animated mesh itself follows the pose mesh while seated.
		AnimatedMesh->SetLeaderPoseComponent(Leader == AnimatedMesh ? nullptr : Leader, true);
	}
}

void UIstanbulBodyComponent::SetBodyHidden(bool bHidden)
{
	bHiddenBody = bHidden;
	if (RealisticActor)
	{
		RealisticActor->SetActorHiddenInGame(bHidden);
	}
	else if (AnimatedMesh)
	{
		AnimatedMesh->SetHiddenInGame(bHidden);
	}
}

void UIstanbulBodyComponent::SetOwnerNoSee(bool bNoSee)
{
	if (RealisticActor)
	{
		TInlineComponentArray<UPrimitiveComponent*> Prims(RealisticActor);
		for (UPrimitiveComponent* Prim : Prims)
		{
			Prim->SetOwnerNoSee(bNoSee);
		}
	}
	else if (AnimatedMesh)
	{
		AnimatedMesh->SetOwnerNoSee(bNoSee);
	}
}

// ------------------------------------------------------------------ seated pose

void UIstanbulBodyComponent::BeginSeatedPose()
{
	if (!AnimatedMesh || !AnimatedMesh->GetSkeletalMeshAsset())
	{
		return;
	}
	if (!PoseMesh)
	{
		PoseMesh = NewObject<UPoseableMeshComponent>(GetOwner(), TEXT("SeatedPoseMesh"), RF_Transient);
		PoseMesh->SetSkinnedAssetAndUpdate(AnimatedMesh->GetSkeletalMeshAsset());
		PoseMesh->SetupAttachment(AnimatedMesh);
		PoseMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		PoseMesh->SetCanEverAffectNavigation(false);
		PoseMesh->SetHiddenInGame(true);
		PoseMesh->SetCastShadow(false);
		PoseMesh->RegisterComponent();
	}
	bSeated = true;
	bLogPose = true;
	SetLeader(PoseMesh);
}

void UIstanbulBodyComponent::EndSeatedPose()
{
	if (!bSeated)
	{
		return;
	}
	bSeated = false;
	SetLeader(AnimatedMesh);
}

FVector UIstanbulBodyComponent::GetShownBoneLocation(FName Bone) const
{
	if (bSeated && PoseMesh)
	{
		return PoseMesh->GetBoneLocationByName(Bone, EBoneSpaces::WorldSpace);
	}
	return AnimatedMesh ? AnimatedMesh->GetBoneLocation(Bone, EBoneSpaces::WorldSpace) : FVector::ZeroVector;
}

namespace
{
	/** Component-space transform of a bone in the reference pose. */
	FTransform RefCS(const FReferenceSkeleton& Ref, int32 Bone)
	{
		FTransform T = Ref.GetRefBonePose()[Bone];
		for (int32 P = Ref.GetParentIndex(Bone); P != INDEX_NONE; P = Ref.GetParentIndex(P))
		{
			T = T * Ref.GetRefBonePose()[P];
		}
		return T;
	}

	/** Rotation taking the frame (Axis0, Pole0) to (Axis1, Pole1). */
	FQuat FrameDelta(const FVector& Axis0, const FVector& Pole0, const FVector& Axis1, const FVector& Pole1)
	{
		const FQuat Q0 = FRotationMatrix::MakeFromXZ(Axis0, Pole0).ToQuat();
		const FQuat Q1 = FRotationMatrix::MakeFromXZ(Axis1, Pole1).ToQuat();
		return Q1 * Q0.Inverse();
	}
}

void UIstanbulBodyComponent::UpdateSeatedPose(const FIstanbulSeatedPose& Pose)
{
	if (!bSeated || !PoseMesh || !AnimatedMesh || !PoseMesh->GetSkinnedAsset())
	{
		return;
	}
	const FReferenceSkeleton& Ref = PoseMesh->GetSkinnedAsset()->GetRefSkeleton();
	auto Idx = [&Ref](const TCHAR* Name) { return Ref.FindBoneIndex(FName(Name)); };
	const int32 Pelvis = Idx(TEXT("pelvis"));
	if (Pelvis == INDEX_NONE)
	{
		return;
	}
	// Mesh component space: +Y is the character's forward, +X its left, +Z up. The owning actor's origin is the pelvis target.
	const FTransform ActorToComp = AnimatedMesh->GetRelativeTransform().Inverse();
	auto ToComp = [&ActorToComp](const FVector& ActorSpace) { return ActorToComp.TransformPosition(ActorSpace); };
	const FVector Fwd(0.f, 1.f, 0.f), Up(0.f, 0.f, 1.f), Left(1.f, 0.f, 0.f);
	auto Pitch = [&](float Deg) // tips the up vector toward forward
	{
		const float A = FMath::DegreesToRadians(Deg);
		return FQuat::FindBetweenNormals(Up, (Up * FMath::Cos(A) + Fwd * FMath::Sin(A)).GetSafeNormal());
	};
	auto SetCS = [this](int32 Bone, const FTransform& T)
	{
		PoseMesh->SetBoneTransformByName(PoseMesh->GetBoneName(Bone), T, EBoneSpaces::ComponentSpace);
	};
	auto GetCS = [this](int32 Bone)
	{
		return PoseMesh->GetBoneTransformByName(PoseMesh->GetBoneName(Bone), EBoneSpaces::ComponentSpace);
	};

	// Back to the reference pose, then overwrite what matters.
	const TArray<FTransform>& RefPose = Ref.GetRefBonePose();
	for (int32 Bone = 0; Bone < PoseMesh->BoneSpaceTransforms.Num() && Bone < RefPose.Num(); ++Bone)
	{
		PoseMesh->BoneSpaceTransforms[Bone] = RefPose[Bone];
	}

	// Pelvis: at the seat, tilted back a little as when sitting; the spine then carries the forward lean.
	const FTransform PelvisRef = RefCS(Ref, Pelvis);
	const float Lean = Pose.TorsoLeanDeg;
	SetCS(Pelvis, FTransform(Pitch(Lean * 0.35f - 6.f) * PelvisRef.GetRotation(), ToComp(FVector::ZeroVector), FVector::OneVector));
	static const TCHAR* Spine[] = { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("spine_04"), TEXT("spine_05") };
	for (const TCHAR* Name : Spine)
	{
		const int32 Bone = Idx(Name);
		if (Bone != INDEX_NONE)
		{
			FTransform T = GetCS(Bone);
			T.SetRotation(Pitch((Lean * 0.65f + 6.f) / UE_ARRAY_COUNT(Spine)) * T.GetRotation());
			SetCS(Bone, T);
		}
	}
	// Head: look where the pose says, independent of the torso lean.
	const int32 Neck = Idx(TEXT("neck_01")), Head = Idx(TEXT("head"));
	if (Head != INDEX_NONE)
	{
		const float YawA = FMath::DegreesToRadians(Pose.HeadYawDeg), RollA = FMath::DegreesToRadians(Pose.HeadRollDeg);
		const FQuat YawQ = FQuat::FindBetweenNormals(Fwd, (Fwd * FMath::Cos(YawA) - Left * FMath::Sin(YawA)).GetSafeNormal());
		const FQuat RollQ = FQuat::FindBetweenNormals(Up, (Up * FMath::Cos(RollA) - Left * FMath::Sin(RollA)).GetSafeNormal());
		const FQuat Look = YawQ * RollQ * Pitch(Pose.HeadPitchDeg);
		if (Neck != INDEX_NONE)
		{
			FTransform T = GetCS(Neck);
			T.SetRotation(FQuat::Slerp(T.GetRotation(), Look * RefCS(Ref, Neck).GetRotation(), 0.5f));
			SetCS(Neck, T);
		}
		FTransform T = GetCS(Head);
		T.SetRotation(Look * RefCS(Ref, Head).GetRotation());
		SetCS(Head, T);
	}

	// Limbs: analytic two-bone IK. The reference pose supplies bone axes and lengths, so no per-skeleton constants are needed.
	auto Limb = [&](const TCHAR* UpperName, const TCHAR* LowerName, const TCHAR* EndName, const FVector& Target, const FVector& PoleHint, const FVector& RefPole, const FQuat* EndWorldDelta)
	{
		const int32 Upper = Idx(UpperName), Lower = Idx(LowerName), End = Idx(EndName);
		if (Upper == INDEX_NONE || Lower == INDEX_NONE || End == INDEX_NONE)
		{
			return;
		}
		const FTransform UpperRef = RefCS(Ref, Upper), LowerRef = RefCS(Ref, Lower), EndRef = RefCS(Ref, End);
		const float L1 = FVector::Dist(UpperRef.GetLocation(), LowerRef.GetLocation());
		const float L2 = FVector::Dist(LowerRef.GetLocation(), EndRef.GetLocation());
		const FVector Root = GetCS(Upper).GetLocation();
		FVector ToTarget = Target - Root;
		const float D = FMath::Clamp(ToTarget.Size(), FMath::Abs(L1 - L2) + 1.f, L1 + L2 - 0.5f);
		const FVector Dir = ToTarget.GetSafeNormal();
		const FVector Pole = (PoleHint - Dir * FVector::DotProduct(PoleHint, Dir)).GetSafeNormal();
		const float CosA = FMath::Clamp((L1 * L1 + D * D - L2 * L2) / (2.f * L1 * D), -1.f, 1.f);
		const FVector Mid = Root + Dir * (L1 * CosA) + Pole * (L1 * FMath::Sqrt(1.f - CosA * CosA));
		const FVector EndPos = Root + Dir * D;

		const FVector A0 = (LowerRef.GetLocation() - UpperRef.GetLocation()).GetSafeNormal();
		const FVector B0 = (EndRef.GetLocation() - LowerRef.GetLocation()).GetSafeNormal();
		const FVector A1 = (Mid - Root).GetSafeNormal();
		const FVector B1 = (EndPos - Mid).GetSafeNormal();
		SetCS(Upper, FTransform(FrameDelta(A0, RefPole, A1, Pole) * UpperRef.GetRotation(), Root, FVector::OneVector));
		SetCS(Lower, FTransform(FrameDelta(B0, RefPole, B1, Pole) * LowerRef.GetRotation(), Mid, FVector::OneVector));
		FTransform E = GetCS(End);
		E.SetLocation(EndPos);
		if (EndWorldDelta)
		{
			E.SetRotation(*EndWorldDelta * EndRef.GetRotation());
		}
		SetCS(End, E);
	};

	// Legs: knees point forward-up and a little outward.
	const FQuat FootRot = Pitch(Pose.FootPitchDeg);
	Limb(TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), ToComp(Pose.FootL), Fwd + Up * 0.55f + Left * Pose.KneeSpread, Fwd, &FootRot);
	Limb(TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), ToComp(Pose.FootR), Fwd + Up * 0.55f - Left * Pose.KneeSpread, Fwd, &FootRot);
	// Arms: elbows point down, back and outward.
	if (Pose.bHandsOnTargets)
	{
		Limb(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), ToComp(Pose.HandL), -Up * 0.8f - Fwd * 0.35f + Left * 0.55f, -Fwd, nullptr);
		Limb(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), ToComp(Pose.HandR), -Up * 0.8f - Fwd * 0.35f - Left * 0.55f, -Fwd, nullptr);
	}
	// Fingers: curl every joint about the axis the finger bends around (perpendicular to the finger and to the palm normal).
	if (Pose.FingerCurl > 0.01f)
	{
		static const TCHAR* Fingers[] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") };
		for (const TCHAR* Side : { TEXT("l"), TEXT("r") })
		{
			const int32 Hand = Idx(*FString::Printf(TEXT("hand_%s"), Side));
			const int32 MiddleBase = Idx(*FString::Printf(TEXT("middle_01_%s"), Side));
			const int32 IndexBase = Idx(*FString::Printf(TEXT("index_01_%s"), Side));
			const int32 PinkyBase = Idx(*FString::Printf(TEXT("pinky_01_%s"), Side));
			if (Hand == INDEX_NONE || MiddleBase == INDEX_NONE || IndexBase == INDEX_NONE || PinkyBase == INDEX_NONE)
			{
				continue;
			}
			// Reference-pose hand frame -> bend axis in the hand's local space.
			const FTransform HandRef = RefCS(Ref, Hand);
			const FVector Along = (RefCS(Ref, MiddleBase).GetLocation() - HandRef.GetLocation()).GetSafeNormal();
			const FVector Across = (RefCS(Ref, IndexBase).GetLocation() - RefCS(Ref, PinkyBase).GetLocation()).GetSafeNormal();
			FVector PalmNormal = FVector::CrossProduct(Along, Across).GetSafeNormal();
			// The palm faces the body's inside/front in the A-pose reference: make the normal point that way so the curl closes the hand.
			if (FVector::DotProduct(PalmNormal, Fwd + (FCString::Strcmp(Side, TEXT("l")) == 0 ? -Left : Left) * 0.5f) < 0.f)
			{
				PalmNormal = -PalmNormal;
			}
			const FVector BendAxisCS = FVector::CrossProduct(Along, PalmNormal).GetSafeNormal();
			const FVector BendAxisHand = HandRef.GetRotation().UnrotateVector(BendAxisCS);
			const FQuat HandNow = GetCS(Hand).GetRotation();
			const FVector AxisNow = HandNow.RotateVector(BendAxisHand);
			const FVector PalmNow = HandNow.RotateVector(HandRef.GetRotation().UnrotateVector(PalmNormal));
			for (const TCHAR* Finger : Fingers)
			{
				for (int32 Joint = 1; Joint <= 3; ++Joint)
				{
					const int32 Bone = Idx(*FString::Printf(TEXT("%s_%02d_%s"), Finger, Joint, Side));
					if (Bone == INDEX_NONE)
					{
						continue;
					}
					FTransform T = GetCS(Bone);
					const float Angle = FMath::DegreesToRadians(Pose.FingerCurl * (Joint == 1 ? 62.f : 70.f));
					// Pick the sign that moves the finger toward the palm side.
					FQuat Q(AxisNow, Angle);
					const FVector AlongNow = HandNow.RotateVector(HandRef.GetRotation().UnrotateVector(Along));
					if (FVector::DotProduct(Q.RotateVector(AlongNow), PalmNow) < 0.f)
					{
						Q = FQuat(AxisNow, -Angle);
					}
					T.SetRotation(Q * T.GetRotation());
					SetCS(Bone, T);
				}
			}
		}
	}
	PoseMesh->RefreshBoneTransforms();
	if (bLogPose)
	{
		bLogPose = false;
		UE_LOG(LogIstanbul, Log, TEXT("Seated pose: bones %d/%d, registered %d, pelvis %s, hand_l %s, foot_l %s, head %s; part0 leader %s; cs pelvis %s hand_l %s"),
			PoseMesh->BoneSpaceTransforms.Num(), PoseMesh->GetNumComponentSpaceTransforms(), PoseMesh->IsRegistered() ? 1 : 0,
			*PoseMesh->GetBoneLocationByName(TEXT("pelvis"), EBoneSpaces::ComponentSpace).ToCompactString(), *PoseMesh->GetBoneLocationByName(TEXT("hand_l"), EBoneSpaces::ComponentSpace).ToCompactString(),
			*PoseMesh->GetBoneLocationByName(TEXT("foot_l"), EBoneSpaces::ComponentSpace).ToCompactString(), *PoseMesh->GetBoneLocationByName(TEXT("head"), EBoneSpaces::ComponentSpace).ToCompactString(),
			Parts.Num() > 0 ? *GetNameSafe(Parts[0]->LeaderPoseComponent.Get()) : TEXT("-"),
			Idx(TEXT("pelvis")) < PoseMesh->GetNumComponentSpaceTransforms() ? *PoseMesh->GetComponentSpaceTransforms()[Idx(TEXT("pelvis"))].GetLocation().ToCompactString() : TEXT("-"),
			Idx(TEXT("hand_l")) < PoseMesh->GetNumComponentSpaceTransforms() ? *PoseMesh->GetComponentSpaceTransforms()[Idx(TEXT("hand_l"))].GetLocation().ToCompactString() : TEXT("-"));
	}
	for (USkeletalMeshComponent* Part : Parts)
	{
		Part->MarkRenderDynamicDataDirty();
	}
	if (Parts.Num() == 0)
	{
		AnimatedMesh->MarkRenderDynamicDataDirty();
	}
}
