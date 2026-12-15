#pragma once

#include "CoreMinimal.h"
#include "Stats/Stats.h"
#include "Subsystems/WorldSubsystem.h"
#include "MegaEnemyPoolSubsystem.generated.h"

class AMegaEnemy;
class UMegaEnemyData;

// Grupo de estadísticas para depurar: escribe "stat MegaWaves" en la consola
DECLARE_STATS_GROUP(TEXT("MegaWaves"), STATGROUP_MegaWaves, STATCAT_Advanced);

// Enemigos apagados de una clase, listos para reutilizar
USTRUCT()
struct FMegaEnemyPoolList
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<AMegaEnemy>> Free;
};

/**
 * Pool de enemigos por clase: los enemigos no se destruyen al morir, se apagan
 * (sin tick, sin colisión, ocultos) y se reutilizan. Crea actores nuevos solo
 * cuando no queda ninguno libre de esa clase.
 */
UCLASS()
class PROYECTO_MEGABOING_API UMegaEnemyPoolSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;

	/**
	 * Saca un enemigo del pool (o crea uno), lo coloca y lo reinicia.
	 * NewEnemyData vacío = el EnemyData que tenga el Blueprint.
	 */
	AMegaEnemy* AcquireEnemy(TSubclassOf<AMegaEnemy> EnemyClass, const FVector& Location, const FRotator& Rotation,
		UMegaEnemyData* NewEnemyData, float HealthMultiplier, float DamageMultiplier);

	// Lo apaga y lo guarda para reutilizarlo (sin evento de muerte)
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void ReleaseEnemy(AMegaEnemy* Enemy);

	// Devuelve al pool todos los enemigos activos (vivos y muriendo)
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void ReleaseAllEnemies();

	// Crea de antemano enemigos hasta tener al menos Count libres de esa clase (evita tirones al aparecer)
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void Prewarm(TSubclassOf<AMegaEnemy> EnemyClass, int32 Count);

	/**
	 * Enemigo vivo del pool más lejano a Origin, solo si está a más de MinDistance (cm).
	 * nullptr si no hay ninguno tan lejos.
	 */
	AMegaEnemy* FindFarthestLivingEnemy(const FVector& Origin, float MinDistance);

	// Enemigos del pool en escena y vivos
	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	int32 GetNumLiving();

	// Enemigos del pool en escena (vivos + animación de muerte)
	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	int32 GetNumActive() const { return ActiveEnemies.Num(); }

	// Enemigos guardados, listos para reutilizar
	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	int32 GetNumPooled() const { return NumPooled; }

	// Total de enemigos creados por el pool
	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	int32 GetNumSpawned() const { return NumSpawned; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AMegaEnemy* SpawnPooledEnemy(UClass* EnemyClass);
	void RemoveInvalidActive();
	void UpdateStats();

	UPROPERTY()
	TMap<TObjectPtr<UClass>, FMegaEnemyPoolList> Pools;

	// Enemigos del pool que están en escena
	UPROPERTY()
	TArray<TObjectPtr<AMegaEnemy>> ActiveEnemies;

	int32 NumPooled = 0;
	int32 NumSpawned = 0;
};
