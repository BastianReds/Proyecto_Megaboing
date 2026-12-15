#include "MegaProjectile.h"
#include "MegaProjectilePoolSubsystem.h"
#include "Combat/MegaCollision.h"
#include "Combat/MegaDamageInterfaces.h"
#include "Combat/MegaDamageLibrary.h"

#include "Components/SphereComponent.h"
#include "Engine/World.h"

AMegaProjectile::AMegaProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	// Arranca apagado: lo enciende Launch al sacarlo del pool
	PrimaryActorTick.bStartWithTickEnabled = false;

	CollisionComponent = CreateDefaultSubobject<USphereComponent>(TEXT("CollisionComponent"));
	CollisionComponent->InitSphereRadius(15.f);
	// Perfil "MegaPlayerProjectile" (DefaultEngine.ini): solapa con Enemy, choca con el mundo
	CollisionComponent->SetCollisionProfileName(MegaCollision::PlayerProjectileProfile);
	CollisionComponent->SetGenerateOverlapEvents(true);
	CollisionComponent->SetCanEverAffectNavigation(false);
	RootComponent = CollisionComponent;
}

void AMegaProjectile::BeginPlay()
{
	Super::BeginPlay();

	CollisionComponent->OnComponentBeginOverlap.AddDynamic(this, &AMegaProjectile::OnCollisionBeginOverlap);
	DisableExtraCollision();
}

void AMegaProjectile::DisableExtraCollision()
{
	TInlineComponentArray<UPrimitiveComponent*> Primitives(this);
	for (UPrimitiveComponent* Primitive : Primitives)
	{
		if (Primitive != CollisionComponent)
		{
			Primitive->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Primitive->SetGenerateOverlapEvents(false);
		}
	}
}

void AMegaProjectile::Launch(const FMegaProjectileLaunchParams& Params)
{
	LaunchParams = Params;
	Velocity = GetActorForwardVector() * Params.Speed;
	LifeRemaining = Params.Lifetime;
	RemainingPierce = FMath::Max(0, Params.Pierce);
	HitActors.Reset();

	// Activo antes de encender la colisión: si aparece dentro de un enemigo, ya le hace daño
	bIsActive = true;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	SetActorTickEnabled(true);

	ReceiveFired(Params.bFirstOfShot);
}

void AMegaProjectile::DeactivateForPool()
{
	bIsActive = false;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
	Velocity = FVector::ZeroVector;
	LaunchParams.SourceWeapon = nullptr;
	HitActors.Reset();
}

void AMegaProjectile::StopProjectile()
{
	// No se apaga aquí mismo (puede estar dentro de un evento de colisión): lo hace Tick
	bIsActive = false;
}

void AMegaProjectile::ReturnToPool()
{
	UWorld* World = GetWorld();
	if (UMegaProjectilePoolSubsystem* Pool = World ? World->GetSubsystem<UMegaProjectilePoolSubsystem>() : nullptr)
	{
		Pool->ReleaseProjectile(this);
	}
	else
	{
		Destroy();
	}
}

void AMegaProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bIsActive)
	{
		ReturnToPool();
		return;
	}

	// Movimiento en línea recta con barrido: los solapes con enemigos por el camino
	// disparan OnCollisionBeginOverlap; el escenario lo detiene
	FHitResult Hit;
	AddActorWorldOffset(Velocity * DeltaSeconds, true, &Hit);

	if (bIsActive && Hit.bBlockingHit)
	{
		ReceiveImpact(Hit.GetActor(), Hit.ImpactPoint, Hit.ImpactNormal, false, false);
		bIsActive = false;
	}

	if (bIsActive)
	{
		LifeRemaining -= DeltaSeconds;
		if (LifeRemaining <= 0.f)
		{
			ReceiveExpired();
			bIsActive = false;
		}
	}

	if (!bIsActive)
	{
		ReturnToPool();
	}
}

void AMegaProjectile::OnCollisionBeginOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bIsActive || !IsValid(OtherActor) || OtherActor == GetOwner()
		|| !OtherActor->Implements<UMegaDamageable>() || HitActors.Contains(OtherActor))
	{
		return;
	}

	HitActors.Add(OtherActor);

	// Causante = el jugador dueño del arma (los proyectiles se reutilizan, no sirven como "asesino")
	UMegaDamageLibrary::ApplyDamage(OtherActor, LaunchParams.Damage, GetOwner());

	const bool bContinues = RemainingPierce > 0;
	const bool bUseSweep = bFromSweep && !SweepResult.bStartPenetrating;
	const FVector ImpactLocation = bUseSweep ? FVector(SweepResult.ImpactPoint) : GetActorLocation();
	const FVector ImpactNormal = bUseSweep ? FVector(SweepResult.ImpactNormal) : -Velocity.GetSafeNormal();
	ReceiveImpact(OtherActor, ImpactLocation, ImpactNormal, true, bContinues);

	if (bContinues)
	{
		--RemainingPierce;
	}
	else
	{
		StopProjectile();
	}
}
