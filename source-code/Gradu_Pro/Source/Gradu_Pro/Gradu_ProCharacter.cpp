// Copyright Epic Games, Inc. All Rights Reserved.

#include "Gradu_ProCharacter.h"
#include "CargoActor.h"
#include "TestProjectile.h"
#include "InputCoreTypes.h"
#include "EngineUtils.h"
#include "DrawDebugHelpers.h"
#include "RouteGraphManager.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Gradu_Pro.h"

AGradu_ProCharacter::AGradu_ProCharacter()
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

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

//화물 상호작용(e키 잘 작동하는지 먼저 확인)
void AGradu_ProCharacter::InteractCargo()
{
	//죽으면 화물 상호작용X
	if (bIsDead) return;

	UE_LOG(LogTemp, Warning,TEXT("[%s] InteractCargo | Character=%s"),HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"),
		*GetName());

	Server_InteractCargo();
}

void AGradu_ProCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AGradu_ProCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AGradu_ProCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AGradu_ProCharacter::Look);
	
		//플레이어 컨트롤러키
		PlayerInputComponent->BindKey(EKeys::LeftMouseButton,IE_Pressed,this,&AGradu_ProCharacter::Fire);

		//조준 시작(오른쪽키 누르기)
		PlayerInputComponent->BindAction("Aim", IE_Pressed, this, &AGradu_ProCharacter::StartAiming);

		//조준 종료(오른쪽키 떼기)
		PlayerInputComponent->BindAction("Aim", IE_Released, this, &AGradu_ProCharacter::StopAiming);
	}
	else
	{
		UE_LOG(LogGradu_Pro, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AGradu_ProCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AGradu_ProCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AGradu_ProCharacter::DoMove(float Right, float Forward)
{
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

void AGradu_ProCharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AGradu_ProCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void AGradu_ProCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}


//여기서부터 동기화 설정 시작

//AI 경로 요청
void AGradu_ProCharacter::RequestRoute()
{
	if (!IsLocallyControlled())
	{
		return;
	}

	Server_RequestRoute();
}

//클라 요청 받아서 서버에서 경로 계산
void AGradu_ProCharacter::Server_RequestRoute_Implementation()
{
	if (!HasAuthority())
	{
		return;
	}

	//맵에 배치된 경로관리 액처 찾기
	ARouteGraphManager* Manager =Cast<ARouteGraphManager>(
			UGameplayStatics::GetActorOfClass(GetWorld(),ARouteGraphManager::StaticClass())
		);

	//경로 관리액터 없을 시 함수종료 
	if (!IsValid(Manager))
	{
		UE_LOG(LogTemp, Warning,TEXT("[Route] RouteGraphManager not found"));

		return;
	}

	//경로 
	TArray<FRoutePathResult> Results = Manager->FindRoutes(this, 3);

	//탐색된 경로가 없을 때
	if (Results.IsEmpty())
	{
		UE_LOG(LogTemp, Warning,TEXT("[Route] No routes found"));

		return;
	}

	//이전 경로 데이터 초기화
	ReplicatedRoutes.Points.Empty();
	ReplicatedRoutes.PathLengths.Empty();

	//탐색된 경로들을 순서대로 저장
	for (const FRoutePathResult& Route : Results)
	{
		//유효하지 않은 경로는 제외
		if (!Route.bFound || Route.PathPoints.IsEmpty())
		{
			continue;
		}

		//현재 경로의 좌표 개수 저장
		ReplicatedRoutes.PathLengths.Add(Route.PathPoints.Num());

		//현재 경로의 모든 좌표 저장
		for (const FVector& Point : Route.PathPoints)
		{
			ReplicatedRoutes.Points.Add(FVector_NetQuantize(Point));
		}
	}

	//서버에 저장된 데이터 확인
	UE_LOG(LogTemp, Warning,TEXT("[SERVER] Routes=%d, TotalPoints=%d"),ReplicatedRoutes.PathLengths.Num(),
		ReplicatedRoutes.Points.Num());

	//호스트가 조종하는 캐릭터라면 직접 시각화
	if (IsLocallyControlled())
	{
		UpdateRouteVisualization();
	}


	//서버 데이터 확인 로그
	for (int32 i = 0;i < ReplicatedRoutes.PathLengths.Num();i++)
	{
		UE_LOG(LogTemp, Warning,TEXT("[SERVER] Route[%d] PointCount=%d"),i + 1,ReplicatedRoutes.PathLengths[i]);
	}

	for (int32 i = 0;i < ReplicatedRoutes.Points.Num();i++)
	{
		UE_LOG(LogTemp, Warning,TEXT("[SERVER] Point[%d]=%s"),i,*ReplicatedRoutes.Points[i].ToString());
	}

	ForceNetUpdate();

	UE_LOG(LogTemp, Warning,TEXT("[SERVER] IsLocallyControlled=%d"),IsLocallyControlled());

	ForceNetUpdate();
}

//경로 데이터가 복제되면 클라에서 실행
void AGradu_ProCharacter::OnRep_Routes()
{
	//클라 동기화 확인로그
	UE_LOG(LogTemp, Warning,TEXT("[CLIENT] Routes=%d, Points=%d"),ReplicatedRoutes.PathLengths.Num(),
		ReplicatedRoutes.Points.Num());

	//경로별 좌표 갯수
	for (int32 i = 0;i < ReplicatedRoutes.PathLengths.Num();i++)
	{
		UE_LOG(LogTemp, Warning,TEXT("[CLIENT] Route[%d] PointCount=%d"),i + 1,ReplicatedRoutes.PathLengths[i]);
	}


	//클라에서 받은 모든 좌표 출력로그
	for (int32 i = 0;i < ReplicatedRoutes.Points.Num();i++)
	{
		UE_LOG(LogTemp, Warning,TEXT("[CLIENT] Point[%d]=%s"),i,*ReplicatedRoutes.Points[i].ToString());
	}

	//자신이 조종하는 캐릭터 경로만 시각화
	if (!IsLocallyControlled())
	{
		return;
	}

	//경로 시각화 함수 호출
	UpdateRouteVisualization();
}

//계산된 경로 화면에 표시
void AGradu_ProCharacter::UpdateRouteVisualization()
{
	UWorld* World = GetWorld();

	if (!World)
	{
		return;
	}

	// 경로별 색상
	const FColor RouteColors[3] = {
		FColor::Green,
		FColor::Blue,
		FColor::Yellow
	};

	// 현재 경로가 시작하는 배열 위치
	int32 StartIndex = 0;

	// 저장된 경로 개수만큼 반복
	for (int32 RouteIndex = 0;
		RouteIndex < ReplicatedRoutes.PathLengths.Num();
		RouteIndex++)
	{
		// 현재 경로의 좌표 개수
		const int32 PointCount =
			ReplicatedRoutes.PathLengths[RouteIndex];

		// 배열 범위를 벗어나지 않도록 확인
		if (PointCount <= 0 ||StartIndex > ReplicatedRoutes.Points.Num() ||
			PointCount > ReplicatedRoutes.Points.Num() - StartIndex)
		{
			UE_LOG(LogTemp, Warning,TEXT("[Route] Invalid path data"));
			return;
		}

		// 현재 경로 색상
		const FColor Color = RouteColors[RouteIndex % 3];

		// 현재 경로의 모든 좌표 순회
		for (int32 i = 0; i < PointCount; i++)
		{
			FVector Start =FVector(ReplicatedRoutes.Points[StartIndex + i])+ FVector(0, 0, 20);

			// 좌표마다 빨간 구 표시
			DrawDebugSphere(World,Start,10.0f,12,FColor::Red,false,10.0f);

			//다음 좌표가 있으면 선으로 연결
			if (i < PointCount - 1)
			{
				FVector End =FVector(ReplicatedRoutes.Points[StartIndex + i + 1])+FVector(0, 0, 20);

				DrawDebugLine(World,Start,End,Color,false,10.0f,0,10.0f);
			}
		}

		UE_LOG(LogTemp, Warning,TEXT("[Route] Path %d visualized. Points=%d"),RouteIndex + 1,PointCount);

		//다음 경로의 시작 위치로 이동
		StartIndex += PointCount;
	}
}

//복제할 변수 등록
void AGradu_ProCharacter::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	//ai 경로 복제
	DOREPLIFETIME_CONDITION(AGradu_ProCharacter, ReplicatedRoutes, COND_OwnerOnly);

	//화물 포인터 복제
	DOREPLIFETIME(AGradu_ProCharacter, CarriedCargo);

	//플레이어 체력 복제
	DOREPLIFETIME(AGradu_ProCharacter, CurrentHP);

	//플레이어 사망상태 복제
	DOREPLIFETIME(AGradu_ProCharacter, bIsDead);

	//플레이어 무적상태 복제
	DOREPLIFETIME(AGradu_ProCharacter, bIsInvincible);
}

void AGradu_ProCharacter::Server_InteractCargo_Implementation()
{
	//죽으면 화물 상호작용X
	if (bIsDead) return;

	//들고 있는 상태면 내려놓기
	if (CarriedCargo)
	{
		DropCargo();
		return;
	}

	//주변 화물 탐색
	TArray<AActor*> CargoActors;

	UGameplayStatics::GetAllActorsOfClass(GetWorld(),ACargoActor::StaticClass(),CargoActors);

	for (AActor* Actor : CargoActors)
	{
		ACargoActor* Cargo = Cast<ACargoActor>(Actor);

		if (!IsValid(Cargo))
		{
			continue;
		}

		float Distance = FVector::Dist(GetActorLocation(),Cargo->GetActorLocation());

		//200cm 이내 화물만 집기
		if (Distance > 200.f)
		{
			continue;
		}

		//다른 플레이어가 갖고 있으면 패스
		if (Cargo->GetOwner() != nullptr)
		{
			continue;
		}

		//물리 비활성화
		Cargo->SetCargoPhysicsEnabled(false);

		// 캐릭터에 화물 부착
		const bool bAttached = Cargo->AttachToComponent(GetRootComponent(),
			FAttachmentTransformRules::SnapToTargetNotIncludingScale
		);

		if (!bAttached)
		{
			Cargo->SetCargoPhysicsEnabled(true);
			UE_LOG(LogTemp, Warning,TEXT("[SERVER] Cargo Attach Failed"));
			continue;
		}

		//부착 위치 설정
		Cargo->SetActorRelativeLocation(FVector(100.f, 0.f, 50.f));

		//소유권 설정
		Cargo->SetOwner(this);

		//운반 상태 저장
		CarriedCargo = Cargo;
		Cargo->SetIsCarried(true);

		UE_LOG(LogTemp, Warning,TEXT("[SERVER] Cargo Picked Up"));
		UE_LOG(LogTemp, Warning, TEXT("[CARGO] Cargo Picked Up Successfully"));

		break;
	}
}
//플레이어의 꿀통 소지 여부 
bool AGradu_ProCharacter::IsCarryingHoney() const
{
	return IsValid(CarriedCargo) && CarriedCargo->ActorHasTag(FName(TEXT("Honey")));
}

//화물 내려놓기(소유권 해제)
void AGradu_ProCharacter::DropCargo(bool bDeathDrop)
{
	if (!HasAuthority() || !IsValid(CarriedCargo))return;

	ACargoActor* Cargo = CarriedCargo;

	//플레이어랑 분리
	Cargo->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);

	if(!bDeathDrop)
	{
		//플레이어 앞에 내려놓기(임시)
		FVector DropLocation = GetActorLocation() + GetActorForwardVector() * 150.f;
		DropLocation.Z -= 42.f;
		Cargo->SetActorLocation(DropLocation);
	}

	//운반 상태 및 소유권 해제
	Cargo->SetIsCarried(false);
	Cargo->SetOwner(nullptr);

	//물리 활성화
	Cargo->SetCargoPhysicsEnabled(true);

	CarriedCargo = nullptr;

	UE_LOG(LogTemp, Warning, TEXT("[SERVER] Cargo Dropped"));
}

//여기서부터 발사체 설정
void AGradu_ProCharacter::Fire()
{
	//화물 운반 중 발사 금지
	if (CarriedCargo != nullptr)
	{
		//UE_LOG(LogTemp, Warning,TEXT("[%s] Fire Blocked - Carrying Cargo"),HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"));
		return;
	}

	//카메라 위치/회전값 가져오기
	FVector CameraLocation = FollowCamera->GetComponentLocation();

	//카메라 바라보는 방향
	FVector CameraForward = FollowCamera->GetForwardVector();
	FVector TraceEnd =CameraLocation + CameraForward * 10000.0f;

	FHitResult HitResult;

	FCollisionQueryParams QueryParams;
	QueryParams.AddIgnoredActor(this);

	//카메라 방향으로 충돌 검사
	bool bHit = GetWorld()->LineTraceSingleByChannel(HitResult,CameraLocation,TraceEnd,ECC_Visibility,QueryParams
	);

	//충돌 지점 또는 최대 탐색 지점
	FVector TargetLocation = bHit ? HitResult.ImpactPoint : TraceEnd;

	//디버그선(조준 방향)
	//DrawDebugLine(GetWorld(),CameraLocation,TargetLocation,FColor::Green,false,3.0f,0,1.0f);

	//디버그 구
	//DrawDebugSphere(GetWorld(),TargetLocation,10.0f,12,FColor::Red,false,3.0f);

	//기존 발사 방식 유지
	FVector FireDirection = CameraForward;
	FireDirection.Z += 0.05f;

	Server_Fire(TargetLocation);
}

void AGradu_ProCharacter::Server_Fire_Implementation(FVector_NetQuantize TargetLocation)
{
	//죽었을 때 발사X
	if (bIsDead) return;

	// 화물 운반 중 발사 불가능
	if (CarriedCargo != nullptr)
	{
		return;
	}

	if (!ProjectileClass)
	{
		return;
	}

	//발사체 생성 위치
	FVector SpawnLocation =GetActorLocation()+ GetActorForwardVector() * 80.0f+ GetActorRightVector() * 35.0f
		+ FVector(0.0f, 0.0f, 70.0f);

	//발사체 생성 위치에서 목표 지점까지 방향 계산
	FVector FireDirection =(FVector(TargetLocation) - SpawnLocation).GetSafeNormal();

	//발사 방향 회전값으로 변환
	FRotator SpawnRotation = FireDirection.Rotation();

	//발사체 생성
	FActorSpawnParameters SpawnParams;
	SpawnParams.Owner = this;
	SpawnParams.Instigator = this;

	ATestProjectile* Projectile =GetWorld()->SpawnActor<ATestProjectile>(ProjectileClass,
		SpawnLocation,SpawnRotation,SpawnParams);
}

//조준 설정
void AGradu_ProCharacter::StartAiming()
{
	//죽었을 때 에임X
	if (bIsDead)return;

	if (CarriedCargo != nullptr)
	{
		UE_LOG(LogTemp, Warning,TEXT("[%s] Aim Blocked - Carrying Cargo"),HasAuthority() ? TEXT("SERVER") : TEXT("CLIENT"));
		return;
	}

	bIsAiming = true;

	//카메라 줌인
	CameraBoom->TargetArmLength = 180.0f;
	CameraBoom->SocketOffset = FVector(0.0f, 60.0f, 20.0f);

	//에임 자기 화면에만 표시되게 하기
	if (IsLocallyControlled())
	{
		if (!AimWidget && AimWidgetClass)
		{
			AimWidget = CreateWidget<UUserWidget>(GetWorld(), AimWidgetClass);

			if (AimWidget)
			{
				AimWidget->AddToViewport();
			}
		}

		if (AimWidget)
		{
			AimWidget->SetVisibility(ESlateVisibility::Visible);
		}
	}

	UE_LOG(LogTemp, Warning, TEXT("[AIM] Start Aiming"));
}

void AGradu_ProCharacter::StopAiming()
{
	bIsAiming = false;

	//조준 해제 시 카메라 원래 거리로 복귀하게 하기
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->SocketOffset = FVector::ZeroVector;

	// 에임 숨김
	if (AimWidget)
	{
		AimWidget->SetVisibility(ESlateVisibility::Collapsed);
	}

	UE_LOG(LogTemp, Warning, TEXT("[AIM] Stop Aiming"));
}

//여기서부터 플레이어 HP 관리 

//클라에서 HP 변경 시 출력
void AGradu_ProCharacter::OnRep_CurrentHP()
{
	UE_LOG(LogTemp, Warning,TEXT("[Client] %s HP : %.1f / %.1f"),*GetName(), CurrentHP, MaxHP);
}

//클라에서 사망 상태 변경
void AGradu_ProCharacter::OnRep_IsDead()
{
	if (bIsDead) {
		GetCharacterMovement()->StopMovementImmediately();
		GetCharacterMovement()->DisableMovement();
	}
	else
	{
		GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	}
	//1=사망,0=살아잇음
	UE_LOG(LogTemp, Warning, TEXT("[Client] %s IsDead : %d"), *GetName(), bIsDead);
}

//클라에서 무적상태 변경할 때 호출(1=무적/0=무적X)
void AGradu_ProCharacter::OnRep_IsInvincible()
{
	UE_LOG(LogTemp, Warning, TEXT("[Client] %s IsInvincible : %d"), *GetName(), bIsInvincible);
}

//플레이어 사망 관리(강제로 화물 소유권 박탈)
void AGradu_ProCharacter::Die()
{
	bIsDead = true;

	//죽으면 화물 내려놓기
	if (CarriedCargo)
	{
		DropCargo(true);
	}

	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();

	UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s died."), *GetName());
	
	//타이머
	GetWorldTimerManager().SetTimer(RespawnTimerHandle, this, &AGradu_ProCharacter::Respawn, RespawnDelay, false);
}

//플레이어 부활 관리
void AGradu_ProCharacter::Respawn()
{
	if (!HasAuthority() || !bIsDead)return;

	CurrentHP = MaxHP;
	bIsDead = false;
	bIsInvincible = true;
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s respawned."), *GetName());
	//무적상태 타이머 
	GetWorldTimerManager().SetTimer(InvincibleTimerHandle, this, &AGradu_ProCharacter::EndInvincibility, InvincibleDuration, false);
}

//무적상태 종료
void AGradu_ProCharacter::EndInvincibility()
{
	if (!HasAuthority()) return;
	bIsInvincible = false;

	UE_LOG(LogTemp, Warning, TEXT("[SERVER] %s invincibility ended."), *GetName());
}

//체력감소 관리
void AGradu_ProCharacter::ReduceHP(float Damage)
{
	if (bIsDead || !HasAuthority()|| bIsInvincible) return;

	if (Damage <= 0.0f) return;

	CurrentHP = FMath::Clamp(CurrentHP - Damage, 0.0f, MaxHP);

	UE_LOG(LogTemp, Warning,TEXT("[Server] Player HP : %.1f / %.1f"),CurrentHP, MaxHP);

	if (CurrentHP <= 0.0f)
	{
		Die();
	}
}
