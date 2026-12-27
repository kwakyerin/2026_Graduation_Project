// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "UObject/WeakObjectPtr.h"

class AActor;

/**
 * 
 */

struct FUtilityActionCandidate
{
    FName ActionId = NAME_None;
    float Score = 0.0f;
    bool bCanRun = false;
    // 행동 대상
    TWeakObjectPtr<AActor> Target;

    // 행동 실행에 대상이 필요한지 여부
    bool bNeedsTarget = false;
};

class GRADU_PRO_API UtilityAITypes
{
public:
	UtilityAITypes();
	~UtilityAITypes();
};
