#include "UI/AoaClassicMasterTreeWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "World/AoaMasterSkillSubsystem.h"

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
	const FLinearColor KMtGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KMtText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KMtLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KMtErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KMtOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KMtX = 170.f, KMtY = 34.f, KMtW = 940.f, KMtH = 652.f;
	const float KMtRowH = 46.f;
}

void UAoaClassicMasterTreeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicMasterTreeWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("MtScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MtDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MtCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KMtX, KMtY), FVector2D(KMtW, KMtH), TEXT("Arvore Master  (R)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KMtX + KMtW - 40.f, KMtY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KMtGold);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MtDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	StatusText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KMtX + 26.f, KMtY + 58.f), FVector2D(KMtW - 52.f, 20.f), KMtText, 10, true, ETextJustify::Left);
	const float GridBottom = KMtY + 112.f + KMtRowH * PerPage;
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(KMtX + 330.f, GridBottom + 8.f), FVector2D(40.f, 28.f), [this]() { DevPrevPage(); }, TEXT("aba"), 10);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(KMtX + 374.f, GridBottom + 13.f), FVector2D(120.f, 18.f), KMtGold, 10, true, ETextJustify::Center);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(KMtX + 498.f, GridBottom + 8.f), FVector2D(40.f, 28.f), [this]() { DevNextPage(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Resetar personagem"), FVector2D(KMtX + KMtW - 200.f, GridBottom + 8.f), FVector2D(176.f, 28.f), [this]() { DevReset(); }, TEXT("aba"), 9, KMtText);

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KMtX + 26.f, GridBottom + 44.f), FVector2D(KMtW - 52.f, 36.f), KMtGold, 10, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KMtX + 26.f, GridBottom + 84.f), FVector2D(KMtW - 52.f, 22.f), KMtOk, 10, false, ETextJustify::Left, true);
	bBuilt = true;
}

void UAoaClassicMasterTreeWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	UWorld* W = GetWorld();
	MasterSys = W ? W->GetSubsystem<UAoaMasterSkillSubsystem>() : nullptr;
	if (!bBuilt) { BuildTree(); }
	if (MasterSys) { MasterSys->ReloadConfig(); }
	Group = 1; Page = 0; SelectedNode = 0; Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicMasterTreeWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(170)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KMtErr : KMtOk));
	}
}

void UAoaClassicMasterTreeWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	if (!MasterSys || !OwnerCharacter) { SummaryString = TEXT("master=null"); return; }
	const TArray<int32> Ids = MasterSys->GetNodesByGroup(Group);
	const int32 Pages = FMath::Max(1, (Ids.Num() + PerPage - 1) / PerPage);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, Pages))); }

	// abas de grupo
	for (int32 g = 1; g <= 3; ++g)
	{
		const bool bActive = (g == Group);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Grupo %d (%d)"), g, MasterSys->GetNodesByGroup(g).Num()),
			FVector2D(KMtX + 24.f + (g - 1) * 170.f, KMtY + 82.f), FVector2D(160.f, 26.f), [this, g]() { DevSetGroup(g); },
			bActive ? TEXT("row_active") : TEXT("aba"), 9, bActive ? KMtGold : KMtText);
	}
	// seletor de classe
	const TCHAR* Classes[] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	for (int32 k = 0; k < 7; ++k)
	{
		const bool bActive = MasterSys->GetClass().Equals(Classes[k]);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Classes[k], FVector2D(KMtX + KMtW - 300.f + k * 40.f, KMtY + 82.f), FVector2D(37.f, 26.f),
			[this, Name = FString(Classes[k])]() { DevSetClass(Name); }, bActive ? TEXT("row_active") : TEXT("aba"), 8, bActive ? KMtGold : KMtText);
	}

	const FString Acc = MasterSys->ResolveAccount(OwnerCharacter);
	const FString Char = MasterSys->ResolveCharacter(OwnerCharacter);
	const int32 Start = Page * PerPage;
	for (int32 i = 0; i < PerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (Idx >= Ids.Num()) { break; }
		const int32 NodeId = Ids[Idx];
		const float Y = KMtY + 114.f + i * KMtRowH;
		FAoaMasterNodeInfo Info;
		if (!MasterSys->GetNodeInfo(NodeId, Info)) { continue; }
		const int32 Cur = MasterSys->GetLearnedLevel(Acc, Char, NodeId);
		const bool bSel = (NodeId == SelectedNode);
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KMtX + 24.f, Y), FVector2D(KMtW - 48.f, KMtRowH - 3.f), bSel ? FLinearColor(0.20f, 0.16f, 0.07f, 0.95f) : FLinearColor(0.05f, 0.05f, 0.065f, 0.92f));
		const FLinearColor NameColor = Info.bClassAllowed ? (Cur > 0 ? KMtOk : KMtText) : KMtLabel;
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%s  (id %d)"), *Info.Name.Left(34), Info.Id), FVector2D(KMtX + 32.f, Y + 3.f), FVector2D(300.f, 18.f), NameColor, 9, true, ETextJustify::Left);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("G%d R%d  |  nivel %d/%d  |  custo %d pts  |  req %d/%d  |  valor %s..%s%s"),
			Info.Group, Info.Rank, Cur, Info.MaxLevel, Info.CostPoints, Info.ReqSkill1, Info.ReqSkill2, *Info.FirstValue, *Info.MaxValue, Info.bClassAllowed ? TEXT("") : TEXT("  [classe bloqueada]")),
			FVector2D(KMtX + 32.f, Y + 22.f), FVector2D(640.f, 16.f), KMtLabel, 8, false, ETextJustify::Left);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("+ Aprender"), FVector2D(KMtX + KMtW - 214.f, Y + 6.f), FVector2D(88.f, 30.f), [this, NodeId]() { DevLearn(NodeId); }, TEXT("aba"), 8, KMtGold);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("- Remover"), FVector2D(KMtX + KMtW - 120.f, Y + 6.f), FVector2D(86.f, 30.f), [this, NodeId]() { DevUnlearn(NodeId); }, TEXT("aba"), 8, KMtText);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), FVector2D(KMtX + 26.f, Y), FVector2D(430.f, KMtRowH - 3.f), [this, NodeId]() { DevSelectNode(NodeId); }, TEXT("row"), 1);
	}

	if (StatusText)
	{
		StatusText->SetText(FText::FromString(FString::Printf(TEXT("Conta: %s  Personagem: %s  Classe: %s  |  Nivel: %d (min %d)  |  Pontos: %d disponiveis / %d gastos / %d total  |  Nos aprendidos: %d"),
			*Acc, *Char, *MasterSys->GetClass(), 0, 0, MasterSys->GetAvailablePoints(OwnerCharacter), MasterSys->GetSpentPoints(Acc, Char),
			MasterSys->GetTotalPoints(OwnerCharacter), 0)));
	}
	if (InfoText)
	{
		const FString Info = SelectedNode > 0 ? MasterSys->GetNodeStatusText(OwnerCharacter, SelectedNode) : FString(TEXT("Selecione um no da arvore para ver os requisitos."));
		InfoText->SetText(FText::FromString(Info.Left(190)));
	}
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(170)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KMtErr : KMtOk));
	}
	SummaryString = FString::Printf(TEXT("class=%s group=%d page=%d/%d nodesInGroup=%d selected=%d | %s"), *MasterSys->GetClass(), Group, Page + 1, Pages, Ids.Num(), SelectedNode, *MasterSys->GetSummary(OwnerCharacter));
}

void UAoaClassicMasterTreeWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	RebuildDynamic();
}

void UAoaClassicMasterTreeWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.6f) {
		TickAccum = 0.f;
		if (AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter, MasterSys ? MasterSys->GetSummary(OwnerCharacter) : FString())) { RefreshFromModel(); }
	}
}

FReply UAoaClassicMasterTreeWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::R || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClassicMasterTreeWidget::DevSetGroup(int32 NewGroup) { Group = FMath::Clamp(NewGroup, 1, 3); Page = 0; RefreshFromModel(); }
void UAoaClassicMasterTreeWidget::DevNextPage() { ++Page; RefreshFromModel(); }
void UAoaClassicMasterTreeWidget::DevPrevPage() { Page = FMath::Max(0, Page - 1); RefreshFromModel(); }
void UAoaClassicMasterTreeWidget::DevSelectNode(int32 NodeId) { SelectedNode = NodeId; RefreshFromModel(); }

int32 UAoaClassicMasterTreeWidget::DevGetFirstNodeOfCurrentPage() const
{
	if (!MasterSys) { return 0; }
	const TArray<int32> Ids = MasterSys->GetNodesByGroup(Group);
	const int32 Idx = Page * PerPage;
	return Ids.IsValidIndex(Idx) ? Ids[Idx] : 0;
}

FString UAoaClassicMasterTreeWidget::DevLearn(int32 NodeId)
{
	if (!MasterSys || !OwnerCharacter) { return TEXT("learn=unavailable"); }
	const FString R = MasterSys->LearnNode(OwnerCharacter, NodeId);
	SelectedNode = NodeId;
	SetFeedback(R, !R.Contains(TEXT("learn=ok")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicMasterTreeWidget::DevUnlearn(int32 NodeId)
{
	if (!MasterSys || !OwnerCharacter) { return TEXT("unlearn=unavailable"); }
	const FString R = MasterSys->UnlearnNode(OwnerCharacter, NodeId);
	SetFeedback(R, !R.Contains(TEXT("unlearn=ok")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicMasterTreeWidget::DevReset()
{
	if (!MasterSys || !OwnerCharacter) { return TEXT("reset=unavailable"); }
	const FString R = MasterSys->ResetCharacter(OwnerCharacter);
	SetFeedback(R, false);
	RefreshFromModel();
	return R;
}

bool UAoaClassicMasterTreeWidget::DevSetClass(const FString& InClass)
{
	if (!MasterSys || !MasterSys->SetClass(InClass)) { return false; }
	SetFeedback(FString::Printf(TEXT("Classe da arvore: %s"), *MasterSys->GetClass()), false);
	RefreshFromModel();
	return true;
}

void UAoaClassicMasterTreeWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
