#pragma once

#include "CoreMinimal.h"
#include "MegaMeleeTypes.generated.h"

class AActor;
class UMegaMeleeWeaponData;
class UMegaMeleeWeaponInstance;

// Hacia dónde se abre el arco de un arma cuerpo a cuerpo
UENUM(BlueprintType)
enum class EMegaMeleeArcDirection : uint8
{
	// Arco centrado en el frente
	Front	UMETA(DisplayName = "Frente"),
	// Arco centrado en la espalda
	Back	UMETA(DisplayName = "Atrás"),
	// Dos arcos a la vez: izquierda y derecha
	Sides	UMETA(DisplayName = "Lateral"),
	// Círculo completo de 360° (ignora el ángulo del arco)
	All		UMETA(DisplayName = "Todo (360°)")
};

// Datos de un golpe cuerpo a cuerpo, para animación y VFX en Blueprint
USTRUCT(BlueprintType)
struct FMegaMeleeAttackInfo
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	TObjectPtr<UMegaMeleeWeaponInstance> Weapon;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	TObjectPtr<UMegaMeleeWeaponData> WeaponData;

	// Centro del área (la posición del jugador al golpear)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	FVector Center = FVector::ZeroVector;

	// Hacia dónde mira el arco (solo yaw). Con Sides, el frente de referencia (los arcos salen a ±90°)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	FRotator ArcRotation = FRotator::ZeroRotator;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	EMegaMeleeArcDirection ArcDirection = EMegaMeleeArcDirection::Front;

	// Apertura de cada arco en grados (360 con All)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	float ArcAngle = 90.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	float Radius = 300.f;

	// Enemigos alcanzados por este golpe
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Cuerpo a cuerpo")
	TArray<TObjectPtr<AActor>> HitActors;
};
