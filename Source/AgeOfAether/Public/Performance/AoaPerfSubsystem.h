#pragma once
#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaPerfSubsystem.generated.h"

/** U13: amostragem leve de performance em runtime (janela movel de frames): FPS medio, pior frame, draw calls nao
 *  depende de RHI; apenas DeltaTime. Usado para baseline PIE/MCP e testes deterministicos. */
UCLASS()
class UAoaPerfSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()
public:
	static constexpr int32 WindowSize = 120;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	void RecordFrame(float DeltaSeconds);
	void ResetSamples();
	void SetRecordingEnabled(bool bEnable) { bEnabled = bEnable; }
	int32 GetSampleCount() const { return Samples.Num(); }
	int64 GetTotalFrames() const { return TotalFrames; }
	double GetAverageFrameMs() const;
	double GetWorstFrameMs() const;
	double GetBestFrameMs() const;
	double GetAverageFPS() const;
	double GetOnePercentLowFPS() const;
	FString FormatSummary() const;
protected:
	TArray<float> Samples;
	int64 TotalFrames = 0;
	int32 WriteIndex = 0;
	bool bEnabled = true;
	/** P-UE-35: log periodico do resumo (a cada 5 s) para medicao no executavel empacotado (-log). */
	double PerfLogAccumulator = 0.0;
};
