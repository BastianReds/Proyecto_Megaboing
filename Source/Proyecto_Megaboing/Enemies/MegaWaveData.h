#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MegaWaveData.generated.h"

class AMegaEnemy;
class UCurveFloat;
class UMegaEnemyData;

// Un tipo de enemigo que puede aparecer en las oleadas
USTRUCT(BlueprintType)
struct FMegaWaveEnemyEntry
{
	GENERATED_BODY()

	// Tipo de enemigo (estadísticas, arte, tamaño y clase de actor). Cada tipo tiene su propio pool
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Oleada")
	TObjectPtr<UMegaEnemyData> EnemyData;

	// Peso de aparición: con pesos 3 y 1, el primero sale 3 veces más que el segundo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Oleada", meta = (ClampMin = "0.0"))
	float SpawnWeight = 1.f;

	// Segundos de partida a partir de los que puede aparecer (0 = desde el principio)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Oleada", meta = (ClampMin = "0.0", Units = "s"))
	float StartTime = 0.f;

	// Enemigos de este tipo que se crean ocultos al empezar, para no crear actores en mitad de la partida
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Oleada", meta = (ClampMin = "0"))
	int32 PrewarmCount = 20;

	// Antiguo "EnemyClass" (ahora va en UMegaEnemyData). Solo se lee para migrar assets viejos; no se guarda
	UPROPERTY()
	TSubclassOf<AMegaEnemy> EnemyClass_DEPRECATED;

	// Migración: Data Asset cuyo Blueprint no coincide con el antiguo de esta entrada. Mientras la
	// entrada siga con él no se usa; al asignarle otro Data Asset vuelve a funcionar. No se guarda
	UPROPERTY(Transient)
	TObjectPtr<UMegaEnemyData> ConflictEnemyData;

	// Migración: tipo provisional (solo en memoria) para entradas antiguas sin ningún EnemyData,
	// con el Blueprint antiguo y sus valores por defecto, como se comportaban antes. No se guarda
	UPROPERTY(Transient)
	TObjectPtr<UMegaEnemyData> FallbackEnemyData;

	// Tipo con el que aparece esta entrada (nullptr = no aparece)
	UMegaEnemyData* GetEnemyType() const
	{
		if (EnemyData)
		{
			return EnemyData != ConflictEnemyData ? EnemyData.Get() : nullptr;
		}
		return FallbackEnemyData;
	}

	bool IsUsable() const { return GetEnemyType() != nullptr; }
};

/**
 * Configuración de las oleadas. El eje X de todas las curvas es el tiempo de
 * partida en segundos (desde que empiezan las oleadas). Sin curva se usa el valor por defecto.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaWaveData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Tipos de enemigo y su peso de aparición
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigos")
	TArray<FMegaWaveEnemyEntry> Enemies;

	// ---------- Curvas (X = segundos de partida) ----------

	// Enemigos que aparecen por segundo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Curvas")
	TObjectPtr<UCurveFloat> SpawnRateCurve;

	// Multiplicador de la vida de los enemigos que aparecen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Curvas")
	TObjectPtr<UCurveFloat> HealthMultiplierCurve;

	// Multiplicador del daño por contacto de los enemigos que aparecen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Curvas")
	TObjectPtr<UCurveFloat> DamageMultiplierCurve;

	// Máximo de enemigos vivos a la vez (al llegar, se reciclan los más lejanos)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Curvas")
	TObjectPtr<UCurveFloat> MaxAliveCurve;

	// ---------- Valores sin curva ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sin curva", meta = (ClampMin = "0.0"))
	float DefaultSpawnRate = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Sin curva", meta = (ClampMin = "1"))
	int32 DefaultMaxAlive = 60;

	// ---------- Consultas ----------

	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	float GetSpawnRate(float TimeSeconds) const;

	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	float GetHealthMultiplier(float TimeSeconds) const;

	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	float GetDamageMultiplier(float TimeSeconds) const;

	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	int32 GetMaxAlive(float TimeSeconds) const;

	// Elige un tipo de enemigo al azar según los pesos, entre los disponibles en ese momento. nullptr si ninguno
	const FMegaWaveEnemyEntry* PickEnemy(float TimeSeconds) const;

	// Tipos de enemigo distintos que usa esta configuración (para precargarlos)
	void GetEnemyTypes(TArray<UMegaEnemyData*>& OutTypes) const;

	// Entradas que no aparecerán nunca (sin EnemyData o con conflicto de migración)
	int32 GetNumEntriesWithoutType() const;

	// Migra las entradas antiguas (Blueprint en la entrada) al nuevo formato (clase en el Data Asset)
	virtual void PostLoad() override;

	// Si la oleada se cargó en el formato antiguo y no se ha vuelto a guardar, cocinarla da error
	// (la migración solo existe en memoria y el juego empaquetado podría perderla)
	virtual void PreSave(FObjectPreSaveContext SaveContext) override;
	virtual void PostSaveRoot(FObjectPostSaveRootContext SaveContext) override;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

private:
	// Se cargó con entradas antiguas y la migración aún no está guardada. No se guarda
	bool bPendingMigrationSave = false;

	// Entradas que aún conservan el Blueprint antiguo (conflicto o sin Data Asset)
	int32 GetNumUnresolvedLegacyEntries() const;

	// Tipo provisional (solo en memoria) para una entrada antigua sin ningún EnemyData
	UMegaEnemyData* CreateFallbackType(UClass* OldClass);
};
