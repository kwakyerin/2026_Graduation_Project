// Fill out your copyright notice in the Description page of Project Settings.


#include "DeliveryGameState.h"

//배송완료 갯수 1증가
void ADeliveryGameState::AddDeliveredCount()
{
	//서버에서만 갯수 변경 처리
	if (!HasAuthority())
	{
		return;
	}

	DeliveredCount++;

	UE_LOG(LogTemp, Warning, TEXT("배송완료 갯수 : %d"), DeliveredCount);
}
