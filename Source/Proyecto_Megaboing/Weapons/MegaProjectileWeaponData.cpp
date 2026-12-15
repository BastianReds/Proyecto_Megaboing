#include "MegaProjectileWeaponData.h"
#include "MegaProjectile.h"
#include "MegaProjectileWeaponInstance.h"

UMegaProjectileWeaponData::UMegaProjectileWeaponData()
{
	// Tiene su propio daño y cadencia: oculta BaseDamage / AttackInterval en el editor
	bUsesBaseAttackStats = false;
	// ProjectileClass queda vacío a propósito: hay que asignar un Blueprint con malla en el asset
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
