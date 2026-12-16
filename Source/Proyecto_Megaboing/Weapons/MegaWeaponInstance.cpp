#include "MegaWeaponInstance.h"
#include "MegaWeaponComponent.h"
#include "MegaWeaponData.h"
#include "Enemies/MegaEnemy.h"
#include "Enemies/MegaEnemySubsystem.h"

#include "Engine/World.h"
#include "GameFramework/Actor.h"

namespace
{
	// Límite de ataques en un mismo frame (armas muy rápidas con pocos FPS)
	constexpr int32 MaxAttacksPerTick = 8;
}

void UMegaWeaponInstance::InitializeFromData(UMegaWeaponData* InData)
{
	WeaponData = InData;
	if (!InData)
	{
		return;
	}
	Range = InData->Range;
	AimDirection = InData->AimDirection;
	AimConeAngle = InData->AimConeAngle;
	BaseDamage = InData->BaseDamage;
	AttackInterval = InData->AttackInterval;
	CooldownRemaining = 0.f;
	TimeUntilConeSearch = 0.f;
	IntStatAccumulators.Reset();
}

float UMegaWeaponInstance::GetIntStatValue(EMegaWeaponStat Stat, int32 IntValue) const
{
	const float* Accumulated = IntStatAccumulators.Find(Stat);
	return (Accumulated && FMath::RoundToInt(*Accumulated) == IntValue) ? *Accumulated : (float)IntValue;
}

int32 UMegaWeaponInstance::SetIntStatValue(EMegaWeaponStat Stat, float NewValue, int32 MinValue)
{
	const float Clamped = FMath::Max((float)MinValue, NewValue);
	IntStatAccumulators.Add(Stat, Clamped);
	return FMath::RoundToInt(Clamped);
}

UMegaWeaponComponent* UMegaWeaponInstance::GetWeaponComponent() const
{
	return Cast<UMegaWeaponComponent>(GetOuter());
}

UWorld* UMegaWeaponInstance::GetWorld() const
{
	if (HasAnyFlags(RF_ClassDefaultObject))
	{
		return nullptr;
	}
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetWorld() : nullptr;
}

float UMegaWeaponInstance::GetCooldownDuration() const
{
	return AttackInterval;
}

float UMegaWeaponInstance::GetDamagePerSecond() const
{
	const float Cooldown = GetCooldownDuration();
	return Cooldown > 0.f ? BaseDamage / Cooldown : 0.f;
}

bool UMegaWeaponInstance::Fire(AActor* Target)
{
	// La base no sabe atacar: cada tipo de arma (proyectiles, aura...) lo implementa
	return false;
}

bool UMegaWeaponInstance::IsDirectionInAimZone(FVector Direction) const
{
	if (AimDirection == EMegaWeaponAimDirection::Any || AimConeAngle >= 360.f)
	{
		return true;
	}

	const UMegaWeaponComponent* Component = GetWeaponComponent();
	if (!Component)
	{
		return false;
	}

	// Todo en el plano horizontal: la altura del enemigo no cuenta
	Direction.Z = 0.f;
	if (!Direction.Normalize())
	{
		return true; // Encima o debajo del jugador
	}

	const FRotator AimRotation = Component->GetAimRotation();
	const FVector Forward = AimRotation.Vector();
	const FVector Right = FRotationMatrix(AimRotation).GetUnitAxis(EAxis::Y);
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(AimConeAngle * 0.5f));

	switch (AimDirection)
	{
	case EMegaWeaponAimDirection::Front:
		return FVector::DotProduct(Direction, Forward) >= MinDot;
	case EMegaWeaponAimDirection::Back:
		return FVector::DotProduct(Direction, -Forward) >= MinDot;
	case EMegaWeaponAimDirection::Sides:
		// Cono a la derecha o cono a la izquierda
		return FMath::Abs(FVector::DotProduct(Direction, Right)) >= MinDot;
	default:
		return true;
	}
}

AActor* UMegaWeaponInstance::SelectTarget(AActor* SharedNearestTarget)
{
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	const AActor* OwnerActor = Component ? Component->GetOwner() : nullptr;
	if (!OwnerActor)
	{
		return nullptr;
	}
	const FVector Origin = OwnerActor->GetActorLocation();
	const float EffectiveRange = Component->GetEffectiveRange(Range);

	// Sin restricción de dirección: sirve el más cercano que ya buscó el componente
	if (AimDirection == EMegaWeaponAimDirection::Any)
	{
		const bool bInRange = IsValid(SharedNearestTarget)
			&& FVector::DistSquared(Origin, SharedNearestTarget->GetActorLocation()) <= FMath::Square(EffectiveRange);
		return bInRange ? SharedNearestTarget : nullptr;
	}

	// Con cono: búsqueda propia, solo cuando el arma está lista y espaciada si no encuentra nada
	if (TimeUntilConeSearch > 0.f)
	{
		return nullptr;
	}

	UWorld* World = GetWorld();
	UMegaEnemySubsystem* Enemies = World ? World->GetSubsystem<UMegaEnemySubsystem>() : nullptr;
	AMegaEnemy* Found = Enemies
		? Enemies->FindNearestEnemyMatching(Origin, EffectiveRange, [this](const FVector& ToEnemy)
			{
				return IsDirectionInAimZone(ToEnemy);
			})
		: nullptr;

	if (!Found)
	{
		TimeUntilConeSearch = Component->TargetRefreshInterval;
	}
	return Found;
}

void UMegaWeaponInstance::TickWeapon(float DeltaSeconds, AActor* SharedNearestTarget)
{
	UpdateWeapon(DeltaSeconds);

	TimeUntilConeSearch -= DeltaSeconds;
	CooldownRemaining -= DeltaSeconds;
	if (CooldownRemaining > 0.f)
	{
		return;
	}

	AActor* Target = SelectTarget(SharedNearestTarget);
	if (!Target)
	{
		// Cargada, esperando objetivo
		CooldownRemaining = 0.f;
		return;
	}

	// Puede disparar varias veces en un frame si la cadencia es mayor que los FPS
	const float Cooldown = FMath::Max(GetCooldownDuration(), MinCooldown);
	for (int32 Attacks = 0; CooldownRemaining <= 0.f && Attacks < MaxAttacksPerTick; ++Attacks)
	{
		if (!Fire(Target))
		{
			CooldownRemaining = 0.f;
			return;
		}
		CooldownRemaining += Cooldown;
	}
	// No acumular ataques atrasados
	CooldownRemaining = FMath::Max(CooldownRemaining, 0.f);
}

// ---------------------------------------------------------------------------
// Mejoras
// ---------------------------------------------------------------------------

bool UMegaWeaponInstance::SupportsStat(EMegaWeaponStat Stat) const
{
	float Unused = 0.f;
	return GetStatValue(Stat, Unused);
}

float UMegaWeaponInstance::GetStatValueForUI(EMegaWeaponStat Stat) const
{
	float Value = 0.f;
	GetStatValue(Stat, Value);
	return Value;
}

bool UMegaWeaponInstance::WouldModifierChange(EMegaWeaponStat Stat, const FMegaModifier& Modifier) const
{
	float Current = 0.f;
	if (!GetStatValue(Stat, Current))
	{
		return false;
	}
	// Se compara con el valor que se guardaría de verdad (ya con sus límites)
	float NewValue = Modifier.Apply(Current);
	return ClampStatValue(Stat, NewValue) && !FMath::IsNearlyEqual(NewValue, Current);
}

bool UMegaWeaponInstance::ApplyStatModifier(EMegaWeaponStat Stat, const FMegaModifier& Modifier)
{
	float Current = 0.f;
	if (!GetStatValue(Stat, Current))
	{
		return false;
	}
	return SetStatValue(Stat, Modifier.Apply(Current));
}

bool UMegaWeaponInstance::GetStatValue(EMegaWeaponStat Stat, float& OutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::Damage:
		OutValue = BaseDamage;
		return true;
	case EMegaWeaponStat::AttackSpeed:
		// Ataques por segundo reales: el tick nunca ataca más a menudo que MinCooldown
		OutValue = 1.f / FMath::Max(AttackInterval, MinCooldown);
		return true;
	case EMegaWeaponStat::Range:
		OutValue = Range;
		return true;
	default:
		return false;
	}
}

bool UMegaWeaponInstance::ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::Damage:
	case EMegaWeaponStat::Range:
		InOutValue = FMath::Max(0.f, InOutValue);
		return true;
	case EMegaWeaponStat::AttackSpeed:
		// El tick nunca ataca más a menudo que MinCooldown
		InOutValue = FMath::Clamp(InOutValue, 0.01f, 1.f / MinCooldown);
		return true;
	default:
		return false;
	}
}

bool UMegaWeaponInstance::SetStatValue(EMegaWeaponStat Stat, float NewValue)
{
	if (!UMegaWeaponInstance::ClampStatValue(Stat, NewValue))
	{
		return false;
	}
	switch (Stat)
	{
	case EMegaWeaponStat::Damage:		BaseDamage = NewValue; return true;
	case EMegaWeaponStat::AttackSpeed:	AttackInterval = 1.f / NewValue; return true;
	case EMegaWeaponStat::Range:		Range = NewValue; return true;
	default:							return false;
	}
}
