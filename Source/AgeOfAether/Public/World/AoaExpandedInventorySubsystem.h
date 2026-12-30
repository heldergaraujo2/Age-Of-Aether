#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaExpandedInventorySubsystem.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;

/**
 * Inventario Expandido original Season 6 (tecla K / item Inventory Expansion GET_ITEM(14,162) = mu.7330 "Magic Backpack").
 * Cada expansao adiciona `rows_per_expansion` linhas (4 = +32 celulas: INVENTORY_EXT1/EXT2 do GameServer original), ate
 * `max_expansions` (2 no original S6 -> 8x16 = 128 celulas). O item de expansao e consumido do inventario.
 * Persistencia editavel em Saved/AoaSaves/expanded_inventory.json (por conta + personagem).
 * Config: Config/AoaGameData/runtime.json -> "expanded_inventory" (enabled, max_expansions, rows_per_expansion, expand_items, default_account).
 */
UCLASS()
class UAoaExpandedInventorySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") bool LoadStore();
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") bool SaveStore() const;

	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") int32 GetMaxExpansions() const { return MaxExpansions; }
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") int32 GetRowsPerExpansion() const { return RowsPerExpansion; }
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") int32 GetExpansionCount() const { return Records.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") int32 GetExpansions(const FString& Account, const FString& Character) const;
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") int32 GetRowsFor(const FString& Account, const FString& Character) const;
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") int32 GetExtraRowsFor(const FString& Account, const FString& Character) const;
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString GetExpandItemsText() const;
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString GetLastResult() const { return LastResult; }

	/** Resolve conta/personagem do jogador atual (conta do GameClient; fallback default_account) e aplica as linhas na grade. */
	void ApplyToCharacter(AAoaCharacter* Player, const FString& CharacterName = FString());
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") bool ApplyRows(const FString& Account, const FString& Character, UAoaInventoryComponent* Inventory) const;

	/** Aplica o ExtInventory vindo do GameServer/DataServer (0..max_expansions): atualiza o store, as linhas da grade e persiste. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") bool ApplyServerExt(AAoaCharacter* Player, int32 Expansions, const FString& CharacterName);

	/** Consome 1 item de expansao do inventario (mu.7330) e libera +rows_per_expansion linhas. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString TryExpandWithItem(AAoaCharacter* Player, const FString& CharacterName = FString());
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString GrantExpandItem(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString ResetCharacter(AAoaCharacter* Player, const FString& CharacterName = FString());
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString GetSummary(AAoaCharacter* Player, const FString& CharacterName = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString GetAccountSummary(const FString& Account, const FString& Character) const;

	/** Identidade usada no save: conta do GameClient (ou default_account) + nome do personagem. */
	UFUNCTION(BlueprintCallable, Category = "Inventory|Expanded") FString ResolveAccount(AAoaCharacter* Player) const;

private:
	struct FRecord
	{
		FString Account;
		FString Character;
		int32 Expansions = 0;
	};

	int32 FindRecord(const FString& Account, const FString& Character) const;
	bool EnsureCharacterName(AAoaCharacter* Player, const FString& CharacterName, FString& OutChar) const;
	int32 ConsumeExpandItem(AAoaCharacter* Player, FString& OutDefId);

	TArray<FRecord> Records;
	FString StoreFile;
	FString LastResult = TEXT("nenhuma acao executada");
	FString DefaultAccount = TEXT("teste");
	TArray<FString> ExpandItems;
	int32 MaxExpansions = 2;
	int32 RowsPerExpansion = 4;
	bool bConfigEnabled = true;
};
