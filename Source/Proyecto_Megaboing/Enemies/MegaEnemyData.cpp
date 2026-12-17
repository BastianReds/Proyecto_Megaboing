#include "MegaEnemyData.h"
#include "MegaEnemy.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"

void UMegaEnemyData::GetSoftAssetPaths(TArray<FSoftObjectPath>& OutPaths) const
{
	auto AddPath = [&OutPaths](const FSoftObjectPath& Path)
	{
		if (!Path.IsNull())
		{
			OutPaths.AddUnique(Path);
		}
	};

	AddPath(EnemyClass.ToSoftObjectPath());
	AddPath(SkeletalMesh.ToSoftObjectPath());
	AddPath(AnimClass.ToSoftObjectPath());
	for (const TSoftObjectPtr<UMaterialInterface>& Material : Materials)
	{
		AddPath(Material.ToSoftObjectPath());
	}
}

bool UMegaEnemyData::AreAssetsLoaded() const
{
	TArray<FSoftObjectPath> Paths;
	GetSoftAssetPaths(Paths);
	for (const FSoftObjectPath& Path : Paths)
	{
		// Una referencia rota no se cargará nunca: no bloquea el tipo (se usa lo del Blueprint)
		if (!Path.ResolveObject() && !IsMissingAsset(Path))
		{
			return false;
		}
	}
	return true;
}

void UMegaEnemyData::GetEffectiveCapsuleSize(float& OutRadius, float& OutHalfHeight) const
{
	const AMegaEnemy* Defaults = GetEnemyClassToSpawn()->GetDefaultObject<AMegaEnemy>();
	const UCapsuleComponent* Capsule = Defaults ? Defaults->GetCapsuleComponent() : nullptr;

	// Escala del Blueprint: la cápsula es la raíz, así que su escala relativa es la del actor.
	// (El transform de mundo de un CDO no está actualizado; GetScaledCapsule* no la tendría en cuenta)
	const float Scale = Capsule ? (float)Capsule->GetRelativeScale3D().GetAbsMin() : 1.f;

	if (bOverrideCapsule)
	{
		// Los valores de aquí son sin escalar (los que recibe SetCapsuleSize): el tamaño real
		// en el mundo es ese por la escala del Blueprint, igual que en la otra rama
		float Radius = 0.f;
		float HalfHeight = 0.f;
		GetOverrideCapsuleSize(Radius, HalfHeight);
		OutRadius = Radius * Scale;
		OutHalfHeight = HalfHeight * Scale;
		return;
	}

	OutRadius = (Capsule ? Capsule->GetUnscaledCapsuleRadius() : 40.f) * Scale;
	OutHalfHeight = (Capsule ? Capsule->GetUnscaledCapsuleHalfHeight() : 90.f) * Scale;
}

UClass* UMegaEnemyData::GetEnemyClassToSpawn() const
{
	if (EnemyClass.IsNull())
	{
		return AMegaEnemy::StaticClass();
	}

	UClass* Class = EnemyClass.Get();
	if (!Class && !IsMissingAsset(EnemyClass.ToSoftObjectPath()))
	{
		// No debería pasar: el spawner precarga el tipo antes de usarlo
		UE_LOG(LogTemp, Warning, TEXT("%s: EnemyClass no estaba precargada; se carga ahora (puede dar un tirón)."), *GetName());
		Class = EnemyClass.LoadSynchronous();
		if (!Class)
		{
			MarkMissingAsset(EnemyClass.ToSoftObjectPath());
		}
	}
	return Class ? Class : AMegaEnemy::StaticClass();
}

void UMegaEnemyData::GetOverrideCapsuleSize(float& OutRadius, float& OutHalfHeight) const
{
	OutRadius = CapsuleRadius;
	OutHalfHeight = FMath::Max(CapsuleHalfHeight, CapsuleRadius);
}

UClass* UMegaEnemyData::GetLoadedEnemyClass() const
{
	if (EnemyClass.IsNull() || IsMissingAsset(EnemyClass.ToSoftObjectPath()))
	{
		return AMegaEnemy::StaticClass();
	}
	return EnemyClass.Get();
}

void UMegaEnemyData::MarkMissingAsset(const FSoftObjectPath& Path) const
{
	bool bAlreadyMissing = false;
	MissingAssetPaths.Add(Path, &bAlreadyMissing);
	if (!bAlreadyMissing)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: no se encuentra '%s' (¿borrado o movido?). Se usa lo del Blueprint/AMegaEnemy; corrige la referencia en el Data Asset."),
			*GetName(), *Path.ToString());
	}
}
