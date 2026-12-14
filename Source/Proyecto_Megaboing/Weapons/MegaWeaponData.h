#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MegaWeaponData.generated.h"

class UMegaWeaponInstance;
class UTexture2D;

/**
 * Datos base de un arma (abstracta: crea assets de una clase hija, p. ej. UMegaProjectileWeaponData).
 * Los valores del asset NUNCA se modifican en partida: al equipar el arma se copian a un
 * UMegaWeaponInstance, y las mejoras cambian esa instancia.
 */
UCLASS(Abstract, BlueprintType)
class PROYECTO_MEGABOING_API UMegaWeaponData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UMegaWeaponData();

	// Nombre que se muestra en menús / HUD
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma")
	FText DisplayName;

	// Ícono para el HUD y la pantalla de mejoras
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma")
	TObjectPtr<UTexture2D> Icon;

	// Distancia máxima (cm) a la que el arma elige objetivo y dispara
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma", meta = (ClampMin = "0.0"))
	float Range = 1500.f;

	// Daño por ataque. Las armas de proyectiles no lo usan (tienen su propio "daño por proyectil")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma",
		meta = (ClampMin = "0.0", EditCondition = "bUsesBaseAttackStats", EditConditionHides, HideEditConditionToggle))
	float BaseDamage = 10.f;

	// Segundos entre ataques. Las armas de proyectiles no lo usan (tienen "disparos por segundo")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arma",
		meta = (ClampMin = "0.01", EditCondition = "bUsesBaseAttackStats", EditConditionHides, HideEditConditionToggle))
	float AttackInterval = 1.f;

	// Daño por segundo teórico, para comparar armas. Ver GetDamagePerSecond
	UFUNCTION(BlueprintPure, Category = "Mega|Arma")
	virtual float GetDamagePerSecond() const;

	// Clase de instancia que se crea al equipar este arma
	virtual TSubclassOf<UMegaWeaponInstance> GetInstanceClass() const;

	virtual void PostLoad() override;
#if WITH_EDITOR
	virtual void PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent) override;
#endif

protected:
	// Solo lectura en el editor: se recalcula al cambiar cualquier valor
	UPROPERTY(VisibleAnywhere, Transient, Category = "Arma|Comparación", meta = (DisplayName = "Daño por segundo (calculado)"))
	float DamagePerSecondPreview = 0.f;

	// Las clases hijas que tienen su propio daño/cadencia lo ponen a false para ocultar BaseDamage y AttackInterval
	UPROPERTY()
	bool bUsesBaseAttackStats = true;

	void UpdateDamagePerSecondPreview();
};
