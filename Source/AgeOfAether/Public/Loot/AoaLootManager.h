#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Items/AoaItemTypes.h"
#include "AoaLootManager.generated.h"

class AAoaEnemyActor;
class AAoaLootEntity;
class UAoaInventoryComponent;

/** Entrada de tabela de loot configuravel (U08) — determinismo por seed controlada. */
USTRUCT(BlueprintType)
struct FAoaLootTableEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	FName DefinitionId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	int32 MinQty = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	int32 MaxQty = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	float Chance = 1.f;
};

struct FAoaLootTableRegistry
{
	static const TArray<FAoaLootTableEntry>& GetDefaults();
	/** Rolagem deterministica: mesma seed -> mesmas definicoes/quantidades. */
	static void RollWithSeed(int32 Seed, TArray<FName>& OutDefinitions, TArray<int32>& OutQuantities);

	/** P-UE-45 (CP-045): rolagem AoA por grau G1..G10 - tabela base + 1 peca garantida do grau (arma/armadura/acessorio). */
	static void RollForGrade(int32 Seed, int32 Grade, TArray<FName>& OutDefinitions, TArray<int32>& OutQuantities);
};

UENUM(BlueprintType)
enum class EAoaLootOp : uint8
{
	Ok,
	InvalidRequest,
	EnemyInvalid,
	AlreadyGenerated,
	LootNotFound,
	AlreadyCollected,
	NotOwner,
	Expired,
	OutOfRange,
	InventoryFull,
	InvalidQuantity,
	NotDiscardable,
	NotFound,
	DuplicateConflict
};

USTRUCT(BlueprintType)
struct FAoaLootResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	EAoaLootOp Op = EAoaLootOp::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	FString Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	FGuid LootId;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	TArray<FGuid> InstanceIds;

	UPROPERTY(BlueprintReadOnly, Category = "Loot")
	int32 InventoryRevision = 0;

	static FAoaLootResult MakeOk() { FAoaLootResult R; R.bSuccess = true; R.Op = EAoaLootOp::Ok; return R; }
	static FAoaLootResult MakeError(EAoaLootOp InOp, const FString& InDetail) { FAoaLootResult R; R.bSuccess = false; R.Op = InOp; R.Detail = InDetail; return R; }
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAoaLootEvent, FName /*DefinitionId*/, int32 /*Quantity*/);

/**
 * Gerenciador de loot da sessao (U08): consome o evento de morte do U07, gera loot UMA vez por inimigo
 * (seed controlada), mantem entidades no mundo com ownership/expiracao, coleta em alcance com transferencia
 * atomica para o inventario (falha = entidade intacta + snapshot identico), descarte autorizado e limpeza de
 * expirados sem tocar o inventario. Idempotencia por OpId nas transmutacoes de inventario.
 */
UCLASS()
class AAoaLootManager : public AActor
{
	GENERATED_BODY()

public:
	AAoaLootManager();

	/** O mapa pode ter um gerenciador com parametros definidos pelo designer. */
	static AAoaLootManager* EnsureForWorld(UWorld* World);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	float CollectRangeCm = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	double LootLifetimeSeconds = 120.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	bool bAutoCleanup = true;

	/** Consome automaticamente o evento OnEnemyDied (U07) dos inimigos do mapa (uma vez por inimigo). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Loot")
	bool bAutoLootOnEnemyDeath = true;

	/** Gera loot pela morte do inimigo (uma unica vez por inimigo). */
	TArray<AAoaLootEntity*> GenerateLoot(AAoaEnemyActor* Enemy, const FGuid& OwnerId, int32 Seed, double NowSeconds);

	/** Conveniencia: usa a seed configurada no inimigo. */
	TArray<AAoaLootEntity*> GenerateLootForEnemy(AAoaEnemyActor* Enemy, const FGuid& OwnerId, double NowSeconds);

	/** Coleta atomica em alcance: valida dono/expiracao/alcance/capacidade; falha mantem a entidade intacta. */
	FAoaLootResult TryCollect(AAoaLootEntity* Entity, UAoaInventoryComponent* Inventory, const FVector& CollectorLocation, const FGuid& OwnerId, double NowSeconds, const FGuid& OpId = FGuid());

	/** Descarte autorizado: retira do inventario atomicamente e cria UMA entidade de loot no mundo. */
	FAoaLootResult TryDiscard(UAoaInventoryComponent* Inventory, const FGuid& InstanceId, int32 Quantity, const FVector& DropLocation, const FGuid& OwnerId, double NowSeconds, const FGuid& OpId = FGuid());

	/** Remove entidades expiradas (nao coletadas). Nunca altera inventario. Retorna quantas removeu. */
	int32 CleanupExpired(double NowSeconds);

	UFUNCTION(BlueprintCallable, Category = "Loot")
	int32 GetActiveLootCount() const;

	UFUNCTION(BlueprintCallable, Category = "Loot")
	AAoaLootEntity* FindNearestActiveLoot(const FVector& From) const;

	/** F12 ignora loot de terceiros, expirado e fora do alcance. Prefere uma pilha que caiba. */
	AAoaLootEntity* FindForCollection(const FVector& From, const FGuid& CollectorId,
		double NowSeconds, const UAoaInventoryComponent& Inventory) const;

	const TArray<TObjectPtr<AAoaLootEntity>>& GetActiveLoot() const { return ActiveLoot; }

	FOnAoaLootEvent OnLootSpawned;
	FOnAoaLootEvent OnLootCollected;
	FOnAoaLootEvent OnLootDiscarded;
	FOnAoaLootEvent OnLootExpired;

protected:
	virtual void Tick(float DeltaSeconds) override;
	virtual void BeginPlay() override;

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	void ObserveSpawn(AActor* Actor);
	void HandleEnemyDied(AAoaEnemyActor* Enemy);
	FDelegateHandle SpawnHandle;

	UPROPERTY()
	TArray<TObjectPtr<AAoaLootEntity>> ActiveLoot;

	/** Entidades ja coletadas (ocultas, mantidas para replay idempotente de OpId e auditoria). */
	UPROPERTY()
	TArray<TObjectPtr<AAoaLootEntity>> CollectedLoot;

	FAoaLootResult SpawnLootEntity(FName DefinitionId, int32 Quantity, const FGuid& OwnerId, const FVector& Location, double ExpireAtSeconds, bool bDiscarded, double NowSeconds, const FAoaItemEnhancement* Options = nullptr);

	struct FProcessedLootOp
	{
		FAoaLootResult Result;
		FString Signature;
	};
	TMap<FGuid, FProcessedLootOp> ProcessedOps;
	TArray<FGuid> OpOrder;
	bool TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaLootResult& OutResult);
	void RecordOp(const FGuid& OpId, const FString& Signature, const FAoaLootResult& Result);
};
