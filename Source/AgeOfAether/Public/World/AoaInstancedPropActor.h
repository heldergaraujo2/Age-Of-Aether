#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AoaInstancedPropActor.generated.h"

class UHierarchicalInstancedStaticMeshComponent;
class UStaticMesh;

/**
 * Ator de props instanciados (U09.1 Lorencia): agrupa todas as instancias de um mesmo objeto do acervo
 * (posicao/rotacao/escala originais do EncTerrain1.obj) em um unico HierarchicalInstancedStaticMeshComponent,
 * evitando milhares de atores e preservando colisao/navegacao quando aplicavel.
 */
UCLASS()
class AAoaInstancedPropActor : public AActor
{
	GENERATED_BODY()

public:
	AAoaInstancedPropActor();

	UFUNCTION(BlueprintCallable, Category = "Props")
	UHierarchicalInstancedStaticMeshComponent* GetInstances() const { return Instances; }

	UFUNCTION(BlueprintCallable, Category = "Props")
	void InitPropMesh(UStaticMesh* Mesh, bool bCollision, bool bCastShadow = true);

	UFUNCTION(BlueprintCallable, Category = "Props")
	int32 AddPropInstance(FVector Location, FRotator Rotation, float Scale);

	UFUNCTION(BlueprintCallable, Category = "Props")
	int32 GetInstanceCount() const;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Props")
	TObjectPtr<UHierarchicalInstancedStaticMeshComponent> Instances;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Props")
	bool bPropCollision = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Props")
	FName PropTypeName;
};
