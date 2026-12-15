#pragma once

#include "CoreMinimal.h"
#include "MegaWeaponData.h"
#include "MegaMeleeTypes.h"
#include "MegaMeleeWeaponData.generated.h"

/**
 * Arma cuerpo a cuerpo en área: cada AttackInterval segundos, si hay algún enemigo dentro
 * del radio y del arco, daña a todos los que estén dentro (BaseDamage a cada uno).
 * Usa "Daño base" e "Intervalo entre ataques" de la clase base; el radio sustituye al rango.
 * Para ajustar valores: activa bDebugDrawArc o el comando de consola Mega.DebugMelee 1.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaMeleeWeaponData : public UMegaWeaponData
{
	GENERATED_BODY()

public:
	UMegaMeleeWeaponData();

	// Radio de alcance del golpe (cm), medido desde el centro del jugador
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Cuerpo a cuerpo", meta = (ClampMin = "1.0"))
	float Radius = 300.f;

	// Dirección del arco
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Cuerpo a cuerpo")
	EMegaMeleeArcDirection ArcDirection = EMegaMeleeArcDirection::Front;

	// Apertura del arco (grados). Con Lateral, cada uno de los dos arcos tiene esta apertura
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Cuerpo a cuerpo",
		meta = (ClampMin = "1.0", ClampMax = "360.0", EditCondition = "ArcDirection != EMegaMeleeArcDirection::All", EditConditionHides))
	float ArcAngle = 90.f;

	// true: el arco gira con el frente del jugador (hacia donde apunta con el mouse).
	// false: queda fijo en el mundo (FixedWorldYaw) aunque el jugador gire
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Cuerpo a cuerpo",
		meta = (EditCondition = "ArcDirection != EMegaMeleeArcDirection::All", EditConditionHides))
	bool bRotatesWithPlayer = true;

	// Orientación fija del arco en el mundo (grados de yaw; 0 = eje X del mundo) si no gira con el jugador
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Cuerpo a cuerpo",
		meta = (ClampMin = "-180.0", ClampMax = "180.0",
			EditCondition = "!bRotatesWithPlayer && ArcDirection != EMegaMeleeArcDirection::All", EditConditionHides))
	float FixedWorldYaw = 0.f;

	// Dibuja el arco en pantalla durante la partida (verde; rojo al golpear). Solo en desarrollo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma|Depuración")
	bool bDebugDrawArc = false;

	virtual TSubclassOf<UMegaWeaponInstance> GetInstanceClass() const override;
};
