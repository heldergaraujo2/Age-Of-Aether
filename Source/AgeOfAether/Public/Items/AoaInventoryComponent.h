#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/AoaItemTypes.h"
#include "AoaInventoryComponent.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnAoaInventoryChanged);

/** Backup completo do estado do inventario (transacoes atomicas U05-U08: restaurar em falha = snapshot identico). */
struct FAoaInventoryStateBackup
{
	TMap<FGuid, FAoaItemInstance> Instances;
	TArray<FGuid> CellMap;
	int32 Revision = 0;
};

/**
 * Inventario 8x8 (64 celulas) do jogador — estado fora do widget, sessao in-memory.
 * Contrato (U04.1): operacoes atomicas por ID; falha = snapshot identico;
 * eventos somente apos commit. Grade zero-based 0..7, index = y*8+x.
 */
UCLASS(ClassGroup = (Inventory), meta = (BlueprintSpawnableComponent))
class UAoaInventoryComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaInventoryComponent();

	static constexpr int32 GridSize = 8;
	static constexpr int32 CellCount = GridSize * GridSize;
	/** Inventario expandido original (INVENTORY_EXT1/EXT2): base 8 linhas; cada expansao +4 linhas (32 celulas). */
	static constexpr int32 BaseRows = 8;
	static constexpr int32 MaxRows = 16; // 8 base + 2 expansoes x 4 linhas

	/** Linhas atuais da grade (8 base; ate 16 com Expansao de Inventario). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 GetRowCount() const { return Rows; }
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 GetCellCount() const { return Rows * GridSize; }
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 GetExtraRows() const { return Rows - BaseRows; }
	/** Ajusta as linhas da grade (8..16). Reduzir e recusado se houver item alem das novas linhas. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool SetRows(int32 NewRows);
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool SetExtraRows(int32 ExtraRows);

	/** Consulta imutavel para apresentacao. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FAoaInventorySnapshot QuerySnapshot() const;

	/** Aloca instancia nova na primeira posicao valida (ou preferida). Empilhavel aceita 1..MaxStack; nao-empilhavel exige 1. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FAoaInvResult TryAdd(FName DefinitionId, int32 Quantity, int32 PreferredX = -1, int32 PreferredY = -1);

	/** Sobrecarga C++ com id de saida (sem UFUNCTION: UHT nao suporta overload/default em referencia). */
	FAoaInvResult TryAdd(FName DefinitionId, int32 Quantity, int32 PreferredX, int32 PreferredY, FGuid& OutInstanceId);

	/** Remove quantidade parcial ou total; quantidade invalida = erro sem mutacao. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FAoaInvResult TryRemove(const FGuid& InstanceId, int32 Quantity);

	/** Move mantendo o ID; valida limites e overlap (ignorando o proprio footprint). Mesma posicao = no-op Ok. */
	FAoaInvResult TryMove(const FGuid& InstanceId, int32 NewX, int32 NewY);

	/** Split: nova instancia com a mesma definicao; origem reduzida; soma conservada; qty total/zero invalido. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FAoaInvResult TrySplit(const FGuid& InstanceId, int32 Quantity, FGuid& OutNewInstanceId);

	/** Merge: mesmo MaxStack respeitado; rejeicao explicita se estourar; fonte removida se absorvida. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FAoaInvResult TryMerge(const FGuid& SourceId, const FGuid& TargetId);

	/** Estado para testes/UI. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool IsCellOccupied(int32 X, int32 Y) const;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FGuid GetInstanceIdAt(int32 X, int32 Y) const;

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 GetInstanceCount() const { return Instances.Num(); }

	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 GetOccupiedCellCount() const;

	/** Dump legivel para verificacao via python/MCP (INV-22). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	FString DebugDump() const;

	// ---------------------------------------------------------------- Extensoes transacionais (U05-U08)
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 GetRevision() const { return Revision; }

	/** Consulta instancia por ID (nullptr se ausente). */
	const FAoaItemInstance* FindById(const FGuid& InstanceId) const;

	/** Soma de quantidades de uma definicao (conservacao). */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	int32 CountTotalQuantity(FName DefinitionId) const;

	/** Backup/restauracao fiel (revisao inclusa) para transacoes atomicas entre componentes. */
	FAoaInventoryStateBackup BackupState() const;
	void RestoreState(const FAoaInventoryStateBackup& Backup);

	/** U12: limpa o inventario para carga de save (mantem grade 64 e emite mudanca). */
	void ResetForLoad();

	/** Simula (sem mutar): cabe uma instancia NOVA (sem merge) em first-fit? */
	bool CanAddInstance(FName DefinitionId, FString& OutWhy) const;

	/** Simula (sem mutar): plano de adicao em lote (merge explicito em pilhas existentes + novas pilhas). */
	bool CanAddQuantity(FName DefinitionId, int32 Quantity, FString& OutWhy) const;

	/** Adicao atomica em lote: preenche pilhas existentes da mesma definicao e cria novas pilhas ate MaxStack. */
	FAoaInvResult TryAddQuantity(FName DefinitionId, int32 Quantity, TArray<FGuid>& OutInstanceIds);

	/** Adiciona instancia nova preservando InstanceId (retorno de equipamento/desequipar); rejeita ID duplicado. */
	FAoaInvResult TryAddWithId(FName DefinitionId, int32 Quantity, const FGuid& InInstanceId, int32 PreferredX = -1, int32 PreferredY = -1);

	/** Variante C++ com aprimoramento (upgrade/luck/addoption/harmony/380/sockets) preservado (equip/desequipar/save). */
	FAoaInvResult TryAddWithIdEx(FName DefinitionId, int32 Quantity, const FGuid& InInstanceId, int32 PreferredX, int32 PreferredY, const FAoaItemEnhancement& Enhancement);

	/** Adiciona 1 instancia nao empilhavel com aprimoramento completo (recompensas de mix/seed/seed sphere). */
	FAoaInvResult TryAddEx(FName DefinitionId, const FAoaItemEnhancement& Enhancement, int32 PreferredX = -1, int32 PreferredY = -1, FGuid* OutInstanceId = nullptr);

	/** Substitui o aprimoramento de uma instancia existente (jewels/harmony/sockets); emite mudanca. */
	UFUNCTION(BlueprintCallable, Category = "Inventory")
	bool UpdateEnhancement(const FGuid& InstanceId, const FAoaItemEnhancement& NewEnhancement);

	/** Emissao somente apos commit bem-sucedido. */
	FOnAoaInventoryChanged OnInventoryChanged;

protected:
	UPROPERTY()
	TMap<FGuid, FAoaItemInstance> Instances;

	/** Ocupacao por celula (index = Y*8+X); FGuid invalido = livre. */
	UPROPERTY()
	TArray<FGuid> CellMap;

	/** Linhas atuais (BaseRows..MaxRows). */
	int32 Rows = BaseRows;

	int32 Revision = 0;

	const FAoaItemDefinition* ResolveDefinition(FName DefinitionId, FAoaInvResult& OutError) const;
	bool FootprintFits(const FAoaItemDefinition& Def, int32 X, int32 Y, const FGuid& IgnoreInstance, FString& OutWhy) const;
	void Occupy(const FAoaItemInstance& Inst);
	void Release(const FAoaItemInstance& Inst);
	bool FindFirstFit(const FAoaItemDefinition& Def, int32& OutX, int32& OutY) const;
	void Commit();

	/** Plano de adicao em lote sobre copias (validacao atomica antes de qualquer mutacao). */
	struct FAddPlanStep
	{
		bool bMerge = false;
		FGuid ExistingId;
		int32 Qty = 0;
		int32 X = 0;
		int32 Y = 0;
	};
	bool BuildAddPlan(const FAoaItemDefinition& Def, int32 Quantity, TArray<FAddPlanStep>& OutPlan, FString& OutWhy) const;
};
