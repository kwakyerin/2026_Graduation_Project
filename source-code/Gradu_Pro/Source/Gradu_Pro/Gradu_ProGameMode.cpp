// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gradu_ProGameMode.h"
#include "DeliveryGameState.h"

AGradu_ProGameMode::AGradu_ProGameMode()
{
	// 배송 진행 상태를 관리하는 GameState 지정
	GameStateClass = ADeliveryGameState::StaticClass();
}
