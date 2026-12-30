// Testes Automation U06 — Economia e loja (ECO-01..ECO-09)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Economy/AoaMerchantComponent.h"
#include "UI/AoaMerchantWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Blueprint/UserWidget.h"

namespace
{
	struct FEcoFixture
	{
		UAoaInventoryComponent* Inv = nullptr;
		UAoaEquipmentComponent* Equip = nullptr;
		UAoaWalletComponent* Wallet = nullptr;
		UAoaMerchantComponent* Merchant = nullptr;

		FEcoFixture(int64 StartGold = 300)
		{
			Inv = NewObject<UAoaInventoryComponent>(GetTransientPackage());
			Equip = NewObject<UAoaEquipmentComponent>(GetTransientPackage());
			Wallet = NewObject<UAoaWalletComponent>(GetTransientPackage());
			Merchant = NewObject<UAoaMerchantComponent>(GetTransientPackage());
			Wallet->GrantInitial(StartGold);
			Merchant->ConfigureEntry(TEXT("aoa.espada.aco"), 120, 2, 60);
			Merchant->ConfigureEntry(TEXT("aoa.escudo.aco"), 90, 2, 45);
			Merchant->ConfigureEntry(TEXT("aoa.frasco.resina"), 15, 10, 7);
			Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 8, 20, 4);
			Merchant->ConfigureEntry(TEXT("aoa.reliquia.monstro"), 40, 0, 25);
			Merchant->ConfigureEntry(TEXT("aoa.ferramenta.runica"), 50, 5, 20); // nao negociavel pela def (bSellable=false)
		}

		bool SameInv(const FAoaInventorySnapshot& A, const FAoaInventorySnapshot& B) const
		{
			if (A.Revision != B.Revision || A.Items.Num() != B.Items.Num()) { return false; }
			for (int32 i = 0; i < A.Items.Num(); ++i)
			{
				const FAoaItemInstance& X = A.Items[i]; const FAoaItemInstance& Y = B.Items[i];
				if (X.InstanceId != Y.InstanceId || X.DefinitionId != Y.DefinitionId || X.Quantity != Y.Quantity || X.AnchorX != Y.AnchorX || X.AnchorY != Y.AnchorY) { return false; }
			}
			return true;
		}

		int32 StockOf(FName DefId) const { return Merchant->GetStock(DefId); }
		int32 PriceOf(FName DefId) const { return Merchant->GetBuyPrice(DefId); }
	};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaUnlimitedTrade, "AgeOfAether.Economy.UnlimitedTrade",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaUnlimitedTrade::RunTest(const FString&)
{
	FEcoFixture F(1000);
	const FName Item(TEXT("aoa.escudo.aco"));
	F.Merchant->ConfigureEntry(Item, 90, -1, 45);
	for (int32 N = 0; N < 4; ++N)
	{
		const auto Buy = F.Merchant->TryBuy(F.Wallet, F.Inv, Item, 1);
		if (!TestTrue(TEXT("compra ilimitada com saldo"), Buy.bSuccess)) { return false; }
		TestEqual(TEXT("compra preserva oferta"), Buy.StockAfter, -1);
		const auto Snapshot = F.Inv->QuerySnapshot();
		if (!TestEqual(TEXT("um escudo"), Snapshot.Items.Num(), 1)) { return false; }
		const auto Sale = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, Snapshot.Items[0].InstanceId, 1);
		TestTrue(TEXT("revenda"), Sale.bSuccess);
		TestEqual(TEXT("revenda preserva oferta"), F.StockOf(Item), -1);
	}
	TestEqual(TEXT("Zen debitado e creditado"), F.Wallet->GetBalance(), int64(820));
	return true;
}

// ECO-01: comprar item com saldo e espaco; saldo, estoque, inventario corretos
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco01Buy, "AgeOfAether.Economy.ECO01_BuyValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco01Buy::RunTest(const FString&)
{
	FEcoFixture F(300);
	const int32 MRev = F.Merchant->GetRevision();
	const FAoaTradeResult R = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.escudo.aco"), 1);
	TestTrue(TEXT("compra ok"), R.bSuccess);
	TestEqual(TEXT("custo 90"), (int32)R.TotalCost, 90);
	TestEqual(TEXT("saldo 210"), F.Wallet->GetBalance(), (int64)210);
	TestEqual(TEXT("saldo retornado 210"), R.WalletBalanceAfter, (int64)210);
	TestEqual(TEXT("estoque escudo 1"), F.StockOf(TEXT("aoa.escudo.aco")), 1);
	TestEqual(TEXT("estoque retornado 1"), R.StockAfter, 1);
	TestEqual(TEXT("inventario tem 1 escudo"), F.Inv->CountTotalQuantity(TEXT("aoa.escudo.aco")), 1);
	TestEqual(TEXT("4 celulas ocupadas (2x2)"), F.Inv->GetOccupiedCellCount(), 4);
	TestEqual(TEXT("revisao do comerciante +1"), F.Merchant->GetRevision(), MRev + 1);
	// compra em quantidade (empilhavel)
	const FAoaTradeResult R2 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frasco.resina"), 3);
	TestTrue(TEXT("compra qty 3 ok"), R2.bSuccess);
	TestEqual(TEXT("custo 45"), (int32)R2.TotalCost, 45);
	TestEqual(TEXT("saldo 165"), F.Wallet->GetBalance(), (int64)165);
	TestEqual(TEXT("estoque frasco 7"), F.StockOf(TEXT("aoa.frasco.resina")), 7);
	TestEqual(TEXT("inventario 3 frascos"), F.Inv->CountTotalQuantity(TEXT("aoa.frasco.resina")), 3);
	return true;
}

// ECO-02: vender item possuido; saldo e inventario corretos
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco02Sell, "AgeOfAether.Economy.ECO02_SellValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco02Sell::RunTest(const FString&)
{
	FEcoFixture F(100);
	FGuid Id;
	TestTrue(TEXT("add 5 fragmentos"), F.Inv->TryAdd(TEXT("aoa.frag.ardosia"), 5, 0, 0, Id).bSuccess);
	const int32 StockBefore = F.StockOf(TEXT("aoa.frag.ardosia"));
	const FAoaTradeResult R = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, Id, 2);
	TestTrue(TEXT("venda ok"), R.bSuccess);
	TestEqual(TEXT("valor 8 (4x2)"), (int32)R.TotalCost, 8);
	TestEqual(TEXT("saldo 108"), F.Wallet->GetBalance(), (int64)108);
	TestEqual(TEXT("restam 3 no inventario"), F.Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);
	TestEqual(TEXT("mesmo InstanceId preservado parcial"), F.Inv->FindById(Id) ? F.Inv->FindById(Id)->Quantity : -1, 3);
	TestEqual(TEXT("estoque do comerciante +2"), F.StockOf(TEXT("aoa.frag.ardosia")), StockBefore + 2);
	return true;
}

// ECO-03: saldo/estoque insuficientes; snapshot identico
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco03Insufficient, "AgeOfAether.Economy.ECO03_InsufficientNoMutation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco03Insufficient::RunTest(const FString&)
{
	FEcoFixture F(5);
	const FAoaInventorySnapshot InvB = F.Inv->QuerySnapshot();
	const int32 MRev = F.Merchant->GetRevision();
	const int32 WRev = F.Wallet->GetRevision();
	const FAoaTradeResult R1 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frag.ardosia"), 1);
	TestFalse(TEXT("saldo insuficiente"), R1.bSuccess);
	TestEqual(TEXT("InsufficientFunds"), (int32)R1.Op, (int32)EAoaTradeOp::InsufficientFunds);
	TestTrue(TEXT("snapshot identico apos saldo insuficiente"), F.SameInv(F.Inv->QuerySnapshot(), InvB));
	TestTrue(TEXT("wallet/estoque/revisoes intactos"), F.Wallet->GetBalance() == 5 && F.Wallet->GetRevision() == WRev && F.Merchant->GetRevision() == MRev && F.StockOf(TEXT("aoa.frag.ardosia")) == 20);

	F.Wallet->GrantInitial(500);
	F.Merchant->ConfigureEntry(TEXT("aoa.frasco.resina"), 15, 1, 7);
	const FAoaInventorySnapshot InvB2 = F.Inv->QuerySnapshot();
	const int32 MRev2 = F.Merchant->GetRevision();
	const int32 WRev2 = F.Wallet->GetRevision();
	const FAoaTradeResult R2 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frasco.resina"), 2);
	TestFalse(TEXT("estoque insuficiente"), R2.bSuccess);
	TestEqual(TEXT("InsufficientStock"), (int32)R2.Op, (int32)EAoaTradeOp::InsufficientStock);
	TestTrue(TEXT("snapshot identico apos estoque insuficiente"), F.SameInv(F.Inv->QuerySnapshot(), InvB2));
	TestTrue(TEXT("wallet/estoque/revisoes intactos 2"), F.Wallet->GetBalance() == 500 && F.Wallet->GetRevision() == WRev2 && F.Merchant->GetRevision() == MRev2 && F.StockOf(TEXT("aoa.frasco.resina")) == 1);
	return true;
}

// ECO-04: item nao possuido, quantidade invalida, preco/overflow invalido; rejeicao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco04Invalid, "AgeOfAether.Economy.ECO04_InvalidRequests",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco04Invalid::RunTest(const FString&)
{
	FEcoFixture F(500);
	FGuid FragId;
	F.Inv->TryAdd(TEXT("aoa.frag.ardosia"), 2, 0, 0, FragId);
	const FAoaInventorySnapshot InvB = F.Inv->QuerySnapshot();

	const FAoaTradeResult R1 = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, FGuid::NewGuid(), 1);
	TestFalse(TEXT("nao possuido"), R1.bSuccess);
	TestEqual(TEXT("NotOwned"), (int32)R1.Op, (int32)EAoaTradeOp::NotOwned);

	const FAoaTradeResult R2 = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, FragId, 0);
	TestEqual(TEXT("qty 0 invalida"), (int32)R2.Op, (int32)EAoaTradeOp::InvalidQuantity);
	const FAoaTradeResult R3 = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, FragId, 3);
	TestEqual(TEXT("qty > possuida invalida"), (int32)R3.Op, (int32)EAoaTradeOp::InvalidQuantity);
	const FAoaTradeResult R4 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frag.ardosia"), 0);
	TestEqual(TEXT("compra qty 0 invalida"), (int32)R4.Op, (int32)EAoaTradeOp::InvalidQuantity);
	const FAoaTradeResult R5 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.nao.existe"), 1);
	TestEqual(TEXT("definicao inexistente"), (int32)R5.Op, (int32)EAoaTradeOp::InvalidDefinition);
	const FAoaTradeResult R6 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.placa.ferro"), 1);
	TestEqual(TEXT("fora do catalogo"), (int32)R6.Op, (int32)EAoaTradeOp::NotInStock);

	F.Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 0, 20, 4);
	const FAoaTradeResult R7 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frag.ardosia"), 1);
	TestEqual(TEXT("preco 0 invalido"), (int32)R7.Op, (int32)EAoaTradeOp::InvalidPrice);
	F.Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), -10, 20, 4);
	const FAoaTradeResult R8 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frag.ardosia"), 1);
	TestEqual(TEXT("preco negativo invalido"), (int32)R8.Op, (int32)EAoaTradeOp::InvalidPrice);
	// overflow de credito na carteira (int64) e rejeitado sem mutacao
	const int64 Before = F.Wallet->GetBalance();
	TestFalse(TEXT("credito com overflow rejeitado"), F.Wallet->TryCredit(TNumericLimits<int64>::Max()));
	TestEqual(TEXT("saldo intacto apos overflow"), F.Wallet->GetBalance(), Before);
	TestFalse(TEXT("debito negativo rejeitado"), F.Wallet->TryDebit(-1));

	TestTrue(TEXT("inventario intacto"), F.SameInv(F.Inv->QuerySnapshot(), InvB));
	TestEqual(TEXT("saldo 500 intacto"), F.Wallet->GetBalance(), (int64)500);
	return true;
}

// ECO-05: inventario cheio/fragmentado; nao debitar saldo nem baixar estoque
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco05Full, "AgeOfAether.Economy.ECO05_FullInventoryNoCharge",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco05Full::RunTest(const FString&)
{
	FEcoFixture F(500);
	for (int32 Y = 0; Y < 8; ++Y)
	{
		for (int32 X = 0; X < 8; ++X)
		{
			F.Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, X, Y);
		}
	}
	const FAoaInventorySnapshot InvB = F.Inv->QuerySnapshot();
	const int32 MRev = F.Merchant->GetRevision();
	const FAoaTradeResult R = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frasco.resina"), 1);
	TestFalse(TEXT("inventario cheio rejeita"), R.bSuccess);
	TestEqual(TEXT("InventoryFull"), (int32)R.Op, (int32)EAoaTradeOp::InventoryFull);
	TestEqual(TEXT("saldo nao debitado"), F.Wallet->GetBalance(), (int64)500);
	TestEqual(TEXT("estoque nao baixou"), F.StockOf(TEXT("aoa.frasco.resina")), 10);
	TestTrue(TEXT("snapshot identico"), F.SameInv(F.Inv->QuerySnapshot(), InvB));
	TestEqual(TEXT("revisao do comerciante identica"), F.Merchant->GetRevision(), MRev);

	// fragmentado: sobram 4 celulas isoladas mas nenhum 2x2 livre
	FEcoFixture G(500);
	for (int32 Y = 0; Y < 8; ++Y)
	{
		for (int32 X = 0; X < 8; ++X)
		{
			if (!((X == 1 || X == 5) && (Y == 1 || Y == 5))) { G.Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, X, Y); }
		}
	}
	const FAoaInventorySnapshot InvG = G.Inv->QuerySnapshot();
	const FAoaTradeResult R2 = G.Merchant->TryBuy(G.Wallet, G.Inv, TEXT("aoa.escudo.aco"), 1);
	TestFalse(TEXT("2x2 sem espaco fragmentado"), R2.bSuccess);
	TestEqual(TEXT("InventoryFull (fragmentado)"), (int32)R2.Op, (int32)EAoaTradeOp::InventoryFull);
	TestTrue(TEXT("estado identico (fragmentado)"), G.SameInv(G.Inv->QuerySnapshot(), InvG) && G.Wallet->GetBalance() == 500 && G.StockOf(TEXT("aoa.escudo.aco")) == 2);
	return true;
}

// ECO-06: item equipado ou nao negociavel; resultado explicito
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco06Restricted, "AgeOfAether.Economy.ECO06_EquippedOrNonSellable",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco06Restricted::RunTest(const FString&)
{
	FEcoFixture F(100);
	FGuid SwordId, ToolId;
	F.Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId);
	F.Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 2, 0, ToolId);
	TestTrue(TEXT("equip espada"), F.Equip->TryEquip(F.Inv, SwordId).bSuccess);
	const int32 InvRev = F.Inv->GetRevision();
	const int32 EquipRev = F.Equip->GetRevision();

	const FAoaTradeResult R1 = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, SwordId, 1);
	TestFalse(TEXT("item equipado nao vende"), R1.bSuccess);
	TestEqual(TEXT("EquippedItem"), (int32)R1.Op, (int32)EAoaTradeOp::EquippedItem);

	const FAoaTradeResult R2 = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, ToolId, 1);
	TestFalse(TEXT("item nao negociavel"), R2.bSuccess);
	TestEqual(TEXT("NotSellable"), (int32)R2.Op, (int32)EAoaTradeOp::NotSellable);

	TestTrue(TEXT("sem mutacao"), F.Wallet->GetBalance() == 100 && F.Inv->GetRevision() == InvRev && F.Equip->GetRevision() == EquipRev && F.Equip->HasEquipped(EAoaEquipmentSlot::Weapon));
	TestNotNull(TEXT("item nao negociavel continua no inventario"), F.Inv->FindById(ToolId));
	// nao ha entrada de compra para ferramenta no catalogo do comerciante? ha entrada, mas bSellable=false prevalece
	return true;
}

// ECO-07: repetir operacao identificada / conflito; nao debitar/creditar duas vezes
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco07Idempotency, "AgeOfAether.Economy.ECO07_OpIdIdempotency",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco07Idempotency::RunTest(const FString&)
{
	FEcoFixture F(300);
	const FGuid OpBuy = FGuid::NewGuid();
	const FAoaTradeResult R1 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.espada.aco"), 1, OpBuy);
	TestTrue(TEXT("compra ok"), R1.bSuccess);
	TestEqual(TEXT("saldo 180"), F.Wallet->GetBalance(), (int64)180);
	TestEqual(TEXT("estoque 1"), F.StockOf(TEXT("aoa.espada.aco")), 1);
	TestEqual(TEXT("1 espada no inv"), F.Inv->CountTotalQuantity(TEXT("aoa.espada.aco")), 1);
	const int32 InvRev = F.Inv->GetRevision();
	const int32 MRev = F.Merchant->GetRevision();

	const FAoaTradeResult R2 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.espada.aco"), 1, OpBuy);
	TestTrue(TEXT("replay ok"), R2.bSuccess);
	TestTrue(TEXT("replay sinalizado"), R2.Detail.Contains(TEXT("replay")));
	TestEqual(TEXT("nao debitou duas vezes"), F.Wallet->GetBalance(), (int64)180);
	TestEqual(TEXT("nao baixou estoque duas vezes"), F.StockOf(TEXT("aoa.espada.aco")), 1);
	TestEqual(TEXT("nao duplicou item"), F.Inv->CountTotalQuantity(TEXT("aoa.espada.aco")), 1);
	TestTrue(TEXT("revisoes nao mudaram"), F.Inv->GetRevision() == InvRev && F.Merchant->GetRevision() == MRev);

	const FAoaTradeResult R3 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.frasco.resina"), 1, OpBuy);
	TestFalse(TEXT("mesmo OpId outro pedido = conflito"), R3.bSuccess);
	TestEqual(TEXT("DuplicateConflict"), (int32)R3.Op, (int32)EAoaTradeOp::DuplicateConflict);

	const FAoaTradeResult R4 = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, FGuid::NewGuid(), 1, OpBuy);
	TestEqual(TEXT("OpId de compra usado em venda = conflito"), (int32)R4.Op, (int32)EAoaTradeOp::DuplicateConflict);

	const FAoaTradeResult R5 = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.escudo.aco"), 1, FGuid::NewGuid(), 77);
	TestFalse(TEXT("revisao esperada errada"), R5.bSuccess);
	TestEqual(TEXT("RevisionConflict"), (int32)R5.Op, (int32)EAoaTradeOp::RevisionConflict);
	TestEqual(TEXT("saldo intacto apos conflitos"), F.Wallet->GetBalance(), (int64)180);
	return true;
}

// ECO-08: abrir/fechar loja, UI atualizada (arte original, layout), retorno de foco
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco08Ui, "AgeOfAether.Economy.ECO08_StoreUiAndLayout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco08Ui::RunTest(const FString&)
{
	FEcoFixture F(300);
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AgeOfAetherEco08World"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
	Ctx.SetCurrentWorld(World);
	World->AddToRoot();
	World->InitializeActorsForPlay(FURL());
	World->GetWorldSettings()->NotifyBeginPlay();

	UAoaMerchantWidget* Widget = CreateWidget<UAoaMerchantWidget>(World, UAoaMerchantWidget::StaticClass());
	TestNotNull(TEXT("widget da loja criado"), Widget);
	if (Widget)
	{
		Widget->SetContext(nullptr, F.Merchant, F.Wallet, F.Inv, F.Equip);
		TestTrue(TEXT("widget construido"), Widget->IsBuilt());
		FString Violation;
		TestTrue(TEXT("layout da loja dentro do design 1000x720"), Widget->VerifyLayoutWithinBounds(Violation));
		if (!Violation.IsEmpty()) { AddInfo(Violation); }

		// Compra real pela UI (linha 0 = espada 120)
		Widget->OnBuyRow0();
		TestTrue(TEXT("feedback OK apos compra"), Widget->GetFeedbackText().StartsWith(TEXT("OK:")));
		TestTrue(TEXT("saldo/estoque/inventario atualizados"), F.Wallet->GetBalance() == 180 && F.StockOf(TEXT("aoa.espada.aco")) == 1 && F.Inv->CountTotalQuantity(TEXT("aoa.espada.aco")) == 1);

		// Venda real pela UI (vende a espada comprada por 60)
		Widget->OnSellFirst();
		TestTrue(TEXT("feedback OK apos venda"), Widget->GetFeedbackText().StartsWith(TEXT("OK:")));
		TestTrue(TEXT("saldo 240 e item vendido"), F.Wallet->GetBalance() == 240 && F.Inv->CountTotalQuantity(TEXT("aoa.espada.aco")) == 0);

		// Erro de dominio dedicado na UI: comprar com saldo insuficiente (escudo 90 > saldo? saldo 240; zera saldo)
		F.Wallet->TryDebit(F.Wallet->GetBalance());
		const FAoaInventorySnapshot InvB = F.Inv->QuerySnapshot();
		Widget->OnBuyRow1(); // escudo 90 com saldo 0 -> InsufficientFunds
		TestTrue(TEXT("feedback de falha na UI"), Widget->GetFeedbackText().StartsWith(TEXT("Falha:")));
		TestTrue(TEXT("sem mutacao no erro"), F.SameInv(F.Inv->QuerySnapshot(), InvB) && F.Wallet->GetBalance() == 0 && F.StockOf(TEXT("aoa.escudo.aco")) == 2);

		bool bClose = false;
		Widget->OnCloseRequested.AddLambda([&bClose]() { bClose = true; });
		Widget->OnCloseClicked();
		TestTrue(TEXT("fechar loja dispara delegate"), bClose);
	}

	World->EndPlay(EEndPlayReason::Quit);
	World->RemoveFromRoot();
	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

// ECO-09: compra -> equipar -> desequipar -> vender, conservacao em sessao e regressao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEco09Cycle, "AgeOfAether.Economy.ECO09_BuyEquipUnequipSellCycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEco09Cycle::RunTest(const FString&)
{
	FEcoFixture F(300);
	const FAoaTradeResult Buy = F.Merchant->TryBuy(F.Wallet, F.Inv, TEXT("aoa.espada.aco"), 1);
	TestTrue(TEXT("compra"), Buy.bSuccess);
	TestEqual(TEXT("saldo 180"), F.Wallet->GetBalance(), (int64)180);
	const FGuid SwordId = Buy.ItemInstanceId;
	TestNotNull(TEXT("instancia comprada"), F.Inv->FindById(SwordId));

	const FAoaEquipResult Eq = F.Equip->TryEquip(F.Inv, SwordId);
	TestTrue(TEXT("equipa comprada"), Eq.bSuccess);
	TestEqual(TEXT("bônus ataque +8"), F.Equip->GetTotalModifiers().Attack, 8);
	TestNull(TEXT("fora do inventario"), F.Inv->FindById(SwordId));
	const FAoaTradeResult SellEquipped = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, SwordId, 1);
	TestEqual(TEXT("nao vende equipado"), (int32)SellEquipped.Op, (int32)EAoaTradeOp::EquippedItem);

	const FAoaEquipResult Un = F.Equip->TryUnequip(F.Inv, EAoaEquipmentSlot::Weapon);
	TestTrue(TEXT("desequipa"), Un.bSuccess);
	TestNotNull(TEXT("mesmo InstanceId de volta"), F.Inv->FindById(SwordId));
	TestEqual(TEXT("sem bonus apos desequipar"), F.Equip->GetTotalModifiers().Attack, 0);

	const FAoaTradeResult Sell = F.Merchant->TrySell(F.Wallet, F.Inv, F.Equip, SwordId, 1);
	TestTrue(TEXT("vende desequipada"), Sell.bSuccess);
	TestEqual(TEXT("saldo final 180+60=240"), F.Wallet->GetBalance(), (int64)240);
	TestNull(TEXT("item vendido fora do inventario"), F.Inv->FindById(SwordId));
	TestEqual(TEXT("estoque de volta a 2"), F.StockOf(TEXT("aoa.espada.aco")), 2);
	TestEqual(TEXT("equipamento vazio"), F.Equip->GetTotalModifiers().Attack + F.Equip->GetTotalModifiers().Defense, 0);
	// conservacao global de ouro: 300 - 120 + 60 = 240 (nenhuma criacao/duplicacao)
	TestEqual(TEXT("revisoes coerentes"), F.Inv->GetInstanceCount(), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
