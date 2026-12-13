#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MegaCharacterData.generated.h"

/**
 * Datos de un personaje jugable. Crea un Data Asset por personaje
 * para tener varios personajes con distintos valores sin tocar código.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaCharacterData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Nombre que se muestra en menús / HUD
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Personaje")
	FText DisplayName;

	// Vida máxima al empezar la partida
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Personaje|Vida", meta = (ClampMin = "1.0"))
	float MaxHealth = 100.f;

	// Velocidad máxima al caminar (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Personaje|Movimiento", meta = (ClampMin = "0.0"))
	float WalkSpeed = 600.f;

	// Velocidad vertical inicial del salto (cm/s); más alto = salto más alto
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Personaje|Movimiento", meta = (ClampMin = "0.0"))
	float JumpZVelocity = 700.f;

	// Control en el aire: 0 = ninguno, 1 = igual que en el suelo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Personaje|Movimiento", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float AirControl = 0.35f;
};
