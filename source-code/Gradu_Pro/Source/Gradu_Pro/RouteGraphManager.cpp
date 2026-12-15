// Fill out your copyright notice in the Description page of Project Settings.


#include "RouteGraphManager.h"
#include "yenPathfinder.h"
#include "RouteNodeActor.h"
#include "AstarPathfinder.h"
#include "RouteNavigationBuilder.h"

#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"

#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

#include "NavigationSystem.h"
#include "NavigationPath.h"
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

	// 이동 기록은 서버에서 관리
	if (!World || World->GetNetMode() == NM_Client)
	{
		return;
	}

	for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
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
	return AstarPathfinder::FindPath(Nodes,Edges,StartIndex,GoalIndex,ExcludedNodes,ExcludedEdges);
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

			// 확장 이후에도 원래 연결을 알 수 있도록 저장
			Edge.OriginalFromNodeIndex = From;
			Edge.OriginalToNodeIndex = To;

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

			const int32 ToIndex = NodeActors.IndexOfByKey(Connection.TargetNode);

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
	if (!IsValid(Player) || !Player->HasAuthority() || !IsValid(GoalNodeActor) || K <= 0)
	{
		return {};
	}

	BuildGraphFromActors();

	if (Nodes.Num() != NodeActors.Num())
	{
		return {};
	}

	if (!ExpandGraphEdgesWithNavigation(Player))
	{
		return {};
	}
	const int32 StartIndex = AddPlayerStartNode(Player);
	const int32 GoalIndex = NodeActors.IndexOfByKey(GoalNodeActor);

	if (!Nodes.IsValidIndex(StartIndex) || !Nodes.IsValidIndex(GoalIndex))
	{
		return {};
	}
	return yenPathfinder::FindPaths(*this, StartIndex, GoalIndex, K);
}

int32 ARouteGraphManager::AddPlayerStartNode(ACharacter* Player)
{
	if (!IsValid(Player) || Nodes.Num() < NodeActors.Num())
		return INDEX_NONE;

	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();

	UNavigationSystemV1* NavSys = UNavigationSystemV1::GetNavigationSystem(this);

	if (!IsValid(Capsule) || !NavSys)
		return INDEX_NONE;

	UpdateRouteProgress(Player);

	FRouteEntryState& State = PlayerEntryStates.FindOrAdd(TWeakObjectPtr<ACharacter>(Player));

	const FVector FootLocation =
		Capsule->GetComponentLocation()
		- FVector(
			0.0f,
			0.0f,
			Capsule->GetScaledCapsuleHalfHeight());
	const FNavAgentProperties& AgentProps = Player->GetNavAgentPropertiesRef();

	FNavLocation Location;

	if (!NavSys->ProjectPointToNavigation(FootLocation,Location,FVector(10.0f, 10.0f, 100.0f),&AgentProps))
	{
		return INDEX_NONE;
	}

	const FVector PlayerLocation = Location.Location;
	const int32 GoalIndex = NodeActors.IndexOfByKey(GoalNodeActor);

	if (!Nodes.IsValidIndex(GoalIndex) || !Nodes[GoalIndex].bOnNavigation)
	{
		return INDEX_NONE;
	}

	if (FVector::DistSquared(PlayerLocation, Nodes[GoalIndex].WorldLocation)<= FMath::Square(GoalArrivalRadius))
	{
		return GoalIndex;
	}
	// 일반 노드의 도착 범위 안인지 확인
	int32 JunctionIndex = INDEX_NONE;
	double ClosestDistanceSquared = FMath::Square(NodeReachRadius);

	for (int32 i = 0; i < NodeActors.Num(); ++i)
	{
		if (i == GoalIndex || !Nodes[i].bOnNavigation)
			continue;

		const double DistanceSquared = FVector::DistSquared(PlayerLocation, Nodes[i].WorldLocation);

		if (DistanceSquared <= ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			JunctionIndex = i;
		}
	}

	const bool bAtJunction = JunctionIndex != INDEX_NONE;

	// 현재 노드에 도착했다면 해당 노드를 기준으로 설정
	if (bAtJunction)
	{
		State.LastReachedNode = NodeActors[JunctionIndex];

		State.PassedNodes.Add(
			TWeakObjectPtr<ARouteNodeActor>(
				NodeActors[JunctionIndex]));
	}

	// 마지막으로 도착한 노드의 인덱스
	const int32 AnchorIndex = bAtJunction
		? JunctionIndex
		: NodeActors.IndexOfByKey(
			State.LastReachedNode.Get());

	struct FEntryCandidate
	{
		int32 FromIndex = INDEX_NONE;
		int32 ToIndex = INDEX_NONE;
		float MoveSpeed = 0.0f;
		double JoinLength = 0.0;
	};

	TArray<FEntryCandidate> Candidates;
	// 기존 선분들을 원래 연결별로 묶어서 검사
	for (int32 Begin = 0; AnchorIndex != INDEX_NONE && Begin < Edges.Num();)
	{
		const int32 From = Edges[Begin].OriginalFromNodeIndex;
		const int32 To = Edges[Begin].OriginalToNodeIndex;

		int32 End = Begin + 1;

		while (End < Edges.Num() && Edges[End].OriginalFromNodeIndex == From && Edges[End].OriginalToNodeIndex == To)
		{
			++End;
		}
		const int32 GroupBegin = Begin;
		Begin = End;

		if (!NodeActors.IsValidIndex(From) || !NodeActors.IsValidIndex(To) || From == GoalIndex)
		{
			continue;
		}

		if (From != AnchorIndex)
			continue;

		if (To != GoalIndex && State.PassedNodes.Contains(TWeakObjectPtr<ARouteNodeActor>(NodeActors[To])))
		{
			continue;
		}

		FEntryCandidate Candidate;
		Candidate.FromIndex = From;
		Candidate.ToIndex = To;
		Candidate.MoveSpeed = Edges[GroupBegin].MoveSpeed;

		// 노드 사이에서는 가장 가까운 경로 구간 확인
		if (!bAtJunction)
		{
			int32 BestSegment = INDEX_NONE;
			double BestDistanceSquared = TNumericLimits<double>::Max();
			FVector JoinPoint = FVector::ZeroVector;

			for (int32 i = GroupBegin; i < End; ++i)
			{
				const FRouteEdge& Edge = Edges[i];

				const FVector& Start = Nodes[Edge.FromNodeIndex].WorldLocation;

				const FVector& Finish = Nodes[Edge.ToNodeIndex].WorldLocation;

				if (FVector::DistSquared(Start, Finish) <= 1.0)
					continue;

				const FVector Point = FMath::ClosestPointOnSegment(PlayerLocation, Start, Finish);

				const double DistanceSquared = FVector::DistSquared(PlayerLocation, Point);

				if (DistanceSquared < BestDistanceSquared)
				{
					BestDistanceSquared = DistanceSquared;
					BestSegment = i;
					JoinPoint = Point;
				}
			}

			if (BestSegment == INDEX_NONE)
				continue;

			const FRouteEdge& Selected = Edges[BestSegment];
			Candidate.MoveSpeed = Selected.MoveSpeed;

			// 벽 등을 고려한 실제 합류 거리 확인
			if (!PlayerLocation.Equals(JoinPoint, 1.0f))
			{
				UNavigationPath* Path =UNavigationSystemV1::FindPathToLocationSynchronously(this, PlayerLocation, JoinPoint, Player);

				if (!IsValid(Path) ||!Path->IsValid() ||Path->IsPartial() ||Path->PathPoints.Num() < 2)
				{
					continue;
				}

				if (!Path->PathPoints[0].Equals(PlayerLocation, 10.0f) ||!Path->PathPoints.Last().Equals(JoinPoint, 10.0f))
				{
					continue;
				}

				Candidate.JoinLength = Path->GetPathLength();
			}
		}

		if (!FMath::IsFinite(Candidate.MoveSpeed) ||Candidate.MoveSpeed <= 0.0f ||!FMath::IsFinite(Candidate.JoinLength))
		{
			continue;
		}

		Candidates.Add(Candidate);
	}
	// 아직 방문한 노드가 없다면
// 최초 시작 노드로 연결
	if (AnchorIndex == INDEX_NONE)
	{
		const int32 StartIndex =
			NodeActors.IndexOfByKey(StartNodeActor);

		if (!Nodes.IsValidIndex(StartIndex) ||
			!Nodes[StartIndex].bOnNavigation)
		{
			return INDEX_NONE;
		}

		FEntryCandidate Candidate;

		Candidate.FromIndex = INDEX_NONE;
		Candidate.ToIndex = StartIndex;
		Candidate.MoveSpeed =
			Player->GetCharacterMovement()->MaxWalkSpeed;
		Candidate.JoinLength = 0.0;

		Candidates.Add(Candidate);
	}
	if (Candidates.IsEmpty())
		return INDEX_NONE;

	// 갈림길에서는 모든 출구 유지
	// 노드 사이에서는 가장 가까운 구간들만 유지
	if (!bAtJunction)
	{
		double BestJoinLength = TNumericLimits<double>::Max();

		for (const FEntryCandidate& Candidate : Candidates)
			BestJoinLength = FMath::Min(BestJoinLength, Candidate.JoinLength);

		Candidates.RemoveAll([BestJoinLength](const FEntryCandidate& Candidate)
			{
				return Candidate.JoinLength > BestJoinLength + 10.0;
			});
	}

	FRouteNode PlayerNode;
	PlayerNode.WorldLocation = PlayerLocation;
	PlayerNode.bOnNavigation = true;

	const int32 PlayerIndex = Nodes.Add(PlayerNode);

	// 선택 노드까지 직접 연결할 간선 생성
	TArray<FRouteEdge> EntryEdges;

	for (const FEntryCandidate& Candidate : Candidates)
	{
		FRouteEdge* Existing = EntryEdges.FindByPredicate([&Candidate](const FRouteEdge& Edge)
			{
				return Edge.ToNodeIndex == Candidate.ToIndex;
			});

		if (Existing)
		{
			if (Candidate.MoveSpeed > Existing->MoveSpeed)
			{
				Existing->MoveSpeed = Candidate.MoveSpeed;
				Existing->OriginalFromNodeIndex =
					Candidate.FromIndex == INDEX_NONE
					? PlayerIndex
					: Candidate.FromIndex;
			}

			continue;
		}

		FRouteEdge Edge;
		Edge.FromNodeIndex = PlayerIndex;
		Edge.ToNodeIndex = Candidate.ToIndex;
		Edge.MoveSpeed = Candidate.MoveSpeed;

		Edge.bTraversable = true; // 추가

		// 이 진입 연결이 선택된 원본 구간
		Edge.OriginalFromNodeIndex =
			Candidate.FromIndex == INDEX_NONE
			? PlayerIndex
			: Candidate.FromIndex;
		Edge.OriginalToNodeIndex = Candidate.ToIndex;

		EntryEdges.Add(Edge);
	}

	// 새 진입 간선만 기존 Builder로 NavMesh 경로 구성
	if (!RouteNavigationBuilder::Expand(this, Player, Nodes, EntryEdges) ||EntryEdges.IsEmpty())
	{
		return INDEX_NONE;
	}

	TSet<int32> BlockedNodes;

	for (int32 i = 0; i < NodeActors.Num(); ++i)
	{
		if (i != GoalIndex &&State.PassedNodes.Contains(TWeakObjectPtr<ARouteNodeActor>(NodeActors[i])))
		{
			BlockedNodes.Add(i);
		}
	}

	Edges.Append(EntryEdges);

	for (FRouteEdge& Edge : Edges)
	{
		if (BlockedNodes.Contains(Edge.FromNodeIndex) || BlockedNodes.Contains(Edge.ToNodeIndex))
		{
			Edge.bTraversable = false;
		}
	}

	return PlayerIndex;
}

bool ARouteGraphManager::ExpandGraphEdgesWithNavigation(ACharacter* Player)
{
	return RouteNavigationBuilder::Expand(this,Player,Nodes,Edges);
}

void ARouteGraphManager::UpdateRouteProgress(ACharacter* Player) {
	if (!IsValid(Player))
		return;

	// 통과 기록은 서버에서 관리
	if (!Player->HasAuthority())
		return;

	// 이 캐릭터의 기록을 가져옴
	// 처음 호출됐다면 새 기록을 만듦
	FRouteEntryState& State = PlayerEntryStates.FindOrAdd(TWeakObjectPtr<ACharacter>(Player));

	const UCapsuleComponent* Capsule = Player->GetCapsuleComponent();

	if (!IsValid(Capsule))
		return;

	// 캡슐 중심에서 반높이를 빼서 발 위치 계산
	const FVector FootLocation =
		Capsule->GetComponentLocation()
		- FVector(
			0.0f,
			0.0f,
			Capsule->GetScaledCapsuleHalfHeight());

	ARouteNodeActor* ReachedNode = nullptr;

	double ClosestDistanceSquared = FMath::Square(NodeReachRadius);

	for (ARouteNodeActor* NodeActor : NodeActors)
	{
		if (!IsValid(NodeActor))
			continue;

		// Goal은 별도의 도착 반경으로 판단
		if (NodeActor == GoalNodeActor)
			continue;

		const double DistanceSquared = FVector::DistSquared(FootLocation,NodeActor->GetActorLocation());

		if (DistanceSquared <= ClosestDistanceSquared)
		{
			ClosestDistanceSquared = DistanceSquared;
			ReachedNode = NodeActor;
		}
	}

	if (!IsValid(ReachedNode))
		return;

	State.PassedNodes.Add(TWeakObjectPtr<ARouteNodeActor>(ReachedNode));
	// 마지막으로 도착한 노드 기록
	State.LastReachedNode = ReachedNode;
}