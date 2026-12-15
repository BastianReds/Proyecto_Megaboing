#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MegaXPGem.generated.h"

/**
 * Gema de XP. No hace tick ni tiene colisión: UMegaXPSubsystem las mueve,
 * las recoge y las fusiona todas de forma centralizada, y las reutiliza con un pool.
 * Crea un Blueprint hijo y añádele la malla / efectos.
 */
UCLASS(Abstract, Blueprintable)
class PROYECTO_MEGABOING_API AMegaXPGem : public AActor
{
	GENERATED_BODY()

	friend class UMegaXPSubsystem;

public:
	AMegaXPGem();

	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	float GetXPValue() const { return XPValue; }

	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	bool IsMagnetized() const { return bMagnetized; }

protected:
	virtual void BeginPlay() override;

	// Al aparecer o al fusionarse: cambia aquí el tamaño o color según el valor
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|XP", meta = (DisplayName = "On XP Value Changed"))
	void ReceiveXPValueChanged(float NewValue, bool bFromMerge);

	// Empieza a volar hacia el jugador
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|XP", meta = (DisplayName = "On Magnet Started"))
	void ReceiveMagnetStarted();

	// El jugador la recoge (justo antes de ocultarse: sonido, partículas...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|XP", meta = (DisplayName = "On Collected"))
	void ReceiveCollected(float Value);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<USceneComponent> Root;

private:
	// ---------- Uso exclusivo de UMegaXPSubsystem ----------
	void ActivateGem(const FVector& Location, float Value);
	void DeactivateGem();
	void AddXPValue(float Extra);
	void StartMagnet(float InitialSpeed);
	void NotifyCollected();

	UPROPERTY(VisibleInstanceOnly, Category = "Mega|XP")
	float XPValue = 0.f;

	UPROPERTY(VisibleInstanceOnly, Category = "Mega|XP")
	bool bMagnetized = false;

	// Velocidad actual hacia el jugador (cm/s)
	float MagnetSpeed = 0.f;
};
