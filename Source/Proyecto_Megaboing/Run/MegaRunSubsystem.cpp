#include "MegaRunSubsystem.h"
#include "MegaRunData.h"
#include "MegaRunSettings.h"
#include "MegaRunWidget.h"
#include "Combat/MegaHealthComponent.h"

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

UMegaRunSubsystem* UMegaRunSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	return World ? World->GetSubsystem<UMegaRunSubsystem>() : nullptr;
}

bool UMegaRunSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

TStatId UMegaRunSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMegaRunSubsystem, STATGROUP_Tickables);
}

void UMegaRunSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);

	WorldTearDownHandle = FWorldDelegates::OnWorldBeginTearDown.AddUObject(this, &UMegaRunSubsystem::HandleWorldBeginTearDown);

	// Las reglas por defecto (una sola carga al empezar, no en plena partida)
	const UMegaRunSettings* Settings = UMegaRunSettings::Get();
	RunData = Settings->DefaultRunData.LoadSynchronous();
	if (!RunData)
	{
		UE_LOG(LogTemp, Log, TEXT("Partida sin Run Data (Project Settings > Mega > Partida): sin tiempo límite ni jefe."));
	}

	// Empieza en el primer Tick en que nada la retenga: así a los actores les da tiempo a
	// retenerla en su BeginPlay (que corre después de esto)
	State = EMegaRunState::Preparing;
	bAutoStartPending = true;
}

void UMegaRunSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldBeginTearDown.Remove(WorldTearDownHandle);
	BoundPlayerHealth.Reset();
	StartBlockers.Reset();
	HUDWidget = nullptr;
	EndScreenWidget = nullptr;
	Super::Deinitialize();
}

// ---------------------------------------------------------------------------
// Tick
// ---------------------------------------------------------------------------

void UMegaRunSubsystem::Tick(float DeltaTime)
{
	UWorld* World = GetWorld();
	if (!World || !World->HasBegunPlay())
	{
		return;
	}

	BindPlayerIfNeeded();
	CreateHUDIfNeeded();

	const bool bWorldPaused = World->IsPaused();

	switch (State)
	{
	case EMegaRunState::Preparing:
		if (bAutoStartPending && !bWorldPaused && !HasStartBlockers())
		{
			StartRun(nullptr);
		}
		break;

	case EMegaRunState::Playing:
		if (bWorldPaused)
		{
			SetState(EMegaRunState::Paused);
			break;
		}
		ElapsedTime += DeltaTime;
		BroadcastClock(false);
		CheckTimeEvents();
		break;

	case EMegaRunState::Paused:
		if (!bWorldPaused)
		{
			SetState(EMegaRunState::Playing);
		}
		break;

	case EMegaRunState::Victory:
	case EMegaRunState::Defeat:
		// La cuenta atrás de la pantalla de fin corre en tiempo de juego y se para en pausa:
		// si la pantalla de mejoras estaba abierta, espera a que se cierre
		if (bEndScreenPending && !bWorldPaused)
		{
			EndScreenCountdown -= DeltaTime;
			if (EndScreenCountdown <= 0.f)
			{
				ShowEndScreen();
			}
		}
		break;
	}
}

void UMegaRunSubsystem::SetState(EMegaRunState NewState)
{
	if (State == NewState)
	{
		return;
	}
	const EMegaRunState OldState = State;
	State = NewState;
	OnRunStateChanged.Broadcast(NewState, OldState);
}

void UMegaRunSubsystem::BroadcastClock(bool bForce)
{
	const int32 Second = FMath::FloorToInt32(ElapsedTime);
	if (!bForce && Second == LastBroadcastSecond)
	{
		return;
	}
	LastBroadcastSecond = Second;
	const float Remaining = GetRemainingTime();
	OnRunClockTick.Broadcast(Second, Remaining < 0.f ? -1 : FMath::CeilToInt32(Remaining));
}

void UMegaRunSubsystem::CheckTimeEvents()
{
	if (!RunData || State != EMegaRunState::Playing)
	{
		return;
	}

	if (RunData->HasBoss() && !bBossPhase && ElapsedTime >= RunData->BossSpawnTime)
	{
		bBossPhase = true;
		UE_LOG(LogTemp, Log, TEXT("Partida: fase del jefe a los %.0f s%s."), ElapsedTime,
			RunData->bStopWavesOnBoss ? TEXT(" (se detienen las oleadas)") : TEXT(""));
		OnBossPhaseStarted.Broadcast();
	}

	if (RunData->HasTimeLimit() && ElapsedTime >= RunData->RunDuration)
	{
		ElapsedTime = RunData->RunDuration;
		BroadcastClock(true);
		EndRun(RunData->TimeLimitResult == EMegaRunTimeLimitResult::Victory);
	}
}

// ---------------------------------------------------------------------------
// Control
// ---------------------------------------------------------------------------

void UMegaRunSubsystem::StartRun(UMegaRunData* InRunData)
{
	if (InRunData)
	{
		RunData = InRunData;
	}

	HideEndScreen();
	bAutoStartPending = false;
	bEndScreenPending = false;
	bBossPhase = false;
	ElapsedTime = 0.f;
	LastBroadcastSecond = -1;

	const UWorld* World = GetWorld();
	SetState(World && World->IsPaused() ? EMegaRunState::Paused : EMegaRunState::Playing);
	BroadcastClock(true);
	UE_LOG(LogTemp, Log, TEXT("Partida empezada (%s)."), *GetNameSafe(RunData));
}

void UMegaRunSubsystem::EndRun(bool bVictory)
{
	if (IsRunOver())
	{
		return;
	}

	bAutoStartPending = false;
	bLastRunWasVictory = bVictory;
	SetState(bVictory ? EMegaRunState::Victory : EMegaRunState::Defeat);
	UE_LOG(LogTemp, Log, TEXT("Partida terminada: %s a los %.1f s."), bVictory ? TEXT("victoria") : TEXT("derrota"), ElapsedTime);
	OnRunEnded.Broadcast(bVictory, ElapsedTime);

	const UMegaRunSettings* Settings = UMegaRunSettings::Get();
	bEndScreenPending = true;
	EndScreenCountdown = bVictory ? Settings->VictoryEndScreenDelay : Settings->DefeatEndScreenDelay;
}

void UMegaRunSubsystem::NotifyBossDefeated()
{
	EndRun(true);
}

void UMegaRunSubsystem::SetRunTime(float NewTimeSeconds)
{
	ElapsedTime = FMath::Max(0.f, NewTimeSeconds);
	if (RunData && ElapsedTime < RunData->BossSpawnTime)
	{
		bBossPhase = false;
	}
	BroadcastClock(true);
	// Jefe y tiempo límite: en el acto si se está jugando (si no, al reanudar)
	CheckTimeEvents();
}

void UMegaRunSubsystem::RestartLevel()
{
	const FString LevelName = UGameplayStatics::GetCurrentLevelName(this, true);
	UGameplayStatics::OpenLevel(this, FName(*LevelName));
}

void UMegaRunSubsystem::AddStartBlocker(const UObject* Blocker)
{
	if (Blocker)
	{
		StartBlockers.AddUnique(Blocker);
	}
}

void UMegaRunSubsystem::RemoveStartBlocker(const UObject* Blocker)
{
	StartBlockers.Remove(Blocker);
}

bool UMegaRunSubsystem::HasStartBlockers()
{
	// Los destruidos ya no retienen
	StartBlockers.RemoveAll([](const TWeakObjectPtr<const UObject>& Blocker) { return !Blocker.IsValid(); });
	return StartBlockers.Num() > 0;
}

// ---------------------------------------------------------------------------
// Consultas
// ---------------------------------------------------------------------------

float UMegaRunSubsystem::GetRemainingTime() const
{
	return HasTimeLimit() ? FMath::Max(0.f, RunData->RunDuration - ElapsedTime) : -1.f;
}

bool UMegaRunSubsystem::HasTimeLimit() const
{
	return RunData && RunData->HasTimeLimit();
}

bool UMegaRunSubsystem::ShouldSpawnWaves() const
{
	if (State != EMegaRunState::Playing)
	{
		return false;
	}
	return !(bBossPhase && RunData && RunData->bStopWavesOnBoss);
}

// ---------------------------------------------------------------------------
// Jugador
// ---------------------------------------------------------------------------

void UMegaRunSubsystem::BindPlayerIfNeeded()
{
	if (BoundPlayerHealth.IsValid())
	{
		return;
	}
	const APawn* Pawn = UGameplayStatics::GetPlayerPawn(this, 0);
	UMegaHealthComponent* Health = Pawn ? Pawn->FindComponentByClass<UMegaHealthComponent>() : nullptr;
	if (Health)
	{
		Health->OnDeath.AddUniqueDynamic(this, &UMegaRunSubsystem::HandlePlayerDeath);
		BoundPlayerHealth = Health;
	}
}

void UMegaRunSubsystem::HandlePlayerDeath(UMegaHealthComponent* HealthComponent, AActor* Killer)
{
	// Sin pausa: el juego sigue para la secuencia de muerte; la pantalla llega tras DefeatEndScreenDelay
	EndRun(false);
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------

APlayerController* UMegaRunSubsystem::GetLocalPlayerController() const
{
	UWorld* World = GetWorld();
	return World ? World->GetFirstPlayerController() : nullptr;
}

void UMegaRunSubsystem::CreateHUDIfNeeded()
{
	if (bHUDCreated)
	{
		return;
	}
	const UMegaRunSettings* Settings = UMegaRunSettings::Get();
	if (Settings->HUDWidgetClass.IsNull())
	{
		bHUDCreated = true;
		return;
	}
	APlayerController* PC = GetLocalPlayerController();
	if (!PC || !PC->IsLocalController())
	{
		// Aún no hay jugador: se reintenta en el siguiente Tick
		return;
	}

	bHUDCreated = true;
	if (UClass* WidgetClass = Settings->HUDWidgetClass.LoadSynchronous())
	{
		HUDWidget = CreateWidget<UMegaRunWidget>(PC, WidgetClass);
		if (HUDWidget)
		{
			HUDWidget->AddToViewport(Settings->HUDZOrder);
		}
	}
	else
	{
		UE_LOG(LogTemp, Error, TEXT("No se encuentra el HUD de la partida '%s' (Project Settings > Mega > Partida)."),
			*Settings->HUDWidgetClass.ToString());
	}
}

void UMegaRunSubsystem::ShowEndScreen()
{
	bEndScreenPending = false;
	const UMegaRunSettings* Settings = UMegaRunSettings::Get();
	APlayerController* PC = GetLocalPlayerController();

	// Su propio widget o, si no hay, el del HUD
	UMegaRunWidget* Screen = HUDWidget;
	if (!Settings->EndScreenWidgetClass.IsNull() && PC)
	{
		if (UClass* WidgetClass = Settings->EndScreenWidgetClass.LoadSynchronous())
		{
			EndScreenWidget = CreateWidget<UMegaRunWidget>(PC, WidgetClass);
			if (EndScreenWidget)
			{
				EndScreenWidget->AddToViewport(Settings->EndScreenZOrder);
				Screen = EndScreenWidget;
			}
		}
		else
		{
			UE_LOG(LogTemp, Error, TEXT("No se encuentra la pantalla de fin '%s' (Project Settings > Mega > Partida)."),
				*Settings->EndScreenWidgetClass.ToString());
		}
	}

	if (!Screen)
	{
		UE_LOG(LogTemp, Warning, TEXT("Partida terminada pero no hay widget para la pantalla de fin (Project Settings > Mega > Partida)."));
		return;
	}

	// En la victoria se pausa (si se pide); en la derrota nunca: puede seguir la secuencia de muerte
	if (bLastRunWasVictory && Settings->bPauseOnVictoryScreen && !UGameplayStatics::IsGamePaused(this))
	{
		bPausedByUs = UGameplayStatics::SetGamePaused(this, true);
	}

	if (PC)
	{
		// Sin esto el motor avisa de que no puede darle el foco
		Screen->SetIsFocusable(true);
		FInputModeUIOnly InputMode;
		InputMode.SetWidgetToFocus(Screen->TakeWidget());
		InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		PC->SetInputMode(InputMode);
		PC->SetShowMouseCursor(true);
		bInputTakenByUs = true;
	}

	Screen->ShowEndScreen(bLastRunWasVictory, ElapsedTime);
}

void UMegaRunSubsystem::HideEndScreen()
{
	if (EndScreenWidget)
	{
		EndScreenWidget->RemoveFromParent();
		EndScreenWidget = nullptr;
	}
	if (bPausedByUs)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByUs = false;
	}
	ReleaseEndScreenInput();
}

void UMegaRunSubsystem::ReleaseEndScreenInput()
{
	if (!bInputTakenByUs)
	{
		return;
	}
	bInputTakenByUs = false;
	if (APlayerController* PC = GetLocalPlayerController())
	{
		PC->SetInputMode(FInputModeGameOnly());
		PC->SetShowMouseCursor(false);
	}
}

void UMegaRunSubsystem::HandleWorldBeginTearDown(UWorld* InWorld)
{
	if (InWorld == GetWorld())
	{
		ReleaseEndScreenInput();
	}
}

// ---------------------------------------------------------------------------
// Comandos de consola: MegaSetRunTime <segundos>, MegaWin, MegaLose
// ---------------------------------------------------------------------------

static void MegaSetRunTimeCommand(const TArray<FString>& Args, UWorld* World)
{
	UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(World);
	if (!Run || Args.Num() < 1 || !Args[0].IsNumeric())
	{
		UE_LOG(LogTemp, Warning, TEXT("Uso: MegaSetRunTime <segundos> (en Play)"));
		return;
	}
	Run->SetRunTime(FCString::Atof(*Args[0]));
	UE_LOG(LogTemp, Log, TEXT("MegaSetRunTime: %.1f s"), Run->GetElapsedTime());
}

static void MegaEndRunCommand(UWorld* World, bool bVictory)
{
	UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(World);
	if (!Run)
	{
		UE_LOG(LogTemp, Warning, TEXT("No hay partida (¿estás en Play?)."));
		return;
	}
	if (Run->IsRunOver())
	{
		UE_LOG(LogTemp, Warning, TEXT("La partida ya terminó."));
		return;
	}
	Run->EndRun(bVictory);
}

static FAutoConsoleCommandWithWorldAndArgs GMegaSetRunTimeCommand(
	TEXT("MegaSetRunTime"),
	TEXT("Pone el reloj de la partida en esos segundos (oleadas, dificultad, jefe y tiempo límite lo siguen). Uso: MegaSetRunTime <segundos>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaSetRunTimeCommand));

static FAutoConsoleCommandWithWorld GMegaWinCommand(
	TEXT("MegaWin"),
	TEXT("Termina la partida con victoria."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { MegaEndRunCommand(World, true); }));

static FAutoConsoleCommandWithWorld GMegaLoseCommand(
	TEXT("MegaLose"),
	TEXT("Termina la partida con derrota (el jugador no muere)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { MegaEndRunCommand(World, false); }));
