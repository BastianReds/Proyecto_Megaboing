#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MegaWeaponInstance.generated.h"

class UMegaWeaponComponent;
class UMegaWeaponData;

/**
 * Un arma equipada en partida. Al crearse copia las estadísticas de su Data Asset;
 * las mejoras modifican estas copias (nunca el asset). Cada instancia lleva su propio cooldown.
 * La crea y la hace avanzar UMegaWeaponComponent.
 */
UCLASS(Abstract, BlueprintType)
class PROYECTO_MEGABOING_API UMegaWeaponInstance : public UObject
{
	GENERATED_BODY()

public:
	// Copia las estadísticas del asset. Las clases hijas copian además las suyas
	virtual void InitializeFromData(UMegaWeaponData* InData);

	/**
	 * Avanza el cooldown y, si toca y Target está dentro del rango, ataca.
	 * Si no hay objetivo, el arma queda cargada y dispara en cuanto aparezca uno.
	 */
	void TickWeapon(float DeltaSeconds, AActor* Target);

	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	UMegaWeaponData* GetWeaponData() const { return WeaponData; }

	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	UMegaWeaponComponent* GetWeaponComponent() const;

	// Segundos entre ataques con las estadísticas actuales de la instancia
	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	virtual float GetCooldownDuration() const;

	// Daño por segundo con las estadísticas actuales (ya mejoradas) de la instancia
	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	virtual float GetDamagePerSecond() const;

	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	float GetCooldownRemaining() const { return CooldownRemaining; }

	// Pone el arma lista para atacar ya
	UFUNCTION(BlueprintCallable, Category = "Mega|Arma")
	void ResetCooldown() { CooldownRemaining = 0.f; }

	virtual UWorld* GetWorld() const override;

	// ---------- Estadísticas copiadas del asset (las mejoras cambian estas) ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	float Range = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	float BaseDamage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	float AttackInterval = 1.f;

protected:
	// Hace un ataque contra Target. Devuelve true si atacó (consume el cooldown)
	virtual bool Fire(AActor* Target);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Arma")
	TObjectPtr<UMegaWeaponData> WeaponData;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Arma")
	float CooldownRemaining = 0.f;
};
