#include "MegaRunData.h"

#if WITH_EDITOR
#include "Misc/DataValidation.h"

#define LOCTEXT_NAMESPACE "MegaRunData"

EDataValidationResult UMegaRunData::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	if (HasTimeLimit() && HasBoss() && BossSpawnTime >= RunDuration)
	{
		Context.AddWarning(FText::Format(
			LOCTEXT("BossAfterLimit", "El jefe aparece a los {0} s pero la partida termina a los {1} s: nunca aparecerá."),
			FText::AsNumber(BossSpawnTime), FText::AsNumber(RunDuration)));
	}
	return Result;
}

#undef LOCTEXT_NAMESPACE
#endif
