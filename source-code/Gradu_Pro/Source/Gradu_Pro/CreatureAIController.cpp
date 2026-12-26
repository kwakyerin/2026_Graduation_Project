// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureAIController.h"
#include "UtilityAISelector.h"


// 행동 후보 중 가장 높은 점수를 가진 행동 선택
void ACreatureAIController::SelectBehavior()
{
    SelectedAction = UtilityAI::SelectBestAction(MakeArrayView(UtilityCandidates));
}
