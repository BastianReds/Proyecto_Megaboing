#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/MegaDamageInterfaces.h"
#include "MegaEnemy.generated.h"

class UMegaEnemyData;
class UMegaHealthComponent;

/**
 * Enemigo básico: persigue al jugador en línea recta, tiene vida y muere al llegar a 0.
 * - Lee estadísticas, arte y tamaño de un UMegaEnemyData (su tipo).
 * - El arte (malla, materiales, Anim BP, escala, cápsula) se asigna UNA vez al crearlo;
 *   al reutilizarlo desde el pool solo se reinician vida, estado y velocidad.
 * - Variaciones sin instancias dinámicas de material: Custom Primitive Data en la malla
 *   (tinte en TintPrimitiveDataIndex..+3, parpadeo de daño en HitFlashPrimitiveDataIndex).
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

	// Por debajo del KillZ del nivel: como en HandleFellOut (sin esto, un enemigo del pool se destruiría)
	virtual void FellOutOfWorld(const UDamageType& DmgType) override;

	// Vuelve a aplicar todo el Data Asset (arte, tamaño y estadísticas). Cambiar el arte no es
	// barato: el juego solo lo hace al crear el actor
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

	// Tipo cuyo arte (malla, materiales, cápsula) lleva este actor. El pool lo usa para devolverlo
	// a su pool aunque un Blueprint cambie EnemyData después. nullptr = aún no se ha aplicado
	UMegaEnemyData* GetVisualsType() const { return VisualsType; }

	// Fija su tipo antes de terminar de crearlo (spawn diferido). El tipo no cambia después
	// Se guarda también aparte: el construction script del Blueprint puede cambiar EnemyData antes del BeginPlay
	void SetEnemyDataBeforeSpawn(UMegaEnemyData* InEnemyData) { EnemyData = InEnemyData; PoolType = InEnemyData; }

	// Lo saca del pool: lo coloca, reinicia vida, estado y velocidad, y lo vuelve a activar (sin tocar el arte)
	void ActivateFromPool(const FVector& Location, const FRotator& Rotation, float InHealthMultiplier, float InDamageMultiplier);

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

	// Al morir: efectos en Blueprint (animación, partículas, sonido...). La gema de XP ya la suelta C++
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Enemigo", meta = (DisplayName = "On Enemy Died"))
	void ReceiveEnemyDied(AActor* Killer);

	// Al aparecer (cada vez que sale del pool, o al empezar si está colocado en el nivel):
	// efectos de aparición y reiniciar lo visual que dejó la muerte anterior
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Enemigo", meta = (DisplayName = "On Enemy Spawned"))
	void ReceiveEnemyActivated();

	// ---------- Componentes ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<UMegaHealthComponent> HealthComponent;

	// ---------- Datos ----------

	// Tipo de enemigo. Los del pool lo reciben del spawner; uno colocado a mano usa el que tenga aquí
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Enemigo")
	TObjectPtr<UMegaEnemyData> EnemyData;

	// A esta distancia horizontal del jugador deja de empujar hacia él (cm), para no atravesarlo y volver
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Enemigo", meta = (ClampMin = "0.0"))
	float ChaseStopDistance = 60.f;

	// Segundos que el cuerpo sigue en escena tras morir (para animación o efectos). 0 = desaparece al instante
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Enemigo", meta = (ClampMin = "0.0"))
	float DeathDestroyDelay = 2.f;

	// Segundos seguidos cayendo tras los que se da por caído fuera del escenario: vuelve al pool
	// (o se destruye si se colocó a mano) sin soltar XP. 0 = nunca. 5 s de caída libre son unos 120 m
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Enemigo", meta = (ClampMin = "0.0", Units = "s"))
	float MaxFallTime = 5.f;

	// Multiplicadores de la oleada (los fija el spawner al aparecer; 1 = valores del Data Asset)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Enemigo")
	float HealthMultiplier = 1.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Enemigo")
	float DamageMultiplier = 1.f;

	// ---------- Custom Primitive Data (sin instancias dinámicas de material) ----------

	// Primer índice del tinte (usa 4 seguidos: R, G, B, A). -1 = no escribir tinte.
	// En el material: Vector Parameter con "Use Custom Primitive Data" y este índice
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Material", meta = (ClampMin = "-1"))
	int32 TintPrimitiveDataIndex = 0;

	// Índice del parpadeo al recibir daño (1 = acaba de recibir daño, 0 = normal). -1 = desactivado.
	// En el material: Scalar Parameter con "Use Custom Primitive Data" y este índice
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Material", meta = (ClampMin = "-1"))
	int32 HitFlashPrimitiveDataIndex = 4;

	// Segundos que dura el parpadeo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Material", meta = (ClampMin = "0.0", Units = "s"))
	float HitFlashDuration = 0.1f;

private:
	UFUNCTION()
	void HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer);

	// Hace que todos los componentes con colisión del enemigo ignoren el canal Camera
	void IgnoreCameraCollision();

	// Malla, materiales, Anim BP, escala, offset y cápsula del Data Asset (solo al crearlo)
	void ApplyEnemyVisuals();

	// Vida (con multiplicador) y velocidad del Data Asset (cada vez que aparece)
	void ApplyEnemyStats();

	// Tinte (con variación al azar) y parpadeo a 0, por Custom Primitive Data
	void ResetPrimitiveData();

	// Vuelve a la cápsula, malla, materiales, Anim BP y transform de malla del Blueprint de su clase
	void ResetVisualsToClassDefaults();

	void StartHitFlash();
	void EndHitFlash();

	// Jugador al que persigue (se busca de nuevo si deja de ser válido)
	TWeakObjectPtr<APawn> TargetPawn;

	// Tras la animación de muerte, vuelve al pool
	void ReturnToPool();

	// Se salió del escenario: al pool (o destruido si se colocó a mano), sin muerte ni XP
	void HandleFellOut();

	// Segundos seguidos en caída (ver MaxFallTime)
	float FallingTime = 0.f;

	// Tipo con el que se aplicó el arte (ver GetVisualsType)
	UPROPERTY(Transient)
	TObjectPtr<UMegaEnemyData> VisualsType;

	// Tipo con el que lo creó el pool (ver SetEnemyDataBeforeSpawn)
	UPROPERTY(Transient)
	TObjectPtr<UMegaEnemyData> PoolType;

	bool bPooled = false;
	bool bInPool = false;

	// Colisión original de la cápsula (la muerte la apaga y al reutilizarlo se restaura)
	ECollisionEnabled::Type DefaultCapsuleCollision = ECollisionEnabled::QueryAndPhysics;

	// Componentes con tick que se pausaron al guardarlo en el pool
	TArray<TWeakObjectPtr<UActorComponent>> PausedTickComponents;

	FTimerHandle ReturnToPoolTimer;
	FTimerHandle HitFlashTimer;
};
