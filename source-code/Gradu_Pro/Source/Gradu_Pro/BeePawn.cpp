// Fill out your copyright notice in the Description page of Project Settings.


#include "BeePawn.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "BeeAIController.h"
#include "GameFramework/GameStateBase.h"
#include "CreatureComponent.h"
// Sets default values
ABeePawn::ABeePawn()
{
 	// Set this pawn to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

    //1초마다 로그 실행
    PrimaryActorTick.TickInterval = 1.0f;

    //벌 액터
    bReplicates =true;

    //벌 위치/회전
    SetReplicateMovement(true);

    CollisionSphere = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionSphere"));

    CollisionSphere->InitSphereRadius(20.0f);
    CollisionSphere->SetCollisionProfileName(TEXT("Pawn"));

    SetRootComponent(CollisionSphere);

    // 외형 컴포넌트 생성
    BeeMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BeeMesh"));

    BeeMesh->SetupAttachment(CollisionSphere);
    BeeMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    // 이동 컴포넌트 생성
    FlightMovement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("FlightMovement"));

    FlightMovement->SetUpdatedComponent(CollisionSphere);

    // 테스트용 값
    FlightMovement->Acceleration = 600.0f;
    FlightMovement->Deceleration = 600.0f;

    // 생물 공통 컴포넌트 생성
    CreatureComponent = CreateDefaultSubobject<UCreatureComponent>(TEXT("CreatureComponent"));

    // 생물 종류 설정
    CreatureComponent->Species = ECreatureSpecies::Bee;

    // 초기 배회 속도 설정
    ApplyFlightSpeed(false);

    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = ABeeAIController::StaticClass();
}

// 행동에 따른 비행 속도 변경
void ABeePawn::ApplyFlightSpeed(bool bSprint)
{
    if (!IsValid(FlightMovement) ||
        !IsValid(CreatureComponent.Get()))
    {
        return;
    }

    // 질주 여부에 따라 최대 이동 속도 변경
    if (bSprint)
    {
        FlightMovement->MaxSpeed = CreatureComponent->SprintSpeed;
    }
    else
    {
        FlightMovement->MaxSpeed = CreatureComponent->WanderSpeed;
    }
}

float ABeePawn::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    //서버에서 데미지처리
    if (!HasAuthority() || !IsValid(CreatureComponent.Get()))
    {
        return 0.0f;
    }

    //부모 클래스 데미지 처리
    float ActualDamage = Super::TakeDamage(DamageAmount,DamageEvent,EventInstigator,DamageCauser);

    // 생물 공통 컴포넌트에서 체력 감소
    CreatureComponent->ApplyDamage(ActualDamage);

    // 피격 후 체력 확인
    UE_LOG(LogTemp, Warning,
        TEXT("[SERVER][BEE] Damage=%.1f | HP=%.1f"),
        ActualDamage, CreatureComponent->GetCurrentHealth());

    //hp 0일때 사라짐
    if (CreatureComponent->IsDead())
    {
        UE_LOG(LogTemp, Warning,TEXT("[SERVER][BEE] Dead : %s"), *GetName());
        Destroy();
    }

    return ActualDamage;
}

// Called when the game starts or when spawned
void ABeePawn::BeginPlay()
{
	Super::BeginPlay();

    // 서버에서 초기 체력 확인
    if (HasAuthority() && IsValid(CreatureComponent.Get()))
    {
        UE_LOG(LogTemp, Warning,
            TEXT("[SERVER][BEE] Name=%s | HP=%.1f/%.1f"),
            *GetName(),
            CreatureComponent->GetCurrentHealth(),
            CreatureComponent->MaxHealth);
    }
	
}

// Called every frame
void ABeePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

    AGameStateBase* GameState = GetWorld()->GetGameState();

    if (!GameState)
        return;

    //서버 기준 시간
    float ServerTime = GameState->GetServerWorldTimeSeconds();

   /* UE_LOG(LogTemp, Warning,TEXT("[%s] Time=%.3f | Bee=%s | Location=%s | Rotation=%s"),GetNetMode() == NM_Client ? TEXT("CLIENT") : TEXT("SERVER"),
        GetWorld()->GetTimeSeconds(),*GetName(),*GetActorLocation().ToString(),*GetActorRotation().ToString());*/
}

// Called to bind functionality to input
void ABeePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

