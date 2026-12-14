#include "MegaPlayerCharacter.h"
#include "MegaCharacterData.h"
#include "Combat/MegaCollision.h"
#include "Combat/MegaDamageLibrary.h"
#include "Combat/MegaHealthComponent.h"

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

	// La rotación del personaje la controlamos nosotros en Tick (suavizada hacia el yaw de la cámara)
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = false;
	MoveComp->bUseControllerDesiredRotation = false;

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

	ApplyCharacterData();
	CameraBoom->TargetArmLength = CameraDistance;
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
}

void AMegaPlayerCharacter::Move(const FInputActionValue& Value)
{
	if (!Controller)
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

void AMegaPlayerCharacter::HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer)
{
	UE_LOG(LogTemp, Log, TEXT("%s ha muerto (causante: %s)"), *GetName(), *GetNameSafe(Killer));
	GetCharacterMovement()->DisableMovement();
}

// ---------------------------------------------------------------------------
// Salto / estado en el aire
// ---------------------------------------------------------------------------

void AMegaPlayerCharacter::OnJumped_Implementation()
{
	Super::OnJumped_Implementation();
	++JumpCount;
}

void AMegaPlayerCharacter::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	JumpCount = 0;
}

void AMegaPlayerCharacter::OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode)
{
	Super::OnMovementModeChanged(PrevMovementMode, PreviousCustomMode);
	bIsInAir = GetCharacterMovement()->IsFalling();
}
