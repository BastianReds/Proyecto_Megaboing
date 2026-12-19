#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MegaUpgradeTypes.h"
#include "MegaUpgradeComponent.generated.h"

class APlayerController;
class UMegaHealthComponent;
class UMegaLevelComponent;
class UMegaLevelUpWidget;
class UMegaUpgradeData;
class UMegaWeaponComponent;

// Se lanza al mostrar una pantalla de subir de nivel (también cuando se encadena la siguiente)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMegaOnLevelUpOptionsShown,
	const TArray<FMegaUpgradeOption>&, Options, int32, Level);

// Se lanza cada vez que se aplica una mejora. NewUpgradeLevel = veces que se ha tomado ya
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMegaOnUpgradeApplied,
	UMegaUpgradeData*, Upgrade, int32, NewUpgradeLevel);

// Se lanza al cerrar la pantalla (ya no quedan niveles en cola) y reanudarse el juego
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FMegaOnLevelUpScreenClosed);

/**
 * Mejoras del jugador al subir de nivel.
 * - Escucha OnLevelUp de UMegaLevelComponent y encola un nivel por cada subida.
 * - Para cada nivel en cola: pausa, elige hasta NumOptions mejoras distintas al azar (ponderadas
 *   por rareza, sin las que están al máximo ni las que no aplican) y las muestra en el widget.
 * - Aplica la elegida a la instancia del arma o a las estadísticas en ejecución del jugador.
 *   Los Data Assets NUNCA se modifican.
 */
UCLASS(ClassGroup = (Mega), meta = (BlueprintSpawnableComponent))
class PROYECTO_MEGABOING_API UMegaUpgradeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMegaUpgradeComponent();

	// Encola una pantalla de subir de nivel (se llama sola con cada OnLevelUp)
	UFUNCTION(BlueprintCallable, Category = "Mega|Mejoras")
	void QueueLevelUp(int32 NewLevel);

	// Elige hasta Count mejoras válidas y distintas, ponderadas por rareza (no muestra nada)
	UFUNCTION(BlueprintCallable, Category = "Mega|Mejoras")
	TArray<FMegaUpgradeOption> RollUpgradeOptions(int32 Count) const;

	// true si la mejora se puede ofrecer ahora (no está al máximo y aplica: p. ej. el arma está equipada)
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	bool CanOfferUpgrade(const UMegaUpgradeData* Upgrade) const;

	// Aplica una mejora directamente, sin pantalla. Devuelve false si no se puede ofrecer
	UFUNCTION(BlueprintCallable, Category = "Mega|Mejoras")
	bool ApplyUpgrade(UMegaUpgradeData* Upgrade);

	// Elige una de las opciones mostradas (lo usa UMegaLevelUpWidget::ChooseOption)
	UFUNCTION(BlueprintCallable, Category = "Mega|Mejoras")
	bool SelectOption(int32 OptionIndex);

	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	bool CanSelectOption(int32 OptionIndex) const { return bScreenOpen && CurrentOptions.IsValidIndex(OptionIndex); }

	// Veces que se ha tomado esa mejora en la partida
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	int32 GetUpgradeLevel(const UMegaUpgradeData* Upgrade) const;

	// Peso de aparición final (rareza * multiplicador del asset)
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	float GetUpgradeWeight(const UMegaUpgradeData* Upgrade) const;

	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	bool IsLevelUpScreenOpen() const { return bScreenOpen; }

	// Niveles en cola, incluido el que se muestra ahora
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	int32 GetPendingLevelUps() const { return PendingLevels.Num(); }

	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	const TArray<FMegaUpgradeOption>& GetCurrentOptions() const { return CurrentOptions; }

	// Valor actual en partida de una estadística del jugador (para la UI)
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	float GetPlayerStatValue(EMegaPlayerStat Stat) const;

	// Aplica un modificador a una estadística del jugador en partida (nunca al Data Asset)
	UFUNCTION(BlueprintCallable, Category = "Mega|Mejoras")
	bool ApplyPlayerStatModifier(EMegaPlayerStat Stat, const FMegaModifier& Modifier);

	// true si aplicar el modificador cambiaría de verdad la estadística (ya con sus límites)
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	bool WouldPlayerModifierChange(EMegaPlayerStat Stat, const FMegaModifier& Modifier) const;

	// Límites de cada estadística del jugador (vida >= 1, control en el aire 0-1, el resto >= 0)
	static float ClampPlayerStatValue(EMegaPlayerStat Stat, float Value);

	UPROPERTY(BlueprintAssignable, Category = "Mega|Mejoras")
	FMegaOnLevelUpOptionsShown OnLevelUpOptionsShown;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Mejoras")
	FMegaOnUpgradeApplied OnUpgradeApplied;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Mejoras")
	FMegaOnLevelUpScreenClosed OnLevelUpScreenClosed;

	// ---------- Ajustes ----------

	// Todas las mejoras que pueden salir en la partida
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Mejoras")
	TArray<TObjectPtr<UMegaUpgradeData>> AvailableUpgrades;

	// Peso de aparición de cada rareza (más alto = más frecuente)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Mejoras")
	TMap<EMegaUpgradeRarity, float> RarityWeights;

	// Opciones por pantalla
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Mejoras", meta = (ClampMin = "1"))
	int32 NumOptions = 3;

	// Widget Blueprint hijo de MegaLevelUpWidget. Sin él, se elige una opción al azar (para probar)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Mejoras|Pantalla")
	TSubclassOf<UMegaLevelUpWidget> LevelUpWidgetClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Mejoras|Pantalla")
	bool bPauseGameOnLevelUp = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Mejoras|Pantalla")
	int32 WidgetZOrder = 50;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	// Veces que se ha tomado cada mejora
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Mejoras")
	TMap<TObjectPtr<UMegaUpgradeData>, int32> UpgradeLevels;

private:
	UFUNCTION()
	void HandleLevelUp(UMegaLevelComponent* LevelComponent, int32 NewLevel);

	// Al morir: vacía la cola, cierra la pantalla y deshace nuestra pausa para que
	// la secuencia de muerte (animación, cámara lenta) pueda reproducirse
	UFUNCTION()
	void HandleOwnerDeath(UMegaHealthComponent* HealthComponent, AActor* Killer);

	bool IsOwnerDead() const;

	// Victoria o derrota (UMegaRunSubsystem): ya no se abren pantallas de mejoras
	bool IsRunOver() const;

	// Muestra el siguiente nivel en cola, o cierra la pantalla si no queda ninguno
	void ShowNextLevelUp();
	bool OpenScreen();
	// Quita el widget, restaura entrada de juego y ratón, y deshace solo la pausa que pusimos nosotros
	void CloseScreen();

	APlayerController* GetOwnerPlayerController() const;
	UMegaWeaponComponent* GetWeaponComponent() const;

	// Niveles alcanzados pendientes de elegir mejora (el primero es el que se muestra)
	TArray<int32> PendingLevels;

	UPROPERTY()
	TArray<FMegaUpgradeOption> CurrentOptions;

	UPROPERTY()
	TObjectPtr<UMegaLevelUpWidget> LevelUpWidget;

	// Controlador al que se le cambió la entrada al abrir: al cerrar se restaura en él
	// aunque el personaje ya no lo tenga (destruido o sin poseer)
	TWeakObjectPtr<APlayerController> ScreenController;

	bool bScreenOpen = false;
	// true mientras ShowNextLevelUp recorre la cola: los niveles nuevos solo se añaden
	bool bProcessingQueue = false;
	bool bPausedByUs = false;
	bool bSavedShowMouseCursor = false;
};
