#include "MegaUpgradeComponent.h"
#include "MegaLevelUpWidget.h"
#include "MegaUpgradeData.h"
#include "Combat/MegaHealthComponent.h"
#include "Progression/MegaLevelComponent.h"
#include "Run/MegaRunSubsystem.h"
#include "Weapons/MegaWeaponComponent.h"
#include "Weapons/MegaWeaponData.h"
#include "Weapons/MegaWeaponInstance.h"

#include "Blueprint/UserWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

UMegaUpgradeComponent::UMegaUpgradeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;

	RarityWeights.Add(EMegaUpgradeRarity::Common, 100.f);
	RarityWeights.Add(EMegaUpgradeRarity::Uncommon, 60.f);
	RarityWeights.Add(EMegaUpgradeRarity::Rare, 30.f);
	RarityWeights.Add(EMegaUpgradeRarity::Epic, 12.f);
	RarityWeights.Add(EMegaUpgradeRarity::Legendary, 4.f);
}

void UMegaUpgradeComponent::BeginPlay()
{
	Super::BeginPlay();

	if (UMegaLevelComponent* LevelComponent = GetOwner()->FindComponentByClass<UMegaLevelComponent>())
	{
		LevelComponent->OnLevelUp.AddDynamic(this, &UMegaUpgradeComponent::HandleLevelUp);
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: UMegaUpgradeComponent sin UMegaLevelComponent; solo funcionará con QueueLevelUp."),
			*GetNameSafe(GetOwner()));
	}

	if (UMegaHealthComponent* Health = GetOwner()->FindComponentByClass<UMegaHealthComponent>())
	{
		Health->OnDeath.AddDynamic(this, &UMegaUpgradeComponent::HandleOwnerDeath);
	}

	if (AvailableUpgrades.Num() == 0)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: 'Available Upgrades' está vacío; al subir de nivel no habrá mejoras."),
			*GetNameSafe(GetOwner()));
	}
}

bool UMegaUpgradeComponent::IsOwnerDead() const
{
	const UMegaHealthComponent* Health = GetOwner() ? GetOwner()->FindComponentByClass<UMegaHealthComponent>() : nullptr;
	return Health && Health->IsDead();
}

bool UMegaUpgradeComponent::IsRunOver() const
{
	const UMegaRunSubsystem* Run = UMegaRunSubsystem::Get(this);
	return Run && Run->IsRunOver();
}

void UMegaUpgradeComponent::HandleOwnerDeath(UMegaHealthComponent* HealthComponent, AActor* Killer)
{
	// Un muerto no elige mejoras: se descartan los niveles pendientes y se cierra la pantalla
	// restaurando la entrada de juego y deshaciendo SOLO nuestra pausa. El juego tiene que seguir
	// corriendo para la secuencia de muerte (animación, enemigos acercándose en cámara lenta).
	// La cámara lenta usa la dilatación del tiempo, que este componente nunca toca.
	// Una futura pantalla de game over debería abrirse después de "On Level Up Screen Closed"
	// (o con un retraso tras la muerte) para no pisarse con este cierre.
	PendingLevels.Reset();
	CloseScreen();
}

void UMegaUpgradeComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	PendingLevels.Reset();
	CloseScreen();
	Super::EndPlay(EndPlayReason);
}

UMegaWeaponComponent* UMegaUpgradeComponent::GetWeaponComponent() const
{
	return GetOwner() ? GetOwner()->FindComponentByClass<UMegaWeaponComponent>() : nullptr;
}

APlayerController* UMegaUpgradeComponent::GetOwnerPlayerController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	return PC && PC->IsLocalController() ? PC : nullptr;
}

// ---------------------------------------------------------------------------
// Selección de opciones
// ---------------------------------------------------------------------------

int32 UMegaUpgradeComponent::GetUpgradeLevel(const UMegaUpgradeData* Upgrade) const
{
	const int32* Found = UpgradeLevels.Find(Upgrade);
	return Found ? *Found : 0;
}

float UMegaUpgradeComponent::GetUpgradeWeight(const UMegaUpgradeData* Upgrade) const
{
	if (!Upgrade)
	{
		return 0.f;
	}
	const float* RarityWeight = RarityWeights.Find(Upgrade->Rarity);
	return FMath::Max(0.f, (RarityWeight ? *RarityWeight : 1.f) * Upgrade->WeightMultiplier);
}

bool UMegaUpgradeComponent::CanOfferUpgrade(const UMegaUpgradeData* Upgrade) const
{
	if (!Upgrade || GetUpgradeLevel(Upgrade) >= Upgrade->MaxLevel)
	{
		return false;
	}

	const UMegaWeaponComponent* Weapons = GetWeaponComponent();
	switch (Upgrade->Type)
	{
	case EMegaUpgradeType::PlayerStat:
		// Al menos un modificador tiene que cambiar algo (p. ej. multiplicar un 0 no cuenta)
		for (const FMegaPlayerStatModifier& Mod : Upgrade->PlayerModifiers)
		{
			if (WouldPlayerModifierChange(Mod.Stat, Mod.Modifier))
			{
				return true;
			}
		}
		return false;

	case EMegaUpgradeType::NewWeapon:
	{
		// Solo si aún no la tiene y el arma se puede equipar (tipo de instancia válido)
		if (!Upgrade->WeaponToGive || !Weapons || Weapons->FindWeapon(Upgrade->WeaponToGive))
		{
			return false;
		}
		const TSubclassOf<UMegaWeaponInstance> InstanceClass = Upgrade->WeaponToGive->GetInstanceClass();
		return InstanceClass && !InstanceClass->HasAnyClassFlags(CLASS_Abstract);
	}

	case EMegaUpgradeType::WeaponUpgrade:
	{
		// Solo si el arma está equipada y al menos un modificador cambia una estadística que tiene
		const UMegaWeaponInstance* Instance = (Upgrade->TargetWeapon && Weapons) ? Weapons->FindWeapon(Upgrade->TargetWeapon) : nullptr;
		if (!Instance)
		{
			return false;
		}
		for (const FMegaWeaponStatModifier& Mod : Upgrade->WeaponModifiers)
		{
			if (Instance->WouldModifierChange(Mod.Stat, Mod.Modifier))
			{
				return true;
			}
		}
		return false;
	}
	default:
		return false;
	}
}

TArray<FMegaUpgradeOption> UMegaUpgradeComponent::RollUpgradeOptions(int32 Count) const
{
	struct FCandidate
	{
		UMegaUpgradeData* Upgrade;
		float Weight;
	};

	// Candidatas válidas, sin repetir aunque el asset esté dos veces en la lista
	TArray<FCandidate> Candidates;
	TSet<const UMegaUpgradeData*> Seen;
	for (UMegaUpgradeData* Upgrade : AvailableUpgrades)
	{
		if (!Upgrade || Seen.Contains(Upgrade))
		{
			continue;
		}
		Seen.Add(Upgrade);

		const float Weight = GetUpgradeWeight(Upgrade);
		if (Weight > 0.f && CanOfferUpgrade(Upgrade))
		{
			Candidates.Add({ Upgrade, Weight });
		}
	}

	// Sorteo ponderado sin reemplazo: cada elegida sale de la bolsa
	TArray<FMegaUpgradeOption> Result;
	while (Result.Num() < Count && Candidates.Num() > 0)
	{
		float TotalWeight = 0.f;
		for (const FCandidate& Candidate : Candidates)
		{
			TotalWeight += Candidate.Weight;
		}

		float Roll = FMath::FRandRange(0.f, TotalWeight);
		int32 Picked = Candidates.Num() - 1; // Por si el redondeo deja Roll al final
		for (int32 i = 0; i < Candidates.Num(); ++i)
		{
			Roll -= Candidates[i].Weight;
			if (Roll <= 0.f)
			{
				Picked = i;
				break;
			}
		}

		UMegaUpgradeData* Upgrade = Candidates[Picked].Upgrade;
		FMegaUpgradeOption& Option = Result.AddDefaulted_GetRef();
		Option.Upgrade = Upgrade;
		Option.CurrentLevel = GetUpgradeLevel(Upgrade);
		Option.NextLevel = Option.CurrentLevel + 1;
		Option.MaxLevel = Upgrade->MaxLevel;

		Candidates.RemoveAtSwap(Picked);
	}
	return Result;
}

// ---------------------------------------------------------------------------
// Aplicar mejoras
// ---------------------------------------------------------------------------

bool UMegaUpgradeComponent::ApplyUpgrade(UMegaUpgradeData* Upgrade)
{
	if (!CanOfferUpgrade(Upgrade))
	{
		return false;
	}

	UMegaWeaponComponent* Weapons = GetWeaponComponent();
	switch (Upgrade->Type)
	{
	case EMegaUpgradeType::PlayerStat:
		for (const FMegaPlayerStatModifier& Mod : Upgrade->PlayerModifiers)
		{
			ApplyPlayerStatModifier(Mod.Stat, Mod.Modifier);
		}
		break;

	case EMegaUpgradeType::NewWeapon:
		if (!Weapons->AddWeapon(Upgrade->WeaponToGive))
		{
			return false;
		}
		break;

	case EMegaUpgradeType::WeaponUpgrade:
		// Solo la instancia equipada; el Data Asset del arma queda intacto
		if (UMegaWeaponInstance* Instance = Weapons->FindWeapon(Upgrade->TargetWeapon))
		{
			for (const FMegaWeaponStatModifier& Mod : Upgrade->WeaponModifiers)
			{
				Instance->ApplyStatModifier(Mod.Stat, Mod.Modifier);
			}
		}
		break;
	}

	const int32 NewLevel = ++UpgradeLevels.FindOrAdd(Upgrade);
	UE_LOG(LogTemp, Log, TEXT("Mejora aplicada: %s (%d/%d)"), *Upgrade->GetName(), NewLevel, Upgrade->MaxLevel);
	OnUpgradeApplied.Broadcast(Upgrade, NewLevel);
	return true;
}

float UMegaUpgradeComponent::GetPlayerStatValue(EMegaPlayerStat Stat) const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return 0.f;
	}
	const ACharacter* Character = Cast<ACharacter>(Owner);
	const UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	const UMegaHealthComponent* Health = Owner->FindComponentByClass<UMegaHealthComponent>();
	const UMegaLevelComponent* Level = Owner->FindComponentByClass<UMegaLevelComponent>();

	switch (Stat)
	{
	case EMegaPlayerStat::MaxHealth:	return Health ? Health->GetMaxHealth() : 0.f;
	case EMegaPlayerStat::MoveSpeed:	return Move ? Move->MaxWalkSpeed : 0.f;
	case EMegaPlayerStat::JumpVelocity:	return Move ? Move->JumpZVelocity : 0.f;
	case EMegaPlayerStat::AirControl:	return Move ? Move->AirControl : 0.f;
	case EMegaPlayerStat::MagnetRadius:	return Level ? Level->MagnetRadius : 0.f;
	case EMegaPlayerStat::XPMultiplier:	return Level ? Level->XPMultiplier : 0.f;
	default:							return 0.f;
	}
}

bool UMegaUpgradeComponent::ApplyPlayerStatModifier(EMegaPlayerStat Stat, const FMegaModifier& Modifier)
{
	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return false;
	}
	ACharacter* Character = Cast<ACharacter>(Owner);
	UCharacterMovementComponent* Move = Character ? Character->GetCharacterMovement() : nullptr;
	UMegaHealthComponent* Health = Owner->FindComponentByClass<UMegaHealthComponent>();
	UMegaLevelComponent* Level = Owner->FindComponentByClass<UMegaLevelComponent>();

	const float NewValue = ClampPlayerStatValue(Stat, Modifier.Apply(GetPlayerStatValue(Stat)));
	switch (Stat)
	{
	case EMegaPlayerStat::MaxHealth:
		if (!Health) return false;
		Health->SetMaxHealth(NewValue, true);
		return true;
	case EMegaPlayerStat::MoveSpeed:
		if (!Move) return false;
		Move->MaxWalkSpeed = NewValue;
		return true;
	case EMegaPlayerStat::JumpVelocity:
		if (!Move) return false;
		Move->JumpZVelocity = NewValue;
		return true;
	case EMegaPlayerStat::AirControl:
		if (!Move) return false;
		Move->AirControl = NewValue;
		return true;
	case EMegaPlayerStat::MagnetRadius:
		if (!Level) return false;
		Level->MagnetRadius = NewValue;
		return true;
	case EMegaPlayerStat::XPMultiplier:
		if (!Level) return false;
		Level->XPMultiplier = NewValue;
		return true;
	default:
		return false;
	}
}

float UMegaUpgradeComponent::ClampPlayerStatValue(EMegaPlayerStat Stat, float Value)
{
	switch (Stat)
	{
	case EMegaPlayerStat::MaxHealth:	return FMath::Max(1.f, Value); // Igual que SetMaxHealth
	case EMegaPlayerStat::AirControl:	return FMath::Clamp(Value, 0.f, 1.f);
	default:							return FMath::Max(0.f, Value);
	}
}

bool UMegaUpgradeComponent::WouldPlayerModifierChange(EMegaPlayerStat Stat, const FMegaModifier& Modifier) const
{
	// Se compara con el valor que se guardaría de verdad (ya con sus límites)
	const float Current = GetPlayerStatValue(Stat);
	return !FMath::IsNearlyEqual(ClampPlayerStatValue(Stat, Modifier.Apply(Current)), Current);
}

// ---------------------------------------------------------------------------
// Cola de niveles y pantalla
// ---------------------------------------------------------------------------

void UMegaUpgradeComponent::HandleLevelUp(UMegaLevelComponent* LevelComponent, int32 NewLevel)
{
	QueueLevelUp(NewLevel);
}

void UMegaUpgradeComponent::QueueLevelUp(int32 NewLevel)
{
	// El imán puede seguir dando XP al cadáver o tras ganar: sin partida no hay pantalla de mejoras
	if (IsOwnerDead() || IsRunOver())
	{
		return;
	}

	PendingLevels.Add(NewLevel);

	// Si la pantalla ya está abierta, o la cola se está procesando ahora mismo (p. ej. aplicar una
	// mejora dio XP y subió otro nivel), este nivel solo se añade y espera su turno
	if (!bScreenOpen && !bProcessingQueue)
	{
		ShowNextLevelUp();
	}
}

void UMegaUpgradeComponent::ShowNextLevelUp()
{
	if (IsOwnerDead() || IsRunOver())
	{
		PendingLevels.Reset();
	}

	TGuardValue<bool> ProcessingGuard(bProcessingQueue, true);

	while (PendingLevels.Num() > 0)
	{
		const int32 Level = PendingLevels[0];
		TArray<FMegaUpgradeOption> Options = RollUpgradeOptions(NumOptions);

		if (Options.Num() == 0)
		{
			UE_LOG(LogTemp, Log, TEXT("Nivel %d: no hay mejoras válidas; se salta la pantalla."), Level);
			PendingLevels.RemoveAt(0);
			continue;
		}

		FString Names;
		for (const FMegaUpgradeOption& Option : Options)
		{
			Names += FString::Printf(TEXT(" [%s %d/%d]"), *GetNameSafe(Option.Upgrade), Option.NextLevel, Option.MaxLevel);
		}
		UE_LOG(LogTemp, Log, TEXT("Nivel %d: opciones%s"), Level, *Names);

		// Sin widget (o sin jugador local): elige una al azar para no quedarse en pausa
		if (!OpenScreen())
		{
			// El nivel sale de la cola ANTES de aplicar: si la mejora sube otro nivel, este se añade al final
			PendingLevels.RemoveAt(0);

			// Prueba las opciones en orden aleatorio hasta que una se aplique de verdad
			UMegaUpgradeData* Picked = nullptr;
			while (Options.Num() > 0 && !Picked)
			{
				const int32 Index = FMath::RandRange(0, Options.Num() - 1);
				if (ApplyUpgrade(Options[Index].Upgrade))
				{
					Picked = Options[Index].Upgrade;
				}
				Options.RemoveAtSwap(Index);
			}
			const FString Message = FString::Printf(
				TEXT("Mejoras: asigna 'Level Up Widget Class' en el componente de mejoras del jugador. Elegida al azar: %s"),
				*GetNameSafe(Picked));
			UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 6.f, FColor::Orange, Message);
			}
#endif
			continue;
		}

		CurrentOptions = MoveTemp(Options);
		LevelUpWidget->ShowOptions(this, CurrentOptions, Level, PendingLevels.Num() - 1);
		OnLevelUpOptionsShown.Broadcast(CurrentOptions, Level);
		return;
	}

	CloseScreen();
}

bool UMegaUpgradeComponent::SelectOption(int32 OptionIndex)
{
	if (!CanSelectOption(OptionIndex))
	{
		return false;
	}

	UMegaUpgradeData* Upgrade = CurrentOptions[OptionIndex].Upgrade;
	CurrentOptions.Reset();

	if (!ApplyUpgrade(Upgrade))
	{
		// No se pudo aplicar: el nivel NO se gasta, se vuelven a sortear opciones para él
		UE_LOG(LogTemp, Warning, TEXT("Mejoras: no se pudo aplicar %s; se vuelven a sortear las opciones."), *GetNameSafe(Upgrade));
		ShowNextLevelUp();
		return false;
	}

	if (PendingLevels.Num() > 0)
	{
		PendingLevels.RemoveAt(0);
	}

	// Siguiente nivel en cola (con opciones nuevas) o cerrar y reanudar
	ShowNextLevelUp();
	return true;
}

bool UMegaUpgradeComponent::OpenScreen()
{
	if (bScreenOpen)
	{
		return true;
	}

	APlayerController* PC = GetOwnerPlayerController();
	if (!PC || !LevelUpWidgetClass)
	{
		return false;
	}

	if (!LevelUpWidget)
	{
		LevelUpWidget = CreateWidget<UMegaLevelUpWidget>(PC, LevelUpWidgetClass);
		if (!LevelUpWidget)
		{
			return false;
		}
	}
	if (!LevelUpWidget->IsInViewport())
	{
		LevelUpWidget->AddToViewport(WidgetZOrder);
	}

	if (bPauseGameOnLevelUp && !UGameplayStatics::IsGamePaused(this))
	{
		bPausedByUs = UGameplayStatics::SetGamePaused(this, true);
	}

	// Ratón visible y entrada solo para la interfaz mientras se elige
	bSavedShowMouseCursor = PC->bShowMouseCursor;
	PC->bShowMouseCursor = true;
	FInputModeUIOnly InputMode;
	InputMode.SetWidgetToFocus(LevelUpWidget->TakeWidget());
	InputMode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(InputMode);

	ScreenController = PC;
	bScreenOpen = true;
	return true;
}

void UMegaUpgradeComponent::CloseScreen()
{
	if (!bScreenOpen)
	{
		return;
	}
	bScreenOpen = false;
	CurrentOptions.Reset();

	if (LevelUpWidget)
	{
		LevelUpWidget->RemoveFromParent();
	}

	// El controlador guardado al abrir: el personaje puede haberlo perdido (destruido, sin poseer)
	APlayerController* PC = ScreenController.Get();
	ScreenController.Reset();

	if (!PC)
	{
		PC = GetOwnerPlayerController();
	}
	if (PC)
	{
		PC->bShowMouseCursor = bSavedShowMouseCursor;
		PC->SetInputMode(FInputModeGameOnly());
	}

	if (bPausedByUs)
	{
		UGameplayStatics::SetGamePaused(this, false);
		bPausedByUs = false;
	}

	OnLevelUpScreenClosed.Broadcast();
}

// ---------------------------------------------------------------------------
// Comando de consola de prueba: MegaLevelUp [cantidad]
// ---------------------------------------------------------------------------

#if !UE_BUILD_SHIPPING
static void MegaLevelUpCommand(const TArray<FString>& Args, UWorld* World)
{
	const int32 Count = (Args.Num() > 0 && Args[0].IsNumeric()) ? FMath::Clamp(FCString::Atoi(*Args[0]), 1, 50) : 1;

	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	UMegaUpgradeComponent* Upgrades = Player ? Player->FindComponentByClass<UMegaUpgradeComponent>() : nullptr;
	if (!Upgrades)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaLevelUp: el jugador no tiene UMegaUpgradeComponent (¿estás en Play?)."));
		return;
	}

	UMegaLevelComponent* LevelComponent = Player->FindComponentByClass<UMegaLevelComponent>();
	for (int32 i = 0; i < Count; ++i)
	{
		// Sube el nivel de verdad (OnLevelUp encola la pantalla); en el nivel máximo solo encola la pantalla
		if (!LevelComponent || !LevelComponent->ForceLevelUp())
		{
			Upgrades->QueueLevelUp(LevelComponent ? LevelComponent->GetLevel() : 0);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("MegaLevelUp: +%d nivel(es). Pantallas en cola: %d"), Count, Upgrades->GetPendingLevelUps());
}

static FAutoConsoleCommandWithWorldAndArgs GMegaLevelUpCommand(
	TEXT("MegaLevelUp"),
	TEXT("Sube de nivel al jugador 0 y abre la pantalla de mejoras. Uso: MegaLevelUp [cantidad]"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaLevelUpCommand));
#endif
