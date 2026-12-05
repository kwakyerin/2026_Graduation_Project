// Fill out your copyright notice in the Description page of Project Settings.


#include "BeeAIController.h"

#include "BehaviorTree/BehaviorTree.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "GameFramework/Pawn.h"
#include "UtilityAISelector.h"
#include "Engine/World.h"
#include "Gradu_ProCharacter.h"
#include "GameFramework/PlayerController.h"

void ABeeAIController::OnPossess(APawn* InPawn) {
    Super::OnPossess(InPawn);

    UE_LOG(LogTemp, Warning,
        TEXT("[Bee AI] Controller=%s, Pawn=%s"),
        *GetNameSafe(this),
        *GetNameSafe(InPawn));

    InitializeBlackboardAndBehaviorTree();
}


void ABeeAIController::InitializeBlackboardAndBehaviorTree()
{
    // Blackboard 초기화 및 BT 실행
    if (!BeeBehaviorTree || !BeeBehaviorTree->BlackboardAsset)
    {
        UE_LOG(LogTemp, Warning, TEXT("[Bee AI] Missing Behavior Tree or Blackboard asset"));
        return;
    }

    UBlackboardComponent* BlackboardComp = nullptr;
    if (!UseBlackboard(BeeBehaviorTree->BlackboardAsset, BlackboardComp))
    {
        UE_LOG(LogTemp, Warning, TEXT("[Bee AI] Blackboard initialization failed"));
        return;
    }
    //벌의 시작 위치 저장
    if (APawn* ControlledPawn = GetPawn())
    {
        GetBlackboardComponent()->SetValueAsVector(TEXT("HomeLocation"),
            ControlledPawn->GetActorLocation()
        );
    }

    UpdateDecision(); 

    if (!RunBehaviorTree(BeeBehaviorTree))
    {
        UE_LOG(LogTemp, Warning, TEXT("[Bee AI] Failed to start Behavior Tree "));

        return;
    }

    StartDecisionUpdates();

}

void ABeeAIController::StartDecisionUpdates()
{
    // Utility 판단을 주기적으로 실행하도록 설정
    const float Interval = FMath::Max(DecisionInterval, 0.05f);

    GetWorldTimerManager().SetTimer(DecisionTimerHandle, this, &ABeeAIController::UpdateDecision, Interval, true);
}

void ABeeAIController::StopDecisionUpdates()
{
    // Utility 판단 갱신 중단
    GetWorldTimerManager().ClearTimer(DecisionTimerHandle);
}

void ABeeAIController::UpdateDecision()
{
    // 상황 수집 → 점수 계산 → 행동 선택 → Blackboard 반영
    if (!HasAuthority() || !IsValid(GetPawn()) || !GetBlackboardComponent())
    {
        return;
    }

    GatherDecisionContext();

    CalculateUtilityScores();

    SelectBehavior();

    ApplyDecisionToBlackboard();
}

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

void ABeeAIController::SelectBehavior()
{
    // 실행할 행동과 대상 선택
    SelectedAction = UtilityAI::SelectBestAction(MakeArrayView(UtilityCandidates));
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

void ABeeAIController::OnUnPossess()
{
    StopDecisionUpdates();

    Super::OnUnPossess();
}

void ABeeAIController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    StopDecisionUpdates();

    Super::EndPlay(EndPlayReason);
}

bool ABeeAIController::IsCarryingHoney(const APawn* PlayerPawn) const
{
    const AGradu_ProCharacter* PlayerCharacter = Cast<AGradu_ProCharacter>(PlayerPawn);

    return IsValid(PlayerCharacter) && PlayerCharacter->IsCarryingHoney();
}