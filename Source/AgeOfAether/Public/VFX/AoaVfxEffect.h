#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AoaVfxEffect.generated.h"

class USkeletalMesh;
class USkeletalMeshComponent;
class UAnimSequence;
class UPointLightComponent;

/**
 * Efeito visual transitorio da Consolidacao (U07): reproduz um modelo/anime VFX real do acervo
 * (ex.: Effect/FlameStrike.bmd v12 -> FlameStrike_Act00) no ponto do impacto e se autodestroi.
 * Nao decide dano/custo/recarga: e apenas apresentacao ligada ao evento de combate.
 */
UCLASS()
class AAoaVfxEffect : public AActor
{
	GENERATED_BODY()

public:
	AAoaVfxEffect();

	virtual void Tick(float DeltaSeconds) override;

	/** Inicializa o efeito com malha + animacao reais; duracao em segundos (0 = comprimento do clipe). */
	void InitEffect(USkeletalMesh* InMesh, UAnimSequence* InAnim, float DurationSeconds = 0.f, float InScale = 1.f);

	UFUNCTION(BlueprintCallable, Category = "VFX")
	FString GetEffectName() const;

	UFUNCTION(BlueprintCallable, Category = "VFX")
	bool IsEffectActive() const { return bActive; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "VFX")
	USceneComponent* Root;

	UPROPERTY(VisibleAnywhere, Category = "VFX")
	USkeletalMeshComponent* MeshComp;

	UPROPERTY(VisibleAnywhere, Category = "VFX")
	UPointLightComponent* FlashLight;

	UPROPERTY()
	TObjectPtr<UAnimSequence> ActiveAnim = nullptr;

	bool bActive = false;
	double EndTimeSeconds = 0.0;
	float BaseLightIntensity = 0.f;
};
