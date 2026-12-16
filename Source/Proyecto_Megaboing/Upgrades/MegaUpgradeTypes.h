#pragma once

#include "CoreMinimal.h"
#include "MegaUpgradeTypes.generated.h"

class UMegaUpgradeData;

// Cómo se combina un modificador con el valor actual
UENUM(BlueprintType)
enum class EMegaModifierOp : uint8
{
	// Valor + X (p. ej. +20 de vida, +1 proyectil)
	Add			UMETA(DisplayName = "Sumar"),
	// Valor * X (p. ej. 1.2 = +20 %, 0.9 = -10 %)
	Multiply	UMETA(DisplayName = "Multiplicar")
};

/**
 * Modificador reutilizable: una operación y un valor.
 * Se aplica sobre el valor EN PARTIDA (instancia del arma o estadística del jugador), nunca sobre un Data Asset.
 */
USTRUCT(BlueprintType)
struct PROYECTO_MEGABOING_API FMegaModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modificador")
	EMegaModifierOp Operation = EMegaModifierOp::Add;

	// Con Sumar: cantidad que se suma. Con Multiplicar: factor (1.2 = +20 %)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modificador")
	float Value = 0.f;

	float Apply(float Current) const
	{
		return Operation == EMegaModifierOp::Multiply ? Current * Value : Current + Value;
	}

	// false si aplicarlo no cambiaría nada (p. ej. Sumar 0, Multiplicar 1 o multiplicar un 0)
	bool WouldChange(float Current) const
	{
		return !FMath::IsNearlyEqual(Apply(Current), Current);
	}
};

// Estadísticas del jugador que puede cambiar una mejora
UENUM(BlueprintType)
enum class EMegaPlayerStat : uint8
{
	// Vida máxima (al subir, también cura lo ganado)
	MaxHealth		UMETA(DisplayName = "Vida máxima"),
	// Velocidad al caminar (cm/s)
	MoveSpeed		UMETA(DisplayName = "Velocidad de movimiento"),
	// Velocidad vertical del salto (cm/s)
	JumpVelocity	UMETA(DisplayName = "Fuerza de salto"),
	// Control en el aire (0-1)
	AirControl		UMETA(DisplayName = "Control en el aire"),
	// Radio del imán de gemas (cm)
	MagnetRadius	UMETA(DisplayName = "Radio del imán"),
	// Multiplicador de la XP recogida
	XPMultiplier	UMETA(DisplayName = "Multiplicador de XP")
};

// Estadísticas de un arma equipada que puede cambiar una mejora (cada tipo de arma acepta las suyas)
UENUM(BlueprintType)
enum class EMegaWeaponStat : uint8
{
	// Daño por golpe / por proyectil
	Damage				UMETA(DisplayName = "Daño"),
	// Ataques (o ráfagas) por segundo: Multiplicar 1.2 = 20 % más rápido
	AttackSpeed			UMETA(DisplayName = "Velocidad de ataque"),
	// Rango de búsqueda de objetivo (cm). No aplica al cuerpo a cuerpo (usa Área)
	Range				UMETA(DisplayName = "Rango"),
	// Radio del golpe cuerpo a cuerpo (cm)
	Area				UMETA(DisplayName = "Área"),
	// Proyectiles por disparo
	ProjectileCount		UMETA(DisplayName = "Proyectiles por disparo"),
	ProjectileSpeed		UMETA(DisplayName = "Velocidad de proyectil"),
	// Enemigos extra que atraviesa cada proyectil
	Pierce				UMETA(DisplayName = "Perforación"),
	// Segundos que vive un proyectil
	ProjectileLifetime	UMETA(DisplayName = "Duración del proyectil"),
	// Disparos por ráfaga (solo armas de ráfaga)
	ShotsPerBurst		UMETA(DisplayName = "Disparos por ráfaga")
};

USTRUCT(BlueprintType)
struct PROYECTO_MEGABOING_API FMegaPlayerStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modificador")
	EMegaPlayerStat Stat = EMegaPlayerStat::MaxHealth;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modificador", meta = (ShowOnlyInnerProperties))
	FMegaModifier Modifier;
};

USTRUCT(BlueprintType)
struct PROYECTO_MEGABOING_API FMegaWeaponStatModifier
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modificador")
	EMegaWeaponStat Stat = EMegaWeaponStat::Damage;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Modificador", meta = (ShowOnlyInnerProperties))
	FMegaModifier Modifier;
};

// Rareza: decide el peso de aparición (ver RarityWeights en UMegaUpgradeComponent)
UENUM(BlueprintType)
enum class EMegaUpgradeRarity : uint8
{
	Common		UMETA(DisplayName = "Común"),
	Uncommon	UMETA(DisplayName = "Poco común"),
	Rare		UMETA(DisplayName = "Rara"),
	Epic		UMETA(DisplayName = "Épica"),
	Legendary	UMETA(DisplayName = "Legendaria")
};

UENUM(BlueprintType)
enum class EMegaUpgradeType : uint8
{
	// Cambia estadísticas del jugador
	PlayerStat		UMETA(DisplayName = "Estadística del jugador"),
	// Equipa un arma que aún no se tiene
	NewWeapon		UMETA(DisplayName = "Arma nueva"),
	// Mejora un arma que ya está equipada
	WeaponUpgrade	UMETA(DisplayName = "Mejorar arma")
};

// Una opción ofrecida en la pantalla de subir de nivel
USTRUCT(BlueprintType)
struct PROYECTO_MEGABOING_API FMegaUpgradeOption
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Mega|Mejoras")
	TObjectPtr<UMegaUpgradeData> Upgrade;

	// Veces que ya se ha tomado (0 = nueva)
	UPROPERTY(BlueprintReadOnly, Category = "Mega|Mejoras")
	int32 CurrentLevel = 0;

	// Nivel que tendrá al elegirla (CurrentLevel + 1)
	UPROPERTY(BlueprintReadOnly, Category = "Mega|Mejoras")
	int32 NextLevel = 1;

	// Nivel máximo de la mejora (copiado del asset, para mostrar "2/5")
	UPROPERTY(BlueprintReadOnly, Category = "Mega|Mejoras")
	int32 MaxLevel = 1;
};
