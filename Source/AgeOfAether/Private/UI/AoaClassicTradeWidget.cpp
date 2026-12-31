#include "UI/AoaClassicTradeWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Trade/AoaTradeComponent.h"
#include "Items/AoaInventoryComponent.h"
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
	const FLinearColor KTrGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KTrText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KTrLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KTrErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KTrOk(0.56f, 0.92f, 0.60f, 1.f);
	constexpr float KTrW = 600.f, KTrH = 560.f, KTrX = (1280.f - 600.f) * 0.5f, KTrY = 64.f;
}

UTexture2D* UAoaClassicTradeWidget::LoadLegacy(const FString& Name)
{
	const FString Asset = FString::Printf(TEXT("T_LEG_%s"), *Name);
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientLegacy/%s.%s"), *Asset, *Asset));
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

UTexture2D* UAoaClassicTradeWidget::LoadCI(const FString& Name)
{
	const FString Asset = FString::Printf(TEXT("T_CI_%s"), *Name);
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientOriginal/%s.%s"), *Asset, *Asset));
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

void UAoaClassicTradeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicTradeWidget::NativeDestruct()
{
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	if (Trade) { Trade->OnTradeChanged.RemoveAll(this); }
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	Super::NativeDestruct();
}

void UAoaClassicTradeWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	ItemLayer.Tick();
}

void UAoaClassicTradeWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("TrScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("TrDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TrCanvas"));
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

	const float X = KTrX, Y = KTrY, W = KTrW, H = KTrH;
	if (UTexture2D* Stone = LoadCI(TEXT("fundo_grafite"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Stone, FVector2D(X + 8.f, Y + 24.f), FVector2D(W - 16.f, H - 42.f), FLinearColor(0.44f, 0.44f, 0.46f, 1.f)); }
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(X + 8.f, Y + 24.f), FVector2D(W - 16.f, H - 42.f), FLinearColor(0.015f, 0.015f, 0.02f, 0.42f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_option_top")), FVector2D(X, Y), FVector2D(W, 82.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_item_back02_L")), FVector2D(X, Y + 76.f), FVector2D(24.f, H - 132.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_item_back02_R")), FVector2D(X + W - 24.f, Y + 76.f), FVector2D(24.f, H - 132.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, LoadLegacy(TEXT("newui_item_back03")), FVector2D(X, Y + H - 62.f), FVector2D(W, 62.f));
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Trade"), FVector2D(X + 220.f, Y + 13.f), FVector2D(160.f, 22.f), KTrGold, 12, true, ETextJustify::Center);
	UAoaClientButton* CloseX = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(X + W - 40.f, Y + 6.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KTrGold);
	if (CloseX) { CloseX->SetVisibility(ESlateVisibility::Visible); }

	// Divisor central e cabecalhos
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(X + W * 0.5f - 1.f, Y + 86.f), FVector2D(2.f, 380.f), FLinearColor(0.38f, 0.38f, 0.42f, 0.85f));
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Your Offer"), FVector2D(X + 28.f, Y + 90.f), FVector2D(250.f, 22.f), KTrGold, 11, true, ETextJustify::Center);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Partner's Offer"), FVector2D(X + 322.f, Y + 90.f), FVector2D(250.f, 22.f), KTrGold, 11, true, ETextJustify::Center);

	// Grades 8x8 (celulas originais)
	CellPx = 24.f;
	const float GridW = CellPx * 8.f;
	MyGridOrigin = FVector2D(X + 32.f, Y + 118.f);
	PartnerGridOrigin = FVector2D(X + 326.f, Y + 118.f);
	if (UTexture2D* Box = LoadLegacy(TEXT("newui_item_box")))
	{
		for (int32 Gy = 0; Gy < 8; ++Gy)
		{
			for (int32 Gx = 0; Gx < 8; ++Gx)
			{
				AoaClientUi::AddImage(WidgetTree, RootCanvas, Box, MyGridOrigin + FVector2D(Gx * CellPx, Gy * CellPx), FVector2D(CellPx, CellPx), FLinearColor(0.95f, 0.95f, 0.97f, 1.f));
				AoaClientUi::AddImage(WidgetTree, RootCanvas, Box, PartnerGridOrigin + FVector2D(Gx * CellPx, Gy * CellPx), FVector2D(CellPx, CellPx), FLinearColor(0.95f, 0.95f, 0.97f, 1.f));
			}
		}
	}

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("TrDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	// Mochila (itens do inventario para oferecer) - faixa de 8x2 celulas
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Inventory (clique em um item para oferecer)"), FVector2D(X + 28.f, Y + 320.f), FVector2D(260.f, 18.f), KTrLabel, 9, false, ETextJustify::Center);
	BagOrigin = FVector2D(MyGridOrigin.X, Y + 342.f);
	// Zen (meu / parceiro)
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Zen"), FVector2D(X + 28.f, Y + 400.f), FVector2D(36.f, 18.f), KTrGold, 9, true);
	if (UTexture2D* Money = LoadLegacy(TEXT("newui_item_money"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Money, FVector2D(X + 66.f, Y + 396.f), FVector2D(212.f, 28.f)); }
	MyGoldText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(X + 74.f, Y + 401.f), FVector2D(196.f, 18.f), KTrGold, 10, true, ETextJustify::Right);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Zen"), FVector2D(X + 322.f, Y + 400.f), FVector2D(36.f, 18.f), KTrGold, 9, true);
	if (UTexture2D* Money = LoadLegacy(TEXT("newui_item_money"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Money, FVector2D(X + 360.f, Y + 396.f), FVector2D(212.f, 28.f)); }
	PartnerGoldText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(X + 368.f, Y + 401.f), FVector2D(196.f, 18.f), KTrGold, 10, true, ETextJustify::Right);

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 28.f, Y + 430.f), FVector2D(W - 56.f, 18.f), KTrText, 9, false, ETextJustify::Center, true);

	// Botoes (aba original)
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("+100 Zen"), FVector2D(X + 410.f, Y + 318.f), FVector2D(88.f, 32.f), [this]() { OnOfferGoldClicked(); }, TEXT("aba"), 9, KTrGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Limpar"), FVector2D(X + 504.f, Y + 318.f), FVector2D(68.f, 32.f), [this]() { OnClearOfferClicked(); }, TEXT("aba"), 9);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Confirmar (meu)"), FVector2D(X + 410.f, Y + 354.f), FVector2D(162.f, 32.f), [this]() { OnConfirmMineClicked(); }, TEXT("aba"), 9, KTrGold);

	StatusText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 28.f, Y + 448.f), FVector2D(W - 56.f, 18.f), KTrOk, 9, false, ETextJustify::Center, true);

	// Rodape: botoes classicos
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Confirmar Oferta"), FVector2D(X + 150.f, Y + 472.f), FVector2D(150.f, 32.f), [this]() { OnConfirmMineClicked(); }, TEXT("aba"), 10, KTrGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Parceiro OK"), FVector2D(X + 310.f, Y + 472.f), FVector2D(130.f, 32.f), [this]() { OnConfirmPartnerClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Cancelar"), FVector2D(X + 450.f, Y + 472.f), FVector2D(110.f, 32.f), [this]() { OnCancelClicked(); }, TEXT("aba"), 10, KTrErr);

	bBuilt = true;
}

void UAoaClassicTradeWidget::SetContext(AAoaCharacter* InOwner, UAoaTradeComponent* InTrade, UAoaInventoryComponent* InInventory, UAoaWalletComponent* InWallet)
{
	if (Trade) { Trade->OnTradeChanged.RemoveAll(this); }
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	OwnerCharacter = InOwner; Trade = InTrade; Inventory = InInventory; Wallet = InWallet;
	if (Trade) { Trade->OnTradeChanged.AddUObject(this, &UAoaClassicTradeWidget::RefreshFromModel); }
	if (Inventory) { Inventory->OnInventoryChanged.AddUObject(this, &UAoaClassicTradeWidget::RefreshFromModel); }
	if (!bBuilt) { BuildTree(); }
	Feedback.Empty();
	RefreshFromModel();
}

void UAoaClassicTradeWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (StatusText) { StatusText->SetText(FText::FromString(Feedback)); StatusText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KTrErr : KTrOk)); }
}

void UAoaClassicTradeWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	DynamicCanvas->ClearChildren();
	if (!Trade) { return; }
	const FAoaSecureTradeView V = Trade->GetView();
	// Fallback 2D apenas quando o item nao tem modelo 3D renderizavel.
	auto DrawFallbackIcon = [this](const FVector2D& P0, const FVector2D& Sz, const FAoaItemDefinition* Def)
	{
		if (!Def || Def->IconTexture.IsEmpty()) { return; }
		if (UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, *Def->IconTexture))
		{
			LoadedTextures.AddUnique(Icon);
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Img->SetBrushFromTexture(Icon, false);
			Img->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UCanvasPanelSlot* CS = DynamicCanvas->AddChildToCanvas(Img)) { CS->SetPosition(P0 + FVector2D(1.f, 1.f)); CS->SetSize(Sz - FVector2D(2.f, 2.f)); }
		}
	};
	auto AddCellPreview = [this, &DrawFallbackIcon](const FVector2D& P0, const FAoaItemDefinition* Def, const FAoaItemEnhancement& Enh) -> int32
	{
		const FVector2D CellSize(CellPx, CellPx);
		const int32 PreviewIndex = Def
			? ItemLayer.Add(WidgetTree, DynamicCanvas, P0 + FVector2D(1.f, 1.f), CellSize - FVector2D(2.f, 2.f), *Def, Enh, PreviewMaterials)
			: INDEX_NONE;
		if (PreviewIndex == INDEX_NONE) { DrawFallbackIcon(P0, CellSize, Def); }
		return PreviewIndex;
	};
	// Minha oferta
	for (int32 i = 0; i < V.MyItems.Num() && i < 64; ++i)
	{
		const FAoaSecureTradeOfferItem& It = V.MyItems[i];
		const FVector2D P0(MyGridOrigin.X + (i % 8) * CellPx, MyGridOrigin.Y + (i / 8) * CellPx);
		FAoaItemEnhancement Enh;
		if (Inventory) { if (const FAoaItemInstance* Inst = Inventory->FindById(It.InstanceId)) { Enh = Inst->Enhancement; } }
		const int32 PreviewIndex = AddCellPreview(P0, FAoaItemRegistry::Find(It.DefinitionId), Enh);
		UAoaClientButton* B = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, FVector2D(CellPx, CellPx), [this, Id = It.InstanceId]() { if (Trade) { const FAoaSecureTradeResult R = Trade->RemoveMyItem(Id); SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess); } RefreshFromModel(); }, TEXT("row"), 1);
		if (B) { B->SetVisibility(ESlateVisibility::Visible); }
		ItemLayer.Attach(PreviewIndex, B);
	}
	// Oferta do parceiro (botao transparente apenas para hover/tooltip da previa 3D)
	for (int32 i = 0; i < V.PartnerItems.Num() && i < 64; ++i)
	{
		const FAoaSecurePartnerItem& It = V.PartnerItems[i];
		const FVector2D P0(PartnerGridOrigin.X + (i % 8) * CellPx, PartnerGridOrigin.Y + (i / 8) * CellPx);
		const int32 PreviewIndex = AddCellPreview(P0, FAoaItemRegistry::Find(It.DefinitionId), FAoaItemEnhancement());
		UAoaClientButton* PB = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, FVector2D(CellPx, CellPx), []() {}, TEXT("row"), 1);
		if (PB) { PB->SetVisibility(ESlateVisibility::Visible); }
		ItemLayer.Attach(PreviewIndex, PB);
	}
	// Mochila: itens do inventario (faixa 8x2)
	int32 BagIdx = 0;
	if (Inventory)
	{
		const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
		for (const FAoaItemInstance& Inst : Snap.Items)
		{
			if (BagIdx >= 16) { break; }
			const FVector2D P0(BagOrigin.X + (BagIdx % 8) * CellPx, BagOrigin.Y + (BagIdx / 8) * CellPx);
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
			if (UTexture2D* Box = LoadLegacy(TEXT("newui_item_box"))) { AoaClientUi::AddImage(WidgetTree, DynamicCanvas, Box, P0, FVector2D(CellPx, CellPx)); }
			const int32 PreviewIndex = AddCellPreview(P0, Def, Inst.Enhancement);
			UAoaClientButton* B = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, FVector2D(CellPx, CellPx), [this, Id = Inst.InstanceId]() { if (Trade) { const FAoaSecureTradeResult R = Trade->AddMyItem(Id, 1); SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess); } RefreshFromModel(); }, TEXT("row"), 1);
			if (B) { B->SetVisibility(ESlateVisibility::Visible); }
			ItemLayer.Attach(PreviewIndex, B);
			++BagIdx;
		}
	}
	if (MyGoldText) { MyGoldText->SetText(FText::AsNumber(V.MyGold)); }
	if (PartnerGoldText) { PartnerGoldText->SetText(FText::AsNumber(V.PartnerGold)); }
	if (InfoText) { InfoText->SetText(FText::FromString(FString::Printf(TEXT("%s  |  Voce: %s  |  Parceiro: %s"), *V.PartnerName, V.bMyConfirmed ? TEXT("OK") : TEXT("aguardando"), V.bPartnerConfirmed ? TEXT("OK") : TEXT("aguardando")))); }
	if (StatusText) { StatusText->SetText(FText::FromString(Feedback)); StatusText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KTrErr : KTrOk)); }
	SummaryString = FString::Printf(TEXT("state=%d partner=%s myItems=%d myGold=%lld partnerItems=%d partnerGold=%lld myOK=%d partnerOK=%d wallet=%lld feedback=%s"), (int32)V.State, *V.PartnerName, V.MyItems.Num(), V.MyGold, V.PartnerItems.Num(), V.PartnerGold, V.bMyConfirmed ? 1 : 0, V.bPartnerConfirmed ? 1 : 0, Wallet ? Wallet->GetBalance() : int64(0), *Feedback);
}

void UAoaClassicTradeWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	RebuildDynamic();
}

bool UAoaClassicTradeWidget::OfferFirstInternal()
{
	if (!Trade || !Inventory) { return false; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaSecureTradeResult R = Trade->AddMyItem(Inst.InstanceId, 1);
		if (R.bSuccess) { SetFeedback(R.Detail, false); RefreshFromModel(); return true; }
	}
	SetFeedback(TEXT("Nenhum item disponivel para oferecer."), true); RefreshFromModel(); return false;
}

bool UAoaClassicTradeWidget::ConfirmMineInternal()
{
	if (!Trade) { return false; }
	const FAoaSecureTradeResult R = Trade->ConfirmMyOffer();
	SetFeedback(R.bSuccess ? (R.bCommitted ? FString::Printf(TEXT("Troca concluida: %s"), *R.Detail) : FString::Printf(TEXT("Oferta confirmada: %s"), *R.Detail)) : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel();
	return R.bSuccess;
}

bool UAoaClassicTradeWidget::ConfirmPartnerInternal()
{
	if (!Trade) { return false; }
	const FAoaSecureTradeResult R = Trade->ConfirmPartnerOffer();
	SetFeedback(R.bSuccess ? (R.bCommitted ? FString::Printf(TEXT("Troca concluida: %s"), *R.Detail) : FString::Printf(TEXT("Parceiro confirmou: %s"), *R.Detail)) : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel();
	return R.bSuccess;
}

bool UAoaClassicTradeWidget::DevOfferFirstInventoryItem() { return OfferFirstInternal(); }
bool UAoaClassicTradeWidget::DevConfirmMine() { return ConfirmMineInternal(); }
bool UAoaClassicTradeWidget::DevConfirmPartner() { return ConfirmPartnerInternal(); }

void UAoaClassicTradeWidget::OnOfferGoldClicked()
{
	if (!Trade) { return; }
	const FAoaSecureTradeView V = Trade->GetView();
	const FAoaSecureTradeResult R = Trade->SetMyGold(V.MyGold + 100);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel();
}
void UAoaClassicTradeWidget::OnClearOfferClicked()
{
	if (!Trade) { return; }
	const FAoaSecureTradeResult R = Trade->ClearMyOffer();
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel();
}
void UAoaClassicTradeWidget::OnConfirmMineClicked() { ConfirmMineInternal(); }
void UAoaClassicTradeWidget::OnConfirmPartnerClicked() { ConfirmPartnerInternal(); }
void UAoaClassicTradeWidget::OnCancelClicked()
{
	if (Trade && Trade->IsOpen()) { Trade->CancelTrade(); }
	OnCloseRequested.Broadcast();
}
void UAoaClassicTradeWidget::OnCloseClicked()
{
	if (Trade && Trade->IsOpen()) { Trade->CancelTrade(); }
	OnCloseRequested.Broadcast();
}

FReply UAoaClassicTradeWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::T || Key == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
