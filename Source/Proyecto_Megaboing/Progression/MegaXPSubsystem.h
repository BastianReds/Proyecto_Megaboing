#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "MegaXPSubsystem.generated.h"

class AMegaXPGem;
class UMegaLevelComponent;

/**
 * Gestiona todas las gemas de XP desde un único tick (las gemas no hacen tick):
 * - pool de gemas (no se crean ni destruyen en mitad de la partida),
 * - imán: cada MagnetCheckInterval mira qué gemas entran en el radio del jugador y
 *   mueve cada frame solo las que ya vuelan hacia él,
 * - fusión: agrupa las gemas quietas por zonas y fusiona las de zonas con muchas.
 * Los ajustes se leen del UMegaLevelComponent del jugador.
 */
UCLASS()
class PROYECTO_MEGABOING_API UMegaXPSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// Suelta XP en GroundLocation (pies del enemigo). Puede sumarse a una gema existente si hay demasiadas
	UFUNCTION(BlueprintCallable, Category = "Mega|XP")
	void DropXP(FVector GroundLocation, float Amount);

	// Las llama UMegaLevelComponent en BeginPlay / EndPlay
	void RegisterLevelComponent(UMegaLevelComponent* LevelComponent);
	void UnregisterLevelComponent(UMegaLevelComponent* LevelComponent);

	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	int32 GetNumActiveGems() const { return ActiveGems.Num(); }

	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	int32 GetNumPooledGems() const { return FreeGems.Num(); }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	AMegaXPGem* AcquireGem(const FVector& Location, float Value);
	void ReleaseGemAt(int32 ActiveIndex);
	AMegaXPGem* SpawnPooledGem();
	void Prewarm(int32 Count);

	void UpdateMagnet(float DeltaTime);
	void MergeGems();

	// Gema quieta más cercana (para el tope de gemas). nullptr si todas vuelan hacia el jugador
	AMegaXPGem* FindNearestIdleGem(const FVector& Location) const;

	TWeakObjectPtr<UMegaLevelComponent> LevelComponent;

	UPROPERTY()
	TArray<TObjectPtr<AMegaXPGem>> ActiveGems;

	UPROPERTY()
	TArray<TObjectPtr<AMegaXPGem>> FreeGems;

	float TimeUntilMagnetCheck = 0.f;
	float TimeUntilMerge = 0.f;
	bool bWarnedMissingGemClass = false;
};
