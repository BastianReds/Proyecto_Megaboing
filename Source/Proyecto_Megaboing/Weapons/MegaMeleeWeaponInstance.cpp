#include "MegaMeleeWeaponInstance.h"
#include "MegaMeleeWeaponData.h"
#include "MegaWeaponComponent.h"
#include "Combat/MegaCollision.h"
#include "Combat/MegaDamageInterfaces.h"
#include "Combat/MegaDamageLibrary.h"

#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"

namespace
{
	// Mega.DebugMelee 1: dibuja el arco de todas las armas cuerpo a cuerpo
	TAutoConsoleVariable<int32> CVarMegaDebugMelee(
		TEXT("Mega.DebugMelee"),
		0,
		TEXT("1 = dibuja el área de las armas cuerpo a cuerpo (verde; rojo al golpear)."),
		ECVF_Cheat);

	// Segundos que el arco se ve en rojo después de golpear
	constexpr float DebugHitFlashTime = 0.15f;
}

void UMegaMeleeWeaponInstance::InitializeFromData(UMegaWeaponData* InData)
{
	Super::InitializeFromData(InData);
	TimeUntilAreaCheck = 0.f;

	const UMegaMeleeWeaponData* Data = Cast<UMegaMeleeWeaponData>(InData);
	if (!Data)
	{
		return;
	}
	Radius = Data->Radius;
	ArcDirection = Data->ArcDirection;
	ArcAngle = Data->ArcAngle;
	bRotatesWithPlayer = Data->bRotatesWithPlayer;
	FixedWorldYaw = Data->FixedWorldYaw;
	bDebugDrawArc = Data->bDebugDrawArc;

	// El componente calcula su búsqueda compartida con el Range de cada arma: aquí, el radio
	Range = Radius;
}

FVector UMegaMeleeWeaponInstance::GetArcCenter() const
{
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	const AActor* OwnerActor = Component ? Component->GetOwner() : nullptr;
	return OwnerActor ? OwnerActor->GetActorLocation() : FVector::ZeroVector;
}

FRotator UMegaMeleeWeaponInstance::GetArcRotation() const
{
	if (!bRotatesWithPlayer)
	{
		return FRotator(0.f, FixedWorldYaw, 0.f);
	}
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	return Component ? Component->GetAimRotation() : FRotator::ZeroRotator;
}

bool UMegaMeleeWeaponInstance::IsArcFullCircle() const
{
	return ArcDirection == EMegaMeleeArcDirection::All || ArcAngle >= 360.f;
}

bool UMegaMeleeWeaponInstance::IsLocationInArc(FVector Location) const
{
	FVector ToLocation = Location - GetArcCenter();
	ToLocation.Z = 0.f;
	if (ToLocation.SizeSquared() > FMath::Square(Radius))
	{
		return false;
	}
	if (IsArcFullCircle())
	{
		return true;
	}

	// Pegado al jugador: la dirección no está definida, cuenta como dentro
	if (!ToLocation.Normalize())
	{
		return true;
	}

	const FRotator ArcRotation = GetArcRotation();
	const FVector Forward = ArcRotation.Vector();
	const FVector Right = FRotationMatrix(ArcRotation).GetUnitAxis(EAxis::Y);
	const float MinDot = FMath::Cos(FMath::DegreesToRadians(ArcAngle * 0.5f));

	switch (ArcDirection)
	{
	case EMegaMeleeArcDirection::Front:
		return FVector::DotProduct(ToLocation, Forward) >= MinDot;
	case EMegaMeleeArcDirection::Back:
		return FVector::DotProduct(ToLocation, -Forward) >= MinDot;
	case EMegaMeleeArcDirection::Sides:
		// Arco derecho o arco izquierdo
		return FMath::Abs(FVector::DotProduct(ToLocation, Right)) >= MinDot;
	default:
		return true;
	}
}

TArray<AActor*> UMegaMeleeWeaponInstance::FindActorsInArc() const
{
	TArray<AActor*> Result;

	UWorld* World = GetWorld();
	const UMegaWeaponComponent* Component = GetWeaponComponent();
	AActor* OwnerActor = Component ? Component->GetOwner() : nullptr;
	if (!World || !OwnerActor || Radius <= 0.f)
	{
		return Result;
	}

	// Overlap de esfera solo contra el canal Enemy: lo resuelve la física, sin recorrer actores.
	// Los enemigos muertos desactivan su colisión, así que no aparecen
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MegaMeleeOverlap), false, OwnerActor);
	World->OverlapMultiByObjectType(Overlaps, GetArcCenter(), FQuat::Identity,
		FCollisionObjectQueryParams(MegaCollision::Enemy), FCollisionShape::MakeSphere(Radius), Params);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (IsValid(Actor) && !Result.Contains(Actor)
			&& Actor->Implements<UMegaDamageable>() && IsLocationInArc(Actor->GetActorLocation()))
		{
			Result.Add(Actor);
		}
	}
	return Result;
}

AActor* UMegaMeleeWeaponInstance::SelectTarget(AActor* SharedNearestTarget)
{
	// Espaciado si el área estaba vacía, para no consultar la física cada frame
	if (TimeUntilAreaCheck > 0.f)
	{
		return nullptr;
	}

	const TArray<AActor*> InArc = FindActorsInArc();
	if (InArc.Num() == 0)
	{
		const UMegaWeaponComponent* Component = GetWeaponComponent();
		TimeUntilAreaCheck = Component ? Component->TargetRefreshInterval : 0.1f;
		return nullptr;
	}
	return InArc[0];
}

bool UMegaMeleeWeaponInstance::Fire(AActor* Target)
{
	UMegaWeaponComponent* Component = GetWeaponComponent();
	if (!Component)
	{
		return false;
	}

	FMegaMeleeAttackInfo Info;
	Info.Weapon = this;
	Info.WeaponData = Cast<UMegaMeleeWeaponData>(WeaponData);
	Info.Center = GetArcCenter();
	Info.ArcRotation = GetArcRotation();
	Info.ArcDirection = ArcDirection;
	Info.ArcAngle = IsArcFullCircle() ? 360.f : ArcAngle;
	Info.Radius = Radius;

	// Daña a todos los que están en el área (misma vía de daño que los proyectiles)
	for (AActor* Actor : FindActorsInArc())
	{
		UMegaDamageLibrary::ApplyDamage(Actor, BaseDamage, Component->GetOwner());
		Info.HitActors.Add(Actor);
	}
	if (Info.HitActors.Num() == 0)
	{
		return false;
	}

	if (const UWorld* World = GetWorld())
	{
		LastAttackTime = World->GetTimeSeconds();
	}

	Component->NotifyMeleeAttack(Info);
	Component->NotifyWeaponFired(this, Info.HitActors[0], Info.Center);
	return true;
}

void UMegaMeleeWeaponInstance::UpdateWeapon(float DeltaSeconds)
{
	TimeUntilAreaCheck -= DeltaSeconds;

#if ENABLE_DRAW_DEBUG
	if (bDebugDrawArc || CVarMegaDebugMelee.GetValueOnGameThread() > 0)
	{
		const UWorld* World = GetWorld();
		const bool bJustAttacked = World && World->GetTimeSeconds() - LastAttackTime < DebugHitFlashTime;
		DrawDebugArc(bJustAttacked);
	}
#endif
}

void UMegaMeleeWeaponInstance::DrawDebugArc(bool bJustAttacked) const
{
#if ENABLE_DRAW_DEBUG
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const FColor Color = bJustAttacked ? FColor::Red : FColor::Green;
	const float Thickness = bJustAttacked ? 4.f : 2.f;
	const FVector Center = GetArcCenter();

	if (IsArcFullCircle())
	{
		DrawDebugCircle(World, Center, Radius, 48, Color, false, -1.f, 0, Thickness,
			FVector::ForwardVector, FVector::RightVector, false);
		return;
	}

	// Un sector: dos bordes desde el centro y la curva exterior
	auto DrawSector = [&](float CenterYaw)
	{
		const float HalfAngle = ArcAngle * 0.5f;
		const int32 Segments = FMath::Max(4, FMath::CeilToInt(ArcAngle / 10.f));
		FVector Previous = Center + FRotator(0.f, CenterYaw - HalfAngle, 0.f).Vector() * Radius;
		DrawDebugLine(World, Center, Previous, Color, false, -1.f, 0, Thickness);
		for (int32 i = 1; i <= Segments; ++i)
		{
			const float Yaw = CenterYaw - HalfAngle + ArcAngle * i / Segments;
			const FVector Point = Center + FRotator(0.f, Yaw, 0.f).Vector() * Radius;
			DrawDebugLine(World, Previous, Point, Color, false, -1.f, 0, Thickness);
			Previous = Point;
		}
		DrawDebugLine(World, Center, Previous, Color, false, -1.f, 0, Thickness);
	};

	const float Yaw = GetArcRotation().Yaw;
	switch (ArcDirection)
	{
	case EMegaMeleeArcDirection::Front:
		DrawSector(Yaw);
		break;
	case EMegaMeleeArcDirection::Back:
		DrawSector(Yaw + 180.f);
		break;
	case EMegaMeleeArcDirection::Sides:
		DrawSector(Yaw + 90.f);
		DrawSector(Yaw - 90.f);
		break;
	default:
		break;
	}
#endif
}

// ---------------------------------------------------------------------------
// Mejoras
// ---------------------------------------------------------------------------

bool UMegaMeleeWeaponInstance::GetStatValue(EMegaWeaponStat Stat, float& OutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::Area:
		OutValue = Radius;
		return true;
	case EMegaWeaponStat::Range:
		// El cuerpo a cuerpo no tiene rango propio: lo marca el radio (usa Área)
		return false;
	default:
		return Super::GetStatValue(Stat, OutValue);
	}
}

bool UMegaMeleeWeaponInstance::ClampStatValue(EMegaWeaponStat Stat, float& InOutValue) const
{
	switch (Stat)
	{
	case EMegaWeaponStat::Area:
		InOutValue = FMath::Max(1.f, InOutValue);
		return true;
	case EMegaWeaponStat::Range:
		return false;
	default:
		return Super::ClampStatValue(Stat, InOutValue);
	}
}

bool UMegaMeleeWeaponInstance::SetStatValue(EMegaWeaponStat Stat, float NewValue)
{
	if (!UMegaMeleeWeaponInstance::ClampStatValue(Stat, NewValue))
	{
		return false;
	}
	switch (Stat)
	{
	case EMegaWeaponStat::Area:
		Radius = NewValue;
		// Igual que en InitializeFromData: la búsqueda compartida del componente usa Range
		Range = Radius;
		return true;
	default:
		return Super::SetStatValue(Stat, NewValue);
	}
}
