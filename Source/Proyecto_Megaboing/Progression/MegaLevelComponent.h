#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "MegaLevelComponent.generated.h"

class AMegaXPGem;
class UCurveFloat;
class UMegaLevelComponent;

// Se lanza cada vez que se gana XP. Amount ya incluye el multiplicador
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FMegaOnXPGained,
	UMegaLevelComponent*, LevelComponent, float, Amount, float, CurrentXP, float, XPToNextLevel);

// Se lanza una vez por cada nivel subido (si se suben 2 de golpe, se lanza 2 veces)
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FMegaOnLevelUp,
	UMegaLevelComponent*, LevelComponent, int32, NewLevel);

/**
 * XP y nivel del jugador, y ajustes de la recogida de gemas (imán, fusión, pool).
 * Las gemas las gestiona UMegaXPSubsystem, que lee estos valores.
 */
UCLASS(ClassGroup = (Mega), meta = (BlueprintSpawnableComponent))
class PROYECTO_MEGABOING_API UMegaLevelComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UMegaLevelComponent();

	/**
	 * Suma XP (con XPMultiplier si bApplyMultiplier) y sube los niveles que toque.
	 * Devuelve la XP realmente sumada.
	 */
	UFUNCTION(BlueprintCallable, Category = "Mega|XP")
	float AddXP(float Amount, bool bApplyMultiplier = true);

	// Sube un nivel sin gastar XP (pruebas / recompensas). Devuelve false si ya está en el máximo
	UFUNCTION(BlueprintCallable, Category = "Mega|XP")
	bool ForceLevelUp();

	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	int32 GetLevel() const { return Level; }

	// XP acumulada dentro del nivel actual
	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	float GetCurrentXP() const { return CurrentXP; }

	// XP total ganada en la partida
	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	float GetTotalXP() const { return TotalXP; }

	// XP necesaria para pasar del nivel actual al siguiente
	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	float GetXPToNextLevel() const { return GetXPRequiredForLevel(Level); }

	// XP necesaria para pasar de InLevel a InLevel + 1 (curva o fórmula de reserva)
	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	float GetXPRequiredForLevel(int32 InLevel) const;

	// Progreso del nivel actual entre 0 y 1, útil para la barra de XP
	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	float GetLevelProgress() const;

	UFUNCTION(BlueprintPure, Category = "Mega|XP")
	bool IsMaxLevel() const { return MaxLevel > 0 && Level >= MaxLevel; }

	UPROPERTY(BlueprintAssignable, Category = "Mega|XP")
	FMegaOnXPGained OnXPGained;

	UPROPERTY(BlueprintAssignable, Category = "Mega|XP")
	FMegaOnLevelUp OnLevelUp;

	// ---------- Nivel ----------

	// X = nivel actual, Y = XP para pasar al siguiente. Vacío = fórmula de reserva de abajo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Nivel")
	TObjectPtr<UCurveFloat> XPPerLevelCurve;

	// Sin curva: XP para pasar del nivel 1 al 2
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Nivel", meta = (ClampMin = "1.0", EditCondition = "XPPerLevelCurve == nullptr"))
	float FallbackBaseXP = 5.f;

	// Sin curva: XP extra que pide cada nivel respecto al anterior
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Nivel", meta = (ClampMin = "0.0", EditCondition = "XPPerLevelCurve == nullptr"))
	float FallbackXPPerLevel = 5.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Nivel", meta = (ClampMin = "1"))
	int32 StartingLevel = 1;

	// 0 = sin límite
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Nivel", meta = (ClampMin = "0"))
	int32 MaxLevel = 0;

	// Multiplica toda la XP recogida (para una mejora de "crecimiento")
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Nivel", meta = (ClampMin = "0.0"))
	float XPMultiplier = 1.f;

	// ---------- Recogida (imán) ----------

	// Radio en el que las gemas empiezan a volar hacia el jugador (cm). La mejora de "alcance" cambia este valor
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Recogida", meta = (ClampMin = "0.0", Units = "cm"))
	float MagnetRadius = 300.f;

	// Distancia a la que la gema se da por recogida (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Recogida", meta = (ClampMin = "1.0", Units = "cm"))
	float CollectRadius = 60.f;

	// Cada cuánto se comprueba qué gemas entran en el radio del imán (s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Recogida", meta = (ClampMin = "0.0", Units = "s"))
	float MagnetCheckInterval = 0.1f;

	// Velocidad con la que sale la gema al activarse el imán (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Recogida", meta = (ClampMin = "0.0"))
	float MagnetInitialSpeed = 400.f;

	// Aceleración hacia el jugador (cm/s²): así siempre alcanza al jugador aunque corra
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Recogida", meta = (ClampMin = "0.0"))
	float MagnetAcceleration = 4000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Recogida", meta = (ClampMin = "0.0"))
	float MagnetMaxSpeed = 3000.f;

	// ---------- Gemas ----------

	// Blueprint de la gema (hijo de AMegaXPGem, con su malla). Obligatorio para que los enemigos suelten XP
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas")
	TSubclassOf<AMegaXPGem> GemClass;

	// Gemas que se crean ocultas al empezar
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas", meta = (ClampMin = "0"))
	int32 GemPrewarmCount = 50;

	// Altura sobre los pies del enemigo a la que aparece la gema (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas", meta = (Units = "cm"))
	float GemDropHeight = 30.f;

	// Fusiona las gemas cercanas en una de mayor valor
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas|Fusión")
	bool bMergeGems = true;

	// Cada cuánto se buscan grupos para fusionar (s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas|Fusión", meta = (ClampMin = "0.05", Units = "s", EditCondition = "bMergeGems"))
	float MergeCheckInterval = 0.5f;

	// Tamaño de la zona en la que se agrupan las gemas para fusionarse (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas|Fusión", meta = (ClampMin = "10.0", Units = "cm", EditCondition = "bMergeGems"))
	float MergeCellSize = 250.f;

	// Gemas que tiene que haber en una misma zona para fusionarse
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas|Fusión", meta = (ClampMin = "2", EditCondition = "bMergeGems"))
	int32 MinGemsToMerge = 4;

	// Solo se fusiona cuando hay más gemas que esto en el mundo (0 = siempre)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas|Fusión", meta = (ClampMin = "0", EditCondition = "bMergeGems"))
	int32 MergeWhenMoreThan = 40;

	// Tope de gemas en el mundo: al llegar, la XP nueva se suma a la gema más cercana en vez de crear otra (0 = sin tope)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Mega|Gemas", meta = (ClampMin = "0"))
	int32 MaxActiveGems = 300;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|XP", meta = (AllowPrivateAccess = "true"))
	int32 Level = 1;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|XP", meta = (AllowPrivateAccess = "true"))
	float CurrentXP = 0.f;

	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Mega|XP", meta = (AllowPrivateAccess = "true"))
	float TotalXP = 0.f;
};
