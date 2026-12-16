#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MegaWeaponData.h"
#include "Upgrades/MegaUpgradeTypes.h"
#include "MegaWeaponInstance.generated.h"

class UMegaWeaponComponent;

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
	 * Avanza el cooldown y, si toca, elige objetivo y ataca.
	 * SharedNearestTarget es el enemigo más cercano que ya buscó el componente (lo usan las
	 * armas con dirección "Cualquiera"); las que apuntan a un cono buscan el suyo.
	 * Si no hay objetivo, el arma queda cargada y dispara en cuanto aparezca uno.
	 */
	void TickWeapon(float DeltaSeconds, AActor* SharedNearestTarget);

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

	// true si la dirección horizontal Direction cae dentro de la zona de apuntado del arma
	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	bool IsDirectionInAimZone(FVector Direction) const;

	virtual UWorld* GetWorld() const override;

	// ---------- Mejoras ----------

	// true si este tipo de arma tiene esa estadística (p. ej. el cuerpo a cuerpo no tiene Perforación)
	UFUNCTION(BlueprintPure, Category = "Mega|Arma|Mejoras")
	bool SupportsStat(EMegaWeaponStat Stat) const;

	// Valor actual de una estadística en esta instancia (0 si no la tiene). Útil para la UI
	UFUNCTION(BlueprintPure, Category = "Mega|Arma|Mejoras", meta = (DisplayName = "Get Stat Value"))
	float GetStatValueForUI(EMegaWeaponStat Stat) const;

	// Aplica un modificador a esta instancia (nunca al Data Asset). Devuelve false si no tiene la estadística
	UFUNCTION(BlueprintCallable, Category = "Mega|Arma|Mejoras")
	bool ApplyStatModifier(EMegaWeaponStat Stat, const FMegaModifier& Modifier);

	// Lee una estadística; false si este tipo de arma no la tiene. Las clases hijas añaden las suyas
	virtual bool GetStatValue(EMegaWeaponStat Stat, float& OutValue) const;

	// Escribe una estadística (limitándola a valores válidos); false si no la tiene
	virtual bool SetStatValue(EMegaWeaponStat Stat, float NewValue);

	// Limita InOutValue a lo que la estadística puede valer de verdad (lo que guardaría SetStatValue
	// y lo que el arma usa al atacar). false si este tipo de arma no tiene la estadística
	virtual bool ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const;

	// true si aplicar el modificador cambiaría de verdad la estadística (ya con sus límites)
	UFUNCTION(BlueprintPure, Category = "Mega|Arma|Mejoras")
	bool WouldModifierChange(EMegaWeaponStat Stat, const FMegaModifier& Modifier) const;

	// Tiempo mínimo entre ataques: evita que un valor 0 cuelgue el bucle de ataques
	static constexpr float MinCooldown = 0.01f;

	// ---------- Estadísticas copiadas del asset (las mejoras cambian estas) ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	float Range = 1500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	EMegaWeaponAimDirection AimDirection = EMegaWeaponAimDirection::Any;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	float AimConeAngle = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	float BaseDamage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma")
	float AttackInterval = 1.f;

protected:
	// Hace un ataque contra Target. Devuelve true si atacó (consume el cooldown)
	virtual bool Fire(AActor* Target);

	// Se llama cada frame antes del cooldown (p. ej. para soltar los disparos pendientes de una ráfaga)
	virtual void UpdateWeapon(float DeltaSeconds) {}

	// Objetivo para el próximo ataque, o nullptr (el arma espera cargada)
	virtual AActor* SelectTarget(AActor* SharedNearestTarget);

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Arma")
	TObjectPtr<UMegaWeaponData> WeaponData;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Arma")
	float CooldownRemaining = 0.f;

	/**
	 * Estadísticas enteras (proyectiles, perforación...): las mejoras trabajan sobre un valor decimal
	 * acumulado y el entero es su redondeo. Así 1 x1.2 x1.2 x1.2 llega a 2 en vez de quedarse en 1.
	 * Si alguien cambió el entero por otra vía (Blueprint), se toma el entero como nuevo punto de partida.
	 */
	float GetIntStatValue(EMegaWeaponStat Stat, int32 IntValue) const;
	int32 SetIntStatValue(EMegaWeaponStat Stat, float NewValue, int32 MinValue);

private:
	TMap<EMegaWeaponStat, float> IntStatAccumulators;

	// Espera antes de volver a buscar en el cono si la última búsqueda no encontró a nadie
	float TimeUntilConeSearch = 0.f;
};
