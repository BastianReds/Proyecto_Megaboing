#pragma once

#include "CoreMinimal.h"
#include "MegaWeaponData.h"
#include "MegaProjectileWeaponData.generated.h"

class AMegaProjectile;

/**
 * Arma que dispara proyectiles automáticamente al enemigo más cercano.
 * Daño y cadencia son independientes: un arma "pesada" (pocos proyectiles lentos y muy
 * dañinos) y una "ligera" (muchos rápidos y poco dañinos) se hacen solo cambiando estos valores.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaProjectileWeaponData : public UMegaWeaponData
{
	GENERATED_BODY()

public:
	UMegaProjectileWeaponData();

	// Proyectil que dispara: un Blueprint hijo de AMegaProjectile con su malla/VFX. Obligatorio:
	// sin él el arma no dispara (y avisa en el log al equiparla)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil")
	TSubclassOf<AMegaProjectile> ProjectileClass;

	// Disparos por segundo (cadencia). 0.5 = un disparo cada 2 segundos
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil",
		meta = (ClampMin = "0.01", EditCondition = "bUsesShotsPerSecond", EditConditionHides, HideEditConditionToggle))
	float ShotsPerSecond = 1.f;

	// Proyectiles que salen en cada disparo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil", meta = (ClampMin = "1"))
	int32 ProjectilesPerShot = 1;

	// Dispersión horizontal total (grados). Con varios proyectiles se reparten en abanico
	// dentro de este ángulo; con uno solo, sale con una desviación aleatoria dentro de él
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil", meta = (ClampMin = "0.0", ClampMax = "360.0"))
	float SpreadAngle = 0.f;

	// Velocidad del proyectil (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil", meta = (ClampMin = "1.0"))
	float ProjectileSpeed = 2000.f;

	// Segundos que vive el proyectil si no choca. Alcance real = velocidad x tiempo de vida
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil", meta = (ClampMin = "0.01"))
	float ProjectileLifetime = 1.5f;

	// Enemigos que atraviesa: 0 = se detiene en el primero, 2 = golpea hasta 3 enemigos
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil", meta = (ClampMin = "0"))
	int32 Pierce = 0;

	// Daño de cada proyectil a cada enemigo que golpea
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Proyectil", meta = (ClampMin = "0.0"))
	float DamagePerProjectile = 10.f;

	// Daño x proyectiles por disparo x disparos por segundo (contra un solo objetivo, sin contar perforación)
	virtual float GetDamagePerSecond() const override;

	virtual TSubclassOf<UMegaWeaponInstance> GetInstanceClass() const override;

protected:
	// Las armas que miden su cadencia de otra forma (ráfagas) lo ponen a false para ocultar ShotsPerSecond
	UPROPERTY()
	bool bUsesShotsPerSecond = true;
};
