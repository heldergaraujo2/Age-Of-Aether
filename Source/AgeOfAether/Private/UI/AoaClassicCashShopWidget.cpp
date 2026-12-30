#include "UI/AoaClassicCashShopWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "World/AoaCashShopSubsystem.h"
#include "Items/AoaItemTypes.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Input/Events.h"
#include "Input/Reply.h"

namespace
{
	const FLinearColor KCsGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KCsText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KCsLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KCsErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KCsOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KCsX = 230.f, KCsY = 48.f, KCsW = 820.f, KCsH = 628.f;
	const float KGridX = KCsX + 162.f, KGridY = KCsY + 86.f, KCardW = 153.f, KCardH = 114.f, KGap = 6.f;

	/** UE-CP-091: rotulo compacto de duracao (6h/1d/3d/7d/10d/30d). */
	FString CsDurationLabel(int32 Secs)
	{
		if (Secs <= 0) { return FString(); }
		if (Secs % 86400 == 0) { return FString::Printf(TEXT("%dd"), Secs / 86400); }
		if (Secs % 3600 == 0) { return FString::Printf(TEXT("%dh"), Secs / 3600); }
		return FString::Printf(TEXT("%dm"), FMath::Max(1, Secs / 60));
	}
}

void UAoaClassicCashShopWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

UTexture2D* UAoaClassicCashShopWidget::LoadTex(const FString& Path)
{
	if (Path.IsEmpty()) { return nullptr; }
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *Path);
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

void UAoaClassicCashShopWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("CsScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CsDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CsCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KCsX, KCsY), FVector2D(KCsW, KCsH), TEXT("MU Cash Shop  (X)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KCsX + KCsW - 40.f, KCsY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KCsGold);

	// Coluna esquerda: abas e saldo de Cash
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CsDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Saldo Cash"), FVector2D(KCsX + 16.f, KCsY + 168.f), FVector2D(134.f, 18.f), KCsLabel, 9, false, ETextJustify::Center);
	if (UTexture2D* Money = AoaClientUi::LoadLegacy(TEXT("newui_item_money"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Money, FVector2D(KCsX + 16.f, KCsY + 190.f), FVector2D(134.f, 28.f)); }
	CashText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(KCsX + 22.f, KCsY + 195.f), FVector2D(122.f, 18.f), KCsGold, 10, true, ETextJustify::Right);
	HintText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KCsX + 16.f, KCsY + 232.f), FVector2D(134.f, 150.f), KCsLabel, 8, false, ETextJustify::Left, true);

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KGridX, KCsY + 450.f), FVector2D(KCardW * 4.f + 18.f, 30.f), KCsText, 9, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KGridX, KCsY + 484.f), FVector2D(KCardW * 4.f + 18.f, 22.f), KCsOk, 9, false, ETextJustify::Center, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(KGridX + 238.f, KCsY + 514.f), FVector2D(44.f, 30.f), [this]() { OnPrevClicked(); }, TEXT("aba"), 11);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(KGridX + 286.f, KCsY + 520.f), FVector2D(160.f, 18.f), KCsGold, 10, true, ETextJustify::Center);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(KGridX + 450.f, KCsY + 514.f), FVector2D(44.f, 30.f), [this]() { OnNextClicked(); }, TEXT("aba"), 11);
	bBuilt = true;
}

void UAoaClassicCashShopWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	UWorld* W = GetWorld();
	CashSys = W ? W->GetSubsystem<UAoaCashShopSubsystem>() : nullptr;
	if (!bBuilt) { BuildTree(); }
	Tab = 0; Page = 0; Info.Empty(); Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicCashShopWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(190))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCsErr : KCsOk)); }
}

int64 UAoaClassicCashShopWidget::GetCashBalance() const
{
	return CashSys ? CashSys->GetCashBalance() : 0;
}

void UAoaClassicCashShopWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	if (!CashSys)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Cash Shop indisponivel."), FVector2D(KGridX + 20.f, KGridY + 60.f), FVector2D(400.f, 24.f), KCsLabel, 11, false, ETextJustify::Center);
		SummaryString = TEXT("cashshop=null");
		return;
	}
	const TArray<FAoaCashProductInfo> Prods = CashSys->GetProducts();
	const TArray<FAoaCashPackageInfo> Pkgs = CashSys->GetPackages();
	const int32 Total = Tab == 0 ? Prods.Num() : Pkgs.Num();
	const int32 Pages = FMath::Max(1, (Total + PerPage - 1) / PerPage);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, Pages))); }
	// abas
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Produtos (%d)"), Prods.Num()), FVector2D(KCsX + 16.f, KCsY + 84.f), FVector2D(134.f, 36.f), [this]() { DevSetTab(0); }, Tab == 0 ? TEXT("row_active") : TEXT("aba"), 10, Tab == 0 ? KCsGold : KCsText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Pacotes (%d)"), Pkgs.Num()), FVector2D(KCsX + 16.f, KCsY + 124.f), FVector2D(134.f, 36.f), [this]() { DevSetTab(1); }, Tab == 1 ? TEXT("row_active") : TEXT("aba"), 10, Tab == 1 ? KCsGold : KCsText);
	if (HintText) { HintText->SetText(FText::FromString(FString::Printf(TEXT("Moeda: %s\n%d produtos e %d pacotes originais (cashshop.json).\nCompra real: debita Cash e entrega o item mu.<id> no inventario."), *CashSys->GetCoinName(), Prods.Num(), Pkgs.Num()))); }
	if (CashText) { CashText->SetText(FText::AsNumber(CashSys->GetCashBalance())); }

	const int32 Start = Page * PerPage;
	for (int32 i = 0; i < PerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (Idx >= Total) { break; }
		const int32 Col = i % 4, Row = i / 4;
		const FVector2D P0(KGridX + Col * (KCardW + KGap), KGridY + Row * (KCardH + KGap));
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, FVector2D(KCardW, KCardH), FLinearColor(0.035f, 0.035f, 0.045f, 0.94f));
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, FVector2D(KCardW, 1.f), FLinearColor(0.45f, 0.36f, 0.18f, 0.95f));
		const int32 ItemId = Tab == 0 ? Prods[Idx].ItemId : Pkgs[Idx].ItemId;
		const FString Name = Tab == 0 ? Prods[Idx].ItemName : Pkgs[Idx].ItemName;
		const int32 Price = Tab == 0 ? Prods[Idx].CoinValue : Pkgs[Idx].CoinValue;
		const int32 Level = Tab == 0 ? Prods[Idx].ItemLevel : 0;
		const int32 Qty = Tab == 0 ? Prods[Idx].Quantity : 1;
		const int32 Base = Tab == 0 ? Prods[Idx].BaseIndex : Pkgs[Idx].BaseIndex;
		const int32 Main = Tab == 0 ? Prods[Idx].MainIndex : Pkgs[Idx].MainIndex;
		// slot do icone + icone real do item (mu.<ItemId>)
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0 + FVector2D(6.f, 6.f), FVector2D(36.f, 36.f), FLinearColor(0.055f, 0.055f, 0.07f, 0.96f));
		if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(ItemId)))
		{
			if (UTexture2D* Icon = LoadTex(Def->IconTexture))
			{
				UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
				Img->SetBrushFromTexture(Icon, false);
				Img->SetVisibility(ESlateVisibility::HitTestInvisible);
				if (UCanvasPanelSlot* CS = DynamicCanvas->AddChildToCanvas(Img)) { CS->SetPosition(P0 + FVector2D(7.f, 7.f)); CS->SetSize(FVector2D(34.f, 34.f)); }
			}
		}
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Name.Left(16), P0 + FVector2D(46.f, 5.f), FVector2D(KCardW - 50.f, 22.f), KCsGold, 8, true);
		const FString DurLabel = Tab == 0 ? CsDurationLabel(Prods[Idx].DurationSeconds) : FString();
		const FString DurPart = DurLabel.IsEmpty() ? FString() : (TEXT(" | ") + DurLabel);
		const FString HasPropsPart = (Tab == 0 && !CashSys->GetProductEnhancementText(Prods[Idx]).Equals(TEXT("sem_propriedades"))) ? TEXT("*") : TEXT("");
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Tab == 0 ? FString::Printf(TEXT("Nv %d | x%d%s%s"), Level, Qty, *DurPart, *HasPropsPart) : FString::Printf(TEXT("Pacote cat %d | +%d GP | %d itens"), Pkgs[Idx].Category, Pkgs[Idx].BonusGP, Pkgs[Idx].ComponentBase.Num()), P0 + FVector2D(46.f, 28.f), FVector2D(KCardW - 50.f, 16.f), KCsLabel, 7);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%d Cash"), Price), P0 + FVector2D(8.f, 74.f), FVector2D(70.f, 18.f), KCsGold, 9, true);
		if (Tab == 0)
		{
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Comprar"), P0 + FVector2D(78.f, 78.f), FVector2D(69.f, 28.f), [this, Base, Main]() { DevBuyProduct(Base, Main); }, TEXT("aba"), 8, KCsGold);
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0 + FVector2D(2.f, 4.f), FVector2D(KCardW - 4.f, 56.f), [this, Base, Main]()
			{
				FAoaCashProductInfo P;
				if (CashSys && CashSys->FindProduct(Base, Main, P))
				{
					const FString DurLabel = CsDurationLabel(P.DurationSeconds);
					Info = FString::Printf(TEXT("%s | dur %s | %s"), *CashSys->GetProductDetailText(P), DurLabel.IsEmpty() ? TEXT("permanente") : *DurLabel, *CashSys->GetProductEnhancementText(P));
				}
				RebuildDynamic();
			}, TEXT("row"), 1);
		}
		else
		{
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Comprar"), P0 + FVector2D(78.f, 78.f), FVector2D(69.f, 28.f), [this, Base, Main]() { DevBuyPackage(Base, Main); }, TEXT("aba"), 8, KCsGold);
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0 + FVector2D(2.f, 4.f), FVector2D(KCardW - 4.f, 56.f), [this, Base, Main]()
			{
				FAoaCashPackageInfo P;
				if (CashSys && CashSys->FindPackage(Base, Main, P))
				{
					Info = CashSys->GetPackageDetailText(P);
				}
				RebuildDynamic();
			}, TEXT("row"), 1);
		}
	}
	if (Total == 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Nenhum item disponivel nesta aba."), FVector2D(KGridX + 100.f, KGridY + 120.f), FVector2D(400.f, 24.f), KCsLabel, 11, false, ETextJustify::Center);
	}
	if (InfoText) { InfoText->SetText(FText::FromString(Info)); }
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(190))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCsErr : KCsOk)); }
	SummaryString = FString::Printf(TEXT("tab=%d total=%d products=%d packages=%d page=%d/%d cash=%lld feedback=%s"), Tab, Total, Prods.Num(), Pkgs.Num(), Page + 1, Pages, CashSys->GetCashBalance(), *Feedback.Left(120));
}

void UAoaClassicCashShopWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClassicCashShopWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.6f) { TickAccum = 0.f; RefreshFromModel(); }
}

FReply UAoaClassicCashShopWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::X || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClassicCashShopWidget::DevSetTab(int32 NewTab) { Tab = FMath::Clamp(NewTab, 0, 1); Page = 0; Info.Empty(); RebuildDynamic(); }
void UAoaClassicCashShopWidget::DevNextPage() { ++Page; RebuildDynamic(); }
void UAoaClassicCashShopWidget::DevPrevPage() { Page = FMath::Max(0, Page - 1); RebuildDynamic(); }

FString UAoaClassicCashShopWidget::DevBuyProduct(int32 BaseIndex, int32 MainIndex)
{
	if (!CashSys || !OwnerCharacter) { return TEXT("buy=unavailable"); }
	const FString R = CashSys->BuyProduct(BaseIndex, MainIndex, OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("buy=ok")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicCashShopWidget::DevBuyPackage(int32 BaseIndex, int32 MainIndex)
{
	if (!CashSys || !OwnerCharacter) { return TEXT("buy=unavailable"); }
	const FString R = CashSys->BuyPackage(BaseIndex, MainIndex, OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("buy=ok")));
	RefreshFromModel();
	return R;
}

bool UAoaClassicCashShopWidget::DevAddCash(int64 Amount)
{
	if (!CashSys || !CashSys->AddCash(Amount)) { return false; }
	RefreshFromModel();
	return true;
}

void UAoaClassicCashShopWidget::OnTabProductsClicked() { DevSetTab(0); }
void UAoaClassicCashShopWidget::OnTabPackagesClicked() { DevSetTab(1); }
void UAoaClassicCashShopWidget::OnPrevClicked() { DevPrevPage(); }
void UAoaClassicCashShopWidget::OnNextClicked() { DevNextPage(); }
void UAoaClassicCashShopWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
