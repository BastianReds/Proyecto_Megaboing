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
	UMegaWeaponComponent* Component = GetWeaponComponent();
	UWorld* World = GetWorld();
	UMegaProjectilePoolSubsystem* Pool = World ? World->GetSubsystem<UMegaProjectilePoolSubsystem>() : nullptr;
	// Sin clase de proyectil no dispara (el aviso sale una vez, al equipar el arma)
	if (!Component || !Pool || !IsValid(Target) || ProjectilesPerShot <= 0 || !HasValidProjectileClass())
	{
		return false;
	}

	const TSubclassOf<AMegaProjectile> ClassToFire = ProjectileClass;
	const FVector Muzzle = Component->GetMuzzleLocation();
	FVector AimDirection = (Target->GetActorLocation() - Muzzle).GetSafeNormal();
	if (AimDirection.IsNearlyZero())
	{
		AimDirection = Component->GetOwner()->GetActorForwardVector();
	}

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
		const FVector Direction = AimDirection.RotateAngleAxis(YawOffset, FVector::UpVector);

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
