#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MegaRunTypes.h"
#include "MegaRunWidget.generated.h"

class UMegaRunSubsystem;

/**
 * Clase base del HUD de la partida (reloj) y de la pantalla de fin. El aspecto se diseña en Widget
 * Blueprints hijos, que se asignan en Project Settings > Mega > Partida; UMegaRunSubsystem los crea.
 * Puede ser un solo Blueprint (reloj + panel de fin oculto) o dos (HUD y pantalla de fin).
 * Al construirse recibe el estado actual, y después cada cambio.
 */
UCLASS(Abstract, Blueprintable)
class PROYECTO_MEGABOING_API UMegaRunWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// La llama UMegaRunSubsystem al terminar el retraso de la pantalla de fin
	void ShowEndScreen(bool bVictory, float FinalTime);

	// "MM:SS" (o "H:MM:SS" a partir de una hora). Negativo = "--:--"
	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	static FText FormatRunTime(int32 Seconds);

	// Vuelve a cargar el nivel (botón "Reintentar")
	UFUNCTION(BlueprintCallable, Category = "Mega|Partida")
	void RestartRun();

	UFUNCTION(BlueprintPure, Category = "Mega|Partida")
	UMegaRunSubsystem* GetRunSubsystem() const;

protected:
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;

	// Una vez por segundo de partida (y al construirse). RemainingSeconds = -1 si no hay tiempo límite
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Partida", meta = (DisplayName = "On Run Clock Updated"))
	void ReceiveRunClockUpdated(int32 ElapsedSeconds, int32 RemainingSeconds, bool bHasTimeLimit);

	// Cambio de estado (y al construirse, con NewState = OldState = el actual)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Partida", meta = (DisplayName = "On Run State Changed"))
	void ReceiveRunStateChanged(EMegaRunState NewState, EMegaRunState OldState);

	// Llegó el momento del jefe final
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Partida", meta = (DisplayName = "On Boss Phase Started"))
	void ReceiveBossPhaseStarted();

	// La partida acaba de terminar (p. ej. para ocultar el reloj). La pantalla de fin llega después
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Partida", meta = (DisplayName = "On Run Ended"))
	void ReceiveRunEnded(bool bVictory, float FinalTime);

	// Mostrar la pantalla de fin (victoria o derrota). Ya hay ratón y entrada de interfaz
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Partida", meta = (DisplayName = "On Show End Screen"))
	void ReceiveShowEndScreen(bool bVictory, float FinalTime);

private:
	UFUNCTION()
	void HandleRunStateChanged(EMegaRunState NewState, EMegaRunState OldState);

	UFUNCTION()
	void HandleRunClockTick(int32 ElapsedSeconds, int32 RemainingSeconds);

	UFUNCTION()
	void HandleRunEnded(bool bVictory, float FinalTime);

	UFUNCTION()
	void HandleBossPhaseStarted();

	TWeakObjectPtr<UMegaRunSubsystem> BoundRun;
};
