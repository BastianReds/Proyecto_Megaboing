#include "MegaUpgradeData.h"
#include "Weapons/MegaWeaponData.h"

UMegaWeaponData* UMegaUpgradeData::GetRelatedWeapon() const
{
	switch (Type)
	{
	case EMegaUpgradeType::NewWeapon:
		return WeaponToGive;
	case EMegaUpgradeType::WeaponUpgrade:
		return TargetWeapon;
	default:
		return nullptr;
	}
}
