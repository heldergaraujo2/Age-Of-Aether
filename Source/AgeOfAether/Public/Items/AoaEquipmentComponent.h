#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/AoaItemTypes.h"
#include "AoaEquipmentComponent.generated.h"

class UAoaInventoryComponent;

DECLARE_MULTICAST_DELEGATE(FOnAoaEquipmentChanged);

UENUM(BlueprintType)
enum class EAoaEquipOp : uint8
{
	Ok,
	InvalidSlot,
	ItemNotFound,
	NotEquippable,
	RequirementNotMet,
	InventoryFull,
	RevisionConflict,
	DuplicateConflict,
	InvalidRequest
};

USTRUCT(BlueprintType)
struct FAoaEquippedEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	FGuid InstanceId;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	int32 Quantity = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	EAoaEquipmentSlot Slot = EAoaEquipmentSlot::None;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	FAoaItemEnhancement Enhancement;
};

USTRUCT(BlueprintType)
struct FAoaEquipResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	EAoaEquipOp Op = EAoaEquipOp::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	FString Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	EAoaEquipmentSlot Slot = EAoaEquipmentSlot::None;

	UPROPERTY(BlueprintReadOnly, Category = "Equipment")
	int32 Revision = 0;

	static FAoaEquipResult MakeOk() { FAoaEquipResult R; R.bSuccess = true; R.Op = EAoaEquipOp::Ok; return R; }
	static FAoaEquipResult MakeError(EAoaEquipOp InOp, const FString& InDetail) { FAoaEquipResult R; R.bSuccess = false; R.Op = InOp; R.Detail = InDetail; return R; }
};

/**
 * Equipamento do personagem (U05): slots estaveis Weapon/Shield, requisitos parametrizaveis,
 * transacao atomica com o inventario (backup/restore), troca validando espaco antes do commit,
 * IDs/quantidades preservados (TryAddWithId devolve a mesma instancia), idempotencia por OpId e revisao.
 * Atributos derivados (GetTotalModifiers) sao recalculados do estado equipado — nunca acumulam.
 */
UCLASS(ClassGroup = (Inventory), meta = (BlueprintSpawnableComponent))
class UAoaEquipmentComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaEquipmentComponent();

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	int32 GetRevision() const { return Revision; }

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	int32 GetOwnerLevel() const { return OwnerLevel; }

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	void SetOwnerLevel(int32 InLevel) { OwnerLevel = FMath::Max(0, InLevel); }

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	bool GetEquipped(EAoaEquipmentSlot Slot, FAoaEquippedEntry& OutEntry) const;

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	bool HasEquipped(EAoaEquipmentSlot Slot) const;

	/** Soma derivada dos modificadores dos itens equipados. */
	UFUNCTION(BlueprintCallable, Category = "Equipment")
	FAoaAttrMods GetTotalModifiers() const;

	/**
	 * Equipa a instancia do inventario no slot da definicao.
	 * Se o slot estiver ocupado, valida espaco para o item anterior ANTES do commit e faz a troca atomica.
	 */
	FAoaEquipResult TryEquip(UAoaInventoryComponent* Inventory, const FGuid& InstanceId, const FGuid& OpId = FGuid(), int32 ExpectedRevision = -1);

	/** Remove o item do slot e devolve ao inventario com o MESMO InstanceId/quantidade (falha = sem mutacao). */
	FAoaEquipResult TryUnequip(UAoaInventoryComponent* Inventory, EAoaEquipmentSlot Slot, const FGuid& OpId = FGuid(), int32 ExpectedRevision = -1);

	UFUNCTION(BlueprintCallable, Category = "Equipment")
	FString DebugDump() const;

	/** U12: acesso de persistencia local (limpar/backup/restaurar estado equipado). */
	void ResetForLoad();
	TArray<FAoaEquippedEntry> GetEquippedEntriesCopy() const { return Equipped; }
	void RestoreEquippedEntries(const TArray<FAoaEquippedEntry>& InEntries, int32 InRevision);

	FOnAoaEquipmentChanged OnEquipmentChanged;

protected:
	UPROPERTY()
	TArray<FAoaEquippedEntry> Equipped;

	int32 Revision = 0;
	int32 OwnerLevel = 1;

	struct FProcessedOp
	{
		FAoaEquipResult Result;
		FString Signature;
	};
	TMap<FGuid, FProcessedOp> ProcessedOps;
	TArray<FGuid> OpOrder;

	bool TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaEquipResult& OutResult);
	void RecordOp(const FGuid& OpId, const FString& Signature, const FAoaEquipResult& Result);
	void Commit();
};
