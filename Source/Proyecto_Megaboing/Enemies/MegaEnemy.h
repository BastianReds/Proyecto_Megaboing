#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/MegaDamageInterfaces.h"
#include "MegaEnemy.generated.h"

class UMegaEnemyData;
class UMegaHealthComponent;

/**
 * Enemigo básico: persigue al jugador en línea recta, tiene vida y muere al llegar a 0.
 * - Lee vida, velocidad y daño de contacto de un UMegaEnemyData.
 * - Hace daño por contacto (IMegaDamageSource): el jugador lo recibe al solaparse con él.
 * - Recibe daño por la vía común (IMegaDamageable / UMegaDamageLibrary).
 */
UCLASS()
class PROYECTO_MEGABOING_API AMegaEnemy : public ACharacter, public IMegaDamageable, public IMegaDamageSource
{
	GENERATED_BODY()

public:
	AMegaEnemy();

	virtual void Tick(float DeltaSeconds) override;

	// Vuelve a aplicar los valores del Data Asset (útil si se cambia el tipo al aparecer)
	UFUNCTION(BlueprintCallable, Category = "Mega|Enemigo")
	void ApplyEnemyData();

	UFUNCTION(BlueprintPure, Category = "Mega|Enemigo")
	UMegaHealthComponent* GetHealthComponent() const { return HealthComponent; }

	UFUNCTION(BlueprintPure, Category = "Mega|Enemigo")
	bool IsDead() const;

	// IMegaDamageable: todo el daño al enemigo entra por aquí
	virtual float ReceiveMegaDamage_Implementation(float Amount, AActor* DamageCauser) override;

	// IMegaDamageSource: daño que hace al tocar al jugador (0 si está muerto)
	virtual float GetContactDamage_Implementation() const override;

protected:
	virtual void BeginPlay() override;

	// Para efectos de muerte en Blueprint (animación, partículas, sonido, soltar XP...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Enemigo", meta = (DisplayName = "On Enemy Died"))
	void ReceiveEnemyDied(AActor* Killer);

	// ---------- Componentes ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<UMegaHealthComponent> HealthComponent;

	// ---------- Datos ----------

	// Data Asset con los valores de este enemigo (vida, velocidad, daño de contacto)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Enemigo")
	TObjectPtr<UMegaEnemyData> EnemyData;

	// A esta distancia horizontal del jugador deja de empujar hacia él (cm), para no atravesarlo y volver
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Enemigo", meta = (ClampMin = "0.0"))
	float ChaseStopDistance = 60.f;

	// Segundos que el cuerpo sigue en escena tras morir (para animación o efectos). 0 = desaparece al instante
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Enemigo", meta = (ClampMin = "0.0"))
	float DeathDestroyDelay = 2.f;

private:
	UFUNCTION()
	void HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer);

	// Hace que todos los componentes con colisión del enemigo ignoren el canal Camera
	void IgnoreCameraCollision();

	// Jugador al que persigue (se busca de nuevo si deja de ser válido)
	TWeakObjectPtr<APawn> TargetPawn;
};
