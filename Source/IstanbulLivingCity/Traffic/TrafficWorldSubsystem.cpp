// ISTANBUL - A LIVING CITY. Original project code.

#include "Traffic/TrafficWorldSubsystem.h"

#include "Components/BoxComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "IstanbulLivingCity.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Vehicles/IstanbulCar.h"

namespace TrafficConst
{
	const float Cell = 10000.f;      // lane lookup grid, cm
	const float Accel = 190.f;       // comfortable acceleration, cm/s^2
	const float Decel = 330.f;       // comfortable braking
	const float HardDecel = 900.f;   // emergency braking
	const float StandGap = 230.f;    // bumper-to-bumper gap when queueing
	const float Headway = 1.25f;     // seconds
	const float Cycle = 54.f;        // traffic light cycle, seconds
}

bool UTrafficWorldSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

void UTrafficWorldSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	Random.Initialize(1453);
	if (InWorld.GetMapName().Contains(TEXT("L_Istanbul")))
	{
		LoadNetwork(FPaths::ProjectContentDir() / TEXT("City/Data/network.json"));
	}
}

bool UTrafficWorldSubsystem::LoadNetwork(const FString& FilePath)
{
	Lanes.Reset();
	LaneGrid.Reset();
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *FilePath))
	{
		UE_LOG(LogIstanbul, Warning, TEXT("Traffic: no lane graph at %s"), *FilePath);
		return false;
	}
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		UE_LOG(LogIstanbul, Error, TEXT("Traffic: cannot parse %s"), *FilePath);
		return false;
	}
	const TArray<TSharedPtr<FJsonValue>>* JsonLanes = nullptr;
	if (!Root->TryGetArrayField(TEXT("lanes"), JsonLanes))
	{
		return false;
	}
	Lanes.Reserve(JsonLanes->Num());
	for (const TSharedPtr<FJsonValue>& Value : *JsonLanes)
	{
		const TSharedPtr<FJsonObject> Obj = Value->AsObject();
		FTrafficLane Lane;
		for (const TSharedPtr<FJsonValue>& P : Obj->GetArrayField(TEXT("p")))
		{
			const TArray<TSharedPtr<FJsonValue>>& A = P->AsArray();
			Lane.Points.Add(FVector(A[0]->AsNumber(), A[1]->AsNumber(), A[2]->AsNumber()));
		}
		for (const TSharedPtr<FJsonValue>& N : Obj->GetArrayField(TEXT("n")))
		{
			Lane.Next.Add(int32(N->AsNumber()));
		}
		Lane.SpeedLimit = float(Obj->GetNumberField(TEXT("v"))) * 27.7778f;
		Lane.bSignal = Obj->GetBoolField(TEXT("s"));
		Lane.Distance.Add(0.f);
		for (int32 i = 1; i < Lane.Points.Num(); ++i)
		{
			Lane.Distance.Add(Lane.Distance.Last() + FVector::Dist(Lane.Points[i - 1], Lane.Points[i]));
		}
		Lane.Length = Lane.Distance.Num() ? Lane.Distance.Last() : 0.f;
		// Comfortable cornering speed from the local bend (lateral acceleration about 2.2 m/s^2).
		Lane.CurveSpeed.Init(Lane.SpeedLimit, Lane.Points.Num());
		for (int32 i = 1; i + 1 < Lane.Points.Num(); ++i)
		{
			const FVector2D A = FVector2D(Lane.Points[i] - Lane.Points[i - 1]).GetSafeNormal();
			const FVector2D B = FVector2D(Lane.Points[i + 1] - Lane.Points[i]).GetSafeNormal();
			const float Angle = FMath::Acos(FMath::Clamp(FVector2D::DotProduct(A, B), -1.f, 1.f));
			if (Angle > 0.03f)
			{
				const float Seg = 0.5f * (Lane.Distance[i + 1] - Lane.Distance[i - 1]);
				const float Radius = Seg / Angle;
				Lane.CurveSpeed[i] = FMath::Clamp(FMath::Sqrt(220.f * Radius), 250.f, Lane.SpeedLimit);
			}
		}
		if (Lane.Points.Num() >= 2)
		{
			const FVector Dir = (Lane.Points.Last() - Lane.Points[Lane.Points.Num() - 2]).GetSafeNormal2D();
			Lane.Phase = FMath::Abs(Dir.X) > FMath::Abs(Dir.Y) ? 0 : 1;
			const FVector End = Lane.Points.Last();
			// Lights of one junction share an offset; neighbouring junctions are out of step.
			Lane.SignalOffset = float((FMath::RoundToInt(End.X / 4000.f) * 73 + FMath::RoundToInt(End.Y / 4000.f) * 151) % 54);
			Lane.Mid = FVector2D(Lane.Points[Lane.Points.Num() / 2]);
		}
		Lanes.Add(MoveTemp(Lane));
	}
	for (int32 i = 0; i < Lanes.Num(); ++i)
	{
		Lanes[i].Next.RemoveAll([this](int32 N) { return !Lanes.IsValidIndex(N); });
		if (Lanes[i].Length > 600.f)
		{
			LaneGrid.FindOrAdd(FIntPoint(FMath::FloorToInt(Lanes[i].Mid.X / TrafficConst::Cell), FMath::FloorToInt(Lanes[i].Mid.Y / TrafficConst::Cell))).Add(i);
		}
	}
	UE_LOG(LogIstanbul, Log, TEXT("Traffic: %d lanes loaded from %s"), Lanes.Num(), *FilePath);
	return Lanes.Num() > 0;
}

bool UTrafficWorldSubsystem::IsGreen(const FTrafficLane& Lane, float& OutSecondsToChange) const
{
	OutSecondsToChange = 0.f;
	if (!Lane.bSignal)
	{
		return true;
	}
	// Two phases: 23 s green, 3 s amber (treated as red by approaching cars), 1 s all red.
	const float T = FMath::Fmod(SignalClock + Lane.SignalOffset + (Lane.Phase == 1 ? TrafficConst::Cycle * 0.5f : 0.f), TrafficConst::Cycle);
	if (T < 23.f)
	{
		OutSecondsToChange = 23.f - T;
		return true;
	}
	OutSecondsToChange = TrafficConst::Cycle - T;
	return false;
}

float UTrafficWorldSubsystem::GetAverageSpeedKmh() const
{
	float Sum = 0.f;
	for (const FTrafficAgent& A : Agents)
	{
		Sum += A.Speed;
	}
	return Agents.Num() ? Sum / Agents.Num() / 27.7778f : 0.f;
}

bool UTrafficWorldSubsystem::GetViewPoint(FVector& OutLocation, FVector& OutForward) const
{
	const UWorld* World = GetWorld();
	const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return false;
	}
	FRotator Rot;
	PC->GetPlayerViewPoint(OutLocation, Rot);
	OutForward = Rot.Vector();
	if (const APawn* Pawn = PC->GetPawn())
	{
		OutLocation = Pawn->GetActorLocation(); // density follows the player, not a far photo camera
	}
	return true;
}

void UTrafficWorldSubsystem::SamplePose(const FTrafficAgent& Agent, float Offset, FVector& OutLocation, FVector& OutTangent) const
{
	const FTrafficLane& Lane = Lanes[Agent.Lane];
	float S = Agent.S + Offset;
	if (S <= Lane.Length || !Lanes.IsValidIndex(Agent.NextLane))
	{
		S = FMath::Clamp(S, 0.f, Lane.Length);
		int32 i = 1;
		while (i < Lane.Distance.Num() - 1 && Lane.Distance[i] < S)
		{
			++i;
		}
		const float Seg = FMath::Max(Lane.Distance[i] - Lane.Distance[i - 1], 1.f);
		const float A = (S - Lane.Distance[i - 1]) / Seg;
		OutLocation = FMath::Lerp(Lane.Points[i - 1], Lane.Points[i], A);
		OutTangent = (Lane.Points[i] - Lane.Points[i - 1]).GetSafeNormal();
		return;
	}
	// Junction connector: a quadratic curve from this lane's end to the next lane's start.
	const FTrafficLane& Next = Lanes[Agent.NextLane];
	const FVector P0 = Lane.Points.Last();
	const FVector P2 = Next.Points[0];
	const FVector D0 = (P0 - Lane.Points[Lane.Points.Num() - 2]).GetSafeNormal();
	const FVector D2 = (Next.Points[1] - P2).GetSafeNormal();
	const float Reach = FVector::Dist(P0, P2) * 0.5f;
	const FVector P1 = 0.5f * ((P0 + D0 * Reach) + (P2 - D2 * Reach));
	const float T = FMath::Clamp((S - Lane.Length) / FMath::Max(Agent.ConnectorLength, 1.f), 0.f, 1.f);
	if (S - Lane.Length > Agent.ConnectorLength)
	{
		// Already past the connector (look-ahead sample): continue on the next lane.
		const float Over = FMath::Min(S - Lane.Length - Agent.ConnectorLength, Next.Length);
		int32 i = 1;
		while (i < Next.Distance.Num() - 1 && Next.Distance[i] < Over)
		{
			++i;
		}
		const float Seg = FMath::Max(Next.Distance[i] - Next.Distance[i - 1], 1.f);
		OutLocation = FMath::Lerp(Next.Points[i - 1], Next.Points[i], (Over - Next.Distance[i - 1]) / Seg);
		OutTangent = (Next.Points[i] - Next.Points[i - 1]).GetSafeNormal();
		return;
	}
	OutLocation = FMath::Square(1.f - T) * P0 + 2.f * (1.f - T) * T * P1 + T * T * P2;
	OutTangent = (2.f * (1.f - T) * (P1 - P0) + 2.f * T * (P2 - P1)).GetSafeNormal();
}

int32 UTrafficWorldSubsystem::ChooseNext(int32 LaneIndex)
{
	const FTrafficLane& Lane = Lanes[LaneIndex];
	if (Lane.Next.IsEmpty())
	{
		return INDEX_NONE;
	}
	// Prefer continuing roads over dead ends, and going roughly straight over sharp turns.
	const FVector Dir = (Lane.Points.Last() - Lane.Points[Lane.Points.Num() - 2]).GetSafeNormal2D();
	float Total = 0.f;
	TArray<float, TInlineAllocator<6>> Weights;
	for (const int32 N : Lane.Next)
	{
		const FTrafficLane& Next = Lanes[N];
		const FVector NDir = (Next.Points[1] - Next.Points[0]).GetSafeNormal2D();
		float W = 0.35f + FMath::Max(0.f, FVector::DotProduct(Dir, NDir));
		if (Next.Next.IsEmpty())
		{
			W *= 0.08f;
		}
		W *= FMath::Clamp(Next.SpeedLimit / 1100.f, 0.5f, 1.6f);
		Weights.Add(W);
		Total += W;
	}
	float Pick = Random.FRandRange(0.f, Total);
	for (int32 i = 0; i < Weights.Num(); ++i)
	{
		Pick -= Weights[i];
		if (Pick <= 0.f)
		{
			return Lane.Next[i];
		}
	}
	return Lane.Next.Last();
}

AIstanbulCar* UTrafficWorldSubsystem::SpawnCarOnLane(int32 LaneIndex, float Distance)
{
	UWorld* World = GetWorld();
	if (!World || !Lanes.IsValidIndex(LaneIndex) || Lanes[LaneIndex].Points.Num() < 2)
	{
		return nullptr;
	}
	FTrafficAgent Agent;
	Agent.Lane = LaneIndex;
	Agent.S = FMath::Clamp(Distance, 0.f, Lanes[LaneIndex].Length);
	Agent.NextLane = ChooseNext(LaneIndex);
	Agent.Temper = Random.FRandRange(0.82f, 1.12f);
	Agent.Speed = Lanes[LaneIndex].SpeedLimit * 0.5f;
	if (Lanes.IsValidIndex(Agent.NextLane))
	{
		Agent.ConnectorLength = FVector::Dist(Lanes[LaneIndex].Points.Last(), Lanes[Agent.NextLane].Points[0]) * 1.08f;
	}
	FVector Tangent;
	SamplePose(Agent, 0.f, Agent.Location, Tangent);
	Agent.Rotation = Tangent.Rotation();

	// Istanbul street mix: many taxis, hatchbacks and sedans, some SUVs and minibuses, a few buses on main roads.
	static const EIstanbulCarType Mix[] = { EIstanbulCarType::Taxi, EIstanbulCarType::Taxi, EIstanbulCarType::Taxi, EIstanbulCarType::Hatchback, EIstanbulCarType::Hatchback,
		EIstanbulCarType::Hatchback, EIstanbulCarType::Sedan, EIstanbulCarType::Sedan, EIstanbulCarType::Sedan, EIstanbulCarType::SUV, EIstanbulCarType::SUV, EIstanbulCarType::Van, EIstanbulCarType::Bus };
	EIstanbulCarType Type = Mix[Random.RandRange(0, UE_ARRAY_COUNT(Mix) - 1)];
	if (Type == EIstanbulCarType::Bus && Lanes[LaneIndex].SpeedLimit < 1300.f)
	{
		Type = EIstanbulCarType::Van;
	}
	static const FLinearColor Paints[] = { FLinearColor(0.85f, 0.85f, 0.84f), FLinearColor(0.72f, 0.73f, 0.75f), FLinearColor(0.03f, 0.03f, 0.035f), FLinearColor(0.25f, 0.26f, 0.28f),
		FLinearColor(0.45f, 0.04f, 0.04f), FLinearColor(0.05f, 0.12f, 0.30f), FLinearColor(0.55f, 0.56f, 0.52f), FLinearColor(0.10f, 0.18f, 0.12f), FLinearColor(0.35f, 0.24f, 0.14f) };
	FLinearColor Paint = Paints[Random.RandRange(0, UE_ARRAY_COUNT(Paints) - 1)];
	if (Type == EIstanbulCarType::Taxi) { Paint = FLinearColor(0.95f, 0.66f, 0.02f); }
	if (Type == EIstanbulCarType::Van) { Paint = Random.FRand() < 0.6f ? FLinearColor(0.10f, 0.32f, 0.62f) : FLinearColor(0.85f, 0.80f, 0.62f); } // dolmus blue / cream
	if (Type == EIstanbulCarType::Bus) { Paint = Random.FRand() < 0.5f ? FLinearColor(0.72f, 0.10f, 0.10f) : FLinearColor(0.88f, 0.72f, 0.12f); }

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FIstanbulCarSpec Spec = AIstanbulCar::MakeSpec(Type);
	const FTransform SpawnTransform(Agent.Rotation, Agent.Location + FVector(0, 0, Spec.BodyCenterZ));
	AIstanbulCar* Car = World->SpawnActorDeferred<AIstanbulCar>(AIstanbulCar::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Car)
	{
		return nullptr;
	}
	Car->CarType = Type;
	Car->Paint = Paint;
	Car->FinishSpawning(SpawnTransform);
	Car->SetAIControlled(true);
	Car->Tags.Add(TEXT("Traffic"));
	Agent.HalfLength = Spec.BodyExtent.X + 4.f;
	Agent.Car = Car;
	Agent.NextProbe = Random.FRandRange(0.f, 0.2f);
	Car->SetKinematicPose(Agent.Location, Agent.Rotation, Agent.Speed, 0.f, 0.f);
	Agents.Add(Agent);
	return Car;
}

void UTrafficWorldSubsystem::TrySpawn(const FVector& ViewLocation, const FVector& ViewForward)
{
	const int32 Wanted = FMath::RoundToInt(MaxCars * FMath::Clamp(DensityScale, 0.f, 2.f));
	if (Agents.Num() >= Wanted || LaneGrid.IsEmpty())
	{
		return;
	}
	const FIntPoint Center(FMath::FloorToInt(ViewLocation.X / TrafficConst::Cell), FMath::FloorToInt(ViewLocation.Y / TrafficConst::Cell));
	const int32 R = FMath::CeilToInt(SpawnRadiusMax / TrafficConst::Cell);
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const FIntPoint Cell(Center.X + Random.RandRange(-R, R), Center.Y + Random.RandRange(-R, R));
		const TArray<int32>* List = LaneGrid.Find(Cell);
		if (!List || List->IsEmpty())
		{
			continue;
		}
		const int32 LaneIndex = (*List)[Random.RandRange(0, List->Num() - 1)];
		const FTrafficLane& Lane = Lanes[LaneIndex];
		if (Lane.Next.IsEmpty())
		{
			continue;
		}
		const float S = Random.FRandRange(0.15f, 0.7f) * Lane.Length;
		int32 i = 1;
		while (i < Lane.Distance.Num() - 1 && Lane.Distance[i] < S)
		{
			++i;
		}
		const FVector P = Lane.Points[i];
		const float Dist = FVector::Dist2D(P, ViewLocation);
		if (Dist < SpawnRadiusMin || Dist > SpawnRadiusMax)
		{
			continue;
		}
		// Never pop into view: only behind the camera, or far away.
		const float Facing = FVector::DotProduct((P - ViewLocation).GetSafeNormal(), ViewForward);
		if (Facing > 0.35f && Dist < 17000.f)
		{
			continue;
		}
		bool bFree = true;
		for (const FTrafficAgent& A : Agents)
		{
			if (FVector::DistSquared(A.Location, P) < FMath::Square(1400.f))
			{
				bFree = false;
				break;
			}
		}
		if (bFree && SpawnCarOnLane(LaneIndex, S))
		{
			return;
		}
	}
}

float UTrafficWorldSubsystem::ProbeObstacle(const FTrafficAgent& Agent, float LookAhead) const
{
	// One sweep along the path ahead: the player, pedestrians, the player's car and other physics objects.
	UWorld* World = GetWorld();
	FVector A, B, T0, T1;
	SamplePose(Agent, Agent.HalfLength + 40.f, A, T0);
	SamplePose(Agent, Agent.HalfLength + 40.f + LookAhead, B, T1);
	A.Z += 90.f;
	B.Z += 90.f;
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_Pawn);
	Objects.AddObjectTypesToQuery(ECC_PhysicsBody);
	Objects.AddObjectTypesToQuery(ECC_Vehicle);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(TrafficProbe), false, Agent.Car.Get());
	FHitResult Hit;
	if (World->SweepSingleByObjectType(Hit, A, B, FQuat::Identity, Objects, FCollisionShape::MakeSphere(85.f), Params))
	{
		if (const AIstanbulCar* Other = Cast<AIstanbulCar>(Hit.GetActor()))
		{
			if (Other->IsAIControlled())
			{
				return -1.f; // other traffic is handled by the lane logic (kinematic bodies answer the physics-body query)
			}
		}
		return Hit.Distance;
	}
	return -1.f;
}

void UTrafficWorldSubsystem::RemoveAgent(int32 Index)
{
	if (AIstanbulCar* Car = Agents[Index].Car.Get())
	{
		Car->Destroy();
	}
	Agents.RemoveAtSwap(Index);
}

void UTrafficWorldSubsystem::ReleaseCar(AIstanbulCar* Car)
{
	for (int32 i = 0; i < Agents.Num(); ++i)
	{
		if (Agents[i].Car.Get() == Car)
		{
			Car->Tags.Remove(TEXT("Traffic"));
			Agents.RemoveAtSwap(i);
			return;
		}
	}
}

void UTrafficWorldSubsystem::UpdateAgent(FTrafficAgent& Agent, int32 Index, float DeltaTime, const FVector& ViewLocation)
{
	const FTrafficLane& Lane = Lanes[Agent.Lane];
	const bool bOnConnector = Agent.S > Lane.Length;

	// Free-road speed: limit, driver temper, bends ahead.
	float Desired = Lane.SpeedLimit * Agent.Temper;
	if (!bOnConnector)
	{
		const float Look = Agent.S + FMath::Max(900.f, Agent.Speed * 1.6f);
		for (int32 i = 0; i < Lane.Distance.Num(); ++i)
		{
			if (Lane.Distance[i] >= Agent.S && Lane.Distance[i] <= Look)
			{
				Desired = FMath::Min(Desired, Lane.CurveSpeed[i]);
			}
		}
	}
	float Gap = BIG_NUMBER;   // free distance to something we must not hit
	float LeadSpeed = 0.f;
	const float ToEnd = Lane.Length - Agent.S;

	// Lane end: red light, dead end, or a turn to slow down for.
	if (!bOnConnector)
	{
		float Seconds = 0.f;
		if (!Lanes.IsValidIndex(Agent.NextLane))
		{
			Gap = FMath::Min(Gap, ToEnd - Agent.HalfLength);
		}
		else
		{
			const bool bGreen = IsGreen(Lane, Seconds);
			if (!bGreen && ToEnd > Agent.HalfLength * 0.3f)
			{
				Gap = FMath::Min(Gap, ToEnd - Agent.HalfLength - 60.f);
			}
			const FTrafficLane& Next = Lanes[Agent.NextLane];
			const FVector D0 = (Lane.Points.Last() - Lane.Points[Lane.Points.Num() - 2]).GetSafeNormal2D();
			const FVector D1 = (Next.Points[1] - Next.Points[0]).GetSafeNormal2D();
			const float Turn = FMath::Acos(FMath::Clamp(FVector::DotProduct(D0, D1), -1.f, 1.f));
			if (Turn > 0.35f && ToEnd < 2200.f)
			{
				const float TurnSpeed = FMath::Lerp(700.f, 330.f, FMath::Clamp((Turn - 0.35f) / 1.2f, 0.f, 1.f));
				Desired = FMath::Min(Desired, FMath::Sqrt(FMath::Square(TurnSpeed) + 2.f * TrafficConst::Decel * 0.6f * FMath::Max(ToEnd, 0.f)));
			}
			// Give way: someone from another road is crossing the junction right now.
			if (ToEnd < 1500.f && ToEnd > -1.f)
			{
				const FVector Node = 0.5f * (Lane.Points.Last() + Next.Points[0]);
				for (int32 j = 0; j < Agents.Num(); ++j)
				{
					const FTrafficAgent& O = Agents[j];
					if (j == Index || O.Lane == Agent.Lane)
					{
						continue;
					}
					const bool bInJunction = O.S > Lanes[O.Lane].Length || O.S < 500.f;
					if (bInJunction && O.Speed > 30.f && FVector::DistSquared2D(O.Location, Node) < FMath::Square(1050.f)
						&& FVector::DotProduct(O.Rotation.Vector(), Agent.Rotation.Vector()) < 0.7f)
					{
						Gap = FMath::Min(Gap, ToEnd - Agent.HalfLength - 40.f);
						break;
					}
				}
			}
		}
	}

	// Vehicles ahead on this lane, on the connector, and at the start of the next lane.
	for (int32 j = 0; j < Agents.Num(); ++j)
	{
		if (j == Index)
		{
			continue;
		}
		const FTrafficAgent& O = Agents[j];
		float Ahead = -1.f;
		if (O.Lane == Agent.Lane && O.S > Agent.S)
		{
			Ahead = O.S - Agent.S;
		}
		else if (O.Lane == Agent.NextLane && Agent.NextLane != INDEX_NONE)
		{
			Ahead = (Lane.Length - Agent.S) + Agent.ConnectorLength + O.S;
		}
		else if (O.NextLane == Agent.NextLane && Agent.NextLane != INDEX_NONE && O.S > Lanes[O.Lane].Length && O.Lane != Agent.Lane)
		{
			// Merging from another road onto our next lane and already in the junction.
			Ahead = (Lane.Length - Agent.S) + Agent.ConnectorLength * 0.5f;
		}
		if (Ahead > 0.f)
		{
			const float Free = Ahead - Agent.HalfLength - O.HalfLength;
			if (Free < Gap)
			{
				Gap = Free;
				LeadSpeed = O.Speed;
			}
		}
	}

	// Player, pedestrians, loose physics cars: probed a few times per second.
	Agent.NextProbe -= DeltaTime;
	if (Agent.NextProbe <= 0.f)
	{
		Agent.NextProbe = 0.12f;
		const bool bNear = FVector::DistSquared2D(Agent.Location, ViewLocation) < FMath::Square(9000.f);
		Agent.ObstacleGap = bNear ? ProbeObstacle(Agent, FMath::Clamp(Agent.Speed * 1.6f + 500.f, 500.f, 2600.f)) : -1.f;
	}
	else if (Agent.ObstacleGap >= 0.f)
	{
		Agent.ObstacleGap = FMath::Max(0.f, Agent.ObstacleGap - Agent.Speed * DeltaTime);
	}
	if (Agent.ObstacleGap >= 0.f && Agent.ObstacleGap - 120.f < Gap)
	{
		Gap = Agent.ObstacleGap - 120.f;
		LeadSpeed = 0.f;
	}

	// Intelligent driver model.
	const float V = Agent.Speed;
	float Acc = TrafficConst::Accel * (1.f - FMath::Pow(V / FMath::Max(Desired, 50.f), 4.f));
	if (Gap < BIG_NUMBER * 0.5f)
	{
		const float Dv = V - LeadSpeed;
		const float SStar = TrafficConst::StandGap + FMath::Max(0.f, V * TrafficConst::Headway + V * Dv / (2.f * FMath::Sqrt(TrafficConst::Accel * TrafficConst::Decel)));
		Acc -= TrafficConst::Accel * FMath::Square(SStar / FMath::Max(Gap, 20.f));
	}
	Acc = FMath::Clamp(Acc, -TrafficConst::HardDecel, TrafficConst::Accel);
	Agent.Speed = FMath::Max(0.f, V + Acc * DeltaTime);
	if (Gap < 30.f)
	{
		Agent.Speed = 0.f;
	}
	Agent.Blocked = Agent.Speed < 15.f ? Agent.Blocked + DeltaTime : 0.f;
	Agent.S += Agent.Speed * DeltaTime;

	// Move on to the next lane.
	if (Lanes.IsValidIndex(Agent.NextLane) && Agent.S >= Lane.Length + Agent.ConnectorLength)
	{
		Agent.S -= Lane.Length + Agent.ConnectorLength;
		Agent.Lane = Agent.NextLane;
		Agent.NextLane = ChooseNext(Agent.Lane);
		Agent.ConnectorLength = Lanes.IsValidIndex(Agent.NextLane) ? FVector::Dist(Lanes[Agent.Lane].Points.Last(), Lanes[Agent.NextLane].Points[0]) * 1.08f : 0.f;
	}

	// Pose: follow the path with the rear axle a little behind, so long vehicles swing realistically.
	FVector Front, Rear, T0, T1;
	SamplePose(Agent, Agent.HalfLength * 0.6f, Front, T0);
	SamplePose(Agent, -Agent.HalfLength * 0.6f, Rear, T1);
	const FVector Dir = (Front - Rear).GetSafeNormal();
	const FRotator Target = Dir.IsNearlyZero() ? Agent.Rotation : Dir.Rotation();
	const float YawBefore = Agent.Rotation.Yaw;
	Agent.Rotation = FMath::RInterpTo(Agent.Rotation, Target, DeltaTime, 9.f);
	Agent.Location = FMath::VInterpTo(Agent.Location, 0.5f * (Front + Rear), DeltaTime, 14.f);
	const float YawRate = FRotator::NormalizeAxis(Agent.Rotation.Yaw - YawBefore) / FMath::Max(DeltaTime, 1e-3f);
	const float SteerTarget = Agent.Speed > 40.f ? FMath::Clamp(YawRate * 260.f / Agent.Speed, -35.f, 35.f) : Agent.Steer;
	Agent.Steer = FMath::FInterpTo(Agent.Steer, SteerTarget, DeltaTime, 6.f);
	if (AIstanbulCar* Car = Agent.Car.Get())
	{
		Car->SetKinematicPose(Agent.Location, Agent.Rotation, Agent.Speed, Agent.Steer, DeltaTime);
	}
}

void UTrafficWorldSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Lanes.IsEmpty())
	{
		return;
	}
	DeltaTime = FMath::Min(DeltaTime, 0.1f);
	SignalClock += DeltaTime;

	FVector ViewLocation, ViewForward;
	if (!GetViewPoint(ViewLocation, ViewForward))
	{
		return;
	}
	SpawnTimer -= DeltaTime;
	if (SpawnTimer <= 0.f)
	{
		SpawnTimer = 0.15f;
		TrySpawn(ViewLocation, ViewForward);
	}
	for (int32 i = Agents.Num() - 1; i >= 0; --i)
	{
		FTrafficAgent& Agent = Agents[i];
		if (!Agent.Car.IsValid())
		{
			Agents.RemoveAtSwap(i);
			continue;
		}
		UpdateAgent(Agent, i, DeltaTime, ViewLocation);

		const float Dist = FVector::Dist2D(Agent.Location, ViewLocation);
		const bool bBehind = FVector::DotProduct((Agent.Location - ViewLocation).GetSafeNormal(), ViewForward) < 0.2f;
		const bool bDeadEnd = !Lanes.IsValidIndex(Agent.NextLane) && Agent.S > Lanes[Agent.Lane].Length - Agent.HalfLength - 200.f;
		// Deadlock recovery: a car that has not moved for a long time is taken away once nobody is looking.
		const bool bStuck = Agent.Blocked > 40.f;
		if (Dist > DespawnRadius || ((bDeadEnd || bStuck) && (Dist > 12000.f || (bBehind && Dist > 5000.f))))
		{
			RemoveAgent(i);
		}
	}
}
