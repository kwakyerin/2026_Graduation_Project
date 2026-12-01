// Fill out your copyright notice in the Description page of Project Settings.


#include "BeePawn.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "BeeAIController.h"
#include "GameFramework/GameStateBase.h"

// Sets default values
ABeePawn::ABeePawn()
{
 	// Set this pawn to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryActorTick.bCanEverTick = true;

    //1초마다 로그 실행
    PrimaryActorTick.TickInterval = 0.1f;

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
    FlightMovement->MaxSpeed = 300.0f;
    FlightMovement->Acceleration = 600.0f;
    FlightMovement->Deceleration = 600.0f;

    AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
    AIControllerClass = ABeeAIController::StaticClass();
}

// Called when the game starts or when spawned
void ABeePawn::BeginPlay()
{
	Super::BeginPlay();
	
}

// Called every frame
void ABeePawn::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

    AGameStateBase* GameState = GetWorld()->GetGameState();

    if (!GameState)
        return;

    /*UE_LOG(LogTemp, Warning,TEXT("[%s] Bee=%s | Location=%s | Rotation=%s"),HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
        *GetName(),*GetActorLocation().ToString(),*GetActorRotation().ToString());*/

        // 서버 기준 시간
    float ServerTime = GameState->GetServerWorldTimeSeconds();

    UE_LOG(LogTemp, Warning,TEXT("[%s] Time=%.3f | Bee=%s | Location=%s | Rotation=%s"),GetNetMode() == NM_Client ? TEXT("CLIENT") : TEXT("SERVER"),
        GetWorld()->GetTimeSeconds(),*GetName(),*GetActorLocation().ToString(),*GetActorRotation().ToString());

   /* UE_LOG(LogTemp, Warning,
        TEXT("[%s] LocalTime=%.3f | ServerTime=%.3f"),
        GetNetMode() == NM_Client ? TEXT("CLIENT") : TEXT("SERVER"),
        GetWorld()->GetTimeSeconds(),
        GameState->GetServerWorldTimeSeconds()
    );*/
}

// Called to bind functionality to input
void ABeePawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

}

