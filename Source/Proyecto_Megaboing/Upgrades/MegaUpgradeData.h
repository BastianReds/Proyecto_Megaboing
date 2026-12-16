#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "MegaUpgradeTypes.h"
#include "MegaUpgradeData.generated.h"

class UMegaWeaponData;
class UTexture2D;

/**
 * Una mejora que se puede elegir al subir de nivel.
 * Es solo lectura en partida: al aplicarse cambia la instancia del arma o las estadísticas
 * del jugador en ejecución, NUNCA este asset ni el Data Asset del arma o del personaje.
 * Para que aparezca, añádela a "Available Upgrades" del componente de mejoras del jugador.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaUpgradeData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora", meta = (MultiLine = "true"))
	FText Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora")
	TObjectPtr<UTexture2D> Icon;

	// Rareza: su peso de aparición está en "Rarity Weights" del componente de mejoras
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Aparición")
	EMegaUpgradeRarity Rarity = EMegaUpgradeRarity::Common;

	// Multiplica el peso de la rareza solo para esta mejora (2 = el doble de probable, 0 = nunca sale)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Aparición", meta = (ClampMin = "0.0"))
	float WeightMultiplier = 1.f;

	// Cuántas veces se puede tomar en una partida. Arma nueva: siempre 1 en la práctica
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Aparición", meta = (ClampMin = "1"))
	int32 MaxLevel = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Efecto")
	EMegaUpgradeType Type = EMegaUpgradeType::PlayerStat;

	// (a) Estadísticas del jugador que cambia cada vez que se toma
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Efecto",
		meta = (EditCondition = "Type == EMegaUpgradeType::PlayerStat", EditConditionHides))
	TArray<FMegaPlayerStatModifier> PlayerModifiers;

	// (b) Arma que se equipa. No se ofrece si ya está equipada
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Efecto",
		meta = (EditCondition = "Type == EMegaUpgradeType::NewWeapon", EditConditionHides))
	TObjectPtr<UMegaWeaponData> WeaponToGive;

	// (c) Arma que mejora. Solo se ofrece si está equipada
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Efecto",
		meta = (EditCondition = "Type == EMegaUpgradeType::WeaponUpgrade", EditConditionHides))
	TObjectPtr<UMegaWeaponData> TargetWeapon;

	// (c) Estadísticas de esa arma que cambia cada vez que se toma
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mejora|Efecto",
		meta = (EditCondition = "Type == EMegaUpgradeType::WeaponUpgrade", EditConditionHides))
	TArray<FMegaWeaponStatModifier> WeaponModifiers;

	// Arma relacionada (la que da o la que mejora), útil para mostrar su ícono en la UI
	UFUNCTION(BlueprintPure, Category = "Mega|Mejoras")
	UMegaWeaponData* GetRelatedWeapon() const;
};
