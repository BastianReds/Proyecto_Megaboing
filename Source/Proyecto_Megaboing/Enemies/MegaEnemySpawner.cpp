#include "MegaEnemySpawner.h"
#include "MegaEnemy.h"
#include "MegaEnemyData.h"
#include "MegaEnemyPoolSubsystem.h"
#include "MegaWaveData.h"
#include "Run/MegaRunSubsystem.h"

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

	// Arte de todos los tipos en segundo plano; al terminar se precalienta el pool y,
	// si bStartOnBeginPlay, empiezan las oleadas
	PreloadEnemyTypes();
	if (bStartOnBeginPlay)
	{
		// La partida (y su reloj) no empieza hasta que las oleadas estén listas para salir
		if (UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this))
		{
			Run->AddStartBlocker(this);
		}
		StartWaves();
	}
}

UMegaEnemyPoolSubsystem* AMegaEnemySpawner::GetPool() const
{
	UWorld* World = GetWorld();
	return World ? World->GetSubsystem<UMegaEnemyPoolSubsystem>() : nullptr;
}

void AMegaEnemySpawner::PreloadEnemyTypes()
{
	UMegaEnemyPoolSubsystem* Pool = GetPool();
	// Ya pedida (o cargada) para esta oleada. Si WaveData cambió, se pide la de la nueva
	if (!Pool || !WaveData || RequestedWaveData == WaveData)
	{
		return;
	}

	RequestedWaveData = WaveData;
	bAssetsLoaded = false;
	if (bRunning)
	{
		// Oleada nueva con las de antes en marcha: se pausan hasta tener su arte y su pool
		// (si no, el Tick ya no vería el cambio y crearía los tipos nuevos con cargas síncronas)
		bRunning = false;
		bStartWhenLoaded = true;
	}
	// Lo pendiente de precalentar era de la oleada anterior: la nueva pone sus propios objetivos al cargar
	PrewarmQueue.Reset();
	UpdateTickEnabled();
	++LoadRequestId;
	TArray<UMegaEnemyData*> Types;
	WaveData->GetEnemyTypes(Types);
	Pool->PreloadEnemyTypes(Types,
		FStreamableDelegate::CreateUObject(this, &AMegaEnemySpawner::HandleEnemyTypesLoaded, LoadRequestId));
}

void AMegaEnemySpawner::HandleEnemyTypesLoaded(int32 RequestId)
{
	// Una carga antigua (de otra WaveData) que termina tarde no cuenta
	if (RequestId != LoadRequestId || bAssetsLoaded)
	{
		return;
	}
	bAssetsLoaded = true;

	PrewarmPool();
	if (bStartWhenLoaded)
	{
		// Si hay precalentamiento pendiente, StartWaves vuelve a esperar a que termine
		bStartWhenLoaded = false;
		StartWaves();
	}
	UpdateTickEnabled();
}

void AMegaEnemySpawner::PrewarmPool()
{
	if (!WaveData || !AreEnemyTypesLoaded())
	{
		// Sin el arte cargado se crearían con cargas síncronas: se hará al terminar la precarga
		return;
	}

	// Suma por tipo (varias entradas pueden usar el mismo Data Asset)
	TMap<UMegaEnemyData*, int32> CountPerType;
	for (const FMegaWaveEnemyEntry& Entry : WaveData->Enemies)
	{
		if (Entry.IsUsable() && Entry.PrewarmCount > 0)
		{
			CountPerType.FindOrAdd(Entry.GetEnemyType()) += Entry.PrewarmCount;
		}
	}
	// Objetivo = enemigos libres en el pool de ese tipo (llamarla dos veces no duplica)
	for (const TPair<UMegaEnemyData*, int32>& Pair : CountPerType)
	{
		int32& Target = PrewarmQueue.FindOrAdd(Pair.Key);
		Target = FMath::Max(Target, Pair.Value);
	}
	UpdateTickEnabled();
}

void AMegaEnemySpawner::ProcessPrewarmQueue()
{
	UMegaEnemyPoolSubsystem* Pool = GetPool();
	if (!Pool)
	{
		PrewarmQueue.Reset();
		return;
	}

	int32 Budget = MaxPrewarmPerFrame;
	for (auto It = PrewarmQueue.CreateIterator(); It && Budget > 0; ++It)
	{
		int32 Created = 0;
		const bool bDone = Pool->PrewarmSome(It->Key, It->Value, Budget, Created);
		Budget -= Created;
		if (bDone)
		{
			It.RemoveCurrent();
		}
	}
}

void AMegaEnemySpawner::UpdateTickEnabled()
{
	SetActorTickEnabled(bRunning || PrewarmQueue.Num() > 0);
}

void AMegaEnemySpawner::StartWaves()
{
	if (!WaveData)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: no se pueden empezar las oleadas sin WaveData."), *GetName());
		return;
	}
	if (!AreEnemyTypesLoaded())
	{
		// Empiezan en cuanto termine la carga asíncrona de esta WaveData (sin cargas síncronas ni tirones).
		// Si ya estaban en marcha con otra oleada, se pausan mientras tanto
		bRunning = false;
		bStartWhenLoaded = true;
		PreloadEnemyTypes();
		return;
	}
	if (!bRunning && PrewarmQueue.Num() > 0)
	{
		// Primero el pool lleno: si no, las primeras oleadas crearían actores en plena partida.
		// El Tick las empieza en cuanto se vacía la cola
		bStartWhenLoaded = true;
		UpdateTickEnabled();
		return;
	}

	bStartWhenLoaded = false;
	bRunning = true;
	UpdateTickEnabled();

	// Arte y pool listos: ya no retiene el inicio de la partida
	if (UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this))
	{
		Run->RemoveStartBlocker(this);
	}
}

void AMegaEnemySpawner::StopWaves(bool bReleaseEnemies)
{
	bRunning = false;
	bStartWhenLoaded = false;
	SpawnAccumulator = 0.f;
	UpdateTickEnabled();

	// Detenidas a mano: que la partida no se quede esperándolas
	if (UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this))
	{
		Run->RemoveStartBlocker(this);
	}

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
	if (UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this))
	{
		Run->SetRunTime(NewTimeSeconds);
	}
}

float AMegaEnemySpawner::GetWaveTime() const
{
	const UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this);
	return Run ? Run->GetElapsedTime() : 0.f;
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

	// WaveData cambiada (p. ej. desde Blueprint) con las oleadas en marcha o esperando para empezar:
	// pausa hasta precargar sus tipos y llenar su pool. Antes que el precalentamiento, para no seguir
	// creando enemigos de la oleada anterior. Si se vacía (nullptr) no se pausa: espera sin generar
	if ((bRunning || bStartWhenLoaded) && WaveData && WaveData != RequestedWaveData)
	{
		bRunning = false;
		bStartWhenLoaded = true;
		PreloadEnemyTypes();
		UpdateTickEnabled();
		return;
	}

	if (PrewarmQueue.Num() > 0)
	{
		ProcessPrewarmQueue();
		if (PrewarmQueue.Num() == 0 && bStartWhenLoaded)
		{
			// Pool listo: empiezan las oleadas que esperaban (si el arte no estuviera cargado,
			// StartWaves pide la precarga y vuelve a esperar)
			StartWaves();
		}
		if (!bRunning)
		{
			UpdateTickEnabled();
		}
	}

	UMegaEnemyPoolSubsystem* Pool = GetPool();
	APawn* Player = GetPlayerPawn();
	const UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this);
	if (!bRunning || !WaveData || !Pool || !Player || !Run)
	{
		return;
	}
	// Fuera de Jugando (preparando, pausa, fin) o en la fase del jefe con oleadas detenidas:
	// no aparece nada ni se acumula lo pendiente
	if (!Run->ShouldSpawnWaves())
	{
		SpawnAccumulator = 0.f;
		return;
	}

	// El único reloj del juego
	const float WaveTime = Run->GetElapsedTime();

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

		UMegaEnemyData* Type = Entry->GetEnemyType();
		if (!Pool->CanSpawnType(Type))
		{
			// Tipo mal configurado (ya avisado una vez en el log): se pierde esta aparición sin crear nada
			--Budget;
			SpawnAccumulator -= 1.f;
			continue;
		}

		// Con el máximo alcanzado: reciclar el más lejano o esperar
		AMegaEnemy* ToRecycle = nullptr;
		if (LastLiving >= LastMaxAlive)
		{
			if (bRecycleFarthestWhenFull)
			{
				// Mejor uno lejano del mismo tipo: vuelve a su pool y sale de nuevo el mismo actor
				ToRecycle = Pool->FindFarthestLivingEnemy(PlayerLocation, RecycleMinDistance, Type);
				// Si no, uno lejano de cualquier tipo, pero solo si hay uno libre del tipo elegido en su pool:
				// si no, se crearía un actor en el acto (tirón). En ese caso se pide uno más al
				// precalentamiento (con su presupuesto por tick) y se espera; así ningún tipo se queda sin salir
				if (!ToRecycle)
				{
					if (Pool->GetNumFree(Type) > 0)
					{
						ToRecycle = Pool->FindFarthestLivingEnemy(PlayerLocation, RecycleMinDistance);
					}
					else if (!PrewarmQueue.Contains(Type))
					{
						PrewarmQueue.Add(Type, Pool->GetNumOwned(Type) + 1);
					}
				}
			}
			if (!ToRecycle)
			{
				// Lleno y nadie lejos: no se acumula más mientras tanto
				SpawnAccumulator = FMath::Min(SpawnAccumulator, 1.f);
				break;
			}
		}

		FVector SpawnLocation;
		if (!FindSpawnLocation(PlayerLocation, Type, SpawnLocation))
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
		AMegaEnemy* Enemy = Pool->AcquireEnemy(Type, SpawnLocation, FacePlayer,
			HealthMultiplier, DamageMultiplier);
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

bool AMegaEnemySpawner::FindSpawnLocation(const FVector& Center, const UMegaEnemyData* EnemyType, FVector& OutLocation)
{
	UWorld* World = GetWorld();
	if (!World || !EnemyType)
	{
		return false;
	}

	// Tamaño de la cápsula del tipo (la que tendrá el actor)
	float Radius = 40.f;
	float HalfHeight = 90.f;
	EnemyType->GetEffectiveCapsuleSize(Radius, HalfHeight);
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

	const TCHAR* State = bRunning ? TEXT("EN MARCHA")
		: !bStartWhenLoaded ? TEXT("PARADAS")
		: AreEnemyTypesLoaded() ? TEXT("PRECALENTANDO POOL") : TEXT("CARGANDO ARTE");
	const float WaveTime = GetWaveTime();
	const UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this);
	FString Text = FString::Printf(TEXT("Oleadas %s | t=%.1fs"), State, WaveTime);
	if (Run)
	{
		Text += FString::Printf(TEXT(" | partida: %s%s"), *UEnum::GetDisplayValueAsText(Run->GetState()).ToString(),
			Run->IsBossPhase() ? TEXT(" (jefe)") : TEXT(""));
	}
	if (PrewarmQueue.Num() > 0)
	{
		Text += TEXT(" | precalentando pool");
	}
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
