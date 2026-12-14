#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "MegaDamageLibrary.generated.h"

/**
 * Punto de entrada común del daño: cualquier enemigo, proyectil o comando de prueba
 * daña siempre a través de estas funciones, así el comportamiento es idéntico.
 */
UCLASS()
class PROYECTO_MEGABOING_API UMegaDamageLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/**
	 * Aplica daño a Target si implementa IMegaDamageable.
	 * Devuelve el daño realmente aplicado (0 si no es dañable, es invulnerable o ya murió).
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|Daño", meta = (DisplayName = "Mega Apply Damage"))
	static float ApplyDamage(AActor* Target, float Amount, AActor* DamageCauser);

	/**
	 * Daño por contacto: si Source implementa IMegaDamageSource, aplica su GetContactDamage a Target
	 * y, si hizo daño, avisa a Source con OnDamageDealt.
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|Daño")
	static float ApplyContactDamage(AActor* Source, AActor* Target);
};
