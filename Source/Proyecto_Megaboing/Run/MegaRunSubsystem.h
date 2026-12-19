#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MegaRunTypes.h"
#include "MegaRunSubsystem.generated.h"

class APlayerController;
class UMegaHealthComponent;
class UMegaRunData;
class UMegaRunWidget;

// Cambio de estado (Preparando, Jugando, Pausado, Victoria, Derrota)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMegaOnRunStateChanged, EMegaRunState, NewState, EMegaRunState, OldState);

// Una vez por segundo de partida (no por frame). RemainingSeconds = -1 si no hay tiempo límite
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMegaOnRunClockTick, int32, ElapsedSeconds, int32, RemainingSeconds);

// Fin de la partida, en el momento en que ocurre (la pantalla de fin llega después, con su retraso)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMegaOnRunEnded, bool, bVictory, float, FinalTime);

// Llegó el momento del jefe final (BossSpawnTime del Data Asset): aquí se crea el jefe
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMegaOnBossPhaseStarted);

/**
 * Control de la partida y ÚNICO reloj del juego: el spawner y las curvas de dificultad leen
 * GetElapsedTime(). El reloj solo avanza en Jugando: se para en pausa (pantalla de mejoras...)
 * y al terminar.
 * - Empieza sola cuando nada la retiene (el spawner la retiene mientras precarga y llena el pool).
 * - Derrota al morir el jugador (sin pausar: deja sitio a la secuencia de muerte) o al agotarse
 *   el tiempo, según el Data Asset. Victoria con NotifyBossDefeated().
 * - Crea los widgets del HUD y de la pantalla de fin (Project Settings > Mega > Partida).
 * Consola: MegaSetRunTime <segundos>, MegaWin, MegaLose.
 */
UCLASS()
class PROYECTO_MEGABOING_API UMegaRunSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UMegaRunSubsystem* Get(const UObject* WorldContextObject);

	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	// Tiene que enterarse de cuándo se quita la pausa
	virtual bool IsTickableWhenPaused() const override { return true; }

	// ---------- Control ----------

	// Empieza (o reinicia) la partida con el reloj a 0. RunData = nullptr: la actual o la de Project Settings
	UFUNCTION(BlueprintCallable, Category = "Mega|Partida")
	void StartRun(UMegaRunData* InRunData = nullptr);

	// Termina la partida (no hace nada si ya terminó)
	UFUNCTION(BlueprintCallable, Category = "Mega|Partida")
	void EndRun(bool bVictory);

	// Llamar al derrotar al jefe final: victoria
	UFUNCTION(BlueprintCallable, Category = "Mega|Partida")
	void NotifyBossDefeated();

	// Cambia el reloj (para probar un minuto concreto). Por debajo de BossSpawnTime se sale de la fase del jefe
	UFUNCTION(BlueprintCallable, Category = "Mega|Partida")
	void SetRunTime(float NewTimeSeconds);

	// Vuelve a cargar el nivel actual (botón "Reintentar" de la pantalla de fin)
	UFUNCTION(BlueprintCallable, Category = "Mega|Partida")
	void RestartLevel();

	// Retienen el inicio automático hasta que se quitan (p. ej. el spawner mientras llena el pool)
	void AddStartBlocker(const UObject* Blocker);
	void RemoveStartBlocker(const UObject* Blocker);

	// ---------- Consultas ----------

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	EMegaRunState GetState() const { return State; }

	// Segundos de partida jugados (sin contar pausas)
	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	float GetElapsedTime() const { return ElapsedTime; }

	// Segundos que quedan. -1 si no hay tiempo límite
	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	float GetRemainingTime() const;

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	bool HasTimeLimit() const;

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	bool IsPlaying() const { return State == EMegaRunState::Playing; }

	// Victoria o derrota
	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	bool IsRunOver() const { return State == EMegaRunState::Victory || State == EMegaRunState::Defeat; }

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	bool IsBossPhase() const { return bBossPhase; }

	// Jugando y, si es la fase del jefe, el Data Asset no detiene las oleadas
	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	bool ShouldSpawnWaves() const;

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	UMegaRunData* GetRunData() const { return RunData; }

	// ---------- Eventos ----------

	UPROPERTY(BlueprintAssignable, Category = "Mega|Partida")
	FMegaOnRunStateChanged OnRunStateChanged;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Partida")
	FMegaOnRunClockTick OnRunClockTick;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Partida")
	FMegaOnRunEnded OnRunEnded;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Partida")
	FMegaOnBossPhaseStarted OnBossPhaseStarted;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void SetState(EMegaRunState NewState);
	// Lanza OnRunClockTick si cambió el segundo (o siempre con bForce)
	void BroadcastClock(bool bForce);
	// Jefe y tiempo límite
	void CheckTimeEvents();
	bool HasStartBlockers();

	// Se engancha a la muerte del jugador en cuanto existe su pawn
	void BindPlayerIfNeeded();
	UFUNCTION()
	void HandlePlayerDeath(UMegaHealthComponent* HealthComponent, AActor* Killer);

	APlayerController* GetLocalPlayerController() const;
	void CreateHUDIfNeeded();
	void ShowEndScreen();
	// Quita la pantalla de fin y deshace su pausa y su modo de entrada (al reiniciar con StartRun)
	void HideEndScreen();

	// Devuelve la entrada al juego si la tenía la pantalla de fin
	void ReleaseEndScreenInput();
	// El modo de entrada es del viewport y sobrevive al cambio de nivel: se devuelve antes de salir
	// (reintentar, volver al menú...) o el nivel siguiente empezaría sin teclado ni ratón
	void HandleWorldBeginTearDown(UWorld* InWorld);

	UPROPERTY(Transient)
	TObjectPtr<UMegaRunData> RunData;

	UPROPERTY(Transient)
	TObjectPtr<UMegaRunWidget> HUDWidget;

	UPROPERTY(Transient)
	TObjectPtr<UMegaRunWidget> EndScreenWidget;

	TWeakObjectPtr<UMegaHealthComponent> BoundPlayerHealth;
	TArray<TWeakObjectPtr<const UObject>> StartBlockers;

	EMegaRunState State = EMegaRunState::Preparing;
	float ElapsedTime = 0.f;
	int32 LastBroadcastSecond = -1;
	bool bBossPhase = false;
	bool bAutoStartPending = false;
	bool bHUDCreated = false;

	// Pantalla de fin pendiente: segundos de juego (sin pausa) que faltan para mostrarla
	bool bEndScreenPending = false;
	float EndScreenCountdown = 0.f;
	bool bLastRunWasVictory = false;
	bool bPausedByUs = false;
	bool bInputTakenByUs = false;

	FDelegateHandle WorldTearDownHandle;
};
