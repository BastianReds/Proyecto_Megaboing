#include "MegaEnemySpawner.h"
#include "MegaEnemy.h"
#include "MegaEnemyPoolSubsystem.h"
#include "MegaWaveData.h"

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

DECLARE_CYCLE_STAT(TEXT("Spawner de oleadas (tick)"), STAT_MegaSpawnerTick, STATGROUP_MegaWaves);

static TAutoConsoleVariable<int32> CVarMegaDebugWaves(
	TEXT("Mega.DebugWaves"),
	0,
	TEXT("1 = muestra en pantalla el estado de las oleadas (tiempo, vivos, pool...)."),
	ECVF_Cheat);

AMegaEnemySpawner::AMegaEnemySpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	// Solo hace tick con las oleadas en marcha
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickInterval = SpawnTickInterval;
}

void AMegaEnemySpawner::BeginPlay()
{
	Super::BeginPlay();

	SetActorTickInterval(SpawnTickInterval);

	if (!WaveData)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no tiene WaveData asignado; no aparecerán enemigos."), *GetName());
		return;
	}

	PrewarmPool();
	if (bStartOnBeginPlay)
	{
		StartWaves();
	}
}

UMegaEnemyPoolSubsystem* AMegaEnemySpawner::GetPool() const
{
	UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UMegaEnemyPoolSubsystem>() : nullptr;
}

void AMegaEnemySpawner::PrewarmPool()
{
	UMegaEnemyPoolSubsystem* Pool = GetPool();
	if (!Pool || !WaveData)
	{
		return;
	}

	// Suma por clase (varias entradas pueden usar el mismo Blueprint con distinto Data Asset)
	TMap<UClass*, int32> CountPerClass;
	for (const FMegaWaveEnemyEntry& Entry : WaveData->Enemies)
	{
		if (Entry.EnemyClass && Entry.PrewarmCount > 0)
		{
			CountPerClass.FindOrAdd(Entry.EnemyClass.Get()) += Entry.PrewarmCount;
		}
	}
	for (const TPair<UClass*, int32>& Pair : CountPerClass)
	{
		Pool->Prewarm(Pair.Key, Pair.Value);
	}
	bPrewarmed = true;
}

void AMegaEnemySpawner::StartWaves()
{
	if (!WaveData)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no se pueden empezar las oleadas sin WaveData."), *GetName());
		return;
	}
	if (!bPrewarmed)
	{
		PrewarmPool();
	}

	bRunning = true;
	SetActorTickEnabled(true);
}

void AMegaEnemySpawner::StopWaves(bool bReleaseEnemies)
{
	bRunning = false;
	SpawnAccumulator = 0.f;
	SetActorTickEnabled(false);

	if (bReleaseEnemies)
	{
		if (UMegaEnemyPoolSubsystem* Pool = GetPool())
		{
			Pool->ReleaseAllEnemies();
		}
	}
}

void AMegaEnemySpawner::SetWaveTime(float NewTimeSeconds)
{
	WaveTime = FMath::Max(0.f, NewTimeSeconds);
}

APawn* AMegaEnemySpawner::GetPlayerPawn()
{
	if (!CachedPlayer.IsValid())
	{
		CachedPlayer = UGameplayStatics::GetPlayerPawn(this, 0);
	}
	if (!CachedController.IsValid())
	{
		CachedController = UGameplayStatics::GetPlayerController(this, 0);
	}
	return CachedPlayer.Get();
}

void AMegaEnemySpawner::Tick(float DeltaSeconds)
{
	SCOPE_CYCLE_COUNTER(STAT_MegaSpawnerTick);
	Super::Tick(DeltaSeconds);

	UMegaEnemyPoolSubsystem* Pool = GetPool();
	APawn* Player = GetPlayerPawn();
	if (!bRunning || !WaveData || !Pool || !Player)
	{
		return;
	}

	WaveTime += DeltaSeconds;

	// Lo pendiente se acumula, con tope para que tras un parón no salga una avalancha
	const float SpawnRate = WaveData->GetSpawnRate(WaveTime);
	const float MaxBacklog = (float)(MaxSpawnsPerFrame * 3);
	SpawnAccumulator = FMath::Min(SpawnAccumulator + SpawnRate * DeltaSeconds, MaxBacklog);

	LastMaxAlive = WaveData->GetMaxAlive(WaveTime);
	LastLiving = Pool->GetNumLiving();

	const float HealthMultiplier = WaveData->GetHealthMultiplier(WaveTime);
	const float DamageMultiplier = WaveData->GetDamageMultiplier(WaveTime);
	const FVector PlayerLocation = Player->GetActorLocation();

	int32 Budget = MaxSpawnsPerFrame;
	while (SpawnAccumulator >= 1.f && Budget > 0)
	{
		const FMegaWaveEnemyEntry* Entry = WaveData->PickEnemy(WaveTime);
		if (!Entry)
		{
			SpawnAccumulator = 0.f;
			break;
		}

		// Con el máximo alcanzado: reciclar el más lejano o esperar
		AMegaEnemy* ToRecycle = nullptr;
		if (LastLiving >= LastMaxAlive)
		{
			if (bRecycleFarthestWhenFull)
			{
				ToRecycle = Pool->FindFarthestLivingEnemy(PlayerLocation, RecycleMinDistance);
			}
			if (!ToRecycle)
			{
				// Lleno y nadie lejos: no se acumula más mientras tanto
				SpawnAccumulator = FMath::Min(SpawnAccumulator, 1.f);
				break;
			}
		}

		const AMegaEnemy* EnemyDefaults = Entry->EnemyClass->GetDefaultObject<AMegaEnemy>();
		FVector SpawnLocation;
		if (!FindSpawnLocation(PlayerLocation, EnemyDefaults, SpawnLocation))
		{
			// Ningún punto válido ahora: se reintenta en el siguiente tick
			break;
		}

		--Budget;
		SpawnAccumulator -= 1.f;

		if (ToRecycle)
		{
			Pool->ReleaseEnemy(ToRecycle);
			--LastLiving;
			++TotalRecycled;
		}

		const FRotator FacePlayer = FRotator(0.f, (PlayerLocation - SpawnLocation).Rotation().Yaw, 0.f);
		AMegaEnemy* Enemy = Pool->AcquireEnemy(Entry->EnemyClass, SpawnLocation, FacePlayer,
			Entry->EnemyDataOverride, HealthMultiplier, DamageMultiplier);
		if (Enemy)
		{
			++LastLiving;
			++TotalSpawned;
			ReceiveEnemySpawned(Enemy, ToRecycle != nullptr);
		}
	}

	if (CVarMegaDebugWaves.GetValueOnGameThread() > 0 && GEngine)
	{
		GEngine->AddOnScreenDebugMessage((uint64)GetUniqueID(), 0.5f, FColor::Cyan, GetStatusString());
	}
}

bool AMegaEnemySpawner::FindSpawnLocation(const FVector& Center, const AMegaEnemy* EnemyDefaults, FVector& OutLocation)
{
	UWorld* World = GetWorld();
	if (!World || !EnemyDefaults)
	{
		return false;
	}

	const UCapsuleComponent* Capsule = EnemyDefaults->GetCapsuleComponent();
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.f;
	const float Radius = Capsule ? Capsule->GetScaledCapsuleRadius() : 40.f;
	const float MinFloorNormalZ = FMath::Cos(FMath::DegreesToRadians(MaxGroundSlope));
	const float MinRadius = FMath::Min(SpawnRingMinRadius, SpawnRingMaxRadius);
	const float MaxRadius = FMath::Max(SpawnRingMinRadius, SpawnRingMaxRadius);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(MegaEnemySpawn), false, this);
	Params.AddIgnoredActor(CachedPlayer.Get());

	for (int32 Attempt = 0; Attempt < MaxPlacementAttempts; ++Attempt)
	{
		const float Angle = FMath::FRandRange(0.f, 2.f * PI);
		const float Distance = FMath::FRandRange(MinRadius, MaxRadius);
		const FVector Point = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.f) * Distance;

		// Suelo: rayo de arriba abajo
		FHitResult Hit;
		const FVector Start(Point.X, Point.Y, Center.Z + GroundTraceUp);
		const FVector End(Point.X, Point.Y, Center.Z - GroundTraceDown);
		if (!World->LineTraceSingleByChannel(Hit, Start, End, GroundTraceChannel, Params))
		{
			continue;
		}
		if (Hit.ImpactNormal.Z < MinFloorNormalZ)
		{
			continue;
		}

		const FVector Candidate = Hit.ImpactPoint + FVector(0.f, 0.f, HalfHeight + 2.f);

		if (bRequireOffscreen && IsLocationOnScreen(Candidate, HalfHeight))
		{
			continue;
		}

		// Que quepa la cápsula (paredes, rocas...). Los enemigos no bloquean el canal Pawn
		if (bCheckSpawnClearance && World->OverlapBlockingTestByChannel(Candidate, FQuat::Identity, ECC_Pawn,
			FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
		{
			continue;
		}

		OutLocation = Candidate;
		return true;
	}
	return false;
}

bool AMegaEnemySpawner::IsLocationOnScreen(const FVector& Location, float HalfHeight) const
{
	const APlayerController* PC = CachedController.Get();
	if (!PC)
	{
		return false;
	}

	int32 SizeX = 0;
	int32 SizeY = 0;
	PC->GetViewportSize(SizeX, SizeY);
	if (SizeX <= 0 || SizeY <= 0)
	{
		return false;
	}

	const float MarginX = SizeX * OffscreenMargin;
	const float MarginY = SizeY * OffscreenMargin;

	// Pies y cabeza: si cualquiera de los dos se ve, cuenta como visible
	const FVector Points[] = { Location - FVector(0.f, 0.f, HalfHeight), Location + FVector(0.f, 0.f, HalfHeight) };
	for (const FVector& Point : Points)
	{
		FVector2D Screen;
		// Devuelve false si el punto está detrás de la cámara
		if (PC->ProjectWorldLocationToScreen(Point, Screen, true)
			&& Screen.X >= -MarginX && Screen.X <= SizeX + MarginX
			&& Screen.Y >= -MarginY && Screen.Y <= SizeY + MarginY)
		{
			return true;
		}
	}
	return false;
}

FString AMegaEnemySpawner::GetStatusString()
{
	UMegaEnemyPoolSubsystem* Pool = GetPool();
	const int32 Living = Pool ? Pool->GetNumLiving() : 0;
	const int32 Active = Pool ? Pool->GetNumActive() : 0;
	const int32 Pooled = Pool ? Pool->GetNumPooled() : 0;
	const int32 Created = Pool ? Pool->GetNumSpawned() : 0;

	FString Text = FString::Printf(TEXT("Oleadas %s | t=%.1fs"), bRunning ? TEXT("EN MARCHA") : TEXT("PARADAS"), WaveTime);
	if (WaveData)
	{
		Text += FString::Printf(TEXT(" | %.2f enemigos/s | max vivos %d | vida x%.2f | daño x%.2f"),
			WaveData->GetSpawnRate(WaveTime), WaveData->GetMaxAlive(WaveTime),
			WaveData->GetHealthMultiplier(WaveTime), WaveData->GetDamageMultiplier(WaveTime));
	}
	Text += FString::Printf(TEXT("\nVivos %d | muriendo %d | en pool %d | creados %d | aparecidos %d | reciclados %d"),
		Living, Active - Living, Pooled, Created, TotalSpawned, TotalRecycled);
	return Text;
}

// ---------------------------------------------------------------------------
// Comandos de consola: MegaStartWaves [segundos], MegaStopWaves [clear], MegaWaveStatus
// ---------------------------------------------------------------------------

static int32 ForEachSpawner(UWorld* World, TFunctionRef<void(AMegaEnemySpawner*)> Func)
{
	int32 Count = 0;
	if (World)
	{
		for (TActorIterator<AMegaEnemySpawner> It(World); It; ++It)
		{
			Func(*It);
			++Count;
		}
	}
	if (Count == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("No hay ningún AMegaEnemySpawner en el nivel."));
	}
	return Count;
}

static void MegaStartWavesCommand(const TArray<FString>& Args, UWorld* World)
{
	const bool bHasTime = Args.Num() > 0 && Args[0].IsNumeric();
	const float StartTime = bHasTime ? FCString::Atof(*Args[0]) : 0.f;

	ForEachSpawner(World, [&](AMegaEnemySpawner* Spawner)
	{
		if (bHasTime)
		{
			Spawner->SetWaveTime(StartTime);
		}
		Spawner->StartWaves();
		UE_LOG(LogTemp, Log, TEXT("MegaStartWaves: %s"), *Spawner->GetStatusString());
	});
}

static void MegaStopWavesCommand(const TArray<FString>& Args, UWorld* World)
{
	const bool bClear = Args.Num() > 0 && Args[0].Equals(TEXT("clear"), ESearchCase::IgnoreCase);

	ForEachSpawner(World, [&](AMegaEnemySpawner* Spawner)
	{
		Spawner->StopWaves(bClear);
		UE_LOG(LogTemp, Log, TEXT("MegaStopWaves%s: %s"), bClear ? TEXT(" clear") : TEXT(""), *Spawner->GetStatusString());
	});
}

static void MegaWaveStatusCommand(const TArray<FString>& Args, UWorld* World)
{
	ForEachSpawner(World, [](AMegaEnemySpawner* Spawner)
	{
		UE_LOG(LogTemp, Log, TEXT("%s: %s"), *Spawner->GetName(), *Spawner->GetStatusString());
	});
}

static FAutoConsoleCommandWithWorldAndArgs GMegaStartWavesCommand(
	TEXT("MegaStartWaves"),
	TEXT("Empieza o reanuda las oleadas. Uso: MegaStartWaves [segundos de partida desde los que empezar]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaStartWavesCommand));

static FAutoConsoleCommandWithWorldAndArgs GMegaStopWavesCommand(
	TEXT("MegaStopWaves"),
	TEXT("Detiene las oleadas. Uso: MegaStopWaves [clear] (clear = devuelve al pool todos los enemigos)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaStopWavesCommand));

static FAutoConsoleCommandWithWorldAndArgs GMegaWaveStatusCommand(
	TEXT("MegaWaveStatus"),
	TEXT("Escribe en el log el estado de las oleadas: tiempo, vivos, en pool, creados..."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaWaveStatusCommand));
