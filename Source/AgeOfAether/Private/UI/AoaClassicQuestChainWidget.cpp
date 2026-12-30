#include "UI/AoaClassicQuestChainWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "World/AoaOriginalQuestSubsystem.h"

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
	const FLinearColor KQcGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KQcText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KQcLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KQcErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KQcOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KQcX = 300.f, KQcY = 64.f, KQcW = 680.f, KQcH = 592.f;

	const TCHAR* StateLabel(EAoaOriginalQuestState S)
	{
		switch (S)
		{
		case EAoaOriginalQuestState::Available: return TEXT("Disponivel");
		case EAoaOriginalQuestState::InProgress: return TEXT("Em andamento");
		case EAoaOriginalQuestState::Completed: return TEXT("Concluida");
		default: return TEXT("Bloqueada");
		}
	}
}

void UAoaClassicQuestChainWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicQuestChainWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("QcScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("QcDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("QcCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KQcX, KQcY), FVector2D(KQcW, KQcH), TEXT("Ordens de Marlon  (O)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KQcX + KQcW - 40.f, KQcY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KQcGold);
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("QcDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Aceitar Ordem"), FVector2D(KQcX + 24.f, KQcY + 338.f), FVector2D(146.f, 36.f), [this]() { OnAcceptClicked(); }, TEXT("aba"), 11, KQcGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Entregar Ordem"), FVector2D(KQcX + 180.f, KQcY + 338.f), FVector2D(148.f, 36.f), [this]() { OnTurnInClicked(); }, TEXT("aba"), 11, KQcGold);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KQcX + 24.f, KQcY + 458.f), FVector2D(KQcW - 48.f, 42.f), KQcOk, 9, false, ETextJustify::Center, true);
	bBuilt = true;
}

void UAoaClassicQuestChainWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	UWorld* W = GetWorld();
	QuestSys = W ? W->GetSubsystem<UAoaOriginalQuestSubsystem>() : nullptr;
	if (QuestSys) { QuestSys->ReloadConfig(); }
	if (!bBuilt) { BuildTree(); }
	Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicQuestChainWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(220))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KQcErr : KQcOk)); }
}

void UAoaClassicQuestChainWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	if (!QuestSys)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Sistema de quests indisponivel."), FVector2D(KQcX + 40.f, KQcY + 120.f), FVector2D(KQcW - 80.f, 24.f), KQcLabel, 11, false, ETextJustify::Center);
		SummaryString = TEXT("questsys=null");
		return;
	}
	const TArray<FAoaOriginalQuestInfo> All = QuestSys->GetQuests();
	for (int32 i = 0; i < All.Num() && i < 8; ++i)
	{
		const FAoaOriginalQuestInfo& Q = All[i];
		const bool bSel = Q.Index == SelectedQuestIndex;
		const FString Row = FString::Printf(TEXT("Q%d  %s   [%s]"), Q.Index, *Q.Title, StateLabel(Q.State));
		const FLinearColor RowColor = bSel ? KQcGold : (Q.State == EAoaOriginalQuestState::Completed ? KQcOk : (Q.State == EAoaOriginalQuestState::Available ? KQcText : KQcLabel));
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row, FVector2D(KQcX + 24.f, KQcY + 82.f + i * 35.f), FVector2D(304.f, 32.f), [this, Idx = Q.Index]() { SelectedQuestIndex = Idx; Feedback.Empty(); RebuildDynamic(); }, bSel ? TEXT("row_active") : TEXT("row"), 9, RowColor);
	}
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Cadeia original de Marlon (quests.json: Quest + QuestObjective + QuestReward).\nAceite a ordem, cumpra Zen/itens/abates e entregue para receber os premios originais (pontos, mudanca de classe, Hero, Combo)."), FVector2D(KQcX + 24.f, KQcY + 386.f), FVector2D(304.f, 86.f), KQcLabel, 8, false, ETextJustify::Left, true);

	// painel de detalhes
	const float PX = KQcX + 344.f, PY = KQcY + 82.f, PW = 312.f;
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX, PY), FVector2D(PW, 404.f), FLinearColor(0.045f, 0.045f, 0.06f, 0.92f));
	const FAoaOriginalQuestInfo* Sel = All.FindByPredicate([this](const FAoaOriginalQuestInfo& Q) { return Q.Index == SelectedQuestIndex; });
	if (Sel)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Q%d - %s"), Sel->Index, *Sel->Title), FVector2D(PX + 12.f, PY + 8.f), FVector2D(PW - 24.f, 22.f), KQcGold, 11, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Estado: %s   |   Nivel: %d+ (original %d)"), StateLabel(Sel->State), Sel->MinLevel, Sel->OrigMinLevel), FVector2D(PX + 12.f, PY + 32.f), FVector2D(PW - 24.f, 18.f), KQcText, 9);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("NPC: %s%s%s   |   Pre-requisito: Q%d"), Sel->NpcName.IsEmpty() ? *FString::Printf(TEXT("Monstro %d"), Sel->NpcMonsterId) : *Sel->NpcName, Sel->NpcName.IsEmpty() ? TEXT("") : TEXT(" (id "), Sel->NpcName.IsEmpty() ? TEXT("") : *FString::Printf(TEXT("%d)"), Sel->NpcMonsterId), Sel->PrereqQuest), FVector2D(PX + 12.f, PY + 52.f), FVector2D(PW - 24.f, 18.f), KQcLabel, 8);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Sel->Description, FVector2D(PX + 12.f, PY + 76.f), FVector2D(PW - 24.f, 56.f), KQcText, 9, false, ETextJustify::Left, true);
		const FString Prog = QuestSys->GetProgressText(Sel->Index, OwnerCharacter);
		TArray<FString> Lines;
		Prog.ParseIntoArray(Lines, TEXT(";"), true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Objetivos:"), FVector2D(PX + 12.f, PY + 140.f), FVector2D(PW - 24.f, 18.f), KQcGold, 9, true);
		for (int32 k = 0; k < Lines.Num() && k < 6; ++k)
		{
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString(TEXT("- ")) + Lines[k].TrimStartAndEnd(), FVector2D(PX + 16.f, PY + 164.f + k * 24.f), FVector2D(PW - 32.f, 20.f), KQcText, 9);
		}
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Premios:"), FVector2D(PX + 12.f, PY + 318.f), FVector2D(PW - 24.f, 18.f), KQcGold, 9, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Sel->RewardsText.IsEmpty() ? TEXT("- nenhum") : Sel->RewardsText, FVector2D(PX + 16.f, PY + 340.f), FVector2D(PW - 32.f, 34.f), KQcOk, 9, false, ETextJustify::Left, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Sessao: pontos=%d  classe=%d  hero=%d  combo=%d"), QuestSys->GetGrantedPoints(), QuestSys->GetClassChangeTier(), QuestSys->IsHero() ? 1 : 0, QuestSys->HasCombo() ? 1 : 0), FVector2D(PX + 12.f, PY + 378.f), FVector2D(PW - 24.f, 18.f), KQcLabel, 8);
	}
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(220))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KQcErr : KQcOk)); }
	FString StatesStr;
	for (const FAoaOriginalQuestInfo& Q : All) { StatesStr += FString::Printf(TEXT("%d:%s "), Q.Index, StateLabel(Q.State)); }
	SummaryString = FString::Printf(TEXT("quests=%d selected=%d points=%d classTier=%d hero=%d combo=%d states=[%s] feedback=%s"),
		All.Num(), SelectedQuestIndex, QuestSys->GetGrantedPoints(), QuestSys->GetClassChangeTier(), QuestSys->IsHero() ? 1 : 0, QuestSys->HasCombo() ? 1 : 0, *StatesStr, *Feedback.Left(120));
}

void UAoaClassicQuestChainWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClassicQuestChainWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.5f) {
		TickAccum = 0.f;
		if (AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter, QuestSys ? QuestSys->GetPersistenceSummary(OwnerCharacter) : FString())) { RefreshFromModel(); }
	}
}

FReply UAoaClassicQuestChainWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::O || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool UAoaClassicQuestChainWidget::DevSelectQuest(int32 Index)
{
	if (!QuestSys) { return false; }
	FAoaOriginalQuestInfo Q;
	if (!QuestSys->GetQuest(Index, Q)) { return false; }
	SelectedQuestIndex = Index;
	Feedback.Empty();
	RebuildDynamic();
	return true;
}

FString UAoaClassicQuestChainWidget::DevAcceptSelected()
{
	if (!QuestSys || !OwnerCharacter) { return TEXT("quest=unavailable"); }
	const FString R = QuestSys->AcceptQuest(SelectedQuestIndex, OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("accept=1")));
	RefreshFromModel();
	return R;
}

FString UAoaClassicQuestChainWidget::DevTurnInSelected()
{
	if (!QuestSys || !OwnerCharacter) { return TEXT("quest=unavailable"); }
	const FString R = QuestSys->TurnInQuest(SelectedQuestIndex, OwnerCharacter);
	SetFeedback(R, !R.Contains(TEXT("turnin=1")));
	RefreshFromModel();
	return R;
}

void UAoaClassicQuestChainWidget::OnAcceptClicked() { DevAcceptSelected(); }
void UAoaClassicQuestChainWidget::OnTurnInClicked() { DevTurnInSelected(); }
void UAoaClassicQuestChainWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
