// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "CreatureComponent.generated.h"

// 생물 종류
UENUM(BlueprintType)
enum class ECreatureSpecies : uint8
{
	Unknown,      // 미지정
	Bee,          // 벌
	Bear,         // 곰
	Cockatoo,     // 코카투
	Eagle,        // 독수리
	Dingo,        // 딩고
	Sundew,       // 끈끈이주걱
	Roadrunner    // 로드러너
};
// 생물 공통 컴포넌트
UCLASS(ClassGroup = (AI), meta = (BlueprintSpawnableComponent))
class GRADU_PRO_API UCreatureComponent : public UActorComponent
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	UCreatureComponent();

	// 생물 종류
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Creature|Basic")
	ECreatureSpecies Species = ECreatureSpecies::Unknown;
	// 최대 체력
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Creature|Health",
		meta = (ClampMin = "1.0"))
	float MaxHealth = 100.0f;

	// 배회 속도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "Creature|Movement",
		meta = (ClampMin = "0.0"))
	float WanderSpeed = 300.0f;

	// 질주 속도 (추적, 도망)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "Creature|Movement",
		meta = (ClampMin = "0.0"))
	float SprintSpeed = 500.0f;

	// 공격력
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "Creature|Combat",
		meta = (ClampMin = "0.0"))
	float AttackDamage = 0.0f;

	// 후각 반응도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "Creature|Response",
		meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float OlfactoryResponse = 0.0f;

	// 시각 반응도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "Creature|Response",
		meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float VisualResponse = 0.0f;

	// 진동 반응도
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "Creature|Response",
		meta = (ClampMin = "0.0", ClampMax = "100.0"))
	float VibrationResponse = 0.0f;

	// 데미지 적용
	void ApplyDamage(float DamageAmount);

	// 현재 체력 반환
	float GetCurrentHealth() const;

	// 사망 여부 반환
	bool IsDead() const;

protected:
	virtual void BeginPlay() override;

private:
	// 현재 체력
	UPROPERTY(VisibleInstanceOnly, Category = "Creature|Health")
	float CurrentHealth = 0.0f;
};
