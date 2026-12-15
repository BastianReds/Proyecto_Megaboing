#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MegaMeleeTypes.h"
#include "MegaWeaponComponent.generated.h"

class UMegaWeaponData;
class UMegaWeaponInstance;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMegaOnWeaponAdded, UMegaWeaponInstance*, Weapon);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FMegaOnWeaponFired, UMegaWeaponInstance*, Weapon, AActor*, Target, FVector, MuzzleLocation);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FMegaOnMeleeAttack, const FMegaMeleeAttackInfo&, AttackInfo);

/**
 * Armas equipadas del jugador. Cada arma (UMegaWeaponInstance) tiene su propio cooldown
 * y ataca sola al enemigo vivo más cercano que esté dentro de su rango.
 * El objetivo se busca en UMegaEnemySubsystem cada TargetRefreshInterval segundos,
 * no cada frame ni recorriendo todos los actores.
 */
UCLASS(ClassGroup = (Mega), meta = (BlueprintSpawnableComponent))
class PROYECTO_MEGABOING_API UMegaWeaponComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMegaWeaponComponent();

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/**
	 * Equipa un arma creando su instancia (copia de las estadísticas del asset).
	 * Si ya estaba equipada devuelve la instancia existente (más adelante: subir de nivel).
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|Armas")
	UMegaWeaponInstance* AddWeapon(UMegaWeaponData* WeaponData);

	UFUNCTION(BlueprintCallable, Category = "Mega|Armas")
	bool RemoveWeapon(UMegaWeaponData* WeaponData);

	// Instancia equipada de ese asset, o nullptr
	UFUNCTION(BlueprintPure, Category = "Mega|Armas")
	UMegaWeaponInstance* FindWeapon(const UMegaWeaponData* WeaponData) const;

	UFUNCTION(BlueprintPure, Category = "Mega|Armas")
	TArray<UMegaWeaponInstance*> GetEquippedWeapons() const { return ObjectPtrDecay(EquippedWeapons); }

	// Punto desde el que salen los proyectiles
	UFUNCTION(BlueprintPure, Category = "Mega|Armas")
	FVector GetMuzzleLocation() const;

	// Hacia dónde mira el jugador (solo yaw): la rotación de la cámara/mouse si tiene controlador
	UFUNCTION(BlueprintPure, Category = "Mega|Armas")
	FRotator GetAimRotation() const;

	// Rango de un arma limitado por MaxTargetRange (si está activo)
	UFUNCTION(BlueprintPure, Category = "Mega|Armas")
	float GetEffectiveRange(float WeaponRange) const;

	// Objetivo actual (enemigo vivo más cercano en la última búsqueda)
	UFUNCTION(BlueprintPure, Category = "Mega|Armas")
	AActor* GetCurrentTarget() const { return CurrentTarget.Get(); }

	// Lo llaman las armas al atacar
	void NotifyWeaponFired(UMegaWeaponInstance* Weapon, AActor* Target, const FVector& MuzzleLocation);

	// Lo llaman las armas cuerpo a cuerpo al golpear
	void NotifyMeleeAttack(const FMegaMeleeAttackInfo& AttackInfo);

	// Cada golpe cuerpo a cuerpo (área, dirección, enemigos alcanzados). El personaje lo
	// reenvía a su evento "On Melee Attack" para animación y VFX
	UPROPERTY(BlueprintAssignable, Category = "Mega|Armas")
	FMegaOnMeleeAttack OnMeleeAttack;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Armas")
	FMegaOnWeaponAdded OnWeaponAdded;

	// Cada vez que un arma ataca (para efectos generales en el Blueprint del personaje)
	UPROPERTY(BlueprintAssignable, Category = "Mega|Armas")
	FMegaOnWeaponFired OnWeaponFired;

	// Armas con las que empieza la partida
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Armas")
	TArray<TObjectPtr<UMegaWeaponData>> StartingWeapons;

	// false = las armas no disparan (también se paran solas si el dueño muere)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Armas")
	bool bWeaponsEnabled = true;

	// Cada cuántos segundos se busca de nuevo el enemigo más cercano
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Armas", meta = (ClampMin = "0.0"))
	float TargetRefreshInterval = 0.1f;

	// Rango máximo de búsqueda de objetivo (cm), además del rango de cada arma. 0 = sin límite extra
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Armas", meta = (ClampMin = "0.0"))
	float MaxTargetRange = 0.f;

	// Socket de la malla del personaje desde el que se dispara. Vacío = se usa MuzzleOffset
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Armas")
	FName MuzzleSocketName = NAME_None;

	// Punto de disparo relativo al actor (cm, en su espacio local) si no hay socket
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Armas")
	FVector MuzzleOffset = FVector(40.f, 0.f, 30.f);

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Armas")
	TArray<TObjectPtr<UMegaWeaponInstance>> EquippedWeapons;

private:
	void RefreshTarget();
	bool IsOwnerDead() const;

	TWeakObjectPtr<AActor> CurrentTarget;
	float TimeUntilTargetRefresh = 0.f;
};
