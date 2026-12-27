// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "UtilityAITypes.h"
#include "TimerManager.h"
#include "CreatureAIController.generated.h"
class UBehaviorTree;

/**
 * 모든 생물 AIController의 공통 부모 클래스
 */
UCLASS(Abstract)
class GRADU_PRO_API ACreatureAIController : public AAIController
{
	GENERATED_BODY()
protected:
    // Pawn 제어 해제 시 타이머 정리
    virtual void OnUnPossess() override;

    // 액터 종료 시 타이머 정리
    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

    // AI 판단 타이머 시작 및 중단
    void StartDecisionUpdates();
    void StopDecisionUpdates();

    // 생물 AI의 공통 행동 판단 과정
    void UpdateDecision();

    // 생물별 상황 정보 수집
    virtual void GatherDecisionContext() {}

    // 생물별 행동 후보 및 Utility 점수 계산
    virtual void CalculateUtilityScores() {}

    // 생물별 행동 판단 결과를 Blackboard에 전달
    virtual void ApplyDecisionToBlackboard() {}

    // AI 판단 주기
    UPROPERTY(EditDefaultsOnly, Category = "Creature|AI",meta = (ClampMin = "0.05"))
    float DecisionInterval = 0.3f;

    // 현재 실행 가능한 행동 후보 목록
    TArray<FUtilityActionCandidate> UtilityCandidates;

    // 최종 선택된 행동 및 대상 정보
    FUtilityActionCandidate SelectedCandidate;

    // Utility 점수를 기반으로 행동 선택
    void SelectBehavior();

    // AIController가 Pawn을 제어하기 시작할 때 호출
    virtual void OnPossess(APawn* InPawn) override;

    // 생물별 Behavior Tree 반환
    virtual UBehaviorTree* GetCreatureBehaviorTree() const
    {
        return nullptr;
    }

private:

    // AI 판단 타이머 관리 변수
    FTimerHandle DecisionTimerHandle;

    // Blackboard 초기화 및 Behavior Tree 실행
    void InitializeBlackboardAndBehaviorTree();
};
