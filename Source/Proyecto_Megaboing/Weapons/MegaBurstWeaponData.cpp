#include "MegaBurstWeaponData.h"
#include "MegaBurstWeaponInstance.h"

UMegaBurstWeaponData::UMegaBurstWeaponData()
{
	// La cadencia la marcan la ráfaga y su recarga, no "disparos por segundo"
	bUsesShotsPerSecond = false;

	// Por defecto: fusil que solo dispara a lo que tiene delante, en línea recta
	AimDirection = EMegaWeaponAimDirection::Front;
	AimConeAngle = 60.f;
	ProjectilesPerShot = 1;
	SpreadAngle = 0.f;
	ProjectileSpeed = 3500.f;
	ProjectileLifetime = 0.5f;
	DamagePerProjectile = 6.f;

	UpdateDamagePerSecondPreview();
}

float UMegaBurstWeaponData::GetBurstCycleDuration() const
{
	return FMath::Max(0, ShotsPerBurst - 1) * TimeBetweenBurstShots + BurstCooldown;
}

float UMegaBurstWeaponData::GetDamagePerSecond() const
{
	const float Cycle = GetBurstCycleDuration();
	return Cycle > 0.f ? DamagePerProjectile * ProjectilesPerShot * ShotsPerBurst / Cycle : 0.f;
}

TSubclassOf<UMegaWeaponInstance> UMegaBurstWeaponData::GetInstanceClass() const
{
	return UMegaBurstWeaponInstance::StaticClass();
}
