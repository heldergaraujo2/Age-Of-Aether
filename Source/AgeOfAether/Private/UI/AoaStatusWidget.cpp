#include "UI/AoaStatusWidget.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemPreviewSubsystem.h"
#include "Combat/AoaAttributeComponent.h"
#include "Progression/AoaProgressionComponent.h"
#include "Social/AoaSocialComponent.h"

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
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"
#include "UI/AoaPreviewSlotButton.h"

namespace
{
	const FLinearColor KStText(0.94f, 0.91f, 0.84f, 1.f);
	const FLinearColor KStLabel(0.80f, 0.75f, 0.62f, 1.f);
	const FLinearColor KStGold(0.97f, 0.82f, 0.48f, 1.f);
	constexpr float KSlotSize = 64.f;
}

UTexture2D* UAoaStatusWidget::LoadArt(const TCHAR* AssetName)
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

UImage* UAoaStatusWidget::MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadArt(AssetName)) { Img->SetBrushFromTexture(Tex, false); }
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Img);
	S->SetPosition(Pos); S->SetSize(Size);
	return Img;
}

UTextBlock* UAoaStatusWidget::MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Text));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FontSize));
	T->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(T);
	S->SetPosition(Pos); S->SetSize(Size);
	return T;
}

UButton* UAoaStatusWidget::MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UTexture2D* Normal = LoadArt(TEXT("HD:ui_btn_normal"));
	UTexture2D* Hover = LoadArt(TEXT("HD:ui_btn_hover"));
	UTexture2D* Pressed = LoadArt(TEXT("HD:ui_btn_pressed"));
	UTexture2D* Disabled = LoadArt(TEXT("HD:ui_btn_disabled"));
	auto MakeBrush = [&Size](UTexture2D* Tex) -> FSlateBrush
	{
		FSlateBrush Br; Br.SetResourceObject(Tex); Br.ImageSize = Size; Br.DrawAs = ESlateBrushDrawType::Image; return Br;
	};
	FButtonStyle Style;
	Style.SetNormal(MakeBrush(Normal)); Style.SetHovered(MakeBrush(Hover)); Style.SetPressed(MakeBrush(Pressed)); Style.SetDisabled(MakeBrush(Disabled));
	Style.SetNormalPadding(FMargin(0.f)); Style.SetPressedPadding(FMargin(1.f, 1.f));
	B->SetStyle(Style);
	B->SetBackgroundColor(FLinearColor::White);
	UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Txt->SetText(FText::FromString(Label));
	Txt->SetColorAndOpacity(FSlateColor(KStText));
	Txt->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 10));
	Txt->SetJustification(ETextJustify::Center);
	B->AddChild(Txt);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
	S->SetPosition(Pos); S->SetSize(Size);
	return B;
}

void UAoaStatusWidget::BuildTree()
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
	Design->SetWidthOverride(DesignWidth); Design->SetHeightOverride(DesignHeight);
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
	auto MakeBorderedPanel = [this, &MakeOpaque](const FVector2D& Pos, const FVector2D& Size)
	{
		MakeOpaque(Pos, Size, FLinearColor(0.52f, 0.39f, 0.18f, 1.f));
		MakeOpaque(Pos + FVector2D(3.f, 3.f), Size - FVector2D(6.f, 6.f), FLinearColor(0.045f, 0.040f, 0.034f, 1.f));
	};

	MakeOpaque(FVector2D(8.f, 8.f), FVector2D(844.f, 524.f), FLinearColor(0.032f, 0.029f, 0.025f, 1.f));
	MakeArtImage(TEXT("HD:ui_status_frame"), FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight));
	TitleText = MakeLabel(TEXT("STATUS DO PERSONAGEM"), FVector2D(36.f, 22.f), FVector2D(440.f, 34.f), KStGold, 22, true);
	ButtonClose = MakeArtButton(TEXT("Fechar (V)"), FVector2D(738.f, 20.f), FVector2D(98.f, 42.f));
	ButtonClose->OnClicked.AddDynamic(this, &UAoaStatusWidget::OnCloseClicked);

	// Resumo real do personagem (esquerda)
	MakeBorderedPanel(FVector2D(28.f, 72.f), FVector2D(304.f, 420.f));
	SummaryText = MakeLabel(TEXT(""), FVector2D(44.f, 88.f), FVector2D(272.f, 246.f), KStText, 12, true);
	SummaryText->SetAutoWrapText(true);
	EquipmentText = MakeLabel(TEXT(""), FVector2D(44.f, 344.f), FVector2D(272.f, 130.f), KStLabel, 10);
	EquipmentText->SetAutoWrapText(true);

	// Item selecionado (centro/direita)
	MakeBorderedPanel(FVector2D(348.f, 72.f), FVector2D(482.f, 206.f));
	MakeLabel(TEXT("ITEM SELECIONADO"), FVector2D(364.f, 82.f), FVector2D(220.f, 22.f), KStGold, 13, true);
	MakeArtImage(TEXT("HD:inv_slot_normal"), FVector2D(364.f, 108.f), FVector2D(154.f, 154.f));
	MakeArtImage(TEXT("HD:inv_preview_frame"), FVector2D(368.f, 112.f), FVector2D(146.f, 146.f));
	SelectedPreviewImage = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("StatusSelectedPreview"));
	SelectedPreviewImage->SetVisibility(ESlateVisibility::HitTestInvisible);
	{
		UCanvasPanelSlot* PS = RootCanvas->AddChildToCanvas(SelectedPreviewImage);
		PS->SetPosition(FVector2D(374.f, 118.f));
		PS->SetSize(FVector2D(134.f, 134.f));
	}
	ItemInfoText = MakeLabel(TEXT(""), FVector2D(534.f, 106.f), FVector2D(280.f, 160.f), KStText, 11, true);
	ItemInfoText->SetAutoWrapText(true);

	// 8 slots de equipamento com previa 3D + hover/click
	MakeLabel(TEXT("EQUIPAMENTOS"), FVector2D(360.f, 292.f), FVector2D(260.f, 22.f), KStGold, 13, true);
	const TCHAR* SlotArt[8] = {
		TEXT("T_BS_Inv_Equipamentos_elmo"), TEXT("T_BS_Inv_Equipamentos_armadura"), TEXT("T_BS_Inv_Equipamentos_calca"),
		TEXT("T_BS_Inv_Equipamentos_luvas"), TEXT("T_BS_Inv_Equipamentos_botas"), TEXT("T_BS_Inv_Equipamentos_asas"),
		TEXT("T_BS_Inv_Equipamentos_espada"), TEXT("T_BS_Inv_Equipamentos_escudo") };
	const TCHAR* SlotNames[8] = { TEXT("Elmo"), TEXT("Peitoral"), TEXT("Calca"), TEXT("Luvas"), TEXT("Botas"), TEXT("Asas"), TEXT("Arma"), TEXT("Escudo") };
	EquipPreviewImages.Reset(); EquipButtons.Reset();
	for (int32 i = 0; i < 8; ++i)
	{
		const int32 Col = i % 4;
		const int32 Row = i / 4;
		const float X = 364.f + Col * 104.f;
		const float Y = 322.f + Row * 86.f;
		MakeArtImage(TEXT("HD:inv_slot_normal"), FVector2D(X, Y), FVector2D(KSlotSize, KSlotSize));
		UImage* SlotIcon = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		if (UTexture2D* Tex = LoadArt(SlotArt[i])) { SlotIcon->SetBrushFromTexture(Tex, false); }
		SlotIcon->SetVisibility(ESlateVisibility::HitTestInvisible);
		SlotIcon->SetRenderOpacity(0.22f);
		UCanvasPanelSlot* IS = RootCanvas->AddChildToCanvas(SlotIcon);
		IS->SetPosition(FVector2D(X + 2.f, Y + 2.f)); IS->SetSize(FVector2D(KSlotSize - 4.f, KSlotSize - 4.f));

		UAoaPreviewSlotButton* Btn = AoaPreviewUi::MakeTransparentButton(WidgetTree, FVector2D(KSlotSize, KSlotSize));
		UImage* Prev = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Prev->SetVisibility(ESlateVisibility::Collapsed);
		if (Btn)
		{
			UOverlay* O = WidgetTree->ConstructWidget<UOverlay>(UOverlay::StaticClass());
			UOverlaySlot* OS = O->AddChildToOverlay(Prev);
			OS->SetHorizontalAlignment(HAlign_Fill); OS->SetVerticalAlignment(VAlign_Fill);
			Btn->AddChild(O);
			if (UButtonSlot* BS = Cast<UButtonSlot>(Btn->GetContentSlot()))
			{
				BS->SetPadding(FMargin(0.f)); BS->SetHorizontalAlignment(HAlign_Fill); BS->SetVerticalAlignment(VAlign_Fill);
			}
			Btn->OnPreviewHovered.BindLambda([this, i]() { OnEquipHovered(i); });
			Btn->OnPreviewUnhovered.BindLambda([this, i]() { OnEquipUnhovered(i); });
			Btn->OnPreviewClicked.BindLambda([this, i]() { OnEquipClicked(i); });
			UCanvasPanelSlot* BS2 = RootCanvas->AddChildToCanvas(Btn);
			BS2->SetPosition(FVector2D(X, Y)); BS2->SetSize(FVector2D(KSlotSize, KSlotSize));
			EquipButtons.Add(Btn);
		}
		EquipPreviewImages.Add(Prev);
		MakeLabel(SlotNames[i], FVector2D(X, Y + KSlotSize + 1.f), FVector2D(84.f, 16.f), KStLabel, 9, true);
	}
	HintText = MakeLabel(TEXT("Passe o mouse sobre um equipamento para girar e ver detalhes | Clique para selecionar"), FVector2D(36.f, 500.f), FVector2D(760.f, 22.f), KStGold, 9, false);

	bBuilt = true;
}

void UAoaStatusWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaStatusWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	BuildTree();
	if (OwnerCharacter) { RefreshFromModel(); }
}

FReply UAoaStatusWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::V)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaStatusWidget::SetContext(AAoaCharacter* InOwner)
{
	BuildTree();
	if (OwnerCharacter)
	{
		if (UAoaEquipmentComponent* OldEq = OwnerCharacter->GetEquipment()) { OldEq->OnEquipmentChanged.RemoveAll(this); }
		if (UAoaInventoryComponent* OldInv = OwnerCharacter->GetInventory()) { OldInv->OnInventoryChanged.RemoveAll(this); }
	}
	OwnerCharacter = InOwner;
	if (OwnerCharacter)
	{
		if (UAoaEquipmentComponent* Eq = OwnerCharacter->GetEquipment()) { Eq->OnEquipmentChanged.AddUObject(this, &UAoaStatusWidget::RefreshFromModel); }
		if (UAoaInventoryComponent* Inv = OwnerCharacter->GetInventory()) { Inv->OnInventoryChanged.AddUObject(this, &UAoaStatusWidget::RefreshFromModel); }
	}
	RefreshFromModel();
	bPostShowRefresh = true; PostShowRefreshTicks = 0;
}

void UAoaStatusWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	if (bPostShowRefresh && ++PostShowRefreshTicks >= 2)
	{
		bPostShowRefresh = false;
		RefreshFromModel();
	}
	UpdateHoverVisuals();
}

void UAoaStatusWidget::NativeDestruct()
{
	ReleasePreviews();
	if (OwnerCharacter)
	{
		if (UAoaEquipmentComponent* Eq = OwnerCharacter->GetEquipment()) { Eq->OnEquipmentChanged.RemoveAll(this); }
		if (UAoaInventoryComponent* Inv = OwnerCharacter->GetInventory()) { Inv->OnInventoryChanged.RemoveAll(this); }
	}
	Super::NativeDestruct();
}

UAoaItemPreviewSubsystem* UAoaStatusWidget::GetPreviewSubsystem() const
{
	return UAoaItemPreviewSubsystem::Get(OwnerCharacter ? static_cast<const UObject*>(OwnerCharacter) : static_cast<const UObject*>(this));
}

int32 UAoaStatusWidget::GetEquippedPreviewCount() const
{
	int32 Count = 0;
	for (bool bHas : EquipHasItem) { if (bHas) { ++Count; } }
	return Count;
}

void UAoaStatusWidget::ReleasePreviews()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && (Sub->IsHoverActive() || Sub->IsReturningToPresentation())) { Sub->ClearHover(Sub->GetHoverKey()); }
	for (FAoaPreviewBinding& B : EquipBindings) { AoaPreviewUi::Release(B, Sub); }
	EquipBindings.Reset(); EquipKeys.Reset(); EquipHasItem.Reset(); EquipShowingDynamic.Reset();
	AoaPreviewUi::Release(SelectedBinding, Sub);
	PreviewMIDs.Reset();
	bHoverInfoActive = false;
}

void UAoaStatusWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !RootCanvas || !OwnerCharacter) { return; }
	ReleasePreviews();

	const UAoaAttributeComponent* Attr = OwnerCharacter->GetAttributes();
	const UAoaProgressionComponent* Prog = OwnerCharacter->GetProgression();
	const UAoaWalletComponent* Wallet = OwnerCharacter->GetWallet();
	const FVector Loc = OwnerCharacter->GetActorLocation();
	StatusSummaryString = FString::Printf(TEXT("Nome: %s\nNivel: %d   XP: %d/%d\nHP: %d/%d\nMP: %d/%d\nATQ: %d   DEF: %d\nOuro: %lld\nPosicao: (%d, %d)\nEstado: %s"),
		OwnerCharacter->GetSocial() ? *OwnerCharacter->GetSocial()->GetPlayerName() : TEXT("AGE OF AETHER"),
		OwnerCharacter->GetCharacterLevel(),
		Prog ? Prog->GetCurrentXP() : 0, Prog ? Prog->GetXPToNext() : 100,
		Attr ? Attr->GetCurrentHP() : 0, Attr ? Attr->GetMaxHP() : 0,
		Attr ? Attr->GetCurrentMana() : 0, Attr ? Attr->GetMaxMana() : 0,
		Attr ? Attr->GetEffectiveAttack() : 0, Attr ? Attr->GetEffectiveDefense() : 0,
		Wallet ? Wallet->GetBalance() : 0LL,
		static_cast<int32>(FMath::RoundToInt(Loc.X / 100.f)), static_cast<int32>(FMath::RoundToInt(Loc.Y / 100.f)),
		OwnerCharacter->IsPlayerDead() ? TEXT("MORTO") : (OwnerCharacter->IsInCombat() ? TEXT("COMBATE") : TEXT("PACIFICO")));
	if (SummaryText) { SummaryText->SetText(FText::FromString(StatusSummaryString)); }

	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	EquipBindings.SetNum(8); EquipKeys.SetNum(8); EquipHasItem.Init(false, 8); EquipShowingDynamic.Init(false, 8);
	const EAoaEquipmentSlot SlotOrder[8] = { EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Pants,
		EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots, EAoaEquipmentSlot::Wings, EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield };
	const TCHAR* SlotNames[8] = { TEXT("Elmo"), TEXT("Peitoral"), TEXT("Calca"), TEXT("Luvas"), TEXT("Botas"), TEXT("Asas"), TEXT("Arma"), TEXT("Escudo") };
	FString EqLines;
	UAoaEquipmentComponent* Eq = OwnerCharacter->GetEquipment();
	for (int32 i = 0; i < 8; ++i)
	{
		FAoaEquippedEntry E;
		const bool bHas = Eq && Eq->GetEquipped(SlotOrder[i], E);
		const FAoaItemDefinition* Def = bHas ? FAoaItemRegistry::Find(E.DefinitionId) : nullptr;
		EqLines += FString::Printf(TEXT("%s: %s\n"), SlotNames[i], Def ? *Def->DisplayName.ToString() : TEXT("(vazio)"));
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
	}
	if (EquipmentText) { EquipmentText->SetText(FText::FromString(EqLines)); }

	// Selecao persiste se a definicao continuar equipada; senao seleciona o primeiro equipado.
	bool bStillEquipped = false;
	if (bHasSelected && !SelectedDefId.IsNone() && Eq)
	{
		for (int32 S = 1; S <= 8; ++S)
		{
			FAoaEquippedEntry E;
			if (Eq->GetEquipped(static_cast<EAoaEquipmentSlot>(S), E) && E.DefinitionId == SelectedDefId) { bStillEquipped = true; break; }
		}
	}
	if (!bStillEquipped)
	{
		bHasSelected = false; SelectedDefId = NAME_None; SelectedKey = FAoaItemPreviewKey();
		for (int32 i = 0; i < 8; ++i)
		{
			if (EquipHasItem[i])
			{
				const FAoaItemDefinition* Def = FAoaItemRegistry::Find(EquipKeys[i].DefinitionId);
				if (Def)
				{
					SelectedKey = AoaPreviewUi::MakeKey(*Def, 1, 1);
					SelectedDefId = Def->DefinitionId;
					bHasSelected = true;
					break;
				}
			}
		}
	}
	RefreshSelectedPreview();
	if (!bHoverInfoActive) { RefreshItemInfoText(false); }
}

void UAoaStatusWidget::RefreshSelectedPreview()
{
	if (!SelectedPreviewImage) { return; }
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	AoaPreviewUi::Release(SelectedBinding, Sub);
	const FAoaItemDefinition* Def = (bHasSelected && !SelectedDefId.IsNone()) ? FAoaItemRegistry::Find(SelectedDefId) : nullptr;
	if (Def)
	{
		AoaPreviewUi::Bind(SelectedPreviewImage, *Def, 1, 1, Sub, this, PreviewMIDs, SelectedBinding);
	}
	else
	{
		SelectedPreviewImage->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UAoaStatusWidget::RefreshItemInfoText(bool bHover)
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
	if (Def) { Info = UAoaItemPreviewSubsystem::FormatItemInfo(*Def, Key); }
	SelectedItemInfoString = Info;
	if (ItemInfoText) { ItemInfoText->SetText(FText::FromString(Info)); }
}

void UAoaStatusWidget::SelectKey(const FAoaItemPreviewKey& Key, FName DefId)
{
	SelectedKey = Key;
	SelectedDefId = DefId;
	bHasSelected = true;
	RefreshSelectedPreview();
	if (!bHoverInfoActive) { RefreshItemInfoText(false); }
}

void UAoaStatusWidget::OnEquipHovered(int32 Index)
{
	if (!EquipHasItem.IsValidIndex(Index) || !EquipHasItem[Index]) { return; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(EquipKeys[Index].DefinitionId);
	if (!Def) { return; }
	bHoverInfoActive = true;
	HoverInfoDefId = Def->DefinitionId;
	HoverInfoKey = EquipKeys[Index];
	RefreshItemInfoText(true);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && EquipBindings.IsValidIndex(Index) && EquipBindings[Index].bHas3D && EquipPreviewImages.IsValidIndex(Index))
	{
		Sub->RequestHover(EquipBindings[Index].Key);
		EquipShowingDynamic[Index] = AoaPreviewUi::ShowDynamic(EquipPreviewImages[Index], EquipBindings[Index], Sub);
	}
}

void UAoaStatusWidget::OnEquipUnhovered(int32 Index)
{
	bHoverInfoActive = false;
	RefreshItemInfoText(false);
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (Sub && EquipBindings.IsValidIndex(Index) && EquipBindings[Index].bHas3D)
	{
		Sub->ClearHover(EquipBindings[Index].Key);
	}
}

void UAoaStatusWidget::OnEquipClicked(int32 Index)
{
	if (!EquipHasItem.IsValidIndex(Index) || !EquipHasItem[Index]) { return; }
	SelectKey(EquipKeys[Index], EquipKeys[Index].DefinitionId);
}

void UAoaStatusWidget::UpdateHoverVisuals()
{
	UAoaItemPreviewSubsystem* Sub = GetPreviewSubsystem();
	if (!Sub) { return; }
	const bool bAnyDynamic = Sub->IsHoverActive() || Sub->IsReturningToPresentation();
	for (int32 i = 0; i < EquipBindings.Num(); ++i)
	{
		if (!EquipBindings[i].bHas3D || !EquipShowingDynamic.IsValidIndex(i)) { continue; }
		if (!bAnyDynamic)
		{
			if (EquipShowingDynamic[i])
			{
				EquipShowingDynamic[i] = false;
				if (EquipPreviewImages.IsValidIndex(i)) { AoaPreviewUi::ShowStatic(EquipPreviewImages[i], EquipBindings[i]); }
			}
		}
		else if (EquipPreviewImages.IsValidIndex(i))
		{
			AoaPreviewUi::UpdateAfterHover(EquipPreviewImages[i], EquipBindings[i], Sub, EquipShowingDynamic[i]);
		}
	}
}

bool UAoaStatusWidget::VerifyLayoutWithinBounds(FString& OutViolation) const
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

void UAoaStatusWidget::OnCloseClicked()
{
	OnCloseRequested.Broadcast();
}
