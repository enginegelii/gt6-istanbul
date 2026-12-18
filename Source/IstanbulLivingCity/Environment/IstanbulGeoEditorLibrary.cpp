// ISTANBUL - A LIVING CITY. Original project code.

#include "Environment/IstanbulGeoEditorLibrary.h"

#include "Engine/World.h"
#include "IstanbulLivingCity.h"
#include "Landscape.h"
#include "LandscapeInfo.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"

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
