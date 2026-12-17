#include "MegaEnemy.h"
#include "MegaEnemyData.h"
#include "MegaEnemyPoolSubsystem.h"
#include "Combat/MegaCollision.h"
#include "Combat/MegaDamageLibrary.h"
#include "Combat/MegaHealthComponent.h"
#include "Progression/MegaXPSubsystem.h"

#include "Animation/AnimBlueprintGeneratedClass.h"
#include "Animation/AnimInstance.h"
#include "Animation/Skeleton.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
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
	// El arte (malla, Anim BP, cápsula) se aplica antes del BeginPlay del Blueprint (que corre dentro
	// de Super::BeginPlay): así lo que guarde allí (AnimInstance, eventos de montaje...) ya es el definitivo.
	// Los del pool, además, se quedan con el arte del tipo con el que los creó el pool aunque ese
	// BeginPlay cambie EnemyData: así no se cuelan en el pool de un tipo con el arte de otro.
	// Por lo mismo, lo que haya puesto el construction script no cuenta en los del pool
	if (bPooled && PoolType)
	{
		EnemyData = PoolType;
	}
	ApplyEnemyVisuals();

	Super::BeginPlay();

	HealthComponent->OnDeath.AddDynamic(this, &AMegaEnemy::HandleDeath);
	DefaultCapsuleCollision = GetCapsuleComponent()->GetCollisionEnabled();
	if (!bPooled && EnemyData && EnemyData != VisualsType)
	{
		// Colocado a mano y el BeginPlay del Blueprint cambió EnemyData: se respeta su elección
		// (lo que ese BeginPlay guardó del arte anterior queda obsoleto: mejor asignar EnemyData en el nivel)
		ApplyEnemyVisuals();
	}
	ApplyEnemyStats();
	IgnoreCameraCollision();

	// Los del pool lanzan "On Enemy Spawned" al salir del pool, no al crearse ocultos
	if (!bPooled)
	{
		ReceiveEnemyActivated();
	}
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
	ApplyEnemyVisuals();
	ApplyEnemyStats();
}

void AMegaEnemy::ApplyEnemyStats()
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

// Referencia blanda ya cargada; si no lo está (enemigo colocado a mano, tipo sin precargar), se carga ahora
template <typename T>
static T* GetOrLoadEnemyAsset(const TSoftObjectPtr<T>& Soft, const UMegaEnemyData* Data)
{
	if (Soft.IsNull())
	{
		return nullptr;
	}
	T* Asset = Soft.Get();
	if (!Asset && !(Data && Data->IsMissingAsset(Soft.ToSoftObjectPath())))
	{
		UE_LOG(LogTemp, Log, TEXT("%s: '%s' no estaba precargado; se carga ahora."), *GetNameSafe(Data), *Soft.ToString());
		Asset = Soft.LoadSynchronous();
		if (!Asset && Data)
		{
			Data->MarkMissingAsset(Soft.ToSoftObjectPath());
		}
	}
	return Asset;
}

void AMegaEnemy::ApplyEnemyVisuals()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!EnemyData || !MeshComp)
	{
		return;
	}

	UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float OldScaledHalfHeight = Capsule->GetScaledCapsuleHalfHeight();

	// Ya tenía el arte de otro tipo: se vuelve antes al del Blueprint, para que lo que este tipo
	// no define ("vacío = lo del Blueprint") no se quede con lo del tipo anterior
	if (VisualsType)
	{
		ResetVisualsToClassDefaults();
	}

	// Cápsula: solo si el Data Asset la define; si no, la del Blueprint
	const float OldHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();
	if (EnemyData->bOverrideCapsule)
	{
		float Radius = 0.f;
		float HalfHeight = 0.f;
		EnemyData->GetOverrideCapsuleSize(Radius, HalfHeight);
		Capsule->SetCapsuleSize(Radius, HalfHeight, true);
	}
	const float NewHalfHeight = Capsule->GetUnscaledCapsuleHalfHeight();

	// La cápsula crece o encoge desde su centro: se mueve el actor para que la base siga donde estaba
	// (un enemigo colocado a mano sobre el suelo no queda enterrado ni flotando). En los del pool
	// no importa: al salir se teletransportan a un punto calculado con este mismo tamaño
	const float HeightDelta = Capsule->GetScaledCapsuleHalfHeight() - OldScaledHalfHeight;
	if (!FMath::IsNearlyZero(HeightDelta))
	{
		AddActorWorldOffset(GetActorUpVector() * HeightDelta, false, nullptr, ETeleportType::TeleportPhysics);
	}

	// Malla (sin valor = la del Blueprint). Al cambiarla se quitan los materiales que el
	// Blueprint había puesto para la malla anterior, para que no se cuelen en las ranuras nuevas
	USkeletalMesh* NewMesh = GetOrLoadEnemyAsset(EnemyData->SkeletalMesh, EnemyData);
	// Si es la misma malla del Blueprint se conservan sus materiales
	if (NewMesh && NewMesh != MeshComp->GetSkeletalMeshAsset())
	{
		MeshComp->EmptyOverrideMaterials();
		MeshComp->SetSkeletalMeshAsset(NewMesh);
	}

	// Anim BP (sin valor = el del Blueprint)
	if (!EnemyData->AnimClass.IsNull())
	{
		const FSoftObjectPath AnimPath = EnemyData->AnimClass.ToSoftObjectPath();
		UClass* AnimClass = EnemyData->AnimClass.Get();
		if (!AnimClass && !EnemyData->IsMissingAsset(AnimPath))
		{
			UE_LOG(LogTemp, Log, TEXT("%s: Anim BP no precargado; se carga ahora."), *EnemyData->GetName());
			AnimClass = EnemyData->AnimClass.LoadSynchronous();
			if (!AnimClass)
			{
				// Roto (borrado o movido): no se reintenta en cada enemigo; se queda el del Blueprint
				EnemyData->MarkMissingAsset(AnimPath);
			}
		}
		if (AnimClass)
		{
			MeshComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
			MeshComp->SetAnimInstanceClass(AnimClass);
		}
	}

	// Aviso (una vez por tipo) si el Anim BP es de otro esqueleto que la malla: el enemigo saldría en pose T
	const UAnimBlueprintGeneratedClass* AnimBPClass = Cast<UAnimBlueprintGeneratedClass>(MeshComp->GetAnimClass());
	const USkeletalMesh* FinalMesh = MeshComp->GetSkeletalMeshAsset();
	if (AnimBPClass && FinalMesh && AnimBPClass->TargetSkeleton && FinalMesh->GetSkeleton()
		&& AnimBPClass->TargetSkeleton != FinalMesh->GetSkeleton() && !EnemyData->bWarnedSkeletonMismatch)
	{
		EnemyData->bWarnedSkeletonMismatch = true;
		UE_LOG(LogTemp, Warning, TEXT("%s: el Anim BP '%s' es del esqueleto '%s' pero la malla '%s' usa '%s'. Asigna AnimClass en el Data Asset."),
			*EnemyData->GetName(), *AnimBPClass->GetName(), *AnimBPClass->TargetSkeleton->GetName(),
			*FinalMesh->GetName(), *FinalMesh->GetSkeleton()->GetName());
	}

	// Materiales por ranura: se asignan los assets tal cual (sin instancias dinámicas)
	for (int32 Slot = 0; Slot < EnemyData->Materials.Num(); ++Slot)
	{
		if (UMaterialInterface* Material = GetOrLoadEnemyAsset(EnemyData->Materials[Slot], EnemyData))
		{
			MeshComp->SetMaterial(Slot, Material);
		}
	}

	// Posición, giro y escala de la malla
	FVector MeshLocation = MeshComp->GetRelativeLocation();
	FRotator MeshRotation = MeshComp->GetRelativeRotation();
	if (EnemyData->bOverrideMeshTransform)
	{
		// Respecto a la base de la cápsula
		MeshLocation = FVector(0.f, 0.f, -NewHalfHeight) + EnemyData->MeshOffset;
		MeshRotation = EnemyData->MeshRotation;
		MeshComp->SetRelativeScale3D(EnemyData->VisualScale);
	}
	else
	{
		// La del Blueprint, movida lo que haya cambiado la cápsula para que los pies sigan en el suelo
		MeshLocation.Z += OldHalfHeight - NewHalfHeight;
	}
	MeshComp->SetRelativeLocationAndRotation(MeshLocation, MeshRotation);
	// ACharacter guarda el offset inicial de la malla (suavizado de red, agacharse): se actualiza
	CacheInitialMeshOffset(MeshLocation, MeshRotation);

	ResetPrimitiveData();
	VisualsType = EnemyData;
}

void AMegaEnemy::ResetVisualsToClassDefaults()
{
	const AMegaEnemy* Defaults = GetClass()->GetDefaultObject<AMegaEnemy>();
	const USkeletalMeshComponent* DefaultMesh = Defaults ? Defaults->GetMesh() : nullptr;
	const UCapsuleComponent* DefaultCapsule = Defaults ? Defaults->GetCapsuleComponent() : nullptr;
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!DefaultMesh || !DefaultCapsule || !MeshComp)
	{
		return;
	}

	GetCapsuleComponent()->SetCapsuleSize(DefaultCapsule->GetUnscaledCapsuleRadius(),
		DefaultCapsule->GetUnscaledCapsuleHalfHeight(), true);

	if (MeshComp->GetSkeletalMeshAsset() != DefaultMesh->GetSkeletalMeshAsset())
	{
		MeshComp->SetSkeletalMeshAsset(DefaultMesh->GetSkeletalMeshAsset());
	}
	MeshComp->EmptyOverrideMaterials();
	for (int32 Slot = 0; Slot < DefaultMesh->OverrideMaterials.Num(); ++Slot)
	{
		if (UMaterialInterface* Material = DefaultMesh->OverrideMaterials[Slot])
		{
			MeshComp->SetMaterial(Slot, Material);
		}
	}

	MeshComp->SetAnimationMode(DefaultMesh->GetAnimationMode());
	if (DefaultMesh->GetAnimationMode() == EAnimationMode::AnimationBlueprint
		&& MeshComp->GetAnimClass() != DefaultMesh->AnimClass)
	{
		MeshComp->SetAnimInstanceClass(DefaultMesh->AnimClass);
	}

	MeshComp->SetRelativeLocationAndRotation(DefaultMesh->GetRelativeLocation(), DefaultMesh->GetRelativeRotation());
	MeshComp->SetRelativeScale3D(DefaultMesh->GetRelativeScale3D());
}

void AMegaEnemy::ResetPrimitiveData()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp)
	{
		return;
	}

	GetWorldTimerManager().ClearTimer(HitFlashTimer);
	if (HitFlashPrimitiveDataIndex >= 0)
	{
		MeshComp->SetCustomPrimitiveDataFloat(HitFlashPrimitiveDataIndex, 0.f);
	}

	if (TintPrimitiveDataIndex >= 0)
	{
		FLinearColor Tint = EnemyData ? EnemyData->TintColor : FLinearColor::White;
		const float Variation = EnemyData ? EnemyData->TintBrightnessVariation : 0.f;
		if (Variation > 0.f)
		{
			const float Brightness = 1.f + FMath::FRandRange(-Variation, Variation);
			Tint = FLinearColor(Tint.R * Brightness, Tint.G * Brightness, Tint.B * Brightness, Tint.A);
		}
		MeshComp->SetCustomPrimitiveDataVector4(TintPrimitiveDataIndex, FVector4(Tint.R, Tint.G, Tint.B, Tint.A));
	}
}

void AMegaEnemy::StartHitFlash()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp || HitFlashPrimitiveDataIndex < 0 || HitFlashDuration <= 0.f)
	{
		return;
	}
	MeshComp->SetCustomPrimitiveDataFloat(HitFlashPrimitiveDataIndex, 1.f);
	GetWorldTimerManager().SetTimer(HitFlashTimer, this, &AMegaEnemy::EndHitFlash, HitFlashDuration, false);
}

void AMegaEnemy::EndHitFlash()
{
	if (USkeletalMeshComponent* MeshComp = GetMesh(); MeshComp && HitFlashPrimitiveDataIndex >= 0)
	{
		MeshComp->SetCustomPrimitiveDataFloat(HitFlashPrimitiveDataIndex, 0.f);
	}
}

bool AMegaEnemy::IsDead() const
{
	return bInPool || HealthComponent->IsDead();
}

void AMegaEnemy::ActivateFromPool(const FVector& Location, const FRotator& Rotation, float InHealthMultiplier, float InDamageMultiplier)
{
	GetWorldTimerManager().ClearTimer(ReturnToPoolTimer);
	FallingTime = 0.f;

	// Sale del pool de su arte: si un Blueprint le cambió EnemyData, vuelve al tipo que se ve
	if (VisualsType)
	{
		EnemyData = VisualsType;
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

	// Vida (con multiplicador) y velocidad máxima del Data Asset. El arte no se toca:
	// se asignó al crear el actor y el pool es por tipo
	ApplyEnemyStats();
	ResetPrimitiveData();
	bInPool = false;

	ReceiveEnemyActivated();
}

void AMegaEnemy::DeactivateToPool()
{
	GetWorldTimerManager().ClearTimer(ReturnToPoolTimer);
	GetWorldTimerManager().ClearTimer(HitFlashTimer);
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

void AMegaEnemy::HandleFellOut()
{
	FallingTime = 0.f;
	UE_LOG(LogTemp, Verbose, TEXT("%s: se salió del escenario; se retira."), *GetName());
	if (bPooled)
	{
		ReturnToPool();
	}
	else
	{
		Destroy();
	}
}

void AMegaEnemy::FellOutOfWorld(const UDamageType& DmgType)
{
	// Los guardados en el pool están lejos y quietos a propósito: no se tocan
	if (bInPool)
	{
		return;
	}
	HandleFellOut();
}

void AMegaEnemy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (IsDead())
	{
		return;
	}

	// Caída sin fin (se salió del escenario): se retira para que no cuente como vivo para siempre
	if (MaxFallTime > 0.f && GetCharacterMovement()->IsFalling())
	{
		FallingTime += DeltaSeconds;
		if (FallingTime >= MaxFallTime)
		{
			HandleFellOut();
			return;
		}
	}
	else
	{
		FallingTime = 0.f;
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
	const float Applied = HealthComponent->ApplyDamage(Amount, DamageCauser);
	if (Applied > 0.f)
	{
		StartHitFlash();
	}
	return Applied;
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
