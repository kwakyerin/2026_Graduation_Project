// Fill out your copyright notice in the Description page of Project Settings.


#include "BeeAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Gradu_ProCharacter.h"
#include "GameFramework/PlayerController.h"

#include "BeePawn.h"



void ABeeAIController::GatherDecisionContext()
{
    DetectedHoneyPlayers.Reset();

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
            FDetectedHoneyPlayer& Detected = DetectedHoneyPlayers.AddDefaulted_GetRef();

            Detected.Player = PlayerPawn;
            Detected.DistanceSquared = DistanceSquared;
        }

    }
}

void ABeeAIController::CalculateUtilityScores()
{
    // 이전 행동 후보 초기화
    UtilityCandidates.Reset();

    // 1. 배회 행동 후보 추가
    FUtilityActionCandidate WanderCandidate;

    WanderCandidate.ActionId = FName(TEXT("Wander"));
    WanderCandidate.Score = WanderScore;
    WanderCandidate.bCanRun = true;
    WanderCandidate.bNeedsTarget = false;

    UtilityCandidates.Add(WanderCandidate);

    // 2. 가까운 플레이어 순서로 정렬
    DetectedHoneyPlayers.StableSort([](const FDetectedHoneyPlayer& A,const FDetectedHoneyPlayer& B)
        {
            return A.DistanceSquared < B.DistanceSquared;
        }
    );

    // 3. 감지된 플레이어별 꿀 추적 행동 후보 생성
    for (const FDetectedHoneyPlayer& Detected : DetectedHoneyPlayers)
    {
        APawn* PlayerPawn = Detected.Player.Get();

        if (!IsValid(PlayerPawn))
        {
            continue;
        }

        FUtilityActionCandidate HoneyCandidate;

        HoneyCandidate.ActionId = FName(TEXT("ApproachHoney"));
        HoneyCandidate.Score = ApproachHoneyScore;
        HoneyCandidate.bCanRun = true;
        HoneyCandidate.Target = PlayerPawn;
        HoneyCandidate.bNeedsTarget = true;

        UtilityCandidates.Add(HoneyCandidate);
    }
}


void ABeeAIController::ApplyDecisionToBlackboard()
{
    // 선택한 행동과 대상을 Blackboard에 기록
    UBlackboardComponent* BlackboardComp = GetBlackboardComponent();

    if (!BlackboardComp)
    {
        return;
    }

    // 선택된 행동 또는 대상이 유효하지 않으면 배회
    if (!SelectedCandidate.bCanRun ||
        SelectedCandidate.ActionId.IsNone() ||
        (SelectedCandidate.bNeedsTarget &&
            !SelectedCandidate.Target.IsValid()))
    {
        SelectedCandidate = FUtilityActionCandidate{};

        SelectedCandidate.ActionId = FName(TEXT("Wander"));
        SelectedCandidate.Score = WanderScore;
        SelectedCandidate.bCanRun = true;
    }
    // 선택된 행동에 따라 이동 속도 변경
    if (ABeePawn* Bee = Cast<ABeePawn>(GetPawn()))
    {
        const bool bSprint =
            SelectedCandidate.ActionId == FName(TEXT("ApproachHoney"));

        Bee->ApplyFlightSpeed(bSprint);
    }

    // Blackboard 변경 알림 일시 중지
    BlackboardComp->PauseObserverNotifications();

    // 행동 대상 설정
    if (SelectedCandidate.bNeedsTarget)
    {
        BlackboardComp->SetValueAsObject(
            TEXT("TargetActor"),
            SelectedCandidate.Target.Get()
        );
    }
    else
    {
        // 이전 행동 대상 제거
        BlackboardComp->ClearValue(TEXT("TargetActor"));
    }

    BlackboardComp->SetValueAsName(TEXT("SelectedBehavior"), SelectedCandidate.ActionId);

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