// Fill out your copyright notice in the Description page of Project Settings.

#include "DeliveryGameState.h"
#include "Net/UnrealNetwork.h"

//배송완료 갯수 1증가
void ADeliveryGameState::AddDeliveredCount()
{
	//서버에서만 갯수 변경 처리
	if (!HasAuthority())
	{
		return;
	}

	DeliveredCount++;

	//UE_LOG(LogTemp, Warning,TEXT("[Server] Delivered Count: %d"), DeliveredCount);
	UE_LOG(LogTemp, Warning,TEXT("[Server] Delivered Count: %d / %d"),DeliveredCount, TargetDeliveryCount);

	//목표 배송량 달성 확인
	if (DeliveredCount == TargetDeliveryCount)
	{
		UE_LOG(LogTemp, Warning,TEXT("Delivery Mission Complete!"));
	}
}

void ADeliveryGameState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	//배송완료 갯수+목표 배송량 복제 등록
	DOREPLIFETIME(ADeliveryGameState, DeliveredCount);
	DOREPLIFETIME(ADeliveryGameState, TargetDeliveryCount);
}

void ADeliveryGameState::OnRep_DeliveredCount()
{
	UE_LOG(LogTemp, Warning,TEXT("[Client] Delivered Count: %d / %d"), DeliveredCount, TargetDeliveryCount);
}
