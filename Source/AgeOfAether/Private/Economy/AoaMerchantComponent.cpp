#include "Economy/AoaMerchantComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"

UAoaMerchantComponent::UAoaMerchantComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

const FAoaMerchantStockEntry* UAoaMerchantComponent::FindEntry(FName DefinitionId) const
{
	for (const FAoaMerchantStockEntry& E : Stock)
	{
		if (E.DefinitionId == DefinitionId) { return &E; }
	}
	return nullptr;
}

FAoaMerchantStockEntry* UAoaMerchantComponent::FindEntryMutable(FName DefinitionId)
{
	for (FAoaMerchantStockEntry& E : Stock)
	{
		if (E.DefinitionId == DefinitionId) { return &E; }
	}
	return nullptr;
}

int32 UAoaMerchantComponent::GetStock(FName DefinitionId) const
{
	const FAoaMerchantStockEntry* E = FindEntry(DefinitionId);
	// Preserva o contrato do catalogo: -1 = ilimitado, 0 = indisponivel, >0 = limitado.
	return E ? E->Stock : 0;
}

int32 UAoaMerchantComponent::GetBuyPrice(FName DefinitionId) const
{
	const FAoaMerchantStockEntry* E = FindEntry(DefinitionId);
	return E ? E->Price : 0;
}

int32 UAoaMerchantComponent::GetSellPrice(FName DefinitionId) const
{
	const FAoaMerchantStockEntry* E = FindEntry(DefinitionId);
	return E ? E->SellPrice : 0;
}

void UAoaMerchantComponent::ConfigureEntry(FName DefinitionId, int32 Price, int32 StockCount, int32 SellPrice)
{
	ConfigureStockItem(DefinitionId, Price, StockCount, SellPrice, FAoaItemEnhancement());
}

void UAoaMerchantComponent::ConfigureStockItem(FName DefinitionId, int32 Price, int32 StockCount, int32 SellPrice, const FAoaItemEnhancement& Options)
{
	if (FAoaMerchantStockEntry* E = FindEntryMutable(DefinitionId))
	{
		E->Price = Price; E->Stock = StockCount; E->SellPrice = SellPrice; E->Enhancement = Options;
	}
	else
	{
		FAoaMerchantStockEntry NewEntry;
		NewEntry.DefinitionId = DefinitionId; NewEntry.Price = Price; NewEntry.Stock = StockCount; NewEntry.SellPrice = SellPrice; NewEntry.Enhancement = Options;
		Stock.Add(NewEntry);
	}
}

bool UAoaMerchantComponent::TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaTradeResult& OutResult)
{
	if (!OpId.IsValid()) { return false; }
	if (const FProcessedTrade* Found = ProcessedOps.Find(OpId))
	{
		if (Found->Signature == Signature)
		{
			OutResult = Found->Result;
			OutResult.Detail += TEXT(" (replay idempotente)");
			return true;
		}
		OutResult = FAoaTradeResult::MakeError(EAoaTradeOp::DuplicateConflict, TEXT("OpId reutilizado com pedido diferente"));
		return true;
	}
	return false;
}

void UAoaMerchantComponent::RecordOp(const FGuid& OpId, const FString& Signature, const FAoaTradeResult& Result)
{
	if (!OpId.IsValid()) { return; }
	FProcessedTrade Entry; Entry.Result = Result; Entry.Signature = Signature;
	ProcessedOps.Add(OpId, Entry);
	OpOrder.Add(OpId);
	while (OpOrder.Num() > 64)
	{
		ProcessedOps.Remove(OpOrder[0]);
		OpOrder.RemoveAt(0);
	}
}

void UAoaMerchantComponent::Commit()
{
	++Revision;
	OnMerchantChanged.Broadcast();
}

FAoaTradeResult UAoaMerchantComponent::TryBuy(UAoaWalletComponent* Wallet, UAoaInventoryComponent* Inventory, FName DefinitionId, int32 Quantity, const FGuid& OpId, int32 ExpectedRevision)
{
	const FString Sig = FString::Printf(TEXT("Buy|%s|%d"), *DefinitionId.ToString(), Quantity);
	FAoaTradeResult Replay;
	if (TryReplayOp(OpId, Sig, Replay)) { return Replay; }

	if (!Wallet || !Inventory) { return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidRequest, TEXT("carteira ou inventario ausente")); }
	if (ExpectedRevision >= 0 && ExpectedRevision != Revision)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::RevisionConflict, FString::Printf(TEXT("revisao esperada %d != atual %d"), ExpectedRevision, Revision));
	}
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId);
	if (!Def) { return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidDefinition, TEXT("definicao inexistente")); }
	if (Quantity < 1) { return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidQuantity, TEXT("quantidade < 1")); }
	if (!Def->IsStackable() && Quantity != 1)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidQuantity, TEXT("item nao empilhavel exige quantidade 1"));
	}
	if (Quantity > 1000)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidQuantity, TEXT("quantidade acima do limite de seguranca"));
	}
	const FAoaMerchantStockEntry* Entry = FindEntry(DefinitionId);
	if (!Entry) { return FAoaTradeResult::MakeError(EAoaTradeOp::NotInStock, TEXT("item fora do catalogo do comerciante")); }
	if (Entry->Price <= 0)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidPrice, TEXT("preco de compra invalido (<= 0)"));
	}
	if (Entry->Stock != -1 && Entry->Stock < Quantity)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::InsufficientStock, FString::Printf(TEXT("estoque %d < quantidade %d"), Entry->Stock, Quantity));
	}
	// custo total em int64 com checagem explicita de overflow
	const FAoaItemEnhancement Options = Entry->Enhancement;
	const int64 UnitPrice = Entry->Price;
	if (UnitPrice > 0 && Quantity > 0 && UnitPrice > TNumericLimits<int64>::Max() / Quantity)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::PriceOverflow, TEXT("custo total excede int64"));
	}
	const int64 Total = UnitPrice * Quantity;
	if (!Wallet->CanAfford(Total))
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::InsufficientFunds, FString::Printf(TEXT("saldo %lld < custo %lld"), Wallet->GetBalance(), Total));
	}
	FString Why;
	if (!Inventory->CanAddQuantity(DefinitionId, Quantity, Why))
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::InventoryFull, FString::Printf(TEXT("inventario sem espaco: %s"), *Why));
	}

	// commit atomico com backup
	const FAoaWalletBackup WalletBackup = Wallet->BackupState();
	const FAoaInventoryStateBackup InvBackup = Inventory->BackupState();
	const TArray<FAoaMerchantStockEntry> StockBackup = Stock;

	bool bOk = true;
	FString FailDetail;
	EAoaTradeOp FailOp = EAoaTradeOp::InvalidRequest;
	if (!Wallet->TryDebit(Total)) { bOk = false; FailOp = EAoaTradeOp::InsufficientFunds; FailDetail = TEXT("debito recusado"); }
	TArray<FGuid> AddedIds;
	FAoaMerchantStockEntry* MutableEntry = bOk ? FindEntryMutable(DefinitionId) : nullptr;
	if (bOk && MutableEntry)
	{
		if (MutableEntry->Stock != -1) { MutableEntry->Stock -= Quantity; }
	}
	else if (bOk)
	{
		bOk = false; FailOp = EAoaTradeOp::NotInStock; FailDetail = TEXT("entrada de estoque desapareceu");
	}
	if (bOk)
	{
		FAoaInvResult AddRes;
		if (Options.HasInstanceOptions())
		{
			const FGuid Id = FGuid::NewGuid();
			AddRes = Inventory->TryAddWithIdEx(DefinitionId, Quantity, Id, -1, -1, Options);
			if (AddRes.bSuccess) { AddedIds.Add(Id); }
		}
		else { AddRes = Inventory->TryAddQuantity(DefinitionId, Quantity, AddedIds); }
		if (!AddRes.bSuccess) { bOk = false; FailOp = EAoaTradeOp::InventoryFull; FailDetail = AddRes.Detail; }
	}
	if (!bOk)
	{
		Wallet->RestoreState(WalletBackup);
		Inventory->RestoreState(InvBackup);
		Stock = StockBackup;
		return FAoaTradeResult::MakeError(FailOp, FailDetail);
	}

	Commit();
	FAoaTradeResult Result = FAoaTradeResult::MakeOk();
	Result.OpId = OpId;
	Result.TotalCost = Total;
	Result.Quantity = Quantity;
	Result.DefinitionId = DefinitionId;
	Result.WalletBalanceAfter = Wallet->GetBalance();
	Result.StockAfter = GetStock(DefinitionId);
	Result.ItemInstanceId = AddedIds.Num() > 0 ? AddedIds[0] : FGuid();
	RecordOp(OpId, Sig, Result);
	return Result;
}

FAoaTradeResult UAoaMerchantComponent::TrySell(UAoaWalletComponent* Wallet, UAoaInventoryComponent* Inventory, const UAoaEquipmentComponent* Equipment, const FGuid& InstanceId, int32 Quantity, const FGuid& OpId, int32 ExpectedRevision)
{
	const FString Sig = FString::Printf(TEXT("Sell|%s|%d"), *InstanceId.ToString(), Quantity);
	FAoaTradeResult Replay;
	if (TryReplayOp(OpId, Sig, Replay)) { return Replay; }

	if (!Wallet || !Inventory) { return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidRequest, TEXT("carteira ou inventario ausente")); }
	if (ExpectedRevision >= 0 && ExpectedRevision != Revision)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::RevisionConflict, FString::Printf(TEXT("revisao esperada %d != atual %d"), ExpectedRevision, Revision));
	}
	if (Quantity < 1) { return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidQuantity, TEXT("quantidade < 1")); }

	const FAoaItemInstance* Found = Inventory->FindById(InstanceId);
	if (!Found)
	{
		// item nao esta no inventario: pode estar equipado (resultado explicito) ou nao possuido
		if (Equipment)
		{
			for (const EAoaEquipmentSlot Slot : { EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield })
			{
				FAoaEquippedEntry E;
				if (Equipment->GetEquipped(Slot, E) && E.InstanceId == InstanceId)
				{
					return FAoaTradeResult::MakeError(EAoaTradeOp::EquippedItem, TEXT("item equipado nao pode ser vendido diretamente; desequipe antes"));
				}
			}
		}
		return FAoaTradeResult::MakeError(EAoaTradeOp::NotOwned, TEXT("item nao pertence ao inventario do jogador"));
	}
	const FAoaItemInstance Item = *Found;
	if (Quantity > Item.Quantity)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidQuantity, FString::Printf(TEXT("quantidade %d > possuida %d"), Quantity, Item.Quantity));
	}
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Item.DefinitionId);
	if (!Def) { return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidDefinition, TEXT("definicao inexistente")); }
	if (!Def->bSellable)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::NotSellable, FString::Printf(TEXT("%s nao e negociavel"), *Def->DisplayName.ToString()));
	}
	const FAoaMerchantStockEntry* Entry = FindEntry(Item.DefinitionId);
	if (!Entry || Entry->SellPrice <= 0)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::NotInStock, TEXT("comerciante nao compra este item (preco de venda ausente)"));
	}
	const int64 UnitPrice = Entry->SellPrice;
	if (Quantity > 0 && UnitPrice > TNumericLimits<int64>::Max() / Quantity)
	{
		return FAoaTradeResult::MakeError(EAoaTradeOp::PriceOverflow, TEXT("valor total excede int64"));
	}
	const int64 Total = UnitPrice * Quantity;

	const FAoaWalletBackup WalletBackup = Wallet->BackupState();
	const FAoaInventoryStateBackup InvBackup = Inventory->BackupState();
	const TArray<FAoaMerchantStockEntry> StockBackup = Stock;

	const FAoaInvResult RemRes = Inventory->TryRemove(InstanceId, Quantity);
	if (!RemRes.bSuccess)
	{
		Inventory->RestoreState(InvBackup);
		return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidRequest, RemRes.Detail);
	}
	const bool bCredited = Wallet->TryCredit(Total);
	FAoaMerchantStockEntry* MutableEntry = FindEntryMutable(Item.DefinitionId);
	if (!bCredited || !MutableEntry)
	{
		Wallet->RestoreState(WalletBackup);
		Inventory->RestoreState(InvBackup);
		Stock = StockBackup;
		return FAoaTradeResult::MakeError(EAoaTradeOp::InvalidPrice, TEXT("credito recusado (overflow/invalido)"));
	}
	if (MutableEntry->Stock >= 0) { MutableEntry->Stock = FMath::Min(MAX_int32 - Quantity, MutableEntry->Stock) + Quantity; }

	Commit();
	FAoaTradeResult Result = FAoaTradeResult::MakeOk();
	Result.OpId = OpId;
	Result.TotalCost = Total;
	Result.Quantity = Quantity;
	Result.DefinitionId = Item.DefinitionId;
	Result.ItemInstanceId = InstanceId;
	Result.WalletBalanceAfter = Wallet->GetBalance();
	Result.StockAfter = GetStock(Item.DefinitionId);
	RecordOp(OpId, Sig, Result);
	return Result;
}
