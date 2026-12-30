#include "UI/AoaTradeWidget.h"
#include "Character/AoaCharacter.h"
#include "Trade/AoaTradeComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemPreviewSubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/Overlay.h"
#include "Components/OverlaySlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UI/AoaPreviewSlotButton.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace
{
	const FLinearColor KTrText(0.90f, 0.88f, 0.82f, 1.f);
	const FLinearColor KTrLabel(0.72f, 0.68f, 0.58f, 1.f);
	const FLinearColor KTrGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KTrOk(0.45f, 0.90f, 0.50f, 1.f);
	const FLinearColor KTrErr(1.0f, 0.62f, 0.28f, 1.f);
}

UTexture2D* UAoaTradeWidget::LoadArt(const TCHAR* AssetName)
{
	FString An(AssetName);
	FString Path;
	if (An.StartsWith(TEXT("HD:")))
	{
		const FString Name = FString::Printf(TEXT("T_HD_%s"), *An.RightChop(3));
		Path = FString::Printf(TEXT("/Game/AgeOfAether/UI/OriginalHD/%s.%s"), *Name, *Name);
	}
	else
	{
		Path = FString::Printf(TEXT("/Game/AgeOfAether/UI/BlackSteel/%s.%s"), AssetName, AssetName);
	}
	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path);
	if (Tex) { LoadedTextures.AddUnique(Tex); }
	return Tex;
}

UImage* UAoaTradeWidget::MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadArt(AssetName)) { Img->SetBrushFromTexture(Tex, false); }
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Img);
	S->SetPosition(Pos); S->SetSize(Size);
	return Img;
}

UTextBlock* UAoaTradeWidget::MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Text));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FontSize));
	T->SetVisibility(ESlateVisibility::HitTestInvisible);
	T->SetShadowOffset(FVector2D(1.f, 1.f));
	T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(T);
	S->SetPosition(Pos); S->SetSize(Size);
	return T;
}

UButton* UAoaTradeWidget::MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UTexture2D* Normal = LoadArt(TEXT("HD:ui_btn_normal"));
	UTexture2D* Hover = LoadArt(TEXT("HD:ui_btn_hover"));
	UTexture2D* Pressed = LoadArt(TEXT("HD:ui_btn_pressed"));
	UTexture2D* Disabled = LoadArt(TEXT("HD:ui_btn_disabled"));
	auto MakeBrush = [&Size](UTexture2D* Tex) -> FSlateBrush
	{
		FSlateBrush Br;
		Br.SetResourceObject(Tex);
		Br.ImageSize = Size;
		Br.DrawAs = ESlateBrushDrawType::Image;
		return Br;
	};
	FButtonStyle Style;
	Style.SetNormal(MakeBrush(Normal));
	Style.SetHovered(MakeBrush(Hover));
	Style.SetPressed(MakeBrush(Pressed));
	Style.SetDisabled(MakeBrush(Disabled));
	Style.SetNormalPadding(FMargin(0.f));
	Style.SetPressedPadding(FMargin(1.f, 1.f));
	B->SetStyle(Style);
	B->SetBackgroundColor(FLinearColor::White);
	UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Txt->SetText(FText::FromString(Label));
	Txt->SetColorAndOpacity(FSlateColor(KTrText));
	Txt->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 10));
	Txt->SetJustification(ETextJustify::Center);
	B->AddChild(Txt);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
	S->SetPosition(Pos); S->SetSize(Size);
	return B;
}

void UAoaTradeWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("RootScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DesignSize"));
	Design->SetWidthOverride(DesignWidth);
	Design->SetHeightOverride(DesignHeight);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	Design->AddChild(RootCanvas);

	auto MakeOpaque = [this](const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Color);
		B->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
		S->SetPosition(Pos); S->SetSize(Size);
	};
	auto MakeBorderedPanel = [&MakeOpaque](const FVector2D& Pos, const FVector2D& Size)
	{
		MakeOpaque(Pos, Size, FLinearColor(0.52f, 0.39f, 0.18f, 1.f));
		MakeOpaque(Pos + FVector2D(3.f, 3.f), Size - FVector2D(6.f, 6.f), FLinearColor(0.045f, 0.040f, 0.034f, 1.f));
	};

	MakeOpaque(FVector2D(8.f, 8.f), FVector2D(1024.f, 704.f), FLinearColor(0.032f, 0.029f, 0.025f, 1.f));
	MakeArtImage(TEXT("HD:ui_dialog_frame"), FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight));
	TitleText = MakeLabel(TEXT("TROCA SEGURA (LOCAL)"), FVector2D(44.f, 22.f), FVector2D(700.f, 40.f), KTrGold, 24, true);
	MakeLabel(TEXT("Confirmacao bilateral | qualquer alteracao na oferta reseta as confirmacoes | parceiro local sintetico"), FVector2D(44.f, 66.f), FVector2D(950.f, 26.f), KTrLabel, 12);

	// ---- minha oferta (com ate 4 previas 3D de itens ofertados)
	MakeBorderedPanel(FVector2D(36.f, 96.f), FVector2D(470.f, 392.f));
	MakeLabel(TEXT("MINHA OFERTA"), FVector2D(52.f, 106.f), FVector2D(300.f, 26.f), KTrGold, 17, true);
	for (int32 j = 0; j < 4; ++j)
	{
		const FVector2D Pos(52.f + j * 78.f, 138.f);
		MakeArtImage(TEXT("HD:inv_slot_normal"), Pos, FVector2D(68.f, 68.f));
		UAoaPreviewSlotButton* Btn = AoaPreviewUi::MakeTransparentButton(WidgetTree, FVector2D(68.f, 68.f));
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Img->SetVisibility(ESlateVisibility::Collapsed);
		if (Btn)
		{
			UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UOverlaySlot* IS = O->AddChildToOverlay(Img);
			IS->SetHorizontalAlignment(HAlign_Fill); IS->SetVerticalAlignment(VAlign_Fill);
			Btn->AddChild(O);
			if (UButtonSlot* BS = Cast<UButtonSlot>(Btn->GetContentSlot()))
			{
				BS->SetPadding(FMargin(0.f)); BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill);
			}
			Btn->OnPreviewHovered.BindLambda([this, j]() { OnPreviewHovered(true, j); });
			Btn->OnPreviewUnhovered.BindLambda([this, j]() { OnPreviewUnhovered(true, j); });
			Btn->OnPreviewClicked.BindLambda([this, j]() { OnPreviewClicked(true, j); });
			UCanvasPanelSlot* PS = RootCanvas->AddChildToCanvas(Btn);
			PS->SetPosition(Pos + FVector2D(4.f, 4.f));
			PS->SetSize(FVector2D(60.f, 60.f));
			PreviewButtons.Add(Btn);
		}
		MyPreviewImages.Add(Img);
	}
	MyOfferText = MakeLabel(TEXT(""), FVector2D(52.f, 224.f), FVector2D(438.f, 168.f), KTrText, 13);
	MyOfferText->SetAutoWrapText(true);
	MyStatusText = MakeLabel(TEXT(""), FVector2D(52.f, 402.f), FVector2D(438.f, 40.f), KTrLabel, 13, true);
	UButton* BOfferItem = MakeArtButton(TEXT("Oferecer 1o item"), FVector2D(48.f, 446.f), FVector2D(150.f, 40.f));
	BOfferItem->OnClicked.AddDynamic(this, &UAoaTradeWidget::OnOfferItem);
	UButton* BOfferGold = MakeArtButton(TEXT("Oferecer 50 ouro"), FVector2D(206.f, 446.f), FVector2D(150.f, 40.f));
	BOfferGold->OnClicked.AddDynamic(this, &UAoaTradeWidget::OnOfferGold);
	UButton* BClear = MakeArtButton(TEXT("Limpar"), FVector2D(364.f, 446.f), FVector2D(128.f, 40.f));
	BClear->OnClicked.AddDynamic(this, &UAoaTradeWidget::OnClearOffer);
	UButton* BConfirmMine = MakeArtButton(TEXT("Confirmar minha oferta"), FVector2D(48.f, 500.f), FVector2D(440.f, 50.f));
	BConfirmMine->OnClicked.AddDynamic(this, &UAoaTradeWidget::OnConfirmMine);

	// ---- oferta do parceiro (com ate 4 previas 3D)
	MakeBorderedPanel(FVector2D(534.f, 96.f), FVector2D(470.f, 392.f));
	MakeLabel(TEXT("OFERTA DO PARCEIRO"), FVector2D(550.f, 106.f), FVector2D(360.f, 26.f), KTrGold, 17, true);
	for (int32 j = 0; j < 4; ++j)
	{
		const FVector2D Pos(550.f + j * 78.f, 138.f);
		MakeArtImage(TEXT("HD:inv_slot_normal"), Pos, FVector2D(68.f, 68.f));
		UAoaPreviewSlotButton* Btn = AoaPreviewUi::MakeTransparentButton(WidgetTree, FVector2D(68.f, 68.f));
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Img->SetVisibility(ESlateVisibility::Collapsed);
		if (Btn)
		{
			UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UOverlaySlot* IS = O->AddChildToOverlay(Img);
			IS->SetHorizontalAlignment(HAlign_Fill); IS->SetVerticalAlignment(VAlign_Fill);
			Btn->AddChild(O);
			if (UButtonSlot* BS = Cast<UButtonSlot>(Btn->GetContentSlot()))
			{
				BS->SetPadding(FMargin(0.f)); BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill);
			}
			Btn->OnPreviewHovered.BindLambda([this, j]() { OnPreviewHovered(false, j); });
			Btn->OnPreviewUnhovered.BindLambda([this, j]() { OnPreviewUnhovered(false, j); });
			Btn->OnPreviewClicked.BindLambda([this, j]() { OnPreviewClicked(false, j); });
			UCanvasPanelSlot* PS = RootCanvas->AddChildToCanvas(Btn);
			PS->SetPosition(Pos + FVector2D(4.f, 4.f));
			PS->SetSize(FVector2D(60.f, 60.f));
			PreviewButtons.Add(Btn);
		}
		PartnerPreviewImages.Add(Img);
	}
	PartnerOfferText = MakeLabel(TEXT(""), FVector2D(550.f, 224.f), FVector2D(438.f, 168.f), KTrText, 13);
	PartnerOfferText->SetAutoWrapText(true);
	PartnerStatusText = MakeLabel(TEXT(""), FVector2D(550.f, 402.f), FVector2D(438.f, 40.f), KTrLabel, 13, true);
	UButton* BConfirmPartner = MakeArtButton(TEXT("Confirmar parceiro (local)"), FVector2D(550.f, 500.f), FVector2D(440.f, 50.f));
	BConfirmPartner->OnClicked.AddDynamic(this, &UAoaTradeWidget::OnConfirmPartner);

	ItemInfoText = MakeLabel(TEXT(""), FVector2D(44.f, 542.f), FVector2D(980.f, 52.f), KTrGold, 10, true);
	ItemInfoText->SetAutoWrapText(true);
	HistoryText = MakeLabel(TEXT(""), FVector2D(44.f, 600.f), FVector2D(700.f, 26.f), KTrLabel, 11);
	FeedbackText = MakeLabel(TEXT(""), FVector2D(44.f, 628.f), FVector2D(720.f, 44.f), KTrLabel, 13, true);
	FeedbackText->SetAutoWrapText(true);
	UButton* BCancel = MakeArtButton(TEXT("Cancelar"), FVector2D(768.f, 646.f), FVector2D(124.f, 42.f));
	BCancel->OnClicked.AddDynamic(this, &UAoaTradeWidget::OnCancelTrade);
	UButton* BClose = MakeArtButton(TEXT("Fechar (T)"), FVector2D(900.f, 646.f), FVector2D(108.f, 42.f));
	BClose->OnClicked.AddDynamic(this, &UAoaTradeWidget::OnCloseClicked);

	bBuilt = true;
}

void UAoaTradeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaTradeWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	BuildTree();
	RefreshFromModel();
}

FReply UAoaTradeWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::T) { OnCloseClicked(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaTradeWidget::SetContext(AAoaCharacter* InOwner)
{
	BuildTree();
	OwnerCharacter = InOwner;
	Trade = InOwner ? InOwner->GetTrade() : nullptr;
	RefreshFromModel();
	bPostShowRefresh = true; PostShowRefreshTicks = 0;
}

void UAoaTradeWidget::SetFeedback(bool bSuccess, const FString& Message)
{
	FeedbackString = FString::Printf(TEXT("%s: %s"), bSuccess ? TEXT("OK") : TEXT("Falha"), *Message);
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(FeedbackString));
		FeedbackText->SetColorAndOpacity(FSlateColor(bSuccess ? KTrOk : KTrErr));
	}
}

void UAoaTradeWidget::Report(const FAoaSecureTradeResult& R)
{
	SetFeedback(R.bSuccess, R.Detail);
	RefreshFromModel();
}

void UAoaTradeWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !RootCanvas || !Trade) { return; }
	ReleaseTradePreviews();
	const FAoaSecureTradeView V = Trade->GetView();
	if (TitleText)
	{
		TitleText->SetText(FText::FromString(V.State == EAoaSecureTradeState::Open
			? FString::Printf(TEXT("TROCA SEGURA (LOCAL) - %s"), *V.PartnerName.ToUpper())
			: FString(TEXT("TROCA SEGURA (LOCAL) - SEM SESSAO ABERTA"))));
	}
	if (MyOfferText)
	{
		FString S = TEXT("Itens ofertados:\n");
		if (V.MyItems.Num() == 0) { S += TEXT("  (nenhum item)\n"); }
		for (const FAoaSecureTradeOfferItem& O : V.MyItems) { S += FString::Printf(TEXT("  - %s x%d\n"), *UAoaTradeComponent::ItemDisplayName(O.DefinitionId), O.Quantity); }
		S += FString::Printf(TEXT("\nOuro ofertado: %lld\nCarteira disponivel: %lld ouro"), V.MyGold, V.MyWalletBalance);
		MyOfferText->SetText(FText::FromString(S));
	}
	if (MyStatusText)
	{
		MyStatusText->SetText(FText::FromString(V.bMyConfirmed ? TEXT("MINHA OFERTA: CONFIRMADA") : TEXT("MINHA OFERTA: aguardando confirmacao")));
		MyStatusText->SetColorAndOpacity(FSlateColor(V.bMyConfirmed ? KTrOk : KTrLabel));
	}
	if (PartnerOfferText)
	{
		FString S = FString::Printf(TEXT("Parceiro: %s\nItens oferecidos:\n"), V.PartnerName.IsEmpty() ? TEXT("(nenhum)") : *V.PartnerName);
		if (V.PartnerItems.Num() == 0) { S += TEXT("  (nenhum item)\n"); }
		for (const FAoaSecurePartnerItem& P : V.PartnerItems) { S += FString::Printf(TEXT("  - %s x%d\n"), *UAoaTradeComponent::ItemDisplayName(P.DefinitionId), P.Quantity); }
		S += FString::Printf(TEXT("\nOuro oferecido: %lld\nParceiro possui: %lld ouro e %d item(ns)"), V.PartnerGold, V.PartnerHoldingsGold, V.PartnerHoldings.Num());
		PartnerOfferText->SetText(FText::FromString(S));
	}
	if (PartnerStatusText)
	{
		PartnerStatusText->SetText(FText::FromString(V.bPartnerConfirmed ? TEXT("PARCEIRO: CONFIRMADO") : TEXT("PARCEIRO: aguardando confirmacao")));
		PartnerStatusText->SetColorAndOpacity(FSlateColor(V.bPartnerConfirmed ? KTrOk : KTrLabel));
	}
	if (HistoryText)
	{
		HistoryText->SetText(FText::FromString(FString::Printf(TEXT("Trocas concluidas nesta sessao: %d   |   Ultimo resultado: %s"), V.HistoryCount, UAoaTradeComponent::CodeName(V.LastCode))));
	}

	// Previas 3D dos itens ofertados (minha oferta e oferta do parceiro; ate 4 por lado).
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	MyBindings.Reset(); MyBindings.SetNum(4);
	PartnerBindings.Reset(); PartnerBindings.SetNum(4);
	MyKeys.Reset(); MyKeys.SetNum(4);
	PartnerKeys.Reset(); PartnerKeys.SetNum(4);
	MyHasItem.Reset(); MyHasItem.Init(false, 4);
	PartnerHasItem.Reset(); PartnerHasItem.Init(false, 4);
	MyShowingDynamic.Reset(); MyShowingDynamic.Init(false, 4);
	PartnerShowingDynamic.Reset(); PartnerShowingDynamic.Init(false, 4);
	for (int32 j = 0; j < 4; ++j)
	{
		const FAoaItemDefinition* MyDef = (j < V.MyItems.Num()) ? FAoaItemRegistry::Find(V.MyItems[j].DefinitionId) : nullptr;
		if (MyDef && MyPreviewImages.IsValidIndex(j) && MyPreviewImages[j])
		{
			MyHasItem[j] = true;
			MyKeys[j] = AoaPreviewUi::MakeKey(*MyDef, 1, 1);
			AoaPreviewUi::Bind(MyPreviewImages[j], *MyDef, 1, 1, Sub, this, PreviewMIDs, MyBindings[j]);
			MyPreviewImages[j]->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (MyPreviewImages.IsValidIndex(j) && MyPreviewImages[j]) { MyPreviewImages[j]->SetVisibility(ESlateVisibility::Collapsed); }

		const FAoaItemDefinition* PartnerDef = (j < V.PartnerItems.Num()) ? FAoaItemRegistry::Find(V.PartnerItems[j].DefinitionId) : nullptr;
		if (PartnerDef && PartnerPreviewImages.IsValidIndex(j) && PartnerPreviewImages[j])
		{
			PartnerHasItem[j] = true;
			PartnerKeys[j] = AoaPreviewUi::MakeKey(*PartnerDef, 1, 1);
			AoaPreviewUi::Bind(PartnerPreviewImages[j], *PartnerDef, 1, 1, Sub, this, PreviewMIDs, PartnerBindings[j]);
			PartnerPreviewImages[j]->SetVisibility(ESlateVisibility::HitTestInvisible);
		}
		else if (PartnerPreviewImages.IsValidIndex(j) && PartnerPreviewImages[j]) { PartnerPreviewImages[j]->SetVisibility(ESlateVisibility::Collapsed); }
	}

	bool bSelectedStillOffered = false;
	if (bHasSelected && !SelectedDefId.IsNone())
	{
		for (const FAoaSecureTradeOfferItem& O : V.MyItems) { if (O.DefinitionId == SelectedDefId) { bSelectedStillOffered = true; break; } }
		for (const FAoaSecurePartnerItem& P : V.PartnerItems) { if (P.DefinitionId == SelectedDefId) { bSelectedStillOffered = true; break; } }
	}
	if (!bSelectedStillOffered)
	{
		bHasSelected = false; SelectedDefId = NAME_None; SelectedKey = FAoaItemPreviewKey();
		for (int32 j = 0; j < 4 && !bHasSelected; ++j)
		{
			const FAoaItemDefinition* Def = nullptr;
			if (j < V.MyItems.Num()) { Def = FAoaItemRegistry::Find(V.MyItems[j].DefinitionId); }
			if (!Def && j < V.PartnerItems.Num()) { Def = FAoaItemRegistry::Find(V.PartnerItems[j].DefinitionId); }
			if (Def)
			{
				SelectedDefId = Def->DefinitionId;
				SelectedKey = AoaPreviewUi::MakeKey(*Def, 1, 1);
				bHasSelected = true;
			}
		}
	}
	RefreshItemInfoText(bHoverInfoActive);
}

void UAoaTradeWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	if (bPostShowRefresh && ++PostShowRefreshTicks >= 2)
	{
		bPostShowRefresh = false;
		RefreshFromModel();
	}
	UpdateHoverVisuals();
}

void UAoaTradeWidget::NativeDestruct()
{
	ReleaseTradePreviews();
	Super::NativeDestruct();
}

UAoaItemPreviewSubsystem* UAoaTradeWidget::GetPreviewSubsystem() const
{
	return UAoaItemPreviewSubsystem::Get(OwnerCharacter ? static_cast<const UObject*>(OwnerCharacter) : static_cast<const UObject*>(this));
}

int32 UAoaTradeWidget::GetPreviewSlotCount() const
{
	int32 Count = 0;
	for (bool bHas : MyHasItem) { if (bHas) { ++Count; } }
	for (bool bHas : PartnerHasItem) { if (bHas) { ++Count; } }
	return Count;
}

void UAoaTradeWidget::ReleaseTradePreviews()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && (Sub->IsHoverActive() || Sub->IsReturningToPresentation())) { Sub->ClearHover(Sub->GetHoverKey()); }
	for (FAoaPreviewBinding& B : MyBindings) { AoaPreviewUi::Release(B, Sub); }
	for (FAoaPreviewBinding& B : PartnerBindings) { AoaPreviewUi::Release(B, Sub); }
	MyBindings.Reset(); PartnerBindings.Reset();
	MyKeys.Reset(); PartnerKeys.Reset();
	MyHasItem.Reset(); PartnerHasItem.Reset();
	MyShowingDynamic.Reset(); PartnerShowingDynamic.Reset();
	PreviewMIDs.Reset();
	bHoverInfoActive = false;
}

void UAoaTradeWidget::RefreshItemInfoText(bool bHover)
{
	FString Info;
	const FAoaItemDefinition* Def = nullptr;
	FAoaItemPreviewKey Key;
	if (bHover && bHoverInfoActive)
	{
		Def = FAoaItemRegistry::Find(HoverInfoDefId);
		Key = HoverInfoKey;
	}
	else if (bHasSelected)
	{
		Def = FAoaItemRegistry::Find(SelectedDefId);
		Key = SelectedKey;
	}
	if (Def)
	{
		Info = UAoaItemPreviewSubsystem::FormatItemInfo(*Def, Key);
	}
	SelectedItemInfoString = Info;
	if (ItemInfoText) { ItemInfoText->SetText(FText::FromString(Info)); }
}

void UAoaTradeWidget::OnPreviewHovered(bool bMine, int32 Index)
{
	if (Index < 0 || Index >= 4) { return; }
	TArray<bool>& HasArr = bMine ? MyHasItem : PartnerHasItem;
	TArray<FAoaItemPreviewKey>& KeyArr = bMine ? MyKeys : PartnerKeys;
	TArray<FAoaPreviewBinding>& BindArr = bMine ? MyBindings : PartnerBindings;
	TArray<bool>& DynArr = bMine ? MyShowingDynamic : PartnerShowingDynamic;
	TArray<TObjectPtr<UImage>>& ImgArr = bMine ? MyPreviewImages : PartnerPreviewImages;
	if (!HasArr.IsValidIndex(Index) || !HasArr[Index]) { return; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(KeyArr[Index].DefinitionId);
	if (!Def) { return; }
	bHoverInfoActive = true;
	HoverInfoDefId = Def->DefinitionId;
	HoverInfoKey = KeyArr[Index];
	RefreshItemInfoText(true);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && BindArr.IsValidIndex(Index) && BindArr[Index].bHas3D && ImgArr.IsValidIndex(Index))
	{
		Sub->RequestHover(BindArr[Index].Key);
		DynArr[Index] = AoaPreviewUi::ShowDynamic(ImgArr[Index], BindArr[Index], Sub);
	}
}

void UAoaTradeWidget::OnPreviewUnhovered(bool bMine, int32 Index)
{
	bHoverInfoActive = false;
	RefreshItemInfoText(false);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	TArray<FAoaPreviewBinding>& BindArr = bMine ? MyBindings : PartnerBindings;
	if (Sub && BindArr.IsValidIndex(Index) && BindArr[Index].bHas3D)
	{
		Sub->ClearHover(BindArr[Index].Key);
	}
}

void UAoaTradeWidget::OnPreviewClicked(bool bMine, int32 Index)
{
	if (Index < 0 || Index >= 4) { return; }
	TArray<bool>& HasArr = bMine ? MyHasItem : PartnerHasItem;
	TArray<FAoaItemPreviewKey>& KeyArr = bMine ? MyKeys : PartnerKeys;
	if (!HasArr.IsValidIndex(Index) || !HasArr[Index]) { return; }
	SelectedKey = KeyArr[Index];
	SelectedDefId = SelectedKey.DefinitionId;
	bHasSelected = true;
	if (!bHoverInfoActive) { RefreshItemInfoText(false); }
}

void UAoaTradeWidget::UpdateHoverVisuals()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (!Sub) { return; }
	const bool bAnyDynamic = Sub->IsHoverActive() || Sub->IsReturningToPresentation();
	for (int32 i = 0; i < MyBindings.Num(); ++i)
	{
		if (!MyBindings[i].bHas3D || !MyShowingDynamic.IsValidIndex(i)) { continue; }
		if (!bAnyDynamic)
		{
			if (MyShowingDynamic[i])
			{
				MyShowingDynamic[i] = false;
				if (MyPreviewImages.IsValidIndex(i)) { AoaPreviewUi::ShowStatic(MyPreviewImages[i], MyBindings[i]); }
			}
		}
		else if (MyPreviewImages.IsValidIndex(i))
		{
			AoaPreviewUi::UpdateAfterHover(MyPreviewImages[i], MyBindings[i], Sub, MyShowingDynamic[i]);
		}
	}
	for (int32 i = 0; i < PartnerBindings.Num(); ++i)
	{
		if (!PartnerBindings[i].bHas3D || !PartnerShowingDynamic.IsValidIndex(i)) { continue; }
		if (!bAnyDynamic)
		{
			if (PartnerShowingDynamic[i])
			{
				PartnerShowingDynamic[i] = false;
				if (PartnerPreviewImages.IsValidIndex(i)) { AoaPreviewUi::ShowStatic(PartnerPreviewImages[i], PartnerBindings[i]); }
			}
		}
		else if (PartnerPreviewImages.IsValidIndex(i))
		{
			AoaPreviewUi::UpdateAfterHover(PartnerPreviewImages[i], PartnerBindings[i], Sub, PartnerShowingDynamic[i]);
		}
	}
}

bool UAoaTradeWidget::VerifyLayoutWithinBounds(FString& OutViolation) const
{
	OutViolation.Empty();
	if (!RootCanvas) { OutViolation = TEXT("RootCanvas ausente"); return false; }
	for (UWidget* Child : RootCanvas->GetAllChildren())
	{
		if (!Child) { continue; }
		if (const UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Child->Slot))
		{
			if (PanelSlot->GetAutoSize()) { continue; }
			const FVector2D P = PanelSlot->GetPosition();
			const FVector2D S = PanelSlot->GetSize();
			if (P.X < -0.5 || P.Y < -0.5 || P.X + S.X > DesignWidth + 0.5 || P.Y + S.Y > DesignHeight + 0.5)
			{
				OutViolation = FString::Printf(TEXT("%s fora do design: pos(%.0f,%.0f) size(%.0f,%.0f)"), *Child->GetName(), P.X, P.Y, S.X, S.Y);
				return false;
			}
		}
	}
	return true;
}

void UAoaTradeWidget::OnOfferItem()
{
	if (!Trade || !OwnerCharacter || !OwnerCharacter->GetInventory()) { SetFeedback(false, TEXT("dominio de troca ausente")); return; }
	if (!Trade->IsOpen()) { SetFeedback(false, TEXT("nenhuma troca aberta")); return; }
	const FAoaSecureTradeView V = Trade->GetView();
	const FAoaInventorySnapshot Snap = OwnerCharacter->GetInventory()->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const bool bAlready = V.MyItems.ContainsByPredicate([&Inst](const FAoaSecureTradeOfferItem& O) { return O.InstanceId == Inst.InstanceId; });
		if (bAlready) { continue; }
		Report(Trade->AddMyItem(Inst.InstanceId, 1));
		return;
	}
	SetFeedback(false, TEXT("inventario vazio ou todos os itens ja ofertados"));
}

void UAoaTradeWidget::OnOfferGold()
{
	if (!Trade) { SetFeedback(false, TEXT("dominio de troca ausente")); return; }
	if (!Trade->IsOpen()) { SetFeedback(false, TEXT("nenhuma troca aberta")); return; }
	const FAoaSecureTradeView V = Trade->GetView();
	const int64 Next = FMath::Min(V.MyWalletBalance, V.MyGold + 50);
	if (Next <= V.MyGold) { SetFeedback(false, TEXT("saldo insuficiente para ofertar mais ouro")); return; }
	Report(Trade->SetMyGold(Next));
}

void UAoaTradeWidget::OnClearOffer()
{
	if (!Trade) { return; }
	Report(Trade->ClearMyOffer());
}

void UAoaTradeWidget::OnConfirmMine()
{
	if (!Trade) { return; }
	Report(Trade->ConfirmMyOffer());
}

void UAoaTradeWidget::OnConfirmPartner()
{
	if (!Trade) { return; }
	const FAoaSecureTradeResult R = Trade->ConfirmPartnerOffer();
	Report(R);
	if (R.bCommitted)
	{
		SetFeedback(true, FString::Printf(TEXT("Troca concluida! Carteira: %lld ouro | Itens: %d"), R.MyGoldAfter, R.MyItemsAfter));
	}
}

void UAoaTradeWidget::OnCancelTrade()
{
	if (!Trade) { return; }
	Report(Trade->CancelTrade());
}

void UAoaTradeWidget::OnCloseClicked()
{
	if (Trade && Trade->IsOpen()) { Trade->CancelTrade(); }
	OnCloseRequested.Broadcast();
}
