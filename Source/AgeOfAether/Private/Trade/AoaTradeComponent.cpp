#include "Trade/AoaTradeComponent.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"

UAoaTradeComponent::UAoaTradeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

AAoaCharacter* UAoaTradeComponent::GetOwnerCharacter() const
{
	return Cast<AAoaCharacter>(GetOwner());
}

UAoaInventoryComponent* UAoaTradeComponent::GetInventory() const
{
	const AAoaCharacter* C = GetOwnerCharacter();
	return C ? C->GetInventory() : nullptr;
}

UAoaWalletComponent* UAoaTradeComponent::GetWallet() const
{
	const AAoaCharacter* C = GetOwnerCharacter();
	return C ? C->GetWallet() : nullptr;
}

bool UAoaTradeComponent::IsPlayerDead() const
{
	const AAoaCharacter* C = GetOwnerCharacter();
	if (!C) { return true; }
	if (C->IsPlayerDead()) { return true; }
	return C->GetAttributes() && !C->GetAttributes()->IsAlive();
}

const TCHAR* UAoaTradeComponent::CodeName(EAoaSecureTradeCode Code)
{
	switch (Code)
	{
	case EAoaSecureTradeCode::Ok: return TEXT("OK");
	case EAoaSecureTradeCode::NoSession: return TEXT("Sem troca aberta");
	case EAoaSecureTradeCode::SessionActive: return TEXT("Troca ja aberta");
	case EAoaSecureTradeCode::InvalidPartner: return TEXT("Parceiro invalido");
	case EAoaSecureTradeCode::InvalidOffer: return TEXT("Oferta invalida");
	case EAoaSecureTradeCode::InvalidItem: return TEXT("Item invalido");
	case EAoaSecureTradeCode::InvalidQuantity: return TEXT("Quantidade invalida");
	case EAoaSecureTradeCode::NotOwned: return TEXT("Item nao pertence ao jogador");
	case EAoaSecureTradeCode::DuplicateOffer: return TEXT("Item ja ofertado");
	case EAoaSecureTradeCode::NotFound: return TEXT("Oferta nao encontrada");
	case EAoaSecureTradeCode::InsufficientGold: return TEXT("Ouro insuficiente");
	case EAoaSecureTradeCode::PartnerInsufficientGold: return TEXT("Ouro do parceiro insuficiente");
	case EAoaSecureTradeCode::PartnerItemUnavailable: return TEXT("Parceiro sem itens suficientes");
	case EAoaSecureTradeCode::PlayerDead: return TEXT("Jogador morto");
	case EAoaSecureTradeCode::NotConfirmed: return TEXT("Confirmacao bilateral pendente");
	case EAoaSecureTradeCode::InventoryFull: return TEXT("Inventario cheio");
	case EAoaSecureTradeCode::InventoryChanged: return TEXT("Inventario mudou durante a troca");
	case EAoaSecureTradeCode::GoldChanged: return TEXT("Saldo mudou durante a troca");
	case EAoaSecureTradeCode::Overflow: return TEXT("Saldo maximo excedido");
	default: return TEXT("Operacao invalida");
	}
}

FString UAoaTradeComponent::ItemDisplayName(FName DefinitionId)
{
	if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId)) { return Def->DisplayName.ToString(); }
	return DefinitionId.ToString();
}

void UAoaTradeComponent::BroadcastChanged()
{
	OnTradeChanged.Broadcast();
}

FAoaSecureTradeResult UAoaTradeComponent::Fail(EAoaSecureTradeCode Code, const FString& Detail)
{
	LastResult = FAoaSecureTradeResult::MakeError(Code, Detail);
	LastResult.Detail = FString::Printf(TEXT("%s: %s"), CodeName(Code), *Detail);
	return LastResult;
}

void UAoaTradeComponent::ClearSession()
{
	bSessionOpen = false;
	PartnerName.Empty();
	MyOfferItems.Empty();
	MyOfferGold = 0;
	PartnerOfferItems.Empty();
	PartnerOfferGold = 0;
	ResetConfirmations();
}

void UAoaTradeComponent::RecordOp(const FGuid& OpId, const FAoaSecureTradeResult& Result)
{
	ProcessedOps.Add(OpId, Result);
	OpOrder.Add(OpId);
	while (OpOrder.Num() > 50) { ProcessedOps.Remove(OpOrder[0]); OpOrder.RemoveAt(0, 1, EAllowShrinking::No); }
}

int32 UAoaTradeComponent::GetPartnerHoldingQty(FName DefinitionId) const
{
	int32 Total = 0;
	for (const FAoaSecurePartnerItem& P : PartnerHoldings) { if (P.DefinitionId == DefinitionId) { Total += P.Quantity; } }
	return Total;
}

int32 UAoaTradeComponent::GetPartnerOfferQty(FName DefinitionId) const
{
	int32 Total = 0;
	for (const FAoaSecurePartnerItem& P : PartnerOfferItems) { if (P.DefinitionId == DefinitionId) { Total += P.Quantity; } }
	return Total;
}

bool UAoaTradeComponent::ConsumePartnerHolding(FName DefinitionId, int32 Quantity, FString& OutWhy)
{
	if (Quantity <= 0 || GetPartnerHoldingQty(DefinitionId) < Quantity)
	{
		OutWhy = FString::Printf(TEXT("parceiro sem itens suficientes (%s)"), *DefinitionId.ToString());
		return false;
	}
	int32 Remaining = Quantity;
	for (int32 i = 0; i < PartnerHoldings.Num() && Remaining > 0; )
	{
		FAoaSecurePartnerItem& P = PartnerHoldings[i];
		if (P.DefinitionId != DefinitionId) { ++i; continue; }
		const int32 Take = FMath::Min(Remaining, P.Quantity);
		P.Quantity -= Take;
		Remaining -= Take;
		if (P.Quantity <= 0) { PartnerHoldings.RemoveAt(i, 1); } else { ++i; }
	}
	return Remaining == 0;
}

void UAoaTradeComponent::AddPartnerHolding(FName DefinitionId, int32 Quantity)
{
	if (Quantity <= 0) { return; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId);
	const int32 MaxStack = (Def && Def->MaxStack > 0) ? Def->MaxStack : 1;
	int32 Remaining = Quantity;
	while (Remaining > 0)
	{
		// Preenche pilhas existentes da mesma definicao antes de criar novas.
		bool bMerged = false;
		for (FAoaSecurePartnerItem& P : PartnerHoldings)
		{
			if (P.DefinitionId == DefinitionId && P.Quantity < MaxStack)
			{
				const int32 Add = FMath::Min(Remaining, MaxStack - P.Quantity);
				P.Quantity += Add;
				Remaining -= Add;
				bMerged = true;
				if (Remaining <= 0) { break; }
			}
		}
		if (!bMerged)
		{
			FAoaSecurePartnerItem NewItem;
			NewItem.DefinitionId = DefinitionId;
			NewItem.Quantity = FMath::Min(Remaining, MaxStack);
			PartnerHoldings.Add(NewItem);
			Remaining -= NewItem.Quantity;
		}
	}
}

bool UAoaTradeComponent::ValidatePartnerItemList(const TArray<FAoaSecurePartnerItem>& Items, bool bCheckHoldings, FString& OutWhy) const
{
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FAoaSecurePartnerItem& P = Items[i];
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(P.DefinitionId);
		if (!Def) { OutWhy = FString::Printf(TEXT("item invalido (%s)"), *P.DefinitionId.ToString()); return false; }
		if (P.Quantity <= 0) { OutWhy = FString::Printf(TEXT("quantidade invalida (%s)"), *P.DefinitionId.ToString()); return false; }
		if (Def->MaxStack <= 1 && P.Quantity != 1) { OutWhy = FString::Printf(TEXT("%s nao e empilhavel (quantidade deve ser 1)"), *P.DefinitionId.ToString()); return false; }
		if (Def->MaxStack > 1 && P.Quantity > Def->MaxStack) { OutWhy = FString::Printf(TEXT("%s excede a pilha maxima (%d)"), *P.DefinitionId.ToString(), Def->MaxStack); return false; }
		for (int32 j = 0; j < i; ++j) { if (Items[j].DefinitionId == P.DefinitionId) { OutWhy = FString::Printf(TEXT("definicao duplicada na oferta (%s)"), *P.DefinitionId.ToString()); return false; } }
		if (bCheckHoldings && GetPartnerHoldingQty(P.DefinitionId) < P.Quantity)
		{
			OutWhy = FString::Printf(TEXT("parceiro sem itens suficientes (%s)"), *P.DefinitionId.ToString());
			return false;
		}
	}
	return true;
}

FAoaSecureTradeResult UAoaTradeComponent::OpenTrade(const FString& InPartnerName, int64 InPartnerGold, const TArray<FAoaSecurePartnerItem>& InPartnerItems)
{
	if (bSessionOpen) { return Fail(EAoaSecureTradeCode::SessionActive, TEXT("Finalize ou cancele a troca atual")); }
	if (IsPlayerDead()) { return Fail(EAoaSecureTradeCode::PlayerDead, TEXT("Jogador morto nao pode negociar")); }
	FString CleanName = InPartnerName.TrimStartAndEnd();
	if (CleanName.IsEmpty() || CleanName.Len() > 32) { return Fail(EAoaSecureTradeCode::InvalidPartner, TEXT("Nome do parceiro vazio ou muito longo")); }
	for (TCHAR C : CleanName) { if (C < 32) { return Fail(EAoaSecureTradeCode::InvalidPartner, TEXT("Nome do parceiro contem caractere invalido")); } }
	if (InPartnerGold < 0 || InPartnerGold > 1000000000LL) { return Fail(EAoaSecureTradeCode::InvalidOffer, TEXT("Ouro do parceiro invalido")); }
	FString Why;
	if (!ValidatePartnerItemList(InPartnerItems, false, Why)) { return Fail(EAoaSecureTradeCode::InvalidOffer, Why); }
	if (!GetInventory() || !GetWallet()) { return Fail(EAoaSecureTradeCode::InvalidOffer, TEXT("Dominio de inventario/carteira ausente")); }

	ClearSession();
	bSessionOpen = true;
	PartnerName = CleanName;
	PartnerGoldBalance = InPartnerGold;
	PartnerHoldings = InPartnerItems;
	LastResult = FAoaSecureTradeResult::MakeOk(FString::Printf(TEXT("Troca aberta com %s"), *PartnerName));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::AddMyItem(const FGuid& InstanceId, int32 Quantity)
{
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	if (IsPlayerDead()) { return Fail(EAoaSecureTradeCode::PlayerDead, TEXT("Jogador morto")); }
	if (Quantity <= 0) { return Fail(EAoaSecureTradeCode::InvalidQuantity, TEXT("Quantidade deve ser positiva")); }
	UAoaInventoryComponent* Inventory = GetInventory();
	if (!Inventory) { return Fail(EAoaSecureTradeCode::InvalidOffer, TEXT("Inventario ausente")); }
	const FAoaItemInstance* Inst = Inventory->FindById(InstanceId);
	if (!Inst) { return Fail(EAoaSecureTradeCode::NotOwned, TEXT("Item nao encontrado no inventario")); }
	if (Quantity > Inst->Quantity) { return Fail(EAoaSecureTradeCode::InvalidQuantity, FString::Printf(TEXT("Quantidade %d maior que a pilha (%d)"), Quantity, Inst->Quantity)); }
	for (const FAoaSecureTradeOfferItem& O : MyOfferItems)
	{
		if (O.InstanceId == InstanceId) { return Fail(EAoaSecureTradeCode::DuplicateOffer, TEXT("Este item ja esta na sua oferta")); }
	}
	FAoaSecureTradeOfferItem O;
	O.InstanceId = InstanceId;
	O.DefinitionId = Inst->DefinitionId;
	O.Quantity = Quantity;
	MyOfferItems.Add(O);
	ResetConfirmations();
	LastResult = FAoaSecureTradeResult::MakeOk(FString::Printf(TEXT("Oferta: %s x%d"), *ItemDisplayName(O.DefinitionId), Quantity));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::RemoveMyItem(const FGuid& InstanceId)
{
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	const int32 Idx = MyOfferItems.IndexOfByPredicate([&InstanceId](const FAoaSecureTradeOfferItem& O) { return O.InstanceId == InstanceId; });
	if (Idx == INDEX_NONE) { return Fail(EAoaSecureTradeCode::NotFound, TEXT("Item nao esta na sua oferta")); }
	MyOfferItems.RemoveAt(Idx);
	ResetConfirmations();
	LastResult = FAoaSecureTradeResult::MakeOk(TEXT("Item removido da oferta"));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::SetMyGold(int64 Amount)
{
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	if (Amount < 0) { return Fail(EAoaSecureTradeCode::InvalidQuantity, TEXT("Ouro ofertado nao pode ser negativo")); }
	UAoaWalletComponent* Wallet = GetWallet();
	const int64 Balance = Wallet ? Wallet->GetBalance() : 0;
	if (Amount > Balance) { return Fail(EAoaSecureTradeCode::InsufficientGold, FString::Printf(TEXT("Saldo insuficiente (%lld < %lld)"), Balance, Amount)); }
	MyOfferGold = Amount;
	ResetConfirmations();
	LastResult = FAoaSecureTradeResult::MakeOk(FString::Printf(TEXT("Oferta: %lld ouro"), Amount));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::ClearMyOffer()
{
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	MyOfferItems.Empty();
	MyOfferGold = 0;
	ResetConfirmations();
	LastResult = FAoaSecureTradeResult::MakeOk(TEXT("Sua oferta foi limpa"));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::SetPartnerOffer(int64 Gold, const TArray<FAoaSecurePartnerItem>& Items)
{
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	if (Gold < 0) { return Fail(EAoaSecureTradeCode::InvalidQuantity, TEXT("Ouro do parceiro nao pode ser negativo")); }
	if (Gold > PartnerGoldBalance) { return Fail(EAoaSecureTradeCode::PartnerInsufficientGold, FString::Printf(TEXT("Parceiro possui %lld de ouro"), PartnerGoldBalance)); }
	FString Why;
	if (!ValidatePartnerItemList(Items, false, Why)) { return Fail(EAoaSecureTradeCode::InvalidOffer, Why); }
	for (const FAoaSecurePartnerItem& P : Items)
	{
		if (GetPartnerHoldingQty(P.DefinitionId) < P.Quantity)
		{
			return Fail(EAoaSecureTradeCode::PartnerItemUnavailable, FString::Printf(TEXT("Parceiro possui %d de %s"), GetPartnerHoldingQty(P.DefinitionId), *P.DefinitionId.ToString()));
		}
	}
	PartnerOfferGold = Gold;
	PartnerOfferItems = Items;
	ResetConfirmations();
	LastResult = FAoaSecureTradeResult::MakeOk(TEXT("Oferta do parceiro atualizada"));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::ConfirmMyOffer(const FGuid& OpId)
{
	if (OpId.IsValid()) { if (const FAoaSecureTradeResult* Prev = ProcessedOps.Find(OpId)) { LastResult = *Prev; return LastResult; } }
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	if (IsPlayerDead()) { return Fail(EAoaSecureTradeCode::PlayerDead, TEXT("Jogador morto")); }
	UAoaInventoryComponent* Inventory = GetInventory();
	UAoaWalletComponent* Wallet = GetWallet();
	if (!Inventory || !Wallet) { return Fail(EAoaSecureTradeCode::InvalidOffer, TEXT("Dominio ausente")); }
	if (MyOfferGold > Wallet->GetBalance()) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::InsufficientGold, TEXT("Saldo mudou antes da confirmacao")); }
	for (const FAoaSecureTradeOfferItem& O : MyOfferItems)
	{
		const FAoaItemInstance* Inst = Inventory->FindById(O.InstanceId);
		if (!Inst || Inst->Quantity < O.Quantity || Inst->DefinitionId != O.DefinitionId) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::InventoryChanged, TEXT("Item ofertado mudou antes da confirmacao")); }
	}
	bMyConfirmed = true;
	if (bPartnerConfirmed) { return CommitLocked(OpId); }
	LastResult = FAoaSecureTradeResult::MakeOk(TEXT("Sua oferta confirmada - aguardando o parceiro"));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::ConfirmPartnerOffer(const FGuid& OpId)
{
	if (OpId.IsValid()) { if (const FAoaSecureTradeResult* Prev = ProcessedOps.Find(OpId)) { LastResult = *Prev; return LastResult; } }
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	bPartnerConfirmed = true;
	if (bMyConfirmed) { return CommitLocked(OpId); }
	LastResult = FAoaSecureTradeResult::MakeOk(TEXT("Parceiro confirmou - aguardando sua confirmacao"));
	BroadcastChanged();
	return LastResult;
}

FAoaSecureTradeResult UAoaTradeComponent::CommitLocked(const FGuid& InOpId)
{
	if (InOpId.IsValid()) { if (const FAoaSecureTradeResult* Prev = ProcessedOps.Find(InOpId)) { LastResult = *Prev; return LastResult; } }
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	if (!bMyConfirmed || !bPartnerConfirmed) { return Fail(EAoaSecureTradeCode::NotConfirmed, TEXT("Os dois lados precisam confirmar")); }
	AAoaCharacter* Player = GetOwnerCharacter();
	UAoaInventoryComponent* Inventory = GetInventory();
	UAoaWalletComponent* Wallet = GetWallet();
	if (!Player || !Inventory || !Wallet) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::InvalidOffer, TEXT("Dominio de troca ausente")); }
	if (IsPlayerDead()) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::PlayerDead, TEXT("Jogador morto durante a troca")); }

	const int64 MyBalance = Wallet->GetBalance();
	if (MyOfferGold < 0 || PartnerOfferGold < 0) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::InvalidOffer, TEXT("Oferta de ouro invalida")); }
	if (MyOfferGold > MyBalance) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::InsufficientGold, FString::Printf(TEXT("Saldo insuficiente (%lld < %lld)"), MyBalance, MyOfferGold)); }
	if (PartnerOfferGold > PartnerGoldBalance) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::PartnerInsufficientGold, TEXT("Parceiro nao possui o ouro ofertado")); }
	const int64 MyAfterDebit = MyBalance - MyOfferGold;
	if (PartnerOfferGold > MAX_int64 - MyAfterDebit) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::Overflow, TEXT("Saldo do jogador excederia o maximo")); }
	const int64 PartnerAfterDebit = PartnerGoldBalance - PartnerOfferGold;
	if (MyOfferGold > MAX_int64 - PartnerAfterDebit) { ResetConfirmations(); return Fail(EAoaSecureTradeCode::Overflow, TEXT("Saldo do parceiro excederia o maximo")); }

	FString Why;
	if (!ValidatePartnerItemList(PartnerOfferItems, true, Why))
	{
		ResetConfirmations();
		return Fail(Why.Contains(TEXT("parceiro")) ? EAoaSecureTradeCode::PartnerItemUnavailable : EAoaSecureTradeCode::InvalidOffer, Why);
	}
	TArray<FAoaSecurePartnerItem> MyItemsForPartner;
	for (const FAoaSecureTradeOfferItem& O : MyOfferItems)
	{
		const FAoaItemInstance* Inst = Inventory->FindById(O.InstanceId);
		if (!Inst || Inst->DefinitionId != O.DefinitionId || O.Quantity <= 0 || Inst->Quantity < O.Quantity)
		{
			ResetConfirmations();
			return Fail(EAoaSecureTradeCode::InventoryChanged, FString::Printf(TEXT("Item ofertado indisponivel (%s)"), *ItemDisplayName(O.DefinitionId)));
		}
		FAoaSecurePartnerItem P; P.DefinitionId = O.DefinitionId; P.Quantity = O.Quantity;
		MyItemsForPartner.Add(P);
	}

	// Backup completo para rollback atomico.
	const FAoaInventoryStateBackup InvBackup = Inventory->BackupState();
	const FAoaWalletBackup WalletBackup = Wallet->BackupState();
	const int64 PartnerGoldBackup = PartnerGoldBalance;
	const TArray<FAoaSecurePartnerItem> PartnerHoldingsBackup = PartnerHoldings;

	bool bFailed = false;
	EAoaSecureTradeCode FailCode = EAoaSecureTradeCode::InvalidOffer;
	FString FailDetail;
	for (const FAoaSecureTradeOfferItem& O : MyOfferItems)
	{
		const FAoaInvResult R = Inventory->TryRemove(O.InstanceId, O.Quantity);
		if (!R.bSuccess) { bFailed = true; FailCode = EAoaSecureTradeCode::InventoryChanged; FailDetail = FString::Printf(TEXT("Falha ao remover %s: %s"), *ItemDisplayName(O.DefinitionId), *R.Detail); break; }
	}
	if (!bFailed)
	{
		for (const FAoaSecurePartnerItem& P : PartnerOfferItems)
		{
			TArray<FGuid> NewIds;
			const FAoaInvResult R = Inventory->TryAddQuantity(P.DefinitionId, P.Quantity, NewIds);
			if (!R.bSuccess) { bFailed = true; FailCode = EAoaSecureTradeCode::InventoryFull; FailDetail = FString::Printf(TEXT("Sem espaco para %s: %s"), *ItemDisplayName(P.DefinitionId), *R.Detail); break; }
		}
	}
	if (!bFailed && MyOfferGold > 0 && !Wallet->TryDebit(MyOfferGold))
	{
		bFailed = true; FailCode = EAoaSecureTradeCode::GoldChanged; FailDetail = TEXT("Falha ao debitar seu ouro");
	}
	if (!bFailed && PartnerOfferGold > 0 && !Wallet->TryCredit(PartnerOfferGold))
	{
		bFailed = true; FailCode = EAoaSecureTradeCode::Overflow; FailDetail = TEXT("Falha ao creditar o ouro recebido");
	}
	if (!bFailed)
	{
		for (const FAoaSecurePartnerItem& P : PartnerOfferItems)
		{
			if (!ConsumePartnerHolding(P.DefinitionId, P.Quantity, Why)) { bFailed = true; FailCode = EAoaSecureTradeCode::PartnerItemUnavailable; FailDetail = Why; break; }
		}
	}
	if (!bFailed)
	{
		for (const FAoaSecurePartnerItem& P : MyItemsForPartner) { AddPartnerHolding(P.DefinitionId, P.Quantity); }
		PartnerGoldBalance = PartnerAfterDebit + MyOfferGold;
	}
	if (bFailed)
	{
		// Rollback: jogador + parceiro voltam exatamente ao estado anterior.
		Inventory->RestoreState(InvBackup);
		Wallet->RestoreState(WalletBackup);
		PartnerGoldBalance = PartnerGoldBackup;
		PartnerHoldings = PartnerHoldingsBackup;
		ResetConfirmations();
		return Fail(FailCode, FailDetail);
	}

	const FGuid ResolvedOpId = InOpId.IsValid() ? InOpId : FGuid::NewGuid();
	const FString PartnerDisplay = PartnerName;
	FAoaSecureTradeResult Result = FAoaSecureTradeResult::MakeOk(FString::Printf(TEXT("Troca concluida com %s: %lld ouro e %d item(ns) enviados; %lld ouro e %d item(ns) recebidos"),
		*PartnerDisplay, MyOfferGold, MyOfferItems.Num(), PartnerOfferGold, PartnerOfferItems.Num()));
	Result.OpId = ResolvedOpId;
	Result.bCommitted = true;
	Result.MyGoldAfter = Wallet->GetBalance();
	Result.PartnerGoldAfter = PartnerGoldBalance;
	Result.MyItemsAfter = Inventory->GetInstanceCount();
	Result.PartnerItemsAfter = PartnerHoldings.Num();
	LastResult = Result;

	FAoaSecureTradeHistoryEntry H;
	H.OpId = ResolvedOpId;
	H.PartnerName = PartnerDisplay;
	H.Summary = Result.Detail;
	History.Add(H);
	RecordOp(ResolvedOpId, Result);
	ClearSession();
	BroadcastChanged();
	return Result;
}

FAoaSecureTradeResult UAoaTradeComponent::CancelTrade()
{
	if (!bSessionOpen) { return Fail(EAoaSecureTradeCode::NoSession, TEXT("Nenhuma troca aberta")); }
	ClearSession();
	LastResult = FAoaSecureTradeResult::MakeOk(TEXT("Troca cancelada sem transferencias"));
	BroadcastChanged();
	return LastResult;
}

void UAoaTradeComponent::RestoreHistory(const TArray<FAoaSecureTradeHistoryEntry>& InHistory)
{
	ClearSession();
	History = InHistory;
	while (History.Num() > 50) { History.RemoveAt(0, 1, EAllowShrinking::No); }
	LastResult = FAoaSecureTradeResult::MakeOk(TEXT("Historico de trocas restaurado"));
	BroadcastChanged();
}

FAoaSecureTradeView UAoaTradeComponent::GetView() const
{
	FAoaSecureTradeView V;
	V.State = bSessionOpen ? EAoaSecureTradeState::Open : EAoaSecureTradeState::None;
	V.PartnerName = PartnerName;
	V.MyItems = MyOfferItems;
	V.MyGold = MyOfferGold;
	const UAoaWalletComponent* Wallet = GetWallet();
	V.MyWalletBalance = Wallet ? Wallet->GetBalance() : 0;
	V.PartnerItems = PartnerOfferItems;
	V.PartnerGold = PartnerOfferGold;
	V.PartnerHoldingsGold = PartnerGoldBalance;
	V.PartnerHoldings = PartnerHoldings;
	V.bMyConfirmed = bMyConfirmed;
	V.bPartnerConfirmed = bPartnerConfirmed;
	V.LastCode = LastResult.Code;
	V.LastDetail = LastResult.Detail;
	V.HistoryCount = History.Num();
	return V;
}
