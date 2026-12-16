#include "MegaLevelUpWidget.h"
#include "MegaUpgradeComponent.h"

void UMegaLevelUpWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	// Necesario para recibir el foco del teclado/mando al abrirse
	SetIsFocusable(true);
}

void UMegaLevelUpWidget::ShowOptions(UMegaUpgradeComponent* InUpgradeComponent, const TArray<FMegaUpgradeOption>& InOptions,
	int32 InLevel, int32 InRemainingAfterThis)
{
	UpgradeComponent = InUpgradeComponent;
	Options = InOptions;
	Level = InLevel;
	RemainingAfterThis = InRemainingAfterThis;
	// Tiempo real: el mundo puede estar en pausa (o en cámara lenta) mientras se elige
	OptionsShownTime = FPlatformTime::Seconds();

	ReceiveShowOptions(Options, Level, RemainingAfterThis);
}

bool UMegaLevelUpWidget::CanChooseNow() const
{
	return FPlatformTime::Seconds() - OptionsShownTime >= SelectionInputDelay;
}

bool UMegaLevelUpWidget::ChooseOption(int32 OptionIndex)
{
	UMegaUpgradeComponent* Component = UpgradeComponent.Get();
	if (!Component || !Options.IsValidIndex(OptionIndex) || !CanChooseNow())
	{
		return false;
	}

	// Copia: SelectOption puede volver a llamar a ShowOptions y reemplazar Options
	const FMegaUpgradeOption Chosen = Options[OptionIndex];
	if (!Component->CanSelectOption(OptionIndex))
	{
		return false;
	}
	ReceiveOptionChosen(Chosen);
	return Component->SelectOption(OptionIndex);
}
