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

};
