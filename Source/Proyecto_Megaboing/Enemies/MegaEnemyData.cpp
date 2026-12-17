#include "MegaEnemyData.h"
#include "MegaEnemy.h"

#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/DataValidation.h"
#include "UObject/ObjectSaveContext.h"

void UMegaEnemyData::PreSave(FObjectPreSaveContext SaveContext)
{
	Super::PreSave(SaveContext);
	if (SaveContext.IsCooking() && bPendingMigrationSave)
	{
		UE_LOG(LogTemp, Error, TEXT("%s: su EnemyClass viene de migrar una oleada antigua y no está guardado; el juego empaquetado lo perdería. Abre el editor, haz Save All y vuelve a cocinar."),
			*GetName());
	}
}

void UMegaEnemyData::PostSaveRoot(FObjectPostSaveRootContext SaveContext)
{
	Super::PostSaveRoot(SaveContext);
	if (!SaveContext.IsCooking() && SaveContext.SaveSucceeded())
	{
		bPendingMigrationSave = false;
	}
}

#if WITH_EDITOR
EDataValidationResult UMegaEnemyData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (bPendingMigrationSave)
	{
		Context.AddError(FText::FromString(FString::Printf(
			TEXT("%s: EnemyClass migrado desde una oleada antigua sin guardar. Guarda este Data Asset."), *GetName())));
		Result = EDataValidationResult::Invalid;
	}
	return Result;
}
#endif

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
	if (bOverrideCapsule)
	{
		OutRadius = CapsuleRadius;
		OutHalfHeight = FMath::Max(CapsuleHalfHeight, CapsuleRadius);
		return;
	}

	const AMegaEnemy* Defaults = GetEnemyClassToSpawn()->GetDefaultObject<AMegaEnemy>();
	const UCapsuleComponent* Capsule = Defaults ? Defaults->GetCapsuleComponent() : nullptr;
	OutRadius = Capsule ? Capsule->GetScaledCapsuleRadius() : 40.f;
	OutHalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.f;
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
