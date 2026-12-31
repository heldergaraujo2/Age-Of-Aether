#include "UI/AoaClassicWarehouseWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemRowCodec.h"
#include "Items/AoaItemTypes.h"
#include "World/AoaWarehouseSubsystem.h"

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
	const FLinearColor KWhGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KWhText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KWhLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KWhErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KWhOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KWhX = 168.f, KWhY = 36.f, KWhW = 944.f, KWhH = 648.f;
	const float KWhGridX = KWhX + 28.f, KWhGridY = KWhY + 84.f, KWhCell = 24.f;
	const float KWhListX = KWhX + 260.f, KWhListW = KWhW - 286.f;
	const int32 KWhPerPage = 9;

	FString WhEquipSlotName(EAoaEquipmentSlot Slot)
	{
		switch (Slot)
		{
		case EAoaEquipmentSlot::Weapon: return TEXT("Arma");
		case EAoaEquipmentSlot::Shield: return TEXT("Escudo");
		case EAoaEquipmentSlot::Helm: return TEXT("Elmo");
		case EAoaEquipmentSlot::Armor: return TEXT("Armadura");
		case EAoaEquipmentSlot::Pants: return TEXT("Calca");
		case EAoaEquipmentSlot::Gloves: return TEXT("Luvas");
		case EAoaEquipmentSlot::Boots: return TEXT("Botas");
		case EAoaEquipmentSlot::Wings: return TEXT("Asas");
		default: return TEXT("?");
		}
	}
}

void UAoaClassicWarehouseWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicWarehouseWidget::NativeDestruct()
{
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	Super::NativeDestruct();
}

UTexture2D* UAoaClassicWarehouseWidget::LoadTex(const FString& Path)
{
	if (Path.IsEmpty()) { return nullptr; }
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *Path);
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

void UAoaClassicWarehouseWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("WhScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("WhDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WhCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KWhX, KWhY), FVector2D(KWhW, KWhH), TEXT("Armazem  (Z)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KWhX + KWhW - 40.f, KWhY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KWhGold);

	// titulos
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Armazem (DataServer)"), FVector2D(KWhGridX, KWhY + 62.f), FVector2D(200.f, 16.f), KWhGold, 10, true, ETextJustify::Left);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Mochila (inventario)"), FVector2D(KWhListX, KWhY + 62.f), FVector2D(240.f, 16.f), KWhGold, 10, true, ETextJustify::Left);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WhDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	const float GridBottom = KWhGridY + 15.f * KWhCell;
	StatusText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KWhListX, KWhY + 84.f), FVector2D(KWhListW, 64.f), KWhText, 10, false, ETextJustify::Left, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(KWhGridX, GridBottom + 10.f), FVector2D(40.f, 28.f), [this]() { OnPrevPageClicked(); }, TEXT("aba"), 10);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 2"), FVector2D(KWhGridX + 44.f, GridBottom + 15.f), FVector2D(104.f, 18.f), KWhGold, 10, true, ETextJustify::Center);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(KWhGridX + 152.f, GridBottom + 10.f), FVector2D(40.f, 28.f), [this]() { OnNextPageClicked(); }, TEXT("aba"), 10);

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KWhGridX, GridBottom + 46.f), FVector2D(240.f, 36.f), KWhLabel, 9, false, ETextJustify::Left, true);
	// painel de detalhes do item selecionado + equipamento do personagem (aprimoramento/upgrade)
	EquipText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KWhListX, KWhY + 152.f + KWhPerPage * 26.f + 40.f), FVector2D(KWhListW, 104.f), KWhText, 9, false, ETextJustify::Left, true);

	const float BY = KWhY + KWhH - 112.f;
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Guardar selecionado"), FVector2D(KWhListX, BY), FVector2D(168.f, 34.f), [this]() { OnDepositClicked(); }, TEXT("aba"), 10, KWhGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Retirar selecionado"), FVector2D(KWhListX + 176.f, BY), FVector2D(168.f, 34.f), [this]() { OnWithdrawClicked(); }, TEXT("aba"), 10, KWhGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Expansao de armazem"), FVector2D(KWhListX + 352.f, BY), FVector2D(170.f, 34.f), [this]() { OnExpandClicked(); }, TEXT("aba"), 9, KWhText);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("+Vault (teste)"), FVector2D(KWhListX + 530.f, BY), FVector2D(118.f, 34.f), [this]() { OnGrantClicked(); }, TEXT("aba"), 9, KWhText);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Atualizar"), FVector2D(KWhListX + 656.f, BY), FVector2D(100.f, 34.f), [this]() { OnReloadClicked(); }, TEXT("aba"), 9, KWhText);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KWhListX, BY + 42.f), FVector2D(KWhListW, 22.f), KWhOk, 10, false, ETextJustify::Left, true);

	bBuilt = true;
}

void UAoaClassicWarehouseWidget::SetContext(AAoaCharacter* InOwner)
{
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	OwnerCharacter = InOwner;
	Inventory = InOwner ? InOwner->GetInventory() : nullptr;
	UWorld* W = GetWorld();
	WhSys = W ? W->GetSubsystem<UAoaWarehouseSubsystem>() : nullptr;
	if (Inventory) { Inventory->OnInventoryChanged.AddUObject(this, &UAoaClassicWarehouseWidget::RefreshFromModel); }
	if (!bBuilt) { BuildTree(); }
	if (WhSys)
	{
		WhSys->ReloadConfig();
		WhSys->SetAccount(WhSys->ResolveAccount(OwnerCharacter));
		if (!WhSys->IsLoaded()) { WhSys->Reload(); }
	}
	Page = 0; InvPage = 0; SelectedInvId.Invalidate(); SelectedSlot = -1; Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicWarehouseWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(150)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KWhErr : KWhOk));
	}
}

void UAoaClassicWarehouseWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	DynamicCanvas->ClearChildren();
	if (!WhSys || !Inventory || !OwnerCharacter)
	{
		SummaryString = TEXT("warehouse=null");
		return;
	}
	const FString Account = WhSys->ResolveAccount(OwnerCharacter);
	const int32 Unlocked = WhSys->GetUnlockedSlots(Account);
	const int32 UnlockedRows = FMath::Clamp(Unlocked / 8, 8, 30);
	const bool bPageLocked = (Page == 1 && Unlocked <= UAoaWarehouseSubsystem::BaseSlots);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / 2"), Page + 1))); }

	// grade do armazem 8 x 15 (pagina 0 = linhas 0..14; pagina 1 = linhas 15..29)
	const int32 BaseRow = Page == 0 ? 0 : 15;
	for (int32 R = 0; R < 15; ++R)
	{
		for (int32 X = 0; X < 8; ++X)
		{
			const int32 SlotIdx = (BaseRow + R) * 8 + X;
			const FVector2D P0(KWhGridX + X * KWhCell, KWhGridY + R * KWhCell);
			const bool bLocked = SlotIdx >= Unlocked;
			const bool bSel = (SlotIdx == SelectedSlot);
			const FLinearColor Bg = bLocked ? FLinearColor(0.03f, 0.03f, 0.035f, 0.55f) : (bSel ? FLinearColor(0.35f, 0.27f, 0.10f, 0.95f) : FLinearColor(0.075f, 0.075f, 0.09f, 0.95f));
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, FVector2D(KWhCell - 1.f, KWhCell - 1.f), Bg);
			if (!bLocked)
			{
				AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, FVector2D(KWhCell - 1.f, KWhCell - 1.f), [this, SlotIdx]() { DevSelectWarehouseSlot(SlotIdx); }, TEXT("row"), 1);
			}
		}
	}
	if (!bPageLocked && WhSys->IsLoaded())
	{
		// desenha itens ancorados na pagina (inclui footprints que cruzam celulas)
		for (int32 S = 0; S < UAoaWarehouseSubsystem::SlotCount; ++S)
		{
			FAoaWarehouseSlotInfo Info;
			if (!WhSys->GetSlotInfo(S, Info) || Info.bEmpty) { continue; }
			const int32 AX = S % 8, AY = S / 8;
			const int32 RowBase = Page == 0 ? 0 : 15;
			const int32 RowEnd = RowBase + 15;
			if (AY + Info.Height <= RowBase || AY >= RowEnd) { continue; }
			const int32 DrawRow = FMath::Max(AY, RowBase) - RowBase;
			const int32 DrawRows = FMath::Min(AY + Info.Height, RowEnd) - FMath::Max(AY, RowBase);
			const FVector2D P0(KWhGridX + AX * KWhCell, KWhGridY + DrawRow * KWhCell);
			const FVector2D Sz(Info.Width * KWhCell - 1.f, DrawRows * KWhCell - 1.f);
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(FName(*Info.DefinitionId));
			const int32 PreviewIndex = Def
				? ItemLayer.Add(WidgetTree, DynamicCanvas, P0 + FVector2D(1.f, 1.f), Sz - FVector2D(2.f, 2.f), *Def, Info.Enhancement, PreviewMaterials)
				: INDEX_NONE;
			if (PreviewIndex == INDEX_NONE)
			{
				UTexture2D* Icon = Def ? LoadTex(Def->IconTexture) : nullptr;
				if (Icon)
				{
					UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
					Img->SetBrushFromTexture(Icon, false);
					Img->SetVisibility(ESlateVisibility::HitTestInvisible);
					if (UCanvasPanelSlot* CS = DynamicCanvas->AddChildToCanvas(Img)) { CS->SetPosition(P0 + FVector2D(1.f, 1.f)); CS->SetSize(Sz - FVector2D(2.f, 2.f)); }
				}
				else
				{
					AoaClientUi::AddText(WidgetTree, DynamicCanvas, Info.Name.Left(3), P0, Sz, KWhGold, 8, true, ETextJustify::Center);
				}
			}
			if (Info.Quantity > 1)
			{
				AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::FromInt(Info.Quantity), P0 + FVector2D(Sz.X - 20.f, Sz.Y - 14.f), FVector2D(18.f, 12.f), FLinearColor::White, 7, true, ETextJustify::Right);
			}
			// aprimoramento no tile do armazem: +N (upgrade), H (harmony) e S<n> (sockets ativos)
			if (Info.Enhancement.UpgradeLevel > 0)
			{
				AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("+%d"), Info.Enhancement.UpgradeLevel), P0 + FVector2D(3.f, 1.f), FVector2D(30.f, 14.f), FLinearColor(1.0f, 0.86f, 0.35f), 8, true, ETextJustify::Left);
			}
			int32 ActiveSockets = 0;
			for (int32 Si = 0; Si < 5; ++Si) { const uint8 Sv = Info.Enhancement.GetSocket(Si); if (Sv != 0xFF && Sv != 0xFE) { ++ActiveSockets; } }
			if (Info.Enhancement.HarmonyOption != 0 || ActiveSockets > 0)
			{
				const FString Badge = Info.Enhancement.HarmonyOption != 0
					? FString::Printf(TEXT("H%s"), ActiveSockets > 0 ? *FString::Printf(TEXT(" S%d"), ActiveSockets) : TEXT(""))
					: FString::Printf(TEXT("S%d"), ActiveSockets);
				AoaClientUi::AddText(WidgetTree, DynamicCanvas, Badge, P0 + FVector2D(2.f, Sz.Y - 14.f), FVector2D(Sz.X - 4.f, 12.f), FLinearColor(0.62f, 0.86f, 1.0f), 7, true, ETextJustify::Left);
			}
			UAoaClientButton* SlotBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, Sz, [this, S]() { DevSelectWarehouseSlot(S); }, TEXT("row"), 1);
			if (SlotBtn) { SlotBtn->SetVisibility(ESlateVisibility::Visible); }
			ItemLayer.Attach(PreviewIndex, SlotBtn);
		}
	}

	// lista do inventario (mochila) paginada
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	const int32 Total = Snap.Items.Num();
	const int32 TotalInvPages = FMath::Max(1, (Total + KWhPerPage - 1) / KWhPerPage);
	InvPage = FMath::Clamp(InvPage, 0, TotalInvPages - 1);
	const float LX = KWhListX, LY = KWhY + 152.f, LH = 26.f;
	for (int32 i = 0; i < KWhPerPage; ++i)
	{
		const int32 Idx = InvPage * KWhPerPage + i;
		if (Idx >= Total) { break; }
		const FAoaItemInstance& Inst = Snap.Items[Idx];
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		const FString EnhText = AoaItemRow::EnhancementText(Inst.Enhancement);
		const FString Label = FString::Printf(TEXT("%s%s x%d  [%s]  (%dx%d)"), Def ? *Def->DisplayName.ToString() : *Inst.DefinitionId.ToString(), EnhText.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" %s"), *EnhText), Inst.Quantity, *Inst.DefinitionId.ToString(), Def ? Def->WidthCells : 1, Def ? Def->HeightCells : 1);
		const bool bSel = (Inst.InstanceId == SelectedInvId);
		const int32 RowPreview = Def
			? ItemLayer.Add(WidgetTree, DynamicCanvas, FVector2D(LX + 1.f, LY + i * LH + 1.f), FVector2D(LH - 4.f, LH - 4.f), *Def, Inst.Enhancement, PreviewMaterials)
			: INDEX_NONE;
		UAoaClientButton* RowBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Label.Left(92), FVector2D(LX + 26.f, LY + i * LH), FVector2D(KWhListW - 26.f, LH - 2.f), [this, Id = Inst.InstanceId]()
		{
			SelectedInvId = Id;
			RefreshFromModel();
		}, bSel ? TEXT("row_active") : TEXT("row"), 9, bSel ? KWhGold : KWhText);
		if (RowBtn) { RowBtn->SetVisibility(ESlateVisibility::Visible); }
		ItemLayer.Attach(RowPreview, RowBtn);
	}
	if (Total == 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Inventario vazio."), FVector2D(LX, LY + 4.f), FVector2D(KWhListW, 20.f), KWhLabel, 10, false, ETextJustify::Left);
	}
	if (TotalInvPages > 1)
	{
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("<"), FVector2D(LX, LY + KWhPerPage * LH + 4.f), FVector2D(36.f, 26.f), [this]() { InvPage = FMath::Max(0, InvPage - 1); RefreshFromModel(); }, TEXT("aba"), 9);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Mochila %d / %d"), InvPage + 1, TotalInvPages), FVector2D(LX + 42.f, LY + KWhPerPage * LH + 8.f), FVector2D(140.f, 18.f), KWhGold, 9, true, ETextJustify::Center);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(">"), FVector2D(LX + 188.f, LY + KWhPerPage * LH + 4.f), FVector2D(36.f, 26.f), [this, TotalInvPages]() { InvPage = FMath::Min(TotalInvPages - 1, InvPage + 1); RefreshFromModel(); }, TEXT("aba"), 9);
	}

	// status
	FString Status = FString::Printf(TEXT("Conta: %s   Conexao: %s   Armazem: %s   Celulas liberadas: %d/%d\n"),
		*Account, WhSys->IsConnected() ? TEXT("online") : TEXT("offline"), WhSys->IsLoaded() ? TEXT("carregado") : TEXT("carregando..."), Unlocked, UAoaWarehouseSubsystem::SlotCount);
	if (bPageLocked) { Status += TEXT("Pagina 2 bloqueada: use a Vault Expansion Certificate (mu.7331) para expandir o armazem (ExtWarehouse=1)."); }
	else if (!WhSys->IsLoaded()) { Status += TEXT("Aguardando resposta do DataServer (C1 05 00 / C2 05 00)..."); }
	else { Status += FString::Printf(TEXT("Itens guardados: %d   Dinheiro: %lld   %s"), WhSys->GetSlots(Account, 0).Num() + WhSys->GetSlots(Account, 1).Num(), static_cast<int64>(0), *WhSys->GetCounters()); }
	if (StatusText) { StatusText->SetText(FText::FromString(Status)); }

	FString Info;
	SelectedEnhancement.Empty();
	if (SelectedSlot >= 0)
	{
		FAoaWarehouseSlotInfo SI;
		if (WhSys->GetSlotInfo(SelectedSlot, SI))
		{
			SelectedEnhancement = SI.EnhancementText;
			Info = SI.bEmpty
				? FString::Printf(TEXT("Slot %d: vazio"), SelectedSlot)
				: FString::Printf(TEXT("Slot %d: %s x%d (mu.%d) %dx%d%s"), SelectedSlot, *SI.Name, SI.Quantity, SI.ItemId, SI.Width, SI.Height, SI.EnhancementText.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("\n[%s]"), *SI.EnhancementText));
		}
	}
	else { Info = TEXT("Selecione um slot do armazem ou um item da mochila."); }
	if (InfoText) { InfoText->SetText(FText::FromString(Info)); }

	// detalhes do item selecionado na mochila (aprimoramento completo)
	FString InvDetail;
	FString SelectedInvEnh;
	if (SelectedInvId.IsValid())
	{
		for (const FAoaItemInstance& Inst : Snap.Items)
		{
			if (Inst.InstanceId != SelectedInvId) { continue; }
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
			SelectedInvEnh = AoaItemRow::EnhancementText(Inst.Enhancement);
			InvDetail = FString::Printf(TEXT("Mochila: %s%s x%d [%s]"), Def ? *Def->DisplayName.ToString() : *Inst.DefinitionId.ToString(), SelectedInvEnh.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" %s"), *SelectedInvEnh), Inst.Quantity, *Inst.DefinitionId.ToString());
			break;
		}
	}

	// equipamento do personagem com aprimoramento (arma/escudo/elmo/armadura/calca/luvas/botas/asas)
	FString Equip;
	int32 EquipCount = 0;
	if (UAoaEquipmentComponent* Eq = OwnerCharacter->GetEquipment())
	{
		const TArray<FAoaEquippedEntry> Entries = Eq->GetEquippedEntriesCopy();
		for (const FAoaEquippedEntry& Entry : Entries)
		{
			if (Entry.Slot == EAoaEquipmentSlot::None) { continue; }
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Entry.DefinitionId);
			const FString Enh = AoaItemRow::EnhancementText(Entry.Enhancement);
			if (EquipCount > 0) { Equip += TEXT(" | "); }
			Equip += FString::Printf(TEXT("%s: %s%s"), *WhEquipSlotName(Entry.Slot), Def ? *Def->DisplayName.ToString() : *Entry.DefinitionId.ToString(), Enh.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" %s"), *Enh));
			++EquipCount;
		}
	}
	EquipSummary = EquipCount > 0 ? Equip : FString(TEXT("Equipamento: nenhum item equipado"));
	DetailsString = (InvDetail.IsEmpty() ? FString(TEXT("Mochila: nenhum item selecionado")) : InvDetail) + TEXT("\n") + EquipSummary;
	if (EquipText) { EquipText->SetText(FText::FromString(DetailsString)); }

	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(150)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KWhErr : KWhOk));
	}
	SummaryString = FString::Printf(TEXT("connected=%d loaded=%d account=%s page=%d/2 unlocked=%d items=%d invItems=%d invPage=%d/%d selInv=%s selSlot=%d feedback=%s selEnh=%s selInvEnh=%s equip=%d equipSummary=%s"),
		WhSys->IsConnected() ? 1 : 0, WhSys->IsLoaded() ? 1 : 0, *Account, Page + 1, Unlocked,
		WhSys->IsLoaded() ? (WhSys->GetSlots(Account, 0).Num() + WhSys->GetSlots(Account, 1).Num()) : -1, Total, InvPage + 1, TotalInvPages,
		*SelectedInvId.ToString(), SelectedSlot, *Feedback.Left(100),
		*SelectedEnhancement.Left(80), *SelectedInvEnh.Left(80), EquipCount, *EquipSummary.Left(200));
}

void UAoaClassicWarehouseWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	RebuildDynamic();
}

void UAoaClassicWarehouseWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	ItemLayer.Tick();
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.5f) {
		TickAccum = 0.f;
		// Nao reconstruir enquanto o mouse esta sobre um item: preserva a previa dinamica (rotacao) e o tooltip.
		if (!ItemLayer.IsHovering() && AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter, WhSys ? WhSys->GetSummary(OwnerCharacter) : FString())) { RefreshFromModel(); }
	}
}

FReply UAoaClassicWarehouseWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Z || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FString UAoaClassicWarehouseWidget::DevDepositIndex(int32 Index)
{
	if (!WhSys || !OwnerCharacter) { return TEXT("deposit=unavailable"); }
	const FString R = WhSys->DepositInventoryIndex(OwnerCharacter, Index);
	SetFeedback(R, !R.Contains(TEXT("deposit=ok")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicWarehouseWidget::DevWithdrawSlot(int32 SlotIndex)
{
	if (!WhSys || !OwnerCharacter) { return TEXT("withdraw=unavailable"); }
	const FString R = WhSys->WithdrawSlot(OwnerCharacter, SlotIndex);
	SetFeedback(R, !R.Contains(TEXT("withdraw=ok")));
	RefreshFromModel();
	return R;
}

void UAoaClassicWarehouseWidget::DevSelectInventoryIndex(int32 Index)
{
	if (!Inventory) { return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.IsValidIndex(Index)) { SelectedInvId = Snap.Items[Index].InstanceId; RefreshFromModel(); }
}

void UAoaClassicWarehouseWidget::DevSelectWarehouseSlot(int32 SlotIndex) { SelectedSlot = SlotIndex; RefreshFromModel(); }
void UAoaClassicWarehouseWidget::DevSetPage(int32 NewPage) { Page = FMath::Clamp(NewPage, 0, 1); SelectedSlot = -1; RefreshFromModel(); }
void UAoaClassicWarehouseWidget::DevReload() { if (WhSys) { WhSys->Reload(); } RefreshFromModel(); }

FString UAoaClassicWarehouseWidget::DevGrantExpand()
{
	if (!WhSys || !OwnerCharacter) { return TEXT("grant=unavailable"); }
	const FString R = WhSys->GrantExpandItem(OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("grant=ok")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicWarehouseWidget::DevExpand()
{
	if (!WhSys || !OwnerCharacter) { return TEXT("expand=unavailable"); }
	const FString R = WhSys->ExpandWarehouse(OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("expand=ok")));
	RefreshFromModel();
	return R;
}

void UAoaClassicWarehouseWidget::OnDepositClicked()
{
	if (!WhSys || !OwnerCharacter) { return; }
	if (!SelectedInvId.IsValid()) { SetFeedback(TEXT("Selecione um item na mochila primeiro."), true); return; }
	const FString R = WhSys->DepositItem(OwnerCharacter, SelectedInvId);
	SetFeedback(R, !R.Contains(TEXT("deposit=ok")));
	if (R.Contains(TEXT("deposit=ok"))) { SelectedInvId.Invalidate(); }
	RefreshFromModel();
}

void UAoaClassicWarehouseWidget::OnWithdrawClicked()
{
	if (!WhSys || !OwnerCharacter) { return; }
	if (SelectedSlot < 0) { SetFeedback(TEXT("Selecione um slot do armazem primeiro."), true); return; }
	const FString R = WhSys->WithdrawSlot(OwnerCharacter, SelectedSlot);
	SetFeedback(R, !R.Contains(TEXT("withdraw=ok")));
	if (R.Contains(TEXT("withdraw=ok"))) { SelectedSlot = -1; }
	RefreshFromModel();
}

void UAoaClassicWarehouseWidget::OnExpandClicked() { DevExpand(); }
void UAoaClassicWarehouseWidget::OnGrantClicked() { DevGrantExpand(); }
void UAoaClassicWarehouseWidget::OnReloadClicked() { DevReload(); }
void UAoaClassicWarehouseWidget::OnPrevPageClicked() { DevSetPage(Page - 1); }
void UAoaClassicWarehouseWidget::OnNextPageClicked() { DevSetPage(Page + 1); }
void UAoaClassicWarehouseWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
