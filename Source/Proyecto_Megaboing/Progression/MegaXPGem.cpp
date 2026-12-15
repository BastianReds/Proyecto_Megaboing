#include "MegaXPGem.h"

#include "Components/SceneComponent.h"

AMegaXPGem::AMegaXPGem()
{
	// Sin tick: el subsistema de XP las mueve todas juntas
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AMegaXPGem::BeginPlay()
{
	Super::BeginPlay();

	// Sin colisión: la recogida se calcula por distancia (aunque el Blueprint añada mallas con colisión)
	SetActorEnableCollision(false);
}

void AMegaXPGem::ActivateGem(const FVector& Location, float Value)
{
	SetActorLocation(Location, false, nullptr, ETeleportType::ResetPhysics);
	XPValue = Value;
	bMagnetized = false;
	MagnetSpeed = 0.f;
	SetActorHiddenInGame(false);
	ReceiveXPValueChanged(XPValue, false);
}

void AMegaXPGem::DeactivateGem()
{
	SetActorHiddenInGame(true);
	bMagnetized = false;
	MagnetSpeed = 0.f;
	XPValue = 0.f;
}

void AMegaXPGem::AddXPValue(float Extra)
{
	XPValue += Extra;
	ReceiveXPValueChanged(XPValue, true);
}

void AMegaXPGem::StartMagnet(float InitialSpeed)
{
	bMagnetized = true;
	MagnetSpeed = InitialSpeed;
	ReceiveMagnetStarted();
}

void AMegaXPGem::NotifyCollected()
{
	ReceiveCollected(XPValue);
}
