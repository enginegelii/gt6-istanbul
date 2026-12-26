// ISTANBUL - A LIVING CITY. Original project code.

#pragma once

#include "Components/ActorComponent.h"
#include "CoreMinimal.h"
#include "IstanbulBodyComponent.generated.h"

class USkeletalMeshComponent;
class UPoseableMeshComponent;
class USkinnedMeshComponent;
class UMaterialInstanceDynamic;

/** Where the limbs go while seated. Actor space of the seated character: origin at the pelvis, X forward, Y right, Z up, cm. */
USTRUCT(BlueprintType)
struct FIstanbulSeatedPose
{
	GENERATED_BODY()

	FVector FootL = FVector(38.f, -14.f, -46.f);   // ankle joints
	FVector FootR = FVector(38.f, 14.f, -46.f);
	FVector HandL = FVector(30.f, -16.f, 8.f);     // wrist joints
	FVector HandR = FVector(30.f, 16.f, 8.f);
	float TorsoLeanDeg = 4.f;                      // forward lean of the upper body
	float HeadPitchDeg = 0.f;                      // positive looks down
	float HeadYawDeg = 0.f;                        // positive looks right
	float HeadRollDeg = 0.f;
	float FootPitchDeg = 0.f;                      // positive points the toes down
	float FingerCurl = 0.25f;                      // 0 open hand .. 1 fist
	float KneeSpread = 0.12f;                      // how far the knees point outward
	bool bHandsOnTargets = true;
};

/**
 * The visible body of a character (player and pedestrians).
 *
 * 1. Realistic body: when the MetaHuman sample content is installed locally (Content/MetaHumans, Epic content, not in the repository),
 *    its skinned parts are attached and follow the animated mannequin skeleton through leader pose; the mannequin itself is hidden.
 *    Without that content the mannequin stays visible, so the game always runs.
 * 2. Seated pose: a procedural pose (two-bone IK for arms and legs, spine lean, head look, finger curl) written into a poseable mesh
 *    that the visible parts follow while riding a motorcycle or sitting on a bench. No animation assets are needed.
 */
UCLASS(ClassGroup = (Istanbul), meta = (BlueprintSpawnableComponent))
class ISTANBULLIVINGCITY_API UIstanbulBodyComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UIstanbulBodyComponent();

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Call once the animated mesh has its skeletal mesh. Seed picks clothing colours and small differences; 0 keeps the default look. */
	void Setup(USkeletalMeshComponent* InAnimatedMesh, int32 Seed, bool bIsPlayer);

	UFUNCTION(BlueprintPure, Category = "Istanbul|Body")
	bool HasRealisticBody() const { return RealisticActor != nullptr; }

	void SetBodyHidden(bool bHidden);
	void SetOwnerNoSee(bool bNoSee);

	void BeginSeatedPose();
	void UpdateSeatedPose(const FIstanbulSeatedPose& Pose);
	void EndSeatedPose();
	bool IsSeated() const { return bSeated; }

	/** World position of a bone of the pose that is currently shown (tests and diagnostics). */
	FVector GetShownBoneLocation(FName Bone) const;

	/** One line per visible part: leader, animation, visibility (diagnostics). */
	FString Describe() const;

	/** Asset used for the realistic body. */
	static const TCHAR* RealisticClassPath;

private:
	void SetLeader(USkinnedMeshComponent* Leader);
	void ApplyVariation(int32 Seed);

	UPROPERTY(Transient)
	TObjectPtr<USkeletalMeshComponent> AnimatedMesh;

	UPROPERTY(Transient)
	TObjectPtr<UPoseableMeshComponent> PoseMesh;

	UPROPERTY(Transient)
	TObjectPtr<AActor> RealisticActor;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Parts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> VariationMIDs;

	bool bSeated = false;
	bool bLogPose = false;
	bool bHiddenBody = false;
};
