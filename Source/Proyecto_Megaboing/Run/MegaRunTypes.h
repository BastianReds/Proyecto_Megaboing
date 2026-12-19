#pragma once

#include "CoreMinimal.h"
#include "MegaRunTypes.generated.h"

// Estado de la partida (ver UMegaRunSubsystem)
UENUM(BlueprintType)
enum class EMegaRunState : uint8
{
	// Antes de empezar: cargando el arte de los enemigos y llenando los pools. El reloj está parado
	Preparing	UMETA(DisplayName = "Preparando"),
	// El reloj avanza y aparecen enemigos
	Playing		UMETA(DisplayName = "Jugando"),
	// Juego en pausa (pantalla de mejoras, menú...). El reloj está parado
	Paused		UMETA(DisplayName = "Pausado"),
	Victory		UMETA(DisplayName = "Victoria"),
	Defeat		UMETA(DisplayName = "Derrota"),
};

// Qué pasa al agotarse el tiempo límite de la partida
UENUM(BlueprintType)
enum class EMegaRunTimeLimitResult : uint8
{
	Defeat		UMETA(DisplayName = "Derrota"),
	Victory		UMETA(DisplayName = "Victoria"),
};
