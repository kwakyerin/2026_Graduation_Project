// Fill out your copyright notice in the Description page of Project Settings.
//벌 hp 추가작업함
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "BeePawn.generated.h"
class USphereComponent;
class UStaticMeshComponent;
class UFloatingPawnMovement;
class UCreatureComponent;

UCLASS()
class GRADU_PRO_API ABeePawn : public APawn
{
	GENERATED_BODY()

public:
	// Sets default values for this pawn's properties
	ABeePawn();

	// 충돌 범위
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bee")
	USphereComponent* CollisionSphere;

	// 벌의 외형
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bee")
	UStaticMeshComponent* BeeMesh;

	// 비행
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bee")
	UFloatingPawnMovement* FlightMovement;

	// 생물 공통 컴포넌트
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bee")
	TObjectPtr<UCreatureComponent> CreatureComponent;

	//HP 처리
	virtual float TakeDamage(float DamageAmount,struct FDamageEvent const& DamageEvent,AController* EventInstigator,
		AActor* DamageCauser) override;

protected:

	//벌 최대 체력
	UPROPERTY(EditDefaultsOnly, Category = "Bee|Health")
	float MaxHealth = 100.0f;

	//벌 현재 체력
	UPROPERTY(VisibleAnywhere, Category = "Bee|Health")
	float CurrentHealth;

	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

	// Called to bind functionality to input
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

};
