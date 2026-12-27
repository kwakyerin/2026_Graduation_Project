// Fill out your copyright notice in the Description page of Project Settings.


#include "BeeAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Gradu_ProCharacter.h"
#include "GameFramework/PlayerController.h"



void ABeeAIController::GatherDecisionContext()
{
    // 판단에 필요한 현재 상황 정보 수집
    DetectedHoneyPlayer.Reset();

    APawn* BeePawn = GetPawn();
    UWorld* World = GetWorld();

    if (!IsValid(BeePawn) || !World || HoneyDetectRange <= 0.0f)
    {
        return;
    }

    const FVector BeeLocation = BeePawn->GetActorLocation();

    const double DetectRangeSquared = FMath::Square(static_cast<double>(HoneyDetectRange));

    for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
    {
        APlayerController* PlayerController = It->Get();

        APawn* PlayerPawn = IsValid(PlayerController) ? PlayerController->GetPawn() : nullptr;

        if (!IsValid(PlayerPawn) || PlayerPawn == BeePawn || !IsCarryingHoney(PlayerPawn))
        {
            continue;
        }

        const double DistanceSquared = FVector::DistSquared(BeeLocation, PlayerPawn->GetActorLocation()
        );

        if (DistanceSquared <= DetectRangeSquared)
        {
            DetectedHoneyPlayer = PlayerPawn;
            break;
        }

    }
}

void ABeeAIController::CalculateUtilityScores()
{
    // 배회·공격 점수 계산
    UtilityCandidates.Reset();

    UtilityCandidates.Add(FUtilityActionCandidate{ FName(TEXT("Wander")),WanderScore,true });

    UtilityCandidates.Add(FUtilityActionCandidate{ FName(TEXT("ApproachHoney")),ApproachHoneyScore,DetectedHoneyPlayer.IsValid() });
}


void ABeeAIController::ApplyDecisionToBlackboard()
{
    // 선택한 행동과 대상을 Blackboard에 기록
    UBlackboardComponent* BlackboardComp = GetBlackboardComponent();

    if (!BlackboardComp)
    {
        return;
    }

    APawn* TargetPlayer = nullptr;

    if (SelectedAction == FName(TEXT("ApproachHoney")))
    {
        TargetPlayer = DetectedHoneyPlayer.Get();

        if (!IsValid(TargetPlayer))
        {
            SelectedAction = FName(TEXT("Wander"));
            TargetPlayer = nullptr;
        }
    }

    BlackboardComp->PauseObserverNotifications();

    BlackboardComp->SetValueAsObject(TEXT("TargetActor"), TargetPlayer
    );

    BlackboardComp->SetValueAsName(TEXT("SelectedBehavior"), SelectedAction);

    BlackboardComp->ResumeObserverNotifications(true);
}

UBehaviorTree* ABeeAIController::GetCreatureBehaviorTree() const
{
    return BeeBehaviorTree.Get();
}

bool ABeeAIController::IsCarryingHoney(const APawn* PlayerPawn) const
{
    const AGradu_ProCharacter* PlayerCharacter = Cast<AGradu_ProCharacter>(PlayerPawn);

    return IsValid(PlayerCharacter) && PlayerCharacter->IsCarryingHoney();
}