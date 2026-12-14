#include "MegaDamageLibrary.h"
#include "MegaDamageInterfaces.h"

#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

float UMegaDamageLibrary::ApplyDamage(AActor* Target, float Amount, AActor* DamageCauser)
{
	if (!IsValid(Target) || Amount <= 0.f || !Target->Implements<UMegaDamageable>())
	{
		return 0.f;
	}
	return IMegaDamageable::Execute_ReceiveMegaDamage(Target, Amount, DamageCauser);
}

float UMegaDamageLibrary::ApplyContactDamage(AActor* Source, AActor* Target)
{
	if (!IsValid(Source) || !Source->Implements<UMegaDamageSource>())
	{
		return 0.f;
	}

	const float Amount = IMegaDamageSource::Execute_GetContactDamage(Source);
	const float Applied = ApplyDamage(Target, Amount, Source);
	if (Applied > 0.f)
	{
		IMegaDamageSource::Execute_OnDamageDealt(Source, Target, Applied);
	}
	return Applied;
}

// ---------------------------------------------------------------------------
// Comando de consola de prueba: MegaTakeDamage <cantidad>
// ---------------------------------------------------------------------------

#if !UE_BUILD_SHIPPING
static void MegaTakeDamageCommand(const TArray<FString>& Args, UWorld* World)
{
	if (Args.Num() < 1 || !Args[0].IsNumeric())
	{
		UE_LOG(LogTemp, Warning, TEXT("Uso: MegaTakeDamage <cantidad>"));
		return;
	}

	AActor* Player = UGameplayStatics::GetPlayerPawn(World, 0);
	if (!Player)
	{
		UE_LOG(LogTemp, Warning, TEXT("MegaTakeDamage: no hay jugador (¿estás en Play?)."));
		return;
	}

	const float Amount = FCString::Atof(*Args[0]);
	// Pasa por la misma función que usarán los enemigos (respeta la invulnerabilidad)
	const float Applied = UMegaDamageLibrary::ApplyDamage(Player, Amount, nullptr);
	UE_LOG(LogTemp, Log, TEXT("MegaTakeDamage: pedido %.1f, aplicado %.1f"), Amount, Applied);
}

static FAutoConsoleCommandWithWorldAndArgs GMegaTakeDamageCommand(
	TEXT("MegaTakeDamage"),
	TEXT("Daña al jugador 0. Uso: MegaTakeDamage <cantidad>"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&MegaTakeDamageCommand));
#endif
