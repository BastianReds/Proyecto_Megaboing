#include "MegaWeaponComponent.h"
#include "MegaProjectilePoolSubsystem.h"
#include "MegaProjectileWeaponInstance.h"
#include "MegaWeaponData.h"
#include "MegaWeaponInstance.h"
#include "Combat/MegaHealthComponent.h"
#include "Enemies/MegaEnemy.h"
#include "Enemies/MegaEnemySubsystem.h"

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	// Tope de proyectiles que se precalientan por arma al equiparla
	constexpr int32 MaxPrewarmPerWeapon = 200;
}

UMegaWeaponComponent::UMegaWeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}

void UMegaWeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	for (UMegaWeaponData* Data : StartingWeapons)
	{
		AddWeapon(Data);
	}
}

UMegaWeaponInstance* UMegaWeaponComponent::AddWeapon(UMegaWeaponData* WeaponData)
{
	if (!WeaponData)
	{
		return nullptr;
	}
	if (UMegaWeaponInstance* Existing = FindWeapon(WeaponData))
	{
		return Existing;
	}

	const TSubclassOf<UMegaWeaponInstance> InstanceClass = WeaponData->GetInstanceClass();
	if (!InstanceClass || InstanceClass->HasAnyClassFlags(CLASS_Abstract))
	{
		UE_LOG(LogTemp, Warning, TEXT("%s: el arma %s no tiene un tipo de instancia válido."), *GetNameSafe(GetOwner()), *WeaponData->GetName());
		return nullptr;
	}

	UMegaWeaponInstance* Instance = NewObject<UMegaWeaponInstance>(this, InstanceClass);
	Instance->InitializeFromData(WeaponData);
	EquippedWeapons.Add(Instance);

	// Crea los proyectiles que va a necesitar antes de que empiece a disparar
	if (const UMegaProjectileWeaponInstance* ProjectileWeapon = Cast<UMegaProjectileWeaponInstance>(Instance))
	{
		if (!ProjectileWeapon->HasValidProjectileClass())
		{
			const FString Message = FString::Printf(
				TEXT("Arma %s: asigna 'Projectile Class' (un Blueprint hijo de MegaProjectile con malla) en el Data Asset. No disparará hasta entonces."),
				*WeaponData->GetName());
			UE_LOG(LogTemp, Warning, TEXT("%s"), *Message);
#if !UE_BUILD_SHIPPING
			if (GEngine)
			{
				GEngine->AddOnScreenDebugMessage(-1, 10.f, FColor::Orange, Message);
			}
#endif
		}
		else if (UMegaProjectilePoolSubsystem* Pool = GetWorld() ? GetWorld()->GetSubsystem<UMegaProjectilePoolSubsystem>() : nullptr)
		{
			Pool->Prewarm(ProjectileWeapon->ProjectileClass,
				FMath::Min(ProjectileWeapon->EstimateProjectilesInFlight(), MaxPrewarmPerWeapon));
		}
	}

	OnWeaponAdded.Broadcast(Instance);
	return Instance;
}

bool UMegaWeaponComponent::RemoveWeapon(UMegaWeaponData* WeaponData)
{
	return EquippedWeapons.RemoveAll([WeaponData](const UMegaWeaponInstance* Instance)
	{
		return Instance && Instance->GetWeaponData() == WeaponData;
	}) > 0;
}

UMegaWeaponInstance* UMegaWeaponComponent::FindWeapon(const UMegaWeaponData* WeaponData) const
{
	for (UMegaWeaponInstance* Instance : EquippedWeapons)
	{
		if (Instance && Instance->GetWeaponData() == WeaponData)
		{
			return Instance;
		}
	}
	return nullptr;
}

FVector UMegaWeaponComponent::GetMuzzleLocation() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}

	if (!MuzzleSocketName.IsNone())
	{
		const ACharacter* Character = Cast<ACharacter>(Owner);
		const USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : Owner->FindComponentByClass<USkeletalMeshComponent>();
		if (Mesh && Mesh->DoesSocketExist(MuzzleSocketName))
		{
			return Mesh->GetSocketLocation(MuzzleSocketName);
		}
	}
	return Owner->GetActorTransform().TransformPosition(MuzzleOffset);
}

FRotator UMegaWeaponComponent::GetAimRotation() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FRotator::ZeroRotator;
	}
	const APawn* Pawn = Cast<APawn>(Owner);
	const float Yaw = (Pawn && Pawn->GetController())
		? Pawn->GetControlRotation().Yaw
		: Owner->GetActorRotation().Yaw;
	return FRotator(0.f, Yaw, 0.f);
}

float UMegaWeaponComponent::GetEffectiveRange(float WeaponRange) const
{
	return MaxTargetRange > 0.f ? FMath::Min(WeaponRange, MaxTargetRange) : WeaponRange;
}

bool UMegaWeaponComponent::IsOwnerDead() const
{
	const AActor* Owner = GetOwner();
	const UMegaHealthComponent* Health = Owner ? Owner->FindComponentByClass<UMegaHealthComponent>() : nullptr;
	return Health && Health->IsDead();
}

void UMegaWeaponComponent::RefreshTarget()
{
	CurrentTarget = nullptr;

	UWorld* World = GetWorld();
	UMegaEnemySubsystem* Enemies = World ? World->GetSubsystem<UMegaEnemySubsystem>() : nullptr;
	if (!Enemies || !GetOwner())
	{
		return;
	}

	// Basta buscar hasta el rango del arma de mayor alcance: el más cercano sirve para todas
	float SearchRange = 0.f;
	for (const UMegaWeaponInstance* Instance : EquippedWeapons)
	{
		if (Instance)
		{
			SearchRange = FMath::Max(SearchRange, Instance->Range);
		}
	}
	SearchRange = GetEffectiveRange(SearchRange);
	if (SearchRange <= 0.f)
	{
		return;
	}

	CurrentTarget = Enemies->FindNearestEnemy(GetOwner()->GetActorLocation(), SearchRange);
}

void UMegaWeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	if (!bWeaponsEnabled || EquippedWeapons.Num() == 0 || IsOwnerDead())
	{
		return;
	}

	// Búsqueda periódica; también inmediata si el objetivo murió o desapareció
	TimeUntilTargetRefresh -= DeltaTime;
	const AMegaEnemy* TargetEnemy = Cast<AMegaEnemy>(CurrentTarget.Get());
	const bool bTargetLost = !CurrentTarget.IsValid() || (TargetEnemy && TargetEnemy->IsDead());
	if (TimeUntilTargetRefresh <= 0.f || bTargetLost)
	{
		RefreshTarget();
		TimeUntilTargetRefresh = TargetRefreshInterval;
	}

	AActor* Target = CurrentTarget.Get();
	// Copia: un arma podría añadir/quitar armas al disparar (mejoras futuras)
	const TArray<TObjectPtr<UMegaWeaponInstance>> Weapons = EquippedWeapons;
	for (UMegaWeaponInstance* Instance : Weapons)
	{
		if (Instance)
		{
			Instance->TickWeapon(DeltaTime, Target);
		}
	}
}

void UMegaWeaponComponent::NotifyWeaponFired(UMegaWeaponInstance* Weapon, AActor* Target, const FVector& MuzzleLocation)
{
	OnWeaponFired.Broadcast(Weapon, Target, MuzzleLocation);
}

void UMegaWeaponComponent::NotifyMeleeAttack(const FMegaMeleeAttackInfo& AttackInfo)
{
	OnMeleeAttack.Broadcast(AttackInfo);
}

// ---------------------------------------------------------------------------
// Comando de consola de prueba: MegaGiveWeapon <nombre del asset>
// ---------------------------------------------------------------------------

#if !UE_BUILD_SHIPPING
static void MegaGiveWeaponCommand(const TArray<FString>& Args, UWorld* World)
{
	// Todos los Data Assets de armas del proyecto (de cualquier clase hija)
	TArray<FAssetData> WeaponAssets;
	IAssetRegistry::GetChecked().GetAssetsByClass(UMegaWeaponData::StaticClass()->GetClassPathName(), WeaponAssets, true);

	auto ListWeapons = [&WeaponAssets]()
	{
		FString Names;
		for (const FAssetData& Asset : WeaponAssets)
		{
			Names += FString::Printf(TEXT(" %s"), *Asset.AssetName.ToString());
		}
		UE_LOG(LogTemp, Warning, TEXT("Armas disponibles:%s"), Names.IsEmpty() ? TEXT(" (ninguna)") : *Names);
	};

	if (Args.Num() < 1)
	{
		UE_LOG(LogTemp, Warning, TEXT("Uso: MegaGiveWeapon <nombre del asset>"));
		ListWeapons();
		return;
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	UMegaWeaponComponent* Weapons = Player ? Player->FindComponentByClass<UMegaWeaponComponent>() : nullptr;
	if (!Weapons)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaGiveWeapon: el jugador no tiene UMegaWeaponComponent (¿estás en Play?)."));
		return;
	}

	const FAssetData* Found = WeaponAssets.FindByPredicate([&Args](const FAssetData& Asset)
	{
		return Asset.AssetName.ToString().Equals(Args[0], ESearchCase::IgnoreCase);
	});
	if (!Found)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaGiveWeapon: no existe el arma '%s'."), *Args[0]);
		ListWeapons();
		return;
	}

	UMegaWeaponData* Data = Cast<UMegaWeaponData>(Found->GetAsset());
	const bool bAlreadyHad = Data && Weapons->FindWeapon(Data);
	UMegaWeaponInstance* Instance = Weapons->AddWeapon(Data);
	if (!Instance)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaGiveWeapon: no se pudo equipar '%s'."), *Args[0]);
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("MegaGiveWeapon: %s %s (DPS %.1f)"),
		bAlreadyHad ? TEXT("ya tenías") : TEXT("equipada"), *Data->GetName(), Instance->GetDamagePerSecond());
}

static FAutoConsoleCommandWithWorldAndArgs GMegaGiveWeaponCommand(
	TEXT("MegaGiveWeapon"),
	TEXT("Equipa un arma al jugador 0. Uso: MegaGiveWeapon <nombre del Data Asset> (sin argumentos lista las armas)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaGiveWeaponCommand));
#endif
