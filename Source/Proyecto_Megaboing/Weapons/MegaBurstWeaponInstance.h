#pragma once

#include "CoreMinimal.h"
#include "MegaProjectileWeaponInstance.h"
#include "MegaBurstWeaponInstance.generated.h"

/**
 * Instancia en partida de un UMegaBurstWeaponData.
 * Al empezar una ráfaga fija la dirección hacia el objetivo y suelta todos los disparos
 * en esa misma dirección, separados por TimeBetweenBurstShots: quedan en fila, uno detrás de otro.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaBurstWeaponInstance : public UMegaProjectileWeaponInstance
{
	GENERATED_BODY()

public:
	virtual void InitializeFromData(UMegaWeaponData* InData) override;

	// Ráfaga + recarga (el cooldown se cuenta desde el primer disparo de la ráfaga)
	virtual float GetCooldownDuration() const override;
	virtual float GetDamagePerSecond() const override;
	virtual int32 EstimateProjectilesInFlight() const override;
	virtual bool GetStatValue(EMegaWeaponStat Stat, float& OutValue) const override;
	virtual bool SetStatValue(EMegaWeaponStat Stat, float NewValue) override;
	virtual bool ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const override;

	// Intervalo mínimo entre disparos de una ráfaga para que un 0 no cuelgue el bucle
	static constexpr float MinBurstShotInterval = 0.01f;

	UFUNCTION(BlueprintPure, Category = "Mega|Arma|Ráfaga")
	bool IsBursting() const { return BurstShotsRemaining > 0; }

	// ---------- Estadísticas copiadas del asset (las mejoras cambian estas) ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Ráfaga")
	int32 ShotsPerBurst = 4;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Ráfaga")
	float TimeBetweenBurstShots = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Ráfaga")
	float BurstCooldown = 1.f;

protected:
	// Empieza una ráfaga: primer disparo ahora, el resto en UpdateWeapon
	virtual bool Fire(AActor* Target) override;
	virtual void UpdateWeapon(float DeltaSeconds) override;

private:
	// Dirección fijada al empezar la ráfaga (todos los disparos en línea)
	FVector BurstDirection = FVector::ForwardVector;
	TWeakObjectPtr<AActor> BurstTarget;
	int32 BurstShotsRemaining = 0;
	float TimeUntilNextBurstShot = 0.f;
};
