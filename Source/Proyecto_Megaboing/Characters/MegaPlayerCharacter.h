#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Combat/MegaDamageInterfaces.h"
#include "Weapons/MegaMeleeTypes.h"
#include "MegaPlayerCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UMegaCharacterData;
class UMegaHealthComponent;
class UMegaWeaponComponent;
class UMegaLevelComponent;
class UMegaUpgradeComponent;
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

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	UMegaWeaponComponent* GetWeaponComponent() const { return WeaponComponent; }

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	UMegaLevelComponent* GetLevelComponent() const { return LevelComponent; }

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	UMegaUpgradeComponent* GetUpgradeComponent() const { return UpgradeComponent; }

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

	// true si ahora mismo se puede hacer un salto de pared
	UFUNCTION(BlueprintPure, Category = "Mega|Salto de pared")
	bool CanWallJump() const;

	// Saltos de pared hechos en este vuelo (se reinicia al tocar el suelo)
	UFUNCTION(BlueprintPure, Category = "Mega|Salto de pared")
	int32 GetWallJumpCount() const { return WallJumpCount; }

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

	// Armas equipadas con ataque automático; dentro se asignan las armas iniciales
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<UMegaWeaponComponent> WeaponComponent;

	// XP, nivel y recogida de gemas (radio del imán, Blueprint de la gema, fusión)
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<UMegaLevelComponent> LevelComponent;

	// Mejoras al subir de nivel; dentro se asignan las mejoras disponibles y el widget de la pantalla
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Componentes")
	TObjectPtr<UMegaUpgradeComponent> UpgradeComponent;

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

	// ---------- Salto de pared ----------
	// En el aire, al tocar un muro se puede saltar otra vez: sale rebotado en el ángulo opuesto
	// al de llegada (reflejado respecto a la normal del muro). Se reinicia al tocar el suelo.

	// Velocidad horizontal con la que sale despedido del muro (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Salto de pared", meta = (ClampMin = "0.0"))
	float WallJumpHorizontalForce = 800.f;

	// Velocidad vertical del salto de pared (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Salto de pared", meta = (ClampMin = "0.0"))
	float WallJumpVerticalForce = 750.f;

	// Saltos de pared permitidos por vuelo (desde que deja el suelo hasta que vuelve a tocarlo). 0 = desactivado
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Salto de pared", meta = (ClampMin = "0"))
	int32 WallJumpMaxCount = 2;

	// Inclinación mínima de una superficie (grados respecto al suelo) para contar como muro.
	// 90 = solo paredes totalmente verticales. También se aceptan voladizos simétricos (hasta 180 - este valor)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Salto de pared", meta = (ClampMin = "0.0", ClampMax = "90.0"))
	float WallJumpMinWallAngle = 70.f;

	// Segundos tras tocar el muro durante los que todavía se puede hacer el salto de pared
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Salto de pared", meta = (ClampMin = "0.0"))
	float WallJumpGraceTime = 0.2f;

	// ---------- Estado ----------

	// true mientras el personaje no está en el suelo (saltando o cayendo)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Salto")
	bool bIsInAir = false;

	// Saltos hechos desde la última vez que tocó el suelo (preparado para doble salto)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Salto")
	int32 JumpCount = 0;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Deslizamiento")
	bool bIsSliding = false;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Salto de pared")
	int32 WallJumpCount = 0;

	// Se llama al morir; de momento solo bloquea el movimiento (ampliable en Blueprint con OnDeath)
	UFUNCTION()
	void HandleDeath(UMegaHealthComponent* DeadHealthComponent, AActor* Killer);

	// Cada golpe de un arma cuerpo a cuerpo: para la animación y los VFX/sonido del golpe.
	// AttackInfo trae el centro, la orientación, el radio, el arco y los enemigos alcanzados
	UFUNCTION(BlueprintImplementableEvent, Category = "Mega|Armas", meta = (DisplayName = "On Melee Attack"))
	void ReceiveMeleeAttack(const FMegaMeleeAttackInfo& AttackInfo);

private:
	UFUNCTION()
	void HandleMeleeAttack(const FMegaMeleeAttackInfo& AttackInfo);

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

	// ---------- Salto de pared ----------
	// Guarda el contacto si la superficie cuenta como muro y estamos en el aire
	void RegisterWallContact(const FHitResult& Hit);
	// Hace el salto de pared si se puede; devuelve true si lo hizo
	bool TryWallJump();

	double LastWallContactTime = -1000.0;
	FVector LastWallNormal = FVector::ZeroVector;
	// Dirección horizontal (normalizada) con la que llegó al muro
	FVector WallContactDirection = FVector::ZeroVector;
	FVector CameraBoomBaseLocation = FVector::ZeroVector;
	float CameraHeightOffset = 0.f;
};
