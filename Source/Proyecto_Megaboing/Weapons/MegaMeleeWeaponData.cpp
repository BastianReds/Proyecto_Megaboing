#include "MegaMeleeWeaponData.h"
#include "MegaMeleeWeaponInstance.h"

UMegaMeleeWeaponData::UMegaMeleeWeaponData()
{
	// Golpea en su propia área: no usa rango ni apuntado a un objetivo
	bUsesTargeting = false;
	BaseDamage = 15.f;
	AttackInterval = 1.f;
	UpdateDamagePerSecondPreview();
}

TSubclassOf<UMegaWeaponInstance> UMegaMeleeWeaponData::GetInstanceClass() const
{
	return UMegaMeleeWeaponInstance::StaticClass();
}
