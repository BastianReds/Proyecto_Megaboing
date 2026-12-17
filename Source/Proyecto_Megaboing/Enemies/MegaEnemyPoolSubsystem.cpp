#include "MegaEnemyPoolSubsystem.h"
#include "MegaEnemy.h"
#include "MegaEnemyData.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/CapsuleComponent.h"
#include "Engine/AssetManager.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/StrongObjectPtr.h"
#include "UObject/UObjectIterator.h"

DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Enemigos vivos"), STAT_MegaEnemiesLiving, STATGROUP_MegaWaves);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Enemigos en escena (vivos + muriendo)"), STAT_MegaEnemiesActive, STATGROUP_MegaWaves);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Enemigos en pool"), STAT_MegaEnemiesPooled, STATGROUP_MegaWaves);
DECLARE_DWORD_ACCUMULATOR_STAT(TEXT("Enemigos creados"), STAT_MegaEnemiesSpawned, STATGROUP_MegaWaves);

// Los guardados se dejan lejos y ocultos
static const FVector PoolStorageLocation(0.f, 0.f, -100000.f);

bool UMegaEnemyPoolSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMegaEnemyPoolSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	for (TObjectIterator<UMegaEnemyData> It; It; ++It)
	{
		It->ResetRuntimeWarnings();
	}
}

void UMegaEnemyPoolSubsystem::Deinitialize()
{
	Pools.Reset();
	ActiveEnemies.Reset();
	FailedTypes.Reset();
	for (const TSharedPtr<FStreamableHandle>& Handle : LoadHandles)
	{
		if (Handle.IsValid())
		{
			Handle->CancelHandle();
		}
	}
	LoadHandles.Reset();
	NumPooled = 0;
	NumSpawned = 0;
	UpdateStats();

	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// Carga asíncrona
// ---------------------------------------------------------------------------

bool UMegaEnemyPoolSubsystem::PreloadEnemyTypes(const TArray<UMegaEnemyData*>& Types, FStreamableDelegate OnLoaded)
{
	TArray<FSoftObjectPath> ToLoad;
	for (const UMegaEnemyData* Type : Types)
	{
		if (!Type)
		{
			continue;
		}
		TArray<FSoftObjectPath> Paths;
		Type->GetSoftAssetPaths(Paths);
		for (const FSoftObjectPath& Path : Paths)
		{
			// Lo que ya está en memoria igualmente se pide: el handle lo mantiene cargado
			ToLoad.AddUnique(Path);
		}
	}

	if (ToLoad.Num() == 0)
	{
		OnLoaded.ExecuteIfBound();
		return true;
	}

	// Al terminar, lo que no se pudo cargar (asset borrado o movido) se marca como roto en su tipo:
	// así no se reintenta con cargas síncronas en cada aparición
	TArray<TWeakObjectPtr<const UMegaEnemyData>> WeakTypes;
	for (const UMegaEnemyData* Type : Types)
	{
		if (Type)
		{
			WeakTypes.Add(Type);
		}
	}
	FStreamableDelegate OnDone = FStreamableDelegate::CreateLambda([WeakTypes, OnLoaded]()
	{
		for (const TWeakObjectPtr<const UMegaEnemyData>& WeakType : WeakTypes)
		{
			if (const UMegaEnemyData* Type = WeakType.Get())
			{
				TArray<FSoftObjectPath> Paths;
				Type->GetSoftAssetPaths(Paths);
				for (const FSoftObjectPath& Path : Paths)
				{
					if (!Path.ResolveObject())
					{
						Type->MarkMissingAsset(Path);
					}
				}
			}
		}
		OnLoaded.ExecuteIfBound();
	});

	TSharedPtr<FStreamableHandle> Handle = UAssetManager::GetStreamableManager().RequestAsyncLoad(
		ToLoad, OnDone, FStreamableManager::AsyncLoadHighPriority);
	if (!Handle.IsValid())
	{
		// No se pudo pedir la carga (rutas inválidas): se sigue igualmente; el enemigo usará lo del Blueprint
		OnDone.ExecuteIfBound();
		return true;
	}

	LoadHandles.Add(Handle);
	return Handle->HasLoadCompleted();
}

bool UMegaEnemyPoolSubsystem::IsTypeReady(const UMegaEnemyData* Type) const
{
	return Type && Type->AreAssetsLoaded();
}

// ---------------------------------------------------------------------------
// Pool
// ---------------------------------------------------------------------------

AMegaEnemy* UMegaEnemyPoolSubsystem::SpawnPooledEnemy(UMegaEnemyData* Type)
{
	UWorld* World = GetWorld();
	if (!World || !Type)
	{
		return nullptr;
	}

	// Ya falló antes por su configuración: no se reintenta (cada intento crea y destruye un actor entero)
	if (FailedTypes.Contains(Type))
	{
		return nullptr;
	}

	UClass* EnemyClass = Type->GetEnemyClassToSpawn();
	if (!EnemyClass || EnemyClass->HasAnyClassFlags(CLASS_Abstract))
	{
		UE_LOG(LogTemp, Error, TEXT("%s: EnemyClass no se puede crear (¿abstracta?). Este tipo no aparecerá en esta partida."), *Type->GetName());
		FailedTypes.Add(Type);
		return nullptr;
	}

	// Spawn diferido: el tipo se fija antes de BeginPlay, que es donde se asigna el arte (una sola vez)
	const FTransform SpawnTransform(FRotator::ZeroRotator, PoolStorageLocation);
	AMegaEnemy* Enemy = World->SpawnActorDeferred<AMegaEnemy>(EnemyClass, SpawnTransform, nullptr, nullptr,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Enemy)
	{
		return nullptr;
	}

	Enemy->SetEnemyDataBeforeSpawn(Type);
	Enemy->MarkAsPooled();
	Enemy->FinishSpawning(SpawnTransform);

	// Su BeginPlay (o algo durante la creación) lo destruyó: no se entrega como enemigo vivo
	if (!IsValid(Enemy))
	{
		return nullptr;
	}

	// Si su BeginPlay le aplicó el arte de otro tipo (p. ej. llamando a ApplyEnemyData), no puede
	// ir al pool de este: se mezclaría arte distinto en el mismo pool
	if (Enemy->GetVisualsType() != Type)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: el BeginPlay de '%s' le aplicó el arte de '%s'; no se puede usar en el pool de este tipo. Este tipo no aparecerá en esta partida."),
			*Type->GetName(), *EnemyClass->GetName(), *GetNameSafe(Enemy->GetVisualsType()));
		FailedTypes.Add(Type);
		Enemy->Destroy();
		return nullptr;
	}

	Enemy->DeactivateToPool();
	++NumSpawned;
#if WITH_EDITOR
	// Agrupados por tipo en el Outliner para que no ensucien la lista de actores
	Enemy->SetFolderPath(*FString::Printf(TEXT("Pool/Enemies/%s"), *Type->GetName()));
#endif
	return Enemy;
}

AMegaEnemy* UMegaEnemyPoolSubsystem::AcquireEnemy(UMegaEnemyData* Type, const FVector& Location,
	const FRotator& Rotation, float HealthMultiplier, float DamageMultiplier)
{
	if (!Type)
	{
		return nullptr;
	}

	AMegaEnemy* Enemy = nullptr;
	if (FMegaEnemyPoolList* List = Pools.Find(Type))
	{
		while (!Enemy && List->Free.Num() > 0)
		{
			AMegaEnemy* Candidate = List->Free.Pop(EAllowShrinking::No);
			--NumPooled;
			if (IsValid(Candidate))
			{
				Enemy = Candidate;
			}
		}
	}

	if (!Enemy)
	{
		Enemy = SpawnPooledEnemy(Type);
	}
	if (!Enemy)
	{
		return nullptr;
	}

	Enemy->ActivateFromPool(Location, Rotation, HealthMultiplier, DamageMultiplier);
	ActiveEnemies.Add(Enemy);
	UpdateStats();
	return Enemy;
}

void UMegaEnemyPoolSubsystem::ReleaseEnemy(AMegaEnemy* Enemy)
{
	if (!IsValid(Enemy) || Enemy->IsInPool())
	{
		return;
	}

	ActiveEnemies.RemoveSwap(Enemy, EAllowShrinking::No);

	// Vuelve al pool del tipo cuyo arte lleva (no EnemyData, que un Blueprint puede haber cambiado).
	// Sin arte aplicado, o de otra clase que la que crea su tipo (p. ej. uno colocado a mano con otro
	// Blueprint): no se puede reutilizar sin mezclar arte distinto en el mismo pool.
	// Sin cargar nada: si la clase del actor es la de su tipo, ya está en memoria (es la del propio actor)
	UMegaEnemyData* Type = Enemy->GetVisualsType();
	if (!Type || Enemy->GetClass() != Type->GetLoadedEnemyClass())
	{
		Enemy->Destroy();
		UpdateStats();
		return;
	}

	Enemy->DeactivateToPool();
	// También vale para un enemigo colocado a mano de la clase de su tipo: desde ahora lo gestiona el pool
	Enemy->MarkAsPooled();
	Pools.FindOrAdd(Type).Free.Add(Enemy);
	++NumPooled;
	UpdateStats();
}

void UMegaEnemyPoolSubsystem::ReleaseAllEnemies()
{
	// Copia: ReleaseEnemy modifica ActiveEnemies
	TArray<TObjectPtr<AMegaEnemy>> ToRelease = ActiveEnemies;
	for (AMegaEnemy* Enemy : ToRelease)
	{
		ReleaseEnemy(Enemy);
	}
	RemoveInvalidActive();
	UpdateStats();
}

void UMegaEnemyPoolSubsystem::Prewarm(UMegaEnemyData* Type, int32 Count)
{
	int32 Created = 0;
	PrewarmSome(Type, Count, MAX_int32, Created);
}

bool UMegaEnemyPoolSubsystem::PrewarmSome(UMegaEnemyData* Type, int32 Count, int32 MaxToCreate, int32& OutCreated)
{
	OutCreated = 0;
	if (!Type || Count <= 0)
	{
		return true;
	}

	// Cuentan los libres y los que ya están en escena: si las oleadas sacan enemigos del pool
	// mientras se precalienta, no se vuelven a reponer (no se crean actores de más)
	RemoveInvalidActive();
	int32 Owned = CountActiveOfType(Type);
	FMegaEnemyPoolList& List = Pools.FindOrAdd(Type);
	Owned += List.Free.Num();

	while (Owned < Count && OutCreated < MaxToCreate)
	{
		AMegaEnemy* Enemy = SpawnPooledEnemy(Type);
		if (!Enemy)
		{
			// No se puede crear: se da por terminado para no reintentar cada tick
			UpdateStats();
			return true;
		}
		List.Free.Add(Enemy);
		++NumPooled;
		++OutCreated;
		++Owned;
	}
	UpdateStats();
	return Owned >= Count;
}

int32 UMegaEnemyPoolSubsystem::CountActiveOfType(const UMegaEnemyData* Type) const
{
	int32 Count = 0;
	for (const AMegaEnemy* Enemy : ActiveEnemies)
	{
		Count += (IsValid(Enemy) && Enemy->GetVisualsType() == Type) ? 1 : 0;
	}
	return Count;
}

AMegaEnemy* UMegaEnemyPoolSubsystem::FindFarthestLivingEnemy(const FVector& Origin, float MinDistance, const UMegaEnemyData* OnlyType)
{
	RemoveInvalidActive();

	AMegaEnemy* Best = nullptr;
	double BestDistSq = FMath::Square((double)FMath::Max(0.f, MinDistance));
	for (AMegaEnemy* Enemy : ActiveEnemies)
	{
		if (Enemy->IsDead() || (OnlyType && Enemy->GetVisualsType() != OnlyType))
		{
			continue;
		}
		const double DistSq = FVector::DistSquared(Enemy->GetActorLocation(), Origin);
		if (DistSq > BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Enemy;
		}
	}
	return Best;
}

int32 UMegaEnemyPoolSubsystem::GetNumFree(const UMegaEnemyData* Type) const
{
	int32 Count = 0;
	if (const FMegaEnemyPoolList* List = Pools.Find(const_cast<UMegaEnemyData*>(Type)))
	{
		for (const AMegaEnemy* Enemy : List->Free)
		{
			Count += IsValid(Enemy) ? 1 : 0;
		}
	}
	return Count;
}

int32 UMegaEnemyPoolSubsystem::GetNumOwned(const UMegaEnemyData* Type)
{
	RemoveInvalidActive();
	return CountActiveOfType(Type) + GetNumFree(Type);
}

int32 UMegaEnemyPoolSubsystem::GetNumLiving()
{
	RemoveInvalidActive();

	int32 Count = 0;
	for (const AMegaEnemy* Enemy : ActiveEnemies)
	{
		Count += Enemy->IsDead() ? 0 : 1;
	}
	// Las muertes no pasan por el pool hasta acabar su animación: se actualiza aquí
	SET_DWORD_STAT(STAT_MegaEnemiesLiving, Count);
	return Count;
}

void UMegaEnemyPoolSubsystem::RemoveInvalidActive()
{
	// Por si algo destruyó un enemigo del pool por otra vía
	for (int32 i = ActiveEnemies.Num() - 1; i >= 0; --i)
	{
		if (!IsValid(ActiveEnemies[i]))
		{
			ActiveEnemies.RemoveAtSwap(i, EAllowShrinking::No);
		}
	}
}

void UMegaEnemyPoolSubsystem::UpdateStats()
{
#if STATS
	int32 Living = 0;
	for (const AMegaEnemy* Enemy : ActiveEnemies)
	{
		Living += (IsValid(Enemy) && !Enemy->IsDead()) ? 1 : 0;
	}
	SET_DWORD_STAT(STAT_MegaEnemiesLiving, Living);
	SET_DWORD_STAT(STAT_MegaEnemiesActive, ActiveEnemies.Num());
	SET_DWORD_STAT(STAT_MegaEnemiesPooled, NumPooled);
	SET_DWORD_STAT(STAT_MegaEnemiesSpawned, NumSpawned);
#endif
}

// ---------------------------------------------------------------------------
// Comando de consola de prueba: MegaSpawnEnemy <NombreDelTipo> [cantidad]
// ---------------------------------------------------------------------------

#if !UE_BUILD_SHIPPING
static void SpawnEnemiesNearPlayer(UWorld* World, UMegaEnemyData* Type, int32 Count)
{
	UMegaEnemyPoolSubsystem* Pool = World ? World->GetSubsystem<UMegaEnemyPoolSubsystem>() : nullptr;
	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!Pool || !Player || !Type)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaSpawnEnemy: no hay jugador o pool (¿estás en Play?)."));
		return;
	}

	float Radius = 40.f;
	float HalfHeight = 90.f;
	Type->GetEffectiveCapsuleSize(Radius, HalfHeight);
	const FVector PlayerLocation = Player->GetActorLocation();
	const float BaseYaw = Player->GetActorRotation().Yaw;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MegaSpawnEnemyCommand), false, Player);

	int32 Spawned = 0;
	for (int32 i = 0; i < Count; ++i)
	{
		// Delante del jugador, repartidos en abanico (para verlos aparecer)
		const float Yaw = BaseYaw + FMath::FRandRange(-60.f, 60.f);
		const float Distance = FMath::FRandRange(600.f, 1000.f);
		const FVector Flat = PlayerLocation + FRotator(0.f, Yaw, 0.f).Vector() * Distance;

		FVector Location(Flat.X, Flat.Y, PlayerLocation.Z);
		FHitResult Hit;
		if (World->LineTraceSingleByChannel(Hit, Location + FVector(0.f, 0.f, 1000.f), Location - FVector(0.f, 0.f, 3000.f),
			ECC_Visibility, Params))
		{
			Location = Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 2.f);
		}

		const FRotator FacePlayer(0.f, (PlayerLocation - Location).Rotation().Yaw, 0.f);
		Spawned += Pool->AcquireEnemy(Type, Location, FacePlayer, 1.f, 1.f) ? 1 : 0;
	}
	UE_LOG(LogTemp, Log, TEXT("MegaSpawnEnemy: %d x %s"), Spawned, *Type->GetName());
}

static void MegaSpawnEnemyCommand(const TArray<FString>& Args, UWorld* World)
{
	// Todos los Data Assets de tipos de enemigo del proyecto
	TArray<FAssetData> EnemyAssets;
	IAssetRegistry::GetChecked().GetAssetsByClass(UMegaEnemyData::StaticClass()->GetClassPathName(), EnemyAssets, true);

	auto ListTypes = [&EnemyAssets]()
	{
		FString Names;
		for (const FAssetData& Asset : EnemyAssets)
		{
			Names += FString::Printf(TEXT(" %s"), *Asset.AssetName.ToString());
		}
		UE_LOG(LogTemp, Warning, TEXT("Tipos de enemigo disponibles:%s"), Names.IsEmpty() ? TEXT(" (ninguno)") : *Names);
	};

	if (Args.Num() < 1)
	{
		UE_LOG(LogTemp, Warning, TEXT("Uso: MegaSpawnEnemy <NombreDelTipo> [cantidad]"));
		ListTypes();
		return;
	}

	UMegaEnemyPoolSubsystem* Pool = World ? World->GetSubsystem<UMegaEnemyPoolSubsystem>() : nullptr;
	if (!Pool)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaSpawnEnemy: no hay pool de enemigos (¿estás en Play?)."));
		return;
	}

	const FAssetData* Found = EnemyAssets.FindByPredicate([&Args](const FAssetData& Asset)
	{
		return Asset.AssetName.ToString().Equals(Args[0], ESearchCase::IgnoreCase);
	});
	UMegaEnemyData* Type = Found ? Cast<UMegaEnemyData>(Found->GetAsset()) : nullptr;
	if (!Type)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaSpawnEnemy: no existe el tipo '%s'."), *Args[0]);
		ListTypes();
		return;
	}

	const int32 Count = (Args.Num() > 1 && Args[1].IsNumeric()) ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 500) : 1;

	// Primero el arte (asíncrono); aparecen cuando esté cargado
	TWeakObjectPtr<UWorld> WeakWorld(World);
	TStrongObjectPtr<UMegaEnemyData> KeepType(Type);
	Pool->PreloadEnemyTypes({ Type }, FStreamableDelegate::CreateLambda([WeakWorld, KeepType, Count]()
	{
		if (WeakWorld.IsValid())
		{
			SpawnEnemiesNearPlayer(WeakWorld.Get(), KeepType.Get(), Count);
		}
	}));
}

static FAutoConsoleCommandWithWorldAndArgs GMegaSpawnEnemyCommand(
	TEXT("MegaSpawnEnemy"),
	TEXT("Hace aparecer enemigos de un tipo delante del jugador. Uso: MegaSpawnEnemy <NombreDelTipo> [cantidad] (sin argumentos lista los tipos)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaSpawnEnemyCommand));
#endif
