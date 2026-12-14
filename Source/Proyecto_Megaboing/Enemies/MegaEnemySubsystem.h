#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MegaEnemySubsystem.generated.h"

class AMegaEnemy;
class ULevel;

/**
 * Lista de enemigos del mundo, para que las armas busquen objetivos sin recorrer
 * todos los actores. Se mantiene sola (no hace falta que AMegaEnemy se registre):
 * - al empezar la partida recoge los enemigos ya colocados en el nivel,
 * - después añade los que aparecen (spawner) y los de niveles que se cargan.
 * Los destruidos se limpian solos al consultar.
 */
UCLASS()
class PROYECTO_MEGABOING_API UMegaEnemySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/**
	 * Enemigo vivo más cercano a Origin dentro de MaxRange (cm). nullptr si no hay ninguno.
	 * MaxRange <= 0 = sin límite.
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|Enemigos")
	AMegaEnemy* FindNearestEnemy(FVector Origin, float MaxRange);

	/**
	 * Como FindNearestEnemy, pero solo cuenta los enemigos para los que Filter devuelve true.
	 * Filter recibe el vector desde Origin hasta el enemigo (sin normalizar).
	 */
	AMegaEnemy* FindNearestEnemyMatching(const FVector& Origin, float MaxRange, TFunctionRef<bool(const FVector&)> Filter);

	// Enemigos registrados que siguen vivos
	UFUNCTION(BlueprintPure, Category = "Mega|Enemigos")
	int32 GetNumLivingEnemies() const;

	// Normalmente no hace falta llamarla: el subsistema detecta solo los enemigos nuevos
	void RegisterEnemy(AMegaEnemy* Enemy);

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	void HandleActorSpawned(AActor* Actor);
	void HandleLevelAdded(ULevel* Level, UWorld* World);
	void RegisterLevelEnemies(ULevel* Level);

	TArray<TWeakObjectPtr<AMegaEnemy>> Enemies;

	FDelegateHandle ActorSpawnedHandle;
	FDelegateHandle LevelAddedHandle;
};
