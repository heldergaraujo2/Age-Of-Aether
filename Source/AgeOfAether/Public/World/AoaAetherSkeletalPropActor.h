#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AoaAetherSkeletalPropActor.generated.h"

class USkeletalMeshComponent;
class USkeletalMesh;
class UAnimSequence;

/** Ator para os props esqueleticos animados importados do mapa convertido Aether (Lorencia GLB). */
UCLASS()
class AGEOFAETHER_API AAoaAetherSkeletalPropActor : public AActor
{
	GENERATED_BODY()

public:
	AAoaAetherSkeletalPropActor();

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable, Category = "AetherMap")
	void SetupSkeletalProp(USkeletalMesh* InMesh, UAnimSequence* InAnim, bool bLoop = true);

	UPROPERTY(VisibleAnywhere, Category = "AetherMap")
	TObjectPtr<USkeletalMeshComponent> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AetherMap")
	TObjectPtr<UAnimSequence> LoopAnimation;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AetherMap")
	bool bLoopAnimation = true;

protected:
	void ApplyAnimation();
};
