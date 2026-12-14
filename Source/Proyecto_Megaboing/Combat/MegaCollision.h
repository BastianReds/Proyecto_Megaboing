#pragma once

#include "CoreMinimal.h"

// Nombres de canales y perfiles de colisión definidos en Config/DefaultEngine.ini.
// Si cambias el .ini, actualiza también estos valores.
namespace MegaCollision
{
	// Canales de objeto
	inline constexpr ECollisionChannel Enemy = ECC_GameTraceChannel1;
	inline constexpr ECollisionChannel EnemyProjectile = ECC_GameTraceChannel2;
	inline constexpr ECollisionChannel PlayerProjectile = ECC_GameTraceChannel3;

	// Perfiles
	inline const FName PlayerProfile(TEXT("MegaPlayer"));
	inline const FName EnemyProfile(TEXT("MegaEnemy"));
	inline const FName EnemyMeshProfile(TEXT("MegaEnemyMesh"));
	inline const FName EnemyProjectileProfile(TEXT("MegaEnemyProjectile"));
	inline const FName PlayerProjectileProfile(TEXT("MegaPlayerProjectile"));
}
