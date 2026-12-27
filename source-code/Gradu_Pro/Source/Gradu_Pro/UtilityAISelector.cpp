// Fill out your copyright notice in the Description page of Project Settings.


#include "UtilityAISelector.h"

UtilityAISelector::UtilityAISelector()
{
}

UtilityAISelector::~UtilityAISelector()
{
}

FUtilityActionCandidate UtilityAI::SelectBestAction(TConstArrayView<FUtilityActionCandidate> Candidates)
{
    const FUtilityActionCandidate* BestCandidate = nullptr;

    for (const FUtilityActionCandidate& Candidate : Candidates)
    {
        if (!Candidate.bCanRun || Candidate.ActionId.IsNone())
        {
            continue;
        }

        // 대상이 필요한 행동인데 대상이 유효하지 않으면 제외
        if (Candidate.bNeedsTarget && !Candidate.Target.IsValid())
        {
            continue;
        }

        if (BestCandidate == nullptr || Candidate.Score > BestCandidate->Score)
        {
            BestCandidate = &Candidate;
        }
    }

    // 선택된 행동 후보 전체 반환
    return BestCandidate ? *BestCandidate : FUtilityActionCandidate{};
}