#pragma once

#include "CoreMinimal.h"
#include "MegaWeaponInstance.h"
#include "MegaMeleeTypes.h"
#include "MegaMeleeWeaponInstance.generated.h"

/**
 * Instancia en partida de un UMegaMeleeWeaponData.
 * Busca enemigos con un overlap de esfera (canal Enemy, no recorre actores) y se queda con
 * los que caen dentro del arco; a todos ellos les aplica BaseDamage por la vía común de daño.
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaMeleeWeaponInstance : public UMegaWeaponInstance
{
	GENERATED_BODY()

public:
	virtual void InitializeFromData(UMegaWeaponData* InData) override;
	virtual bool GetStatValue(EMegaWeaponStat Stat, float& OutValue) const override;
	virtual bool SetStatValue(EMegaWeaponStat Stat, float NewValue) override;
	virtual bool ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const override;

	// Hacia dónde mira el arco ahora mismo (yaw del jugador o la orientación fija del mundo)
	UFUNCTION(BlueprintPure, Category = "Mega|Arma|Cuerpo a cuerpo")
	FRotator GetArcRotation() const;

	// true si Location está dentro del radio y del arco (en el plano horizontal)
	UFUNCTION(BlueprintPure, Category = "Mega|Arma|Cuerpo a cuerpo")
	bool IsLocationInArc(FVector Location) const;

	// Enemigos dañables dentro del radio y del arco ahora mismo
	UFUNCTION(BlueprintCallable, Category = "Mega|Arma|Cuerpo a cuerpo")
	TArray<AActor*> FindActorsInArc() const;

	// ---------- Estadísticas copiadas del asset (las mejoras cambian estas) ----------

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Cuerpo a cuerpo")
	float Radius = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Cuerpo a cuerpo")
	EMegaMeleeArcDirection ArcDirection = EMegaMeleeArcDirection::Front;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Cuerpo a cuerpo")
	float ArcAngle = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Cuerpo a cuerpo")
	bool bRotatesWithPlayer = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Cuerpo a cuerpo")
	float FixedWorldYaw = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Arma|Depuración")
	bool bDebugDrawArc = false;

protected:
	// Solo ataca si hay al menos un enemigo en el área (si no, espera cargada)
	virtual AActor* SelectTarget(AActor* SharedNearestTarget) override;
	virtual bool Fire(AActor* Target) override;
	virtual void UpdateWeapon(float DeltaSeconds) override;

private:
	FVector GetArcCenter() const;
	bool IsArcFullCircle() const;
	void DrawDebugArc(bool bJustAttacked) const;

	// Espera antes de volver a mirar el área si la última vez estaba vacía
	float TimeUntilAreaCheck = 0.f;
	// Momento del último golpe (para el destello rojo del modo depuración)
	double LastAttackTime = -1000.0;
};
