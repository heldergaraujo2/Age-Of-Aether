#include "Performance/AoaPerfSubsystem.h"
#include "Tickable.h"
#include "Stats/Stats.h"
#include "RHIStats.h"

void UAoaPerfSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (bEnabled && DeltaTime > 0.f) { RecordFrame(DeltaTime); }
	// P-UE-35: log periodico para baseline no executavel empacotado (arquivo de log com -log).
	PerfLogAccumulator += static_cast<double>(DeltaTime);
	if (PerfLogAccumulator >= 5.0)
	{
		PerfLogAccumulator = 0.0;
		// P-UE-35 (CP-053): instrumentacao de draw calls/primitivas RHI do ultimo frame no pacote.
		const int32 DrawCalls = static_cast<int32>(GNumDrawCallsRHI[0]);
		const int32 Primitives = static_cast<int32>(GNumPrimitivesDrawnRHI[0]);
		UE_LOG(LogTemp, Log, TEXT("AoaPerf: %s drawCalls=%d prims=%d"), *FormatSummary(), DrawCalls, Primitives);
	}
}

TStatId UAoaPerfSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaPerfSubsystem, STATGROUP_Tickables);
}

void UAoaPerfSubsystem::RecordFrame(float DeltaSeconds)
{
	if (DeltaSeconds <= 0.f) { return; }
	++TotalFrames;
	if (Samples.Num() < WindowSize) { Samples.Add(DeltaSeconds); return; }
	Samples[WriteIndex % WindowSize] = DeltaSeconds;
	WriteIndex = (WriteIndex + 1) % WindowSize;
}

void UAoaPerfSubsystem::ResetSamples()
{
	Samples.Empty(); TotalFrames = 0; WriteIndex = 0;
}

double UAoaPerfSubsystem::GetAverageFrameMs() const
{
	if (Samples.Num() == 0) { return 0.0; }
	double Sum = 0.0; for (float S : Samples) { Sum += S; }
	return (Sum / Samples.Num()) * 1000.0;
}

double UAoaPerfSubsystem::GetWorstFrameMs() const
{
	if (Samples.Num() == 0) { return 0.0; }
	float Worst = 0.f; for (float S : Samples) { Worst = FMath::Max(Worst, S); }
	return Worst * 1000.0;
}

double UAoaPerfSubsystem::GetBestFrameMs() const
{
	if (Samples.Num() == 0) { return 0.0; }
	float Best = Samples[0]; for (float S : Samples) { Best = FMath::Min(Best, S); }
	return Best * 1000.0;
}

double UAoaPerfSubsystem::GetAverageFPS() const
{
	const double Ms = GetAverageFrameMs();
	return Ms > 0.0 ? 1000.0 / Ms : 0.0;
}

double UAoaPerfSubsystem::GetOnePercentLowFPS() const
{
	if (Samples.Num() == 0) { return 0.0; }
	TArray<float> Sorted = Samples; Sorted.Sort();
	const int32 Count = FMath::Max(1, Sorted.Num() / 100);
	double Sum = 0.0; for (int32 i = Sorted.Num() - Count; i < Sorted.Num(); ++i) { Sum += Sorted[i]; }
	const double Ms = (Sum / Count) * 1000.0;
	return Ms > 0.0 ? 1000.0 / Ms : 0.0;
}

FString UAoaPerfSubsystem::FormatSummary() const
{
	return FString::Printf(TEXT("frames=%lld window=%d avgMs=%.2f worstMs=%.2f bestMs=%.2f avgFPS=%.1f low1FPS=%.1f"), TotalFrames, Samples.Num(), GetAverageFrameMs(), GetWorstFrameMs(), GetBestFrameMs(), GetAverageFPS(), GetOnePercentLowFPS());
}
