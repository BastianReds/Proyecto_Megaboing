#pragma once

#include "CoreMinimal.h"
#include "MegaWeaponInstance.h"
#include "MegaProjectileWeaponInstance.generated.h"

class AMegaProjectile;

/**
 * Instancia en partida de un UMegaProjectileWeaponData: copia sus estadísticas
 * y dispara proyectiles (del pool) hacia el objetivo.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaProjectileWeaponInstance : public UMegaWeaponInstance
{
	GENERATED_BODY()

public:
	virtual void InitializeFromData(UMegaWeaponData* InData) override;
	virtual float GetCooldownDuration() const override;
	virtual float GetDamagePerSecond() const override;
	virtual bool GetStatValue(EMegaWeaponStat Stat, float& OutValue) const override;
	virtual bool SetStatValue(EMegaWeaponStat Stat, float NewValue) override;
	virtual bool ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const override;

	// true si ProjectileClass es un Blueprint usable (asignado y no la clase abstracta AMegaProjectile)
	UFUNCTION(BlueprintPure, Category = "Mega|Arma|Proyectil")
	bool HasValidProjectileClass() const;

	// Proyectiles que probablemente estarán en vuelo a la vez (para precalentar el pool)
	virtual int32 EstimateProjectilesInFlight() const;

	// ---------- Estadísticas copiadas del asset (las mejoras cambian estas) ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	TSubclassOf<AMegaProjectile> ProjectileClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	float ShotsPerSecond = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	int32 ProjectilesPerShot = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	float SpreadAngle = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	float ProjectileSpeed = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	float ProjectileLifetime = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	int32 Pierce = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Proyectil")
	float DamagePerProjectile = 10.f;

protected:
	virtual bool Fire(AActor* Target) override;

	// Dispara ProjectilesPerShot proyectiles (en abanico según SpreadAngle) hacia ShotDirection.
	// Target es solo informativo (para el evento OnWeaponFired); puede ser nullptr
	bool FireProjectiles(const FVector& ShotDirection, AActor* Target);

	// Dirección desde la boca del arma hasta Target (o hacia donde mira el jugador si no hay)
	FVector GetDirectionToTarget(const AActor* Target) const;
};
