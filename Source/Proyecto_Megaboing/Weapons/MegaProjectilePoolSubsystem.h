#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MegaProjectilePoolSubsystem.generated.h"

class AMegaProjectile;

// Proyectiles apagados de una clase, listos para reutilizar
USTRUCT()
struct FMegaProjectilePoolList
{
	GENERATED_BODY()

	UPROPERTY()
	TArray<TObjectPtr<AMegaProjectile>> Free;
};

/**
 * Pool de proyectiles por clase: los proyectiles no se destruyen, se apagan y se reutilizan.
 * Crea actores nuevos solo cuando no queda ninguno libre de esa clase.
 */
UCLASS()
class PROYECTO_MEGABOING_API UMegaProjectilePoolSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// Saca un proyectil del pool (o crea uno) ya colocado y orientado, pero aún sin lanzar
	AMegaProjectile* AcquireProjectile(TSubclassOf<AMegaProjectile> ProjectileClass, const FVector& Location,
		const FRotator& Rotation, AActor* NewOwner);

	// Lo apaga y lo guarda para reutilizarlo
	void ReleaseProjectile(AMegaProjectile* Projectile);

	// Crea de antemano proyectiles hasta tener al menos Count libres de esa clase (evita tirones al disparar)
	UFUNCTION(BlueprintCallable, Category = "Mega|Proyectil")
	void Prewarm(TSubclassOf<AMegaProjectile> ProjectileClass, int32 Count);

	// Total de proyectiles creados (en vuelo + libres), para depurar
	UFUNCTION(BlueprintPure, Category = "Mega|Proyectil")
	int32 GetNumSpawned() const { return NumSpawned; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AMegaProjectile* SpawnPooledProjectile(UClass* ProjectileClass, const FVector& Location, const FRotator& Rotation);

	UPROPERTY()
	TMap<TObjectPtr<UClass>, FMegaProjectilePoolList> Pools;

	int32 NumSpawned = 0;
};
