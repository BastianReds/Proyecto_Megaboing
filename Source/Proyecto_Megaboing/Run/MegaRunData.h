#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MegaRunTypes.h"
#include "MegaRunData.generated.h"

/**
 * Reglas de una partida: duración, cuándo aparece el jefe y qué pasa con las oleadas entonces.
 * La que se usa por defecto se asigna en Project Settings > Mega > Partida.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaRunData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Duración total de la partida (s). 0 = sin tiempo límite
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Partida", meta = (ClampMin = "0.0", Units = "s"))
	float RunDuration = 600.f;

	// Resultado al agotarse el tiempo límite
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Partida", meta = (EditCondition = "RunDuration > 0"))
	EMegaRunTimeLimitResult TimeLimitResult = EMegaRunTimeLimitResult::Defeat;

	// Segundos de partida en los que aparece el jefe final (se lanza "On Boss Phase Started"). 0 = sin jefe
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jefe", meta = (ClampMin = "0.0", Units = "s"))
	float BossSpawnTime = 480.f;

	// Al aparecer el jefe dejan de salir los enemigos normales de las oleadas
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Jefe", meta = (EditCondition = "BossSpawnTime > 0"))
	bool bStopWavesOnBoss = true;

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	bool HasTimeLimit() const { return RunDuration > 0.f; }

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	bool HasBoss() const { return BossSpawnTime > 0.f; }

#if WITH_EDITOR
	// Avisa si el jefe aparecería después de que se acabe el tiempo
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif
};
