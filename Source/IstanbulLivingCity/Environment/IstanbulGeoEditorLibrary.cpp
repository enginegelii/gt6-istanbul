// ISTANBUL - A LIVING CITY. Original project code.

#include "Environment/IstanbulGeoEditorLibrary.h"

#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "IstanbulLivingCity.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/Package.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "FileHelpers.h"
#endif

ALandscape* UIstanbulGeoEditorLibrary::CreateLandscapeFromR16(UObject* WorldContextObject, const FString& R16Path, int32 SizeX, int32 SizeY,
	int32 QuadsPerSection, int32 SectionsPerComponent, FVector Location, FVector Scale, UMaterialInterface* Material, const FString& Label)
{
#if WITH_EDITOR
	UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	if (!World)
	{
		UE_LOG(LogIstanbul, Error, TEXT("CreateLandscapeFromR16: no world"));
		return nullptr;
	}
	const int32 QuadsPerComponent = QuadsPerSection * SectionsPerComponent;
	if (QuadsPerComponent <= 0 || (SizeX - 1) % QuadsPerComponent != 0 || (SizeY - 1) % QuadsPerComponent != 0)
	{
		UE_LOG(LogIstanbul, Error, TEXT("CreateLandscapeFromR16: size %dx%d does not fit %d quads per component"), SizeX, SizeY, QuadsPerComponent);
		return nullptr;
	}

	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *R16Path) || Bytes.Num() != SizeX * SizeY * 2)
	{
		UE_LOG(LogIstanbul, Error, TEXT("CreateLandscapeFromR16: cannot read %s (got %d bytes, expected %d)"), *R16Path, Bytes.Num(), SizeX * SizeY * 2);
		return nullptr;
	}
	TArray<uint16> Heights;
	Heights.SetNumUninitialized(SizeX * SizeY);
	for (int32 i = 0; i < Heights.Num(); ++i)
	{
		Heights[i] = uint16(Bytes[2 * i]) | (uint16(Bytes[2 * i + 1]) << 8);
	}

	ALandscape* Landscape = World->SpawnActor<ALandscape>(Location, FRotator::ZeroRotator);
	if (!Landscape)
	{
		return nullptr;
	}
	Landscape->LandscapeMaterial = Material;
	Landscape->SetActorRelativeScale3D(Scale);
	Landscape->StaticLightingLOD = 0;

	TMap<FGuid, TArray<uint16>> HeightDataPerLayers;
	HeightDataPerLayers.Add(FGuid(), MoveTemp(Heights));
	TMap<FGuid, TArray<FLandscapeImportLayerInfo>> MaterialLayerDataPerLayers;
	MaterialLayerDataPerLayers.Add(FGuid(), TArray<FLandscapeImportLayerInfo>());

	Landscape->Import(FGuid::NewGuid(), 0, 0, SizeX - 1, SizeY - 1, SectionsPerComponent, QuadsPerSection, HeightDataPerLayers,
		*R16Path, MaterialLayerDataPerLayers, ELandscapeImportAlphamapType::Additive, TArrayView<const FLandscapeLayer>());

	if (ULandscapeInfo* Info = Landscape->GetLandscapeInfo())
	{
		Info->UpdateLayerInfoMap(Landscape);
	}
	if (!Label.IsEmpty())
	{
		Landscape->SetActorLabel(Label);
	}
	UE_LOG(LogIstanbul, Log, TEXT("Landscape %s created: %dx%d at %s scale %s"), *Landscape->GetName(), SizeX, SizeY, *Location.ToString(), *Scale.ToString());
	return Landscape;
#else
	return nullptr;
#endif
}


UStaticMesh* UIstanbulGeoEditorLibrary::ImportCityMesh(const FString& FilePath, const FString& AssetPath, const TMap<FString, UMaterialInterface*>& Materials,
	UMaterialInterface* Fallback, bool bNanite, bool bCollision, bool bExactFallback)
{
#if WITH_EDITOR
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *FilePath) || Bytes.Num() < 16 || FMemory::Memcmp(Bytes.GetData(), "ILCM", 4) != 0)
	{
		UE_LOG(LogIstanbul, Error, TEXT("ImportCityMesh: cannot read %s"), *FilePath);
		return nullptr;
	}
	const uint8* Ptr = Bytes.GetData() + 4;
	const uint8* End = Bytes.GetData() + Bytes.Num();
	auto Read = [&Ptr](void* Dst, int64 Size) { FMemory::Memcpy(Dst, Ptr, Size); Ptr += Size; };
	uint32 NumV = 0, NumT = 0, NumM = 0;
	Read(&NumV, 4); Read(&NumT, 4); Read(&NumM, 4);
	TArray<FName> Slots;
	for (uint32 i = 0; i < NumM; ++i)
	{
		uint16 Len = 0;
		Read(&Len, 2);
		const FUTF8ToTCHAR Conv(reinterpret_cast<const ANSICHAR*>(Ptr), Len);
		Slots.Add(FName(FString(Conv.Length(), Conv.Get())));
		Ptr += Len;
	}
	const int64 Need = int64(NumV) * (12 + 12 + 8 + 4) + int64(NumT) * (12 + 2);
	if (NumV == 0 || NumT == 0 || End - Ptr < Need)
	{
		UE_LOG(LogIstanbul, Error, TEXT("ImportCityMesh: %s is empty or truncated"), *FilePath);
		return nullptr;
	}
	const FVector3f* Pos = reinterpret_cast<const FVector3f*>(Ptr); Ptr += int64(NumV) * 12;
	const FVector3f* Nrm = reinterpret_cast<const FVector3f*>(Ptr); Ptr += int64(NumV) * 12;
	const FVector2f* UVs = reinterpret_cast<const FVector2f*>(Ptr); Ptr += int64(NumV) * 8;
	const FColor* Col = reinterpret_cast<const FColor*>(Ptr); Ptr += int64(NumV) * 4; // bytes are R,G,B,A in the file
	const uint32* Idx = reinterpret_cast<const uint32*>(Ptr); Ptr += int64(NumT) * 12;
	const uint16* TriMat = reinterpret_cast<const uint16*>(Ptr);

	const FString AssetName = FPackageName::GetLongPackageAssetName(AssetPath);
	UPackage* Package = CreatePackage(*AssetPath);
	Package->FullyLoad();
	UStaticMesh* Mesh = FindObject<UStaticMesh>(Package, *AssetName);
	const bool bNew = Mesh == nullptr;
	if (bNew)
	{
		Mesh = NewObject<UStaticMesh>(Package, FName(*AssetName), RF_Public | RF_Standalone);
	}
	else
	{
		Mesh->PreEditChange(nullptr);
		Mesh->SetNumSourceModels(0);
	}
	TArray<FStaticMaterial> StaticMaterials;
	for (const FName& Slot : Slots)
	{
		UMaterialInterface* const* Found = Materials.Find(Slot.ToString());
		FStaticMaterial M(Found && *Found ? *Found : Fallback, Slot, Slot);
		M.UVChannelData = FMeshUVChannelInfo(1.f);
		StaticMaterials.Add(M);
	}
	Mesh->SetStaticMaterials(StaticMaterials);
	Mesh->SetNumSourceModels(1);

	FMeshDescription* MD = Mesh->CreateMeshDescription(0);
	FStaticMeshAttributes Attr(*MD);
	Attr.Register();
	MD->ReserveNewVertices(NumV);
	MD->ReserveNewVertexInstances(NumV);
	MD->ReserveNewTriangles(NumT);
	MD->ReserveNewPolygons(NumT);
	MD->ReserveNewEdges(NumT * 3);
	TVertexAttributesRef<FVector3f> Positions = Attr.GetVertexPositions();
	TVertexInstanceAttributesRef<FVector3f> Normals = Attr.GetVertexInstanceNormals();
	TVertexInstanceAttributesRef<FVector2f> UV0 = Attr.GetVertexInstanceUVs();
	TVertexInstanceAttributesRef<FVector4f> Colors = Attr.GetVertexInstanceColors();
	TPolygonGroupAttributesRef<FName> SlotNames = Attr.GetPolygonGroupMaterialSlotNames();
	TArray<FVertexInstanceID> VI;
	VI.SetNumUninitialized(NumV);
	for (uint32 i = 0; i < NumV; ++i)
	{
		const FVertexID V = MD->CreateVertex();
		Positions[V] = Pos[i];
		VI[i] = MD->CreateVertexInstance(V);
		Normals[VI[i]] = Nrm[i];
		UV0.Set(VI[i], 0, UVs[i]);
		const uint8* C = reinterpret_cast<const uint8*>(&Col[i]);
		Colors[VI[i]] = FVector4f(C[0] / 255.f, C[1] / 255.f, C[2] / 255.f, C[3] / 255.f);
	}
	TArray<FPolygonGroupID> Groups;
	for (const FName& Slot : Slots)
	{
		const FPolygonGroupID G = MD->CreatePolygonGroup();
		SlotNames[G] = Slot;
		Groups.Add(G);
	}
	for (uint32 t = 0; t < NumT; ++t)
	{
		const uint32 A = Idx[3 * t], B = Idx[3 * t + 1], C = Idx[3 * t + 2];
		if (A >= NumV || B >= NumV || C >= NumV || TriMat[t] >= NumM)
		{
			continue;
		}
		MD->CreateTriangle(Groups[TriMat[t]], { VI[A], VI[B], VI[C] });
	}

	FStaticMeshSourceModel& Src = Mesh->GetSourceModel(0);
	Src.BuildSettings.bRecomputeNormals = false;
	Src.BuildSettings.bRecomputeTangents = true;
	Src.BuildSettings.bUseMikkTSpace = true;
	Src.BuildSettings.bRemoveDegenerates = true;
	Src.BuildSettings.bGenerateLightmapUVs = false;
	Src.BuildSettings.bBuildReversedIndexBuffer = false;
	Src.BuildSettings.bUseFullPrecisionUVs = true;
	Src.BuildSettings.DistanceFieldResolutionScale = bNanite ? 1.0f : 0.5f;
	Mesh->CommitMeshDescription(0);

	FMeshNaniteSettings Nanite = Mesh->GetNaniteSettings();
	Nanite.bEnabled = bNanite;
	if (bExactFallback)
	{
		Nanite.FallbackTarget = ENaniteFallbackTarget::PercentTriangles;
		Nanite.FallbackPercentTriangles = 1.0f;
	}
	else
	{
		Nanite.FallbackTarget = ENaniteFallbackTarget::RelativeError;
		Nanite.FallbackRelativeError = 1.0f;
	}
	Mesh->SetNaniteSettings(Nanite);
	Mesh->bGenerateMeshDistanceField = true;
	Mesh->SetLightingGuid();
	Mesh->CreateBodySetup();
	if (UBodySetup* Body = Mesh->GetBodySetup())
	{
		Body->CollisionTraceFlag = bCollision ? CTF_UseComplexAsSimple : CTF_UseSimpleAsComplex;
		Body->bNeverNeedsCookedCollisionData = !bCollision;
		Body->DefaultInstance.SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	}
	Mesh->Build(true);
	Mesh->PostEditChange();
	Mesh->MarkPackageDirty();
	if (bNew)
	{
		FAssetRegistryModule::AssetCreated(Mesh);
	}
	return Mesh;
#else
	return nullptr;
#endif
}

int32 UIstanbulGeoEditorLibrary::AddCityInstances(AActor* Owner, UStaticMesh* Mesh, const TArray<FString>& Files, const FString& ComponentName, bool bCollision,
	float CullDistance, bool bCastShadow)
{
#if WITH_EDITOR
	if (!Owner || !Mesh)
	{
		return 0;
	}
	TArray<FTransform> Transforms;
	TArray<float> Custom;
	for (const FString& File : Files)
	{
		TArray<uint8> Bytes;
		if (!FFileHelper::LoadFileToArray(Bytes, *File))
		{
			continue;
		}
		const int32 Num = Bytes.Num() / 44;
		const float* F = reinterpret_cast<const float*>(Bytes.GetData());
		for (int32 i = 0; i < Num; ++i, F += 11)
		{
			Transforms.Emplace(FRotator(0.0, F[3], 0.0), FVector(F[0], F[1], F[2]), FVector(F[4], F[5], F[6]));
			Custom.Append(F + 7, 4);
		}
	}
	if (Transforms.IsEmpty())
	{
		return 0;
	}
	UInstancedStaticMeshComponent* Comp = NewObject<UInstancedStaticMeshComponent>(Owner, FName(*ComponentName), RF_Transactional);
	Comp->CreationMethod = EComponentCreationMethod::Instance;
	Comp->SetMobility(EComponentMobility::Static);
	Comp->SetStaticMesh(Mesh);
	Comp->SetCollisionProfileName(bCollision ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
	Comp->SetCastShadow(bCastShadow);
	Comp->SetCanEverAffectNavigation(false);
	Comp->NumCustomDataFloats = 4;
	if (CullDistance > 0.f)
	{
		Comp->SetCullDistances(int32(CullDistance * 0.8f), int32(CullDistance));
	}
	Comp->SetupAttachment(Owner->GetRootComponent());
	Owner->AddInstanceComponent(Comp);
	Comp->RegisterComponent();
	Comp->AddInstances(Transforms, false, true, false);
	Comp->PerInstanceSMCustomData = MoveTemp(Custom);
	Comp->MarkRenderStateDirty();
	Owner->MarkPackageDirty();
	return Transforms.Num();
#else
	return 0;
#endif
}

int32 UIstanbulGeoEditorLibrary::SaveCityPackages(const FString& ContentRoot)
{
#if WITH_EDITOR
	TArray<UPackage*> Dirty;
	FEditorFileUtils::GetDirtyContentPackages(Dirty);
	TArray<UPackage*> Mine;
	for (UPackage* P : Dirty)
	{
		if (P && P->GetName().StartsWith(ContentRoot))
		{
			Mine.Add(P);
		}
	}
	UEditorLoadingAndSavingUtils::SavePackages(Mine, false);
	return Mine.Num();
#else
	return 0;
#endif
}
