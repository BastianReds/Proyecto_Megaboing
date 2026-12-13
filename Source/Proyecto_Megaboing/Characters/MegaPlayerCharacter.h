#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "MegaPlayerCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UInputAction;
class UInputMappingContext;
class UMegaCharacterData;
struct FInputActionValue;

/**
 * Personaje jugable en tercera persona.
 * - Lee vida y movimiento de un UMegaCharacterData.
 * - La cámara orbita con el mouse; el personaje gira hacia donde mira la cámara (yaw)
 *   y WASD se mueve relativo a ese frente.
 */
UCLASS()
class PROYECTO_MEGABOING_API AMegaPlayerCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AMegaPlayerCharacter();

	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;
	virtual void NotifyControllerChanged() override;
	virtual void Landed(const FHitResult& Hit) override;
	virtual void OnJumped_Implementation() override;

	// Vuelve a aplicar los valores del Data Asset (útil si se cambia de personaje en tiempo de juego)
	UFUNCTION(BlueprintCallable, Category = "Mega|Personaje")
	void ApplyCharacterData();

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	float GetCurrentHealth() const { return CurrentHealth; }

	UFUNCTION(BlueprintPure, Category = "Mega|Personaje")
	float GetMaxHealth() const;

	UFUNCTION(BlueprintPure, Category = "Mega|Salto")
	bool IsInAir() const { return bIsInAir; }

	UFUNCTION(BlueprintPure, Category = "Mega|Salto")
	int32 GetJumpCount() const { return JumpCount; }

protected:
	virtual void BeginPlay() override;
	virtual void OnMovementModeChanged(EMovementMode PrevMovementMode, uint8 PreviousCustomMode = 0) override;

	// ---------- Componentes ----------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Cámara")
	TObjectPtr<USpringArmComponent> CameraBoom;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Mega|Cámara")
	TObjectPtr<UCameraComponent> FollowCamera;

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

	// ---------- Entrada ----------
	// Si se dejan vacíos, se crean por código con WASD / mouse / espacio.
	// Asigna assets propios aquí si quieres remapear teclas desde el editor.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputMappingContext> DefaultMappingContext;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputAction> MoveAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputAction> LookAction;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Entrada")
	TObjectPtr<UInputAction> JumpAction;

	// ---------- Estado ----------

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Personaje")
	float CurrentHealth = 0.f;

	// true mientras el personaje no está en el suelo (saltando o cayendo)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Salto")
	bool bIsInAir = false;

	// Saltos hechos desde la última vez que tocó el suelo (preparado para doble salto)
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|Salto")
	int32 JumpCount = 0;

private:
	void CreateDefaultInputIfNeeded();
	void Move(const FInputActionValue& Value);
	void Look(const FInputActionValue& Value);
};
