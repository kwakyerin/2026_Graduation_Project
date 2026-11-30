// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DeliveryZone.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

UCLASS()
class GRADU_PRO_API ADeliveryZone : public AActor
{
	GENERATED_BODY()
	
public:	
	// Sets default values for this actor's properties
	ADeliveryZone();

protected:
	// Called when the game starts or when spawned
	virtual void BeginPlay() override;

	//배송지 외형
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UStaticMeshComponent* ZoneMesh;

	//배송 감지 영역
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly)
	UBoxComponent* DeliveryBox;

public:	
	// Called every frame
	virtual void Tick(float DeltaTime) override;

};
