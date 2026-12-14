#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/MegaDamageInterfaces.h"
#include "MegaPlayerCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UMegaCharacterData;
class UMegaHealthComponent;
class UPrimitiveComponent;
struct FInputActionValue;

/**
 * Personaje jugable en tercera persona.
 * - Lee vida y movimiento de un UMegaCharacterData.
 * - La cámara orbita con el mouse; el personaje gira hacia donde mira la cámara (yaw)
 *   y WASD se mueve relativo a ese frente.
 * - Recibe daño a través de IMegaDamageable (ver UMegaDamageLibrary) y por contacto
 *   con actores que implementen IMegaDamageSource (enemigos y proyectiles enemigos).
 */
UCLASS()
class PROYECTO_MEGABOING_API AMegaPlayerCharacter : public ACharacter, public IMegaDamageable
{
	GENERATED_BODY()

public:
	AMegaPlayerCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnJumped_Implementation() override;
	virtual void Jump() override;
	virtual void OnStartCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;
	virtual void OnEndCrouch(float HalfHeightAdjust, float ScaledHalfHeightAdjust) override;

	// Vuelve a aplicar los valores del Data Asset (útil si se cambia de personaje en tiempo de juego)
	UFUNCTION(BlueprintCallable, Category = "Mega|Personaje")
	void ApplyCharacterData();

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	float GetCurrentHealth() const;

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	float GetMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	UMegaHealthComponent* GetHealthComponent() const { return HealthComponent; }

	// IMegaDamageable: todo el daño al jugador entra por aquí
	virtual float ReceiveMegaDamage_Implementation(float Amount, AActor* DamageCauser) override;

	UFUNCTION(BlueprintPure, Category = "Mega|Salto")
	bool IsInAir() const { return bIsInAir; }

	UFUNCTION(BlueprintPure, Category = "Mega|Salto")
	int32 GetJumpCount() const { return JumpCount; }

	// true mientras se desliza (útil para el Anim Blueprint)
	UFUNCTION(BlueprintPure, Category = "Mega|Deslizamiento")
	bool IsSliding() const { return bIsSliding; }

	// Segundos que faltan para poder volver a deslizarse (0 = disponible)
	UFUNCTION(BlueprintPure, Category = "Mega|Deslizamiento")
	float GetSlideCooldownRemaining() const;

protected:
	virtual void BeginPlay() override;
	// Permite saltar con la cápsula aún reducida al salir de un deslizamiento
	virtual bool CanJumpInternal_Implementation() const override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	// ---------- Componentes ----------

	// Los componentes van en su propia categoría: al desplegarlos, el panel Detalles muestra
	// sus propiedades (Cámara, Vida...) y así esas secciones no se ven duplicadas.

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<UCameraComponent> FollowCamera;

	// Vida (la máxima se toma de CharacterData); dentro se ajusta la invulnerabilidad
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<UMegaHealthComponent> HealthComponent;

	// ---------- Datos ----------

	// Data Asset con los valores de este personaje (vida, velocidad, salto, control en el aire)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Personaje")
	TObjectPtr<UMegaCharacterData> CharacterData;

	// ---------- Cámara / apuntado ----------

	// Sensibilidad del mouse (grados por unidad de movimiento del mouse)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cámara", meta = (ClampMin = "0.01"))
	float MouseSensitivity = 1.f;

	// Límite de la cámara mirando hacia abajo (grados, negativo)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cámara", meta = (ClampMin = "-89.0", ClampMax = "0.0"))
	float CameraPitchMin = -60.f;

	// Límite de la cámara mirando hacia arriba (grados, positivo)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cámara", meta = (ClampMin = "0.0", ClampMax = "89.0"))
	float CameraPitchMax = 45.f;

	// Distancia de la cámara al personaje (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cámara", meta = (ClampMin = "0.0"))
	float CameraDistance = 450.f;

	// Velocidad con la que el personaje gira hacia la cámara. 0 = instantáneo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cámara", meta = (ClampMin = "0.0"))
	float RotationSmoothing = 15.f;

	// Velocidad con la que la cámara sigue el cambio de altura al deslizarse/levantarse. 0 = instantáneo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cámara", meta = (ClampMin = "0.0"))
	float CameraHeightSmoothing = 8.f;

	// ---------- Entrada ----------
	// Si se dejan vacíos, se crean por código con WASD / mouse / espacio / Shift izquierdo.
	// Si asignas tu propio Mapping Context, incluye en él también la acción de deslizar.
	// Asigna assets propios aquí si quieres remapear teclas desde el editor.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputAction> JumpAction;

	// Mantener pulsado para deslizarse (por defecto Shift izquierdo)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputAction> SlideAction;

	// ---------- Deslizamiento ----------
	// Se desliza hacia el "frente" del personaje (el yaw de la cámara) conservando la velocidad que traía.

	// Frenado mientras se desliza en llano (cm/s por segundo). Más alto = el deslizamiento dura menos
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.0"))
	float SlideFriction = 300.f;

	// Velocidad mínima (cm/s) para empezar a deslizarse; por debajo de ella el deslizamiento termina
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.0"))
	float SlideMinSpeed = 300.f;

	// Cuánto acelera la gravedad al bajar pendientes (y frena al subirlas). 0 = las pendientes no influyen
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.0"))
	float SlideSlopeGain = 1.5f;

	// Velocidad máxima que se puede alcanzar deslizándose (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.0"))
	float SlideMaxSpeed = 2500.f;

	// Duración máxima de un deslizamiento (segundos)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.0"))
	float SlideMaxDuration = 1.5f;

	// Espera tras terminar un deslizamiento para poder empezar otro (segundos)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.0"))
	float SlideCooldown = 1.f;

	// Margen tras aterrizar de un salto en el que se puede deslizar ignorando el cooldown (segundos)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.0"))
	float SlideLandingWindow = 0.25f;

	// Altura de la cápsula durante el deslizamiento respecto a la normal (0.5 = la mitad)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Deslizamiento", meta = (ClampMin = "0.1", ClampMax = "1.0"))
	float SlideCapsuleScale = 0.5f;

	// ---------- Estado ----------

	// true mientras el personaje no está en el suelo (saltando o cayendo)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Salto")
	bool bIsInAir = false;

	// Saltos hechos desde la última vez que tocó el suelo (preparado para doble salto)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Salto")
	int32 JumpCount = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Deslizamiento")
	bool bIsSliding = false;

	// Se llama al morir; de momento solo bloquea el movimiento (ampliable en Blueprint con OnDeath)
	UFUNCTION()
	void HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer);

private:
	UFUNCTION()
	void OnCapsuleBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UFUNCTION()
	void OnCapsuleHit(UPrimitiveComponent* HitComponent, AActor* OtherActor,
		UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit);

	// Daño de contacto continuo: si un enemigo sigue tocándonos al acabar la invulnerabilidad, vuelve a dañar
	void ApplyDamageFromOverlappingSources();

	void CreateDefaultInputIfNeeded();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);

	// ---------- Deslizamiento ----------
	void OnSlidePressed();
	void OnSlideReleased();
	bool CanStartSlide() const;
	void TryStartSlide();
	void StartSlide();
	void UpdateSlide(float DeltaSeconds);
	void EndSlide();

	// Botón de deslizar mantenido (permite empezar al aterrizar si se pulsó en el aire)
	bool bSlideHeld = false;

	double SlideStartTime = 0.0;
	double SlideEndTime = -1000.0;
	double LastJumpLandingTime = -1000.0;

	// Valores del movimiento que se cambian al deslizar y se restauran al terminar
	float SavedBrakingFrictionFactor = 0.f;
	float SavedBrakingDecelerationWalking = 0.f;
	float SavedMaxWalkSpeedCrouched = 0.f;

	// ---------- Suavizado de altura de cámara ----------
	// Al reducir/restaurar la cápsula, el actor baja/sube de golpe; este desfase lo compensa
	// y vuelve a 0 poco a poco, así la cámara baja/sube suave.
	void UpdateCameraHeight(float DeltaSeconds);
	FVector CameraBoomBaseLocation = FVector::ZeroVector;
	float CameraHeightOffset = 0.f;
};
