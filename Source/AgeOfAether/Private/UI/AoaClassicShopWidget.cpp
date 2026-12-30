#include "UI/AoaClassicShopWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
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
	const FLinearColor KShGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KShText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KShLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KShErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KShOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KShX = 250.f, KShY = 64.f, KShW = 780.f, KShH = 584.f;
	const int32 KPerPage = 12;
}

UTexture2D* UAoaClassicShopWidget::LoadLegacy(const FString& Name)
{
	const FString Asset = FString::Printf(TEXT("T_LEG_%s"), *Name);
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientLegacy/%s.%s"), *Asset, *Asset));
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

void UAoaClassicShopWidget::NativeOnInitialized() { Super::NativeOnInitialized(); BuildTree(); }

void UAoaClassicShopWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	ItemLayer.Tick();
}

void UAoaClassicShopWidget::NativeDestruct()
{
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	if (Wallet) { Wallet->OnWalletChanged.RemoveAll(this); }
	Super::NativeDestruct();
}

void UAoaClassicShopWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("ShScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ShDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ShCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	const float X = KShX, Y = KShY, W = KShW, H = KShH;
	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(X, Y), FVector2D(W, H), TEXT("MU Item Shop  (X)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(X + W - 40.f, Y + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KShGold);

	const TCHAR* Cats[4] = { TEXT("Todos"), TEXT("Equipamentos"), TEXT("Consumiveis"), TEXT("Avancados") };
	for (int32 i = 0; i < 4; ++i)
	{
		AoaClientUi::AddButton(WidgetTree, RootCanvas, Cats[i], FVector2D(X + 22.f, Y + 92.f + i * 46.f), FVector2D(140.f, 38.f), [this, i]() { DevSetCategory(i); }, TEXT("aba"), 10, (Category == i) ? KShGold : KShText);
	}
	// Conta / saldo
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Zen disponivel"), FVector2D(X + 20.f, Y + 376.f), FVector2D(144.f, 20.f), KShLabel, 10, false, ETextJustify::Center);
	if (UTexture2D* Money = LoadLegacy(TEXT("newui_item_money"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Money, FVector2D(X + 22.f, Y + 398.f), FVector2D(140.f, 28.f)); }
	ZenText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(X + 28.f, Y + 403.f), FVector2D(128.f, 18.f), KShGold, 10, true, ETextJustify::Right);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ShDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 180.f, Y + 440.f), FVector2D(W - 204.f, 34.f), KShText, 10, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 180.f, Y + 476.f), FVector2D(W - 204.f, 22.f), KShOk, 10, false, ETextJustify::Center, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("< Anterior"), FVector2D(X + 260.f, Y + 502.f), FVector2D(110.f, 32.f), [this]() { DevPrevPage(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Proxima >"), FVector2D(X + 500.f, Y + 502.f), FVector2D(110.f, 32.f), [this]() { DevNextPage(); }, TEXT("aba"), 10);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(X + 380.f, Y + 508.f), FVector2D(110.f, 20.f), KShGold, 11, true, ETextJustify::Center);
	bBuilt = true;
}

void UAoaClassicShopWidget::SetContext(AAoaCharacter* InOwner, UAoaInventoryComponent* InInventory, UAoaWalletComponent* InWallet)
{
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	if (Wallet) { Wallet->OnWalletChanged.RemoveAll(this); }
	OwnerCharacter = InOwner; Inventory = InInventory; Wallet = InWallet;
	if (Inventory) { Inventory->OnInventoryChanged.AddUObject(this, &UAoaClassicShopWidget::RefreshFromModel); }
	if (Wallet) { Wallet->OnWalletChanged.AddUObject(this, &UAoaClassicShopWidget::HandleWalletChanged); }
	if (!bBuilt) { BuildTree(); }
	Category = 0; Page = 0; Feedback.Empty(); Info.Empty();
	RefreshFromModel();
}

int32 UAoaClassicShopWidget::PriceFor(const FAoaItemDefinition& Def) const
{
	int32 Price = 20 + FMath::Max(0, Def.RequiredLevel) * 5 + Def.AttrMods.Attack * 6 + Def.AttrMods.Defense * 6 + Def.AttrMods.MaxHP / 2 + Def.AttrMods.MaxMana / 2 + Def.PreviewRarityTier * 60;
	if (!Def.IsEquippable()) { Price = 15 + FMath::Max(1, Def.MaxStack) * 2 + Def.PreviewRarityTier * 20; }
	return FMath::Max(10, Price);
}

void UAoaClassicShopWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KShErr : KShOk)); }
}

void UAoaClassicShopWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	DynamicCanvas->ClearChildren();
	const float X = KShX, Y = KShY, W = KShW;
	const TArray<FAoaItemDefinition>& All = FAoaItemRegistry::GetDefaults();
	TArray<const FAoaItemDefinition*> List;
	for (const FAoaItemDefinition& D : All)
	{
		if (Category == 1 && !D.IsEquippable()) { continue; }
		if (Category == 2 && D.IsEquippable()) { continue; }
		if (Category == 3 && D.RequiredLevel < 5 && D.PreviewRarityTier < 1 && D.PreviewEnhancementLevel < 1) { continue; }
		List.Add(&D);
	}
	const int32 Pages = FMath::Max(1, (List.Num() + KPerPage - 1) / KPerPage);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, Pages))); }
	const int32 Start = Page * KPerPage;
	const int32 CardW = 180, CardH = 102, GapX = 8, GapY = 8;
	for (int32 i = 0; i < KPerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (!List.IsValidIndex(Idx)) { break; }
		const FAoaItemDefinition& D = *List[Idx];
		const int32 Col = i % 4, Row = i / 4;
		const FVector2D P0(X + 180.f + Col * (CardW + GapX), Y + 86.f + Row * (CardH + GapY));
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, FVector2D(CardW, CardH), FLinearColor(0.035f, 0.035f, 0.045f, 0.94f));
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, FVector2D(CardW, 1.f), FLinearColor(0.45f, 0.36f, 0.18f, 0.95f));
		// slot do icone
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0 + FVector2D(8.f, 8.f), FVector2D(40.f, 40.f), FLinearColor(0.055f, 0.055f, 0.07f, 0.96f));
		if (UTexture2D* Box = LoadLegacy(TEXT("newui_item_box"))) { AoaClientUi::AddImage(WidgetTree, DynamicCanvas, Box, P0 + FVector2D(8.f, 8.f), FVector2D(40.f, 40.f), FLinearColor(0.30f, 0.30f, 0.34f, 0.85f)); }
		const int32 PreviewIndex = ItemLayer.Add(WidgetTree, DynamicCanvas, P0 + FVector2D(9.f, 9.f),
			FVector2D(38.f, 38.f), D, FAoaItemEnhancement(), PreviewMaterials);
		const FString Name = D.DisplayName.ToString();
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Name.Left(20), P0 + FVector2D(54.f, 8.f), FVector2D(CardW - 60.f, 20.f), KShGold, 10, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Nv %d  |  %s"), FMath::Max(0, D.RequiredLevel), D.IsEquippable() ? TEXT("Equipavel") : TEXT("Consumivel")), P0 + FVector2D(54.f, 28.f), FVector2D(CardW - 60.f, 16.f), KShLabel, 8);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%d Zen"), PriceFor(D)), P0 + FVector2D(10.f, 56.f), FVector2D(90.f, 18.f), KShGold, 10, true);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Comprar"), P0 + FVector2D(96.f, 58.f), FVector2D(76.f, 30.f), [this, Id = D.DefinitionId]() { BuyInternal(Id); }, TEXT("aba"), 9, KShGold);
		UAoaClientButton* InfoBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0 + FVector2D(0.f, 0.f), FVector2D(CardW, 52.f), [this, Id = D.DefinitionId]()
		{
			if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Id)) { Info = FString::Printf(TEXT("%s - %s | Preco: %d Zen"), *Def->DisplayName.ToString(), Def->IsEquippable() ? TEXT("Equipavel") : TEXT("Consumivel"), PriceFor(*Def)); }
			RebuildDynamic();
		}, TEXT("row"), 1);
		ItemLayer.Attach(PreviewIndex, InfoBtn, FString::Printf(TEXT("\n%d Zen"), PriceFor(D)));
		if (InfoBtn) { InfoBtn->SetVisibility(ESlateVisibility::Visible); }
	}
	if (List.Num() == 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Nenhum item nesta categoria."), FVector2D(X + 200.f, Y + 200.f), FVector2D(500.f, 24.f), KShLabel, 12, false, ETextJustify::Center);
	}
	if (ZenText) { ZenText->SetText(FText::AsNumber(Wallet ? Wallet->GetBalance() : int64(0))); }
	if (InfoText) { InfoText->SetText(FText::FromString(Info)); }
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KShErr : KShOk)); }
	SummaryString = FString::Printf(TEXT("category=%d page=%d/%d catalog=%d wallet=%lld feedback=%s"), Category, Page + 1, Pages, List.Num(), Wallet ? Wallet->GetBalance() : int64(0), *Feedback);
}

void UAoaClassicShopWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClassicShopWidget::HandleWalletChanged(int64 NewBalance) { RefreshFromModel(); }

bool UAoaClassicShopWidget::BuyInternal(FName DefId)
{
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
	if (!Def || !Wallet || !Inventory) { SetFeedback(TEXT("Item indisponivel."), true); RebuildDynamic(); return false; }
	const int32 Price = PriceFor(*Def);
	if (!Wallet->CanAfford(Price)) { SetFeedback(FString::Printf(TEXT("Zen insuficiente: %s custa %d Zen."), *Def->DisplayName.ToString(), Price), true); RebuildDynamic(); return false; }
	if (!Wallet->TryDebit(Price)) { SetFeedback(TEXT("Falha ao debitar Zen."), true); RebuildDynamic(); return false; }
	const FAoaInvResult R = Inventory->TryAdd(DefId, 1, -1, -1);
	if (!R.bSuccess)
	{
		Wallet->TryCredit(Price);
		SetFeedback(FString::Printf(TEXT("Inventario cheio: compra de %s cancelada."), *Def->DisplayName.ToString()), true);
		RebuildDynamic(); return false;
	}
	Info = FString::Printf(TEXT("%s - %s | Preco: %d Zen"), *Def->DisplayName.ToString(), Def->IsEquippable() ? TEXT("Equipavel") : TEXT("Consumivel"), Price);
	SetFeedback(FString::Printf(TEXT("Comprado: %s por %d Zen (saldo %lld)."), *Def->DisplayName.ToString(), Price, Wallet->GetBalance()), false);
	RebuildDynamic(); return true;
}

void UAoaClassicShopWidget::DevSetCategory(int32 NewCat) { Category = FMath::Clamp(NewCat, 0, 3); Page = 0; RebuildDynamic(); }
void UAoaClassicShopWidget::DevNextPage() { Page++; RebuildDynamic(); }
void UAoaClassicShopWidget::DevPrevPage() { Page = FMath::Max(0, Page - 1); RebuildDynamic(); }
bool UAoaClassicShopWidget::DevBuyDefinition(const FString& DefinitionId) { return BuyInternal(FName(*DefinitionId)); }
void UAoaClassicShopWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }

FReply UAoaClassicShopWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::X || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
