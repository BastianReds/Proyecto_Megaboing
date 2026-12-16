#include "MegaLevelComponent.h"
#include "MegaXPSubsystem.h"

#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

UMegaLevelComponent::UMegaLevelComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UMegaLevelComponent::BeginPlay()
{
	Super::BeginPlay();

	Level = FMath::Max(1, StartingLevel);
	CurrentXP = 0.f;
	TotalXP = 0.f;

	// El subsistema de XP guarda este componente (no tiene que buscar al jugador) y precalienta las gemas
	if (UMegaXPSubsystem* XPSubsystem = GetWorld()->GetSubsystem<UMegaXPSubsystem>())
	{
		XPSubsystem->RegisterLevelComponent(this);
	}
}

void UMegaLevelComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		if (UMegaXPSubsystem* XPSubsystem = World->GetSubsystem<UMegaXPSubsystem>())
		{
			XPSubsystem->UnregisterLevelComponent(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

float UMegaLevelComponent::GetXPRequiredForLevel(int32 InLevel) const
{
	const int32 SafeLevel = FMath::Max(1, InLevel);
	const float Required = XPPerLevelCurve
		? XPPerLevelCurve->GetFloatValue((float)SafeLevel)
		: FallbackBaseXP + FallbackXPPerLevel * (SafeLevel - 1);
	// Nunca menos de 1: evita subir infinitos niveles con una curva mal puesta
	return FMath::Max(1.f, Required);
}

float UMegaLevelComponent::GetLevelProgress() const
{
	if (IsMaxLevel())
	{
		return 1.f;
	}
	return FMath::Clamp(CurrentXP / GetXPToNextLevel(), 0.f, 1.f);
}

float UMegaLevelComponent::AddXP(float Amount, bool bApplyMultiplier)
{
	if (Amount <= 0.f)
	{
		return 0.f;
	}

	const float Gained = bApplyMultiplier ? Amount * XPMultiplier : Amount;
	if (Gained <= 0.f)
	{
		return 0.f;
	}

	TotalXP += Gained;
	if (IsMaxLevel())
	{
		OnXPGained.Broadcast(this, Gained, CurrentXP, GetXPToNextLevel());
		return Gained;
	}

	CurrentXP += Gained;
	OnXPGained.Broadcast(this, Gained, CurrentXP, GetXPToNextLevel());

	// Puede subir varios niveles de golpe (gema fusionada grande): un evento por nivel
	while (!IsMaxLevel() && CurrentXP >= GetXPToNextLevel())
	{
		CurrentXP -= GetXPToNextLevel();
		++Level;
		OnLevelUp.Broadcast(this, Level);
	}
	if (IsMaxLevel())
	{
		CurrentXP = 0.f;
	}
	return Gained;
}

bool UMegaLevelComponent::ForceLevelUp()
{
	if (IsMaxLevel())
	{
		return false;
	}
	// La XP acumulada del nivel se conserva
	++Level;
	if (IsMaxLevel())
	{
		CurrentXP = 0.f;
	}
	OnLevelUp.Broadcast(this, Level);
	return true;
}

// ---------------------------------------------------------------------------
// Comando de consola de prueba: MegaGiveXP <cantidad>
// ---------------------------------------------------------------------------

#if !UE_BUILD_SHIPPING
static void MegaGiveXPCommand(const TArray<FString>& Args, UWorld* World)
{
	if (!World || Args.Num() < 1 || !Args[0].IsNumeric())
	{
		UE_LOG(LogTemp, Warning, TEXT("Uso: MegaGiveXP <cantidad>"));
		return;
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	UMegaLevelComponent* LevelComponent = Player ? Player->FindComponentByClass<UMegaLevelComponent>() : nullptr;
	if (!LevelComponent)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaGiveXP: el jugador no tiene UMegaLevelComponent."));
		return;
	}

	// Cantidad exacta, sin multiplicador
	const float Amount = FCString::Atof(*Args[0]);
	LevelComponent->AddXP(Amount, false);
	UE_LOG(LogTemp, Log, TEXT("MegaGiveXP: +%.1f XP -> nivel %d, %.1f / %.1f XP (total %.1f)"),
		Amount, LevelComponent->GetLevel(), LevelComponent->GetCurrentXP(),
		LevelComponent->GetXPToNextLevel(), LevelComponent->GetTotalXP());
}

static FAutoConsoleCommandWithWorldAndArgs GMegaGiveXPCommand(
	TEXT("MegaGiveXP"),
	TEXT("Da XP al jugador (sin multiplicador). Uso: MegaGiveXP <cantidad>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaGiveXPCommand));
#endif
