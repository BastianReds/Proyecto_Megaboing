#include "MegaWeaponData.h"
#include "MegaWeaponInstance.h"

UMegaWeaponData::UMegaWeaponData()
{
	UpdateDamagePerSecondPreview();
}

float UMegaWeaponData::GetDamagePerSecond() const
{
	return AttackInterval > 0.f ? BaseDamage / AttackInterval : 0.f;
}

TSubclassOf<UMegaWeaponInstance> UMegaWeaponData::GetInstanceClass() const
{
	return UMegaWeaponInstance::StaticClass();
}

void UMegaWeaponData::UpdateDamagePerSecondPreview()
{
	DamagePerSecondPreview = GetDamagePerSecond();
}

void UMegaWeaponData::PostLoad()
{
	Super::PostLoad();
	UpdateDamagePerSecondPreview();
}

#if WITH_EDITOR
void UMegaWeaponData::PostEditChangeProperty(FPropertyChangedEvent& PropertyChangedEvent)
{
	Super::PostEditChangeProperty(PropertyChangedEvent);
	UpdateDamagePerSecondPreview();
}
#endif
