// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameState.h"
#include "DeliveryGameState.generated.h"

/**
 * 
 */
UCLASS()
class GRADU_PRO_API ADeliveryGameState : public AGameStateBase
{
	GENERATED_BODY()

public:

	//배송완료 갯수 1증가
	UFUNCTION(BlueprintCallable, Category = "Delivery")
	void AddDeliveredCount();

	//배송완료 갯수 반환
	UFUNCTION(BlueprintPure, Category = "Delivery")
	int32 GetDeliveredCount() const
	{
		return DeliveredCount;
	}

	//목표 배송 갯수 반환
	UFUNCTION(BlueprintPure, Category = "Delivery")
	int32 GetTargetDeliveryCount() const
	{
		return TargetDeliveryCount;
	}

	//배송완료 여부 반환
	UFUNCTION(BlueprintPure, Category = "Delivery")
	bool IsDeliveryComplete() const
	{
		return DeliveredCount >= TargetDeliveryCount;
	}

	//복제할 변수 등록
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	//배송완료 갯수 저장+동기화(누적)
	UPROPERTY(ReplicatedUsing = OnRep_DeliveredCount)
	int32 DeliveredCount = 0;

	//클라 배송완료 갯수 변경시 호출
	UFUNCTION()
	void OnRep_DeliveredCount();

	//목표 배송 갯수(현재=1개)
	UPROPERTY(EditDefaultsOnly, Replicated, Category = "Delivery")
	int32 TargetDeliveryCount = 1;

};
