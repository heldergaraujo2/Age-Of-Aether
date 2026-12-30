#include "UI/AoaMerchantWidget.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemPreviewSubsystem.h"
#include "Economy/AoaMerchantComponent.h"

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
	const FLinearColor KMerchTextColor(0.86f, 0.88f, 0.90f, 1.f);
	const FLinearColor KMerchLabelColor(0.62f, 0.65f, 0.68f, 1.f);
	const FLinearColor KMerchOkColor(0.45f, 0.90f, 0.50f, 1.f);
	const FLinearColor KMerchErrColor(1.0f, 0.62f, 0.28f, 1.f);
	const FLinearColor KMerchGoldColor(0.95f, 0.78f, 0.36f, 1.f);
}

UTexture2D* UAoaMerchantWidget::LoadArt(const TCHAR* AssetName)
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

UImage* UAoaMerchantWidget::MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadArt(AssetName)) { Img->SetBrushFromTexture(Tex, false); }
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Img);
	PanelSlot->SetPosition(Pos);
	PanelSlot->SetSize(Size);
	return Img;
}

UTextBlock* UAoaMerchantWidget::MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Label->SetText(FText::FromString(Text));
	Label->SetColorAndOpacity(FSlateColor(Color));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FontSize));
	Label->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Label);
	PanelSlot->SetPosition(Pos);
	PanelSlot->SetSize(Size);
	return Label;
}

UButton* UAoaMerchantWidget::MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size)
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
	Txt->SetColorAndOpacity(FSlateColor(KMerchTextColor));
	Txt->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 10));
	Txt->SetJustification(ETextJustify::Center);
	B->AddChild(Txt);

	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(B);
	PanelSlot->SetPosition(Pos);
	PanelSlot->SetSize(Size);
	return B;
}

void UAoaMerchantWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("RootScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* DesignSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DesignSize"));
	DesignSize->SetWidthOverride(DesignWidth);
	DesignSize->SetHeightOverride(DesignHeight);
	Scale->AddChild(DesignSize);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	DesignSize->AddChild(RootCanvas);

	// U09.2: janela original HD opaca (OGOCX_HD_UI/ui_shop_frame) com fundo escuro solido garantido
	auto MakeOpaque = [this](const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Color);
		B->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
		S->SetPosition(Pos); S->SetSize(Size);
	};
	auto MakeBorderedPanel = [this, &MakeOpaque](const FVector2D& Pos, const FVector2D& Size)
	{
		MakeOpaque(Pos, Size, FLinearColor(0.52f, 0.39f, 0.18f, 1.f));
		MakeOpaque(Pos + FVector2D(3.f, 3.f), Size - FVector2D(6.f, 6.f), FLinearColor(0.045f, 0.040f, 0.034f, 1.f));
	};

	MakeOpaque(FVector2D(20.f, 20.f), FVector2D(596.f, 672.f), FLinearColor(0.032f, 0.029f, 0.025f, 1.f));
	MakeArtImage(TEXT("HD:ui_shop_frame"), FVector2D(6.f, 6.f), FVector2D(624.f, 704.f));
	TitleText = MakeLabel(TEXT("LOJA - COMERCIANTE"), FVector2D(40.f, 36.f), FVector2D(540.f, 40.f), FLinearColor(0.97f, 0.82f, 0.48f, 1.f), 22, true);

	// painel de carteira opaco com moldura dourada (sem transparencia) - dentro do design 1000x720
	MakeBorderedPanel(FVector2D(642.f, 8.f), FVector2D(350.f, 340.f));
	MakeLabel(TEXT("CARTEIRA"), FVector2D(668.f, 30.f), FVector2D(280.f, 26.f), FLinearColor(0.97f, 0.82f, 0.48f, 1.f), 16, true);
	WalletText = MakeLabel(TEXT("Ouro: 0"), FVector2D(668.f, 68.f), FVector2D(290.f, 36.f), KMerchGoldColor, 22, true);
	StatusText = MakeLabel(TEXT(""), FVector2D(666.f, 122.f), FVector2D(304.f, 200.f), KMerchLabelColor, 16);
	StatusText->SetAutoWrapText(true);
	MakeBorderedPanel(FVector2D(642.f, 360.f), FVector2D(350.f, 344.f));
	MakeLabel(TEXT("ITEM SELECIONADO"), FVector2D(664.f, 368.f), FVector2D(300.f, 22.f), FLinearColor(0.97f, 0.82f, 0.48f, 1.f), 14, true);
	MakeArtImage(TEXT("HD:inv_slot_normal"), FVector2D(660.f, 398.f), FVector2D(124.f, 124.f));
	MakeArtImage(TEXT("HD:inv_preview_frame"), FVector2D(663.f, 401.f), FVector2D(118.f, 118.f));
	SelectedPreviewImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("MerchantSelectedPreview"));
	SelectedPreviewImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	{
		UCanvasPanelSlot* PS = RootCanvas->AddChildToCanvas(SelectedPreviewImage);
		PS->SetPosition(FVector2D(668.f, 406.f));
		PS->SetSize(FVector2D(108.f, 108.f));
	}
	ItemInfoText = MakeLabel(TEXT(""), FVector2D(664.f, 530.f), FVector2D(308.f, 164.f), KMerchTextColor, 11, true);
	ItemInfoText->SetAutoWrapText(true);

	// Linhas de estoque (4 primeiras entradas configuraveis) com previa 3D por item + hover/click.
	const float RowX = 24.f;
	const float RowW = 444.f;
	const float RowH = 66.f;
	const float RowY0 = 352.f;
	for (int32 i = 0; i < 4; ++i)
	{
		const float Y = RowY0 + i * 72.f;
		MakeArtImage(TEXT("HD:ui_text_field"), FVector2D(RowX, Y), FVector2D(RowW, RowH));
		MakeArtImage(TEXT("HD:inv_slot_normal"), FVector2D(RowX + 6.f, Y + 6.f), FVector2D(54.f, 54.f));
		UAoaPreviewSlotButton* Btn = AoaPreviewUi::MakeTransparentButton(WidgetTree, FVector2D(54.f, 54.f));
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Icon->SetVisibility(ESlateVisibility::Collapsed);
		if (Btn)
		{
			UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UOverlaySlot* IS = O->AddChildToOverlay(Icon);
			IS->SetHorizontalAlignment(HAlign_Fill); IS->SetVerticalAlignment(VAlign_Fill);
			Btn->AddChild(O);
			if (UButtonSlot* BS = Cast<UButtonSlot>(Btn->GetContentSlot()))
			{
				BS->SetPadding(FMargin(0.f)); BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill);
			}
			Btn->OnPreviewHovered.BindLambda([this, i]() { OnRowHovered(i); });
			Btn->OnPreviewUnhovered.BindLambda([this, i]() { OnRowUnhovered(i); });
			Btn->OnPreviewClicked.BindLambda([this, i]() { OnRowClicked(i); });
			UCanvasPanelSlot* PS = RootCanvas->AddChildToCanvas(Btn);
			PS->SetPosition(FVector2D(RowX + 6.f, Y + 6.f));
			PS->SetSize(FVector2D(54.f, 54.f));
			RowButtons.Add(Btn);
		}
		RowPreviewImages.Add(Icon);
		RowIcons.Add(Icon);
		UTextBlock* NameLbl = MakeLabel(TEXT(""), FVector2D(RowX + 68.f, Y + 8.f), FVector2D(360.f, 24.f), KMerchTextColor, 14, true);
		UTextBlock* PriceLbl = MakeLabel(TEXT(""), FVector2D(RowX + 68.f, Y + 34.f), FVector2D(370.f, 24.f), KMerchLabelColor, 12);
		UButton* Buy = MakeArtButton(TEXT("Comprar"), FVector2D(476.f, Y + 10.f), FVector2D(128.f, 46.f));
		switch (i)
		{
		case 0: Buy->OnClicked.AddDynamic(this, &UAoaMerchantWidget::OnBuyRow0); break;
		case 1: Buy->OnClicked.AddDynamic(this, &UAoaMerchantWidget::OnBuyRow1); break;
		case 2: Buy->OnClicked.AddDynamic(this, &UAoaMerchantWidget::OnBuyRow2); break;
		default: Buy->OnClicked.AddDynamic(this, &UAoaMerchantWidget::OnBuyRow3); break;
		}
		RowNameTexts.Add(NameLbl);
		RowPriceTexts.Add(PriceLbl);
	}

	ButtonSell = MakeArtButton(TEXT("Vender 1o item"), FVector2D(24.f, 650.f), FVector2D(168.f, 44.f));
	ButtonSell->OnClicked.AddDynamic(this, &UAoaMerchantWidget::OnSellFirst);
	FeedbackText = MakeLabel(TEXT(""), FVector2D(198.f, 655.f), FVector2D(300.f, 30.f), KMerchLabelColor, 13, true);
	ButtonClose = MakeArtButton(TEXT("Fechar"), FVector2D(504.f, 650.f), FVector2D(100.f, 44.f));
	ButtonClose->OnClicked.AddDynamic(this, &UAoaMerchantWidget::OnCloseClicked);

	bBuilt = true;
}

void UAoaMerchantWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaMerchantWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	BuildTree();
	RefreshFromModel();
}

FReply UAoaMerchantWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::L)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaMerchantWidget::SetContext(AAoaCharacter* InOwner, UAoaMerchantComponent* InMerchant, UAoaWalletComponent* InWallet, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment)
{
	BuildTree();
	if (Merchant) { Merchant->OnMerchantChanged.RemoveAll(this); }
	OwnerCharacter = InOwner;
	Merchant = InMerchant;
	Wallet = InWallet;
	Inventory = InInventory;
	Equipment = InEquipment;
	if (Merchant) { Merchant->OnMerchantChanged.AddUObject(this, &UAoaMerchantWidget::RefreshFromModel); }
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); Inventory->OnInventoryChanged.AddUObject(this, &UAoaMerchantWidget::RefreshFromModel); }
	RefreshFromModel();
	bPostShowRefresh = true; PostShowRefreshTicks = 0;
	// carteira e apresentada via RefreshFromModel apos cada transacao (delegado de saldo nao decide nada aqui)
}

void UAoaMerchantWidget::SetFeedback(bool bSuccess, const FString& Message)
{
	FeedbackString = FString::Printf(TEXT("%s: %s"), bSuccess ? TEXT("OK") : TEXT("Falha"), *Message);
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(FeedbackString));
		FeedbackText->SetColorAndOpacity(FSlateColor(bSuccess ? KMerchOkColor : KMerchErrColor));
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U06]: loja feedback %s"), *FeedbackString);
}

void UAoaMerchantWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !Merchant || !RootCanvas) { return; }

	ReleaseRowPreviews();
	if (WalletText && Wallet) { WalletText->SetText(FText::FromString(FString::Printf(TEXT("Ouro: %lld"), Wallet->GetBalance()))); }
	if (TitleText) { TitleText->SetText(FText::FromString(FString::Printf(TEXT("LOJA - %s"), *Merchant->MerchantName.ToUpper()))); }
	if (StatusText)
	{
		const int32 Items = Inventory ? Inventory->GetInstanceCount() : 0;
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("Itens no inventario: %d\nVendas ao comerciante creditam ouro\nna carteira (precos do dominio)."), Items)));
	}

	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	RowBindings.Reset(); RowBindings.SetNum(4);
	RowKeys.Reset(); RowKeys.SetNum(4);
	RowHasPreview.Reset(); RowHasPreview.Init(false, 4);
	RowShowingDynamic.Reset(); RowShowingDynamic.Init(false, 4);
	for (int32 i = 0; i < RowNameTexts.Num(); ++i)
	{
		if (i < Merchant->Stock.Num())
		{
			const FAoaMerchantStockEntry& E = Merchant->Stock[i];
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(E.DefinitionId);
			const FString Name = Def ? Def->DisplayName.ToString() : E.DefinitionId.ToString();
			RowNameTexts[i]->SetText(FText::FromString(Name));
			RowPriceTexts[i]->SetText(FText::FromString(FString::Printf(TEXT("Compra: %d ouro  |  Venda: %d ouro  |  Estoque: %d%s"),
				E.Price, E.SellPrice, E.Stock, E.Stock <= 0 ? TEXT("  (ESGOTADO)") : TEXT(""))));
			if (Def && RowPreviewImages.IsValidIndex(i) && RowPreviewImages[i])
			{
				RowHasPreview[i] = true;
				RowKeys[i] = AoaPreviewUi::MakeKey(*Def, 1, 1);
				AoaPreviewUi::Bind(RowPreviewImages[i], *Def, 1, 1, Sub, this, PreviewMIDs, RowBindings[i]);
				RowPreviewImages[i]->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			else if (RowPreviewImages.IsValidIndex(i) && RowPreviewImages[i])
			{
				RowPreviewImages[i]->SetVisibility(ESlateVisibility::Collapsed);
			}
		}
		else
		{
			RowNameTexts[i]->SetText(FText::FromString(TEXT("(sem entrada)")));
			RowPriceTexts[i]->SetText(FText::FromString(TEXT("-")));
			if (RowPreviewImages.IsValidIndex(i) && RowPreviewImages[i]) { RowPreviewImages[i]->SetVisibility(ESlateVisibility::Collapsed); }
		}
	}

	// Selecao persiste se a definicao ainda estiver no catalogo; senao seleciona a primeira linha valida.
	bool bStillInStock = false;
	if (bHasSelected && !SelectedDefId.IsNone())
	{
		for (const FAoaMerchantStockEntry& E : Merchant->Stock)
		{
			if (E.DefinitionId == SelectedDefId) { bStillInStock = true; break; }
		}
	}
	if (!bStillInStock)
	{
		bHasSelected = false; SelectedDefId = NAME_None; SelectedKey = FAoaItemPreviewKey(); SelectedRow = 0;
		for (int32 i = 0; i < Merchant->Stock.Num() && i < 4; ++i)
		{
			if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Merchant->Stock[i].DefinitionId))
			{
				SelectedRow = i; SelectedDefId = Def->DefinitionId;
				SelectedKey = AoaPreviewUi::MakeKey(*Def, 4, 3);
				bHasSelected = true;
				break;
			}
		}
	}
	RefreshSelectedPreview();
	if (!bHoverInfoActive) { RefreshItemInfoText(false); }
}

void UAoaMerchantWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	if (bPostShowRefresh && ++PostShowRefreshTicks >= 2)
	{
		bPostShowRefresh = false;
		RefreshFromModel();
	}
	UpdateHoverVisuals();
}

void UAoaMerchantWidget::NativeDestruct()
{
	if (Merchant) { Merchant->OnMerchantChanged.RemoveAll(this); }
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	ReleaseRowPreviews();
	Super::NativeDestruct();
}

UAoaItemPreviewSubsystem* UAoaMerchantWidget::GetPreviewSubsystem() const
{
	return UAoaItemPreviewSubsystem::Get(OwnerCharacter ? static_cast<const UObject*>(OwnerCharacter) : static_cast<const UObject*>(this));
}

void UAoaMerchantWidget::ReleaseRowPreviews()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && (Sub->IsHoverActive() || Sub->IsReturningToPresentation())) { Sub->ClearHover(Sub->GetHoverKey()); }
	for (FAoaPreviewBinding& B : RowBindings) { AoaPreviewUi::Release(B, Sub); }
	RowBindings.Reset(); RowKeys.Reset(); RowHasPreview.Reset(); RowShowingDynamic.Reset();
	AoaPreviewUi::Release(SelectedBinding, Sub);
	PreviewMIDs.Reset();
	bHoverInfoActive = false;
}

void UAoaMerchantWidget::RefreshSelectedPreview()
{
	if (!SelectedPreviewImage) { return; }
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	AoaPreviewUi::Release(SelectedBinding, Sub);
	const FAoaItemDefinition* Def = (bHasSelected && !SelectedDefId.IsNone()) ? FAoaItemRegistry::Find(SelectedDefId) : nullptr;
	if (Def)
	{
		AoaPreviewUi::Bind(SelectedPreviewImage, *Def, 4, 3, Sub, this, PreviewMIDs, SelectedBinding);
	}
	else
	{
		SelectedPreviewImage->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UAoaMerchantWidget::RefreshItemInfoText(bool bHover)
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
		if (Merchant)
		{
			const int32 Price = Merchant->GetBuyPrice(Def->DefinitionId);
			const int32 Sell = Merchant->GetSellPrice(Def->DefinitionId);
			const int32 StockCount = Merchant->GetStock(Def->DefinitionId);
			if (Price > 0) { Info += FString::Printf(TEXT("\nCompra %d | Venda %d | Estoque %d"), Price, Sell, StockCount); }
			else { Info += TEXT("\nSem estoque neste comerciante"); }
		}
	}
	SelectedItemInfoString = Info;
	if (ItemInfoText) { ItemInfoText->SetText(FText::FromString(Info)); }
}

void UAoaMerchantWidget::OnRowHovered(int32 RowIndex)
{
	if (!Merchant || !Merchant->Stock.IsValidIndex(RowIndex) || !RowHasPreview.IsValidIndex(RowIndex) || !RowHasPreview[RowIndex]) { return; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Merchant->Stock[RowIndex].DefinitionId);
	if (!Def) { return; }
	bHoverInfoActive = true;
	HoverInfoDefId = Def->DefinitionId;
	HoverInfoKey = RowKeys[RowIndex];
	RefreshItemInfoText(true);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && RowBindings.IsValidIndex(RowIndex) && RowBindings[RowIndex].bHas3D && RowPreviewImages.IsValidIndex(RowIndex))
	{
		Sub->RequestHover(RowBindings[RowIndex].Key);
		RowShowingDynamic[RowIndex] = AoaPreviewUi::ShowDynamic(RowPreviewImages[RowIndex], RowBindings[RowIndex], Sub);
	}
}

void UAoaMerchantWidget::OnRowUnhovered(int32 RowIndex)
{
	bHoverInfoActive = false;
	RefreshItemInfoText(false);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && RowBindings.IsValidIndex(RowIndex) && RowBindings[RowIndex].bHas3D)
	{
		Sub->ClearHover(RowBindings[RowIndex].Key);
	}
}

void UAoaMerchantWidget::OnRowClicked(int32 RowIndex)
{
	if (!Merchant || !Merchant->Stock.IsValidIndex(RowIndex)) { return; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Merchant->Stock[RowIndex].DefinitionId);
	if (!Def) { return; }
	SelectedRow = RowIndex;
	SelectedDefId = Def->DefinitionId;
	SelectedKey = AoaPreviewUi::MakeKey(*Def, 4, 3);
	bHasSelected = true;
	RefreshSelectedPreview();
	if (!bHoverInfoActive) { RefreshItemInfoText(false); }
}

void UAoaMerchantWidget::UpdateHoverVisuals()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (!Sub) { return; }
	const bool bAnyDynamic = Sub->IsHoverActive() || Sub->IsReturningToPresentation();
	for (int32 i = 0; i < RowBindings.Num(); ++i)
	{
		if (!RowBindings[i].bHas3D || !RowShowingDynamic.IsValidIndex(i)) { continue; }
		if (!bAnyDynamic)
		{
			if (RowShowingDynamic[i])
			{
				RowShowingDynamic[i] = false;
				if (RowPreviewImages.IsValidIndex(i)) { AoaPreviewUi::ShowStatic(RowPreviewImages[i], RowBindings[i]); }
			}
		}
		else if (RowPreviewImages.IsValidIndex(i))
		{
			AoaPreviewUi::UpdateAfterHover(RowPreviewImages[i], RowBindings[i], Sub, RowShowingDynamic[i]);
		}
	}
}

bool UAoaMerchantWidget::VerifyLayoutWithinBounds(FString& OutViolation) const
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

void UAoaMerchantWidget::BuyRow(int32 RowIndex)
{
	if (!Merchant || !Wallet || !Inventory) { SetFeedback(false, TEXT("dominio ausente")); return; }
	if (!Merchant->Stock.IsValidIndex(RowIndex)) { SetFeedback(false, TEXT("linha sem entrada de estoque")); return; }
	const FName DefId = Merchant->Stock[RowIndex].DefinitionId;
	const FAoaTradeResult R = Merchant->TryBuy(Wallet, Inventory, DefId, 1);
	SetFeedback(R.bSuccess, R.bSuccess ? FString::Printf(TEXT("comprado %s x1 por %lld ouro (saldo %lld, estoque %d)"), *DefId.ToString(), R.TotalCost, R.WalletBalanceAfter, R.StockAfter) : R.Detail);
	RefreshFromModel();
}

void UAoaMerchantWidget::OnBuyRow0() { BuyRow(0); }
void UAoaMerchantWidget::OnBuyRow1() { BuyRow(1); }
void UAoaMerchantWidget::OnBuyRow2() { BuyRow(2); }
void UAoaMerchantWidget::OnBuyRow3() { BuyRow(3); }

void UAoaMerchantWidget::OnSellFirst()
{
	if (!Merchant || !Wallet || !Inventory) { SetFeedback(false, TEXT("dominio ausente")); return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.Num() == 0) { SetFeedback(false, TEXT("inventario vazio: nada para vender")); RefreshFromModel(); return; }
	// preferencia: primeiro item negociavel com preco de venda definido; senao tenta o primeiro (erro explicito do dominio)
	const FAoaItemInstance* Pick = nullptr;
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (Def && Def->bSellable && Merchant->GetSellPrice(Inst.DefinitionId) > 0) { Pick = &Inst; break; }
	}
	if (!Pick) { Pick = &Snap.Items[0]; }
	const FAoaTradeResult R = Merchant->TrySell(Wallet, Inventory, Equipment, Pick->InstanceId, 1);
	SetFeedback(R.bSuccess, R.bSuccess ? FString::Printf(TEXT("vendido %s x1 por %lld ouro (saldo %lld)"), *Pick->DefinitionId.ToString(), R.TotalCost, R.WalletBalanceAfter) : R.Detail);
	RefreshFromModel();
}

void UAoaMerchantWidget::OnCloseClicked()
{
	OnCloseRequested.Broadcast();
}
