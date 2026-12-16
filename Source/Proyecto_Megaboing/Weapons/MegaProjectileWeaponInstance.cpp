#include "MegaProjectileWeaponInstance.h"
#include "MegaProjectile.h"
#include "MegaProjectilePoolSubsystem.h"
#include "MegaProjectileWeaponData.h"
#include "MegaWeaponComponent.h"

#include "Engine/World.h"

void UMegaProjectileWeaponInstance::InitializeFromData(UMegaWeaponData* InData)
{
	Super::InitializeFromData(InData);

	const UMegaProjectileWeaponData* Data = Cast<UMegaProjectileWeaponData>(InData);
	if (!Data)
	{
		return;
	}
	ProjectileClass = Data->ProjectileClass;
	ShotsPerSecond = Data->ShotsPerSecond;
	ProjectilesPerShot = Data->ProjectilesPerShot;
	SpreadAngle = Data->SpreadAngle;
	ProjectileSpeed = Data->ProjectileSpeed;
	ProjectileLifetime = Data->ProjectileLifetime;
	Pierce = Data->Pierce;
	DamagePerProjectile = Data->DamagePerProjectile;
}

float UMegaProjectileWeaponInstance::GetCooldownDuration() const
{
	return ShotsPerSecond > 0.f ? 1.f / ShotsPerSecond : TNumericLimits<float>::Max();
}

float UMegaProjectileWeaponInstance::GetDamagePerSecond() const
{
	return DamagePerProjectile * ProjectilesPerShot * ShotsPerSecond;
}

bool UMegaProjectileWeaponInstance::HasValidProjectileClass() const
{
	return ProjectileClass && !ProjectileClass->HasAnyClassFlags(CLASS_Abstract);
}

int32 UMegaProjectileWeaponInstance::EstimateProjectilesInFlight() const
{
	return FMath::CeilToInt(ProjectilesPerShot * ShotsPerSecond * ProjectileLifetime) + ProjectilesPerShot;
}

bool UMegaProjectileWeaponInstance::Fire(AActor* Target)
{
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	if (!Component || !IsValid(Target))
	{
		return false;
	}
	return FireProjectiles(GetDirectionToTarget(Target), Target);
}

FVector UMegaProjectileWeaponInstance::GetDirectionToTarget(const AActor* Target) const
{
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	if (!Component || !Component->GetOwner())
	{
		return FVector::ForwardVector;
	}
	FVector Direction = IsValid(Target)
		? (Target->GetActorLocation() - Component->GetMuzzleLocation()).GetSafeNormal()
		: FVector::ZeroVector;
	if (Direction.IsNearlyZero())
	{
		Direction = Component->GetAimRotation().Vector();
	}
	return Direction;
}

bool UMegaProjectileWeaponInstance::FireProjectiles(const FVector& ShotDirection, AActor* Target)
{
	UMegaWeaponComponent* Component = GetWeaponComponent();
	UWorld* World = GetWorld();
	UMegaProjectilePoolSubsystem* Pool = World ? World->GetSubsystem<UMegaProjectilePoolSubsystem>() : nullptr;
	// Sin clase de proyectil no dispara (el aviso sale una vez, al equipar el arma)
	if (!Component || !Pool || ProjectilesPerShot <= 0 || !HasValidProjectileClass())
	{
		return false;
	}

	const TSubclassOf<AMegaProjectile> ClassToFire = ProjectileClass;
	const FVector Muzzle = Component->GetMuzzleLocation();

	// Abanico horizontal: con 360° los extremos coincidirían, así que se reparte en N partes iguales
	const float Spread = FMath::Clamp(SpreadAngle, 0.f, 360.f);
	const bool bFullCircle = Spread >= 360.f - KINDA_SMALL_NUMBER;
	const float Step = ProjectilesPerShot > 1
		? (bFullCircle ? Spread / ProjectilesPerShot : Spread / (ProjectilesPerShot - 1))
		: 0.f;

	for (int32 i = 0; i < ProjectilesPerShot; ++i)
	{
		const float YawOffset = ProjectilesPerShot > 1
			? -Spread * 0.5f + Step * i
			: FMath::FRandRange(-Spread * 0.5f, Spread * 0.5f);
		const FVector Direction = ShotDirection.RotateAngleAxis(YawOffset, FVector::UpVector);

		AMegaProjectile* Projectile = Pool->AcquireProjectile(ClassToFire, Muzzle, Direction.Rotation(), Component->GetOwner());
		if (!Projectile)
		{
			continue;
		}

		FMegaProjectileLaunchParams Params;
		Params.Speed = ProjectileSpeed;
		Params.Lifetime = ProjectileLifetime;
		Params.Damage = DamagePerProjectile;
		Params.Pierce = Pierce;
		Params.SourceWeapon = this;
		Params.bFirstOfShot = (i == 0);
		Projectile->Launch(Params);
	}

	Component->NotifyWeaponFired(this, Target, Muzzle);
	return true;
}

// ---------------------------------------------------------------------------
// Mejoras
// ---------------------------------------------------------------------------

bool UMegaProjectileWeaponInstance::GetStatValue(EMegaWeaponStat Stat, float& OutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::Damage:				OutValue = DamagePerProjectile; return true;
	// Disparos por segundo reales: el tick nunca ataca más a menudo que MinCooldown
	case EMegaWeaponStat::AttackSpeed:			OutValue = FMath::Min(ShotsPerSecond, 1.f / MinCooldown); return true;
	case EMegaWeaponStat::ProjectileCount:		OutValue = GetIntStatValue(Stat, ProjectilesPerShot); return true;
	case EMegaWeaponStat::ProjectileSpeed:		OutValue = ProjectileSpeed; return true;
	case EMegaWeaponStat::Pierce:				OutValue = GetIntStatValue(Stat, Pierce); return true;
	case EMegaWeaponStat::ProjectileLifetime:	OutValue = ProjectileLifetime; return true;
	default:									return Super::GetStatValue(Stat, OutValue);
	}
}

bool UMegaProjectileWeaponInstance::ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::ProjectileCount:		InOutValue = FMath::Max(1.f, InOutValue); return true;
	case EMegaWeaponStat::ProjectileSpeed:		InOutValue = FMath::Max(1.f, InOutValue); return true;
	case EMegaWeaponStat::Pierce:				InOutValue = FMath::Max(0.f, InOutValue); return true;
	case EMegaWeaponStat::ProjectileLifetime:	InOutValue = FMath::Max(0.05f, InOutValue); return true;
	// Daño y velocidad de ataque: mismos límites que la base
	default:									return Super::ClampStatValue(Stat, InOutValue);
	}
}

bool UMegaProjectileWeaponInstance::SetStatValue(EMegaWeaponStat Stat, float NewValue)
{
	if (!UMegaProjectileWeaponInstance::ClampStatValue(Stat, NewValue))
	{
		return false;
	}
	switch (Stat)
	{
	case EMegaWeaponStat::Damage:				DamagePerProjectile = NewValue; return true;
	case EMegaWeaponStat::AttackSpeed:			ShotsPerSecond = NewValue; return true;
	case EMegaWeaponStat::ProjectileCount:		ProjectilesPerShot = SetIntStatValue(Stat, NewValue, 1); return true;
	case EMegaWeaponStat::ProjectileSpeed:		ProjectileSpeed = NewValue; return true;
	case EMegaWeaponStat::Pierce:				Pierce = SetIntStatValue(Stat, NewValue, 0); return true;
	case EMegaWeaponStat::ProjectileLifetime:	ProjectileLifetime = NewValue; return true;
	default:									return Super::SetStatValue(Stat, NewValue);
	}
}
