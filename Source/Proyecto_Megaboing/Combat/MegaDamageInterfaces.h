#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "MegaDamageInterfaces.generated.h"

// ---------------------------------------------------------------------------
// Algo que puede recibir daño (el jugador; más adelante enemigos, objetos rompibles...)
// ---------------------------------------------------------------------------

UINTERFACE(MinimalAPI, BlueprintType)
class UMegaDamageable : public UInterface
{
	GENERATED_BODY()
};

class PROYECTO_MEGABOING_API IMegaDamageable
{
	GENERATED_BODY()

public:
	// Recibe daño. Devuelve el daño realmente aplicado (0 si se ignoró, p. ej. por invulnerabilidad).
	// No la llames directamente: usa UMegaDamageLibrary::ApplyDamage.
	UFUNCTION(BlueprintNativeEvent, Category = "Mega|Daño")
	float ReceiveMegaDamage(float Amount, AActor* DamageCauser);
};

// ---------------------------------------------------------------------------
// Algo que hace daño por contacto (enemigos, proyectiles enemigos...)
// ---------------------------------------------------------------------------

UINTERFACE(MinimalAPI, BlueprintType)
class UMegaDamageSource : public UInterface
{
	GENERATED_BODY()
};

class PROYECTO_MEGABOING_API IMegaDamageSource
{
	GENERATED_BODY()

public:
	// Daño que hace al tocar al objetivo
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Mega|Daño")
	float GetContactDamage() const;

	// Se llama después de que el daño se aplicó (un proyectil puede destruirse aquí)
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Mega|Daño")
	void OnDamageDealt(AActor* Victim, float AppliedDamage);
};
