#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MegaEnemySpawner.generated.h"

class AMegaEnemy;
class APlayerController;
class UMegaEnemyPoolSubsystem;
class UMegaWaveData;
struct FMegaWaveEnemyEntry;

/**
 * Hace aparecer enemigos en un anillo alrededor del jugador, fuera de la pantalla
 * y sobre suelo válido, según un UMegaWaveData. Colócalo una vez en el nivel.
 * - Usa el pool de enemigos (no crea ni destruye actores en mitad de la partida).
 * - Tick con intervalo y un máximo de apariciones por tick para no provocar picos.
 * - Con el máximo de vivos alcanzado, recicla los enemigos más lejanos en lugar de crear más.
 * Consola: MegaStartWaves [segundos], MegaStopWaves [clear], MegaWaveStatus, stat MegaWaves.
 */
UCLASS()
class PROYECTO_MEGABOING_API AMegaEnemySpawner : public AActor
{
	GENERATED_BODY()

public:
	AMegaEnemySpawner();

	virtual void Tick(float DeltaSeconds) override;

	// Empieza (o reanuda) las oleadas
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void StartWaves();

	// Detiene las apariciones. bReleaseEnemies = además devuelve al pool todos los enemigos en escena
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void StopWaves(bool bReleaseEnemies = false);

	// Cambia el tiempo de partida (útil para probar la dificultad de un minuto concreto)
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void SetWaveTime(float NewTimeSeconds);

	// Segundos de partida transcurridos con las oleadas en marcha
	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	float GetWaveTime() const { return WaveTime; }

	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	bool IsRunning() const { return bRunning; }

	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	UMegaWaveData* GetWaveData() const { return WaveData; }

	// Crea los enemigos ocultos que indica el Data Asset (se llama solo al empezar)
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void PrewarmPool();

	// Texto con el estado actual, para la consola y la depuración en pantalla
	FString GetStatusString();

protected:
	virtual void BeginPlay() override;

	// Para reaccionar en Blueprint a cada aparición (efecto, sonido...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Oleadas", meta = (DisplayName = "On Enemy Spawned"))
	void ReceiveEnemySpawned(AMegaEnemy* Enemy, bool bRecycled);

	// ---------- Oleadas ----------

	// Tipos de enemigo y curvas de dificultad
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Oleadas")
	TObjectPtr<UMegaWaveData> WaveData;

	// Empieza solo al comenzar la partida. Si no, hay que llamar a StartWaves (o usar MegaStartWaves)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Oleadas")
	bool bStartOnBeginPlay = true;

	// Cada cuánto se procesan las apariciones (s). 0 = cada frame
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Oleadas", meta = (ClampMin = "0.0", Units = "s"))
	float SpawnTickInterval = 0.05f;

	// Presupuesto: enemigos que pueden aparecer como máximo en un mismo tick
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Oleadas", meta = (ClampMin = "1"))
	int32 MaxSpawnsPerFrame = 4;

	// ---------- Dónde aparecen ----------

	// Distancia mínima al jugador (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición", meta = (ClampMin = "0.0", Units = "cm"))
	float SpawnRingMinRadius = 1800.f;

	// Distancia máxima al jugador (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición", meta = (ClampMin = "0.0", Units = "cm"))
	float SpawnRingMaxRadius = 2600.f;

	// Descarta los puntos que se ven en pantalla
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición")
	bool bRequireOffscreen = true;

	// Margen fuera de los bordes de la pantalla (fracción del tamaño: 0.1 = 10 %)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición", meta = (ClampMin = "0.0", EditCondition = "bRequireOffscreen"))
	float OffscreenMargin = 0.05f;

	// Puntos al azar que se prueban por enemigo antes de dejarlo para el siguiente tick
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición", meta = (ClampMin = "1"))
	int32 MaxPlacementAttempts = 6;

	// Canal con el que se busca el suelo (de arriba abajo)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición")
	TEnumAsByte<ECollisionChannel> GroundTraceChannel = ECC_Visibility;

	// El rayo de suelo empieza esta altura por encima del jugador (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundTraceUp = 1000.f;

	// Y baja hasta esta distancia por debajo del jugador (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición", meta = (ClampMin = "0.0", Units = "cm"))
	float GroundTraceDown = 3000.f;

	// Pendiente máxima del suelo donde puede aparecer (grados)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición", meta = (ClampMin = "0.0", ClampMax = "89.0", Units = "deg"))
	float MaxGroundSlope = 45.f;

	// Comprueba que la cápsula del enemigo cabe (no aparece dentro de paredes ni del escenario)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Aparición")
	bool bCheckSpawnClearance = true;

	// ---------- Reciclaje ----------

	// Con el máximo de vivos alcanzado, mueve el enemigo más lejano al nuevo punto en vez de no hacer nada
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Reciclaje")
	bool bRecycleFarthestWhenFull = true;

	// Solo se reciclan enemigos a más de esta distancia del jugador (cm), para no hacer desaparecer a los cercanos
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Reciclaje", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bRecycleFarthestWhenFull"))
	float RecycleMinDistance = 2000.f;

private:
	// Jugador y su controlador, guardados (solo se buscan de nuevo si dejan de ser válidos)
	APawn* GetPlayerPawn();

	bool FindSpawnLocation(const FVector& Center, const AMegaEnemy* EnemyDefaults, FVector& OutLocation);
	bool IsLocationOnScreen(const FVector& Location, float HalfHeight) const;

	UMegaEnemyPoolSubsystem* GetPool() const;

	TWeakObjectPtr<APawn> CachedPlayer;
	TWeakObjectPtr<APlayerController> CachedController;

	float WaveTime = 0.f;
	float SpawnAccumulator = 0.f;
	bool bRunning = false;
	bool bPrewarmed = false;

	// Último estado calculado (para depurar)
	int32 LastLiving = 0;
	int32 LastMaxAlive = 0;
	int32 TotalSpawned = 0;
	int32 TotalRecycled = 0;
};
