#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/AoaItemTypes.h"
#include "AoaMerchantComponent.generated.h"

class UAoaInventoryComponent;
class UAoaWalletComponent;
class UAoaEquipmentComponent;

DECLARE_MULTICAST_DELEGATE(FOnAoaMerchantChanged);

UENUM(BlueprintType)
enum class EAoaTradeOp : uint8
{
	Ok,
	InvalidRequest,
	InvalidQuantity,
	InvalidDefinition,
	InvalidPrice,
	PriceOverflow,
	NotInStock,
	InsufficientStock,
	InsufficientFunds,
	InventoryFull,
	NotFound,
	NotOwned,
	NotSellable,
	EquippedItem,
	DuplicateConflict,
	RevisionConflict
};

USTRUCT(BlueprintType)
struct FAoaMerchantStockEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Merchant")
	FName DefinitionId;

	/** Preco de compra (moeda do projeto); > 0. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Merchant")
	int32 Price = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Merchant")
	int32 Stock = 0; // -1 ilimitado, 0 indisponivel, positivo limitado

	/** Preco que o comerciante paga na venda (venda ao comerciante); <= 0 = nao compra. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Merchant")
	int32 SellPrice = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Merchant")
	FAoaItemEnhancement Enhancement;
};

USTRUCT(BlueprintType)
struct FAoaTradeResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	EAoaTradeOp Op = EAoaTradeOp::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	FString Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	FGuid OpId;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	int64 TotalCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	int32 Quantity = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	FGuid ItemInstanceId;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	int64 WalletBalanceAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Merchant")
	int32 StockAfter = 0;

	static FAoaTradeResult MakeOk() { FAoaTradeResult R; R.bSuccess = true; R.Op = EAoaTradeOp::Ok; return R; }
	static FAoaTradeResult MakeError(EAoaTradeOp InOp, const FString& InDetail) { FAoaTradeResult R; R.bSuccess = false; R.Op = InOp; R.Detail = InDetail; return R; }
};

/**
 * Comerciante de teste (U06): estoque/precos configaveis; compra/venda sao transacoes atomicas de dominio
 * (quantidade, custo/overflow, saldo, posse, capacidade, estoque, opId/revisao validados ANTES do commit;
 * falha restaura wallet+inventario = snapshot identico). Nenhuma dependencia SQL/rede legado.
 * Preco e saldo nunca vem do widget: o widget apenas solicita e apresenta o resultado.
 */
UCLASS(ClassGroup = (Economy), meta = (BlueprintSpawnableComponent))
class UAoaMerchantComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaMerchantComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Merchant")
	FString MerchantName = TEXT("Comerciante de Teste");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Merchant")
	TArray<FAoaMerchantStockEntry> Stock;

	UFUNCTION(BlueprintCallable, Category = "Merchant")
	int32 GetRevision() const { return Revision; }

	const FAoaMerchantStockEntry* FindEntry(FName DefinitionId) const;
	FAoaMerchantStockEntry* FindEntryMutable(FName DefinitionId);

	UFUNCTION(BlueprintCallable, Category = "Merchant")
	int32 GetStock(FName DefinitionId) const;

	UFUNCTION(BlueprintCallable, Category = "Merchant")
	int32 GetBuyPrice(FName DefinitionId) const;

	UFUNCTION(BlueprintCallable, Category = "Merchant")
	int32 GetSellPrice(FName DefinitionId) const;

	/** Compra: valida e debita saldo, baixa estoque e adiciona ao inventario atomicamente. */
	FAoaTradeResult TryBuy(UAoaWalletComponent* Wallet, UAoaInventoryComponent* Inventory, FName DefinitionId, int32 Quantity, const FGuid& OpId = FGuid(), int32 ExpectedRevision = -1);

	/** Venda ao comerciante: valida posse/quantidade/negociavel/espaco e credita saldo atomicamente. */
	FAoaTradeResult TrySell(UAoaWalletComponent* Wallet, UAoaInventoryComponent* Inventory, const UAoaEquipmentComponent* Equipment, const FGuid& InstanceId, int32 Quantity, const FGuid& OpId = FGuid(), int32 ExpectedRevision = -1);

	/** Configuracao de fixture (laboratorio): adiciona/atualiza entrada de estoque. */
	UFUNCTION(BlueprintCallable, Category = "Merchant")
	void ConfigureEntry(FName DefinitionId, int32 Price, int32 StockCount, int32 SellPrice);
	void ConfigureStockItem(FName Id, int32 Price, int32 StockCount, int32 SellPrice, const FAoaItemEnhancement& Options);

	FOnAoaMerchantChanged OnMerchantChanged;

protected:
	int32 Revision = 0;

	struct FProcessedTrade
	{
		FAoaTradeResult Result;
		FString Signature;
	};
	TMap<FGuid, FProcessedTrade> ProcessedOps;
	TArray<FGuid> OpOrder;

	bool TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaTradeResult& OutResult);
	void RecordOp(const FGuid& OpId, const FString& Signature, const FAoaTradeResult& Result);
	void Commit();
};
