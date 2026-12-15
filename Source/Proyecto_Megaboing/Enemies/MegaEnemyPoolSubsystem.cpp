#include "MegaEnemyPoolSubsystem.h"
#include "MegaEnemy.h"

#include "Engine/World.h"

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

void UMegaEnemyPoolSubsystem::Deinitialize()
{
	Pools.Reset();
	ActiveEnemies.Reset();
	NumPooled = 0;
	NumSpawned = 0;
	UpdateStats();

	Super::Deinitialize();
}

AMegaEnemy* UMegaEnemyPoolSubsystem::SpawnPooledEnemy(UClass* EnemyClass)
{
	UWorld* World = GetWorld();
	if (!World || !EnemyClass || EnemyClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMegaEnemy* Enemy = World->SpawnActor<AMegaEnemy>(EnemyClass, PoolStorageLocation, FRotator::ZeroRotator, SpawnParams);
	if (Enemy)
	{
		Enemy->MarkAsPooled();
		Enemy->DeactivateToPool();
		++NumSpawned;
#if WITH_EDITOR
		// Agrupados en una carpeta del Outliner para que no ensucien la lista de actores
		Enemy->SetFolderPath(TEXT("Pool/Enemies"));
#endif
	}
	return Enemy;
}

AMegaEnemy* UMegaEnemyPoolSubsystem::AcquireEnemy(TSubclassOf<AMegaEnemy> EnemyClass, const FVector& Location,
	const FRotator& Rotation, UMegaEnemyData* NewEnemyData, float HealthMultiplier, float DamageMultiplier)
{
	if (!EnemyClass)
	{
		return nullptr;
	}

	AMegaEnemy* Enemy = nullptr;
	if (FMegaEnemyPoolList* List = Pools.Find(EnemyClass.Get()))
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
		Enemy = SpawnPooledEnemy(EnemyClass.Get());
	}
	if (!Enemy)
	{
		return nullptr;
	}

	// Sin Data Asset propio de la oleada: el del Blueprint de esa clase
	UMegaEnemyData* DataToUse = NewEnemyData;
	if (!DataToUse)
	{
		DataToUse = EnemyClass->GetDefaultObject<AMegaEnemy>()->GetEnemyData();
	}

	Enemy->ActivateFromPool(Location, Rotation, DataToUse, HealthMultiplier, DamageMultiplier);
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

	Enemy->DeactivateToPool();
	ActiveEnemies.RemoveSwap(Enemy, EAllowShrinking::No);

	// También vale para un enemigo colocado a mano: desde ahora lo gestiona el pool
	Enemy->MarkAsPooled();
	FMegaEnemyPoolList& List = Pools.FindOrAdd(Enemy->GetClass());
	List.Free.Add(Enemy);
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

void UMegaEnemyPoolSubsystem::Prewarm(TSubclassOf<AMegaEnemy> EnemyClass, int32 Count)
{
	if (!EnemyClass || Count <= 0)
	{
		return;
	}

	FMegaEnemyPoolList& List = Pools.FindOrAdd(EnemyClass.Get());
	while (List.Free.Num() < Count)
	{
		AMegaEnemy* Enemy = SpawnPooledEnemy(EnemyClass.Get());
		if (!Enemy)
		{
			break;
		}
		List.Free.Add(Enemy);
		++NumPooled;
	}
	UpdateStats();
}

AMegaEnemy* UMegaEnemyPoolSubsystem::FindFarthestLivingEnemy(const FVector& Origin, float MinDistance)
{
	RemoveInvalidActive();

	AMegaEnemy* Best = nullptr;
	double BestDistSq = FMath::Square((double)FMath::Max(0.f, MinDistance));
	for (AMegaEnemy* Enemy : ActiveEnemies)
	{
		if (Enemy->IsDead())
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
