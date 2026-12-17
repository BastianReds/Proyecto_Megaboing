#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "UObject/SoftObjectPtr.h"
#include "MegaEnemyData.generated.h"

class AMegaEnemy;
class UAnimInstance;
class UMaterialInterface;
class USkeletalMesh;

// Categoría del enemigo. Solo para lógica (p. ej. jefes, élites); no cambia nada visual
UENUM(BlueprintType)
enum class EMegaEnemyCategory : uint8
{
	Default,
	Light,
	Heavy,
	Elite,
	Boss
};

/**
 * Un tipo de enemigo (p. ej. Default, Light, Heavy): estadísticas, arte y tamaño.
 * Cada Data Asset es un tipo distinto con su propio pool de actores.
 * - El arte (malla, materiales, animación) son referencias blandas: se cargan de forma
 *   asíncrona antes de que el spawner use el tipo, y se asignan una sola vez al crear cada actor.
 * - Variaciones por enemigo sin instancias dinámicas de material: Custom Primitive Data
 *   (ver índices en AMegaEnemy).
 */
UCLASS(BlueprintType)
class PROYECTO_MEGABOING_API UMegaEnemyData : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// Nombre que se muestra en menús / HUD
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo")
	FText DisplayName;

	// Solo para lógica (jefes, élites...)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo")
	EMegaEnemyCategory Category = EMegaEnemyCategory::Default;

	// Clase del actor: un Blueprint hijo de AMegaEnemy para los eventos (aparecer, morir...).
	// Vacío = AMegaEnemy sin Blueprint (todo el arte sale de este Data Asset)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemigo")
	TSoftClassPtr<AMegaEnemy> EnemyClass;

	// ---------- Estadísticas ----------

	// Vida con la que aparece
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Estadísticas", meta = (ClampMin = "1.0"))
	float MaxHealth = 30.f;

	// Velocidad máxima al perseguir al jugador (cm/s)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Estadísticas", meta = (ClampMin = "0.0", Units = "cm/s"))
	float MoveSpeed = 350.f;

	// Daño que hace al jugador al tocarlo
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Estadísticas", meta = (ClampMin = "0.0"))
	float ContactDamage = 10.f;

	// XP de la gema que suelta al morir (0 = no suelta gema)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Estadísticas", meta = (ClampMin = "0.0"))
	float XPValue = 1.f;

	// ---------- Arte (se asigna una vez al crear el actor) ----------

	// Malla esquelética. Vacío = la que tenga el Blueprint de EnemyClass
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte")
	TSoftObjectPtr<USkeletalMesh> SkeletalMesh;

	// Material por ranura (índice = ranura de la malla). Entradas vacías = el material de la malla
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte")
	TArray<TSoftObjectPtr<UMaterialInterface>> Materials;

	// Animation Blueprint. Vacío = el que tenga el Blueprint de EnemyClass
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte")
	TSoftClassPtr<UAnimInstance> AnimClass;

	// Usar la escala, posición y giro de malla de aquí. Desactivado = los del Blueprint de EnemyClass
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte")
	bool bOverrideMeshTransform = false;

	// Escala de la malla (no cambia la colisión)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte", meta = (EditCondition = "bOverrideMeshTransform"))
	FVector VisualScale = FVector::OneVector;

	// Posición de la malla respecto a la BASE de la cápsula (0 = pies en el suelo si el origen de la malla está en los pies)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte", meta = (Units = "cm", EditCondition = "bOverrideMeshTransform"))
	FVector MeshOffset = FVector::ZeroVector;

	// Giro de la malla. Las mallas de Unreal suelen mirar a +Y: -90 de Yaw las pone mirando hacia delante
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte", meta = (EditCondition = "bOverrideMeshTransform"))
	FRotator MeshRotation = FRotator(0.f, -90.f, 0.f);

	// Tinte por Custom Primitive Data (el material debe leerlo; ver AMegaEnemy::TintPrimitiveDataIndex)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte")
	FLinearColor TintColor = FLinearColor::White;

	// Variación aleatoria de brillo del tinte por enemigo (0 = todos iguales, 0.2 = ±20 %)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Arte", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float TintBrightnessVariation = 0.f;

	// ---------- Colisión ----------

	// Usar el tamaño de cápsula de aquí. Desactivado = la cápsula del Blueprint de EnemyClass
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colisión")
	bool bOverrideCapsule = false;

	// Radio de la cápsula (cm)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colisión", meta = (ClampMin = "1.0", Units = "cm", EditCondition = "bOverrideCapsule"))
	float CapsuleRadius = 40.f;

	// Media altura de la cápsula (cm). Se ajusta a como mínimo el radio
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Colisión", meta = (ClampMin = "1.0", Units = "cm", EditCondition = "bOverrideCapsule"))
	float CapsuleHalfHeight = 90.f;

	// ---------- Carga ----------

	// Todas las referencias blandas de este tipo (para cargarlas de forma asíncrona)
	void GetSoftAssetPaths(TArray<FSoftObjectPath>& OutPaths) const;

	// true si todas sus referencias blandas ya están en memoria (o están vacías)
	UFUNCTION(BlueprintPure, Category = "Mega|Enemigo")
	bool AreAssetsLoaded() const;

	// Clase con la que se crea el actor (AMegaEnemy si EnemyClass está vacío o aún no se ha cargado)
	UClass* GetEnemyClassToSpawn() const;

	// Tamaño de cápsula que tendrá el actor: el de aquí si bOverrideCapsule, si no el del Blueprint
	void GetEffectiveCapsuleSize(float& OutRadius, float& OutHalfHeight) const;

	// Para avisar una sola vez por tipo de un Anim BP de otro esqueleto
	mutable bool bWarnedSkeletonMismatch = false;

	// Referencias rotas (asset borrado o movido): se intentan cargar una sola vez y luego se ignoran
	bool IsMissingAsset(const FSoftObjectPath& Path) const { return MissingAssetPaths.Contains(Path); }
	void MarkMissingAsset(const FSoftObjectPath& Path) const;

	// Migración: EnemyClass se rellenó en memoria desde una oleada antigua y aún no se ha guardado.
	// Mientras sea así, la validación de datos y el cocinado dan error (se perdería al empaquetar)
	bool bPendingMigrationSave = false;

	virtual void PreSave(FObjectPreSaveContext SaveContext) override;
	virtual void PostSaveRoot(FObjectPostSaveRootContext SaveContext) override;
#if WITH_EDITOR
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;
#endif

private:
	mutable TSet<FSoftObjectPath> MissingAssetPaths;
};
