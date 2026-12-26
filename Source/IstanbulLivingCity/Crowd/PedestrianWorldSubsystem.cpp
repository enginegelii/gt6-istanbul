// ISTANBUL - A LIVING CITY. Original project code.

#include "Crowd/PedestrianWorldSubsystem.h"

#include "Crowd/IstanbulPedestrian.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "IstanbulLivingCity.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace CrowdConst
{
	const float Cell = 4000.f;
}

bool UPedestrianWorldSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void UPedestrianWorldSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Random.Initialize(1923);
	if (InWorld.GetMapName().Contains(TEXT("L_Istanbul")))
	{
		LoadNetwork(FPaths::ProjectContentDir() / TEXT("City/Data/network.json"));
	}
}

bool UPedestrianWorldSubsystem::LoadNetwork(const FString& FilePath)
{
	Lines.Reset();
	Grid.Reset();
	FString Text;
	TSharedPtr<FJsonObject> Root;
	if (!FFileHelper::LoadFileToString(Text, *FilePath) || !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root.IsValid())
	{
		UE_LOG(LogIstanbul, Warning, TEXT("Crowd: no walk lines at %s"), *FilePath);
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* Walks = nullptr;
	if (!Root->TryGetArrayField(TEXT("walks"), Walks))
	{
		return false;
	}
	for (const TSharedPtr<FJsonValue>& Value : *Walks)
	{
		const TSharedPtr<FJsonObject> Obj = Value->AsObject();
		FWalkLine Line;
		for (const TSharedPtr<FJsonValue>& P : Obj->GetArrayField(TEXT("p")))
		{
			const TArray<TSharedPtr<FJsonValue>>& A = P->AsArray();
			Line.Points.Add(FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()));
		}
		if (Line.Points.Num() < 2)
		{
			continue;
		}
		Line.Width = float(Obj->GetNumberField(TEXT("w"))) * 100.f;
		Line.Kind = int32(Obj->GetNumberField(TEXT("k")));
		for (int32 i = 1; i < Line.Points.Num(); ++i)
		{
			Line.Length += FVector::Dist(Line.Points[i - 1], Line.Points[i]);
		}
		const int32 Index = Lines.Add(MoveTemp(Line));
		for (const FVector& P : Lines[Index].Points)
		{
			Grid.FindOrAdd(FIntPoint(FMath::FloorToInt(P.X / CrowdConst::Cell), FMath::FloorToInt(P.Y / CrowdConst::Cell))).AddUnique(Index);
		}
	}
	UE_LOG(LogIstanbul, Log, TEXT("Crowd: %d walk lines loaded"), Lines.Num());
	return Lines.Num() > 0;
}

void UPedestrianWorldSubsystem::RegisterStationary(AIstanbulPedestrian* Pedestrian)
{
	Stationary.Add(Pedestrian);
}

void UPedestrianWorldSubsystem::ShowLine(const FText& Line, float Seconds)
{
	CurrentLine = Line;
	LineUntil = GetWorld()->GetTimeSeconds() + Seconds;
}

FText UPedestrianWorldSubsystem::GetCurrentLine() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < LineUntil ? CurrentLine : FText::GetEmpty();
}

AIstanbulPedestrian* UPedestrianWorldSubsystem::SpawnOnLine(int32 LineIndex, int32 Segment)
{
	UWorld* World = GetWorld();
	if (!World || !Lines.IsValidIndex(LineIndex))
	{
		return nullptr;
	}
	const FWalkLine& Line = Lines[LineIndex];
	Segment = FMath::Clamp(Segment, 0, Line.Points.Num() - 2);
	const int32 Direction = Random.FRand() < 0.5f ? 1 : -1;
	const FVector A = Line.Points[Segment], B = Line.Points[Segment + 1];
	const FVector Along = (B - A).GetSafeNormal2D() * float(Direction);
	const FVector Right(-Along.Y, Along.X, 0.f);
	const float Offset = FMath::Min(Line.Width * Random.FRandRange(0.12f, 0.38f), 170.f);
	const FVector Location = FMath::Lerp(A, B, Random.FRand()) + Right * Offset + FVector(0.f, 0.f, 100.f);
	const FTransform Transform(Along.Rotation(), Location);
	AIstanbulPedestrian* P = World->SpawnActorDeferred<AIstanbulPedestrian>(AIstanbulPedestrian::StaticClass(), Transform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!P)
	{
		return nullptr;
	}
	// Who is out on this kind of path.
	const float R = Random.FRand();
	if (Line.Kind == 2)
	{
		P->PedRole = R < 0.35f ? EPedestrianRole::Tourist : R < 0.5f ? EPedestrianRole::Jogger : R < 0.6f ? EPedestrianRole::Elderly : R < 0.8f ? EPedestrianRole::Resident : EPedestrianRole::Student;
	}
	else if (Line.Kind == 3)
	{
		P->PedRole = R < 0.4f ? EPedestrianRole::Tourist : R < 0.65f ? EPedestrianRole::OfficeWorker : EPedestrianRole::Resident;
	}
	else
	{
		P->PedRole = R < 0.3f ? EPedestrianRole::Resident : R < 0.5f ? EPedestrianRole::OfficeWorker : R < 0.7f ? EPedestrianRole::Tourist : R < 0.87f ? EPedestrianRole::Student : EPedestrianRole::Elderly;
	}
	P->BodyVariant = Random.RandRange(0, 1);
	P->WalkSpeed = P->PedRole == EPedestrianRole::Jogger ? Random.FRandRange(290.f, 340.f) : P->PedRole == EPedestrianRole::Elderly ? Random.FRandRange(75.f, 95.f)
		: P->PedRole == EPedestrianRole::OfficeWorker ? Random.FRandRange(150.f, 175.f) : P->PedRole == EPedestrianRole::Tourist ? Random.FRandRange(95.f, 125.f) : Random.FRandRange(120.f, 150.f);
	P->Line = LineIndex;
	P->Segment = Segment;
	P->Direction = Direction;
	P->SideOffset = Offset;
	P->FinishSpawning(Transform);
	const float Scale = Random.FRandRange(0.93f, 1.05f);
	P->SetActorScale3D(FVector(Scale));
	Walkers.Add(P);
	return P;
}

void UPedestrianWorldSubsystem::TrySpawn(const FVector& ViewLocation, const FVector& ViewForward)
{
	if (Walkers.Num() >= MaxPedestrians || Grid.IsEmpty())
	{
		return;
	}
	const FIntPoint Center(FMath::FloorToInt(ViewLocation.X / CrowdConst::Cell), FMath::FloorToInt(ViewLocation.Y / CrowdConst::Cell));
	const int32 R = FMath::CeilToInt(SpawnRadiusMax / CrowdConst::Cell);
	for (int32 Try = 0; Try < 10; ++Try)
	{
		const TArray<int32>* List = Grid.Find(FIntPoint(Center.X + Random.RandRange(-R, R), Center.Y + Random.RandRange(-R, R)));
		if (!List || List->IsEmpty())
		{
			continue;
		}
		const int32 LineIndex = (*List)[Random.RandRange(0, List->Num() - 1)];
		const FWalkLine& Line = Lines[LineIndex];
		const int32 Segment = Random.RandRange(0, Line.Points.Num() - 2);
		const FVector P = Line.Points[Segment];
		const float Dist = FVector::Dist2D(P, ViewLocation);
		if (Dist < SpawnRadiusMin || Dist > SpawnRadiusMax || FMath::Abs(P.Z - ViewLocation.Z) > 3000.f)
		{
			continue;
		}
		// Appear behind the camera, or far enough that a person stepping out of a doorway is not noticed.
		const float Facing = FVector::DotProduct((P - ViewLocation).GetSafeNormal(), ViewForward);
		if (Facing > 0.3f && Dist < 6000.f)
		{
			continue;
		}
		// Promenades and bridges are busier than back streets.
		if (Line.Kind < 2 && Random.FRand() < 0.35f)
		{
			continue;
		}
		if (SpawnOnLine(LineIndex, Segment))
		{
			return;
		}
	}
}

int32 UPedestrianWorldSubsystem::FindContinuation(const FVector& From, int32 Exclude, int32& OutSegment, int32& OutDirection)
{
	const TArray<int32>* List = Grid.Find(FIntPoint(FMath::FloorToInt(From.X / CrowdConst::Cell), FMath::FloorToInt(From.Y / CrowdConst::Cell)));
	if (!List)
	{
		return INDEX_NONE;
	}
	TArray<TTuple<int32, int32, int32>, TInlineAllocator<8>> Options;
	for (const int32 Index : *List)
	{
		if (Index == Exclude)
		{
			continue;
		}
		const FWalkLine& Line = Lines[Index];
		if (FVector::DistSquared(Line.Points[0], From) < FMath::Square(700.f))
		{
			Options.Emplace(Index, 0, 1);
		}
		else if (FVector::DistSquared(Line.Points.Last(), From) < FMath::Square(700.f))
		{
			Options.Emplace(Index, Line.Points.Num() - 2, -1);
		}
	}
	if (Options.IsEmpty())
	{
		return INDEX_NONE;
	}
	const auto& Pick = Options[Random.RandRange(0, Options.Num() - 1)];
	OutSegment = Pick.Get<1>();
	OutDirection = Pick.Get<2>();
	return Pick.Get<0>();
}

void UPedestrianWorldSubsystem::UpdateWalker(AIstanbulPedestrian* Walker, float DeltaTime, const FVector& PlayerLocation)
{
	if (Walker->IsDown())
	{
		Walker->UpdateDown(DeltaTime);
		return;
	}
	if (Walker->PauseTime > 0.f)
	{
		Walker->PauseTime -= DeltaTime;
		if (FVector::DistSquared(PlayerLocation, Walker->GetActorLocation()) < FMath::Square(350.f))
		{
			Walker->FaceTowards(PlayerLocation, DeltaTime);
		}
		return;
	}
	if (!Lines.IsValidIndex(Walker->Line))
	{
		return;
	}
	const FWalkLine* Line = &Lines[Walker->Line];
	const FVector Location = Walker->GetActorLocation();
	int32 TargetIndex = Walker->Direction > 0 ? Walker->Segment + 1 : Walker->Segment;
	TargetIndex = FMath::Clamp(TargetIndex, 0, Line->Points.Num() - 1);
	const int32 FromIndex = FMath::Clamp(TargetIndex - Walker->Direction, 0, Line->Points.Num() - 1);
	const FVector Along = (Line->Points[TargetIndex] - Line->Points[FromIndex]).GetSafeNormal2D();
	const FVector Right(-Along.Y, Along.X, 0.f);
	const FVector Target = Line->Points[TargetIndex] + Right * Walker->SideOffset;
	const FVector To = Target - Location;
	if (To.SizeSquared2D() < FMath::Square(90.f) || FVector::DotProduct(To, Along) < 0.f)
	{
		// Reached this point: next segment, a connected path, or turn back.
		const int32 NextSegment = Walker->Segment + Walker->Direction;
		if (NextSegment >= 0 && NextSegment <= Line->Points.Num() - 2)
		{
			Walker->Segment = NextSegment;
		}
		else
		{
			int32 Segment = 0, Direction = 1;
			const int32 Next = FindContinuation(Line->Points[TargetIndex], Walker->Line, Segment, Direction);
			if (Next != INDEX_NONE && Random.FRand() < 0.9f)
			{
				Walker->Line = Next;
				Walker->Segment = Segment;
				Walker->Direction = Direction;
				Walker->SideOffset = FMath::Min(Walker->SideOffset, Lines[Next].Width * 0.4f);
			}
			else
			{
				Walker->Direction = -Walker->Direction;
				Walker->PauseTime = Random.FRandRange(1.f, 4.f); // looks around before heading back
			}
		}
		if (Walker->PedRole == EPedestrianRole::Tourist && Random.FRand() < 0.12f)
		{
			Walker->PauseTime = Random.FRandRange(3.f, 9.f); // stops to look at the view
		}
		return;
	}
	Walker->AddMovementInput(To.GetSafeNormal2D(), 1.f);

	// Recover when wedged against something.
	Walker->StuckTime = FVector::DistSquared2D(Location, Walker->LastLocation) < FMath::Square(Walker->WalkSpeed * DeltaTime * 0.25f) ? Walker->StuckTime + DeltaTime : 0.f;
	Walker->LastLocation = Location;
	if (Walker->StuckTime > 2.5f)
	{
		Walker->StuckTime = 0.f;
		Walker->SideOffset = -Walker->SideOffset * 0.5f;
		Walker->Direction = -Walker->Direction;
	}
}

void UPedestrianWorldSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	FVector ViewLocation;
	FRotator ViewRotation;
	PC->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector PlayerLocation = PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : ViewLocation;
	const FVector ViewForward = ViewRotation.Vector();
	DeltaTime = FMath::Min(DeltaTime, 0.1f);

	for (int32 i = Stationary.Num() - 1; i >= 0; --i)
	{
		AIstanbulPedestrian* P = Stationary[i].Get();
		if (!P)
		{
			Stationary.RemoveAtSwap(i);
		}
		else if (P->IsDown())
		{
			P->UpdateDown(DeltaTime);
		}
		else if (FVector::DistSquared(PlayerLocation, P->GetActorLocation()) < FMath::Square(450.f))
		{
			P->FaceTowards(PlayerLocation, DeltaTime); // vendors turn to a customer
		}
	}
	if (Lines.IsEmpty())
	{
		return;
	}
	SpawnTimer -= DeltaTime;
	if (SpawnTimer <= 0.f)
	{
		SpawnTimer = 0.1f;
		TrySpawn(PlayerLocation, ViewForward);
	}
	for (int32 i = Walkers.Num() - 1; i >= 0; --i)
	{
		AIstanbulPedestrian* Walker = Walkers[i].Get();
		if (!Walker)
		{
			Walkers.RemoveAtSwap(i);
			continue;
		}
		const float Dist = FVector::Dist2D(Walker->GetActorLocation(), PlayerLocation);
		const bool bFell = Walker->GetActorLocation().Z < -300.f; // walked off a quay
		if (Dist > DespawnRadius || bFell)
		{
			Walker->Destroy();
			Walkers.RemoveAtSwap(i);
			continue;
		}
		UpdateWalker(Walker, DeltaTime, PlayerLocation);
	}
}
