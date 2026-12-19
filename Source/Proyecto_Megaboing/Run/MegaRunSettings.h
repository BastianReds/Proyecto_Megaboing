#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "MegaRunSettings.generated.h"

class UMegaRunData;
class UMegaRunWidget;

/**
 * Ajustes de la partida, en Project Settings > Mega > Partida (se guardan en Config/DefaultGame.ini).
 * Los lee UMegaRunSubsystem al empezar cada partida.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Partida"))
class PROYECTO_MEGABOING_API UMegaRunSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Mega"); }

	static const UMegaRunSettings* Get() { return GetDefault<UMegaRunSettings>(); }

	// Reglas de la partida (duración, jefe). Vacío = sin tiempo límite ni jefe
	UPROPERTY(Config, EditAnywhere, Category = "Partida")
	TSoftObjectPtr<UMegaRunData> DefaultRunData;

	// Widget Blueprint hijo de MegaRunWidget que se muestra durante toda la partida (reloj). Vacío = ninguno
	UPROPERTY(Config, EditAnywhere, Category = "Pantallas")
	TSoftClassPtr<UMegaRunWidget> HUDWidgetClass;

	// Widget Blueprint hijo de MegaRunWidget para la pantalla de fin (victoria o derrota).
	// Vacío = se le pide al widget del HUD ("On Show End Screen")
	UPROPERTY(Config, EditAnywhere, Category = "Pantallas")
	TSoftClassPtr<UMegaRunWidget> EndScreenWidgetClass;

	// Segundos de juego tras morir antes de la pantalla de derrota (para la secuencia de muerte).
	// Durante la derrota el juego NO se pausa
	UPROPERTY(Config, EditAnywhere, Category = "Pantallas", meta = (ClampMin = "0.0", Units = "s"))
	float DefeatEndScreenDelay = 3.f;

	// Segundos de juego tras la victoria antes de su pantalla
	UPROPERTY(Config, EditAnywhere, Category = "Pantallas", meta = (ClampMin = "0.0", Units = "s"))
	float VictoryEndScreenDelay = 1.f;

	// Pausa el juego al mostrar la pantalla de victoria (que no sigan atacando los enemigos que queden)
	UPROPERTY(Config, EditAnywhere, Category = "Pantallas")
	bool bPauseOnVictoryScreen = true;

	UPROPERTY(Config, EditAnywhere, Category = "Pantallas")
	int32 HUDZOrder = 10;

	UPROPERTY(Config, EditAnywhere, Category = "Pantallas")
	int32 EndScreenZOrder = 100;
};
