#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MegaHealthComponent.generated.h"

class UMegaHealthComponent;

// Se lanza cada vez que la vida cambia (daño o curación). Delta es negativo con daño.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FMegaOnHealthChanged,
	UMegaHealthComponent*, HealthComponent, float, NewHealth, float, MaxHealth, float, Delta, AActor*, DamageCauser);

// Se lanza una sola vez, cuando la vida llega a 0
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMegaOnDeath,
	UMegaHealthComponent*, HealthComponent, AActor*, Killer);

/**
 * Vida de un actor: vida actual/máxima, ventana de invulnerabilidad tras recibir daño
 * y eventos de "vida cambió" y "murió".
 */
UCLASS(ClassGroup = (Mega), meta = (BlueprintSpawnableComponent))
class PROYECTO_MEGABOING_API UMegaHealthComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMegaHealthComponent();

	// Fija la vida máxima y rellena la vida actual (se llama al aplicar el Data Asset del personaje)
	UFUNCTION(BlueprintCallable, Category = "Mega|Vida")
	void InitializeHealth(float NewMaxHealth);

	/**
	 * Aplica daño respetando la invulnerabilidad y la muerte.
	 * Devuelve el daño realmente aplicado (0 si se ignoró).
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|Vida")
	float ApplyDamage(float Amount, AActor* DamageCauser);

	/**
	 * Cambia la vida máxima en partida sin rellenar la vida (para mejoras).
	 * Si bHealIncrease y la máxima sube, la vida actual sube lo mismo; si baja, se recorta.
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|Vida")
	void SetMaxHealth(float NewMaxHealth, bool bHealIncrease = true);

	// Cura sin pasar de la vida máxima. Devuelve lo realmente curado.
	UFUNCTION(BlueprintCallable, Category = "Mega|Vida")
	float Heal(float Amount);

	UFUNCTION(BlueprintPure, Category = "Mega|Vida")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "Mega|Vida")
	float GetMaxHealth() const { return MaxHealth; }

	// Vida entre 0 y 1, útil para barras de vida
	UFUNCTION(BlueprintPure, Category = "Mega|Vida")
	float GetHealthPercent() const { return MaxHealth > 0.f ? CurrentHealth / MaxHealth : 0.f; }

	UFUNCTION(BlueprintPure, Category = "Mega|Vida")
	bool IsDead() const { return bIsDead; }

	UFUNCTION(BlueprintPure, Category = "Mega|Vida")
	bool IsInvulnerable() const;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Vida")
	FMegaOnHealthChanged OnHealthChanged;

	UPROPERTY(BlueprintAssignable, Category = "Mega|Vida")
	FMegaOnDeath OnDeath;

	// Segundos sin recibir daño después de un golpe. 0 = sin invulnerabilidad
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Vida", meta = (ClampMin = "0.0"))
	float InvulnerabilityDuration = 0.6f;

protected:
	virtual void BeginPlay() override;

	// Vida máxima actual. No se edita aquí: la fija InitializeHealth (el personaje usa el MaxHealth
	// de su Data Asset). 100 es solo el valor de reserva si nadie la inicializa.
	// Visible solo en partida (solo lectura) para depurar.
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Vida")
	float MaxHealth = 100.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Vida")
	float CurrentHealth = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Vida")
	bool bIsDead = false;

private:
	// Momento (tiempo del mundo) hasta el que se ignora el daño
	double InvulnerableUntil = 0.0;
};
