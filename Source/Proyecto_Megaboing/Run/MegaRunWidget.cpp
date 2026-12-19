#include "MegaRunWidget.h"
#include "MegaRunSubsystem.h"

#include "Components/TextBlock.h"
#include "InputCoreTypes.h"

UMegaRunSubsystem* UMegaRunWidget::GetRunSubsystem() const
{
	return UMegaRunSubsystem::Get(this);
}

void UMegaRunWidget::NativeConstruct()
{
	Super::NativeConstruct();

	UMegaRunSubsystem* Run = GetRunSubsystem();
	if (!Run)
	{
		return;
	}
	BoundRun = Run;
	Run->OnRunStateChanged.AddUniqueDynamic(this, &UMegaRunWidget::HandleRunStateChanged);
	Run->OnRunClockTick.AddUniqueDynamic(this, &UMegaRunWidget::HandleRunClockTick);
	Run->OnRunEnded.AddUniqueDynamic(this, &UMegaRunWidget::HandleRunEnded);
	Run->OnBossPhaseStarted.AddUniqueDynamic(this, &UMegaRunWidget::HandleBossPhaseStarted);

	// Estado actual, para no esperar al siguiente cambio
	ReceiveRunStateChanged(Run->GetState(), Run->GetState());
	const float Remaining = Run->GetRemainingTime();
	ReceiveRunClockUpdated(FMath::FloorToInt32(Run->GetElapsedTime()),
		Remaining < 0.f ? -1 : FMath::CeilToInt32(Remaining), Run->HasTimeLimit());
}

void UMegaRunWidget::NativeDestruct()
{
	if (UMegaRunSubsystem* Run = BoundRun.Get())
	{
		Run->OnRunStateChanged.RemoveAll(this);
		Run->OnRunClockTick.RemoveAll(this);
		Run->OnRunEnded.RemoveAll(this);
		Run->OnBossPhaseStarted.RemoveAll(this);
	}
	BoundRun.Reset();
	Super::NativeDestruct();
}

void UMegaRunWidget::ShowEndScreen(bool bVictory, float FinalTime)
{
	if (!bEndScreenShown)
	{
		bEndScreenShown = true;
		// Con el panel colapsado este widget tiene que seguir recibiendo clics en toda la pantalla
		SavedVisibility = GetVisibility();
		SetVisibility(ESlateVisibility::Visible);
	}
	if (TimeText)
	{
		// Mismo redondeo que el reloj del HUD
		TimeText->SetText(FormatRunTime(FMath::FloorToInt32(FinalTime)));
	}

	ReceiveShowEndScreen(bVictory, FinalTime);

	if (RunEndHUD && !IsEndPanelHidden())
	{
		EndPanelVisibility = RunEndHUD->GetVisibility();
	}
}

bool UMegaRunWidget::IsEndPanelHidden() const
{
	const ESlateVisibility PanelVisibility = RunEndHUD ? RunEndHUD->GetVisibility() : ESlateVisibility::Visible;
	return PanelVisibility == ESlateVisibility::Collapsed || PanelVisibility == ESlateVisibility::Hidden;
}

FReply UMegaRunWidget::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	// Un doble clic en el botón de ocultar no llega aquí (Slate lo manda como doble clic), así que no
	// deshace la ocultación sin querer
	if (bEndScreenShown && IsEndPanelHidden() && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		RunEndHUD->SetVisibility(EndPanelVisibility);
		ReceiveEndScreenRestored();
		return FReply::Handled();
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FText UMegaRunWidget::FormatRunTime(int32 Seconds)
{
	if (Seconds < 0)
	{
		return FText::FromString(TEXT("--:--"));
	}
	const int32 Hours = Seconds / 3600;
	const int32 Minutes = (Seconds / 60) % 60;
	const int32 Secs = Seconds % 60;
	return FText::FromString(Hours > 0
		? FString::Printf(TEXT("%d:%02d:%02d"), Hours, Minutes, Secs)
		: FString::Printf(TEXT("%02d:%02d"), Minutes, Secs));
}

void UMegaRunWidget::RestartRun()
{
	if (UMegaRunSubsystem* Run = GetRunSubsystem())
	{
		Run->RestartLevel();
	}
}

void UMegaRunWidget::HandleRunStateChanged(EMegaRunState NewState, EMegaRunState OldState)
{
	// Partida nueva sin recargar el nivel (StartRun) con un solo widget para todo: deja de captar clics
	const bool bRunOver = NewState == EMegaRunState::Victory || NewState == EMegaRunState::Defeat;
	if (bEndScreenShown && !bRunOver)
	{
		bEndScreenShown = false;
		SetVisibility(SavedVisibility);
	}
	ReceiveRunStateChanged(NewState, OldState);
}

void UMegaRunWidget::HandleRunClockTick(int32 ElapsedSeconds, int32 RemainingSeconds)
{
	const UMegaRunSubsystem* Run = BoundRun.Get();
	ReceiveRunClockUpdated(ElapsedSeconds, RemainingSeconds, Run && Run->HasTimeLimit());
}

void UMegaRunWidget::HandleRunEnded(bool bVictory, float FinalTime)
{
	ReceiveRunEnded(bVictory, FinalTime);
}

void UMegaRunWidget::HandleBossPhaseStarted()
{
	ReceiveBossPhaseStarted();
}
