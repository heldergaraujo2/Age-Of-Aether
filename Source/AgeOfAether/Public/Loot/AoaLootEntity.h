#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Items/AoaItemTypes.h"
#include "AoaLootEntity.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class USphereComponent;

/**
 * Entidade de loot no mundo (U08): definicao do mesmo registro de itens (inventario/equipamento/loja),
 * ownership, expiracao e representacao visual (malha real do item quando disponivel; substituto
 * temporario documentado para itens sem malha no lote). Entidade nunca e apagada antes do commit da coleta.
 */
UCLASS()
class AAoaLootEntity : public AActor
{
	GENERATED_BODY()

public:
	AAoaLootEntity();

	void InitLoot(const FGuid& InLootId, FName InDefinitionId, int32 InQuantity, const FGuid& InOwnerId, double InExpireAtSeconds, bool bInDiscarded, double InSpawnTimeSeconds);

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	FGuid LootId;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	FAoaItemEnhancement Enhancement;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	int32 Quantity = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	FGuid OwnerId;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	double ExpireAtSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	double SpawnTimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	bool bCollected = false;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	bool bDiscarded = false;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	bool bUsingRealItemMesh = false;

	UFUNCTION(BlueprintCallable, Category = "Loot")
	FString GetLootSummary() const;

	UFUNCTION(BlueprintCallable, Category = "Loot")
	UStaticMeshComponent* GetVisual() const { return Visual; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Loot")
	USceneComponent* Root;

	UPROPERTY(VisibleAnywhere, Category = "Loot")
	UStaticMeshComponent* Visual;

	UPROPERTY(VisibleAnywhere, Category = "Loot")
	UPointLightComponent* Glow;

	/** Proxy de clique (U09.1): esfera QueryOnly que so bloqueia o canal Visibility para o clique esquerdo coletar o loot. */
	UPROPERTY(VisibleAnywhere, Category = "Loot")
	USphereComponent* ClickProxy;
};
