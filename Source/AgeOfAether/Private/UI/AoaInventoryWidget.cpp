#include "UI/AoaInventoryWidget.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemPreviewSubsystem.h"
#include "Combat/AoaAttributeComponent.h"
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
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInstance.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "UI/AoaPreviewSlotButton.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace
{
	constexpr float GridCell = 52.f;
	constexpr float GridX = 110.f;
	constexpr float GridY = 126.f;

	const FLinearColor KEmptyTint(1.f, 1.f, 1.f, 1.f);
	const FLinearColor KOccupiedTint(0.55f, 0.88f, 1.0f, 1.f);
	const FLinearColor KTextColor(0.94f, 0.91f, 0.84f, 1.f);
	const FLinearColor KLabelColor(0.80f, 0.75f, 0.62f, 1.f);
	const FLinearColor KOkColor(0.45f, 0.90f, 0.50f, 1.f);
	const FLinearColor KErrColor(1.0f, 0.62f, 0.28f, 1.f);
	const FLinearColor KGoldColor(0.95f, 0.78f, 0.36f, 1.f);

	FString ShortItemName(const FAoaItemDefinition& Def)
	{
		FString Name = Def.DisplayName.ToString();
		Name.ReplaceInline(TEXT("Fragmento de "), TEXT("Frag."));
		Name.ReplaceInline(TEXT("Frasco de "), TEXT("Frasco "));
		Name.ReplaceInline(TEXT("Ferramenta "), TEXT("Ferr."));
		Name.ReplaceInline(TEXT("Placa de "), TEXT("Placa "));
		Name.ReplaceInline(TEXT("Reliquia do "), TEXT("Reliq. "));
		Name.ReplaceInline(TEXT("Espada de "), TEXT("Espada "));
		Name.ReplaceInline(TEXT("Escudo de "), TEXT("Escudo "));
		if (Name.Len() > 9) { Name = Name.Left(9); }
		return Name;
	}
}

UTexture2D* UAoaInventoryWidget::LoadArt(const TCHAR* AssetName)
{
	FString An(AssetName);
	FString Path;
	if (An.StartsWith(TEXT("HD:")))
	{
		// U09.2: arte original HD do cliente (Data/Interface/OGOCX_HD_*)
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

UImage* UAoaInventoryWidget::MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadArt(AssetName))
	{
		Img->SetBrushFromTexture(Tex, false);
	}
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Img);
	PanelSlot->SetPosition(Pos);
	PanelSlot->SetSize(Size);
	return Img;
}

UTextBlock* UAoaInventoryWidget::MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold)
{
	UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Label->SetText(FText::FromString(Text));
	Label->SetColorAndOpacity(FSlateColor(Color));
	Label->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FontSize));
	Label->SetJustification(ETextJustify::Left);
	Label->SetAutoWrapText(false);
	Label->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Label);
	PanelSlot->SetPosition(Pos);
	PanelSlot->SetSize(Size);
	return Label;
}

UButton* UAoaInventoryWidget::MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size)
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
	Txt->SetColorAndOpacity(FSlateColor(KTextColor));
	Txt->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 9));
	Txt->SetJustification(ETextJustify::Center);
	B->AddChild(Txt);

	UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(B);
	PanelSlot->SetPosition(Pos);
	PanelSlot->SetSize(Size);
	return B;
}

void UAoaInventoryWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree)
	{
		WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree"));
	}
	if (!WidgetTree || WidgetTree->RootWidget) { return; }

	// Root escalavel: 1280x720 de design, ScaleToFit (sem clipping em viewports menores)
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

	// U09.2: painel de fundo OPACO (antes a moldura tinha centro transparente) + moldura original HD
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

	// painel esquerdo: fundo escuro opaco + moldura original HD
	MakeOpaque(FVector2D(46.f, 26.f), FVector2D(768.f, 644.f), FLinearColor(0.032f, 0.029f, 0.025f, 1.f));
	MakeArtImage(TEXT("HD:inv_frame"), FVector2D(40.f, 20.f), FVector2D(780.f, 656.f));
	MakeOpaque(FVector2D(300.f, 34.f), FVector2D(260.f, 46.f), FLinearColor(0.035f, 0.030f, 0.025f, 0.92f));
	TitleText = MakeLabel(TEXT("Inventario"), FVector2D(300.f, 40.f), FVector2D(260.f, 36.f), FLinearColor(0.97f, 0.82f, 0.48f, 1.f), 20, true);
	TitleText->SetJustification(ETextJustify::Center);

	ButtonClose = MakeArtButton(TEXT("X"), FVector2D(738.f, 26.f), FVector2D(68.f, 62.f));
	if (UTexture2D* CloseTex = LoadArt(TEXT("HD:ui_btn_close")))
	{
		// usa a arte original fechar como fundo do botao (4 estados com o mesmo asset proprio)
		auto Mk = [CloseTex](float W, float H) { FSlateBrush Br; Br.SetResourceObject(CloseTex); Br.ImageSize = FVector2D(W, H); Br.DrawAs = ESlateBrushDrawType::Image; return Br; };
		FButtonStyle S;
		S.SetNormal(Mk(62.f, 56.f)); S.SetHovered(Mk(62.f, 56.f)); S.SetPressed(Mk(62.f, 56.f)); S.SetDisabled(Mk(62.f, 56.f));
		S.SetNormalPadding(FMargin(0.f)); S.SetPressedPadding(FMargin(0.f));
		ButtonClose->SetStyle(S);
	}
	ButtonClose->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnCloseClicked);

	// ---------------- Grade 8x8 = 64 celulas (slot_grade original + rotulo)
	CellImages.Reserve(64);
	CellLabels.Reserve(64);
	for (int32 Row = 0; Row < 8; ++Row)
	{
		for (int32 Col = 0; Col < 8; ++Col)
		{
			UOverlay* Cell = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UImage* Bg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			if (UTexture2D* SlotTex = LoadArt(TEXT("HD:inv_slot_normal")))
			{
				Bg->SetBrushFromTexture(SlotTex, false);
			}
			Bg->SetColorAndOpacity(KEmptyTint);
			UOverlaySlot* BgSlot = Cell->AddChildToOverlay(Bg);
			BgSlot->SetHorizontalAlignment(HAlign_Fill);
			BgSlot->SetVerticalAlignment(VAlign_Fill);

			UTextBlock* Lbl = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Lbl->SetText(FText::GetEmpty());
			Lbl->SetColorAndOpacity(FSlateColor(FLinearColor(0.95f, 0.97f, 1.f, 1.f)));
			Lbl->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 7));
			Lbl->SetJustification(ETextJustify::Center);
			Lbl->SetAutoWrapText(true);
			Lbl->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* LblSlot = Cell->AddChildToOverlay(Lbl);
			LblSlot->SetHorizontalAlignment(HAlign_Center);
			LblSlot->SetVerticalAlignment(VAlign_Center);

			UCanvasPanelSlot* CellSlot = RootCanvas->AddChildToCanvas(Cell);
			CellSlot->SetPosition(FVector2D(GridX + Col * GridCell, GridY + Row * GridCell));
			CellSlot->SetSize(FVector2D(GridCell - 4.f, GridCell - 4.f));
			CellImages.Add(Bg);
			CellLabels.Add(Lbl);
		}
	}

	// ---------------- Botoes de dominio (arte original 4 estados) dentro da moldura
	const FVector2D BtnSize(104.f, 46.f);
	const float BtnY = 562.f;
	ButtonAdd = MakeArtButton(TEXT("Add"), FVector2D(110.f, BtnY), BtnSize);
	UButton* BtnRemove = MakeArtButton(TEXT("Remover"), FVector2D(222.f, BtnY), BtnSize);
	UButton* BtnSplit = MakeArtButton(TEXT("Split"), FVector2D(334.f, BtnY), BtnSize);
	UButton* BtnMerge = MakeArtButton(TEXT("Merge"), FVector2D(446.f, BtnY), BtnSize);
	UButton* BtnMove = MakeArtButton(TEXT("Mover"), FVector2D(558.f, BtnY), BtnSize);
	ButtonEquip = MakeArtButton(TEXT("Equipar"), FVector2D(670.f, BtnY), BtnSize);
	ButtonAdd->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnAddTestItem);
	BtnRemove->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnRemoveOne);
	BtnSplit->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnSplitFirst);
	BtnMerge->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnMergeFirstTwo);
	BtnMove->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnMoveFirst);
	ButtonEquip->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnEquipFirst);

	StatusText = MakeLabel(TEXT("Estado: vazio"), FVector2D(110.f, 610.f), FVector2D(690.f, 22.f), KLabelColor, 11);
	FeedbackText = MakeLabel(TEXT(""), FVector2D(110.f, 634.f), FVector2D(690.f, 28.f), KLabelColor, 12, true);
	FeedbackText->SetAutoWrapText(false);

	// ---------------- Painel direito OPACO com moldura dourada + PREVIEW 3D (RenderTarget) + equipamento
	MakeBorderedPanel(FVector2D(830.f, 20.f), FVector2D(428.f, 676.f));
	MakeLabel(TEXT("EQUIPAMENTO E PREVIEW"), FVector2D(858.f, 36.f), FVector2D(380.f, 30.f), FLinearColor(0.97f, 0.82f, 0.48f, 1.f), 15, true);

	MakeArtImage(TEXT("HD:inv_slot_normal"), FVector2D(866.f, 88.f), FVector2D(364.f, 224.f));
	MakeArtImage(TEXT("HD:inv_preview_frame"), FVector2D(870.f, 92.f), FVector2D(360.f, 219.f));
	PreviewImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("PreviewImage"));
	PreviewImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	{
		UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(PreviewImage);
		PanelSlot->SetPosition(FVector2D(882.f, 98.f));
		PanelSlot->SetSize(FVector2D(336.f, 148.f));
	}
	// Informacoes do item selecionado/sob o mouse (nome, categoria, raridade, atributos reais).
	ItemInfoText = MakeLabel(TEXT(""), FVector2D(882.f, 248.f), FVector2D(336.f, 56.f), KTextColor, 9, true);
	ItemInfoText->SetJustification(ETextJustify::Center);
	ItemInfoText->SetAutoWrapText(true);

	// Consolidacao FASE 4: 8 slots de equipamento (Elmo, Peitoral, Calca, Luvas, Botas, Asas, Arma, Escudo)
	// com arte Black Steel original; o preview 3D acima reflete o estado real (SceneCapture do ator).
	EquipIcons.Reset();
	EquipPreviewImages.Reset();
	EquipButtons.Reset();
	const TCHAR* SlotArt[8] = {
		TEXT("T_BS_Inv_Equipamentos_elmo"), TEXT("T_BS_Inv_Equipamentos_armadura"), TEXT("T_BS_Inv_Equipamentos_calca"),
		TEXT("T_BS_Inv_Equipamentos_luvas"), TEXT("T_BS_Inv_Equipamentos_botas"), TEXT("T_BS_Inv_Equipamentos_asas"),
		TEXT("T_BS_Inv_Equipamentos_espada"), TEXT("T_BS_Inv_Equipamentos_escudo") };
	for (int32 i = 0; i < 8; ++i)
	{
		const int32 Col = i % 4;
		const int32 Row = i / 4;
		const float X = 858.f + Col * 98.f;
		const float Y = 322.f + Row * 72.f;
		MakeArtImage(TEXT("HD:inv_slot_normal"), FVector2D(X, Y), FVector2D(64.f, 64.f));
		UImage* Icon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (UTexture2D* Tex = LoadArt(SlotArt[i]))
		{
			Icon->SetBrushFromTexture(Tex, false);
		}
		Icon->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Icon);
		PanelSlot->SetPosition(FVector2D(X + 4.f, Y + 4.f));
		PanelSlot->SetSize(FVector2D(56.f, 56.f));
		EquipIcons.Add(Icon);

		// Slot com previa 3D real do item equipado + hover/click (area 64x64 dentro do design).
		UAoaPreviewSlotButton* SlotBtn = AoaPreviewUi::MakeTransparentButton(WidgetTree, FVector2D(64.f, 64.f));
		if (SlotBtn)
		{
			UOverlay* SlotOverlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UImage* EqImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			EqImg->SetVisibility(ESlateVisibility::Collapsed);
			UOverlaySlot* ImgSlot = SlotOverlay->AddChildToOverlay(EqImg);
			ImgSlot->SetHorizontalAlignment(HAlign_Fill);
			ImgSlot->SetVerticalAlignment(VAlign_Fill);
			SlotBtn->AddChild(SlotOverlay);
			if (UButtonSlot* BS = Cast<UButtonSlot>(SlotBtn->GetContentSlot()))
			{
				BS->SetPadding(FMargin(0.f));
				BS->SetHorizontalAlignment(HAlign_Fill);
				BS->SetVerticalAlignment(VAlign_Fill);
			}
			SlotBtn->OnPreviewHovered.BindLambda([this, i]() { OnEquipHovered(i); });
			SlotBtn->OnPreviewUnhovered.BindLambda([this, i]() { OnEquipUnhovered(i); });
			SlotBtn->OnPreviewClicked.BindLambda([this, i]() { OnEquipClicked(i); });
			UCanvasPanelSlot* BtnSlot = RootCanvas->AddChildToCanvas(SlotBtn);
			BtnSlot->SetPosition(FVector2D(X, Y));
			BtnSlot->SetSize(FVector2D(64.f, 64.f));
			EquipButtons.Add(SlotBtn);
			EquipPreviewImages.Add(EqImg);
		}
	}
	EquipBindings.SetNum(8);
	EquipKeys.SetNum(8);
	EquipHasItem.Init(false, 8);
	EquipShowingDynamic.Init(false, 8);
	WeaponIcon = EquipIcons.Num() > 6 ? EquipIcons[6] : nullptr;
	ShieldIcon = EquipIcons.Num() > 7 ? EquipIcons[7] : nullptr;

	EquipmentText = MakeLabel(TEXT("Elmo: (vazio)  Peitoral: (vazio)\nCalca: (vazio)  Luvas: (vazio)\nBotas: (vazio)  Asas: (vazio)\nArma: (vazio)  Escudo: (vazio)"),
		FVector2D(858.f, 468.f), FVector2D(392.f, 100.f), KTextColor, 10, true);
	EquipmentText->SetAutoWrapText(true);

	StatsPanelText = MakeLabel(TEXT("ATQ -  DEF -\nHP -  MP -"), FVector2D(858.f, 566.f), FVector2D(392.f, 52.f), KLabelColor, 11);
	StatsPanelText->SetAutoWrapText(true);

	ButtonUnequipW = MakeArtButton(TEXT("Deseq. arma"), FVector2D(858.f, 620.f), FVector2D(94.f, 40.f));
	ButtonUnequipS = MakeArtButton(TEXT("Deseq. escudo"), FVector2D(956.f, 620.f), FVector2D(94.f, 40.f));
	ButtonUnequipArmor = MakeArtButton(TEXT("Deseq. armadura"), FVector2D(1054.f, 620.f), FVector2D(94.f, 40.f));
	ButtonUnequipWings = MakeArtButton(TEXT("Deseq. asas"), FVector2D(1152.f, 620.f), FVector2D(94.f, 40.f));
	ButtonUnequipW->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnUnequipWeapon);
	ButtonUnequipS->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnUnequipShield);
	ButtonUnequipArmor->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnUnequipArmorSet);
	ButtonUnequipWings->OnClicked.AddDynamic(this, &UAoaInventoryWidget::OnUnequipWings);

	bBuilt = true;
}

void UAoaInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaInventoryWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	BuildTree();
	RefreshFromModel();
}

FReply UAoaInventoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::I)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaInventoryWidget::SetContext(AAoaCharacter* InOwner, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment, UAoaMerchantComponent* InMerchant, UAoaWalletComponent* InWallet, UTextureRenderTarget2D* InPreviewRT)
{
	BuildTree();
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	if (Equipment) { Equipment->OnEquipmentChanged.RemoveAll(this); }
	OwnerCharacter = InOwner;
	Inventory = InInventory;
	Equipment = InEquipment;
	Merchant = InMerchant;
	Wallet = InWallet;
	PreviewRT = InPreviewRT;
	if (Inventory) { Inventory->OnInventoryChanged.AddUObject(this, &UAoaInventoryWidget::RefreshFromModel); }
	if (Equipment) { Equipment->OnEquipmentChanged.AddUObject(this, &UAoaInventoryWidget::RefreshFromModel); }
	RefreshFromModel();
	// Re-vincula as previas 3D depois do primeiro paint (widgets criados dinamicamente antes do
	// primeiro frame do Slate nao exibem brush de material ate o refresh seguinte; custo = cache hits).
	bPostShowRefresh = true;
	PostShowRefreshTicks = 0;
}

void UAoaInventoryWidget::SetFeedback(bool bSuccess, const FString& Message)
{
	FeedbackString = FString::Printf(TEXT("%s: %s"), bSuccess ? TEXT("OK") : TEXT("Falha"), *Message);
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(FeedbackString));
		FeedbackText->SetColorAndOpacity(FSlateColor(bSuccess ? KOkColor : KErrColor));
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[R03F]: UI feedback %s"), *FeedbackString);
}

void UAoaInventoryWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !Inventory || !RootCanvas) { return; }

	ReleaseItemPreviews();
	for (int32 i = 0; i < CellImages.Num(); ++i)
	{
		if (CellImages[i]) { CellImages[i]->SetColorAndOpacity(KEmptyTint); }
		if (i < CellLabels.Num() && CellLabels[i]) { CellLabels[i]->SetText(FText::GetEmpty()); }
	}

	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (!Def) { continue; }
		for (int32 DY = 0; DY < Def->HeightCells; ++DY)
		{
			for (int32 DX = 0; DX < Def->WidthCells; ++DX)
			{
				const int32 Idx = (Inst.AnchorY + DY) * 8 + (Inst.AnchorX + DX);
				if (Idx >= 0 && Idx < CellImages.Num() && CellImages[Idx])
				{
					CellImages[Idx]->SetColorAndOpacity(KOccupiedTint);
				}
			}
		}
	}
	RebuildItemVisuals(Snap);

	StatusString = FString::Printf(TEXT("Estado: %d instancias | %d/64 celulas | rev %d"), Snap.Items.Num(), Inventory->GetOccupiedCellCount(), Snap.Revision);
	if (StatusText) { StatusText->SetText(FText::FromString(StatusString)); }

	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	for (int32 i = 0; i < EquipBindings.Num(); ++i) { AoaPreviewUi::Release(EquipBindings[i], Sub); }
	EquipBindings.Reset(); EquipBindings.SetNum(8);
	EquipKeys.Reset(); EquipKeys.SetNum(8);
	EquipHasItem.Reset(); EquipHasItem.Init(false, 8);
	EquipShowingDynamic.Reset(); EquipShowingDynamic.Init(false, 8);

	// Equipamento (aparencia e atributos derivados do estado real): 8 slots com previa 3D.
	{
		const EAoaEquipmentSlot SlotOrder[8] = { EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Pants,
			EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots, EAoaEquipmentSlot::Wings, EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield };
		const TCHAR* SlotNames[8] = { TEXT("Elmo"), TEXT("Peitoral"), TEXT("Calca"), TEXT("Luvas"), TEXT("Botas"), TEXT("Asas"), TEXT("Arma"), TEXT("Escudo") };
		FString Lines[4];
		for (int32 i = 0; i < 8; ++i)
		{
			FAoaEquippedEntry E;
			const bool bHas = Equipment && Equipment->GetEquipped(SlotOrder[i], E);
			const FAoaItemDefinition* Def = bHas ? FAoaItemRegistry::Find(E.DefinitionId) : nullptr;
			const FString ItemName = (bHas && Def) ? ShortItemName(*Def) : FString(TEXT("(vazio)"));
			if (i % 2 == 0) { Lines[i / 2] = FString::Printf(TEXT("%s: %s"), SlotNames[i], *ItemName); }
			else { Lines[i / 2] += FString::Printf(TEXT("  %s: %s"), SlotNames[i], *ItemName); }
			if (Def && EquipPreviewImages.IsValidIndex(i) && EquipPreviewImages[i])
			{
				EquipHasItem[i] = true;
				EquipKeys[i] = AoaPreviewUi::MakeKey(*Def, 1, 1);
				AoaPreviewUi::Bind(EquipPreviewImages[i], *Def, 1, 1, Sub, this, PreviewMIDs, EquipBindings[i]);
				EquipPreviewImages[i]->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
			else if (EquipPreviewImages.IsValidIndex(i) && EquipPreviewImages[i])
			{
				EquipPreviewImages[i]->SetVisibility(ESlateVisibility::Collapsed);
			}
			if (EquipIcons.IsValidIndex(i) && EquipIcons[i]) { EquipIcons[i]->SetRenderOpacity(bHas ? 0.0f : 0.22f); }
		}
		if (EquipmentText)
		{
			EquipmentText->SetText(FText::FromString(FString::Printf(TEXT("%s\n%s\n%s\n%s"), *Lines[0], *Lines[1], *Lines[2], *Lines[3])));
		}
	}
	if (StatsPanelText && OwnerCharacter && OwnerCharacter->GetAttributes())
	{
		const UAoaAttributeComponent* Attr = OwnerCharacter->GetAttributes();
		const FString WalletLine = Wallet ? FString::Printf(TEXT("Ouro: %lld"), Wallet->GetBalance()) : FString(TEXT("Ouro: -"));
		StatsPanelText->SetText(FText::FromString(FString::Printf(TEXT("ATQ %d  DEF %d  NV %d\nHP %d/%d  MP %d/%d\n%s"),
			Attr->GetEffectiveAttack(), Attr->GetEffectiveDefense(), OwnerCharacter->CharacterLevel,
			Attr->GetCurrentHP(), Attr->GetMaxHP(), Attr->GetCurrentMana(), Attr->GetMaxMana(), *WalletLine)));
	}

	// Selecao persiste se o item ainda existir no inventario ou equipamento.
	bool bStillExists = false;
	if (bHasSelected && !SelectedDefId.IsNone())
	{
		for (const FAoaItemInstance& Inst : Snap.Items) { if (Inst.DefinitionId == SelectedDefId) { bStillExists = true; break; } }
		if (!bStillExists && Equipment)
		{
			for (int32 S = 1; S <= 8 && !bStillExists; ++S)
			{
				FAoaEquippedEntry Eq;
				if (Equipment->GetEquipped(static_cast<EAoaEquipmentSlot>(S), Eq) && Eq.DefinitionId == SelectedDefId) { bStillExists = true; }
			}
		}
	}
	if (!bStillExists) { bHasSelected = false; SelectedDefId = NAME_None; SelectedKey = FAoaItemPreviewKey(); }
	if (!bHasSelected)
	{
		for (const FAoaItemInstance& Inst : Snap.Items)
		{
			if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId))
			{
				SelectedKey = AoaPreviewUi::MakeKey(*Def, Def->WidthCells, Def->HeightCells);
				SelectedDefId = Def->DefinitionId;
				bHasSelected = true;
				break;
			}
		}
	}
	RefreshSelectedPreview();
	if (!bHoverInfoActive) { RefreshItemInfoText(false); }
}

void UAoaInventoryWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	if (bPostShowRefresh)
	{
		if (++PostShowRefreshTicks >= 2)
		{
			bPostShowRefresh = false;
			RefreshFromModel();
		}
	}
	UpdateItemHoverVisuals();
}

void UAoaInventoryWidget::NativeDestruct()
{
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	if (Equipment) { Equipment->OnEquipmentChanged.RemoveAll(this); }
	ReleaseItemPreviews();
	Super::NativeDestruct();
}

UAoaItemPreviewSubsystem* UAoaInventoryWidget::GetPreviewSubsystem() const
{
	return UAoaItemPreviewSubsystem::Get(OwnerCharacter ? static_cast<const UObject*>(OwnerCharacter) : static_cast<const UObject*>(this));
}

int32 UAoaInventoryWidget::GetEquippedPreviewSlotCount() const
{
	int32 Count = 0;
	for (bool bHas : EquipHasItem) { if (bHas) { ++Count; } }
	return Count;
}

void UAoaInventoryWidget::DevHoverFirstItem()
{
	for (const FItemVisual& V : GridVisuals)
	{
		if (V.Binding.bHas3D) { OnGridHovered(V.InstanceId); return; }
	}
	if (GridVisuals.Num() > 0) { OnGridHovered(GridVisuals[0].InstanceId); }
}

void UAoaInventoryWidget::DevUnhoverFirstItem()
{
	if (LastGridHoveredId.IsValid()) { OnGridUnhovered(LastGridHoveredId); }
	else if (GridVisuals.Num() > 0) { OnGridUnhovered(GridVisuals[0].InstanceId); }
}

void UAoaInventoryWidget::DevHoverEquipSlot(int32 Index)
{
	OnEquipHovered(Index);
}

void UAoaInventoryWidget::DevUnhoverEquipSlot(int32 Index)
{
	OnEquipUnhovered(Index);
}

void UAoaInventoryWidget::DevSelectEquipSlot(int32 Index)
{
	OnEquipClicked(Index);
}

void UAoaInventoryWidget::DevHoverItemDefinition(FName DefinitionId)
{
	for (const FItemVisual& V : GridVisuals)
	{
		if (V.Key.DefinitionId == DefinitionId && V.Binding.bHas3D) { OnGridHovered(V.InstanceId); return; }
	}
}

void UAoaInventoryWidget::DevUnhoverItemDefinition(FName DefinitionId)
{
	for (const FItemVisual& V : GridVisuals)
	{
		if (V.Key.DefinitionId == DefinitionId) { OnGridUnhovered(V.InstanceId); return; }
	}
}

FString UAoaInventoryWidget::DevPreviewDiagnostics() const
{
	FString Out;
	auto Describe = [this, &Out](const TCHAR* Tag, UImage* Img, const FAoaPreviewBinding& B)
	{
		if (!Img) { Out += FString::Printf(TEXT("%s img=null\n"), Tag); return; }
		const FSlateBrush& Br = Img->GetBrush();
		UObject* Res = Br.GetResourceObject();
		const FVector2D Desired = Img->GetDesiredSize();
		Out += FString::Printf(TEXT("%s key=%s vis=%d op=%.2f draw=%d size=%.0fx%.0f desired=%.0fx%.0f res=%s"), Tag,
			*B.Key.ToCacheKey(), (int32)Img->GetVisibility(), Img->GetRenderOpacity(), (int32)Br.DrawAs, Br.ImageSize.X, Br.ImageSize.Y, Desired.X, Desired.Y,
			Res ? *Res->GetPathName() : TEXT("null"));
		if (UMaterialInstanceDynamic* MID = Cast<UMaterialInstanceDynamic>(Res))
		{
			UTexture* Tex = nullptr;
			const bool bHas = MID->GetTextureParameterValue(FHashedMaterialParameterInfo(TEXT("PreviewTexture")), Tex, false);
			UTextureRenderTarget2D* RT = Cast<UTextureRenderTarget2D>(Tex);
			if (RT)
			{
				TArray<FColor> Pixels;
				int32 Foreground = 0;
				if (RT->GameThread_GetRenderTargetResource() && RT->GameThread_GetRenderTargetResource()->ReadPixels(Pixels))
				{
					for (const FColor& C : Pixels) { if (C.A < 128) { ++Foreground; } }
				}
				Out += FString::Printf(TEXT(" param=%d rt=%dx%d fg=%d/%d"), bHas ? 1 : 0, RT->SizeX, RT->SizeY, Foreground, Pixels.Num());
			}
			else { Out += FString::Printf(TEXT(" param=%d rt=null"), bHas ? 1 : 0); }
		}
		Out += TEXT("\n");
	};
	for (const FItemVisual& V : GridVisuals)
	{
		if (V.Binding.bHas3D) { Describe(TEXT("GRID"), V.Image.Get(), V.Binding); }
	}
	for (int32 i = 0; i < EquipBindings.Num(); ++i)
	{
		if (EquipBindings[i].bHas3D && EquipPreviewImages.IsValidIndex(i)) { Describe(TEXT("EQUIP"), EquipPreviewImages[i], EquipBindings[i]); }
	}
	if (SelectedBinding.bHas3D) { Describe(TEXT("SELECTED"), PreviewImage, SelectedBinding); }
	return Out;
}

bool UAoaInventoryWidget::DevMoveItemToDefinition(FName DefinitionId, int32 X, int32 Y)
{
	if (!Inventory) { return false; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		if (Inst.DefinitionId == DefinitionId)
		{
			const FAoaInvResult R = Inventory->TryMove(Inst.InstanceId, X, Y);
			SetFeedback(R.bSuccess, R.bSuccess ? FString::Printf(TEXT("%s movido para (%d,%d)"), *DefinitionId.ToString(), X, Y) : R.Detail);
			RefreshFromModel();
			return R.bSuccess;
		}
	}
	SetFeedback(false, TEXT("item nao encontrado"));
	return false;
}

void UAoaInventoryWidget::ReleaseItemPreviews()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && (Sub->IsHoverActive() || Sub->IsReturningToPresentation()))
	{
		Sub->ClearHover(Sub->GetHoverKey());
	}
	for (FItemVisual& V : GridVisuals)
	{
		AoaPreviewUi::Release(V.Binding, Sub);
		if (UAoaPreviewSlotButton* B = V.Button.Get()) { B->RemoveFromParent(); }
	}
	GridVisuals.Reset();
	GridButtons.Reset();
	for (FAoaPreviewBinding& Binding : EquipBindings) { AoaPreviewUi::Release(Binding, Sub); }
	EquipBindings.Reset();
	EquipKeys.Reset();
	EquipHasItem.Reset();
	EquipShowingDynamic.Reset();
	AoaPreviewUi::Release(SelectedBinding, Sub);
	PreviewMIDs.Reset();
	bHoverInfoActive = false;
}

void UAoaInventoryWidget::RebuildItemVisuals(const FAoaInventorySnapshot& Snap)
{
	if (!WidgetTree || !RootCanvas) { return; }
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (!Def) { continue; }
		const float X = GridX + Inst.AnchorX * GridCell;
		const float Y = GridY + Inst.AnchorY * GridCell;
		const float Wpx = Def->WidthCells * GridCell - 4.f;
		const float Hpx = Def->HeightCells * GridCell - 4.f;
		UAoaPreviewSlotButton* Button = AoaPreviewUi::MakeTransparentButton(WidgetTree, FVector2D(Wpx, Hpx));
		if (!Button) { continue; }
		UOverlay* Overlay = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
		UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Img->SetVisibility(ESlateVisibility::HitTestInvisible);
		UOverlaySlot* ImgSlot = Overlay->AddChildToOverlay(Img);
		ImgSlot->SetHorizontalAlignment(HAlign_Fill);
		ImgSlot->SetVerticalAlignment(VAlign_Fill);
		// Sem nomes sobrepostos nas celulas: o nome/categoria/atributos aparecem no painel de informacoes
		// (hover/selecao); pilhas mostram apenas o contador de quantidade no canto.
		if (Inst.Quantity > 1)
		{
			UTextBlock* Label = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Label->SetText(FText::FromString(FString::Printf(TEXT("x%d"), Inst.Quantity)));
			Label->SetColorAndOpacity(FSlateColor(FLinearColor(0.97f, 0.90f, 0.62f, 1.f)));
			Label->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 8));
			Label->SetJustification(ETextJustify::Right);
			Label->SetShadowOffset(FVector2D(1.f, 1.f));
			Label->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.95f));
			Label->SetVisibility(ESlateVisibility::HitTestInvisible);
			UOverlaySlot* LblSlot = Overlay->AddChildToOverlay(Label);
			LblSlot->SetHorizontalAlignment(HAlign_Right);
			LblSlot->SetVerticalAlignment(VAlign_Bottom);
		}
		Button->AddChild(Overlay);
		if (UButtonSlot* BS = Cast<UButtonSlot>(Button->GetContentSlot()))
		{
			BS->SetPadding(FMargin(0.f));
			BS->SetHorizontalAlignment(HAlign_Fill);
			BS->SetVerticalAlignment(VAlign_Fill);
		}
		UCanvasPanelSlot* PanelSlot = RootCanvas->AddChildToCanvas(Button);
		PanelSlot->SetPosition(FVector2D(X, Y));
		PanelSlot->SetSize(FVector2D(Wpx, Hpx));
		PanelSlot->SetZOrder(5);

		FItemVisual Visual;
		Visual.InstanceId = Inst.InstanceId;
		Visual.Image = Img;
		Visual.Button = Button;
		AoaPreviewUi::Bind(Img, *Def, Def->WidthCells, Def->HeightCells, Sub, this, PreviewMIDs, Visual.Binding);
		Visual.Key = Visual.Binding.Key.DefinitionId.IsNone() ? AoaPreviewUi::MakeKey(*Def, Def->WidthCells, Def->HeightCells) : Visual.Binding.Key;
		const FGuid CapturedId = Inst.InstanceId;
		Button->OnPreviewHovered.BindLambda([this, CapturedId]() { OnGridHovered(CapturedId); });
		Button->OnPreviewUnhovered.BindLambda([this, CapturedId]() { OnGridUnhovered(CapturedId); });
		Button->OnPreviewClicked.BindLambda([this, CapturedId]() { OnGridClicked(CapturedId); });
		GridVisuals.Add(Visual);
		GridButtons.Add(Button);
	}
}

UAoaInventoryWidget::FItemVisual* UAoaInventoryWidget::FindGridVisual(const FGuid& InstanceId)
{
	for (FItemVisual& V : GridVisuals)
	{
		if (V.InstanceId == InstanceId) { return &V; }
	}
	return nullptr;
}

void UAoaInventoryWidget::SelectKey(const FAoaItemPreviewKey& Key, FName DefId)
{
	SelectedKey = Key;
	SelectedDefId = DefId;
	bHasSelected = true;
	RefreshSelectedPreview();
	if (!bHoverInfoActive) { RefreshItemInfoText(false); }
}

void UAoaInventoryWidget::RefreshSelectedPreview()
{
	if (!PreviewImage) { return; }
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	AoaPreviewUi::Release(SelectedBinding, Sub);
	const FAoaItemDefinition* Def = (bHasSelected && !SelectedDefId.IsNone()) ? FAoaItemRegistry::Find(SelectedDefId) : nullptr;
	if (Def)
	{
		AoaPreviewUi::Bind(PreviewImage, *Def, 12, 7, Sub, this, PreviewMIDs, SelectedBinding);
	}
	else
	{
		PreviewImage->SetBrushResourceObject(PreviewRT);
		PreviewImage->SetVisibility(PreviewRT ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
	}
}

void UAoaInventoryWidget::RefreshItemInfoText(bool bHover)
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
	if (ItemInfoText)
	{
		ItemInfoText->SetText(FText::FromString(Info));
	}
}

void UAoaInventoryWidget::OnGridHovered(const FGuid& InstanceId)
{
	FItemVisual* V = FindGridVisual(InstanceId);
	if (!V) { return; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(V->Key.DefinitionId);
	if (!Def) { return; }
	bHoverInfoActive = true;
	LastGridHoveredId = InstanceId;
	HoverInfoDefId = V->Key.DefinitionId;
	HoverInfoKey = V->Key;
	RefreshItemInfoText(true);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && V->Binding.bHas3D)
	{
		Sub->RequestHover(V->Binding.Key);
		V->bShowingDynamic = AoaPreviewUi::ShowDynamic(V->Image.Get(), V->Binding, Sub);
	}
}

void UAoaInventoryWidget::OnGridUnhovered(const FGuid& InstanceId)
{
	FItemVisual* V = FindGridVisual(InstanceId);
	bHoverInfoActive = false;
	if (LastGridHoveredId == InstanceId) { LastGridHoveredId.Invalidate(); }
	RefreshItemInfoText(false);
	if (!V) { return; }
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && V->Binding.bHas3D)
	{
		Sub->ClearHover(V->Binding.Key);
	}
}

void UAoaInventoryWidget::OnGridClicked(const FGuid& InstanceId)
{
	FItemVisual* V = FindGridVisual(InstanceId);
	if (!V) { return; }
	SelectKey(V->Key, V->Key.DefinitionId);
}

void UAoaInventoryWidget::OnEquipHovered(int32 Index)
{
	if (!EquipHasItem.IsValidIndex(Index) || !EquipHasItem[Index]) { return; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(EquipKeys[Index].DefinitionId);
	if (!Def) { return; }
	bHoverInfoActive = true;
	HoverInfoDefId = EquipKeys[Index].DefinitionId;
	HoverInfoKey = EquipKeys[Index];
	RefreshItemInfoText(true);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && EquipBindings.IsValidIndex(Index) && EquipBindings[Index].bHas3D && EquipPreviewImages.IsValidIndex(Index))
	{
		Sub->RequestHover(EquipBindings[Index].Key);
		EquipShowingDynamic[Index] = AoaPreviewUi::ShowDynamic(EquipPreviewImages[Index], EquipBindings[Index], Sub);
	}
}

void UAoaInventoryWidget::OnEquipUnhovered(int32 Index)
{
	bHoverInfoActive = false;
	RefreshItemInfoText(false);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && EquipBindings.IsValidIndex(Index) && EquipBindings[Index].bHas3D)
	{
		Sub->ClearHover(EquipBindings[Index].Key);
	}
}

void UAoaInventoryWidget::OnEquipClicked(int32 Index)
{
	if (!EquipHasItem.IsValidIndex(Index) || !EquipHasItem[Index]) { return; }
	SelectKey(EquipKeys[Index], EquipKeys[Index].DefinitionId);
}

void UAoaInventoryWidget::UpdateItemHoverVisuals()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (!Sub) { return; }
	const bool bAnyDynamic = Sub->IsHoverActive() || Sub->IsReturningToPresentation();
	if (!bAnyDynamic)
	{
		for (FItemVisual& V : GridVisuals)
		{
			if (V.bShowingDynamic)
			{
				V.bShowingDynamic = false;
				AoaPreviewUi::ShowStatic(V.Image.Get(), V.Binding);
			}
		}
		for (int32 i = 0; i < EquipBindings.Num(); ++i)
		{
			if (EquipShowingDynamic.IsValidIndex(i) && EquipShowingDynamic[i])
			{
				EquipShowingDynamic[i] = false;
				if (EquipPreviewImages.IsValidIndex(i)) { AoaPreviewUi::ShowStatic(EquipPreviewImages[i], EquipBindings[i]); }
			}
		}
		return;
	}
	for (FItemVisual& V : GridVisuals)
	{
		AoaPreviewUi::UpdateAfterHover(V.Image.Get(), V.Binding, Sub, V.bShowingDynamic);
	}
	for (int32 i = 0; i < EquipBindings.Num(); ++i)
	{
		if (EquipBindings[i].bHas3D && EquipShowingDynamic.IsValidIndex(i))
		{
			AoaPreviewUi::UpdateAfterHover(EquipPreviewImages.IsValidIndex(i) ? EquipPreviewImages[i].Get() : nullptr, EquipBindings[i], Sub, EquipShowingDynamic[i]);
		}
	}
}

bool UAoaInventoryWidget::VerifyLayoutWithinBounds(FString& OutViolation) const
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

// ---------------------------------------------------------------- Acoes da UI (solicitam ao dominio)
void UAoaInventoryWidget::OnAddTestItem()
{
	if (!Inventory) { return; }
	const FAoaInvResult R = Inventory->TryAdd(TEXT("aoa.frag.ardosia"), 1);
	SetFeedback(R.bSuccess, R.bSuccess ? TEXT("Fragmento de Ardosia adicionado") : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnRemoveOne()
{
	if (!Inventory) { return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.Num() == 0) { SetFeedback(false, TEXT("inventario vazio")); RefreshFromModel(); return; }
	const FAoaInvResult R = Inventory->TryRemove(Snap.Items[0].InstanceId, 1);
	SetFeedback(R.bSuccess, R.bSuccess ? TEXT("1 unidade removida") : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnSplitFirst()
{
	if (!Inventory) { return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (Def && Def->IsStackable() && Inst.Quantity >= 2)
		{
			FGuid NewId;
			const FAoaInvResult R = Inventory->TrySplit(Inst.InstanceId, 1, NewId);
			SetFeedback(R.bSuccess, R.bSuccess ? TEXT("pilha dividida (1 unidade)") : R.Detail);
			RefreshFromModel();
			return;
		}
	}
	SetFeedback(false, TEXT("nenhuma pilha divisivel (qty >= 2)"));
	RefreshFromModel();
}

void UAoaInventoryWidget::OnMergeFirstTwo()
{
	if (!Inventory) { return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.Num() < 2) { SetFeedback(false, TEXT("sao necessarias 2 instancias para merge")); RefreshFromModel(); return; }
	const FAoaInvResult R = Inventory->TryMerge(Snap.Items[0].InstanceId, Snap.Items[1].InstanceId);
	SetFeedback(R.bSuccess, R.bSuccess ? TEXT("pilhas combinadas") : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnMoveFirst()
{
	if (!Inventory) { return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.Num() == 0) { SetFeedback(false, TEXT("inventario vazio")); RefreshFromModel(); return; }
	const FAoaItemInstance& Inst = Snap.Items[0];
	const FAoaInvResult R = Inventory->TryMove(Inst.InstanceId, FMath::Min(Inst.AnchorX + 1, 7), Inst.AnchorY);
	SetFeedback(R.bSuccess, R.bSuccess ? TEXT("item movido +1x") : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnEquipFirst()
{
	if (!Inventory || !Equipment) { SetFeedback(false, TEXT("dominio de equipamento ausente")); return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (Def && Def->IsEquippable())
		{
			const FAoaEquipResult R = Equipment->TryEquip(Inventory, Inst.InstanceId);
			SetFeedback(R.bSuccess, R.bSuccess ? FString::Printf(TEXT("%s equipado (slot %d)"), *Def->DisplayName.ToString(), (int32)R.Slot) : R.Detail);
			RefreshFromModel();
			return;
		}
	}
	// nenhum item equipavel: consulta o dominio com o primeiro item (erro explicito "nao e equipavel") sem mutacao
	const FAoaEquipResult R = Equipment->TryEquip(Inventory, Snap.Items.Num() > 0 ? Snap.Items[0].InstanceId : FGuid());
	SetFeedback(false, R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnUnequipWeapon()
{
	if (!Inventory || !Equipment) { SetFeedback(false, TEXT("dominio de equipamento ausente")); return; }
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, EAoaEquipmentSlot::Weapon);
	SetFeedback(R.bSuccess, R.bSuccess ? TEXT("arma devolvida ao inventario") : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnUnequipShield()
{
	if (!Inventory || !Equipment) { SetFeedback(false, TEXT("dominio de equipamento ausente")); return; }
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, EAoaEquipmentSlot::Shield);
	SetFeedback(R.bSuccess, R.bSuccess ? TEXT("escudo devolvido ao inventario") : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnUnequipSlot(EAoaEquipmentSlot InSlot)
{
	if (!Inventory || !Equipment) { SetFeedback(false, TEXT("dominio de equipamento ausente")); return; }
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, InSlot);
	SetFeedback(R.bSuccess, R.bSuccess ? FString::Printf(TEXT("slot %d devolvido ao inventario"), (int32)InSlot) : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnUnequipArmorSet()
{
	if (!Inventory || !Equipment) { SetFeedback(false, TEXT("dominio de equipamento ausente")); return; }
	const EAoaEquipmentSlot Slots[5] = { EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots };
	int32 OkCount = 0;
	FString LastDetail;
	for (EAoaEquipmentSlot S : Slots)
	{
		if (Equipment->HasEquipped(S))
		{
			const FAoaEquipResult R = Equipment->TryUnequip(Inventory, S);
			if (R.bSuccess) { ++OkCount; } else { LastDetail = R.Detail; }
		}
	}
	SetFeedback(OkCount > 0 || LastDetail.IsEmpty(), OkCount > 0 ? FString::Printf(TEXT("%d pecas de armadura devolvidas"), OkCount) : (LastDetail.IsEmpty() ? FString(TEXT("nenhuma armadura equipada")) : LastDetail));
	RefreshFromModel();
}

void UAoaInventoryWidget::OnUnequipWings()
{
	if (!Inventory || !Equipment) { SetFeedback(false, TEXT("dominio de equipamento ausente")); return; }
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, EAoaEquipmentSlot::Wings);
	SetFeedback(R.bSuccess, R.bSuccess ? TEXT("asas devolvidas ao inventario") : R.Detail);
	RefreshFromModel();
}

void UAoaInventoryWidget::OnCloseClicked()
{
	OnCloseRequested.Broadcast();
}
