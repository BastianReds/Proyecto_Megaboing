#include "MegaXPSubsystem.h"
#include "MegaLevelComponent.h"
#include "MegaXPGem.h"

#include "Engine/Engine.h"
#include "Engine/World.h"

// Las guardadas se dejan lejos y ocultas
static const FVector GemStorageLocation(0.f, 0.f, -100000.f);

bool UMegaXPSubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

void UMegaXPSubsystem::Deinitialize()
{
	ActiveGems.Reset();
	FreeGems.Reset();
	LevelComponent.Reset();
	Super::Deinitialize();
}

TStatId UMegaXPSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UMegaXPSubsystem, STATGROUP_Tickables);
}

void UMegaXPSubsystem::RegisterLevelComponent(UMegaLevelComponent* InLevelComponent)
{
	if (!InLevelComponent)
	{
		return;
	}
	LevelComponent = InLevelComponent;

	if (!InLevelComponent->GemClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: UMegaLevelComponent no tiene GemClass; los enemigos no soltarán XP."),
			*GetNameSafe(InLevelComponent->GetOwner()));
		return;
	}
	Prewarm(InLevelComponent->GemPrewarmCount);
}

void UMegaXPSubsystem::UnregisterLevelComponent(UMegaLevelComponent* InLevelComponent)
{
	if (LevelComponent.Get() == InLevelComponent)
	{
		LevelComponent.Reset();
	}
}

// ---------------------------------------------------------------------------
// Pool
// ---------------------------------------------------------------------------

AMegaXPGem* UMegaXPSubsystem::SpawnPooledGem()
{
	UWorld* World = GetWorld();
	const UMegaLevelComponent* Settings = LevelComponent.Get();
	if (!World || !Settings || !Settings->GemClass || Settings->GemClass->HasAnyClassFlags(CLASS_Abstract))
	{
		return nullptr;
	}

	FActorSpawnParameters SpawnParams;
	SpawnParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AMegaXPGem* Gem = World->SpawnActor<AMegaXPGem>(Settings->GemClass, GemStorageLocation, FRotator::ZeroRotator, SpawnParams);
	if (Gem)
	{
		Gem->DeactivateGem();
#if WITH_EDITOR
		Gem->SetFolderPath(TEXT("Pool/XPGems"));
#endif
	}
	return Gem;
}

void UMegaXPSubsystem::Prewarm(int32 Count)
{
	while (FreeGems.Num() + ActiveGems.Num() < Count)
	{
		AMegaXPGem* Gem = SpawnPooledGem();
		if (!Gem)
		{
			break;
		}
		FreeGems.Add(Gem);
	}
}

AMegaXPGem* UMegaXPSubsystem::AcquireGem(const FVector& Location, float Value)
{
	const UMegaLevelComponent* Settings = LevelComponent.Get();

	AMegaXPGem* Gem = nullptr;
	while (!Gem && FreeGems.Num() > 0)
	{
		AMegaXPGem* Candidate = FreeGems.Pop(EAllowShrinking::No);
		// Si se cambió GemClass en mitad de la partida, las viejas se descartan
		if (IsValid(Candidate) && Settings && Candidate->GetClass() == Settings->GemClass.Get())
		{
			Gem = Candidate;
		}
		else if (IsValid(Candidate))
		{
			Candidate->Destroy();
		}
	}
	if (!Gem)
	{
		Gem = SpawnPooledGem();
	}
	if (Gem)
	{
		Gem->ActivateGem(Location, Value);
		ActiveGems.Add(Gem);
	}
	return Gem;
}

void UMegaXPSubsystem::ReleaseGemAt(int32 ActiveIndex)
{
	AMegaXPGem* Gem = ActiveGems[ActiveIndex];
	ActiveGems.RemoveAtSwap(ActiveIndex, EAllowShrinking::No);
	if (IsValid(Gem))
	{
		Gem->DeactivateGem();
		FreeGems.Add(Gem);
	}
}

// ---------------------------------------------------------------------------
// Soltar XP
// ---------------------------------------------------------------------------

void UMegaXPSubsystem::DropXP(FVector GroundLocation, float Amount)
{
	const UMegaLevelComponent* Settings = LevelComponent.Get();
	if (Amount <= 0.f || !Settings)
	{
		return;
	}
	if (!Settings->GemClass)
	{
		if (!bWarnedMissingGemClass)
		{
			bWarnedMissingGemClass = true;
			const FString Message = TEXT("XP: falta GemClass en el UMegaLevelComponent del jugador; no aparecen gemas.");
			UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 8.f, FColor::Orange, Message);
			}
		}
		return;
	}

	const FVector Location = GroundLocation + FVector(0.f, 0.f, Settings->GemDropHeight);

	// Tope de gemas: la XP se suma a la gema quieta más cercana
	if (Settings->MaxActiveGems > 0 && ActiveGems.Num() >= Settings->MaxActiveGems)
	{
		if (AMegaXPGem* Nearest = FindNearestIdleGem(Location))
		{
			Nearest->AddXPValue(Amount);
			return;
		}
	}

	AcquireGem(Location, Amount);
}

AMegaXPGem* UMegaXPSubsystem::FindNearestIdleGem(const FVector& Location) const
{
	AMegaXPGem* Best = nullptr;
	double BestDistSq = TNumericLimits<double>::Max();
	for (AMegaXPGem* Gem : ActiveGems)
	{
		if (!IsValid(Gem) || Gem->IsMagnetized())
		{
			continue;
		}
		const double DistSq = FVector::DistSquared(Gem->GetActorLocation(), Location);
		if (DistSq < BestDistSq)
		{
			BestDistSq = DistSq;
			Best = Gem;
		}
	}
	return Best;
}

// ---------------------------------------------------------------------------
// Tick: imán, recogida y fusión
// ---------------------------------------------------------------------------

void UMegaXPSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);

	if (ActiveGems.Num() == 0 || !LevelComponent.IsValid())
	{
		return;
	}

	UpdateMagnet(DeltaTime);

	const UMegaLevelComponent* Settings = LevelComponent.Get();
	if (Settings && Settings->bMergeGems)
	{
		TimeUntilMerge -= DeltaTime;
		if (TimeUntilMerge <= 0.f)
		{
			TimeUntilMerge = Settings->MergeCheckInterval;
			MergeGems();
		}
	}
}

void UMegaXPSubsystem::UpdateMagnet(float DeltaTime)
{
	UMegaLevelComponent* Level = LevelComponent.Get();
	const AActor* Player = Level ? Level->GetOwner() : nullptr;
	if (!Player)
	{
		return;
	}

	const FVector PlayerLocation = Player->GetActorLocation();
	const double MagnetRadiusSq = FMath::Square((double)Level->MagnetRadius);

	// La búsqueda de gemas nuevas en el radio es periódica; el movimiento de las que ya vuelan, cada frame
	TimeUntilMagnetCheck -= DeltaTime;
	const bool bCheckMagnet = TimeUntilMagnetCheck <= 0.f;
	if (bCheckMagnet)
	{
		TimeUntilMagnetCheck = Level->MagnetCheckInterval;
	}

	for (int32 i = ActiveGems.Num() - 1; i >= 0; --i)
	{
		AMegaXPGem* Gem = ActiveGems[i];
		if (!IsValid(Gem))
		{
			ActiveGems.RemoveAtSwap(i, EAllowShrinking::No);
			continue;
		}

		const FVector GemLocation = Gem->GetActorLocation();
		const FVector ToPlayer = PlayerLocation - GemLocation;
		const double DistSq = ToPlayer.SizeSquared();

		if (!Gem->IsMagnetized())
		{
			if (!bCheckMagnet || DistSq > MagnetRadiusSq)
			{
				continue;
			}
			Gem->StartMagnet(Level->MagnetInitialSpeed);
		}

		// Acelera hacia el jugador
		Gem->MagnetSpeed = FMath::Min(Gem->MagnetSpeed + Level->MagnetAcceleration * DeltaTime, Level->MagnetMaxSpeed);
		const float Step = Gem->MagnetSpeed * DeltaTime;
		const double Dist = FMath::Sqrt(DistSq);

		if (Dist <= Level->CollectRadius + Step)
		{
			// Recogida
			const float Value = Gem->GetXPValue();
			Gem->NotifyCollected();
			ReleaseGemAt(i);
			Level->AddXP(Value);
			continue;
		}

		Gem->SetActorLocation(GemLocation + ToPlayer / Dist * Step);
	}
}

void UMegaXPSubsystem::MergeGems()
{
	const UMegaLevelComponent* Settings = LevelComponent.Get();
	if (!Settings || ActiveGems.Num() <= Settings->MergeWhenMoreThan)
	{
		return;
	}

	// Agrupa las gemas quietas por zonas de MergeCellSize (rejilla: barato, sin colisiones)
	const double CellSize = FMath::Max(10.f, Settings->MergeCellSize);
	TMap<FIntPoint, TArray<int32, TInlineAllocator<8>>> Cells;
	for (int32 i = 0; i < ActiveGems.Num(); ++i)
	{
		const AMegaXPGem* Gem = ActiveGems[i];
		if (!IsValid(Gem) || Gem->IsMagnetized())
		{
			continue;
		}
		const FVector Location = Gem->GetActorLocation();
		const FIntPoint Cell(FMath::FloorToInt32(Location.X / CellSize), FMath::FloorToInt32(Location.Y / CellSize));
		Cells.FindOrAdd(Cell).Add(i);
	}

	// En cada zona con muchas, todas se suman en la primera, que se mueve al centro del grupo
	TArray<int32> ToRelease;
	for (const auto& Pair : Cells)
	{
		const auto& Indices = Pair.Value;
		if (Indices.Num() < Settings->MinGemsToMerge)
		{
			continue;
		}

		AMegaXPGem* Keeper = ActiveGems[Indices[0]];
		FVector Center = Keeper->GetActorLocation();
		float ExtraValue = 0.f;
		for (int32 k = 1; k < Indices.Num(); ++k)
		{
			const AMegaXPGem* Other = ActiveGems[Indices[k]];
			ExtraValue += Other->GetXPValue();
			Center += Other->GetActorLocation();
			ToRelease.Add(Indices[k]);
		}
		Keeper->SetActorLocation(Center / Indices.Num());
		Keeper->AddXPValue(ExtraValue);
	}

	// De mayor a menor índice para que RemoveAtSwap no mueva una que aún falta por quitar
	ToRelease.Sort([](int32 A, int32 B) { return A > B; });
	for (int32 Index : ToRelease)
	{
		ReleaseGemAt(Index);
	}
}
