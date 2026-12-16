#include "MegaPlayerCharacter.h"
#include "MegaCharacterData.h"
#include "Combat/MegaCollision.h"
#include "Combat/MegaDamageLibrary.h"
#include "Combat/MegaHealthComponent.h"
#include "Weapons/MegaWeaponComponent.h"
#include "Progression/MegaLevelComponent.h"
#include "Upgrades/MegaUpgradeComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"

#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputActionValue.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"

AMegaPlayerCharacter::AMegaPlayerCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

	// Perfil "MegaPlayer" (DefaultEngine.ini): como Pawn, pero solapa con Enemy y EnemyProjectile
	GetCapsuleComponent()->SetCollisionProfileName(MegaCollision::PlayerProfile);
	GetCapsuleComponent()->SetGenerateOverlapEvents(true);
	GetCapsuleComponent()->SetNotifyRigidBodyCollision(true);

	HealthComponent = CreateDefaultSubobject<UMegaHealthComponent>(TEXT("HealthComponent"));
	WeaponComponent = CreateDefaultSubobject<UMegaWeaponComponent>(TEXT("WeaponComponent"));
	LevelComponent = CreateDefaultSubobject<UMegaLevelComponent>(TEXT("LevelComponent"));
	UpgradeComponent = CreateDefaultSubobject<UMegaUpgradeComponent>(TEXT("UpgradeComponent"));

	// La rotación del personaje la controlamos nosotros en Tick (suavizada hacia el yaw de la cámara)
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->bUseControllerDesiredRotation = false;

	// El deslizamiento usa el agachado del motor para reducir la cápsula (comprueba si hay sitio al levantarse)
	MoveComp->GetNavAgentPropertiesRef().bCanCrouch = true;
	MoveComp->bCanWalkOffLedgesWhenCrouching = true;

	// Brazo de cámara que sigue la rotación del controlador (el mouse)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = CameraDistance;
	CameraBoom->bUsePawnControlRotation = true;
	CameraBoom->bDoCollisionTest = true;

	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Un solo salto por ahora (el contador ya está preparado para ampliarlo)
	JumpMaxCount = 1;
}

void AMegaPlayerCharacter::BeginPlay()
{
	Super::BeginPlay();

	GetCapsuleComponent()->OnComponentBeginOverlap.AddDynamic(this, &AMegaPlayerCharacter::OnCapsuleBeginOverlap);
	GetCapsuleComponent()->OnComponentHit.AddDynamic(this, &AMegaPlayerCharacter::OnCapsuleHit);
	HealthComponent->OnDeath.AddDynamic(this, &AMegaPlayerCharacter::HandleDeath);
	WeaponComponent->OnMeleeAttack.AddDynamic(this, &AMegaPlayerCharacter::HandleMeleeAttack);

	ApplyCharacterData();
	CameraBoom->TargetArmLength = CameraDistance;
	CameraBoomBaseLocation = CameraBoom->GetRelativeLocation();
	bIsInAir = GetCharacterMovement()->IsFalling();
}

void AMegaPlayerCharacter::ApplyCharacterData()
{
	if (!CharacterData)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no tiene CharacterData asignado; se usan los valores por defecto."), *GetName());
		HealthComponent->InitializeHealth(HealthComponent->GetMaxHealth());
		return;
	}

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->MaxWalkSpeed = CharacterData->WalkSpeed;
	MoveComp->JumpZVelocity = CharacterData->JumpZVelocity;
	MoveComp->AirControl = CharacterData->AirControl;

	HealthComponent->InitializeHealth(CharacterData->MaxHealth);
}

float AMegaPlayerCharacter::GetCurrentHealth() const
{
	return HealthComponent->GetCurrentHealth();
}

float AMegaPlayerCharacter::GetMaxHealth() const
{
	return HealthComponent->GetMaxHealth();
}

void AMegaPlayerCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Permite ajustar la distancia en vivo desde el editor o Blueprints
	CameraBoom->TargetArmLength = CameraDistance;

	// El "frente" del personaje es el yaw de la cámara
	if (Controller)
	{
		const FRotator Current = GetActorRotation();
		const FRotator Target(0.f, Controller->GetControlRotation().Yaw, 0.f);
		const FRotator NewRotation = RotationSmoothing > 0.f
			? FMath::RInterpTo(Current, Target, DeltaSeconds, RotationSmoothing)
			: Target;
		SetActorRotation(NewRotation);
	}

	if (bIsSliding)
	{
		UpdateSlide(DeltaSeconds);
	}

	UpdateCameraHeight(DeltaSeconds);

	ApplyDamageFromOverlappingSources();
}

// ---------------------------------------------------------------------------
// Entrada
// ---------------------------------------------------------------------------

void AMegaPlayerCharacter::CreateDefaultInputIfNeeded()
{
	// Crea en memoria las acciones y el mapping que falten, para no depender de assets en Content/
	if (!MoveAction)
	{
		MoveAction = NewObject<UInputAction>(this, TEXT("IA_Move_Default"));
		MoveAction->ValueType = EInputActionValueType::Axis2D;
	}
	if (!LookAction)
	{
		LookAction = NewObject<UInputAction>(this, TEXT("IA_Look_Default"));
		LookAction->ValueType = EInputActionValueType::Axis2D;
	}
	if (!JumpAction)
	{
		JumpAction = NewObject<UInputAction>(this, TEXT("IA_Jump_Default"));
		JumpAction->ValueType = EInputActionValueType::Boolean;
	}
	if (!SlideAction)
	{
		SlideAction = NewObject<UInputAction>(this, TEXT("IA_Slide_Default"));
		SlideAction->ValueType = EInputActionValueType::Boolean;
	}

	if (DefaultMappingContext)
	{
		return;
	}

	UInputMappingContext* Context = NewObject<UInputMappingContext>(this, TEXT("IMC_Default"));

	// Move: X = derecha, Y = adelante. Una tecla da (1,0); Swizzle la pasa a Y, Negate la invierte.
	auto MapMoveKey = [this, Context](const FKey& Key, bool bSwizzleToY, bool bNegate)
	{
		FEnhancedActionKeyMapping& Mapping = Context->MapKey(MoveAction, Key);
		if (bSwizzleToY)
		{
			UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(Context);
			Swizzle->Order = EInputAxisSwizzle::YXZ;
			Mapping.Modifiers.Add(Swizzle);
		}
		if (bNegate)
		{
			Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(Context));
		}
	};
	MapMoveKey(EKeys::W, true, false);
	MapMoveKey(EKeys::S, true, true);
	MapMoveKey(EKeys::D, false, false);
	MapMoveKey(EKeys::A, false, true);

	// Look: movimiento del mouse (X = derecha, Y = arriba)
	Context->MapKey(LookAction, EKeys::Mouse2D);

	// Jump
	Context->MapKey(JumpAction, EKeys::SpaceBar);

	// Slide (mantener)
	Context->MapKey(SlideAction, EKeys::LeftShift);

	DefaultMappingContext = Context;
}

void AMegaPlayerCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	if (const APlayerController* PC = Cast<APlayerController>(Controller))
	{
		CreateDefaultInputIfNeeded();
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem =
			ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(DefaultMappingContext, 0);
		}
	}
}

void AMegaPlayerCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	CreateDefaultInputIfNeeded();

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: el InputComponent no es Enhanced Input. Revisa DefaultInput.ini."), *GetName());
		return;
	}

	Input->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMegaPlayerCharacter::Move);
	Input->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMegaPlayerCharacter::Look);
	Input->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
	Input->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
	Input->BindAction(SlideAction, ETriggerEvent::Started, this, &AMegaPlayerCharacter::OnSlidePressed);
	Input->BindAction(SlideAction, ETriggerEvent::Completed, this, &AMegaPlayerCharacter::OnSlideReleased);
}

void AMegaPlayerCharacter::Move(const FInputActionValue& Value)
{
	// Mientras se desliza, la dirección la marca el frente (la cámara), no WASD
	if (!Controller || bIsSliding)
	{
		return;
	}

	// Movimiento relativo al frente de la cámara (solo yaw, para no moverse hacia el suelo/cielo)
	const FVector2D Axis = Value.Get<FVector2D>();
	const FRotator YawRotation(0.f, Controller->GetControlRotation().Yaw, 0.f);
	const FRotationMatrix YawMatrix(YawRotation);

	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::X), Axis.Y);
	AddMovementInput(YawMatrix.GetUnitAxis(EAxis::Y), Axis.X);
}

void AMegaPlayerCharacter::Look(const FInputActionValue& Value)
{
	if (!Controller)
	{
		return;
	}

	// Escribimos la rotación del controlador directamente para aplicar sensibilidad y límites propios
	const FVector2D Axis = Value.Get<FVector2D>();
	FRotator ControlRotation = Controller->GetControlRotation();
	ControlRotation.Yaw += Axis.X * MouseSensitivity;
	ControlRotation.Pitch = FMath::Clamp(
		FRotator::NormalizeAxis(ControlRotation.Pitch + Axis.Y * MouseSensitivity),
		CameraPitchMin, CameraPitchMax);
	ControlRotation.Roll = 0.f;
	Controller->SetControlRotation(ControlRotation);
}

// ---------------------------------------------------------------------------
// Vida y daño
// ---------------------------------------------------------------------------

float AMegaPlayerCharacter::ReceiveMegaDamage_Implementation(float Amount, AActor* DamageCauser)
{
	return HealthComponent->ApplyDamage(Amount, DamageCauser);
}

void AMegaPlayerCharacter::OnCapsuleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	UMegaDamageLibrary::ApplyContactDamage(OtherActor, this);
}

void AMegaPlayerCharacter::OnCapsuleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit)
{
	UMegaDamageLibrary::ApplyContactDamage(OtherActor, this);
	RegisterWallContact(Hit);
}

void AMegaPlayerCharacter::ApplyDamageFromOverlappingSources()
{
	if (HealthComponent->IsDead() || HealthComponent->IsInvulnerable())
	{
		return;
	}

	TArray<AActor*> Overlapping;
	GetCapsuleComponent()->GetOverlappingActors(Overlapping);
	for (AActor* Other : Overlapping)
	{
		// En cuanto un golpe entra, la invulnerabilidad bloquea el resto este frame
		if (UMegaDamageLibrary::ApplyContactDamage(Other, this) > 0.f)
		{
			break;
		}
	}
}

void AMegaPlayerCharacter::HandleMeleeAttack(const FMegaMeleeAttackInfo& AttackInfo)
{
	ReceiveMeleeAttack(AttackInfo);
}

void AMegaPlayerCharacter::HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer)
{
	UE_LOG(LogTemp, Log, TEXT("%s ha muerto (causante: %s)"), *GetName(), *GetNameSafe(Killer));
	EndSlide();
	GetCharacterMovement()->DisableMovement();
}

// ---------------------------------------------------------------------------
// Salto / estado en el aire
// ---------------------------------------------------------------------------

void AMegaPlayerCharacter::Jump()
{
	// En el aire y junto a un muro: salto de pared en lugar del salto normal
	if (TryWallJump())
	{
		return;
	}

	// Saltar desde un deslizamiento: se termina el deslizamiento pero se conserva la velocidad.
	// Hay que hacerlo antes de Super::Jump, porque el motor no deja saltar si aún "quiere agacharse".
	EndSlide();
	Super::Jump();
}

bool AMegaPlayerCharacter::CanJumpInternal_Implementation() const
{
	// El motor prohíbe saltar agachado; aquí el agachado solo se usa para el deslizamiento,
	// y al saltar desde él la cápsula aún puede estar reducida un frame.
	return JumpIsAllowedInternal();
}

void AMegaPlayerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	++JumpCount;
}

void AMegaPlayerCharacter::Landed(const FHitResult& Hit)
{
	// Aterrizar después de un salto abre una ventana corta en la que se ignora el cooldown del deslizamiento
	if (JumpCount > 0)
	{
		LastJumpLandingTime = GetWorld()->GetTimeSeconds();
	}

	Super::Landed(Hit);
	JumpCount = 0;

	// Tocar el suelo restablece los saltos de pared
	WallJumpCount = 0;
	LastWallContactTime = -1000.0;
	WallContactDirection = FVector::ZeroVector;
}

// ---------------------------------------------------------------------------
// Salto de pared
// ---------------------------------------------------------------------------

void AMegaPlayerCharacter::RegisterWallContact(const FHitResult& Hit)
{
	const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!MoveComp->IsFalling() || Cast<APawn>(Hit.GetActor()))
	{
		return;
	}

	// Inclinación de la superficie respecto al suelo: 0 = suelo, 90 = pared vertical, 180 = techo
	const FVector Normal = Hit.ImpactNormal;
	const float SurfaceAngle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Normal.Z, -1.f, 1.f)));
	if (SurfaceAngle < WallJumpMinWallAngle || SurfaceAngle > 180.f - WallJumpMinWallAngle)
	{
		return;
	}

	const FVector WallNormal = FVector(Normal.X, Normal.Y, 0.f).GetSafeNormal();
	if (WallNormal.IsNearlyZero())
	{
		return;
	}

	// Dirección de llegada: la del barrido que chocó (de TraceStart a TraceEnd). No usamos Velocity
	// porque el motor entrega los golpes al final del movimiento, con la velocidad ya recortada
	// paralela al muro. Al seguir pegado al muro los barridos van paralelos: entonces se conserva
	// la dirección de llegada anterior para poder reflejarla.
	const FVector MoveDirection = FVector(Hit.TraceEnd - Hit.TraceStart).GetSafeNormal2D();
	const bool bSameWall = (WallNormal | LastWallNormal) > 0.95f;
	if ((MoveDirection | WallNormal) < -0.05f)
	{
		WallContactDirection = MoveDirection;
	}
	else if (!bSameWall)
	{
		WallContactDirection = FVector::ZeroVector;
	}

	LastWallNormal = WallNormal;
	LastWallContactTime = GetWorld()->GetTimeSeconds();
}

bool AMegaPlayerCharacter::CanWallJump() const
{
	const UWorld* World = GetWorld();
	if (!World || HealthComponent->IsDead() || !GetCharacterMovement()->IsFalling())
	{
		return false;
	}

	return WallJumpCount < WallJumpMaxCount
		&& World->GetTimeSeconds() - LastWallContactTime <= WallJumpGraceTime;
}

bool AMegaPlayerCharacter::TryWallJump()
{
	if (!CanWallJump())
	{
		return false;
	}

	// Dirección: la de llegada reflejada respecto a la normal del muro (ángulo opuesto).
	// Si llegó de frente o no hay velocidad de llegada, sale recto por la normal.
	FVector Direction = LastWallNormal;
	const float IntoWall = WallContactDirection | LastWallNormal;
	if (IntoWall < -0.05f)
	{
		const FVector Reflected = WallContactDirection - 2.f * IntoWall * LastWallNormal;
		Direction = Reflected.GetSafeNormal2D();
	}

	// Sustituye la velocidad actual (XY y Z) por el impulso del salto de pared
	LaunchCharacter(Direction * WallJumpHorizontalForce + FVector::UpVector * WallJumpVerticalForce, true, true);

	// Usa el contador de saltos existente (así el aterrizaje cuenta como "después de un salto")
	++JumpCount;
	++WallJumpCount;

	// Este contacto ya se gastó: hace falta volver a tocar un muro para otro salto de pared
	LastWallContactTime = -1000.0;
	WallContactDirection = FVector::ZeroVector;
	return true;
}

void AMegaPlayerCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);

	const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	bIsInAir = MoveComp->IsFalling();

	if (bIsSliding && !MoveComp->IsMovingOnGround())
	{
		// Se cayó por un borde: termina el deslizamiento pero la velocidad se conserva en el aire
		EndSlide();
	}
	else if (!bIsSliding && bSlideHeld && MoveComp->IsMovingOnGround())
	{
		// Botón mantenido al aterrizar: empieza a deslizarse (ignora el cooldown si venía de un salto)
		TryStartSlide();
	}
}

// ---------------------------------------------------------------------------
// Deslizamiento
// ---------------------------------------------------------------------------

void AMegaPlayerCharacter::OnSlidePressed()
{
	bSlideHeld = true;
	TryStartSlide();
}

void AMegaPlayerCharacter::OnSlideReleased()
{
	bSlideHeld = false;
	EndSlide();
}

float AMegaPlayerCharacter::GetSlideCooldownRemaining() const
{
	const double Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	return FMath::Max(0.f, static_cast<float>(SlideEndTime + SlideCooldown - Now));
}

bool AMegaPlayerCharacter::CanStartSlide() const
{
	const UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (bIsSliding || HealthComponent->IsDead() || !MoveComp->IsMovingOnGround())
	{
		return false;
	}

	if (MoveComp->Velocity.Size2D() < SlideMinSpeed)
	{
		return false;
	}

	// Cooldown tras el último deslizamiento; única excepción: acabar de aterrizar de un salto
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bCooldownReady = Now >= SlideEndTime + SlideCooldown;
	const bool bJustLandedFromJump = Now - LastJumpLandingTime <= SlideLandingWindow;
	return bCooldownReady || bJustLandedFromJump;
}

void AMegaPlayerCharacter::TryStartSlide()
{
	if (CanStartSlide())
	{
		StartSlide();
	}
}

void AMegaPlayerCharacter::StartSlide()
{
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();

	// Sin frenado del motor: el frenado del deslizamiento lo calculamos nosotros en UpdateSlide
	SavedBrakingFrictionFactor = MoveComp->BrakingFrictionFactor;
	SavedBrakingDecelerationWalking = MoveComp->BrakingDecelerationWalking;
	SavedMaxWalkSpeedCrouched = MoveComp->MaxWalkSpeedCrouched;
	MoveComp->BrakingFrictionFactor = 0.f;
	MoveComp->BrakingDecelerationWalking = 0.f;
	MoveComp->MaxWalkSpeedCrouched = SlideMaxSpeed;

	// Cápsula reducida usando el agachado del motor (ajusta la malla y comprueba el techo al levantarse)
	const float StandingHalfHeight = GetClass()->GetDefaultObject<ACharacter>()->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
	MoveComp->SetCrouchedHalfHeight(StandingHalfHeight * SlideCapsuleScale);
	Crouch();

	bIsSliding = true;
	SlideStartTime = GetWorld()->GetTimeSeconds();

	// Conserva la velocidad que traía, pero dirigida hacia el frente
	const float Speed = FMath::Min(MoveComp->Velocity.Size2D(), SlideMaxSpeed);
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();
	MoveComp->Velocity = FVector(Forward.X * Speed, Forward.Y * Speed, MoveComp->Velocity.Z);
}

void AMegaPlayerCharacter::UpdateSlide(float DeltaSeconds)
{
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	if (!MoveComp->IsMovingOnGround())
	{
		EndSlide();
		return;
	}

	// La velocidad real tras moverse (si chocó con algo, el motor ya la redujo)
	float Speed = MoveComp->Velocity.Size2D();
	const FVector Forward = GetActorForwardVector().GetSafeNormal2D();

	// Pendiente: componente de la gravedad a lo largo del suelo en la dirección del frente.
	// Bajando es positiva (acelera), subiendo es negativa (frena).
	float SlopeAcceleration = 0.f;
	if (MoveComp->CurrentFloor.IsWalkableFloor())
	{
		const FVector FloorNormal = MoveComp->CurrentFloor.HitResult.ImpactNormal;
		const FVector DirectionOnSlope = FVector::VectorPlaneProject(Forward, FloorNormal).GetSafeNormal();
		SlopeAcceleration = MoveComp->GetGravityZ() * DirectionOnSlope.Z * SlideSlopeGain;
	}

	Speed = FMath::Clamp(Speed + (SlopeAcceleration - SlideFriction) * DeltaSeconds, 0.f, SlideMaxSpeed);
	MoveComp->Velocity = FVector(Forward.X * Speed, Forward.Y * Speed, MoveComp->Velocity.Z);

	const double Elapsed = GetWorld()->GetTimeSeconds() - SlideStartTime;
	if (Speed < SlideMinSpeed || Elapsed >= SlideMaxDuration)
	{
		EndSlide();
	}
}

void AMegaPlayerCharacter::EndSlide()
{
	if (!bIsSliding)
	{
		return;
	}

	bIsSliding = false;
	SlideEndTime = GetWorld()->GetTimeSeconds();

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->BrakingFrictionFactor = SavedBrakingFrictionFactor;
	MoveComp->BrakingDecelerationWalking = SavedBrakingDecelerationWalking;
	MoveComp->MaxWalkSpeedCrouched = SavedMaxWalkSpeedCrouched;

	// Se levanta en cuanto haya sitio (si hay techo encima, el motor espera)
	UnCrouch();
}

// ---------------------------------------------------------------------------
// Suavizado de la altura de la cámara
// ---------------------------------------------------------------------------

void AMegaPlayerCharacter::OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnStartCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	// En el suelo el actor acaba de bajar de golpe: subimos el brazo lo mismo para que la cámara
	// no salte y luego lo dejamos bajar suave. En el aire la cápsula encoge sin mover el actor.
	if (GetCharacterMovement()->bCrouchMaintainsBaseLocation)
	{
		CameraHeightOffset += ScaledHalfHeightAdjust;
		UpdateCameraHeight(0.f);
	}
}

void AMegaPlayerCharacter::OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust)
{
	Super::OnEndCrouch(HalfHeightAdjust, ScaledHalfHeightAdjust);

	if (GetCharacterMovement()->bCrouchMaintainsBaseLocation)
	{
		CameraHeightOffset -= ScaledHalfHeightAdjust;
		UpdateCameraHeight(0.f);
	}
}

void AMegaPlayerCharacter::UpdateCameraHeight(float DeltaSeconds)
{
	if (DeltaSeconds > 0.f)
	{
		CameraHeightOffset = CameraHeightSmoothing > 0.f
			? FMath::FInterpTo(CameraHeightOffset, 0.f, DeltaSeconds, CameraHeightSmoothing)
			: 0.f;
	}
	CameraBoom->SetRelativeLocation(CameraBoomBaseLocation + FVector(0.f, 0.f, CameraHeightOffset));
}
