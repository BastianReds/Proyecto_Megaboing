#include "MegaProjectileWeaponData.h"
#include "MegaProjectile.h"
#include "MegaProjectileWeaponInstance.h"

UMegaProjectileWeaponData::UMegaProjectileWeaponData()
{
	// Tiene su propio daño y cadencia: oculta BaseDamage / AttackInterval en el editor
	bUsesBaseAttackStats = false;
	ProjectileClass = AMegaProjectile::StaticClass();
	UpdateDamagePerSecondPreview();
}

float UMegaProjectileWeaponData::GetDamagePerSecond() const
{
	return DamagePerProjectile * ProjectilesPerShot * ShotsPerSecond;
}

TSubclassOf<UMegaWeaponInstance> UMegaProjectileWeaponData::GetInstanceClass() const
{
	return UMegaProjectileWeaponInstance::StaticClass();
}
