// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "TimerManager.h"
#include "UtilityAITypes.h"
#include "BeeAIController.generated.h"

/**
 * 
 */
class UBehaviorTree;
UCLASS()
class GRADU_PRO_API ABeeAIController : public AAIController
{
	GENERATED_BODY()
protected:
	virtual void OnPossess(APawn* InPawn)override;
    UPROPERTY(EditDefaultsOnly, Category = "Bee|AI")
    TObjectPtr<UBehaviorTree> BeeBehaviorTree;

    virtual void OnUnPossess() override;

    virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
private:
    // Blackboard 초기화 및 BT 실행
    void InitializeBlackboardAndBehaviorTree();

    // Utility 판단을 주기적으로 실행하도록 설정 / 해제
    void StartDecisionUpdates();
    void StopDecisionUpdates();

    // 아래 판단 과정을 순서대로 실행
    void UpdateDecision();

    // 현재 상황 정보 수집
    void GatherDecisionContext();

    // 배회·공격의 Utility 점수 계산
    void CalculateUtilityScores();

    // 점수를 바탕으로 행동과 대상 선택
    void SelectBehavior();

    // 선택 결과를 Blackboard에 전달
    void ApplyDecisionToBlackboard();
    FTimerHandle DecisionTimerHandle;

    UPROPERTY(EditDefaultsOnly, Category = "Bee|AI", meta = (ClampMin = "0.05"))
    float DecisionInterval = 0.3f;

    UPROPERTY(EditDefaultsOnly, Category = "Bee|Detection", meta = (ClampMin = "0.0"))
    float HoneyDetectRange = 1000.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Bee|Utility")
    float WanderScore = 10.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Bee|Utility")
    float ApproachHoneyScore = 100.0f;

    TWeakObjectPtr<APawn> DetectedHoneyPlayer;

    TArray<FUtilityActionCandidate> UtilityCandidates;

    FName SelectedAction = NAME_None;

    bool IsCarryingHoney(const APawn* PlayerPawn) const;

};
