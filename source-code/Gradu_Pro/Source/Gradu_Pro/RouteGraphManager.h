// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "RouteTypes.h"
#include "RouteGraphManager.generated.h"

class ARouteNodeActor;
class ACharacter;

struct FRouteEntryState
{
    // 이미 통과한 노드들
    TSet<TWeakObjectPtr<ARouteNodeActor>> PassedNodes;

    // 마지막으로 도착한 노드
    TWeakObjectPtr<ARouteNodeActor> LastReachedNode;

    TArray<FRouteNode> ProgressNodes;
    TArray<FRouteEdge> ProgressEdges;

    int32 ProgressAnchorIndex = INDEX_NONE;
    int32 TrackedNextIndex = INDEX_NONE;

    FIntPoint PreviousLink = FIntPoint(INDEX_NONE, INDEX_NONE);
    double PreviousDistanceAlong = 0.0;
    int32 ForwardSamples = 0;

    double NextSampleTime = 0.0;
    double NextGraphRetryTime = 0.0;

};

UCLASS()
class GRADU_PRO_API ARouteGraphManager : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ARouteGraphManager();

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route Graph")
    TArray<FRouteNode> Nodes;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route Graph")
    TArray<FRouteEdge> Edges;

    UFUNCTION(BlueprintCallable, Category = "Route Graph")
    FRoutePathResult FindPathAStar(int32 StartIndex,int32 GoalIndex);

    // 그래프에 사용할 노드 Actor 목록
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Route Graph")
    TArray<ARouteNodeActor*> NodeActors;

    // 테스트용 출발 노드
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Route Graph")
    ARouteNodeActor* StartNodeActor = nullptr;

    // 목적지 노드
    UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Route Graph")
    ARouteNodeActor* GoalNodeActor = nullptr;

    // 배치한 Actor의 위치와 연결 정보를 그래프로 변환
    void BuildGraphFromActors();

    UFUNCTION(BlueprintCallable, Category = "Route Graph")
    TArray<FRoutePathResult> FindRoutes(ACharacter* Player, int32 K = 3);

    int32 AddPlayerStartNode(ACharacter* Player);//나중에 확장하기 위함

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;
    FRoutePathResult FindPathAStarInternal(int32 StartIndex, int32 GoalIndex, const TSet<int32>& ExcludedNodes, const TSet<int32>& ExcludedEdges);

    // 일반 노드의 도착·통과 판정 범위
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route Graph",
        meta = (ClampMin = "1.0"))
    float NodeReachRadius = 100.0f;

    // 목적지에 실제 도착했다고 판단하는 범위
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Route Graph",
        meta = (ClampMin = "1.0"))
    float GoalArrivalRadius = 50.0f;

private:
    bool ExpandGraphEdgesWithNavigation(ACharacter* Player);

    // 각 캐릭터의 통과 기록과 이동 방향을 따로 보관
    TMap<TWeakObjectPtr<ACharacter>, FRouteEntryState> PlayerEntryStates;

    // 전달받은 캐릭터의 이동 방향과 통과 기록 갱신
    void UpdateRouteProgress(ACharacter* Player);

    void BuildGraphData(TArray<FRouteNode>& OutNodes,TArray<FRouteEdge>& OutEdges);

    ARouteNodeActor* FindBypassedNode(ACharacter* Player,FRouteEntryState& State,const FVector& FootLocation);
};
