// Fill out your copyright notice in the Description page of Project Settings.


#include "BeeAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"
#include "UtilityAISelector.h"

void ABeeAIController::OnPossess(APawn* InPawn) {
    Super::OnPossess(InPawn);

    UE_LOG(LogTemp, Warning,
        TEXT("[Bee AI] Controller=%s, Pawn=%s"),
        *GetNameSafe(this),
        *GetNameSafe(InPawn));

    InitializeBlackboardAndBehaviorTree();
}


void ABeeAIController::InitializeBlackboardAndBehaviorTree()
{
    // Blackboard 초기화 및 BT 실행
    if (!BeeBehaviorTree || !BeeBehaviorTree->BlackboardAsset)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Bee AI] Missing Behavior Tree or Blackboard asset"));
        return;
    }

    UBlackboardComponent* BlackboardComp = nullptr;
    if (!UseBlackboard(BeeBehaviorTree->BlackboardAsset, BlackboardComp))
    {
        UE_LOG(LogTemp, Warning, TEXT("[Bee AI] Blackboard initialization failed"));
        return;
    }
    //벌의 시작 위치 저장
    if (APawn* ControlledPawn = GetPawn())
    {
        GetBlackboardComponent()->SetValueAsVector(TEXT("HomeLocation"),
            ControlledPawn->GetActorLocation()
        );
    }

    UpdateDecision(); 

    if (!RunBehaviorTree(BeeBehaviorTree))
    {
        UE_LOG(LogTemp, Warning, TEXT("[Bee AI] Failed to start Behavior Tree "));

        return;
    }

    StartDecisionUpdates();
}

void ABeeAIController::StartDecisionUpdates()
{
    // Utility 판단을 주기적으로 실행하도록 설정
    const float Interval = FMath::Max(DecisionInterval, 0.05f);

    GetWorldTimerManager().SetTimer(DecisionTimerHandle,this,&ABeeAIController::UpdateDecision,Interval,true);
}

void ABeeAIController::StopDecisionUpdates()
{
    // Utility 판단 갱신 중단
    GetWorldTimerManager().ClearTimer(DecisionTimerHandle);
}

void ABeeAIController::UpdateDecision()
{
    // 상황 수집 → 점수 계산 → 행동 선택 → Blackboard 반영
    UBlackboardComponent* BlackboardComp = GetBlackboardComponent();
    if (!BlackboardComp)
    {
        return;
    }

    const FUtilityActionCandidate Candidates[] =
    {
        { FName(TEXT("Wander")), 10.0f, true }
    };

    const FName SelectedAction = UtilityAI::SelectBestAction(MakeArrayView(Candidates));

    BlackboardComp->SetValueAsName(TEXT("SelectedBehavior"), SelectedAction);
}

void ABeeAIController::GatherDecisionContext()
{
    // 판단에 필요한 현재 상황 정보 수집
}

void ABeeAIController::CalculateUtilityScores()
{
    // 배회·공격 점수 계산
}

void ABeeAIController::SelectBehavior()
{
    // 실행할 행동과 대상 선택
}

void ABeeAIController::ApplyDecisionToBlackboard()
{
    // 선택한 행동과 대상을 Blackboard에 기록
}

void ABeeAIController::OnUnPossess()
{
    StopDecisionUpdates();

    Super::OnUnPossess();
}

void ABeeAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopDecisionUpdates();

    Super::EndPlay(EndPlayReason);
}