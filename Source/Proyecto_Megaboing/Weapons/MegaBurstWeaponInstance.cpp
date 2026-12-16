#include "MegaBurstWeaponInstance.h"
#include "MegaBurstWeaponData.h"

namespace
{
	// Intervalo mínimo dentro de la ráfaga para que un 0 no cuelgue el bucle
	constexpr float MinBurstShotInterval = 0.01f;
}

void UMegaBurstWeaponInstance::InitializeFromData(UMegaWeaponData* InData)
{
	Super::InitializeFromData(InData);

	BurstShotsRemaining = 0;
	const UMegaBurstWeaponData* Data = Cast<UMegaBurstWeaponData>(InData);
	if (!Data)
	{
		return;
	}
	ShotsPerBurst = Data->ShotsPerBurst;
	TimeBetweenBurstShots = Data->TimeBetweenBurstShots;
	BurstCooldown = Data->BurstCooldown;
}

float UMegaBurstWeaponInstance::GetCooldownDuration() const
{
	return FMath::Max(0, ShotsPerBurst - 1) * TimeBetweenBurstShots + BurstCooldown;
}

float UMegaBurstWeaponInstance::GetDamagePerSecond() const
{
	const float Cycle = GetCooldownDuration();
	return Cycle > 0.f ? DamagePerProjectile * ProjectilesPerShot * ShotsPerBurst / Cycle : 0.f;
}

int32 UMegaBurstWeaponInstance::EstimateProjectilesInFlight() const
{
	// Una ráfaga completa en el aire, o más si los proyectiles viven más que un ciclo
	const float Cycle = FMath::Max(GetCooldownDuration(), 0.01f);
	const int32 OverlappingBursts = FMath::Max(1, FMath::CeilToInt(ProjectileLifetime / Cycle));
	return ProjectilesPerShot * ShotsPerBurst * OverlappingBursts;
}

bool UMegaBurstWeaponInstance::Fire(AActor* Target)
{
	// El cooldown cubre la ráfaga entera, pero por si acaso no se solapan dos ráfagas
	if (IsBursting() || !IsValid(Target))
	{
		return false;
	}

	BurstDirection = GetDirectionToTarget(Target);
	BurstTarget = Target;
	if (!FireProjectiles(BurstDirection, Target))
	{
		return false;
	}

	BurstShotsRemaining = FMath::Max(0, ShotsPerBurst - 1);
	TimeUntilNextBurstShot = FMath::Max(TimeBetweenBurstShots, MinBurstShotInterval);
	return true;
}

void UMegaBurstWeaponInstance::UpdateWeapon(float DeltaSeconds)
{
	if (BurstShotsRemaining <= 0)
	{
		return;
	}

	TimeUntilNextBurstShot -= DeltaSeconds;
	while (BurstShotsRemaining > 0 && TimeUntilNextBurstShot <= 0.f)
	{
		// Misma dirección que el primer disparo: la ráfaga sale en fila aunque el objetivo muera o se mueva
		FireProjectiles(BurstDirection, BurstTarget.Get());
		--BurstShotsRemaining;
		TimeUntilNextBurstShot += FMath::Max(TimeBetweenBurstShots, MinBurstShotInterval);
	}
}

// ---------------------------------------------------------------------------
// Mejoras
// ---------------------------------------------------------------------------

bool UMegaBurstWeaponInstance::GetStatValue(EMegaWeaponStat Stat, float& OutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::AttackSpeed:
	{
		// Ráfagas por segundo sobre el ciclo completo (disparos de la ráfaga + recarga)
		const float Cycle = GetCooldownDuration();
		OutValue = Cycle > 0.f ? 1.f / Cycle : 0.f;
		return true;
	}
	case EMegaWeaponStat::ShotsPerBurst:
		OutValue = GetIntStatValue(Stat, ShotsPerBurst);
		return true;
	default:
		return Super::GetStatValue(Stat, OutValue);
	}
}

bool UMegaBurstWeaponInstance::SetStatValue(EMegaWeaponStat Stat, float NewValue)
{
	switch (Stat)
	{
	case EMegaWeaponStat::AttackSpeed:
	{
		// Escala todo el ciclo (separación entre disparos y recarga) por igual:
		// x1.2 de velocidad = ciclo 1.2 veces más corto, sin que la recarga choque con 0
		const float NewCycle = 1.f / FMath::Max(NewValue, 0.01f);
		const float OldCycle = GetCooldownDuration();
		if (OldCycle > 0.f)
		{
			const float Scale = NewCycle / OldCycle;
			TimeBetweenBurstShots *= Scale;
			BurstCooldown *= Scale;
		}
		else
		{
			BurstCooldown = NewCycle;
		}
		return true;
	}
	case EMegaWeaponStat::ShotsPerBurst:
		ShotsPerBurst = SetIntStatValue(Stat, NewValue, 1);
		return true;
	default:
		return Super::SetStatValue(Stat, NewValue);
	}
}
