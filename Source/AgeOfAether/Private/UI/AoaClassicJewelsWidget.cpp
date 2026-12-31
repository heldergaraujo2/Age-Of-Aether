#include "UI/AoaClassicJewelsWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "World/AoaItemEnhanceSubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Input/Events.h"
#include "Input/Reply.h"

namespace
{
	const FLinearColor KJwGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KJwText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KJwLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KJwOk(0.56f, 0.92f, 0.60f, 1.f);
	const FLinearColor KJwErr(1.0f, 0.48f, 0.34f, 1.f);
	const float KJwX = 210.f, KJwY = 56.f, KJwW = 860.f, KJwH = 620.f;
}

void UAoaClassicJewelsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicJewelsWidget::NativeDestruct()
{
	Super::NativeDestruct();
}

void UAoaClassicJewelsWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("JwScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("JwDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("JwInnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("JwInnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("JwCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KJwX, KJwY), FVector2D(KJwW, KJwH), TEXT("Jewels / Opcoes  (F4)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KJwX + KJwW - 40.f, KJwY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KJwGold);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("JwDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	// Painel direito: detalhes completos do item selecionado (Exc/Set/Skill/Harmony/380/sockets/mods)
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(KJwX + 396.f, KJwY + 76.f), FVector2D(KJwW - 420.f, 228.f), FLinearColor(0.045f, 0.045f, 0.06f, 0.94f));
	DetailsText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KJwX + 406.f, KJwY + 82.f), FVector2D(KJwW - 440.f, 216.f), KJwText, 9, false, ETextJustify::Left, true);

	// Rodape: pagina + dica + feedback
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(KJwX + 24.f, KJwY + 446.f), FVector2D(180.f, 20.f), KJwGold, 10, true, ETextJustify::Center);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(KJwX + 24.f, KJwY + 468.f), FVector2D(44.f, 28.f), [this]() { DevPrevPage(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(KJwX + 160.f, KJwY + 468.f), FVector2D(44.f, 28.f), [this]() { DevNextPage(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Atualizar"), FVector2D(KJwX + 214.f, KJwY + 466.f), FVector2D(120.f, 32.f), [this]() { RefreshFromModel(); }, TEXT("aba"), 9, KJwText);

	HintText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Selecione um item na lista e use uma joia: Bless +0..+6 (100%), Soul +0..+9 (pode cair), Life AddOpt +0..+7, Harmonia, Refinar/Refinar+ (Smelt). Joias sao consumidas do inventario; Exc/Set/Skill/Harmony/380/sockets sao exibidos do item real."), FVector2D(KJwX + 24.f, KJwY + 504.f), FVector2D(KJwW - 48.f, 32.f), KJwLabel, 8, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KJwX + 24.f, KJwY + 540.f), FVector2D(KJwW - 48.f, 22.f), KJwOk, 9, false, ETextJustify::Left, true);

	bBuilt = true;
}

void UAoaClassicJewelsWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	if (!bBuilt) { BuildTree(); }
	SelectedInstanceId.Invalidate();
	SelectedIndex = 0; Page = 0; Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicJewelsWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(170)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KJwErr : KJwOk));
	}
}

FString UAoaClassicJewelsWidget::ExcellentBitsText(int32 Excellent)
{
	const int32 Bits = Excellent & 0x3F;
	FString Out;
	for (int32 b = 0; b < 6; ++b) { if ((Bits & (1 << b)) != 0) { Out += (Out.IsEmpty() ? TEXT("") : TEXT(",")) + FString::FromInt(b); } }
	return Out.IsEmpty() ? FString(TEXT("nenhum")) : Out;
}

FString UAoaClassicJewelsWidget::FormatItemDetails(const FAoaItemInstance& Inst, const FAoaItemDefinition& Def) const
{
	const FAoaItemEnhancement& E = Inst.Enhancement;
	FString Out = FString::Printf(TEXT("%s  (mu.%d)  x%d  [%s]\n"), *Def.DisplayName.ToString(), Def.MuItemId, Inst.Quantity, *Inst.DefinitionId.ToString());
	Out += FString::Printf(TEXT("Upgrade: +%d | Luck: %d | AddOpt: +%d | Skill: %d\n"), E.UpgradeLevel, E.Luck, E.AddOption, E.Skill);
	Out += FString::Printf(TEXT("Excellent: 0x%02X bits=[%s]\n"), E.ExcellentBits(), *ExcellentBitsText(E.Excellent));
	Out += FString::Printf(TEXT("Set/Ancient: %d%s\n"), E.SetOption, E.SetOption != 0 ? TEXT(" (opcao de conjunto ativa)") : TEXT(""));
	Out += FString::Printf(TEXT("Harmony: %s (idx=%d nivel=%d) | 380: %s\n"),
		E.IsHarmonyItem() ? TEXT("ativa") : TEXT("nao"), E.HarmonyIndex(), E.HarmonyLevel(), E.Is380() ? TEXT("ON") : TEXT("OFF"));
	int32 ActiveSockets = 0, EmptySockets = 0, TotalSockets = 0;
	for (int32 i = 0; i < 5; ++i)
	{
		const uint8 S = E.GetSocket(i);
		if (S == 0xFF) { continue; }
		++TotalSockets;
		if (S == 0xFE) { ++EmptySockets; } else { ++ActiveSockets; }
	}
	Out += FString::Printf(TEXT("Sockets: %d (ativos=%d vazios=%d) | SocketBonus: %s\n"), TotalSockets, ActiveSockets, EmptySockets, E.SocketBonus != 255 ? *FString::FromInt(E.SocketBonus) : TEXT("nenhum"));
	if (UWorld* W = GetWorld())
	{
		if (const UAoaItemEnhanceSubsystem* EH = W->GetSubsystem<UAoaItemEnhanceSubsystem>())
		{
			Out += FString::Printf(TEXT("Mods: ATQ +%d | DEF +%d | HP +%d | MP +%d\n"), EH->ComputeMods(Def, E).Attack, EH->ComputeMods(Def, E).Defense, EH->ComputeMods(Def, E).MaxHP, EH->ComputeMods(Def, E).MaxMana);
			Out += EH->DescribeInventoryItem(OwnerCharacter, SelectedIndex).Left(360);
		}
	}
	return Out;
}

int32 UAoaClassicJewelsWidget::ResolveSelectedIndex(const TArray<FAoaItemInstance>& Items)
{
	if (SelectedInstanceId.IsValid())
	{
		for (int32 i = 0; i < Items.Num(); ++i) { if (Items[i].InstanceId == SelectedInstanceId) { return i; } }
	}
	SelectedIndex = FMath::Clamp(SelectedIndex, 0, FMath::Max(0, Items.Num() - 1));
	if (Items.IsValidIndex(SelectedIndex)) { SelectedInstanceId = Items[SelectedIndex].InstanceId; }
	return SelectedIndex;
}

void UAoaClassicJewelsWidget::RebuildDynamic()
{
	if (!DynamicCanvas || !OwnerCharacter || !OwnerCharacter->GetInventory()) { SummaryString = TEXT("jewels=null"); return; }
	DynamicCanvas->ClearChildren();
	const UAoaInventoryComponent* Inv = OwnerCharacter->GetInventory();
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	const int32 Total = Snap.Items.Num();
	PageCount = FMath::Max(1, (Total + PerPage - 1) / PerPage);
	Page = FMath::Clamp(Page, 0, PageCount - 1);
	if (Total == 0) { SelectedIndex = 0; SelectedInstanceId.Invalidate(); }
	else { SelectedIndex = ResolveSelectedIndex(Snap.Items); SelectedIndex = FMath::Clamp(SelectedIndex, 0, Total - 1); }
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, PageCount))); }

	// Lista de itens (esquerda)
	const int32 Start = Page * PerPage;
	for (int32 i = 0; i < PerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (!Snap.Items.IsValidIndex(Idx)) { break; }
		const FAoaItemInstance& It = Snap.Items[Idx];
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(It.DefinitionId);
		if (!Def) { continue; }
		const bool bSel = (Idx == SelectedIndex);
		FString Row = FString::Printf(TEXT("+%d %s"), It.Enhancement.UpgradeLevel, *Def->DisplayName.ToString());
		if (It.Quantity > 1) { Row += FString::Printf(TEXT(" x%d"), It.Quantity); }
		if (It.Enhancement.HasExcellent()) { Row += FString::Printf(TEXT("  Exc=0x%x"), It.Enhancement.ExcellentBits()); }
		if (It.Enhancement.HasSetOption()) { Row += FString::Printf(TEXT("  Set=%d"), It.Enhancement.SetOption); }
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row.Left(44), FVector2D(KJwX + 24.f, KJwY + 78.f + i * 36.f), FVector2D(360.f, 33.f), [this, Id = It.InstanceId, Index = Idx]()
		{
			SelectedInstanceId = Id; SelectedIndex = Index; Feedback.Empty(); bFeedbackError = false; RefreshFromModel();
		}, bSel ? TEXT("row_active") : TEXT("row"), 9, bSel ? KJwGold : KJwText);
	}
	if (Total == 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Inventario vazio - adquira itens/joias primeiro."), FVector2D(KJwX + 24.f, KJwY + 84.f), FVector2D(360.f, 40.f), KJwLabel, 9, false, ETextJustify::Left, true);
	}

	// Botoes de joias (direita, 2 colunas x 4 linhas)
	struct FJwOp { const TCHAR* Label; const TCHAR* Kind; };
	static const FJwOp Ops[6] = {
		{ TEXT("+ Bless (Jewel of Bless)"), TEXT("bless") }, { TEXT("+ Soul (Jewel of Soul)"), TEXT("soul") },
		{ TEXT("+ Life (Jewel of Life)"), TEXT("life") }, { TEXT("Harmonia (Jewel of Harmony)"), TEXT("harmony") },
		{ TEXT("Refinar (Smelt Low)"), TEXT("smelt_low") }, { TEXT("Refinar+ (Smelt High)"), TEXT("smelt_high") } };
	for (int32 k = 0; k < 6; ++k)
	{
		const int32 Col = k % 2, Row = k / 2;
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Ops[k].Label, FVector2D(KJwX + 396.f + Col * 216.f, KJwY + 312.f + Row * 40.f), FVector2D(208.f, 35.f), [this, K = FString(Ops[k].Kind)]() { DevUseJewel(K, -1); }, TEXT("aba"), 9, KJwGold);
	}
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Abrir Chaos Mix (M)"), FVector2D(KJwX + 396.f, KJwY + 436.f), FVector2D(208.f, 33.f), [this]()
	{
		if (OwnerCharacter) { OwnerCharacter->ToggleClientChaosMixPanel(); }
	}, TEXT("aba"), 9, KJwText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Fechar (F4)"), FVector2D(KJwX + 612.f, KJwY + 436.f), FVector2D(208.f, 33.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 9, KJwText);

	// Detalhes do item selecionado
	DetailString = TEXT("Nenhum item selecionado.");
	if (Snap.Items.IsValidIndex(SelectedIndex))
	{
		const FAoaItemInstance& It = Snap.Items[SelectedIndex];
		if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(It.DefinitionId)) { DetailString = FormatItemDetails(It, *Def); }
	}
	if (DetailsText) { DetailsText->SetText(FText::FromString(DetailString.Left(620))); }
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(170)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KJwErr : KJwOk));
	}
	SummaryString = FString::Printf(TEXT("jewels open=1 items=%d page=%d/%d selected=%d id=%s feedback=[%s] detail=[%s]"),
		Total, Page + 1, PageCount, SelectedIndex, *SelectedInstanceId.ToString(EGuidFormats::DigitsWithHyphens), *Feedback.Left(100), *DetailString.Left(160));
}

void UAoaClassicJewelsWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt) { return; }
	RebuildDynamic();
}

void UAoaClassicJewelsWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.5f) {
		TickAccum = 0.f;
		if (AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter)) { RefreshFromModel(); }
	}
}

FReply UAoaClassicJewelsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::F4 || K == EKeys::Escape) { OnCloseClicked(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClassicJewelsWidget::DevSelectIndex(int32 Index)
{
	if (!OwnerCharacter || !OwnerCharacter->GetInventory()) { return; }
	const FAoaInventorySnapshot Snap = OwnerCharacter->GetInventory()->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(Index)) { SetFeedback(FString::Printf(TEXT("indice invalido (%d de %d)"), Index, Snap.Items.Num()), true); RefreshFromModel(); return; }
	SelectedIndex = Index;
	SelectedInstanceId = Snap.Items[Index].InstanceId;
	SetFeedback(TEXT(""), false);
	RefreshFromModel();
}

void UAoaClassicJewelsWidget::DevNextPage() { ++Page; RefreshFromModel(); }
void UAoaClassicJewelsWidget::DevPrevPage() { Page = FMath::Max(0, Page - 1); RefreshFromModel(); }
void UAoaClassicJewelsWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }

FString UAoaClassicJewelsWidget::DevUseJewel(const FString& Kind, int32 Seed)
{
	UWorld* W = GetWorld();
	UAoaItemEnhanceSubsystem* EH = W ? W->GetSubsystem<UAoaItemEnhanceSubsystem>() : nullptr;
	if (!EH || !OwnerCharacter || !OwnerCharacter->GetInventory()) { SetFeedback(TEXT("Sistema de aprimoramento indisponivel."), true); RefreshFromModel(); return TEXT("op=jewel result=error detail=unavailable"); }
	const FAoaInventorySnapshot Snap = OwnerCharacter->GetInventory()->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(SelectedIndex))
	{
		const FString R = TEXT("op=jewel result=error detail=no_item_selected");
		SetFeedback(R, true); RefreshFromModel(); return R;
	}
	const FString R = EH->UseJewel(OwnerCharacter, SelectedIndex, Kind, Seed);
	const bool bErr = R.Contains(TEXT("result=error")) || R.Contains(TEXT("result=failed"));
	SetFeedback(R, bErr);
	RefreshFromModel();
	return R;
}
