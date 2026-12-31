#include "UI/AoaClassicExpandedInventoryWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "World/AoaExpandedInventorySubsystem.h"
#include "Social/AoaSocialComponent.h"
#include "UObject/UObjectGlobals.h"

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
	const FLinearColor KExGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KExText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KExLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KExErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KExOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KExX = 240.f, KExY = 40.f, KExW = 800.f, KExH = 640.f;
	const float KExGridX = KExX + 24.f, KExGridY = KExY + 84.f;
	const float KExCell = 22.f;
	const int32 KExMaxRows = 16;
}

void UAoaClassicExpandedInventoryWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicExpandedInventoryWidget::NativeDestruct()
{
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	Super::NativeDestruct();
}

UTexture2D* UAoaClassicExpandedInventoryWidget::LoadTex(const FString& Path)
{
	if (Path.IsEmpty()) { return nullptr; }
	UTexture2D* T = LoadObject<UTexture2D>(nullptr, *Path);
	if (T) { LoadedTextures.AddUnique(T); }
	return T;
}

void UAoaClassicExpandedInventoryWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("ExScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("ExDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ExCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KExX, KExY), FVector2D(KExW, KExH), TEXT("Inventario Expandido (K)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KExX + KExW - 40.f, KExY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KExGold);

	// camada estatica das celulas (desenhada no RebuildGrid)
	CellLayer = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass(), TEXT("ExCellLayer"));
	CellLayer->SetVisibility(ESlateVisibility::Collapsed);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("ExDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	const float RX = KExX + 224.f, RW = KExW - 250.f;
	StatusText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(RX, KExY + 86.f), FVector2D(RW, 92.f), KExText, 11, false, ETextJustify::Left, true);
	HintText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(RX, KExY + 186.f), FVector2D(RW, 150.f), KExLabel, 10, false, ETextJustify::Left, true);
	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KExGridX, KExGridY + KExCell * KExMaxRows + 8.f), FVector2D(200.f, 20.f), KExGold, 9, true, ETextJustify::Left, true);

	const float BX = RX, BY = KExY + KExH - 130.f;
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Usar item de expansao"), FVector2D(BX, BY), FVector2D(210.f, 38.f), [this]() { OnExpandClicked(); }, TEXT("aba"), 11, KExGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Adicionar item (teste)"), FVector2D(BX + 224.f, BY), FVector2D(200.f, 38.f), [this]() { OnGrantClicked(); }, TEXT("aba"), 10, KExText);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Fechar"), FVector2D(BX + 438.f, BY), FVector2D(96.f, 38.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KExText);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(BX, BY + 46.f), FVector2D(RW, 24.f), KExOk, 10, false, ETextJustify::Left, true);

	bBuilt = true;
}

void UAoaClassicExpandedInventoryWidget::SetContext(AAoaCharacter* InOwner)
{
	if (Inventory) { Inventory->OnInventoryChanged.RemoveAll(this); }
	OwnerCharacter = InOwner;
	Inventory = InOwner ? InOwner->GetInventory() : nullptr;
	UWorld* W = GetWorld();
	ExpSys = W ? W->GetSubsystem<UAoaExpandedInventorySubsystem>() : nullptr;
	if (Inventory) { Inventory->OnInventoryChanged.AddUObject(this, &UAoaClassicExpandedInventoryWidget::RefreshFromModel); }
	if (!bBuilt) { BuildTree(); }
	if (ExpSys)
	{
		ExpSys->ReloadConfig();
		ExpSys->ApplyToCharacter(OwnerCharacter);
	}
	Feedback.Empty(); bFeedbackError = false; SelectedInstanceId.Invalidate(); LastRows = -1;
	RefreshFromModel();
}

void UAoaClassicExpandedInventoryWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(140)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KExErr : KExOk));
	}
}

void UAoaClassicExpandedInventoryWidget::RebuildGrid()
{
	if (!DynamicCanvas) { return; }
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	DynamicCanvas->ClearChildren();
	if (!ExpSys || !Inventory || !OwnerCharacter) { SummaryString = TEXT("expanded=null"); return; }
	const FString Account = ExpSys->ResolveAccount(OwnerCharacter);
	FString CharName = OwnerCharacter->GetSocial() ? OwnerCharacter->GetSocial()->GetPlayerName() : FString();
	if (CharName.IsEmpty()) { CharName = TEXT("Aventureiro"); }
	const int32 Expansions = ExpSys->GetExpansions(Account, CharName);
	const int32 MaxExp = ExpSys->GetMaxExpansions();
	const int32 Rows = FMath::Clamp(Inventory->GetRowCount(), 8, KExMaxRows);
	const int32 UnlockedRows = FMath::Clamp(8 + MaxExp * ExpSys->GetRowsPerExpansion(), 8, KExMaxRows);
	LastRows = Rows;

	UTexture2D* BoxTex = nullptr;
	{
		const FString Pkg = TEXT("T_LEG_newui_item_box");
		BoxTex = LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientLegacy/%s.%s"), *Pkg, *Pkg));
		if (BoxTex) { LoadedTextures.AddUnique(BoxTex); }
	}
	for (int32 Y = 0; Y < KExMaxRows; ++Y)
	{
		for (int32 X = 0; X < 8; ++X)
		{
			const FVector2D P0(KExGridX + X * KExCell, KExGridY + Y * KExCell);
			const bool bActive = Y < Rows;
			const bool bUnlockable = !bActive && Y < UnlockedRows;
			if (bActive)
			{
				if (BoxTex)
				{
					UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
					Img->SetBrushFromTexture(BoxTex, false);
					Img->SetColorAndOpacity(FLinearColor(0.95f, 0.95f, 0.97f, 1.f));
					Img->SetVisibility(ESlateVisibility::HitTestInvisible);
					if (UCanvasPanelSlot* CS = DynamicCanvas->AddChildToCanvas(Img)) { CS->SetPosition(P0); CS->SetSize(FVector2D(KExCell, KExCell)); }
				}
				else
				{
					AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, FVector2D(KExCell, KExCell), FLinearColor(0.08f, 0.08f, 0.10f, 0.95f));
				}
			}
			else
			{
				AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, FVector2D(KExCell, KExCell), bUnlockable ? FLinearColor(0.10f, 0.08f, 0.04f, 0.55f) : FLinearColor(0.03f, 0.03f, 0.035f, 0.45f));
				if (bUnlockable && X == 0)
				{
					AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("linha %d (bloqueada)"), Y + 1), P0 + FVector2D(4.f, 2.f), FVector2D(160.f, 16.f), KExLabel, 7, false, ETextJustify::Left);
				}
			}
		}
	}

	// itens (todas as linhas liberadas)
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (!Def) { continue; }
		if (Inst.AnchorY >= Rows) { continue; }
		const FVector2D P0(KExGridX + Inst.AnchorX * KExCell, KExGridY + Inst.AnchorY * KExCell);
		const FVector2D Sz(Def->WidthCells * KExCell, Def->HeightCells * KExCell);
		const bool bSel = Inst.InstanceId == SelectedInstanceId;
		if (bSel) { AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P0, Sz, FLinearColor(0.95f, 0.78f, 0.30f, 0.35f)); }
		const int32 PreviewIndex = ItemLayer.Add(WidgetTree, DynamicCanvas, P0 + FVector2D(1.f, 1.f), Sz - FVector2D(2.f, 2.f), *Def, Inst.Enhancement, PreviewMaterials);
		if (PreviewIndex == INDEX_NONE)
		{
			UTexture2D* Icon = LoadTex(Def->IconTexture);
			if (Icon)
			{
				UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
				Img->SetBrushFromTexture(Icon, false);
				Img->SetVisibility(ESlateVisibility::HitTestInvisible);
				if (UCanvasPanelSlot* CS = DynamicCanvas->AddChildToCanvas(Img)) { CS->SetPosition(P0 + FVector2D(1.f, 1.f)); CS->SetSize(Sz - FVector2D(2.f, 2.f)); }
			}
			else
			{
				AoaClientUi::AddText(WidgetTree, DynamicCanvas, Def->DisplayName.ToString().Left(2), P0, Sz, KExGold, 9, true, ETextJustify::Center);
			}
		}
		if (Inst.Quantity > 1)
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::FromInt(Inst.Quantity), P0 + FVector2D(Sz.X - 20.f, Sz.Y - 13.f), FVector2D(18.f, 12.f), FLinearColor::White, 7, true, ETextJustify::Right);
		}
		if (Inst.Enhancement.UpgradeLevel > 0)
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("+%d"), Inst.Enhancement.UpgradeLevel), P0 + FVector2D(3.f, 1.f), FVector2D(30.f, 14.f), FLinearColor(1.0f, 0.86f, 0.35f), 7, true, ETextJustify::Left);
		}
		UAoaClientButton* ItemBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P0, Sz, [this, Id = Inst.InstanceId]()
		{
			SelectedInstanceId = Id;
			RefreshFromModel();
		}, TEXT("row"), 1);
		if (ItemBtn) { ItemBtn->SetVisibility(ESlateVisibility::Visible); }
		ItemLayer.Attach(PreviewIndex, ItemBtn);
	}

	if (StatusText)
	{
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("Conta: %s   Personagem: %s\nExpansoes: %d / %d   (+%d linhas por expansao)\nGrade: 8 x %d = %d celulas (maximo 8 x %d)"),
			*Account, *CharName, Expansions, MaxExp, ExpSys->GetRowsPerExpansion(), Rows, Rows * 8, UnlockedRows)));
	}
	if (HintText)
	{
		HintText->SetText(FText::FromString(FString::Printf(TEXT("Item original de expansao: %s (Inventory Expansion / Magic Backpack).\nCompre no MU Cash Shop (X) e use aqui, ou use o botao de teste para adicionar.\nCada uso consome 1 item e libera +%d linhas (%d celulas).\nAs linhas bloqueadas ficam visiveis abaixo da grade liberada."),
			*ExpSys->GetExpandItemsText(), ExpSys->GetRowsPerExpansion(), ExpSys->GetRowsPerExpansion() * 8)));
	}
	if (InfoText)
	{
		FString Info;
		if (SelectedInstanceId.IsValid())
		{
			if (const FAoaItemInstance* Inst = Inventory->FindById(SelectedInstanceId))
			{
				const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst->DefinitionId);
				Info = Def ? FString::Printf(TEXT("%s x%d [%s]"), *Def->DisplayName.ToString(), Inst->Quantity, *Inst->DefinitionId.ToString()) : FString();
			}
		}
		InfoText->SetText(FText::FromString(Info.Left(60)));
	}
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(140)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KExErr : KExOk));
	}
	SummaryString = FString::Printf(TEXT("account=%s char=%s expansions=%d/%d rows=%d cells=%d maxRows=%d items=%d selected=%s feedback=%s"),
		*Account, *CharName, Expansions, MaxExp, Rows, Rows * 8, UnlockedRows, Snap.Items.Num(), *SelectedInstanceId.ToString(), *Feedback.Left(80));
}

void UAoaClassicExpandedInventoryWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	RebuildGrid();
}

void UAoaClassicExpandedInventoryWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	ItemLayer.Tick();
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.6f) {
		TickAccum = 0.f;
		if (!ItemLayer.IsHovering() && AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter)) { RefreshFromModel(); }
	}
}

FReply UAoaClassicExpandedInventoryWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::K || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FString UAoaClassicExpandedInventoryWidget::DevExpand()
{
	if (!ExpSys || !OwnerCharacter) { return TEXT("expand=unavailable"); }
	const FString R = ExpSys->TryExpandWithItem(OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("expand=ok")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicExpandedInventoryWidget::DevGrant()
{
	if (!ExpSys || !OwnerCharacter) { return TEXT("grant=unavailable"); }
	const FString R = ExpSys->GrantExpandItem(OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("grant=ok")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicExpandedInventoryWidget::DevReset()
{
	if (!ExpSys || !OwnerCharacter) { return TEXT("reset=unavailable"); }
	const FString R = ExpSys->ResetCharacter(OwnerCharacter);
	SetFeedback(R, false);
	RefreshFromModel();
	return R;
}

void UAoaClassicExpandedInventoryWidget::DevSelectItemIndex(int32 Index)
{
	if (!Inventory) { return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.IsValidIndex(Index)) { SelectedInstanceId = Snap.Items[Index].InstanceId; RefreshFromModel(); }
}

void UAoaClassicExpandedInventoryWidget::OnExpandClicked() { DevExpand(); }
void UAoaClassicExpandedInventoryWidget::OnGrantClicked() { DevGrant(); }
void UAoaClassicExpandedInventoryWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
