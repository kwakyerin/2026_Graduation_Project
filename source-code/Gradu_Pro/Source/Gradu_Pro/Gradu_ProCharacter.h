// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Gradu_ProCharacter.generated.h"


class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;

class ACargoActor;
class ATestProjectile;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

//여러 경로 좌표 저장
USTRUCT(BlueprintType)
struct FReplicatedRouteData
{
	GENERATED_BODY()

	//모든 경로 좌표를 순서대로 계산
	UPROPERTY()
	TArray<FVector_NetQuantize> Points;

	// 각 경로 좌표 갯수
	UPROPERTY()
	TArray<int32> PathLengths;
};

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AGradu_ProCharacter : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AGradu_ProCharacter();

	//화물 상호작용
	UFUNCTION(BlueprintCallable, Category = "Cargo")
	void InteractCargo();

	//플레이어의 꿀통 소지 여부
	bool IsCarryingHoney() const;

	//서버에서 화물 집기 및 내려놓기 처리
	UFUNCTION(Server, Reliable)
	void Server_InteractCargo();

private:
	//화물 내려놓기
	void DropCargo(bool bDeathDrop = false);

protected:

	// 현재 들고 있는 화물
	UPROPERTY(Replicated)
	ACargoActor* CarriedCargo = nullptr;

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }

//여기서부터 동기화
public:

	//플레이어가 AI 경로 안내를 요청
	UFUNCTION(BlueprintCallable, Category = "AI Route")
	void RequestRoute();

	//클라가 서버에 경로 계산 요청
	UFUNCTION(Server, Unreliable)
	void Server_RequestRoute();

	//최대 3개 경로 데이터 복제시키기
	UPROPERTY(ReplicatedUsing = OnRep_Routes)
	FReplicatedRouteData ReplicatedRoutes;

	//클라가 경로 데이터를 수신하면 실행
	UFUNCTION()
	void OnRep_Routes();

	//경로 화면에 표시
	void UpdateRouteVisualization();

	//복제할 변수 등록
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;


//여기서부터 발사체 설정
protected:
	//발사할 발사체 클래스
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	TSubclassOf<ATestProjectile> ProjectileClass;

public:
	//발사 입력 처리
	void Fire();

	//조준 시작
	void StartAiming();

	//조준 종료
	void StopAiming();

	//조준 중인지 확인
	bool bIsAiming = false;

	// 서버에 발사 요청
	UFUNCTION(Server, Reliable)
	void Server_Fire(FVector_NetQuantize TargetLocation);

//여기서부터 에임 관리
public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Aim|UI")
	TSubclassOf<UUserWidget> AimWidgetClass;

	UPROPERTY()
	UUserWidget* AimWidget = nullptr;

//플레이어 HP관리
private:
	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float MaxHP = 100.0f;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentHP)
	float CurrentHP = 100.0f;

	UFUNCTION()
	void OnRep_CurrentHP();

	//셀프 부활쿨타임=10초
	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float RespawnDelay = 10.0f;

	UFUNCTION()
	void OnRep_IsDead();

	UPROPERTY(ReplicatedUsing = OnRep_IsDead)
	bool bIsDead = false;

	//무적 지속시간=3초
	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float InvincibleDuration = 3.0f;

	//무적상태 동기화
	UPROPERTY(ReplicatedUsing = OnRep_IsInvincible)
	bool bIsInvincible = false; //무적상태 여부

	UFUNCTION()
	void OnRep_IsInvincible();

	void Die();
	void Respawn();
	void EndInvincibility();

	FTimerHandle RespawnTimerHandle; //부활 타이머
	FTimerHandle InvincibleTimerHandle; //무적 타이머

public:
	UFUNCTION(BlueprintPure, Category = "Health")
	float GetCurrentHP() const
	{
		return CurrentHP;
	}

	UFUNCTION(BlueprintPure, Category = "Health")
	float GetMaxHP() const
	{
		return MaxHP;
	}

	//체력감소 관리
	UFUNCTION(BlueprintCallable, Category = "Health")
	void ReduceHP(float Damage);
};


