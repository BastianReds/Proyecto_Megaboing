#include "MegaWeaponInstance.h"
#include "MegaWeaponComponent.h"
#include "MegaWeaponData.h"

#include "GameFramework/Actor.h"

namespace
{
	// Límite de ataques en un mismo frame (armas muy rápidas con pocos FPS)
	constexpr int32 MaxAttacksPerTick = 8;
	// Cooldown mínimo para que un valor 0 no cuelgue el bucle
	constexpr float MinCooldown = 0.01f;
}

void UMegaWeaponInstance::InitializeFromData(UMegaWeaponData* InData)
{
	WeaponData = InData;
	if (!InData)
	{
		return;
	}
	Range = InData->Range;
	BaseDamage = InData->BaseDamage;
	AttackInterval = InData->AttackInterval;
	CooldownRemaining = 0.f;
}

UMegaWeaponComponent* UMegaWeaponInstance::GetWeaponComponent() const
{
	return Cast<UMegaWeaponComponent>(GetOuter());
}

UWorld* UMegaWeaponInstance::GetWorld() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return nullptr;
	}
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetWorld() : nullptr;
}

float UMegaWeaponInstance::GetCooldownDuration() const
{
	return AttackInterval;
}

float UMegaWeaponInstance::GetDamagePerSecond() const
{
	const float Cooldown = GetCooldownDuration();
	return Cooldown > 0.f ? BaseDamage / Cooldown : 0.f;
}

bool UMegaWeaponInstance::Fire(AActor* Target)
{
	// La base no sabe atacar: cada tipo de arma (proyectiles, aura...) lo implementa
	return false;
}

void UMegaWeaponInstance::TickWeapon(float DeltaSeconds, AActor* Target)
{
	CooldownRemaining -= DeltaSeconds;
	if (CooldownRemaining > 0.f)
	{
		return;
	}

	const UMegaWeaponComponent* Component = GetWeaponComponent();
	const AActor* OwnerActor = Component ? Component->GetOwner() : nullptr;
	const bool bTargetInRange = IsValid(Target) && OwnerActor
		&& FVector::DistSquared(OwnerActor->GetActorLocation(), Target->GetActorLocation()) <= FMath::Square(Range);

	if (!bTargetInRange)
	{
		// Cargada, esperando objetivo
		CooldownRemaining = 0.f;
		return;
	}

	// Puede disparar varias veces en un frame si la cadencia es mayor que los FPS
	const float Cooldown = FMath::Max(GetCooldownDuration(), MinCooldown);
	for (int32 Attacks = 0; CooldownRemaining <= 0.f && Attacks < MaxAttacksPerTick; ++Attacks)
	{
		if (!Fire(Target))
		{
			CooldownRemaining = 0.f;
			return;
		}
		CooldownRemaining += Cooldown;
	}
	// No acumular ataques atrasados
	CooldownRemaining = FMath::Max(CooldownRemaining, 0.f);
}
