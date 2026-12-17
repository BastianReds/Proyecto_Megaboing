#include "MegaWaveData.h"
#include "MegaEnemy.h"
#include "MegaEnemyData.h"
#include "Combat/MegaHealthComponent.h"

#include "Containers/Ticker.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CoreMisc.h"
#include "Misc/DataValidation.h"
#include "UObject/LinkerLoad.h"
#include "UObject/ObjectSaveContext.h"

// CDO de la clase antigua con sus propiedades ya cargadas. Durante el PostLoad de la oleada
// (sobre todo con carga asíncrona) puede que el CDO del Blueprint aún no se haya serializado
static const AMegaEnemy* GetLoadedEnemyDefaults(UClass* EnemyClass)
{
	if (!EnemyClass)
	{
		return nullptr;
	}
	EnemyClass->ConditionalPostLoad();
	AMegaEnemy* Defaults = EnemyClass->GetDefaultObject<AMegaEnemy>();
	if (Defaults)
	{
		if (Defaults->HasAnyFlags(RF_NeedLoad))
		{
			if (FLinkerLoad* Linker = Defaults->GetLinker())
			{
				Linker->Preload(Defaults);
			}
		}
		Defaults->ConditionalPostLoad();
	}
	return Defaults;
}

static float EvaluateCurveOr(const UCurveFloat* Curve, float Time, float Fallback)
{
	return Curve ? Curve->GetFloatValue(Time) : Fallback;
}

float UMegaWaveData::GetSpawnRate(float TimeSeconds) const
{
	return FMath::Max(0.f, EvaluateCurveOr(SpawnRateCurve, TimeSeconds, DefaultSpawnRate));
}

float UMegaWaveData::GetHealthMultiplier(float TimeSeconds) const
{
	return FMath::Max(0.01f, EvaluateCurveOr(HealthMultiplierCurve, TimeSeconds, 1.f));
}

float UMegaWaveData::GetDamageMultiplier(float TimeSeconds) const
{
	return FMath::Max(0.f, EvaluateCurveOr(DamageMultiplierCurve, TimeSeconds, 1.f));
}

int32 UMegaWaveData::GetMaxAlive(float TimeSeconds) const
{
	return FMath::Max(1, FMath::RoundToInt(EvaluateCurveOr(MaxAliveCurve, TimeSeconds, (float)DefaultMaxAlive)));
}

const FMegaWaveEnemyEntry* UMegaWaveData::PickEnemy(float TimeSeconds) const
{
	float TotalWeight = 0.f;
	for (const FMegaWaveEnemyEntry& Entry : Enemies)
	{
		if (Entry.IsUsable() && Entry.SpawnWeight > 0.f && TimeSeconds >= Entry.StartTime)
		{
			TotalWeight += Entry.SpawnWeight;
		}
	}
	if (TotalWeight <= 0.f)
	{
		return nullptr;
	}

	float Roll = FMath::FRandRange(0.f, TotalWeight);
	const FMegaWaveEnemyEntry* LastValid = nullptr;
	for (const FMegaWaveEnemyEntry& Entry : Enemies)
	{
		if (Entry.IsUsable() && Entry.SpawnWeight > 0.f && TimeSeconds >= Entry.StartTime)
		{
			LastValid = &Entry;
			Roll -= Entry.SpawnWeight;
			if (Roll <= 0.f)
			{
				return &Entry;
			}
		}
	}
	// Redondeo: el último disponible
	return LastValid;
}

void UMegaWaveData::GetEnemyTypes(TArray<UMegaEnemyData*>& OutTypes) const
{
	for (const FMegaWaveEnemyEntry& Entry : Enemies)
	{
		if (UMegaEnemyData* Type = Entry.GetEnemyType())
		{
			OutTypes.AddUnique(Type);
		}
	}
}

int32 UMegaWaveData::GetNumEntriesWithoutType() const
{
	int32 Count = 0;
	for (const FMegaWaveEnemyEntry& Entry : Enemies)
	{
		Count += Entry.IsUsable() ? 0 : 1;
	}
	return Count;
}

UMegaEnemyData* UMegaWaveData::CreateFallbackType(UClass* OldClass)
{
	// Como antes: el Blueprint con sus valores por defecto (sin daño de contacto ni XP, igual que
	// un enemigo sin EnemyData). Solo en memoria
	UMegaEnemyData* Fallback = NewObject<UMegaEnemyData>(this, NAME_None, RF_Transient);
	Fallback->EnemyClass = OldClass;
	Fallback->ContactDamage = 0.f;
	Fallback->XPValue = 0.f;
	if (const AMegaEnemy* Defaults = GetLoadedEnemyDefaults(OldClass))
	{
		if (const UMegaHealthComponent* Health = Defaults->GetHealthComponent())
		{
			Fallback->MaxHealth = Health->GetMaxHealth();
		}
		if (const UCharacterMovementComponent* Movement = Defaults->GetCharacterMovement())
		{
			Fallback->MoveSpeed = Movement->MaxWalkSpeed;
		}
	}
	return Fallback;
}

void UMegaWaveData::PostLoad()
{
	Super::PostLoad();

	// Antes la entrada tenía el Blueprint (EnemyClass) y un EnemyData opcional; ahora el tipo
	// (EnemyData) es obligatorio y la clase va dentro de él. Se migra al cargar y, en el editor,
	// se marcan los assets como modificados para que se guarden. Tras migrar una entrada se borra
	// su Blueprint antiguo, para que no se vuelva a migrar en cada carga
	TArray<TWeakObjectPtr<UMegaEnemyData>> ChangedTypes;
	TMap<UClass*, UMegaEnemyData*> FallbackPerClass;
	bool bWaveChanged = false;
	bool bAnyUnresolved = false;

	for (int32 Index = 0; Index < Enemies.Num(); ++Index)
	{
		FMegaWaveEnemyEntry& Entry = Enemies[Index];
		Entry.ConflictEnemyData = nullptr;
		Entry.FallbackEnemyData = nullptr;

		UClass* OldClass = Entry.EnemyClass_DEPRECATED.Get();
		if (!OldClass)
		{
			continue;
		}
		// El asset en disco sigue en el formato antiguo hasta que se guarde
		bPendingMigrationSave = true;

		// Sin tipo: el EnemyData que tenía asignado el Blueprint
		bool bTypeFromBlueprint = false;
		if (!Entry.EnemyData)
		{
			if (const AMegaEnemy* Defaults = GetLoadedEnemyDefaults(OldClass))
			{
				Entry.EnemyData = Defaults->GetEnemyData();
				bTypeFromBlueprint = Entry.EnemyData != nullptr;
			}
		}

		if (!Entry.EnemyData)
		{
			// Sin ningún Data Asset: tipo provisional en memoria para que siga apareciendo como antes
			UMegaEnemyData*& Fallback = FallbackPerClass.FindOrAdd(OldClass);
			if (!Fallback)
			{
				Fallback = CreateFallbackType(OldClass);
			}
			Entry.FallbackEnemyData = Fallback;
			bAnyUnresolved = true;
			UE_LOG(LogTemp, Error, TEXT("%s: la entrada %d usaba %s, que no tiene EnemyData. Aparece con un tipo provisional que NO se guarda: crea un Data Asset (EnemyClass = %s) y asígnalo a la entrada."),
				*GetName(), Index, *OldClass->GetName(), *OldClass->GetName());
			continue;
		}
		Entry.EnemyData->ConditionalPostLoad();

		const FSoftObjectPath OldClassPath(OldClass);
		if (Entry.EnemyData->EnemyClass.IsNull())
		{
			// La clase pasa al Data Asset
			Entry.EnemyData->EnemyClass = OldClass;
			Entry.EnemyData->bPendingMigrationSave = true;
			ChangedTypes.AddUnique(Entry.EnemyData.Get());
			UE_LOG(LogTemp, Warning, TEXT("%s: migrado EnemyClass = %s desde la entrada %d de %s. Guarda ambos assets."),
				*Entry.EnemyData->GetName(), *OldClass->GetName(), Index, *GetName());
		}
		else if (Entry.EnemyData->EnemyClass.ToSoftObjectPath() != OldClassPath)
		{
			// El Data Asset ya es de otro Blueprint (guardado antes o migrado desde otra entrada):
			// no se fusionan dos Blueprints en un tipo. La entrada no aparece hasta que tenga otro Data Asset
			UE_LOG(LogTemp, Error, TEXT("%s: la entrada %d usaba %s, pero su tipo %s ya es de %s. Esa entrada NO aparecerá: crea un Data Asset para %s (EnemyClass = %s) y asígnalo a la entrada."),
				*GetName(), Index, *OldClass->GetName(), *Entry.EnemyData->GetName(), *Entry.EnemyData->EnemyClass.ToString(),
				*OldClass->GetName(), *OldClass->GetName());
			Entry.ConflictEnemyData = Entry.EnemyData;
			if (bTypeFromBlueprint)
			{
				// Se deshace: si se guarda la oleada, la entrada queda vacía en vez de con el tipo equivocado
				Entry.EnemyData = nullptr;
			}
			bAnyUnresolved = true;
			continue;
		}

		// Migrada (o ya coincidía): el Blueprint antiguo ya no hace falta
		Entry.EnemyClass_DEPRECATED = nullptr;
		bWaveChanged = true;
	}

	if (const int32 Unusable = GetNumEntriesWithoutType())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: %d entrada(s) sin tipo de enemigo utilizable; no aparecerán."), *GetName(), Unusable);
	}

#if WITH_EDITOR
	// Durante la carga el editor ignora MarkPackageDirty: se hace en el siguiente tick.
	// Con entradas sin resolver la oleada no se marca, para no invitar a guardarla (perdería su Blueprint antiguo)
	const bool bMarkWave = bWaveChanged && !bAnyUnresolved;
	if (GIsEditor && !IsRunningCommandlet() && (bMarkWave || ChangedTypes.Num() > 0))
	{
		TWeakObjectPtr<UMegaWaveData> WeakWave(this);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
			[WeakWave, bMarkWave, ChangedTypes](float) -> bool
			{
				for (const TWeakObjectPtr<UMegaEnemyData>& Type : ChangedTypes)
				{
					if (Type.IsValid())
					{
						Type->MarkPackageDirty();
					}
				}
				if (bMarkWave && WeakWave.IsValid())
				{
					WeakWave->MarkPackageDirty();
				}
				return false; // una sola vez
			}));
	}
#endif
}

int32 UMegaWaveData::GetNumUnresolvedLegacyEntries() const
{
	int32 Count = 0;
	for (const FMegaWaveEnemyEntry& Entry : Enemies)
	{
		if (Entry.EnemyClass_DEPRECATED)
		{
			++Count;
		}
	}
	return Count;
}

void UMegaWaveData::PreSave(FObjectPreSaveContext SaveContext)
{
	Super::PreSave(SaveContext);

	if (SaveContext.IsCooking())
	{
		if (bPendingMigrationSave)
		{
			UE_LOG(LogTemp, Error, TEXT("%s: está en el formato antiguo de oleadas y la migración no se ha guardado; el juego empaquetado podría perder el Blueprint de sus enemigos. Abre el editor, haz Save All y vuelve a cocinar."),
				*GetName());
		}
		return;
	}

	// Guardado en el editor: la clase migrada vive en los Data Assets, que hay que guardar también
	for (const FMegaWaveEnemyEntry& Entry : Enemies)
	{
		if (Entry.EnemyData && Entry.EnemyData->bPendingMigrationSave)
		{
			UE_LOG(LogTemp, Error, TEXT("%s: guarda también %s; si no, perderá el EnemyClass migrado de esta oleada."),
				*GetName(), *Entry.EnemyData->GetName());
		}
	}
}

void UMegaWaveData::PostSaveRoot(FObjectPostSaveRootContext SaveContext)
{
	Super::PostSaveRoot(SaveContext);
	// Guardada sin entradas pendientes: lo que hay en disco ya es el formato nuevo
	if (!SaveContext.IsCooking() && SaveContext.SaveSucceeded() && GetNumUnresolvedLegacyEntries() == 0)
	{
		bPendingMigrationSave = false;
	}
}

#if WITH_EDITOR
EDataValidationResult UMegaWaveData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);

	if (bPendingMigrationSave)
	{
		Context.AddError(FText::FromString(FString::Printf(
			TEXT("%s: migrada del formato antiguo pero sin guardar. Guarda la oleada y sus Data Assets antes de empaquetar."), *GetName())));
		Result = EDataValidationResult::Invalid;
	}
	if (const int32 Unresolved = GetNumUnresolvedLegacyEntries())
	{
		Context.AddError(FText::FromString(FString::Printf(
			TEXT("%s: %d entrada(s) antiguas sin Data Asset válido (mira el Output Log). Crea y asigna su Data Asset."), *GetName(), Unresolved)));
		Result = EDataValidationResult::Invalid;
	}
	if (const int32 Unusable = GetNumEntriesWithoutType())
	{
		Context.AddWarning(FText::FromString(FString::Printf(
			TEXT("%s: %d entrada(s) sin tipo de enemigo; no aparecerán."), *GetName(), Unusable)));
	}
	return Result;
}
#endif
