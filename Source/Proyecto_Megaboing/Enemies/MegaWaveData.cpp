#include "MegaWaveData.h"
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
