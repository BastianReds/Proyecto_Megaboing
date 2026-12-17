#include "MegaWaveData.h"
#include "MegaEnemy.h"
#include "MegaEnemyData.h"

#include "Curves/CurveFloat.h"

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
		if (Entry.EnemyData && Entry.SpawnWeight > 0.f && TimeSeconds >= Entry.StartTime)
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
		if (Entry.EnemyData && Entry.SpawnWeight > 0.f && TimeSeconds >= Entry.StartTime)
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
		if (Entry.EnemyData)
		{
			OutTypes.AddUnique(Entry.EnemyData);
		}
	}
}

int32 UMegaWaveData::GetNumEntriesWithoutType() const
{
	int32 Count = 0;
	for (const FMegaWaveEnemyEntry& Entry : Enemies)
	{
		Count += Entry.EnemyData ? 0 : 1;
	}
	return Count;
}

void UMegaWaveData::PostLoad()
{
	Super::PostLoad();

	// Antes la entrada tenía el Blueprint (EnemyClass) y un EnemyData opcional; ahora el tipo
	// (EnemyData) es obligatorio y la clase va dentro de él. Se migra en memoria al cargar:
	// las oleadas viejas siguen funcionando aunque no se vuelvan a guardar los assets
	for (int32 Index = 0; Index < Enemies.Num(); ++Index)
	{
		FMegaWaveEnemyEntry& Entry = Enemies[Index];
		UClass* OldClass = Entry.EnemyClass_DEPRECATED.Get();
		if (!OldClass)
		{
			continue;
		}

		// Sin tipo: el EnemyData que tenía asignado el Blueprint
		if (!Entry.EnemyData)
		{
			if (const AMegaEnemy* Defaults = OldClass->GetDefaultObject<AMegaEnemy>())
			{
				Entry.EnemyData = Defaults->GetEnemyData();
			}
			if (Entry.EnemyData)
			{
				UE_LOG(LogTemp, Warning, TEXT("%s: entrada %d migrada a EnemyData = %s (el de %s). Guarda este asset."),
					*GetName(), Index, *Entry.EnemyData->GetName(), *OldClass->GetName());
			}
		}

		if (!Entry.EnemyData)
		{
			continue;
		}
		Entry.EnemyData->ConditionalPostLoad();

		// La clase pasa al Data Asset si él no tiene ninguna
		if (Entry.EnemyData->EnemyClass.IsNull())
		{
			Entry.EnemyData->EnemyClass = OldClass;
			UE_LOG(LogTemp, Warning, TEXT("%s: EnemyClass = %s copiado desde la oleada %s. Abre y guarda el Data Asset para conservarlo."),
				*Entry.EnemyData->GetName(), *OldClass->GetName(), *GetName());
		}
		else if (Entry.EnemyData->EnemyClass.ToSoftObjectPath() != FSoftObjectPath(OldClass))
		{
			UE_LOG(LogTemp, Warning, TEXT("%s: la entrada %d usaba %s, pero %s ya tiene EnemyClass = %s; se usa el del Data Asset."),
				*GetName(), Index, *OldClass->GetName(), *Entry.EnemyData->GetName(), *Entry.EnemyData->EnemyClass.ToString());
		}
	}

	if (const int32 Empty = GetNumEntriesWithoutType())
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: %d entrada(s) sin EnemyData; no aparecerán. Asigna su tipo de enemigo."), *GetName(), Empty);
	}
}
