// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureAIController.h"
#include "UtilityAISelector.h"
#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"

// 행동 후보 중 가장 높은 점수를 가진 행동 선택
void ACreatureAIController::SelectBehavior()
{
    SelectedCandidate = UtilityAI::SelectBestAction(MakeArrayView(UtilityCandidates));
}

// AI 행동 판단 타이머 시작
void ACreatureAIController::StartDecisionUpdates()
{
    // 서버에서만 AI 판단 진행
    if (!HasAuthority() || !IsValid(GetPawn()))
    {
        return;
    }

    // 최소 판단 주기 제한
    const float Interval = FMath::Max(DecisionInterval, 0.05f);

    GetWorldTimerManager().SetTimer(DecisionTimerHandle,this,&ACreatureAIController::UpdateDecision,Interval,true);
}

// AI 행동 판단 타이머 중단
void ACreatureAIController::StopDecisionUpdates()
{
    GetWorldTimerManager().ClearTimer(DecisionTimerHandle);
}

// Pawn 제어 해제 시 타이머 중단
void ACreatureAIController::OnUnPossess()
{
    StopDecisionUpdates();

    Super::OnUnPossess();
}

// 액터 종료 시 타이머 중단
void ACreatureAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopDecisionUpdates();

    Super::EndPlay(EndPlayReason);
}

// 생물 AI의 공통 행동 판단 과정
void ACreatureAIController::UpdateDecision()
{
    // 서버 권한 및 유효성 검사
    if (!HasAuthority() || !IsValid(GetPawn()) || !GetBlackboardComponent())
    {
        return;
    }

    // 1. 현재 상황 정보 수집
    GatherDecisionContext();

    // 2. 행동 후보 및 Utility 점수 계산
    CalculateUtilityScores();

    // 3. 가장 높은 점수의 행동 선택
    SelectBehavior();

    // 4. 선택 결과를 Blackboard에 전달
    ApplyDecisionToBlackboard();
}

// AIController가 Pawn을 제어하기 시작할 때 호출
void ACreatureAIController::OnPossess(APawn* InPawn)
{
    Super::OnPossess(InPawn);

    // 서버 및 Pawn 유효성 검사
    if (!HasAuthority() || !IsValid(InPawn))
    {
        return;
    }

    UE_LOG(LogTemp, Warning,
        TEXT("[Creature AI] Controller=%s, Pawn=%s"),
        *GetNameSafe(this),
        *GetNameSafe(InPawn));

    InitializeBlackboardAndBehaviorTree();
}

// Blackboard 초기화 및 Behavior Tree 실행
void ACreatureAIController::InitializeBlackboardAndBehaviorTree()
{
    // 1. 생물별 Behavior Tree 가져오기
    UBehaviorTree* BehaviorTree = GetCreatureBehaviorTree();

    // 2. Behavior Tree 및 Blackboard 유효성 검사
    if (!IsValid(BehaviorTree) || !BehaviorTree->BlackboardAsset)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[Creature AI] Missing Behavior Tree or Blackboard"));

        return;
    }

    // 3. Blackboard 초기화
    UBlackboardComponent* BlackboardComp = nullptr;

    if (!UseBlackboard(BehaviorTree->BlackboardAsset, BlackboardComp) || !IsValid(BlackboardComp))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[Creature AI] Blackboard initialization failed"));

        return;
    }

    // 4. 생물의 시작 위치 저장
    APawn* ControlledPawn = GetPawn();

    if (!IsValid(ControlledPawn))
    {
        return;
    }

    BlackboardComp->SetValueAsVector(TEXT("HomeLocation"),ControlledPawn->GetActorLocation()
    );

    // 5. 최초 행동 판단
    UpdateDecision();

    // 6. Behavior Tree 실행
    if (!RunBehaviorTree(BehaviorTree))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[Creature AI] Failed to start Behavior Tree"));

        return;
    }

    // 7. 주기적인 행동 판단 시작
    StartDecisionUpdates();
}