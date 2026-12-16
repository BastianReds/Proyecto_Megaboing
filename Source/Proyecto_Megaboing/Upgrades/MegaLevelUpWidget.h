#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "MegaUpgradeTypes.h"
#include "MegaLevelUpWidget.generated.h"

class UMegaUpgradeComponent;

/**
 * Clase base de la pantalla de subir de nivel. El aspecto se diseña en un Widget Blueprint hijo.
 * Flujo:
 *  1. UMegaUpgradeComponent pausa el juego, crea el widget y llama a "On Show Options".
 *  2. El Blueprint dibuja las opciones (nombre, descripción, ícono, rareza, nivel X/Y).
 *  3. Al pulsar una, el Blueprint llama a "Choose Option" con su índice.
 *  4. Si hay más niveles en cola, "On Show Options" se vuelve a llamar con opciones nuevas;
 *     si no, el componente quita el widget y reanuda el juego.
 */
UCLASS(Abstract, Blueprintable)
class PROYECTO_MEGABOING_API UMegaLevelUpWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	// La llama UMegaUpgradeComponent: guarda los datos y lanza "On Show Options"
	void ShowOptions(UMegaUpgradeComponent* InUpgradeComponent, const TArray<FMegaUpgradeOption>& InOptions,
		int32 InLevel, int32 InRemainingAfterThis);

	/**
	 * Elige la opción OptionIndex (0, 1 o 2). Llamar desde el botón de cada opción.
	 * Devuelve false si el índice no es válido, la pantalla ya no está activa, o las opciones
	 * se mostraron hace menos de SelectionInputDelay (evita que un doble clic elija también
	 * en la siguiente pantalla de la cola sin haberla visto).
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|Mejoras")
	bool ChooseOption(int32 OptionIndex);

	// true si ya ha pasado SelectionInputDelay desde que se mostraron las opciones actuales
	// (útil para atenuar los botones mientras tanto)
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	bool CanChooseNow() const;

	// Segundos (tiempo real, cuenta aunque el juego esté en pausa) en los que se ignoran
	// las elecciones tras mostrar opciones nuevas. 0 = sin bloqueo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Mejoras", meta = (ClampMin = "0.0", Units = "s"))
	float SelectionInputDelay = 0.25f;

	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	const TArray<FMegaUpgradeOption>& GetOptions() const { return Options; }

	// Nivel alcanzado que se está celebrando en esta pantalla
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	int32 GetLevel() const { return Level; }

	// Pantallas que quedan en cola después de esta (varios niveles subidos de golpe)
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	int32 GetRemainingLevelUps() const { return RemainingAfterThis; }

	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	UMegaUpgradeComponent* GetUpgradeComponent() const { return UpgradeComponent.Get(); }

protected:
	virtual void NativeOnInitialized() override;

	/**
	 * Mostrar las opciones. Options tiene entre 1 y 3 elementos.
	 * Level = nivel alcanzado; RemainingLevelUps = pantallas pendientes después de esta.
	 */
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Mejoras", meta = (DisplayName = "On Show Options"))
	void ReceiveShowOptions(const TArray<FMegaUpgradeOption>& InOptions, int32 InLevel, int32 RemainingLevelUps);

	// Justo antes de aplicar la elegida (sonido / animación). Puede venir seguido de otro "On Show Options"
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Mejoras", meta = (DisplayName = "On Option Chosen"))
	void ReceiveOptionChosen(const FMegaUpgradeOption& ChosenOption);

private:
	UPROPERTY()
	TArray<FMegaUpgradeOption> Options;

	TWeakObjectPtr<UMegaUpgradeComponent> UpgradeComponent;
	int32 Level = 0;
	int32 RemainingAfterThis = 0;

	// Momento (FPlatformTime::Seconds, tiempo real) en que se mostraron las opciones actuales
	double OptionsShownTime = -1000.0;
};
