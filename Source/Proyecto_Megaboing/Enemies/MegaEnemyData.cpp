#include "MegaEnemyData.h"
#include "MegaEnemy.h"

#include "Animation/AnimInstance.h"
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
		if (!Path.ResolveObject())
		{
			return false;
		}
	}
	return true;
}

UClass* UMegaEnemyData::GetEnemyClassToSpawn() const
{
	if (EnemyClass.IsNull())
	{
		return AMegaEnemy::StaticClass();
	}

	UClass* Class = EnemyClass.Get();
	if (!Class)
	{
		// No debería pasar: el spawner precarga el tipo antes de usarlo
		UE_LOG(LogTemp, Warning, TEXT("%s: EnemyClass no estaba precargada; se carga ahora (puede dar un tirón)."), *GetName());
		Class = EnemyClass.LoadSynchronous();
	}
	return Class ? Class : AMegaEnemy::StaticClass();
}
