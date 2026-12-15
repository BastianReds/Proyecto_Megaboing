#include "MegaHealthComponent.h"

#include "Engine/World.h"

UMegaHealthComponent::UMegaHealthComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UMegaHealthComponent::BeginPlay()
{
	Super::BeginPlay();

	// Si nadie llamó a InitializeHealth antes, empezamos con la vida al máximo
	if (CurrentHealth <= 0.f && !bIsDead)
	{
		CurrentHealth = MaxHealth;
	}
}

void UMegaHealthComponent::InitializeHealth(float NewMaxHealth)
{
	MaxHealth = FMath::Max(1.f, NewMaxHealth);
	CurrentHealth = MaxHealth;
	bIsDead = false;
	InvulnerableUntil = 0.0;

	OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, 0.f, nullptr);
}

bool UMegaHealthComponent::IsInvulnerable() const
{
	const UWorld* World = GetWorld();
	return World && World->GetTimeSeconds() < InvulnerableUntil;
}

float UMegaHealthComponent::ApplyDamage(float Amount, AActor* DamageCauser)
{
	if (Amount <= 0.f || bIsDead || IsInvulnerable())
	{
		return 0.f;
	}

	const float OldHealth = CurrentHealth;
	CurrentHealth = FMath::Clamp(CurrentHealth - Amount, 0.f, MaxHealth);
	const float Applied = OldHealth - CurrentHealth;

	if (InvulnerabilityDuration > 0.f)
	{
		InvulnerableUntil = GetWorld()->GetTimeSeconds() + InvulnerabilityDuration;
	}

	OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, -Applied, DamageCauser);

	if (CurrentHealth <= 0.f)
	{
		bIsDead = true;
		OnDeath.Broadcast(this, DamageCauser);
	}

	return Applied;
}

float UMegaHealthComponent::Heal(float Amount)
{
	if (Amount <= 0.f || bIsDead)
	{
		return 0.f;
	}

	const float OldHealth = CurrentHealth;
	CurrentHealth = FMath::Min(CurrentHealth + Amount, MaxHealth);
	const float Healed = CurrentHealth - OldHealth;

	if (Healed > 0.f)
	{
		OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, Healed, nullptr);
	}
	return Healed;
}

void UMegaHealthComponent::SetMaxHealth(float NewMaxHealth, bool bHealIncrease)
{
	const float OldMax = MaxHealth;
	const float OldHealth = CurrentHealth;
	MaxHealth = FMath::Max(1.f, NewMaxHealth);

	if (!bIsDead)
	{
		if (bHealIncrease && MaxHealth > OldMax)
		{
			CurrentHealth += MaxHealth - OldMax;
		}
		CurrentHealth = FMath::Min(CurrentHealth, MaxHealth);
	}

	OnHealthChanged.Broadcast(this, CurrentHealth, MaxHealth, CurrentHealth - OldHealth, nullptr);
}
