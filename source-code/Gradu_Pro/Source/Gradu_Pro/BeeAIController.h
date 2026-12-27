// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "CreatureAIController.h"

#include "UtilityAITypes.h"
#include "BeeAIController.generated.h"

/**
 * 
 */
class UBehaviorTree;
UCLASS()
class GRADU_PRO_API ABeeAIController : public ACreatureAIController
{
	GENERATED_BODY()
protected:
	
    UPROPERTY(EditDefaultsOnly, Category = "Bee|AI")
    TObjectPtr<UBehaviorTree> BeeBehaviorTree;

    // 벌 전용 Behavior Tree 반환
    virtual UBehaviorTree* GetCreatureBehaviorTree() const override;

private:

    // 현재 상황 정보 수집
    virtual void GatherDecisionContext() override;

    // 배회·공격의 Utility 점수 계산
    virtual void CalculateUtilityScores() override;


    // 선택 결과를 Blackboard에 전달
    virtual void ApplyDecisionToBlackboard() override;

    UPROPERTY(EditDefaultsOnly, Category = "Bee|Detection", meta = (ClampMin = "0.0"))
    float HoneyDetectRange = 1000.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Bee|Utility")
    float WanderScore = 10.0f;

    UPROPERTY(EditDefaultsOnly, Category = "Bee|Utility")
    float ApproachHoneyScore = 100.0f;

    // 감지된 꿀 운반자 정보
    struct FDetectedHoneyPlayer
    {
        // 감지된 플레이어
        TWeakObjectPtr<APawn> Player;

        // 벌과 플레이어 사이의 거리 제곱
        double DistanceSquared = 0.0;
    };

    // 감지된 꿀 운반자 목록
    TArray<FDetectedHoneyPlayer> DetectedHoneyPlayers;

    bool IsCarryingHoney(const APawn* PlayerPawn) const;

};
