#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Items/AoaItemTypes.h"
#include "AoaTradeComponent.generated.h"

class UAoaInventoryComponent;
class UAoaWalletComponent;
class AAoaCharacter;

/** U10 - Trade seguro local (TASK-INTERFACE-13_TRADE):
 *  - oferta bilateral (itens do inventario + ouro) com parceiro local sintetico (conta propria em memoria);
 *  - confirmacao bilateral: qualquer alteracao de oferta reseta as duas confirmacoes;
 *  - commit atomico: valida tudo antes/durante, backup de inventario/carteira/parceiro, rollback em falha;
 *  - invariantes: conservacao total de ouro e de cada definicao de item entre jogador + parceiro;
 *  - idempotencia por OpId (replay retorna o mesmo resultado sem mutar nada); sem SQL/rede legado. */

UENUM(BlueprintType)
enum class EAoaSecureTradeState : uint8
{
	None,
	Open
};

UENUM(BlueprintType)
enum class EAoaSecureTradeCode : uint8
{
	Ok,
	NoSession,
	SessionActive,
	InvalidPartner,
	InvalidOffer,
	InvalidItem,
	InvalidQuantity,
	NotOwned,
	DuplicateOffer,
	NotFound,
	InsufficientGold,
	PartnerInsufficientGold,
	PartnerItemUnavailable,
	PlayerDead,
	NotConfirmed,
	InventoryFull,
	InventoryChanged,
	GoldChanged,
	Overflow,
	InvalidOp
};

USTRUCT(BlueprintType)
struct FAoaSecureTradeOfferItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FGuid InstanceId;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int32 Quantity = 1;
};

USTRUCT(BlueprintType)
struct FAoaSecurePartnerItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int32 Quantity = 1;
};

USTRUCT(BlueprintType)
struct FAoaSecureTradeResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	EAoaSecureTradeCode Code = EAoaSecureTradeCode::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FString Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FGuid OpId;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	bool bCommitted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int64 MyGoldAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int64 PartnerGoldAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int32 MyItemsAfter = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int32 PartnerItemsAfter = 0;

	static FAoaSecureTradeResult MakeOk(const FString& InDetail) { FAoaSecureTradeResult R; R.bSuccess = true; R.Code = EAoaSecureTradeCode::Ok; R.Detail = InDetail; return R; }
	static FAoaSecureTradeResult MakeError(EAoaSecureTradeCode InCode, const FString& InDetail) { FAoaSecureTradeResult R; R.bSuccess = false; R.Code = InCode; R.Detail = InDetail; return R; }
};

USTRUCT(BlueprintType)
struct FAoaSecureTradeHistoryEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FGuid OpId;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FString PartnerName;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FString Summary;
};

USTRUCT(BlueprintType)
struct FAoaSecureTradeView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	EAoaSecureTradeState State = EAoaSecureTradeState::None;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FString PartnerName;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	TArray<FAoaSecureTradeOfferItem> MyItems;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int64 MyGold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int64 MyWalletBalance = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	TArray<FAoaSecurePartnerItem> PartnerItems;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int64 PartnerGold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int64 PartnerHoldingsGold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	TArray<FAoaSecurePartnerItem> PartnerHoldings;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	bool bMyConfirmed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	bool bPartnerConfirmed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	EAoaSecureTradeCode LastCode = EAoaSecureTradeCode::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	FString LastDetail;

	UPROPERTY(BlueprintReadOnly, Category = "Trade")
	int32 HistoryCount = 0;
};

DECLARE_MULTICAST_DELEGATE(FOnAoaTradeChanged);

UCLASS(ClassGroup = (Trade), meta = (BlueprintSpawnableComponent))
class UAoaTradeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaTradeComponent();

	// ---------------------------------------------------------------- Sessao / ofertas
	FAoaSecureTradeResult OpenTrade(const FString& InPartnerName, int64 InPartnerGold, const TArray<FAoaSecurePartnerItem>& InPartnerItems);
	FAoaSecureTradeResult AddMyItem(const FGuid& InstanceId, int32 Quantity);
	FAoaSecureTradeResult RemoveMyItem(const FGuid& InstanceId);
	FAoaSecureTradeResult SetMyGold(int64 Amount);
	FAoaSecureTradeResult ClearMyOffer();
	FAoaSecureTradeResult SetPartnerOffer(int64 Gold, const TArray<FAoaSecurePartnerItem>& Items);
	FAoaSecureTradeResult ConfirmMyOffer(const FGuid& OpId = FGuid());
	FAoaSecureTradeResult ConfirmPartnerOffer(const FGuid& OpId = FGuid());
	FAoaSecureTradeResult CancelTrade();

	// ---------------------------------------------------------------- Consultas
	bool IsOpen() const { return bSessionOpen; }
	EAoaSecureTradeState GetState() const { return bSessionOpen ? EAoaSecureTradeState::Open : EAoaSecureTradeState::None; }
	FAoaSecureTradeView GetView() const;
	const FAoaSecureTradeResult& GetLastResult() const { return LastResult; }
	const TArray<FAoaSecureTradeHistoryEntry>& GetHistory() const { return History; }
	/** U12 ciclo 2: restaura historico persistido (fecha sessao aberta; sem transferencias). */
	void RestoreHistory(const TArray<FAoaSecureTradeHistoryEntry>& InHistory);

	// ---------------------------------------------------------------- Metadados (exibicao/testes)
	static const TCHAR* CodeName(EAoaSecureTradeCode Code);
	static FString ItemDisplayName(FName DefinitionId);

	FOnAoaTradeChanged OnTradeChanged;

protected:
	bool bSessionOpen = false;
	FString PartnerName;
	int64 PartnerGoldBalance = 0;
	TArray<FAoaSecurePartnerItem> PartnerHoldings;

	TArray<FAoaSecureTradeOfferItem> MyOfferItems;
	int64 MyOfferGold = 0;
	TArray<FAoaSecurePartnerItem> PartnerOfferItems;
	int64 PartnerOfferGold = 0;
	bool bMyConfirmed = false;
	bool bPartnerConfirmed = false;

	FAoaSecureTradeResult LastResult;
	TArray<FAoaSecureTradeHistoryEntry> History;
	TMap<FGuid, FAoaSecureTradeResult> ProcessedOps;
	TArray<FGuid> OpOrder;

	AAoaCharacter* GetOwnerCharacter() const;
	UAoaInventoryComponent* GetInventory() const;
	UAoaWalletComponent* GetWallet() const;
	bool IsPlayerDead() const;
	void ResetConfirmations() { bMyConfirmed = false; bPartnerConfirmed = false; }
	void ClearSession();
	FAoaSecureTradeResult Fail(EAoaSecureTradeCode Code, const FString& Detail);
	FAoaSecureTradeResult CommitLocked(const FGuid& InOpId);

	bool ValidatePartnerItemList(const TArray<FAoaSecurePartnerItem>& Items, bool bCheckHoldings, FString& OutWhy) const;
	int32 GetPartnerHoldingQty(FName DefinitionId) const;
	bool ConsumePartnerHolding(FName DefinitionId, int32 Quantity, FString& OutWhy);
	void AddPartnerHolding(FName DefinitionId, int32 Quantity);
	int32 GetPartnerOfferQty(FName DefinitionId) const;
	void RecordOp(const FGuid& OpId, const FAoaSecureTradeResult& Result);
	void BroadcastChanged();
};
