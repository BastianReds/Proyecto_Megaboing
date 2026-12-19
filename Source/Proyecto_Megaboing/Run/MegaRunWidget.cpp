#include "MegaRunWidget.h"
#include "MegaRunSubsystem.h"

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
	ReceiveShowEndScreen(bVictory, FinalTime);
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
