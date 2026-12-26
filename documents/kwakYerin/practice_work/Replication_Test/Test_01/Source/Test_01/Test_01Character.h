// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "Test_01Character.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class ATestProjectile;
class ACargoActor;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class ATest_01Character : public ACharacter
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;
	
protected:

	virtual void BeginPlay() override;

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
	ATest_01Character();	

protected:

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

public:

	// 클라이언트가 서버에게 요청하는 RPC
	UFUNCTION(Server, Reliable)
	void Server_AddNumber();

	// 서버가 모든 클라이언트에게 실행시키는 RPC
	UFUNCTION(NetMulticast, Reliable)
	void Multicast_ShowMessage();

	// F키를 눌렀을 때 실행
	void TestRPC();

	// fps 전용
	void Fire();

	UFUNCTION(Server, Reliable)
	void Server_Fire();

	UFUNCTION(NetMulticast,Unreliable)
	void Multicast_FireFX();

	// 화물 상호작용
	void InteractCargo();

	UFUNCTION(Server, Reliable)
	void Server_InteractCargo();

	void SetCarrier(ATest_01Character* NewCarrier);

	//Repnotify 현상 확인(함수 관리용)
	// Replication 등록
	virtual void GetLifetimeReplicatedProps(
		TArray<FLifetimeProperty>& OutLifetimeProps
	) const override;

protected:

	//Repnotify 현상 확인(변수 관리용)
	UPROPERTY(ReplicatedUsing = OnRep_RPCNumber)
	int32 RPCNumber = 0;

	UFUNCTION()
	void OnRep_RPCNumber();

	UFUNCTION(BlueprintImplementableEvent, Category = "Fire")
	
	void BP_PlayFireFX();

	// 발사할 Projectile 클래스
	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	TSubclassOf<ATestProjectile> ProjectileClass;

	//HP 관리
	// 최대 체력
	UPROPERTY(EditDefaultsOnly, Category = "Health")
	float MaxHealth;

	// 현재 체력
	UPROPERTY(ReplicatedUsing = OnRep_CurrentHealth)
	float CurrentHealth;

	// CurrentHealth가 클라이언트에 복제되었을 때 호출
	UFUNCTION()
	void OnRep_CurrentHealth();

	// 사망 상태
	UPROPERTY(ReplicatedUsing = OnRep_IsDead)
	bool bIsDead = false;

	UFUNCTION()
	void OnRep_IsDead();

	// 체력 변경 후 공통 처리
	void OnHealthUpdate();

	// 리스폰
	void RespawnPlayer();

	FTimerHandle RespawnTimerHandle;

	//화물 설정
	UPROPERTY()
	ACargoActor* CarriedCargo = nullptr;



public:

	// 최대 체력 가져오기
	UFUNCTION(BlueprintPure, Category = "Health")
	FORCEINLINE float GetMaxHealth() const { return MaxHealth; }

	// 현재 체력 가져오기
	UFUNCTION(BlueprintPure, Category = "Health")
	FORCEINLINE float GetCurrentHealth() const { return CurrentHealth; }

	// 현재 체력 변경
	UFUNCTION(BlueprintCallable, Category = "Health")
	void SetCurrentHealth(float HealthValue);

	// 데미지 처리
	UFUNCTION(BlueprintCallable, Category = "Health")
	float TakeDamage(
		float DamageTaken,
		struct FDamageEvent const& DamageEvent,
		AController* EventInstigator,
		AActor* DamageCauser
	) override;

//여기서부터 physical 마테리얼 설정
private:
	UFUNCTION(BlueprintCallable, Category = "Terrain")
	void DetectTerrain();

	//지형별 속도 관리 여기서부터
	//캐릭터 기본 속도
	float BaseWalkSpeed;
	
	//각 지형별 속도
	float GrassSpeedMultiplier = 1.1f;

	float SandSpeedMultiplier = 0.8f;

	//전에 감지한 지형
	EPhysicalSurface PreviousSurfaceType = SurfaceType_Default;

	//지형 최초 감지 여부
	bool bHasDetectedTerrain = false;


	//타이머 핸들(타이머 관리하고 중지할 때 필요)
	FTimerHandle TerrainTimerHandle;

	//지형감지 호출 주기
	float TerrainCheckInterval = 0.1f;


	//<최적화 테스트 횟수 비교>
	//라인트레이스 호출 횟수
	int32 TerrainTraceCount = 0;

	//호출 횟수 타이머
	FTimerHandle TerrainTestTimerHandle;
	
	//측정 시간
	float TerrainTestDuration = 10.0f;

	void PrintTerrainTraceCount();

	//<지형에 따른 속도 동기화 관리>

	//현재 이동속도
	UPROPERTY(ReplicatedUsing = OnRep_CurrentWalkSpeed)
	float CurrentWalkSpeed = 0.0f;
	//복제 이동속도 클라 적용
	UFUNCTION()
	void OnRep_CurrentWalkSpeed();
};

