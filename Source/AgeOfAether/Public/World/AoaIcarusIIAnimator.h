#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AoaIcarusIIAnimator.generated.h"

class UAoaIcarusIIAnimData;
class UMaterialInstanceDynamic;
class UMeshComponent;

/**
 * Controlador do mapa Icarus II "Ventos do Alto" no Mundo Aberto.
 * - Reproduz em loop (24 s) os canais de transformacao (659 nos) amostrados do GLB.
 * - Atualiza o EmissiveFactor dos 5 materiais animados (KHR_animation_pointer) a partir da tabela de Emissao.
 * - As 37 deformacoes morph (15 bandeiras + 22 arvores) ficam nos SkeletalProps com os AnimSequence importados.
 * O Root e a ancora do mapa (posicionado acima de Lorencia); os atores filhos usam transform relativo.
 */
UCLASS()
class AGEOFAETHER_API AAoaIcarusIIAnimator : public AActor
{
	GENERATED_BODY()

public:
	AAoaIcarusIIAnimator();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Reassocia os atores filhos (tags IC2Track:<label>) aos tracks do payload. */
	UFUNCTION(BlueprintCallable, Category = "IcarusII")
	void RebuildBindings();

	/** Define um instante fixo da animacao (0..24 s), util para inspecao/PIE. */
	UFUNCTION(BlueprintCallable, Category = "IcarusII")
	void SetAnimationTime(float TimeSeconds);

	UFUNCTION(BlueprintCallable, Category = "IcarusII")
	void SetAnimationPlaying(bool bPlay) { bPlayAnimation = bPlay; }

	UFUNCTION(BlueprintCallable, Category = "IcarusII")
	float GetAnimationTime() const { return Elapsed; }

	UFUNCTION(BlueprintCallable, Category = "IcarusII")
	FString DescribeAnimation() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IcarusII")
	TObjectPtr<UAoaIcarusIIAnimData> AnimData;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IcarusII")
	bool bPlayAnimation = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IcarusII")
	float PlayRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "IcarusII")
	FString MaterialAssetFolder = TEXT("/Game/AgeOfAether/World/IcarusII/Assets/scene/Materials/");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IcarusII")
	TObjectPtr<USceneComponent> Root;

private:
	struct FTransformTrack
	{
		FName Key;
		TArray<float> Loc;   // KeyCount * 3 (UE local space, cm)
		TArray<float> Rot;   // KeyCount * 4 (quat xyzw, UE space)
		TArray<float> Scale; // KeyCount * 3 (UE scale)
	};

	struct FEmissiveTrack
	{
		FString Name;
		TArray<float> RGB; // EmissiveKeyCount * 3
		int32 RuntimeMIDIndex = INDEX_NONE;
	};

	bool ParsePayload();
	bool BindsNeedRefresh();
	void SetupEmissiveMaterials();
	void BindChildActors();
	void ApplyTransforms(float TimeSeconds);
	void ApplyEmissive(float TimeSeconds);

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> RuntimeMIDs;

	TArray<FTransformTrack> Tracks;
	TArray<FEmissiveTrack> Emissives;
	TMap<FName, TWeakObjectPtr<AActor>> BoundActors;
	TMap<FString, int32> EmissiveByName;

	float Duration = 24.0f;
	int32 TransformKeyCount = 0;
	int32 EmissiveKeyCount = 0;
	float Elapsed = 0.0f;
	bool bParsed = false;
	bool bBindingsBuilt = false;
};
