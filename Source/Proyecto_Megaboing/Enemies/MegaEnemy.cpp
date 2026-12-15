#include "MegaEnemy.h"
#include "MegaEnemyData.h"
#include "MegaEnemyPoolSubsystem.h"
#include "Combat/MegaCollision.h"
#include "Combat/MegaDamageLibrary.h"
#include "Combat/MegaHealthComponent.h"
#include "Progression/MegaXPSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

AMegaEnemy::AMegaEnemy()
{
	PrimaryActorTick.bCanEverTick = true;

	// Perfil "MegaEnemy" (DefaultEngine.ini): choca con el mundo y con otros enemigos,
	// solapa con el jugador (daño por contacto) y no tapa la cámara
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(40.f, 90.f);
	Capsule->SetCollisionProfileName(MegaCollision::EnemyProfile);
	Capsule->SetGenerateOverlapEvents(true);

	// Malla: perfil "MegaEnemyMesh" = CharacterMesh del motor pero ignorando la cámara.
	// Con CharacterMesh la malla bloquea el canal Camera y el brazo de la cámara del jugador
	// se acorta de golpe cada vez que un enemigo pasa por delante.
	GetMesh()->SetCollisionProfileName(MegaCollision::EnemyMeshProfile);

	HealthComponent = CreateDefaultSubobject<UMegaHealthComponent>(TEXT("HealthComponent"));
	// Sin invulnerabilidad tras recibir daño: las armas del jugador podrán golpear seguido
	HealthComponent->InvulnerabilityDuration = 0.f;

	// Gira hacia donde se mueve
	bUseControllerRotationYaw = false;
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->bOrientRotationToMovement = true;
	MoveComp->RotationRate = FRotator(0.f, 540.f, 0.f);

	// Necesita un controlador para que el movimiento se procese; el AIController por defecto basta.
	// También cuando lo cree un spawner, no solo cuando se coloca en el nivel.
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AMegaEnemy::BeginPlay()
{
	Super::BeginPlay();

	HealthComponent->OnDeath.AddDynamic(this, &AMegaEnemy::HandleDeath);
	DefaultCapsuleCollision = GetCapsuleComponent()->GetCollisionEnabled();
	ApplyEnemyData();
	IgnoreCameraCollision();
}

void AMegaEnemy::IgnoreCameraCollision()
{
	// Garantía: ninguna pieza del enemigo debe bloquear la cámara del jugador,
	// aunque en el Blueprint se cambie el perfil de la malla o se añadan componentes con colisión
	TInlineComponentArray<UPrimitiveComponent*> Primitives(this);
	for (UPrimitiveComponent* Primitive : Primitives)
	{
		Primitive->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	}
}

void AMegaEnemy::ApplyEnemyData()
{
	if (!EnemyData)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no tiene EnemyData asignado; se usan los valores por defecto."), *GetName());
		HealthComponent->InitializeHealth(HealthComponent->GetMaxHealth());
		return;
	}

	GetCharacterMovement()->MaxWalkSpeed = EnemyData->MoveSpeed;
	HealthComponent->InitializeHealth(EnemyData->MaxHealth * HealthMultiplier);
}

bool AMegaEnemy::IsDead() const
{
	return bInPool || HealthComponent->IsDead();
}

void AMegaEnemy::ActivateFromPool(const FVector& Location, const FRotator& Rotation, UMegaEnemyData* NewEnemyData,
	float InHealthMultiplier, float InDamageMultiplier)
{
	GetWorldTimerManager().ClearTimer(ReturnToPoolTimer);

	if (NewEnemyData)
	{
		EnemyData = NewEnemyData;
	}
	HealthMultiplier = FMath::Max(0.01f, InHealthMultiplier);
	DamageMultiplier = FMath::Max(0.f, InDamageMultiplier);

	// Teletransporte sin barrido (la colisión sigue apagada en este momento)
	SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::ResetPhysics);

	GetCapsuleComponent()->SetCollisionEnabled(DefaultCapsuleCollision);
	SetActorEnableCollision(true);
	SetActorHiddenInGame(false);

	SetActorTickEnabled(true);
	for (const TWeakObjectPtr<UActorComponent>& Component : PausedTickComponents)
	{
		if (Component.IsValid())
		{
			Component->SetComponentTickEnabled(true);
		}
	}
	PausedTickComponents.Reset();

	// Sin controlador el movimiento no se procesa
	if (!GetController())
	{
		SpawnDefaultController();
	}
	if (AController* MyController = GetController())
	{
		MyController->SetActorTickEnabled(true);
	}

	// Estado y velocidad desde cero
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->SetDefaultMovementMode();
	MoveComp->StopMovementImmediately();

	// Vida (con multiplicador) y velocidad máxima del Data Asset
	ApplyEnemyData();
	bInPool = false;

	ReceiveEnemyActivated();
}

void AMegaEnemy::DeactivateToPool()
{
	GetWorldTimerManager().ClearTimer(ReturnToPoolTimer);
	bInPool = true;

	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	MoveComp->StopMovementImmediately();
	MoveComp->DisableMovement();

	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);

	// Sin tick: ni el actor ni sus componentes (movimiento, animación...) ni su controlador
	SetActorTickEnabled(false);
	TInlineComponentArray<UActorComponent*> Components(this);
	for (UActorComponent* Component : Components)
	{
		if (Component->IsComponentTickEnabled())
		{
			Component->SetComponentTickEnabled(false);
			PausedTickComponents.AddUnique(Component);
		}
	}
	if (AController* MyController = GetController())
	{
		MyController->SetActorTickEnabled(false);
	}
}

void AMegaEnemy::ReturnToPool()
{
	UMegaEnemyPoolSubsystem* Pool = GetWorld() ? GetWorld()->GetSubsystem<UMegaEnemyPoolSubsystem>() : nullptr;
	if (Pool)
	{
		Pool->ReleaseEnemy(this);
	}
	else
	{
		Destroy();
	}
}

void AMegaEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsDead())
	{
		return;
	}

	if (!TargetPawn.IsValid())
	{
		TargetPawn = UGameplayStatics::GetPlayerPawn(this, 0);
		if (!TargetPawn.IsValid())
		{
			return;
		}
	}

	// Persecución directa: avanza en línea recta hacia el jugador (no necesita NavMesh)
	FVector ToTarget = TargetPawn->GetActorLocation() - GetActorLocation();
	ToTarget.Z = 0.f;
	if (ToTarget.SizeSquared() > FMath::Square(ChaseStopDistance))
	{
		AddMovementInput(ToTarget.GetSafeNormal());
	}
}

float AMegaEnemy::ReceiveMegaDamage_Implementation(float Amount, AActor* DamageCauser)
{
	if (bInPool)
	{
		return 0.f;
	}
	return HealthComponent->ApplyDamage(Amount, DamageCauser);
}

float AMegaEnemy::GetContactDamage_Implementation() const
{
	if (IsDead() || !EnemyData)
	{
		return 0.f;
	}
	return EnemyData->ContactDamage * DamageMultiplier;
}

void AMegaEnemy::HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer)
{
	// Deja de moverse y de chocar (ya no hace daño ni bloquea a otros enemigos)
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	if (!bPooled)
	{
		// Los del pool conservan su controlador para reutilizarlo
		DetachFromControllerPendingDestroy();
	}

	// Gema de XP a sus pies
	if (EnemyData && EnemyData->XPValue > 0.f)
	{
		if (UMegaXPSubsystem* XPSubsystem = GetWorld()->GetSubsystem<UMegaXPSubsystem>())
		{
			const FVector Feet = GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			XPSubsystem->DropXP(Feet, EnemyData->XPValue);
		}
	}

	ReceiveEnemyDied(Killer);

	if (bPooled)
	{
		// Al pool tras el retraso (o en el siguiente frame: ahora estamos dentro del evento de daño)
		if (DeathDestroyDelay > 0.f)
		{
			GetWorldTimerManager().SetTimer(ReturnToPoolTimer, this, &AMegaEnemy::ReturnToPool, DeathDestroyDelay, false);
		}
		else
		{
			ReturnToPoolTimer = GetWorldTimerManager().SetTimerForNextTick(this, &AMegaEnemy::ReturnToPool);
		}
	}
	else if (DeathDestroyDelay > 0.f)
	{
		SetLifeSpan(DeathDestroyDelay);
	}
	else
	{
		Destroy();
	}
}

// ---------------------------------------------------------------------------
// Comando de consola de prueba: MegaDamageEnemies <cantidad>
// ---------------------------------------------------------------------------

#if !UE_BUILD_SHIPPING
static void MegaDamageEnemiesCommand(const TArray<FString>& Args, UWorld* World)
{
	if (!World || Args.Num() < 1 || !Args[0].IsNumeric())
	{
		UE_LOG(LogTemp, Warning, TEXT("Uso: MegaDamageEnemies <cantidad>"));
		return;
	}

	const float Amount = FCString::Atof(*Args[0]);
	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);

	int32 Damaged = 0;
	int32 Killed = 0;
	for (TActorIterator<AMegaEnemy> It(World); It; ++It)
	{
		AMegaEnemy* Enemy = *It;
		if (Enemy->IsDead())
		{
			continue;
		}
		// Misma vía de daño que usarán las armas del jugador
		if (UMegaDamageLibrary::ApplyDamage(Enemy, Amount, Player) > 0.f)
		{
			++Damaged;
			Killed += Enemy->IsDead() ? 1 : 0;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("MegaDamageEnemies: %.1f de daño a %d enemigos, %d muertos"), Amount, Damaged, Killed);
}

static FAutoConsoleCommandWithWorldAndArgs GMegaDamageEnemiesCommand(
	TEXT("MegaDamageEnemies"),
	TEXT("Daña a todos los enemigos vivos. Uso: MegaDamageEnemies <cantidad>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaDamageEnemiesCommand));
#endif
