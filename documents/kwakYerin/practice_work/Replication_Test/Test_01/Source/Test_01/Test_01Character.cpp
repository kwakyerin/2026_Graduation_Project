// Copyright Epic Games, Inc. All Rights Reserved.

#include "Test_01Character.h"
#include "PhysicalMaterials/PhysicalMaterial.h"
#include "TimerManager.h"
#include "CargoActor.h"
#include "Kismet/GameplayStatics.h"
#include "TestProjectile.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "InputCoreTypes.h" //컨트롤러
#include "DrawDebugHelpers.h" //fps 라인트레이스 표식
#include "Net/UnrealNetwork.h"
#include "Test_01.h"

ATest_01Character::ATest_01Character()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Health 초기화
	MaxHealth = 100.0f;
	CurrentHealth = MaxHealth;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void ATest_01Character::BeginPlay()
{
	Super::BeginPlay();

	//플레이어 기본 이동속도 저장
	BaseWalkSpeed = GetCharacterMovement()->MaxWalkSpeed;

	UE_LOG(LogTemp, Warning, TEXT("Base Walk Speed : %.1f"), BaseWalkSpeed);
	
	if (HasAuthority()) {
		//타이머 실행(지형감지)
		GetWorldTimerManager().SetTimer(TerrainTimerHandle, this, &ATest_01Character::DetectTerrain, TerrainCheckInterval, true);
		//타이머 실행(지형감지 횟수 출력)
		GetWorldTimerManager().SetTimer(TerrainTestTimerHandle, this, &ATest_01Character::PrintTerrainTraceCount, TerrainTestDuration, false);
	}
}

void ATest_01Character::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &ATest_01Character::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &ATest_01Character::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &ATest_01Character::Look);

		//RPC 연습용 E키 실습
		PlayerInputComponent->BindKey(EKeys::F,IE_Pressed,this,&ATest_01Character::TestRPC);

		//화물 연습용
		PlayerInputComponent->BindKey(EKeys::E,IE_Pressed,this,&ATest_01Character::InteractCargo);

		//왼쪽 마우스
		PlayerInputComponent->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,& ATest_01Character::Fire);
	}
	else
	{
		UE_LOG(LogTest_01, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void ATest_01Character::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void ATest_01Character::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void ATest_01Character::DoMove(float Right, float Forward)
{
	//죽으면 움직이지 못하게 하기
	if (bIsDead)
	{
		return;
	}

	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void ATest_01Character::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void ATest_01Character::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void ATest_01Character::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

void ATest_01Character::TestRPC()
{
	UE_LOG(LogTemp, Warning, TEXT("INPUT : TestRPC called"));

	Server_AddNumber();
}

void ATest_01Character::Server_AddNumber_Implementation()
{

	RPCNumber++;

	//UE_LOG(LogTemp, Warning,TEXT("SERVER RPC : RPCNumber = %d"),RPCNumber);

	Multicast_ShowMessage();
}

void ATest_01Character::Multicast_ShowMessage_Implementation()
{
	UE_LOG(LogTemp, Warning, TEXT("MULTICAST EXECUTED"));
}

void ATest_01Character::OnRep_RPCNumber()
{
	UE_LOG(LogTemp, Warning,TEXT("CLIENT REPNotify : RPCNumber = %d"),RPCNumber);
}


void ATest_01Character::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATest_01Character, RPCNumber);

	// Health
	DOREPLIFETIME(ATest_01Character, CurrentHealth);

	//fps 발사체 시스템 사망 처리
	DOREPLIFETIME(ATest_01Character, bIsDead);

	//지형감지 이동속도 동기화
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME(ATest_01Character, CurrentWalkSpeed); //전달 이동속도
}

//fps 관련 함수
void ATest_01Character::Fire()
{

	//죽은 상태에서 마우스 클릭했을 때 뜨는 텍스트
	if (bIsDead)
	{
		UE_LOG(LogTemp, Warning, TEXT("Cannot Fire : Player is Dead"));
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("Fire() | Authority=%d | LocallyControlled=%d"),
		HasAuthority(),
		IsLocallyControlled());

	Server_Fire();
}

void ATest_01Character::Multicast_FireFX_Implementation()
{
	UE_LOG(LogTemp, Warning, TEXT("Multicast_FireFX() | Authority=%d | LocallyControlled=%d"),
		HasAuthority(),
		IsLocallyControlled());

	BP_PlayFireFX();
}

void ATest_01Character::Server_Fire_Implementation()
{
	//죽었을 때 아무 행동 못하게 막기(죽은 사람만 대상)
	if (bIsDead)
	{
		return;
	}

	if (!ProjectileClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("ProjectileClass is NULL"));
		return;
	}

	FVector SpawnLocation =
		GetActorLocation() +
		GetActorForwardVector() * 100.0f +
		FVector(0.0f, 0.0f, 50.0f);

	FRotator SpawnRotation = GetControlRotation();

	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;

	ATestProjectile* Projectile =
		GetWorld()->SpawnActor<ATestProjectile>(
			ProjectileClass,
			SpawnLocation,
			SpawnRotation,
			SpawnParams
		);

	if (Projectile)
	{
		UE_LOG(LogTemp, Warning, TEXT("SERVER : Projectile Spawned"));
	}
}

//현재 체력상태 출력
void ATest_01Character::OnHealthUpdate()
{
	UE_LOG(LogTemp,Warning,TEXT("Health Update | CurrentHealth = %.1f | Authority = %d"),CurrentHealth,HasAuthority()
	);
}

void ATest_01Character::SetCurrentHealth(float HealthValue)
{
	//서버에서만 HP 변경하기
	if (GetLocalRole() == ROLE_Authority)
	{
		CurrentHealth = FMath::Clamp(HealthValue, 0.0f, MaxHealth);
	}

	OnHealthUpdate();

	// HP가 0이 되면 사망(서버에서 사망판정하기)
	if (CurrentHealth <= 0.0f && !bIsDead)
	{
		bIsDead = true;

		UE_LOG(LogTemp,Warning,TEXT("SERVER : bIsDead = TRUE | %s"),*GetNameSafe(this));

		GetWorldTimerManager().SetTimer(
			RespawnTimerHandle,
			this,
			&ATest_01Character::RespawnPlayer,
			3.0f,
			false
		);
	}
}

void ATest_01Character::OnRep_CurrentHealth()
{
	//서버에서 변경된 HP를 클라가 받음
	OnHealthUpdate();

	// 클라이언트에서 사망 상태 확인
	if (CurrentHealth <= 0.0f){
		UE_LOG(LogTemp,Warning,TEXT("CLIENT : PLAYER DEAD | %s"),*GetNameSafe(this));
	}

}

float ATest_01Character::TakeDamage(float DamageTaken,struct FDamageEvent const& DamageEvent,
	AController* EventInstigator,
	AActor* DamageCauser)
{
	// 이미 죽은 상태라면 데미지 처리하지 않음
	if (bIsDead)
	{
		return 0.0f;
	}

	float DamageApplied = CurrentHealth - DamageTaken;

	SetCurrentHealth(DamageApplied);

	return DamageApplied;
}

//사망 상태 출력
void ATest_01Character::OnRep_IsDead()
{
	UE_LOG(LogTemp,Warning,TEXT("CLIENT : IsDead = %d"),bIsDead);
}

//리스폰 상태 변경(서버에서만)
void ATest_01Character::RespawnPlayer()
{
	if (!HasAuthority())
	{
		return;
	}

	CurrentHealth = MaxHealth;
	bIsDead = false;

	UE_LOG(LogTemp,Warning,TEXT("SERVER : PLAYER RESPAWN | Health = %.1f"),CurrentHealth);
}

//화물 연습
void ATest_01Character::InteractCargo()
{
	UE_LOG(LogTemp,Warning,TEXT("InteractCargo | Authority=%d"),HasAuthority());

	Server_InteractCargo();
}


void ATest_01Character::Server_InteractCargo_Implementation()
{
	UE_LOG(LogTemp, Warning,TEXT("SERVER : Cargo Interaction | Authority=%d"),HasAuthority());

	//이미 화물을 들고 있다면 내려놓기
	if (CarriedCargo)
	{
		ACargoActor* Cargo = CarriedCargo;

		//캐릭터에서 분리
		Cargo->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

		//플레이어 앞에 내려놓기
		FVector DropLocation =GetActorLocation() +GetActorForwardVector() * 150.f;

		DropLocation.Z -= 42.f;
		Cargo->SetActorLocation(DropLocation);

		//운반 상태 및 소유권 해제
		Cargo->SetIsCarried(false);
		Cargo->SetOwner(nullptr);

		//내려놓으면 물리 활성화
		Cargo->SetCargoPhysicsEnabled(true);

		CarriedCargo = nullptr;

		UE_LOG(LogTemp, Warning,TEXT("SERVER : Cargo Dropped"));

		return;
	}

	//주변 화물 탐색
	TArray<AActor*> CargoActors;

	UGameplayStatics::GetAllActorsOfClass(GetWorld(),ACargoActor::StaticClass(),CargoActors);

	for (AActor* Actor : CargoActors)
	{
		ACargoActor* Cargo = Cast<ACargoActor>(Actor);

		if (!Cargo)
			continue;

		float Distance = FVector::Dist(GetActorLocation(),Cargo->GetActorLocation());

		UE_LOG(LogTemp, Warning,
			TEXT("Cargo=%s | Distance=%.1f | Owner=%s"),
			*GetNameSafe(Cargo),
			Distance,
			*GetNameSafe(Cargo->GetOwner())
		);

		//200cm 이내의 화물만 집기
		if (Distance > 200.f)
			continue;

		//다른 플레이어가 소유 중이면 건너뛰기
		if (Cargo->GetOwner() != nullptr)
			continue;

		//부착 전에 물리 비활성화
		Cargo->SetCargoPhysicsEnabled(false);

		//캐릭터에 부착
		const bool bAttached = Cargo->AttachToComponent(
			GetRootComponent(),
			FAttachmentTransformRules::SnapToTargetNotIncludingScale
		);

		UE_LOG(LogTemp, Warning,TEXT("ATTACH RESULT=%d | Parent=%s"),bAttached,*GetNameSafe(Cargo->GetAttachParentActor()));

		//부착 실패 시 원래 상태로 복구
		if (!bAttached)
		{
			Cargo->SetCargoPhysicsEnabled(true);

			UE_LOG(LogTemp, Warning,TEXT("SERVER : Cargo Attach Failed"));

			continue;
		}

		//부착 성공 시 상대 위치 설정
		Cargo->SetActorRelativeLocation(FVector(100.f, 0.f, 50.f));

		//부착 성공 후 소유권 설정
		Cargo->SetOwner(this);

		//운반 상태 저장
		CarriedCargo = Cargo;
		Cargo->SetIsCarried(true);

		UE_LOG(LogTemp, Warning,TEXT("SERVER : Cargo Picked Up | Cargo=%s"),*GetNameSafe(Cargo));

		break;
	}
}

//지형 감지 함수
void ATest_01Character::DetectTerrain()
{
	//서버에서만 지형감지	
	if (!HasAuthority())
	{
		return;
	}

	FHitResult HitResult;

	//라인 트레이스 시작점과 끝점 설정(플레이어 아래 방향으로 200cm)
	FVector Start = GetActorLocation();
	FVector End = Start - FVector(0, 0, 200.0f);

	FCollisionQueryParams Params;
	Params.AddIgnoredActor(this); //자기 자신은 충돌 검사에서 제외
	Params.bReturnPhysicalMaterial = true; //물리 재질 정보 반환

	TerrainTraceCount++;

	//플레이어 아래방향으로 충돌 검사
	if (GetWorld()->LineTraceSingleByChannel(HitResult, Start, End, ECC_Visibility, Params))
	{
		if (HitResult.PhysMaterial.IsValid()) //유효한지 확인
		{
			EPhysicalSurface SurfaceType = HitResult.PhysMaterial->SurfaceType;
			//UE_LOG(LogTemp, Warning, TEXT("Terrain : %s"),*HitResult.PhysMaterial->GetName());

			if (!bHasDetectedTerrain || PreviousSurfaceType != SurfaceType) {
				switch (SurfaceType)
				{
				case SurfaceType1:
					//잔디 이동속도
					CurrentWalkSpeed = BaseWalkSpeed * GrassSpeedMultiplier;
					break;

				case SurfaceType2:
					//사막 이동속도
					CurrentWalkSpeed = BaseWalkSpeed * SandSpeedMultiplier;
					break;

				default:
					//기본 이동속도
					GetCharacterMovement()->MaxWalkSpeed = BaseWalkSpeed;
					break;
				}
				//서버이동속도 적용
				GetCharacterMovement()->MaxWalkSpeed = CurrentWalkSpeed;

				//상태 갱신
				PreviousSurfaceType = SurfaceType;
				bHasDetectedTerrain = true;

				UE_LOG(LogTemp, Warning,TEXT("[%s] %s | Terrain : %s | Walk Speed : %.1f"),HasAuthority() ? TEXT("Server") : TEXT("Client"),
					*GetName(),*HitResult.PhysMaterial->GetName(),GetCharacterMovement()->MaxWalkSpeed);

				//UE_LOG(LogTemp, Warning, TEXT("Terrain : %s, Walk Speed : %.1f"),*HitResult.PhysMaterial->GetName(),GetCharacterMovement()->MaxWalkSpeed);
			}
		}
	}
}

void ATest_01Character::PrintTerrainTraceCount()
{
	UE_LOG(LogTemp, Warning, TEXT("Terrain Trace Count : %d"), TerrainTraceCount);
}

//이동속도 동기화(지형 감지)
void ATest_01Character::OnRep_CurrentWalkSpeed()
{
	GetCharacterMovement()->MaxWalkSpeed = CurrentWalkSpeed;
	UE_LOG(LogTemp, Warning,TEXT("[Client] %s | Replicated Walk Speed : %.1f"),*GetName(), CurrentWalkSpeed);
}
