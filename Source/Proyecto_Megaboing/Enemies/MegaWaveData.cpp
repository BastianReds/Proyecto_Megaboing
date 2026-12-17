#include "MegaWaveData.h"
#include "MegaEnemyData.h"

#include "Curves/CurveFloat.h"
#include "Misc/DataValidation.h"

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

#if WITH_EDITOR
EDataValidationResult UMegaWaveData::IsDataValid(FDataValidationContext& Context) const
{
	const EDataValidationResult Result = Super::IsDataValid(Context);
	if (const int32 Unusable = GetNumEntriesWithoutType())
	{
		Context.AddWarning(FText::FromString(FString::Printf(
			TEXT("%s: %d entrada(s) sin EnemyData; no aparecerán."), *GetName(), Unusable)));
	}
	return Result;
}
#endif
