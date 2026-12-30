#include "UI/AoaClassicInventoryWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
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
	const FLinearColor KInvGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KInvText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KInvLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KInvErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KInvOk(0.56f, 0.92f, 0.60f, 1.f);

	// Janela na proporcao original 190x429 escalada 1.5x (285 x 643.5) encostada a direita.
	constexpr float KWinW = 285.f;
	constexpr float KWinH = 644.f;
	constexpr float KWinX = 1280.f - KWinW - 8.f;
	constexpr float KWinY = 8.f;

}

UTexture2D* UAoaClassicInventoryWidget::LoadLegacy(const FString& Name)
{
	const FString Pkg = FString::Printf(TEXT("T_LEG_%s"), *Name);
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientLegacy/%s.%s"), *Pkg, *Pkg));
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

UTexture2D* UAoaClassicInventoryWidget::LoadCI(const FString& Name)
{
	const FString Pkg = FString::Printf(TEXT("T_CI_%s"), *Name);
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientOriginal/%s.%s"), *Pkg, *Pkg));
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

void UAoaClassicInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicInventoryWidget::NativeDestruct()
{
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	if (Equipment) { Equipment->OnEquipmentChanged.RemoveAll(this); }
	Super::NativeDestruct();
}

void UAoaClassicInventoryWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InvScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InvDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InvCanvas"));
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

	const float X = KWinX, Y = KWinY, W = KWinW, H = KWinH;
	// Fundo de pedra escura (interior)
	UTexture2D* Stone = LoadCI(TEXT("fundo_grafite"));
	if (Stone) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Stone, FVector2D(X + 8.f, Y + 26.f), FVector2D(W - 16.f, H - 44.f), FLinearColor(0.46f, 0.46f, 0.48f, 1.f)); }
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(X + 8.f, Y + 26.f), FVector2D(W - 16.f, H - 44.f), FLinearColor(0.02f, 0.02f, 0.025f, 0.32f));

	// Camada de equipamento (imagens dos slots) e camada dinamica (itens/equipados)
	EquipmentLayer = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("InvEquipLayer"));
	EquipmentLayer->SetVisibility(ESlateVisibility::Collapsed);

	// Molduras originais Season 6: topo (com X), laterais, base
	UTexture2D* Top = LoadLegacy(TEXT("newui_item_back01"));
	UTexture2D* SideL = LoadLegacy(TEXT("newui_item_back02_L"));
	UTexture2D* SideR = LoadLegacy(TEXT("newui_item_back02_R"));
	UTexture2D* Bottom = LoadLegacy(TEXT("newui_item_back03"));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, Top, FVector2D(X, Y), FVector2D(W, 82.f), FLinearColor::White);
	AoaClientUi::AddImage(WidgetTree, RootCanvas, SideL, FVector2D(X, Y + 76.f), FVector2D(24.f, H - 132.f), FLinearColor::White);
	AoaClientUi::AddImage(WidgetTree, RootCanvas, SideR, FVector2D(X + W - 24.f, Y + 76.f), FVector2D(24.f, H - 132.f), FLinearColor::White);
	AoaClientUi::AddImage(WidgetTree, RootCanvas, Bottom, FVector2D(X, Y + H - 62.f), FVector2D(W, 62.f), FLinearColor::White);

	// Titulo
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Inventory"), FVector2D(X + 70.f, Y + 14.f), FVector2D(145.f, 22.f), KInvGold, 12, true, ETextJustify::Center);
	// Botao fechar no X desenhado na textura original
	UAoaClientButton* CloseX = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + W - 38.f, Y + 6.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("row"), 1);
	if (CloseX) { CloseX->SetVisibility(ESlateVisibility::Visible); }

	// Slots de equipamento (placeholders originais 46x66/46x46/28x28/61x46 em layout classico)
	const float cA = X + 24.f, cB = X + 84.f, cC = X + 116.f, cD = X + 176.f, cE = X + 208.f;
	const float wS = 56.f, wSm = 28.f, hT = 82.f, hS = 54.f;
	const float y1 = Y + 74.f, y2 = Y + 158.f, y3 = Y + 244.f;
	struct FSlotDef { const TCHAR* Tex; EAoaEquipmentSlot Slot; float X, Y, W, H; };
	const FSlotDef Defs[] = {
		{ TEXT("newui_item_fairy"), EAoaEquipmentSlot::None, cA, y1, wS, hS },
		{ TEXT("newui_item_cap"), EAoaEquipmentSlot::Helm, cC, y1, wS, hS },
		{ TEXT("newui_item_wing"), EAoaEquipmentSlot::Wings, cD, y1, wS + wSm + 4.f, hS },
		{ TEXT("newui_item_weapon_L"), EAoaEquipmentSlot::Weapon, cA, y2, wS, hT },
		{ TEXT("newui_item_necklace"), EAoaEquipmentSlot::None, cB, y2 + 4.f, wSm, wSm },
		{ TEXT("newui_item_upper"), EAoaEquipmentSlot::Armor, cC, y2, wS, hT },
		{ TEXT("newui_item_weapon_R"), EAoaEquipmentSlot::Shield, cE, y2, wS, hT },
		{ TEXT("newui_item_gloves"), EAoaEquipmentSlot::Gloves, cA, y3, wS, hS },
		{ TEXT("newui_item_ring"), EAoaEquipmentSlot::None, cB, y3 + 12.f, wSm, wSm },
		{ TEXT("newui_item_lower"), EAoaEquipmentSlot::Pants, cC, y3, wS, hS },
		{ TEXT("newui_item_ring"), EAoaEquipmentSlot::None, cD, y3 + 12.f, wSm, wSm },
		{ TEXT("newui_item_boots"), EAoaEquipmentSlot::Boots, cE, y3, wS, hS },
	};
	EquipSlots.Reset();
	for (const FSlotDef& D : Defs)
	{
		const int32 SlotIdx = EquipSlots.Num();
		UTexture2D* SlotTex = LoadLegacy(D.Tex);
		AoaClientUi::AddImage(WidgetTree, RootCanvas, SlotTex, FVector2D(D.X, D.Y), FVector2D(D.W, D.H), FLinearColor::White);
		UAoaClientButton* Btn = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(""), FVector2D(D.X, D.Y), FVector2D(D.W, D.H), [this, SlotIdx]() { HandleSlotClicked(SlotIdx); }, TEXT("row"), 1);
		if (Btn) { Btn->SetVisibility(ESlateVisibility::Visible); }
		FSlotVisual SV; SV.EquipSlot = D.Slot; SV.Pos = FVector2D(D.X, D.Y); SV.Size = FVector2D(D.W, D.H); SV.Icon = nullptr;
		EquipSlots.Add(SV);
	}

	// Grade 8 x linhas (newui_item_box originais): 8 linhas base + ate 8 linhas de expansao (INVENTORY_EXT1/2)
	CellPx = 25.f;
	GridOrigin = FVector2D(X + (W - 25.f * 8.f) * 0.5f, Y + 314.f);
	UTexture2D* BoxTex = LoadLegacy(TEXT("newui_item_box"));
	GridCells.Reset();
	GridBoxImages.Reset();
	for (int32 Gy = 0; Gy < UAoaInventoryComponent::MaxRows; ++Gy)
	{
		for (int32 Gx = 0; Gx < 8; ++Gx)
		{
			const FVector2D CP(GridOrigin.X + Gx * CellPx, GridOrigin.Y + Gy * CellPx);
			GridCells.Add(CP);
			UImage* Box = AoaClientUi::AddImage(WidgetTree, RootCanvas, BoxTex, CP, FVector2D(CellPx, CellPx), FLinearColor(0.95f, 0.95f, 0.97f, 1.f));
			GridBoxImages.Add(Box);
		}
	}
	LayoutGrid();

	// Camada dinamica: itens da grade, equipados, botoes de clique dos itens
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("InvDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas))
	{
		DS->SetPosition(FVector2D(0.f, 0.f)); DS->SetSize(FVector2D(DesignWidth, DesignHeight));
	}

	// Texto de informacao do item selecionado + feedback (sobre a area entre grade e Zen)
	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 20.f, Y + 520.f), FVector2D(W - 40.f, 22.f), KInvText, 10, true, ETextJustify::Left);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 20.f, Y + 540.f), FVector2D(W - 40.f, 18.f), KInvGold, 9, false, ETextJustify::Left);

	// Campo Zen original (newui_item_money)
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Zen"), FVector2D(X + 20.f, Y + 566.f), FVector2D(40.f, 20.f), KInvGold, 10, true);
	UTexture2D* MoneyTex = LoadLegacy(TEXT("newui_item_money"));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, MoneyTex, FVector2D(X + 62.f, Y + 562.f), FVector2D(200.f, 30.f), FLinearColor::White);
	ZenText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(X + 70.f, Y + 568.f), FVector2D(184.f, 20.f), KInvGold, 11, true, ETextJustify::Right);

	// Botoes de rodape estilo original: X (fechar), martelo (reparar), bolsa (expandir)
	const float By = Y + H - 62.f;
	auto MakeIconButton = [this](const TCHAR* IconName, const FVector2D& BP, TFunction<void()> Fn, const FString& Tip)
	{
		UAoaClientButton* B = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(""), BP, FVector2D(40.f, 40.f), MoveTemp(Fn), TEXT("quad"), 1);
		if (B) { B->SetVisibility(ESlateVisibility::Visible); }
		UTexture2D* Icon = LoadCI(IconName);
		if (Icon) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Icon, BP + FVector2D(8.f, 8.f), FVector2D(24.f, 24.f), FLinearColor::White); }
		AoaClientUi::AddText(WidgetTree, RootCanvas, Tip, BP + FVector2D(-6.f, -13.f), FVector2D(52.f, 12.f), KInvLabel, 8, false, ETextJustify::Center);
	};
	MakeIconButton(TEXT("fechar"), FVector2D(X + 76.f, By + 12.f), [this]() { OnCloseClicked(); }, TEXT("Fechar"));
	MakeIconButton(TEXT("reparar"), FVector2D(X + 122.f, By + 12.f), [this]() { OnRepairClicked(); }, TEXT("Reparar"));
	MakeIconButton(TEXT("bau"), FVector2D(X + 168.f, By + 12.f), [this]() { OnExpandClicked(); }, TEXT("Expandir"));
	// UE-CP-107: abre a janela Jewels / Opcoes (F4) para Exc/Set e joias
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Jewels"), FVector2D(X + 214.f, By + 15.f), FVector2D(56.f, 34.f), [this]() { OnJewelsClicked(); }, TEXT("aba"), 8, KInvGold);
	// UE-CP-120: botao "Usar" ao lado da grade - usa o item selecionado (Tomo de Magias aprende todas as magias da classe)
	UAoaClientButton* UseBtn = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Usar"), FVector2D(X + 243.f, Y + 404.f), FVector2D(38.f, 44.f), [this]() { OnUseClicked(); }, TEXT("aba"), 9, KInvGold);
	if (UseBtn) { UseBtn->SetVisibility(ESlateVisibility::Visible); }

	bBuilt = true;
}

void UAoaClassicInventoryWidget::SetContext(AAoaCharacter* InOwner, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment, UAoaWalletComponent* InWallet)
{
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	if (Equipment) { Equipment->OnEquipmentChanged.RemoveAll(this); }
	OwnerCharacter = InOwner; Inventory = InInventory; Equipment = InEquipment; Wallet = InWallet;
	if (Inventory) { Inventory->OnInventoryChanged.AddUObject(this, &UAoaClassicInventoryWidget::RefreshFromModel); }
	if (Equipment) { Equipment->OnEquipmentChanged.AddUObject(this, &UAoaClassicInventoryWidget::RefreshFromModel); }
	if (!bBuilt) { BuildTree(); }
	SelectedInstanceId.Invalidate();
	Feedback.Empty();
	RefreshFromModel();
}

const UAoaClassicInventoryWidget::FSlotVisual* UAoaClassicInventoryWidget::FindSlotByEquip(EAoaEquipmentSlot InSlot) const
{
	for (const FSlotVisual& S : EquipSlots) { if (S.EquipSlot == InSlot) { return &S; } }
	return nullptr;
}

void UAoaClassicInventoryWidget::RebuildItemLayer()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	for (FSlotVisual& S : EquipSlots) { S.Icon = nullptr; }
	if (!Inventory) { return; }

	// Equipados: icone real do item no slot correspondente
	if (Equipment)
	{
		const TArray<EAoaEquipmentSlot> Slots = { EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield, EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots, EAoaEquipmentSlot::Wings };
		for (EAoaEquipmentSlot ES : Slots)
		{
			FAoaEquippedEntry E;
			if (!Equipment->GetEquipped(ES, E)) { continue; }
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(E.DefinitionId);
			FSlotVisual* SV = nullptr;
			for (FSlotVisual& S : EquipSlots) { if (S.EquipSlot == ES) { SV = &S; break; } }
			if (!SV || !Def) { continue; }
			UTexture2D* Icon = Def->IconTexture.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Def->IconTexture);
			if (Icon)
			{
				LoadedTextures.AddUnique(Icon);
				UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
				Img->SetBrushFromTexture(Icon, false);
				Img->SetColorAndOpacity(FLinearColor::White);
				Img->SetVisibility(ESlateVisibility::HitTestInvisible);
				if (UCanvasPanelSlot* CS = DynamicCanvas->AddChildToCanvas(Img))
				{
					const float Pad = FMath::Max(3.f, FMath::Min(SV->Size.X, SV->Size.Y) * 0.08f);
					CS->SetPosition(SV->Pos + FVector2D(Pad, Pad)); CS->SetSize(SV->Size - FVector2D(Pad * 2.f, Pad * 2.f));
				}
			}
		}
	}

	// Itens da grade 8x8
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (int32 i = 0; i < Snap.Items.Num(); ++i)
	{
		const FAoaItemInstance& Inst = Snap.Items[i];
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (!Def) { continue; }
		const bool bSel = (Inst.InstanceId == SelectedInstanceId);
		const FVector2D P0(GridOrigin.X + Inst.AnchorX * CellPx, GridOrigin.Y + Inst.AnchorY * CellPx);
		const FVector2D Sz(Def->WidthCells * CellPx, Def->HeightCells * CellPx);
		if (bSel)
		{
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, Sz, FLinearColor(0.95f, 0.78f, 0.30f, 0.35f));
		}
		UTexture2D* Icon = Def->IconTexture.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Def->IconTexture);
		if (Icon)
		{
			LoadedTextures.AddUnique(Icon);
			UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
			Img->SetBrushFromTexture(Icon, false);
			Img->SetColorAndOpacity(FLinearColor::White);
			Img->SetVisibility(ESlateVisibility::HitTestInvisible);
			if (UCanvasPanelSlot* CS = DynamicCanvas->AddChildToCanvas(Img))
			{
				CS->SetPosition(P0 + FVector2D(1.f, 1.f)); CS->SetSize(Sz - FVector2D(2.f, 2.f));
			}
		}
		else
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, Def->DisplayName.ToString().Left(2), P0, Sz, KInvGold, 10, true, ETextJustify::Center);
		}
		if (Inst.Quantity > 1)
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::FromInt(Inst.Quantity), P0 + FVector2D(Sz.X - 22.f, Sz.Y - 15.f), FVector2D(20.f, 14.f), FLinearColor::White, 8, true, ETextJustify::Right);
		}
		if (Inst.Enhancement.UpgradeLevel > 0)
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("+%d"), Inst.Enhancement.UpgradeLevel), P0 + FVector2D(3.f, 1.f), FVector2D(30.f, 14.f), FLinearColor(1.0f, 0.86f, 0.35f), 8, true, ETextJustify::Left);
		}
		// UE-CP-107: badges de Excelente (E) e Set/Ancient (S) no tile do inventario
		if (Inst.Enhancement.HasExcellent())
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("E"), P0 + FVector2D(Sz.X - 12.f, 0.f), FVector2D(12.f, 12.f), FLinearColor(0.35f, 0.90f, 1.0f), 8, true, ETextJustify::Right);
		}
		if (Inst.Enhancement.HasSetOption())
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("S"), P0 + FVector2D(Sz.X - 12.f, 11.f), FVector2D(12.f, 12.f), FLinearColor(0.95f, 0.55f, 0.95f), 8, true, ETextJustify::Right);
		}
		UAoaClientButton* Btn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, Sz, [this, Id = Inst.InstanceId]() { SelectItem(Id); }, TEXT("row"), 1);
		if (Btn) { Btn->SetVisibility(ESlateVisibility::Visible); }
	}

	// Informacao do item selecionado + Zen
	InfoString.Empty();
	if (InfoText)
	{
		if (SelectedInstanceId.IsValid() && Inventory->FindById(SelectedInstanceId))
		{
			const FAoaItemInstance* Inst = Inventory->FindById(SelectedInstanceId);
			const FAoaItemDefinition* Def = Inst ? FAoaItemRegistry::Find(Inst->DefinitionId) : nullptr;
			FString InfoStr;
			if (Def)
			{
				InfoStr = FString::Printf(TEXT("%s%s  x%d"), *Def->DisplayName.ToString(), Inst->Enhancement.UpgradeLevel > 0 ? *FString::Printf(TEXT(" +%d"), Inst->Enhancement.UpgradeLevel) : TEXT(""), Inst->Quantity);
				if (Inst->Enhancement.Luck > 0) { InfoStr += TEXT(" Luck"); }
				if (Inst->Enhancement.AddOption > 0) { InfoStr += FString::Printf(TEXT(" AddOpt+%d"), Inst->Enhancement.AddOption); }
				if (Inst->Enhancement.Skill != 0) { InfoStr += TEXT(" Skill"); }
				if (Inst->Enhancement.HasExcellent()) { InfoStr += FString::Printf(TEXT(" Exc=0x%02X"), Inst->Enhancement.ExcellentBits()); }
				if (Inst->Enhancement.HasSetOption()) { InfoStr += FString::Printf(TEXT(" Set=%d"), Inst->Enhancement.SetOption); }
				if (Inst->Enhancement.IsHarmonyItem()) { InfoStr += FString::Printf(TEXT(" Harmony#%d.%d"), Inst->Enhancement.HarmonyIndex(), Inst->Enhancement.HarmonyLevel()); }
				if (Inst->Enhancement.Is380()) { InfoStr += TEXT(" 380"); }
				int32 ActiveSockets = 0;
				for (int32 Si = 0; Si < 5; ++Si) { const uint8 Sv = Inst->Enhancement.GetSocket(Si); if (Sv != 0xFF && Sv != 0xFE) { ++ActiveSockets; } }
				if (ActiveSockets > 0) { InfoStr += FString::Printf(TEXT(" Sockets=%d"), ActiveSockets); }
			}
			InfoString = InfoStr;
			InfoText->SetText(FText::FromString(InfoStr));
		}
		else { InfoText->SetText(FText::FromString(TEXT(""))); }
	}
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KInvErr : KInvOk));
	}
	if (ZenText) { ZenText->SetText(FText::AsNumber(Wallet ? Wallet->GetBalance() : int64(0))); }
	SummaryString = FString::Printf(TEXT("items=%d selected=%s equipped_weapon=%d armored=%d feedback=%s"), Snap.Items.Num(), *SelectedInstanceId.ToString(), (Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Weapon)) ? 1 : 0, (Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Armor)) ? 1 : 0, *Feedback);
}

void UAoaClassicInventoryWidget::LayoutGrid()
{
	const float X = KWinX, Y = KWinY, W = KWinW;
	const int32 Rows = Inventory ? FMath::Clamp(Inventory->GetRowCount(), UAoaInventoryComponent::BaseRows, UAoaInventoryComponent::MaxRows) : UAoaInventoryComponent::BaseRows;
	// altura util fixa (de Y+314 ate Y+566 = 252 px): 8 linhas -> 25 px; 12 -> 21 px; 16 -> 15.75 px
	CellPx = FMath::Min(25.f, 252.f / static_cast<float>(Rows));
	const float GridW = CellPx * 8.f;
	GridOrigin = FVector2D(X + (W - GridW) * 0.5f, Y + 314.f);
	for (int32 i = 0; i < GridBoxImages.Num(); ++i)
	{
		UImage* Img = GridBoxImages[i];
		if (!Img) { continue; }
		const int32 Gy = i / 8, Gx = i % 8;
		const bool bVisible = Gy < Rows;
		Img->SetVisibility(bVisible ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
		if (bVisible)
		{
			if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(Img->Slot))
			{
				CS->SetPosition(GridOrigin + FVector2D(Gx * CellPx, Gy * CellPx));
				CS->SetSize(FVector2D(CellPx, CellPx));
			}
		}
	}
}

void UAoaClassicInventoryWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt) { return; }
	LayoutGrid();
	RebuildItemLayer();
}

void UAoaClassicInventoryWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KInvErr : KInvOk));
	}
}

void UAoaClassicInventoryWidget::SelectItem(const FGuid& Id)
{
	SelectedInstanceId = Id;
	SetFeedback(TEXT(""), false);
	const FAoaItemInstance* Inst = Inventory ? Inventory->FindById(Id) : nullptr;
	const FAoaItemDefinition* Def = Inst ? FAoaItemRegistry::Find(Inst->DefinitionId) : nullptr;
	if (Def)
	{
		const int32 TomeClass = FAoaItemRegistry::SpellTomeClassIndex(Inst->DefinitionId);
		if (TomeClass >= 0)
		{
			const FString TomeCode = AAoaCharacter::ClassCodeFromIndex(TomeClass);
			const FString CharCode = OwnerCharacter ? OwnerCharacter->GetCharacterClassCode() : FString();
			FString Extra;
			if (!CharCode.IsEmpty() && CharCode != TomeCode) { Extra = FString::Printf(TEXT(" (classe atual: %s)"), *CharCode); }
			SetFeedback(FString::Printf(TEXT("%s selecionado - clique em Usar para aprender todas as magias de %s.%s"), *Def->DisplayName.ToString(), *TomeCode, *Extra), false);
		}
		else if (Def->IsEquippable()) { SetFeedback(FString::Printf(TEXT("%s selecionado - clique em um slot para equipar."), *Def->DisplayName.ToString()), false); }
		else { SetFeedback(FString::Printf(TEXT("%s selecionado."), *Def->DisplayName.ToString()), false); }
	}
	RebuildItemLayer();
}

void UAoaClassicInventoryWidget::HandleSlotClicked(int32 SlotIndex)
{
	if (SlotIndex == INDEX_NONE)
	{
		// Clique em slot com item selecionado: equipa (o dominio decide o slot correto pela definicao).
		if (SelectedInstanceId.IsValid()) { EquipSelected(); }
		return;
	}
	if (!EquipSlots.IsValidIndex(SlotIndex)) { return; }
	const EAoaEquipmentSlot ES = EquipSlots[SlotIndex].EquipSlot;
	if (SelectedInstanceId.IsValid())
	{
		EquipSelected();
		return;
	}
	if (ES != EAoaEquipmentSlot::None) { UnequipSlot(ES); }
}

void UAoaClassicInventoryWidget::DevSelectItemIndex(int32 Index)
{
	if (!Inventory) { return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.IsValidIndex(Index)) { SelectItem(Snap.Items[Index].InstanceId); }
}

void UAoaClassicInventoryWidget::DevEquipSelected() { EquipSelected(); }

void UAoaClassicInventoryWidget::DevUnequipDomainSlot(int32 SlotIndex)
{
	const TArray<EAoaEquipmentSlot> Slots = { EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield, EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots, EAoaEquipmentSlot::Wings };
	if (Slots.IsValidIndex(SlotIndex)) { UnequipSlot(Slots[SlotIndex]); }
}

void UAoaClassicInventoryWidget::EquipSelected()
{
	if (!Inventory || !Equipment || !SelectedInstanceId.IsValid()) { return; }
	const FAoaEquipResult R = Equipment->TryEquip(Inventory, SelectedInstanceId);
	if (R.bSuccess)
	{
		SelectedInstanceId.Invalidate();
		SetFeedback(FString::Printf(TEXT("Equipado: %s"), *R.Detail), false);
	}
	else
	{
		SetFeedback(FString::Printf(TEXT("Nao foi possivel equipar: %s"), *R.Detail), true);
	}
	RebuildItemLayer();
}

void UAoaClassicInventoryWidget::UnequipSlot(EAoaEquipmentSlot InSlot)
{
	if (!Inventory || !Equipment) { return; }
	if (!Equipment->HasEquipped(InSlot)) { return; }
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, InSlot);
	SetFeedback(R.bSuccess ? FString::Printf(TEXT("Desequipado: %s"), *R.Detail) : FString::Printf(TEXT("Falha ao desequipar: %s"), *R.Detail), !R.bSuccess);
	RebuildItemLayer();
}

void UAoaClassicInventoryWidget::OnUseClicked()
{
	if (!OwnerCharacter || !Inventory) { SetFeedback(TEXT("Uso de item indisponivel."), true); return; }
	if (!SelectedInstanceId.IsValid()) { SetFeedback(TEXT("Selecione um item no inventario para usar."), true); RebuildItemLayer(); return; }
	const FString R = OwnerCharacter->UseInventoryItem(SelectedInstanceId);
	const bool bOk = R.StartsWith(TEXT("use=1"));
	SelectedInstanceId.Invalidate();
	SetFeedback(OwnerCharacter->GetLastItemUseMessage(), !bOk);
	RebuildItemLayer();
}

FString UAoaClassicInventoryWidget::DevUseSelected()
{
	OnUseClicked();
	return Feedback;
}

void UAoaClassicInventoryWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
void UAoaClassicInventoryWidget::OnRepairClicked() { SetFeedback(TEXT("Equipamento em bom estado (durabilidade nao se aplica a este dominio)."), false); RebuildItemLayer(); }
void UAoaClassicInventoryWidget::OnExpandClicked()
{
	// Botao original "bau": abre a janela de Inventario Expandido (K)
	if (OwnerCharacter) { OwnerCharacter->ToggleClientExpandedInventoryPanel(); return; }
	SetFeedback(TEXT("Inventario expandido indisponivel."), true);
	RebuildItemLayer();
}

void UAoaClassicInventoryWidget::OnJewelsClicked()
{
	// UE-CP-107: abre a janela Jewels / Opcoes (F4) com Exc/Set e joias do item selecionado
	if (OwnerCharacter) { OwnerCharacter->ToggleClientJewelsPanel(); return; }
	SetFeedback(TEXT("Janela de joias indisponivel."), true);
	RebuildItemLayer();
}

FReply UAoaClassicInventoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::V || Key == EKeys::I || Key == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}
