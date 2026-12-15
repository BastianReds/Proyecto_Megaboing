#include "MegaEnemySubsystem.h"
#include "MegaEnemy.h"

#include "Engine/Level.h"
#include "Engine/World.h"
#include "EngineUtils.h"

bool UMegaEnemySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	// Solo en partida (no en el mundo del editor)
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMegaEnemySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UWorld* World = GetWorld())
	{
		ActorSpawnedHandle = World->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateUObject(this, &UMegaEnemySubsystem::HandleActorSpawned));
	}
	LevelAddedHandle = FWorldDelegates::LevelAddedToWorld.AddUObject(this, &UMegaEnemySubsystem::HandleLevelAdded);
}

void UMegaEnemySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(ActorSpawnedHandle);
	}
	FWorldDelegates::LevelAddedToWorld.Remove(LevelAddedHandle);
	Enemies.Reset();

	Super::Deinitialize();
}

void UMegaEnemySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	// Enemigos colocados a mano en el nivel (no pasan por "actor spawned")
	for (TActorIterator<AMegaEnemy> It(&InWorld); It; ++It)
	{
		RegisterEnemy(*It);
	}
}

void UMegaEnemySubsystem::HandleActorSpawned(AActor* Actor)
{
	if (AMegaEnemy* Enemy = Cast<AMegaEnemy>(Actor))
	{
		RegisterEnemy(Enemy);
	}
}

void UMegaEnemySubsystem::HandleLevelAdded(ULevel* Level, UWorld* World)
{
	if (World == GetWorld())
	{
		RegisterLevelEnemies(Level);
	}
}

void UMegaEnemySubsystem::RegisterLevelEnemies(ULevel* Level)
{
	if (!Level)
	{
		return;
	}
	for (AActor* Actor : Level->Actors)
	{
		if (AMegaEnemy* Enemy = Cast<AMegaEnemy>(Actor))
		{
			RegisterEnemy(Enemy);
		}
	}
}

void UMegaEnemySubsystem::RegisterEnemy(AMegaEnemy* Enemy)
{
	if (IsValid(Enemy))
	{
		Enemies.AddUnique(Enemy);
	}
}

AMegaEnemy* UMegaEnemySubsystem::FindNearestEnemy(FVector Origin, float MaxRange)
{
	return FindNearestEnemyMatching(Origin, MaxRange, [](const FVector&) { return true; });
}

AMegaEnemy* UMegaEnemySubsystem::FindNearestEnemyMatching(const FVector& Origin, float MaxRange, TFunctionRef<bool(const FVector&)> Filter)
{
	AMegaEnemy* Best = nullptr;
	double BestDistSq = MaxRange > 0.f ? FMath::Square((double)MaxRange) : TNumericLimits<double>::Max();

	for (int32 i = Enemies.Num() - 1; i >= 0; --i)
	{
		AMegaEnemy* Enemy = Enemies[i].Get();
		if (!IsValid(Enemy))
		{
			// Destruido: se quita de la lista (el orden no importa)
			Enemies.RemoveAtSwap(i, EAllowShrinking::No);
			continue;
		}
		if (Enemy->IsDead())
		{
			continue;
		}

		const FVector ToEnemy = Enemy->GetActorLocation() - Origin;
		const double DistSq = ToEnemy.SizeSquared();
		if (DistSq <= BestDistSq && Filter(ToEnemy))
		{
			BestDistSq = DistSq;
			Best = Enemy;
		}
	}
	return Best;
}

int32 UMegaEnemySubsystem::GetNumLivingEnemies() const
{
	int32 Count = 0;
	for (const TWeakObjectPtr<AMegaEnemy>& Enemy : Enemies)
	{
		if (Enemy.IsValid() && !Enemy->IsDead())
		{
			++Count;
		}
	}
	return Count;
}
