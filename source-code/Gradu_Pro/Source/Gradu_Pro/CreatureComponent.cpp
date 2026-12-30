// Fill out your copyright notice in the Description page of Project Settings.


#include "CreatureComponent.h"
#include "GameFramework/Actor.h"

// Sets default values
UCreatureComponent::UCreatureComponent()
{
 	// Set this actor to call Tick() every frame.  You can turn this off to improve performance if you don't need it.
	PrimaryComponentTick.bCanEverTick = false;

}

void UCreatureComponent::BeginPlay()
{
    Super::BeginPlay();

    // 서버에서 체력 초기화
    if (GetOwner() && GetOwner()->HasAuthority())
    {
        CurrentHealth = MaxHealth;
    }
}

void UCreatureComponent::ApplyDamage(float DamageAmount)
{
    // 서버에서만 처리
    if (!GetOwner() || !GetOwner()->HasAuthority())
    {
        return;
    }

    // 이미 사망했거나 유효하지 않은 데미지
    if (IsDead() || DamageAmount <= 0.0f)
    {
        return;
    }

    // 체력 감소
    CurrentHealth = FMath::Clamp(CurrentHealth - DamageAmount,0.0f,MaxHealth);
}

float UCreatureComponent::GetCurrentHealth() const
{
    return CurrentHealth;
}

bool UCreatureComponent::IsDead() const
{
    return CurrentHealth <= 0.0f;
}