#include "MegaProjectilePoolSubsystem.h"
#include "MegaProjectile.h"

#include "Engine/World.h"

bool UMegaProjectilePoolSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

AMegaProjectile* UMegaProjectilePoolSubsystem::SpawnPooledProjectile(UClass* ProjectileClass, const FVector& Location, const FRotator& Rotation)
{
	UWorld* World = GetWorld();
	if (!World || !ProjectileClass || ProjectileClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMegaProjectile* Projectile = World->SpawnActor<AMegaProjectile>(ProjectileClass, Location, Rotation, SpawnParams);
	if (Projectile)
	{
		Projectile->DeactivateForPool();
		++NumSpawned;
#if WITH_EDITOR
		// Agrupados en una carpeta del Outliner para que no ensucien la lista de actores
		Projectile->SetFolderPath(TEXT("Pool/Projectiles"));
#endif
	}
	return Projectile;
}

AMegaProjectile* UMegaProjectilePoolSubsystem::AcquireProjectile(TSubclassOf<AMegaProjectile> ProjectileClass,
	const FVector& Location, const FRotator& Rotation, AActor* NewOwner)
{
	if (!ProjectileClass)
	{
		return nullptr;
	}

	AMegaProjectile* Projectile = nullptr;
	if (FMegaProjectilePoolList* List = Pools.Find(ProjectileClass.Get()))
	{
		while (!Projectile && List->Free.Num() > 0)
		{
			AMegaProjectile* Candidate = List->Free.Pop(EAllowShrinking::No);
			if (IsValid(Candidate))
			{
				Projectile = Candidate;
			}
		}
	}

	if (Projectile)
	{
		// Teletransporte sin barrido (la colisión está apagada mientras está en el pool)
		Projectile->SetActorLocationAndRotation(Location, Rotation, false, nullptr, ETeleportType::ResetPhysics);
	}
	else
	{
		Projectile = SpawnPooledProjectile(ProjectileClass.Get(), Location, Rotation);
	}

	if (Projectile)
	{
		Projectile->SetOwner(NewOwner);
		Projectile->SetInstigator(Cast<APawn>(NewOwner));
	}
	return Projectile;
}

void UMegaProjectilePoolSubsystem::ReleaseProjectile(AMegaProjectile* Projectile)
{
	if (!IsValid(Projectile))
	{
		return;
	}

	// Solo lo llama el propio proyectil desde su Tick, que se apaga aquí: no puede entrar dos veces
	Projectile->DeactivateForPool();
	Pools.FindOrAdd(Projectile->GetClass()).Free.Add(Projectile);
}

void UMegaProjectilePoolSubsystem::Prewarm(TSubclassOf<AMegaProjectile> ProjectileClass, int32 Count)
{
	if (!ProjectileClass || Count <= 0)
	{
		return;
	}

	// Los guardados se crean lejos y ocultos
	const FVector HiddenLocation(0.f, 0.f, -100000.f);
	FMegaProjectilePoolList& List = Pools.FindOrAdd(ProjectileClass.Get());
	while (List.Free.Num() < Count)
	{
		AMegaProjectile* Projectile = SpawnPooledProjectile(ProjectileClass.Get(), HiddenLocation, FRotator::ZeroRotator);
		if (!Projectile)
		{
			break;
		}
		List.Free.Add(Projectile);
	}
}
