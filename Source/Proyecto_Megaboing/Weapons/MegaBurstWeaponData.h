#pragma once

#include "CoreMinimal.h"
#include "MegaProjectileWeaponData.h"
#include "MegaBurstWeaponData.generated.h"

/**
 * Arma de ráfagas (tipo fusil): al ver un enemigo dentro de su zona de apuntado
 * (por defecto un cono frente al jugador) dispara ShotsPerBurst proyectiles seguidos,
 * uno detrás de otro en línea recta, y luego espera BurstCooldown antes de la siguiente ráfaga.
 * Usa los mismos valores de proyectil que UMegaProjectileWeaponData (velocidad, daño, perforación...);
 * "Proyectiles por disparo" y "Dispersión" se aplican a cada tiro de la ráfaga (1 y 0 = línea recta).
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaBurstWeaponData : public UMegaProjectileWeaponData
{
	GENERATED_BODY()

public:
	UMegaBurstWeaponData();

	// Disparos en cada ráfaga
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Ráfaga", meta = (ClampMin = "1"))
	int32 ShotsPerBurst = 4;

	// Segundos entre un disparo y el siguiente dentro de la ráfaga
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Ráfaga", meta = (ClampMin = "0.01"))
	float TimeBetweenBurstShots = 0.08f;

	// Segundos de recarga desde que termina una ráfaga hasta que puede empezar la siguiente
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Ráfaga", meta = (ClampMin = "0.0"))
	float BurstCooldown = 1.f;

	// Duración de un ciclo completo: ráfaga + recarga
	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	float GetBurstCycleDuration() const;

	// Daño de una ráfaga completa / duración del ciclo (contra un solo objetivo, sin perforación)
	virtual float GetDamagePerSecond() const override;

	virtual TSubclassOf<UMegaWeaponInstance> GetInstanceClass() const override;
};
