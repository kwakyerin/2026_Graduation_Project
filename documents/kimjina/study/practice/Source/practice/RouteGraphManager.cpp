// Fill out your copyright notice in the Description page of Project Settings.


#include "RouteGraphManager.h"
#include "Algo/Reverse.h"
#include "yenPathfinder.h"
#include "RouteNodeActor.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include <algorithm>

// Sets default values
ARouteGraphManager::ARouteGraphManager()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

}

// Called when the game starts or when spawned
void ARouteGraphManager::BeginPlay()
{
	Super::BeginPlay();

	ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0);

	const TArray<FRoutePathResult> Results = FindRoutes(Player, 3);

	UE_LOG(LogTemp, Warning, TEXT("[Yen] PathCount=%d"), Results.Num());
}

// Called every frame
void ARouteGraphManager::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	UWorld* World = GetWorld();

	// 서버 또는 단독 플레이에서만 통과 기록 갱신
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	// 서버에 있는 모든 플레이어를 확인
	for (FConstPlayerControllerIterator It =World->GetPlayerControllerIterator();It;++It)
	{
		APlayerController* Controller = It->Get();

		if (!IsValid(Controller))
		{
			continue;
		}

		ACharacter* Player = Cast<ACharacter>(Controller->GetPawn());

		if (!IsValid(Player))
		{
			continue;
		}

		UpdateRouteProgress(Player);
	}
}
FRoutePathResult ARouteGraphManager::FindPathAStar(int32 StartIndex,int32 GoalIndex)
{
	const TSet<int32> ExcludedNodes;
	const TSet<int32> ExcludedEdges;

	return FindPathAStarInternal(StartIndex,GoalIndex,ExcludedNodes,ExcludedEdges);
}

FRoutePathResult ARouteGraphManager::FindPathAStarInternal(int32 StartIndex, int32 GoalIndex, 
	const TSet<int32>& ExcludedNodes,const TSet<int32>& ExcludedEdges)
{
	FRoutePathResult Result;
	if (!Nodes.IsValidIndex(StartIndex) ||!Nodes.IsValidIndex(GoalIndex))
	{
		return Result;
	}

	if (ExcludedNodes.Contains(StartIndex) ||ExcludedNodes.Contains(GoalIndex))
	{
		return Result;
	}

	//최소 이동 시간 g값 노드별로 저장할 배열
	TArray<float> GCosts;
	GCosts.Init(TNumericLimits<float>::Max(), Nodes.Num());

	GCosts[StartIndex] = 0.0f;

	// 각 노드에 도착할 때 사용한 간선 번호
	TArray<int32> PreviousEdges;
	PreviousEdges.Init(-1, Nodes.Num());

	// 앞으로 탐색할 후보 노드 번호
	TArray<int32> OpenNodes;

	// 출발 노드부터 탐색 시작
	OpenNodes.Add(StartIndex);
	float MaxSpeed = 0.0f;

	for (const FRouteEdge& Edge : Edges)
	{
		// 통행할 수 없는 간선은 제외
		if (!Edge.bTraversable)
		{
			continue;
		}

		// 연결된 노드가 실제로 존재하는지 검사
		if (!Nodes.IsValidIndex(Edge.FromNodeIndex) ||
			!Nodes.IsValidIndex(Edge.ToNodeIndex))
		{
			return Result;
		}
		//속도는 양수
		if (!FMath::IsFinite(Edge.MoveSpeed) ||
			Edge.MoveSpeed <= 0.0f)
		{
			return Result;
		}
		//현재까지 찾은 최대 속도와 이번 간선 속도 비교해서 더 큰값으로 
		MaxSpeed = FMath::Max(MaxSpeed, Edge.MoveSpeed);
	}

	while (OpenNodes.Num() > 0)
	{
		int32 BestOpenIndex = 0;
		float BestF = TNumericLimits<float>::Max();

		// 후보들의 f값을 비교
		for (int32 i = 0; i < OpenNodes.Num(); ++i)
		{
			const int32 NodeIndex = OpenNodes[i];
			const float H = CalculateHeuristic(NodeIndex, GoalIndex, MaxSpeed);
			const float F = GCosts[NodeIndex] + H;

			if (F < BestF)
			{
				BestF = F;
				BestOpenIndex = i;
			}
		}

		// 가장 작은 f값을 가진 노드를 선택하고 후보 목록에서 제거
		const int32 CurrentIndex = OpenNodes[BestOpenIndex];
		OpenNodes.RemoveAt(BestOpenIndex);

		UE_LOG(LogTemp, Warning,TEXT("[AStar] Select Node=%d, G=%.2f, F=%.2f"),CurrentIndex,GCosts[CurrentIndex],BestF);
		if (CurrentIndex == GoalIndex)
		{
			TArray<int32> ReversedNodes;
			TArray<int32> ReversedEdges;

			int32 TraceIndex = GoalIndex;
			ReversedNodes.Add(TraceIndex);

			// 목적지에서 출발점까지 역추적
			while (TraceIndex != StartIndex)
			{
				const int32 PreviousEdgeIndex = PreviousEdges[TraceIndex];

				// 잘못된 기록이나 순환에 대한 방어 처리
				if (!Edges.IsValidIndex(PreviousEdgeIndex) ||ReversedEdges.Num() >= Nodes.Num())
				{
					return Result;
				}

				const FRouteEdge& PreviousEdge = Edges[PreviousEdgeIndex];

				if (PreviousEdge.ToNodeIndex != TraceIndex ||!Nodes.IsValidIndex(PreviousEdge.FromNodeIndex))
				{
					return Result;
				}

				// 현재 노드로 들어온 간선 저장
				ReversedEdges.Add(PreviousEdgeIndex);

				// 그 간선의 출발 노드로 이동
				TraceIndex = PreviousEdge.FromNodeIndex;
				ReversedNodes.Add(TraceIndex);
			}

			// 출발점 → 목적지 순서로 변경
			Algo::Reverse(ReversedNodes);
			Algo::Reverse(ReversedEdges);

			// 결과 구조체에 저장
			Result.NodeIndices = ReversedNodes;
			Result.EdgeIndices = ReversedEdges;
			Result.TotalTime = GCosts[GoalIndex];

			for (int32 NodeIndex : Result.NodeIndices)
			{
				Result.PathPoints.Add(Nodes[NodeIndex].WorldLocation);
			}

			Result.bFound = true;
			return Result;
		}

		// 현재 노드에서 출발하는 간선들을 확인
		for (int32 EdgeIndex = 0; EdgeIndex < Edges.Num(); ++EdgeIndex)
		{
			const FRouteEdge& Edge = Edges[EdgeIndex];

			// 통행 불가이거나 현재 노드에서 출발하지 않는 간선은 제외
			if (!Edge.bTraversable ||Edge.FromNodeIndex != CurrentIndex|| 
				ExcludedEdges.Contains(EdgeIndex) || ExcludedNodes.Contains(Edge.ToNodeIndex))
			{
				continue;
			}

			const int32 NextIndex = Edge.ToNodeIndex;

			// 첫 테스트에서는 두 노드 사이를 직선으로 이동한다고 가정
			const double Distance = FVector::Dist(Nodes[CurrentIndex].WorldLocation,Nodes[NextIndex].WorldLocation);

			const float TravelTime =static_cast<float>(Distance / Edge.MoveSpeed);

			// 현재까지의 시간 + 다음 구간의 시간
			const float NewG = GCosts[CurrentIndex] + TravelTime;

			// 기존 기록보다 빠른 경로를 발견한 경우에만 갱신
			if (NewG < GCosts[NextIndex])
			{
				GCosts[NextIndex] = NewG;
				PreviousEdges[NextIndex] = EdgeIndex;

				// 탐색 후보에 추가하되 중복은 방지
				OpenNodes.AddUnique(NextIndex);
				UE_LOG(LogTemp, Warning,TEXT("[AStar] Update %d -> %d, Edge=%d, NewG=%.2f"),CurrentIndex,NextIndex,EdgeIndex,NewG);
			}
		}
	}
	return Result;
}

float ARouteGraphManager::CalculateHeuristic(int32 NodeIndex, int32 GoalIndex, float MaxSpeed) const
{
	// 최대 속도를 못구했으면 휴리스틱을 0으로 처리
	if (!FMath::IsFinite(MaxSpeed) || MaxSpeed <= 0.0f)
	{
		return 0.0f;
	}

	const double Distance = FVector::Dist(Nodes[NodeIndex].WorldLocation,Nodes[GoalIndex].WorldLocation);

	return static_cast<float>(Distance / MaxSpeed);
}

void ARouteGraphManager::BuildGraphFromActors()
{
	Nodes.Reset();
	Edges.Reset();

	// 등록된 Actor가 모두 유효한지 먼저 확인
	TSet<ARouteNodeActor*> RegisteredActors;

	for (ARouteNodeActor* NodeActor : NodeActors)
	{
		if (!IsValid(NodeActor) || RegisteredActors.Contains(NodeActor))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[Graph] Invalid or duplicate node actor."));
			return;
		}

		RegisteredActors.Add(NodeActor);
	}

	// 1. Actor 위치를 노드 배열에 저장
	Nodes.SetNum(NodeActors.Num());

	for (int32 i = 0; i < NodeActors.Num(); ++i)
	{
		Nodes[i].WorldLocation = NodeActors[i]->GetActorLocation();
	}

	// 같은 방향의 간선을 중복 생성하지 않도록 추가
	auto AddEdge = [this](int32 From, int32 To, float Speed)
		{
			for (const FRouteEdge& ExistingEdge : Edges)
			{
				if (ExistingEdge.FromNodeIndex == From &&
					ExistingEdge.ToNodeIndex == To)
				{
					return;
				}
			}

			FRouteEdge Edge;
			Edge.FromNodeIndex = From;
			Edge.ToNodeIndex = To;
			Edge.MoveSpeed = Speed;
			Edge.bTraversable = true;

			Edges.Add(Edge);
		};

	// 2. Actor의 연결 정보를 간선 배열에 저장
	for (int32 FromIndex = 0; FromIndex < NodeActors.Num(); ++FromIndex)
	{
		const ARouteNodeActor* NodeActor = NodeActors[FromIndex];

		for (const FRouteNodeConnection& Connection : NodeActor->Connections)
		{
			if (!IsValid(Connection.TargetNode))
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[Graph] Missing target at node %d."), FromIndex);
				continue;
			}

			const int32 ToIndex =
				NodeActors.IndexOfByKey(Connection.TargetNode);

			if (ToIndex == INDEX_NONE || ToIndex == FromIndex)
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[Graph] Invalid connection at node %d."), FromIndex);
				continue;
			}

			if (!FMath::IsFinite(Connection.MoveSpeed) ||
				Connection.MoveSpeed <= 0.0f)
			{
				UE_LOG(LogTemp, Warning,
					TEXT("[Graph] Invalid speed at node %d."), FromIndex);
				continue;
			}

			AddEdge(FromIndex, ToIndex, Connection.MoveSpeed);

			if (Connection.bBidirectional)
			{
				AddEdge(ToIndex, FromIndex, Connection.MoveSpeed);
			}
		}
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[Graph] Nodes=%d, Edges=%d"),
		Nodes.Num(), Edges.Num());
}

TArray<FRoutePathResult> ARouteGraphManager::FindRoutes(ACharacter* Player,int32 K)
{
	if (!IsValid(Player) ||
		!Player->HasAuthority() ||
		!IsValid(GoalNodeActor) ||
		K <= 0)
	{
		return {};
	}

	BuildGraphFromActors();

	// 그래프 생성에 실패했는지 확인
	if (Nodes.Num() != NodeActors.Num())
	{
		return {};
	}

	// NavMesh 확장 전에 원본 간선을 기준으로 진입 연결 생성
	const int32 StartIndex = AddPlayerStartNode(Player);

	const int32 GoalIndex =
		NodeActors.IndexOfByKey(GoalNodeActor);

	if (!Nodes.IsValidIndex(StartIndex) ||
		!Nodes.IsValidIndex(GoalIndex))
	{
		return {};
	}

	if (!ExpandGraphEdgesWithNavigation(Player))
	{
		return {};
	}

	return yenPathfinder::FindPaths(
		*this, StartIndex, GoalIndex, K);
	
}

int32 ARouteGraphManager::AddPlayerStartNode(ACharacter* Player)
{
	if (!IsValid(Player))
		return INDEX_NONE;

	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();
	const UCharacterMovementComponent* Movement =
		Player->GetCharacterMovement();

	UNavigationSystemV1* NavSys =
		UNavigationSystemV1::GetNavigationSystem(this);

	if (!IsValid(Capsule) || !IsValid(Movement) || !NavSys ||
		!FMath::IsFinite(Movement->MaxWalkSpeed) ||
		Movement->MaxWalkSpeed <= 0.0f ||
		Nodes.Num() != NodeActors.Num())
	{
		return INDEX_NONE;
	}

	UpdateRouteProgress(Player);

	FRouteEntryState& State = PlayerEntryStates.FindOrAdd(
		TWeakObjectPtr<ACharacter>(Player));

	const FVector FootLocation =
		Capsule->GetComponentLocation()
		- FVector(0.0f, 0.0f, Capsule->GetScaledCapsuleHalfHeight());

	const FNavAgentProperties& AgentProps =
		Player->GetNavAgentPropertiesRef();

	const FVector Extent(10.0f, 10.0f, 100.0f);

	auto Project = [&](const FVector& Point, FVector& Result)
		{
			FNavLocation Location;

			if (!NavSys->ProjectPointToNavigation(
				Point, Location, Extent, &AgentProps))
			{
				return false;
			}

			Result = Location.Location;
			return true;
		};

	FVector PlayerLocation;

	if (!Project(FootLocation, PlayerLocation))
		return INDEX_NONE;

	// 플레이어와 원본 노드의 좌표 기준을 NavMesh로 맞춤
	TArray<bool> Projected;
	Projected.Init(false, Nodes.Num());

	for (int32 i = 0; i < Nodes.Num(); ++i)
	{
		FVector Location;
		Projected[i] = Project(Nodes[i].WorldLocation, Location);

		if (Projected[i])
			Nodes[i].WorldLocation = Location;
	}

	const int32 GoalIndex = NodeActors.IndexOfByKey(GoalNodeActor);

	if (!Nodes.IsValidIndex(GoalIndex) || !Projected[GoalIndex])
		return INDEX_NONE;

	if (FVector::DistSquared(
		PlayerLocation, Nodes[GoalIndex].WorldLocation)
		<= FMath::Square(GoalArrivalRadius))
	{
		return GoalIndex;
	}

	int32 JunctionIndex = INDEX_NONE;
	double JunctionDistanceSquared = FMath::Square(NodeReachRadius);

	for (int32 i = 0; i < NodeActors.Num(); ++i)
	{
		if (i == GoalIndex || !Projected[i])
			continue;

		const double DistanceSquared = FVector::DistSquared(
			PlayerLocation, Nodes[i].WorldLocation);

		if (DistanceSquared <= JunctionDistanceSquared)
		{
			JunctionDistanceSquared = DistanceSquared;
			JunctionIndex = i;
		}
	}

	const bool bAtJunction = JunctionIndex != INDEX_NONE;

	UE_LOG(LogTemp, Warning,
		TEXT("[RouteJunction] Index=%d"), JunctionIndex);

	auto ValidPath = [](UNavigationPath* Path,
		const FVector& From, const FVector& To)
		{
			return IsValid(Path)
				&& Path->IsValid()
				&& !Path->IsPartial()
				&& Path->PathPoints.Num() >= 2
				&& Path->PathPoints[0].Equals(From, 10.0f)
				&& Path->PathPoints.Last().Equals(To, 10.0f);
		};

	struct FEntryCandidate
	{
		int32 FromIndex = INDEX_NONE; // 추가
		int32 ToIndex = INDEX_NONE;
		double JoinLength = 0.0;
		double TravelTime = 0.0;
		TArray<FVector> Points;
		TArray<float> Speeds;
	};

	const TArray<FRouteEdge> OriginalEdges = Edges;
	TArray<FEntryCandidate> Candidates;

	for (const FRouteEdge& Edge : OriginalEdges)
	{
		const int32 From = Edge.FromNodeIndex;
		const int32 To = Edge.ToNodeIndex;
		// 노드에 도착했다면 해당 노드의 출구들을 확인
		if (bAtJunction && From != JunctionIndex)
			continue;
		if (!Edge.bTraversable ||
			From == GoalIndex ||
			!NodeActors.IsValidIndex(From) ||
			!NodeActors.IsValidIndex(To) ||
			!Projected[From] || !Projected[To] ||
			!FMath::IsFinite(Edge.MoveSpeed) ||
			Edge.MoveSpeed <= 0.0f)
		{
			continue;
		}

		const bool bFromPassed = State.PassedNodes.Contains(
			TWeakObjectPtr<ARouteNodeActor>(NodeActors[From]));

		const bool bToPassed = State.PassedNodes.Contains(
			TWeakObjectPtr<ARouteNodeActor>(NodeActors[To]));

		if (bToPassed && To != GoalIndex)
			continue;

		UNavigationPath* Route =
			UNavigationSystemV1::FindPathToLocationSynchronously(
				this,
				Nodes[From].WorldLocation,
				Nodes[To].WorldLocation,
				Player);

		if (!ValidPath(
			Route, Nodes[From].WorldLocation, Nodes[To].WorldLocation))
		{
			continue;
		}

		const TArray<FVector>& RoutePoints = Route->PathPoints;

		double BestDistanceSquared = TNumericLimits<double>::Max();
		int32 NextPoint = INDEX_NONE;
		FVector JoinPoint = FVector::ZeroVector;
		FVector Tangent = FVector::ZeroVector;

		// 원본 경로의 각 구간에서 캐릭터와 가장 가까운 지점 찾기
		for (int32 i = 1; i < RoutePoints.Num(); ++i)
		{
			const FVector Segment =
				RoutePoints[i] - RoutePoints[i - 1];

			const double LengthSquared = Segment.SizeSquared();

			if (LengthSquared <= 1.0)
				continue;

			const FVector Point = FMath::ClosestPointOnSegment(PlayerLocation,RoutePoints[i - 1],RoutePoints[i]);

			const double DistanceSquared =
				FVector::DistSquared(PlayerLocation, Point);

			if (DistanceSquared < BestDistanceSquared)
			{
				BestDistanceSquared = DistanceSquared;
				NextPoint = i;
				JoinPoint = Point;
				Tangent = Segment.GetSafeNormal();
			}
		}

		if (NextPoint == INDEX_NONE)
			continue;

		// 통과 기록이 없는 양방향 구간은 최근 이동 방향으로 구분
		if (!bAtJunction && !bFromPassed && !bToPassed && To != GoalIndex &&
			!State.LastMoveDirection.IsNearlyZero() &&
			FVector::DotProduct(
				State.LastMoveDirection, Tangent) < -0.1)
		{
			continue;
		}

		TArray<FVector> JoinPoints;
		double JoinLength = 0.0;

		// 캐릭터에서 해당 구간으로 실제 이동할 수 있는지 확인
		if (!PlayerLocation.Equals(JoinPoint, 1.0f))
		{
			UNavigationPath* JoinPath =
				UNavigationSystemV1::FindPathToLocationSynchronously(
					this, PlayerLocation, JoinPoint, Player);

			if (!ValidPath(JoinPath, PlayerLocation, JoinPoint))
				continue;

			JoinPoints = JoinPath->PathPoints;

			for (int32 i = 1; i < JoinPoints.Num(); ++i)
			{
				JoinLength += FVector::Dist(
					JoinPoints[i - 1], JoinPoints[i]);
			}
		}

		FEntryCandidate Candidate;
		Candidate.FromIndex = From; // 추가
		Candidate.ToIndex = To;
		Candidate.JoinLength = JoinLength;

		FVector Previous = PlayerLocation;

		auto AppendPoint = [&](const FVector& Point, float Speed)
			{
				const double Distance = FVector::Dist(Previous, Point);

				if (Distance <= 1.0)
					return;

				Candidate.Points.Add(Point);
				Candidate.Speeds.Add(Speed);
				Candidate.TravelTime += Distance / Speed;
				Previous = Point;
			};

		for (int32 i = 1; i < JoinPoints.Num(); ++i)
			AppendPoint(JoinPoints[i], Movement->MaxWalkSpeed);

		AppendPoint(JoinPoint, Movement->MaxWalkSpeed);

		// 원본 경로 중 현재 위치 이후의 점들만 사용
		for (int32 i = NextPoint; i < RoutePoints.Num(); ++i)
			AppendPoint(RoutePoints[i], Edge.MoveSpeed);

		AppendPoint(Nodes[To].WorldLocation, Edge.MoveSpeed);

		if (Candidate.Points.Num() == 0)
			continue;

		FEntryCandidate* Existing = Candidates.FindByPredicate(
			[&Candidate](const FEntryCandidate& Item)
			{
				if (Item.ToIndex != Candidate.ToIndex)
					return false;

				if (Item.Points.Num() != Candidate.Points.Num())
					return false;

				for (int32 i = 0; i < Item.Points.Num(); ++i)
				{
					if (!Item.Points[i].Equals(Candidate.Points[i], 1.0f))
						return false;
				}

				return true;
			});

		if (!Existing)
			Candidates.Add(MoveTemp(Candidate));
		else if (
			Candidate.JoinLength < Existing->JoinLength - 1.0 ||
			(FMath::Abs(Candidate.JoinLength - Existing->JoinLength) <= 1.0 &&
				Candidate.TravelTime < Existing->TravelTime))
		{
			*Existing = MoveTemp(Candidate);
		}
	}

	if (Candidates.Num() == 0)
		return INDEX_NONE;

	double BestJoinLength = TNumericLimits<double>::Max();

	for (const FEntryCandidate& Candidate : Candidates)
		BestJoinLength = FMath::Min(
			BestJoinLength, Candidate.JoinLength);

	if (!bAtJunction)
	{
		Candidates.RemoveAll(
			[BestJoinLength](const FEntryCandidate& Candidate)
			{
				return Candidate.JoinLength > BestJoinLength + 10.0;
			});
	}

	FRouteNode PlayerNode;
	PlayerNode.WorldLocation = PlayerLocation;

	const int32 PlayerIndex = Nodes.Add(PlayerNode);

	for (const FEntryCandidate& Candidate : Candidates)
	{

		UE_LOG(LogTemp, Warning,
			TEXT("[RouteEntry] Target=%s JoinLength=%.0f"),
			*GetNameSafe(NodeActors[Candidate.ToIndex]),
			Candidate.JoinLength);

		int32 PreviousIndex = PlayerIndex;

		for (int32 i = 0; i < Candidate.Points.Num(); ++i)
		{
			int32 NextIndex = Candidate.ToIndex;

			if (i < Candidate.Points.Num() - 1)
			{
				FRouteNode Corner;
				Corner.WorldLocation = Candidate.Points[i];
				NextIndex = Nodes.Add(Corner);
			}

			FRouteEdge EntryEdge;
			EntryEdge.FromNodeIndex = PreviousIndex;
			EntryEdge.ToNodeIndex = NextIndex;
			EntryEdge.MoveSpeed = Candidate.Speeds[i];
			EntryEdge.bTraversable = true;

			Edges.Add(EntryEdge);
			PreviousIndex = NextIndex;
		}
	}
	// 실제로 연결한 진입 대상들
	TSet<int32> EntryTargets;

	for (const FEntryCandidate& Candidate : Candidates)
	{
		EntryTargets.Add(Candidate.ToIndex);
	}
	TSet<int32> BlockedNodes;

	// 실제 통과한 노드는 전체 탐색에서 제외
	for (int32 i = 0; i < NodeActors.Num(); ++i)
	{
		if (i != GoalIndex &&
			State.PassedNodes.Contains(
				TWeakObjectPtr<ARouteNodeActor>(NodeActors[i])))
		{
			BlockedNodes.Add(i);
		}
	}

	for (const FEntryCandidate& Candidate : Candidates)
	{
		if (Candidate.FromIndex == GoalIndex)
			continue;

		if (EntryTargets.Contains(Candidate.FromIndex))
			continue;

		BlockedNodes.Add(Candidate.FromIndex);
	}

	// Yen이 만드는 모든 후보 경로에 적용
	for (FRouteEdge& Edge : Edges)
	{
		if (BlockedNodes.Contains(Edge.FromNodeIndex) ||
			BlockedNodes.Contains(Edge.ToNodeIndex))
		{
			Edge.bTraversable = false;
		}
	}

	return PlayerIndex;
}

bool ARouteGraphManager::ExpandGraphEdgesWithNavigation(ACharacter* Player)
{
	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetNavigationSystem(this);

	if (!IsValid(Player) || !NavSys)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[GraphNav] Player or NavigationSystem missing"));
		return false;
	}

	const FNavAgentProperties& AgentProps =
		Player->GetNavAgentPropertiesRef();

	const int32 OriginalNodeCount = Nodes.Num();

	TArray<bool> Projected;
	Projected.Init(false, OriginalNodeCount);

	// 모든 원래 노드의 좌표를 먼저 NavMesh에 맞춤.
	// 현재처럼 바닥 위에 배치된 노드를 위한 투영 범위.
	// 액터 위치는 변경하지 않고 런타임 그래프 좌표만 변경.
	const FVector ProjectionExtent(10.0f, 10.0f, 100.0f);

	for (int32 i = 0; i < OriginalNodeCount; ++i)
	{
		FNavLocation NavLocation;

		if (!NavSys->ProjectPointToNavigation(
			Nodes[i].WorldLocation,
			NavLocation,
			ProjectionExtent,
			&AgentProps))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[GraphNav] Node %d projection failed"), i);
			continue;
		}

		Nodes[i].WorldLocation = NavLocation.Location;
		Projected[i] = true;
	}

	// 기존 직선 간선을 보관하고, 출력 간선은 새로 구성.
	TArray<FRouteEdge> OriginalEdges = MoveTemp(Edges);
	Edges.Reset();

	for (const FRouteEdge& Original : OriginalEdges)
	{
		const int32 From = Original.FromNodeIndex;
		const int32 To = Original.ToNodeIndex;

		if (!Original.bTraversable ||
			!Projected.IsValidIndex(From) ||
			!Projected.IsValidIndex(To) ||
			!Projected[From] ||
			!Projected[To])
		{
			continue;
		}

		UNavigationPath* NavPath =
			UNavigationSystemV1::FindPathToLocationSynchronously(
				this,
				Nodes[From].WorldLocation,
				Nodes[To].WorldLocation,
				Player);

		if (!IsValid(NavPath) ||
			!NavPath->IsValid() ||
			NavPath->IsPartial() ||
			NavPath->PathPoints.Num() < 2)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[GraphNav] Path failed: %d -> %d"), From, To);
			continue;
		}

		const TArray<FVector>& Points = NavPath->PathPoints;

		// 위에서 투영한 좌표와 실제 경로 끝점이 맞는지 확인.
		if (!Points[0].Equals(Nodes[From].WorldLocation, 10.0f) || !Points.Last().Equals(Nodes[To].WorldLocation, 10.0f))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("[GraphNav] Endpoint mismatch: %d -> %d"),
				From, To);
			continue;
		}

		int32 PreviousIndex = From;

		for (int32 i = 1; i < Points.Num(); ++i)
		{
			int32 NextIndex = To;

			if (i < Points.Num() - 1)
			{
				FRouteNode Corner;
				Corner.WorldLocation = Points[i];
				NextIndex = Nodes.Add(Corner);
			}

			// 원래 연결의 이동 속도를 모든 우회 구간에 유지.
			FRouteEdge Segment = Original;
			Segment.FromNodeIndex = PreviousIndex;
			Segment.ToNodeIndex = NextIndex;

			Edges.Add(Segment);
			PreviousIndex = NextIndex;
		}
	}

	UE_LOG(LogTemp, Warning,
		TEXT("[GraphNav] Edges: %d -> %d"),
		OriginalEdges.Num(), Edges.Num());

	return true;
}

bool ARouteGraphManager::UpdateRouteProgress(ACharacter* Player)
{
	if (!IsValid(Player) || !Player->HasAuthority())
	{
		return false;
	}
	FRouteEntryState& State = PlayerEntryStates.FindOrAdd(
		TWeakObjectPtr<ACharacter>(Player));

	FVector MoveDirection = Player->GetVelocity();
	MoveDirection.Z = 0.0f;

	if (!MoveDirection.IsNearlyZero())
	{
		State.LastMoveDirection = MoveDirection.GetSafeNormal();
	}

	const UCapsuleComponent* Capsule =
		Player->GetCapsuleComponent();

	if (!IsValid(Capsule))
	{
		return false;
	}

	const FVector FootLocation =
		Capsule->GetComponentLocation()
		- FVector(
			0.0f,
			0.0f,
			Capsule->GetScaledCapsuleHalfHeight());

	// 도착 반경 안에서 가장 가까운 원본 노드 하나를 찾음
	ARouteNodeActor* ReachedNode = nullptr;

	double ClosestDistanceSquared =
		FMath::Square(NodeReachRadius);

	for (ARouteNodeActor* NodeActor : NodeActors)
	{
		if (!IsValid(NodeActor) || NodeActor == GoalNodeActor)
		{
			continue;
		}

		const double DistanceSquared = FVector::DistSquared(
			FootLocation,
			NodeActor->GetActorLocation());

		if (DistanceSquared <= ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ReachedNode = NodeActor;
		}
	}

	// 도착한 노드가 없으면 기존 기록 유지
	if (!IsValid(ReachedNode))
	{
		return false;
	}


	const TWeakObjectPtr<ARouteNodeActor> ReachedKey(ReachedNode);

	const bool bNewNode =
		!State.PassedNodes.Contains(ReachedKey);

	const bool bLastNodeChanged =
		State.LastPassedNode != ReachedKey;

	State.PassedNodes.Add(ReachedKey);
	State.LastPassedNode = ReachedKey;

	return bNewNode || bLastNodeChanged;
}

