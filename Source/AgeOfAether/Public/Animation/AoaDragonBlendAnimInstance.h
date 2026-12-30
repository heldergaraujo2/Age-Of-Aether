#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "AoaDragonBlendAnimInstance.generated.h"

class UAnimSequence;

/**
 * UE-CP-106: instancia de animacao nativa com crossfade suave para a armadura Dragon.
 * O proxy toca a sequencia atual (ex.: AN_Vigilia no Idle, ou um clipe original do jogo retargetado)
 * e mantem a sequencia anterior por BlendDuration, avaliando as duas poses e misturando com smoothstep.
 * Usada apenas no componente mestre (SK_Dragon_Armor); as outras 4 pecas seguem por LeaderPose.
 */
struct FAoaDragonBlendAnimInstanceProxy : public FAnimInstanceProxy
{
public:
	FAoaDragonBlendAnimInstanceProxy() = default;
	explicit FAoaDragonBlendAnimInstanceProxy(UAnimInstance* InAnimInstance) : FAnimInstanceProxy(InAnimInstance) {}

	virtual void UpdateAnimationNode(const FAnimationUpdateContext& InContext) override;
	virtual bool Evaluate(FPoseContext& Output) override;

	void RequestPlay(UAnimSequence* NewSeq, bool bLoop, float InBlendTime, bool bRestart);
	void RequestStop();
	bool IsBlending() const { return PreviousSequence != nullptr && BlendDuration > KINDA_SMALL_NUMBER && BlendElapsed < BlendDuration; }
	float GetBlendAlpha() const
	{
		if (!IsBlending()) { return 1.f; }
		const float Raw = FMath::Clamp(BlendElapsed / BlendDuration, 0.f, 1.f);
		return Raw * Raw * (3.f - 2.f * Raw);
	}
	float GetBlendDuration() const { return BlendDuration; }

	UAnimSequence* CurrentSequence = nullptr;
	UAnimSequence* PreviousSequence = nullptr;
	float CurrentTime = 0.f;
	float PreviousTime = 0.f;
	float BlendDuration = 0.f;
	float BlendElapsed = 0.f;
	float PlayRate = 1.f;
	bool CurrentLoop = true;
	bool PreviousLoop = true;
	bool bPlaying = true;
	bool bHasPose = false;
	FDeltaTimeRecord DeltaTimeRecord;
};

UCLASS(Transient, NotBlueprintable)
class UAoaDragonBlendAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Troca para Sequence com crossfade de BlendTime segundos (0 = corte seco). */
	void PlayDragonSequence(UAnimSequence* Sequence, bool bLoop, float BlendTime, bool bRestart);
	void StopDragonSequence();
	bool IsBlending() const;
	float GetBlendAlpha() const;
	float GetBlendDuration() const;
	float GetCurrentTime() const;
	FString GetCurrentClipName() const;
	UAnimSequence* GetCurrentSequence() const { return RefCurrent; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

	UPROPERTY(Transient) TObjectPtr<UAnimSequence> RefCurrent;
	UPROPERTY(Transient) TObjectPtr<UAnimSequence> RefPrevious;
};
