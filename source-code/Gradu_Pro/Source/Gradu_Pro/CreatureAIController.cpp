// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureAIController.h"
#include "UtilityAISelector.h"


// 행동 후보 중 가장 높은 점수를 가진 행동 선택
void ACreatureAIController::SelectBehavior()
{
    SelectedAction = UtilityAI::SelectBestAction(MakeArrayView(UtilityCandidates));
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