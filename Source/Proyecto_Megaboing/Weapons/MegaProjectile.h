#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "MegaProjectile.generated.h"

class UMegaWeaponInstance;
class USphereComponent;

// Valores con los que sale un proyectil (los rellena el arma al disparar)
USTRUCT(BlueprintType)
struct FMegaProjectileLaunchParams
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Proyectil")
	float Speed = 2000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Proyectil")
	float Lifetime = 1.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Proyectil")
	float Damage = 10.f;

	// Enemigos que atraviesa además del primero
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Proyectil")
	int32 Pierce = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Proyectil")
	TObjectPtr<UMegaWeaponInstance> SourceWeapon;

	// true solo en el primer proyectil de cada disparo (para que el sonido de disparo suene una vez)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Proyectil")
	bool bFirstOfShot = true;
};

/**
 * Proyectil del jugador. Avanza en línea recta, daña a los enemigos por la vía común
 * (UMegaDamageLibrary) y vuelve al pool (UMegaProjectilePoolSubsystem) en vez de destruirse.
 * - Colisión: perfil "MegaPlayerProjectile" (solapa con Enemy, choca con el mundo, ignora Pawn).
 * - Abstracta: la clase C++ no tiene malla (sería invisible), así que siempre se usa un Blueprint hijo
 *   con su malla / VFX, y los eventos On Projectile ... para efectos.
 *   Cualquier componente con colisión que añadas en el Blueprint se pone en NoCollision:
 *   solo cuenta la esfera raíz (ajusta su radio en el Blueprint).
 */
UCLASS(Abstract, Blueprintable)
class PROYECTO_MEGABOING_API AMegaProjectile : public AActor
{
	GENERATED_BODY()

public:
	AMegaProjectile();

	virtual void Tick(float DeltaSeconds) override;

	// Lo usa el arma justo después de sacarlo del pool (ya colocado y orientado)
	void Launch(const FMegaProjectileLaunchParams& Params);

	// Lo deja apagado (oculto, sin colisión ni tick). Lo usa el pool
	void DeactivateForPool();

	// Detiene el proyectil; vuelve al pool al final del frame
	UFUNCTION(BlueprintCallable, Category = "Mega|Proyectil")
	void StopProjectile();

	UFUNCTION(BlueprintPure, Category = "Mega|Proyectil")
	bool IsProjectileActive() const { return bIsActive; }

	UFUNCTION(BlueprintPure, Category = "Mega|Proyectil")
	float GetDamage() const { return LaunchParams.Damage; }

	UFUNCTION(BlueprintPure, Category = "Mega|Proyectil")
	int32 GetRemainingPierce() const { return RemainingPierce; }

	UFUNCTION(BlueprintPure, Category = "Mega|Proyectil")
	UMegaWeaponInstance* GetSourceWeapon() const { return LaunchParams.SourceWeapon; }

	UFUNCTION(BlueprintPure, Category = "Mega|Proyectil")
	USphereComponent* GetCollisionComponent() const { return CollisionComponent; }

protected:
	virtual void BeginPlay() override;

	// ---------- Eventos para efectos (VFX / sonido) en Blueprint ----------

	// Al salir disparado. Como viene del pool, reinicia aquí estelas/partículas.
	// bFirstOfShot es true solo en el primer proyectil del disparo (sonido de disparo una vez)
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Proyectil", meta = (DisplayName = "On Projectile Fired"))
	void ReceiveFired(bool bFirstOfShot);

	// Al golpear un enemigo (bHitEnemy = true) o el escenario (false).
	// bContinues = true si atraviesa al enemigo y sigue volando
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Proyectil", meta = (DisplayName = "On Projectile Impact"))
	void ReceiveImpact(AActor* HitActor, FVector ImpactLocation, FVector ImpactNormal, bool bHitEnemy, bool bContinues);

	// Se acabó su tiempo de vida sin chocar
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Proyectil", meta = (DisplayName = "On Projectile Expired"))
	void ReceiveExpired();

	// ---------- Componentes ----------

	// Esfera de colisión (raíz). Su radio es el tamaño del proyectil para golpear
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<USphereComponent> CollisionComponent;

	// ---------- Estado (solo lectura, para depurar) ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Proyectil")
	FMegaProjectileLaunchParams LaunchParams;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Proyectil")
	FVector Velocity = FVector::ZeroVector;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Proyectil")
	float LifeRemaining = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Proyectil")
	int32 RemainingPierce = 0;

private:
	UFUNCTION()
	void OnCollisionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void ReturnToPool();

	// Solo la esfera raíz colisiona
	void DisableExtraCollision();

	bool bIsActive = false;
	// Enemigos ya golpeados por este disparo (no golpear dos veces al mismo)
	TArray<TWeakObjectPtr<AActor>> HitActors;
};
