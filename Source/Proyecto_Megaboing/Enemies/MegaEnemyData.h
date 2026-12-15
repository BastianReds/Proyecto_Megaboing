#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MegaEnemyData.generated.h"

/**
 * Datos de un tipo de enemigo. Crea un Data Asset por tipo de enemigo
 * para tener varios con distintos valores sin tocar código.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaEnemyData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Nombre que se muestra en menús / HUD
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo")
	FText DisplayName;

	// Vida con la que aparece
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo", meta = (ClampMin = "1.0"))
	float MaxHealth = 30.f;

	// Velocidad máxima al perseguir al jugador (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo", meta = (ClampMin = "0.0"))
	float MoveSpeed = 350.f;

	// Daño que hace al jugador al tocarlo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo", meta = (ClampMin = "0.0"))
	float ContactDamage = 10.f;

	// XP de la gema que suelta al morir (0 = no suelta gema)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo", meta = (ClampMin = "0.0"))
	float XPValue = 1.f;
};
