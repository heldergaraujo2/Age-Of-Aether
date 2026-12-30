#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "AoaWarehouseSubsystem.generated.h"

class AAoaCharacter;
class FSocket;
class UAoaInventoryComponent;
struct FAoaItemDefinition;

USTRUCT(BlueprintType)
struct FAoaWarehouseSlotInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") bool bEmpty = true;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") FString DefinitionId;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") int32 Quantity = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") int32 Width = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") int32 Height = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") FAoaItemEnhancement Enhancement;
	UPROPERTY(BlueprintReadOnly, Category = "Warehouse") FString EnhancementText;
};

/**
 * Armazem (Warehouse) classico Season 6 com persistencia real no DataServer dedicado (TCP 55960).
 * Protocolo original do DataServer (WAREHOUSE_SIZE=240, MAX_ITEM_OPTION=16):
 *  - C1 05 00 WarehouseItemRecv (index, account, WarehouseNumber) -> C2 05 00 WarehouseItemSend (240x16, Money, Password)
 *    ou C1 05 01 WarehouseFree (conta ainda sem armazem: itens 0xFF).
 *  - C2 05 30 WarehouseItemSaveRecv (240x16, Money, Password DWORD, WarehouseNumber).
 * O cliente Unreal conecta ao DataServer como GameServer (C1 00 ServerInfo), carrega o armazem da conta e
 * envia o save a cada deposito/retirada. Grade 8 x 30 celulas em 2 paginas de 8 x 15 (120 celulas base;
 * pagina 2 liberada pela "Vault Expansion Certificate" / mu.7331 -> ExtWarehouse=1, como no original).
 * Registro de 16 bytes por celula: [0..1] ItemIndex LE (ex.: 7330), [2] quantidade, [3] nivel, [4..15] 0; vazio = 0xFF.
 * Config: runtime.json -> "warehouse" (enabled, host, port, account, base_slots=120, ext_slots=120).
 */
UCLASS()
class UAoaWarehouseSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 SlotCount = 240;
	static constexpr int32 RowSize = 8;
	static constexpr int32 BaseSlots = 120;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Socket != nullptr || bDirty || bConfigEnabled; }

	UFUNCTION(BlueprintCallable, Category = "Warehouse") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Warehouse") bool LoadExtStore();
	UFUNCTION(BlueprintCallable, Category = "Warehouse") bool SaveExtStore() const;
	UFUNCTION(BlueprintCallable, Category = "Warehouse") void Reload();
	UFUNCTION(BlueprintCallable, Category = "Warehouse") bool IsConnected() const { return Socket != nullptr; }
	UFUNCTION(BlueprintCallable, Category = "Warehouse") bool IsLoaded() const { return bLoaded; }
	UFUNCTION(BlueprintCallable, Category = "Warehouse") int32 GetExtWarehouse(const FString& Account) const;
	UFUNCTION(BlueprintCallable, Category = "Warehouse") int32 GetUnlockedSlots(const FString& Account) const;
	UFUNCTION(BlueprintCallable, Category = "Warehouse") void SetAccount(const FString& InAccount);
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString ResolveAccount(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString GetStatus() const { return Status; }
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString GetCounters() const;
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString GetLastResult() const { return LastResult; }
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString GetSlotsText(int32 Page = 0, AAoaCharacter* Player = nullptr) const;

	UFUNCTION(BlueprintCallable, Category = "Warehouse") TArray<FAoaWarehouseSlotInfo> GetSlots(const FString& Account, int32 Page) const;
	UFUNCTION(BlueprintCallable, Category = "Warehouse") bool GetSlotInfo(int32 Slot, FAoaWarehouseSlotInfo& Out) const;

	/** Deposita uma instancia do inventario no armazem (primeiro espaco livre por footprint) e salva no DataServer. */
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString DepositItem(AAoaCharacter* Player, const FGuid& InstanceId);
	/** Deposita o item de indice N do snapshot do inventario (helper de UI/teste). */
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString DepositInventoryIndex(AAoaCharacter* Player, int32 Index);
	/** Retira o item ancorado no slot informado para o inventario e salva no DataServer. */
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString WithdrawSlot(AAoaCharacter* Player, int32 Slot);
	/** Usa 1 "Vault Expansion Certificate" (mu.7331) do inventario para liberar a pagina 2 (120..239). */
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString ExpandWarehouse(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString GrantExpandItem(AAoaCharacter* Player);
	/** Aplica o ExtWarehouse vindo do GameServer/DataServer (0/1) ao store local da conta (libera a pagina 2). */
	UFUNCTION(BlueprintCallable, Category = "Warehouse") void ApplyServerExtWarehouse(const FString& Account, int32 InExtWarehouse);
	UFUNCTION(BlueprintCallable, Category = "Warehouse") FString GetSummary(AAoaCharacter* Player) const;

private:
	bool EnsureSocket();
	void CloseSocket();
	void PollSocket();
	bool SendPacket(const TArray<uint8>& Data);
	bool SendServerInfo();
	bool SendFetch();
	bool SendSave();
	void HandlePacket(const uint8* P, int32 Size, uint8 Head);
	void ParseItems();
	bool FindFreeAnchor(const FAoaItemDefinition& Def, int32 MaxSlots, int32& OutSlot) const;
	bool CellOccupied(int32 Slot, int32 MaxSlots) const;
	static int32 DefToItemId(FName DefinitionId);
	static FName ItemIdToDef(int32 ItemId);
	FString ResolvedAccount(AAoaCharacter* Player) const;

	FSocket* Socket = nullptr;
	TArray<uint8> Buffer;
	TArray<uint8> RawItems; // 240 x 16
	TMap<FName, int32> ExtWarehouse; // conta -> 0/1 (Vault Expansion)
	int64 Money = 0;
	int32 Password = 0;
	bool bLoaded = false;
	bool bDirty = false;
	bool bRegistered = false;
	bool bWantFetch = false;
	int64 LastPacketTimeMs = 0;

	FString StoreFile;
	FString Status = TEXT("desconectado");
	FString LastResult = TEXT("nenhuma acao executada");
	FString ForcedAccount;
	FString Host = TEXT("127.0.0.1");
	int32 Port = 55960;
	bool bConfigEnabled = true;
	double NextConnectAttempt = 0.0;

	// contadores
	int32 CounterFetched = 0;
	int32 CounterFreeCreated = 0;
	int32 CounterSaved = 0;
	int32 CounterDeposits = 0;
	int32 CounterWithdraws = 0;
	int32 CounterErrors = 0;
	int32 CounterFrames = 0;
};
