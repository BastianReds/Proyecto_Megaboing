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
	UMegaEnemyData* GetEnemyData() const { return EnemyData; }

	// Muerto o guardado en el pool (en ambos casos no cuenta como objetivo ni hace daño)
	UFUNCTION(BlueprintPure, Category = "Mega|Enemigo")
	bool IsDead() const;

	// ---------- Pool (solo lo usa UMegaEnemyPoolSubsystem) ----------

	// Lo marca como gestionado por el pool: al morir vuelve al pool en vez de destruirse
	void MarkAsPooled() { bPooled = true; }

	// Lo saca del pool: lo coloca, reinicia vida, estado y velocidad, y lo vuelve a activar
	void ActivateFromPool(const FVector& Location, const FRotator& Rotation, UMegaEnemyData* NewEnemyData,
		float InHealthMultiplier, float InDamageMultiplier);

	// Lo apaga (sin tick, sin colisión, oculto) para guardarlo en el pool
	void DeactivateToPool();

	UFUNCTION(BlueprintPure, Category = "Mega|Enemigo")
	bool IsInPool() const { return bInPool; }

	// IMegaDamageable: todo el daño al enemigo entra por aquí
	virtual float ReceiveMegaDamage_Implementation(float Amount, AActor* DamageCauser) override;

	// IMegaDamageSource: daño que hace al tocar al jugador (0 si está muerto)
	virtual float GetContactDamage_Implementation() const override;

protected:
	virtual void BeginPlay() override;

	// Para efectos de muerte en Blueprint (animación, partículas, sonido, soltar XP...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Enemigo", meta = (DisplayName = "On Enemy Died"))
	void ReceiveEnemyDied(AActor* Killer);

	// Al reaparecer desde el pool: reinicia aquí lo visual (animación de muerte, materiales, efectos...)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Enemigo", meta = (DisplayName = "On Enemy Activated"))
	void ReceiveEnemyActivated();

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

	// Multiplicadores de la oleada (los fija el spawner al aparecer; 1 = valores del Data Asset)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Enemigo")
	float HealthMultiplier = 1.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Enemigo")
	float DamageMultiplier = 1.f;

private:
	UFUNCTION()
	void HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer);

	// Hace que todos los componentes con colisión del enemigo ignoren el canal Camera
	void IgnoreCameraCollision();

	// Jugador al que persigue (se busca de nuevo si deja de ser válido)
	TWeakObjectPtr<APawn> TargetPawn;

	// Tras la animación de muerte, vuelve al pool
	void ReturnToPool();

	bool bPooled = false;
	bool bInPool = false;

	// Colisión original de la cápsula (la muerte la apaga y al reutilizarlo se restaura)
	ECollisionEnabled::Type DefaultCapsuleCollision = ECollisionEnabled::QueryAndPhysics;

	// Componentes con tick que se pausaron al guardarlo en el pool
	TArray<TWeakObjectPtr<UActorComponent>> PausedTickComponents;

	FTimerHandle ReturnToPoolTimer;
};
