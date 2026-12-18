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
	BuildGraphData(Nodes, Edges);
}

void ARouteGraphManager::BuildGraphData(TArray<FRouteNode>& OutNodes,TArray<FRouteEdge>& OutEdges)
{
	OutNodes.Reset();
	OutEdges.Reset();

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
	OutNodes.SetNum(NodeActors.Num());

	for (int32 i = 0; i < NodeActors.Num(); ++i)
	{
		OutNodes[i].WorldLocation = NodeActors[i]->GetActorLocation();
	}

	// 같은 방향의 간선을 중복 생성하지 않도록 추가
	auto AddEdge = [&OutEdges](int32 From, int32 To, float Speed)
		{
			for (const FRouteEdge& ExistingEdge : OutEdges)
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

			OutEdges.Add(Edge);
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
		OutNodes.Num(), OutEdges.Num());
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

		State.PassedNodes.Add(TWeakObjectPtr<ARouteNodeActor>(NodeActors[JunctionIndex]));
		State.ProgressAnchorIndex = INDEX_NONE;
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

		if (!FMath::IsFinite(Candidate.MoveSpeed) || Candidate.MoveSpeed <= 0.0f)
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
		Candidate.MoveSpeed = Player->GetCharacterMovement()->MaxWalkSpeed;
		
		Candidates.Add(Candidate);
	}
	if (Candidates.IsEmpty())
		return INDEX_NONE;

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

ARouteNodeActor* ARouteGraphManager::FindBypassedNode(
	ACharacter* Player,
	FRouteEntryState& State,
	const FVector& FootLocation)
{
	constexpr double SampleInterval = 0.15;
	constexpr double MatchRadius = 300.0;
	constexpr double MinimumProgress = 200.0;
	constexpr int32 RequiredForwardSamples = 2;

	UWorld* World = GetWorld();
	UNavigationSystemV1* NavSys =
		UNavigationSystemV1::GetNavigationSystem(this);

	if (!World || !NavSys)
		return nullptr;

	const double Now = World->GetTimeSeconds();

	if (Now < State.NextSampleTime)
		return nullptr;

	State.NextSampleTime = Now + SampleInterval;

	if (State.ProgressEdges.IsEmpty())
	{
		if (Now < State.NextGraphRetryTime)
			return nullptr;

		State.NextGraphRetryTime = Now + 1.0;

		TArray<FRouteNode> NewNodes;
		TArray<FRouteEdge> NewEdges;
		BuildGraphData(NewNodes, NewEdges);

		if (!RouteNavigationBuilder::Expand(this, Player, NewNodes, NewEdges) ||
			NewEdges.IsEmpty())
		{
			return nullptr;
		}

		State.ProgressNodes = MoveTemp(NewNodes);
		State.ProgressEdges = MoveTemp(NewEdges);
	}

	const auto ResetSamples = [&State]()
		{
			State.PreviousLink = FIntPoint(INDEX_NONE, INDEX_NONE);
			State.ForwardSamples = 0;
		};

	const int32 LastIndex =
		NodeActors.IndexOfByKey(State.LastReachedNode.Get());

	if (State.ProgressAnchorIndex != LastIndex)
	{
		State.ProgressAnchorIndex = LastIndex;
		State.TrackedNextIndex = INDEX_NONE;
		ResetSamples();
	}

	int32 AnchorIndex = LastIndex;
	if (AnchorIndex == INDEX_NONE)
		AnchorIndex = NodeActors.IndexOfByKey(StartNodeActor);

	if (!NodeActors.IsValidIndex(AnchorIndex) ||
		!IsValid(NodeActors[AnchorIndex]) ||
		NodeActors[AnchorIndex] == GoalNodeActor)
	{
		return nullptr;
	}

	FNavLocation NavFoot;
	const FNavAgentProperties& AgentProps = Player->GetNavAgentPropertiesRef();

	if (!NavSys->ProjectPointToNavigation(
		FootLocation, NavFoot, FVector(10.0, 10.0, 100.0), &AgentProps))
	{
		ResetSamples();
		return nullptr;
	}

	const auto IsUnpassed = [&](int32 Index)
		{
			if (!NodeActors.IsValidIndex(Index) || !IsValid(NodeActors[Index]))
				return false;

			return !State.PassedNodes.Contains(
				TWeakObjectPtr<ARouteNodeActor>(NodeActors[Index]));
		};

	struct FMatch
	{
		int32 From = INDEX_NONE;
		int32 To = INDEX_NONE;
		FVector Point = FVector::ZeroVector;
		double DistanceSquared = TNumericLimits<double>::Max();
		double DistanceAlong = 0.0;
	};

	const auto FindMatches = [&](const TSet<int32>& Origins, FMatch& Result)
		{
			int32 MatchCount = 0;

			for (int32 End = 0; End < State.ProgressEdges.Num();)
			{
				const int32 Begin = End++;
				const FRouteEdge& First = State.ProgressEdges[Begin];
				const int32 From = First.OriginalFromNodeIndex;
				const int32 To = First.OriginalToNodeIndex;

				while (End < State.ProgressEdges.Num() &&
					State.ProgressEdges[End].OriginalFromNodeIndex == From &&
					State.ProgressEdges[End].OriginalToNodeIndex == To)
				{
					++End;
				}

				if (!Origins.Contains(From) || !IsUnpassed(To))
					continue;

				FMatch Match;
				Match.From = From;
				Match.To = To;
				double DistanceBeforeSegment = 0.0;

				for (int32 Index = Begin; Index < End; ++Index)
				{
					const FRouteEdge& Edge = State.ProgressEdges[Index];
					const FVector& A =
						State.ProgressNodes[Edge.FromNodeIndex].WorldLocation;
					const FVector& B =
						State.ProgressNodes[Edge.ToNodeIndex].WorldLocation;

					const FVector Point =
						FMath::ClosestPointOnSegment(NavFoot.Location, A, B);
					const double DistanceSquared =
						FVector::DistSquared(NavFoot.Location, Point);

					if (DistanceSquared < Match.DistanceSquared)
					{
						Match.Point = Point;
						Match.DistanceSquared = DistanceSquared;
						Match.DistanceAlong =
							DistanceBeforeSegment + FVector::Dist(A, Point);
					}

					DistanceBeforeSegment += FVector::Dist(A, B);
				}

				if (Match.DistanceSquared <= FMath::Square(MatchRadius))
				{
					Result = Match;
					++MatchCount;
					if (MatchCount == 2)
						break;
				}
			}

			return MatchCount;
		};

	TSet<int32> AnchorOrigins;
	AnchorOrigins.Add(AnchorIndex);

	FMatch Match;
	const int32 IncomingMatches = FindMatches(AnchorOrigins, Match);

	if (IncomingMatches > 1)
	{
		ResetSamples();
		return nullptr;
	}

	const bool bOnIncomingLink = IncomingMatches == 1;

	if (!bOnIncomingLink)
	{
		if (LastIndex == INDEX_NONE || State.TrackedNextIndex == INDEX_NONE)
		{
			ResetSamples();
			return nullptr;
		}

		// B, C, D 이후 구간을 함께 비교해 겹치는 길에서는 판정을 보류한다.
		TSet<int32> SuccessorOrigins;
		for (const FRouteEdge& Edge : State.ProgressEdges)
		{
			const int32 To = Edge.OriginalToNodeIndex;
			if (Edge.OriginalFromNodeIndex == AnchorIndex &&
				IsUnpassed(To) && NodeActors[To] != GoalNodeActor)
			{
				SuccessorOrigins.Add(To);
			}
		}

		if (FindMatches(SuccessorOrigins, Match) != 1 ||
			Match.From != State.TrackedNextIndex)
		{
			ResetSamples();
			return nullptr;
		}
	}

	const FIntPoint CurrentLink(Match.From, Match.To);
	const bool bMovedForward =
		State.PreviousLink == CurrentLink &&
		Match.DistanceAlong > State.PreviousDistanceAlong + 1.0;

	State.ForwardSamples = bMovedForward ? State.ForwardSamples + 1 : 0;
	State.PreviousLink = CurrentLink;
	State.PreviousDistanceAlong = Match.DistanceAlong;

	if (State.ForwardSamples < RequiredForwardSamples ||
		Match.DistanceAlong < MinimumProgress)
	{
		return nullptr;
	}

	if (LastIndex != INDEX_NONE && bOnIncomingLink &&
		State.TrackedNextIndex == Match.To)
	{
		return nullptr;
	}

	// 벽 너머의 선분을 잘못 잡지 않도록 확정 직전에 합류 가능 여부를 확인한다.
	if (!NavFoot.Location.Equals(Match.Point, 1.0))
	{
		const UNavigationPath* JoinPath =
			UNavigationSystemV1::FindPathToLocationSynchronously(
				this, NavFoot.Location, Match.Point, Player);

		if (!IsValid(JoinPath) || !JoinPath->IsValid() ||
			JoinPath->IsPartial() ||
			JoinPath->GetPathLength() > MatchRadius + 50.0)
		{
			ResetSamples();
			return nullptr;
		}
	}

	if (LastIndex == INDEX_NONE)
		return NodeActors[AnchorIndex];

	if (bOnIncomingLink)
	{
		State.TrackedNextIndex = Match.To;
		return nullptr;
	}

	return NodeActors[Match.From];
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
		ReachedNode = FindBypassedNode(Player, State, FootLocation);

	if (!IsValid(ReachedNode))
		return;

	State.PassedNodes.Add(TWeakObjectPtr<ARouteNodeActor>(ReachedNode));
	State.LastReachedNode = ReachedNode;
	State.ProgressAnchorIndex = INDEX_NONE;

}