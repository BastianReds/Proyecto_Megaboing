#include "MegaBurstWeaponInstance.h"
#include "MegaBurstWeaponData.h"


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
	// Con el intervalo que se usa de verdad al disparar (nunca menos que MinBurstShotInterval)
	return FMath::Max(0, ShotsPerBurst - 1) * FMath::Max(TimeBetweenBurstShots, MinBurstShotInterval) + BurstCooldown;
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
		// Ráfagas por segundo sobre el ciclo completo (disparos de la ráfaga + recarga),
		// con el mismo mínimo que usa el tick al atacar
		OutValue = 1.f / FMath::Max(GetCooldownDuration(), MinCooldown);
		return true;
	}
	case EMegaWeaponStat::ShotsPerBurst:
		OutValue = GetIntStatValue(Stat, ShotsPerBurst);
		return true;
	default:
		return Super::GetStatValue(Stat, OutValue);
	}
}

bool UMegaBurstWeaponInstance::ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::AttackSpeed:
	{
		// El ciclo más corto posible: separación mínima entre disparos y recarga 0 (y nunca menos que MinCooldown)
		const float MinCycle = FMath::Max(FMath::Max(0, ShotsPerBurst - 1) * MinBurstShotInterval, MinCooldown);
		InOutValue = FMath::Clamp(InOutValue, 0.01f, 1.f / MinCycle);
		return true;
	}
	case EMegaWeaponStat::ShotsPerBurst:
		InOutValue = FMath::Max(1.f, InOutValue);
		return true;
	default:
		return Super::ClampStatValue(Stat, InOutValue);
	}
}

bool UMegaBurstWeaponInstance::SetStatValue(EMegaWeaponStat Stat, float NewValue)
{
	if (!UMegaBurstWeaponInstance::ClampStatValue(Stat, NewValue))
	{
		return false;
	}
	switch (Stat)
	{
	case EMegaWeaponStat::AttackSpeed:
	{
		// Escala todo el ciclo por igual (x1.2 de velocidad = ciclo 1.2 veces más corto).
		// Si la separación entre disparos llega a su mínimo, el resto lo absorbe la recarga
		const float NewCycle = 1.f / NewValue;
		const float OldCycle = GetCooldownDuration();
		const int32 Gaps = FMath::Max(0, ShotsPerBurst - 1);
		if (OldCycle > 0.f)
		{
			TimeBetweenBurstShots = FMath::Max(TimeBetweenBurstShots * (NewCycle / OldCycle), MinBurstShotInterval);
		}
		BurstCooldown = FMath::Max(0.f, NewCycle - Gaps * FMath::Max(TimeBetweenBurstShots, MinBurstShotInterval));
		return true;
	}
	case EMegaWeaponStat::ShotsPerBurst:
		ShotsPerBurst = SetIntStatValue(Stat, NewValue, 1);
		return true;
	default:
		return Super::SetStatValue(Stat, NewValue);
	}
}
