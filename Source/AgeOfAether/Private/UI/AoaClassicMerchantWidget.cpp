#include "UI/AoaClassicMerchantWidget.h"
#include "AoaMerchantGrid.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"
#include "Input/Reply.h"

namespace
{
	const FLinearColor KMgGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KMgText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KMgLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KMgErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KMgOk(0.56f, 0.92f, 0.60f, 1.f);
	constexpr float KMgW = 285.f, KMgH = 644.f, KMgX = 1280.f - 2.f * KMgW - 16.f, KMgY = 8.f;
}

UTexture2D* UAoaClassicMerchantWidget::LoadLegacy(const FString& Name)
{
	const FString Asset = FString::Printf(TEXT("T_LEG_%s"), *Name);
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientLegacy/%s.%s"), *Asset, *Asset));
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

UTexture2D* UAoaClassicMerchantWidget::LoadCI(const FString& Name)
{
	const FString Asset = FString::Printf(TEXT("T_CI_%s"), *Name);
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientOriginal/%s.%s"), *Asset, *Asset));
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

void UAoaClassicMerchantWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicMerchantWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ItemLayer.Tick();
}

void UAoaClassicMerchantWidget::NativeDestruct()
{
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	if (Merchant) { Merchant->OnMerchantChanged.RemoveAll(this); }
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	Super::NativeDestruct();
}

void UAoaClassicMerchantWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("MgScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MgDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MgCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill);
	InnerScale->SetStretchDirection(EStretchDirection::Both);
	Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth);
	InnerDesign->SetHeightOverride(DesignHeight);
	InnerScale->AddChild(InnerDesign);
	InnerDesign->AddChild(RootCanvas);

	const float X = KMgX, Y = KMgY, W = KMgW, H = KMgH;
	if (UTexture2D* Stone = LoadCI(TEXT("fundo_grafite"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Stone, FVector2D(X + 8.f, Y + 24.f), FVector2D(W - 16.f, H - 42.f), FLinearColor(0.46f, 0.46f, 0.48f, 1.f)); }
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(X + 8.f, Y + 24.f), FVector2D(W - 16.f, H - 42.f), FLinearColor(0.02f, 0.02f, 0.025f, 0.32f));
	// molduras originais (topo com ornamento; laterais; base)
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_option_top")), FVector2D(X, Y), FVector2D(W, 82.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_item_back02_L")), FVector2D(X, Y + 76.f), FVector2D(24.f, H - 132.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_item_back02_R")), FVector2D(X + W - 24.f, Y + 76.f), FVector2D(24.f, H - 132.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_item_back03")), FVector2D(X, Y + H - 62.f), FVector2D(W, 62.f));
	TitleText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Merchant"), FVector2D(X + 31.f, Y + 13.f), FVector2D(W - 65.f, 22.f), KMgGold, 10, true, ETextJustify::Center);
	UAoaClientButton* CloseX = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(X + W - 38.f, Y + 6.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KMgGold);
	if (CloseX) { CloseX->SetVisibility(ESlateVisibility::Visible); }


	// Grade de estoque 8x8 (celulas originais newui_item_box)
	CellPx = 25.f;
	GridOrigin = FVector2D(X + (W - CellPx * 8.f) * 0.5f, Y + 94.f);
	if (UTexture2D* Box = LoadLegacy(TEXT("newui_item_box")))
	{
		for (int32 Gy = 0; Gy < 8; ++Gy)
		{
			for (int32 Gx = 0; Gx < 8; ++Gx)
			{
				AoaClientUi::AddImage(WidgetTree, RootCanvas, Box, FVector2D(GridOrigin.X + Gx * CellPx, GridOrigin.Y + Gy * CellPx), FVector2D(CellPx, CellPx), FLinearColor(0.95f, 0.95f, 0.97f, 1.f));
			}
		}
	}

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MgDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Selecione um item na grade para comprar."), FVector2D(X + 24.f, Y + 306.f), FVector2D(W - 48.f, 88.f), KMgText, 9, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 400.f), FVector2D(W - 48.f, 36.f), KMgOk, 9, false, ETextJustify::Left, true);

	// Botoes funcionais (estilo aba original) para comprar / vender
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Buy"), FVector2D(X + 30.f, Y + 446.f), FVector2D(104.f, 36.f), [this]() { OnBuyClicked(); }, TEXT("aba"), 11, KMgGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Sell"), FVector2D(X + 150.f, Y + 446.f), FVector2D(104.f, 36.f), [this]() { OnSellClicked(); }, TEXT("aba"), 11);

	// Zen
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Zen"), FVector2D(X + 20.f, Y + 516.f), FVector2D(40.f, 20.f), KMgGold, 10, true);
	if (UTexture2D* MoneyTex = LoadLegacy(TEXT("newui_item_money"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, MoneyTex, FVector2D(X + 62.f, Y + 512.f), FVector2D(200.f, 30.f)); }
	ZenText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(X + 70.f, Y + 518.f), FVector2D(184.f, 20.f), KMgGold, 11, true, ETextJustify::Right);

	// Botoes de rodape originais (icones)
	const float By = Y + H - 56.f;
	auto IconBtn = [this](const TCHAR* IconName, const FVector2D& BP, TFunction<void()> Fn)
	{
		UAoaClientButton* B = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(""), BP, FVector2D(38.f, 38.f), MoveTemp(Fn), TEXT("quad"), 1);
		if (B) { B->SetVisibility(ESlateVisibility::Visible); }
		if (UTexture2D* Icon = LoadCI(IconName)) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Icon, BP + FVector2D(8.f, 8.f), FVector2D(22.f, 22.f)); }
	};
	IconBtn(TEXT("fechar"), FVector2D(X + 62.f, By), [this]() { OnCloseClicked(); });
	IconBtn(TEXT("reparar"), FVector2D(X + 122.f, By), [this]() { OnRepairClicked(); });
	IconBtn(TEXT("bau"), FVector2D(X + 182.f, By), [this]() { OnInventoryClicked(); });

	bBuilt = true;
}

void UAoaClassicMerchantWidget::SetContext(AAoaCharacter* InOwner, AAoaMerchantActor* InActor, UAoaMerchantComponent* InMerchant, UAoaWalletComponent* InWallet, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment)
{
	if (Merchant) { Merchant->OnMerchantChanged.RemoveAll(this); }
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	OwnerCharacter = InOwner; OwnerActor = InActor; Merchant = InMerchant; Wallet = InWallet; Inventory = InInventory; Equipment = InEquipment;
	if (Merchant) { Merchant->OnMerchantChanged.AddUObject(this, &UAoaClassicMerchantWidget::RefreshFromModel); }
	if (Inventory) { Inventory->OnInventoryChanged.AddUObject(this, &UAoaClassicMerchantWidget::RefreshFromModel); }
	if (!bBuilt) { BuildTree(); }
	SelectedDefId = NAME_None; StockPage = 0; Feedback.Empty();
	RefreshFromModel();
}

void UAoaClassicMerchantWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KMgErr : KMgOk)); }
}

void UAoaClassicMerchantWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	DynamicCanvas->ClearChildren();
	StockOrder.Reset();
	StockPages.Reset();
	if (!Merchant) { return; }
	struct FPlacement { const FAoaMerchantStockEntry* Entry; int32 Page, X, Y, W, H; };
	TArray<FPlacement> Placements;
	TArray<AoaMerchantGrid::Page> Pages;
	Pages.AddDefaulted();
	for (const auto& E : Merchant->Stock)
	{
		const auto* Def = FAoaItemRegistry::Find(E.DefinitionId);
		if (!Def || !Def->IsDimensionsValid() || E.Stock == 0) { continue; }
		const int32 W = Def->WidthCells, H = Def->HeightCells;
		int32 P = 0, X = 0, Y = 0;
		while (P < Pages.Num() && !Pages[P].Place(W, H, X, Y)) { ++P; }
		if (P == Pages.Num()) { Pages.AddDefaulted_GetRef().Place(W, H, X, Y); }
		Placements.Add(FPlacement{&E, P, X, Y, W, H});
		StockPages.Add(P);
		StockOrder.Add(E.DefinitionId);
	}
	StockPage = FMath::Clamp(StockPage, 0, Pages.Num() - 1);
	const FVector2D Top = GridOrigin - FVector2D(0.f, 32.f);
	if (Pages.Num() > 1)
	{
		auto ChangePage = [this](int32 Delta)
		{
			StockPage += Delta;
			SelectedDefId = NAME_None;
			SetFeedback(TEXT(""), false);
			RefreshFromModel();
		};
		if (StockPage > 0) { AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("<"), Top, FVector2D(34, 25), [ChangePage]() { ChangePage(-1); }, TEXT("row"), 12); }
		if (StockPage + 1 < Pages.Num()) { AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(">"), Top + FVector2D(CellPx*8-34, 0), FVector2D(34, 25), [ChangePage]() { ChangePage(1); }, TEXT("row"), 12); }
	}
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Ofertas   %d / %d"), StockPage + 1, Pages.Num()),
		Top + FVector2D(34,4), FVector2D(CellPx*8-68,20), KMgGold, 9, false, ETextJustify::Center);
	for (const FPlacement& Pos : Placements)
	{
		if (Pos.Page != StockPage) { continue; }
		const auto& E = *Pos.Entry;
		const auto* Def = FAoaItemRegistry::Find(E.DefinitionId);
		const FVector2D P0 = GridOrigin + FVector2D(Pos.X * CellPx, Pos.Y * CellPx);
		const FVector2D Size(Pos.W * CellPx, Pos.H * CellPx);
		if (E.DefinitionId == SelectedDefId) { AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, Size, FLinearColor(0.95f, 0.78f, 0.30f, 0.40f)); }
		const int32 PreviewIndex = ItemLayer.Add(WidgetTree, DynamicCanvas, P0 + FVector2D(1,1),
			Size - FVector2D(2,2), *Def, E.Enhancement, PreviewMaterials);
		UAoaClientButton* Btn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, Size, [this, Id = E.DefinitionId]() { SelectedDefId = Id; SetFeedback(TEXT(""), false); RefreshFromModel(); }, TEXT("row"), 1);
		ItemLayer.Attach(PreviewIndex, Btn, FString::Printf(TEXT("\n%d Zen"), E.Price));
		if (Btn) { Btn->SetVisibility(ESlateVisibility::Visible); }
	}
	if (InfoText)
	{
		if (const FAoaMerchantStockEntry* E = Merchant->FindEntry(SelectedDefId))
		{
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(E->DefinitionId);
			if (Def)
			{
				FString Bonus;
				if (Def->AttrMods.Attack) { Bonus += FString::Printf(TEXT("Attack +%d  "), Def->AttrMods.Attack); }
				if (Def->AttrMods.Defense) { Bonus += FString::Printf(TEXT("Defense +%d  "), Def->AttrMods.Defense); }
				if (Def->AttrMods.MaxHP) { Bonus += FString::Printf(TEXT("HP +%d  "), Def->AttrMods.MaxHP); }
				if (Def->AttrMods.MaxMana) { Bonus += FString::Printf(TEXT("Mana +%d"), Def->AttrMods.MaxMana); }
				InfoText->SetText(FText::FromString(FString::Printf(TEXT("%s\nBuy Value: %d Zen    Sell Value: %d Zen\n%s"), *Def->DisplayName.ToString(), E->Price, E->SellPrice, Bonus.IsEmpty() ? TEXT("Consumivel / item de suporte") : *Bonus)));
			}
		}
		else { InfoText->SetText(FText::FromString(TEXT("Selecione um item na grade para comprar."))); }
	}
	if (ZenText) { ZenText->SetText(FText::AsNumber(Wallet ? Wallet->GetBalance() : int64(0))); }
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KMgErr : KMgOk)); }
	const FString NpcName = OwnerActor ? OwnerActor->GetMerchantDisplayName() : FString(TEXT("Merchant"));
	if (TitleText) { TitleText->SetText(FText::FromString(NpcName)); }
	SummaryString = FString::Printf(TEXT("npc=%s stock_visible=%d selected=%s wallet=%lld feedback=%s"), *NpcName, StockOrder.Num(), *SelectedDefId.ToString(), Wallet ? Wallet->GetBalance() : int64(0), *Feedback);
}

void UAoaClassicMerchantWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	RebuildDynamic();
}

void UAoaClassicMerchantWidget::DevSelectStockIndex(int32 Index)
{
	if (!Merchant) { return; }
	if (StockOrder.IsValidIndex(Index) && StockPages.IsValidIndex(Index))
	{
		SelectedDefId = StockOrder[Index];
		StockPage = StockPages[Index];
		RefreshFromModel();
	}
}

bool UAoaClassicMerchantWidget::DevBuySelected() { return BuySelectedInternal(); }
bool UAoaClassicMerchantWidget::DevSellFirst() { return SellFirstInternal(); }

bool UAoaClassicMerchantWidget::BuySelectedInternal()
{
	if (!Merchant || !Wallet || !Inventory) { return false; }
	if (SelectedDefId.IsNone()) { SetFeedback(TEXT("Selecione um item na grade primeiro."), true); RefreshFromModel(); return false; }
	const FAoaTradeResult R = Merchant->TryBuy(Wallet, Inventory, SelectedDefId, 1);
	SetFeedback(R.bSuccess ? FString::Printf(TEXT("Comprado por %lld Zen (saldo %lld)."), R.TotalCost, R.WalletBalanceAfter) : FString::Printf(TEXT("Falha na compra: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel();
	return R.bSuccess;
}

bool UAoaClassicMerchantWidget::SellFirstInternal()
{
	if (!Merchant || !Wallet || !Inventory) { return false; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		if (Merchant->GetSellPrice(Inst.DefinitionId) <= 0) { continue; }
		const FAoaTradeResult R = Merchant->TrySell(Wallet, Inventory, Equipment, Inst.InstanceId, 1);
		if (R.bSuccess)
		{
			SetFeedback(FString::Printf(TEXT("Vendido por %lld Zen (saldo %lld)."), R.TotalCost, R.WalletBalanceAfter), false);
			RefreshFromModel();
			return true;
		}
	}
	SetFeedback(TEXT("Nenhum item vendavel no inventario."), true);
	RefreshFromModel();
	return false;
}

void UAoaClassicMerchantWidget::OnBuyClicked() { BuySelectedInternal(); }
void UAoaClassicMerchantWidget::OnSellClicked() { SellFirstInternal(); }
void UAoaClassicMerchantWidget::OnRepairClicked() { SetFeedback(TEXT("Repair all: equipamento em bom estado (durabilidade nao se aplica)."), false); RefreshFromModel(); }
void UAoaClassicMerchantWidget::OnInventoryClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	OnCloseRequested.Broadcast();
	if (Char) { Char->ToggleInventory(); }
}
void UAoaClassicMerchantWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }

FReply UAoaClassicMerchantWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
