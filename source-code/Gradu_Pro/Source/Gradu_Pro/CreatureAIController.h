// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "UtilityAITypes.h"
#include "CreatureAIController.generated.h"

/**
 * 모든 생물 AIController의 공통 부모 클래스
 */
UCLASS(Abstract)
class GRADU_PRO_API ACreatureAIController : public AAIController
{
	GENERATED_BODY()
protected:

    // 현재 실행 가능한 행동 후보 목록
    TArray<FUtilityActionCandidate> UtilityCandidates;

    // 최종 선택된 행동
    FName SelectedAction = NAME_None;

    // Utility 점수를 기반으로 행동 선택
    void SelectBehavior();
};
