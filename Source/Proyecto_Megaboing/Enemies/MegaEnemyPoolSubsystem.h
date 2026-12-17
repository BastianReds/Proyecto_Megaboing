#pragma once

#include "CoreMinimal.h"
#include "Engine/StreamableManager.h"
#include "Stats/Stats.h"
#include "Subsystems/WorldSubsystem.h"
#include "MegaEnemyPoolSubsystem.generated.h"

class AMegaEnemy;
class UMegaEnemyData;

// Grupo de estadísticas para depurar: escribe "stat MegaWaves" en la consola
DECLARE_STATS_GROUP(TEXT("MegaWaves"), STATGROUP_MegaWaves, STATCAT_Advanced);

// Enemigos apagados de un tipo, listos para reutilizar
USTRUCT()
struct FMegaEnemyPoolList
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<AMegaEnemy>> Free;
};

/**
 * Pool de enemigos, UNO POR TIPO (por UMegaEnemyData): los enemigos no se destruyen al
 * morir, se apagan (sin tick, sin colisión, ocultos) y se reutilizan con el mismo tipo.
 * Así la malla, los materiales y el Anim BP se asignan una sola vez, al crear el actor.
 * También precarga de forma asíncrona el arte de los tipos (referencias blandas) y lo
 * mantiene en memoria mientras dure el mundo.
 */
UCLASS()
class PROYECTO_MEGABOING_API UMegaEnemyPoolSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// Al empezar cada partida (también cada PIE) olvida las referencias marcadas como rotas
	// y los avisos ya dados: el asset puede haberse restaurado desde la sesión anterior
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ---------- Carga ----------

	/**
	 * Carga de forma asíncrona el arte de esos tipos y llama a OnLoaded al terminar
	 * (si ya estaba todo cargado puede llamarlo en el acto). Devuelve true si ya terminó.
	 */
	bool PreloadEnemyTypes(const TArray<UMegaEnemyData*>& Types, FStreamableDelegate OnLoaded);

	// true si el arte de ese tipo ya está en memoria (se puede crear sin tirones)
	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	bool IsTypeReady(const UMegaEnemyData* Type) const;

	// false si el pool ya intentó crear ese tipo y no pudo por su configuración (clase abstracta,
	// BeginPlay que le aplica otro tipo...): no se reintenta en lo que queda de partida
	UFUNCTION(BlueprintPure, Category = "Mega|Oleadas")
	bool CanSpawnType(const UMegaEnemyData* Type) const { return Type && !FailedTypes.Contains(const_cast<UMegaEnemyData*>(Type)); }

	// ---------- Pool ----------

	// Saca un enemigo de ese tipo del pool (o crea uno), lo coloca y lo reinicia
	AMegaEnemy* AcquireEnemy(UMegaEnemyData* Type, const FVector& Location, const FRotator& Rotation,
		float HealthMultiplier, float DamageMultiplier);

	// Lo apaga y lo guarda en el pool de su tipo (sin evento de muerte). Sin tipo, o de otra clase que la de su tipo, se destruye
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void ReleaseEnemy(AMegaEnemy* Enemy);

	// Devuelve al pool todos los enemigos activos (vivos y muriendo)
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void ReleaseAllEnemies();

	// Crea de antemano enemigos hasta que el pool tenga al menos Count de ese tipo (libres + en escena)
	UFUNCTION(BlueprintCallable, Category = "Mega|Oleadas")
	void Prewarm(UMegaEnemyData* Type, int32 Count);

	// Como Prewarm, pero crea como mucho MaxToCreate en esta llamada. Devuelve true si ya hay Count
	bool PrewarmSome(UMegaEnemyData* Type, int32 Count, int32 MaxToCreate, int32& OutCreated);

	/**
	 * Enemigo vivo del pool más lejano a Origin, solo si está a más de MinDistance (cm).
	 * OnlyType = solo de ese tipo (nullptr = cualquiera). nullptr si no hay ninguno tan lejos.
	 */
	AMegaEnemy* FindFarthestLivingEnemy(const FVector& Origin, float MinDistance, const UMegaEnemyData* OnlyType = nullptr);

	// Enemigos libres (guardados) de ese tipo, listos para reutilizar sin crear actores
	int32 GetNumFree(const UMegaEnemyData* Type) const;

	// Enemigos de ese tipo que ya tiene el pool: libres + en escena (lo que cuenta Prewarm)
	int32 GetNumOwned(const UMegaEnemyData* Type);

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
	AMegaEnemy* SpawnPooledEnemy(UMegaEnemyData* Type);
	int32 CountActiveOfType(const UMegaEnemyData* Type) const;
	void RemoveInvalidActive();
	void UpdateStats();

	// Un pool por tipo de enemigo
	UPROPERTY()
	TMap<TObjectPtr<UMegaEnemyData>, FMegaEnemyPoolList> Pools;

	// Enemigos del pool que están en escena
	UPROPERTY()
	TArray<TObjectPtr<AMegaEnemy>> ActiveEnemies;

	// Tipos que no se pudieron crear por su configuración (ver CanSpawnType)
	UPROPERTY()
	TSet<TObjectPtr<UMegaEnemyData>> FailedTypes;

	// Mantienen cargado el arte precargado mientras dure el mundo
	TArray<TSharedPtr<FStreamableHandle>> LoadHandles;

	int32 NumPooled = 0;
	int32 NumSpawned = 0;
};
