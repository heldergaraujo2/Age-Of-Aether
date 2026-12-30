#include "UI/AoaClassicGensWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Network/AoaGameClientSubsystem.h"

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
	const FLinearColor KGdsGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KGdsText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KGdsLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KGdsErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KGdsOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KGX = 300.f, KGY = 70.f, KGW = 680.f, KGH = 580.f;
}

void UAoaClassicGensWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicGensWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("GnsScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("GnsDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("GnsInnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("GnsInnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("GnsCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KGX, KGY), FVector2D(KGW, KGH), TEXT("Gens System  (F3)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KGX + KGW - 40.f, KGY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KGdsGold);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("GnsDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KGX + 24.f, KGY + KGH - 66.f), FVector2D(KGW - 48.f, 40.f), KGdsOk, 9, false, ETextJustify::Center, true);
	bBuilt = true;
}

void UAoaClassicGensWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	UWorld* W = GetWorld();
	GameClient = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!bBuilt) { BuildTree(); }
	Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicGensWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(180)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KGdsErr : KGdsOk));
	}
}

FString UAoaClassicGensWidget::FamilyDisplayName(int32 Family)
{
	if (Family == 1) { return TEXT("Vanert"); }
	if (Family == 2) { return TEXT("Duprian"); }
	return TEXT("Nenhuma");
}

FString UAoaClassicGensWidget::InsertResultText(int32 Result)
{
	switch (Result)
	{
	case 0: return TEXT("Entrou na familia Gens");
	case 1: return TEXT("Ja pertence a uma familia Gens");
	case 2: return TEXT("Familia invalida");
	case 3: return TEXT("Nivel insuficiente (gens_insert_min_level)");
	case 5: return TEXT("Guild lock: saia da guilda antes de entrar");
	default: return TEXT("-");
	}
}

FString UAoaClassicGensWidget::DeleteResultText(int32 Result)
{
	switch (Result)
	{
	case 0: return TEXT("Saiu da familia Gens");
	case 1: return TEXT("Nao pertence a nenhuma familia");
	case 2: return TEXT("Bloqueado (guild/party lock)");
	case 3: return TEXT("Bloqueado pelo steward");
	default: return TEXT("-");
	}
}

FString UAoaClassicGensWidget::RewardResultText(int32 Result)
{
	switch (Result)
	{
	case 0: return TEXT("Recompensa recebida! Itens entregues no inventario");
	case 1: return TEXT("Fora do periodo de recompensa (dias configurados)");
	case 2: return TEXT("Sem familia ou rank sem direito a recompensa");
	case 3: return TEXT("Inventario cheio: libere espaco para receber");
	case 4: return TEXT("Recompensa ja recebida neste periodo");
	default: return TEXT("-");
	}
}

FString UAoaClassicGensWidget::RewardTableText()
{
	return FString(TEXT("Recompensas por rank (tabela original):\n")
		TEXT("  Rank 1        -> 30x mu.7309 (Shining Jewelry Case)\n")
		TEXT("  Rank 2-5      -> 20x mu.7309 (Shining Jewelry Case)\n")
		TEXT("  Rank 6-10     -> 20x mu.7310 (Elegant Jewelry Case)\n")
		TEXT("  Rank 11-30    -> 10x mu.7310 (Elegant Jewelry Case)\n")
		TEXT("  Rank 31-50    -> 10x mu.7311 (Steel Jewelry Case)\n")
		TEXT("  Rank 51-100   ->  5x mu.7311 (Steel Jewelry Case)\n")
		TEXT("  Rank 101-200  ->  5x mu.7312 (Old Jewelry Case)\n")
		TEXT("  Rank 201-300  ->  3x mu.7312 (Old Jewelry Case)\n")
		TEXT("  Rank > 300    -> sem recompensa"));
}

void UAoaClassicGensWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	const int32 Family = GameClient ? GameClient->GetGensFamily() : 0;
	const int32 Rank = GameClient ? GameClient->GetGensRank() : 0;
	const int32 Symbol = GameClient ? GameClient->GetGensSymbol() : 0;
	const int32 Contribution = GameClient ? GameClient->GetGensContribution() : 0;
	const int32 Next = GameClient ? GameClient->GetGensNextContribution() : 0;
	const int32 InsertRes = GameClient ? GameClient->GetGensInsertResult() : -1;
	const int32 DeleteRes = GameClient ? GameClient->GetGensDeleteResult() : -1;
	const int32 RewardRes = GameClient ? GameClient->GetGensRewardResult() : -1;
	const bool bConnected = GameClient && GameClient->IsConnected();
	const int32 Session = GameClient ? GameClient->GetSessionState() : 0;
	const int32 ViewportCount = GameClient ? GameClient->GetGensViewportCount() : 0;
	const bool bMoveDisabled = GameClient && GameClient->IsGensMoveDisabled();

	// Coluna esquerda: acoes da familia
	const float LX = KGX + 24.f, LW = 258.f;
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Entrar: Vanert (Familia 1)"), FVector2D(LX, KGY + 92.f), FVector2D(LW, 40.f), [this]() { OnFamily1Clicked(); }, Family == 1 ? TEXT("row_active") : TEXT("row"), 11, Family == 1 ? KGdsGold : KGdsText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Entrar: Duprian (Familia 2)"), FVector2D(LX, KGY + 138.f), FVector2D(LW, 40.f), [this]() { OnFamily2Clicked(); }, Family == 2 ? TEXT("row_active") : TEXT("row"), 11, Family == 2 ? KGdsGold : KGdsText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Sair da Familia"), FVector2D(LX, KGY + 194.f), FVector2D(LW, 34.f), [this]() { OnLeaveClicked(); }, TEXT("row"), 10);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Resgatar Recompensa"), FVector2D(LX, KGY + 234.f), FVector2D(LW, 38.f), [this]() { OnRewardClicked(); }, TEXT("aba"), 11, KGdsGold);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Atualizar"), FVector2D(LX, KGY + 278.f), FVector2D(LW, 32.f), [this]() { OnRefreshClicked(); }, TEXT("row"), 10);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Fechar"), FVector2D(LX, KGY + 318.f), FVector2D(LW, 30.f), [this]() { OnCloseClicked(); }, TEXT("row"), 10);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, RewardTableText(), FVector2D(LX, KGY + 360.f), FVector2D(LW, 150.f), KGdsLabel, 8, false, ETextJustify::Left, true, false);

	// Painel direito: estado do membro
	const float PX = KGX + 300.f, PY = KGY + 92.f, PW = KGW - 324.f, PH = 366.f;
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX, PY), FVector2D(PW, PH), FLinearColor(0.045f, 0.045f, 0.06f, 0.92f));
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Estado do membro Gens"), FVector2D(PX + 14.f, PY + 10.f), FVector2D(PW - 28.f, 22.f), KGdsGold, 13, true);
	float Y = PY + 42.f;
	const FString FamTxt = FString::Printf(TEXT("Familia: %s%s"), *FamilyDisplayName(Family), Family > 0 ? *FString::Printf(TEXT("  (%d)"), Family) : TEXT(""));
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FamTxt, FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), Family > 0 ? KGdsOk : KGdsLabel, 11, true); Y += 28.f;
	const FString RankTxt = Rank > 0 ? FString::Printf(TEXT("Rank na familia: %d"), Rank) : FString(TEXT("Rank na familia: - (min. 10.000 contribuicao)"));
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, RankTxt, FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), KGdsText, 10); Y += 26.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Simbolo: %d"), Symbol), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), KGdsText, 10); Y += 26.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Contribuicao: %d"), Contribution), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), KGdsText, 10); Y += 26.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Proximo simbolo (contribuicao): %d"), Next), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), KGdsText, 10); Y += 26.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Jogadores Gens no viewport: %d%s"), ViewportCount, bMoveDisabled ? TEXT("  [movimento bloqueado]") : TEXT("")), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), ViewportCount > 0 ? KGdsOk : KGdsLabel, 9); Y += 24.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Entrada: %s"), *InsertResultText(InsertRes)), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), KGdsLabel, 9); Y += 22.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Saida: %s"), *DeleteResultText(DeleteRes)), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), KGdsLabel, 9); Y += 22.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Conexao: %s  sessao=%d"), bConnected ? TEXT("conectado") : TEXT("desconectado"), Session), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), bConnected ? KGdsOk : KGdsErr, 9); Y += 28.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Recompensa: %s"), *RewardResultText(RewardRes)), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 44.f), RewardRes == 0 ? KGdsOk : (RewardRes > 0 ? KGdsErr : KGdsLabel), 9, false, ETextJustify::Left, true);

	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(180)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KGdsErr : KGdsOk));
	}
	SummaryString = FString::Printf(TEXT("open=1 connected=%d session=%d family=%d rank=%d symbol=%d contribution=%d next=%d insert=%d delete=%d reward=%d viewport=%d moveDisabled=%d feedback=%s"),
		bConnected ? 1 : 0, Session, Family, Rank, Symbol, Contribution, Next, InsertRes, DeleteRes, RewardRes, ViewportCount, bMoveDisabled ? 1 : 0, *Feedback.Left(90));
}

void UAoaClassicGensWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClassicGensWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.3f) {
		TickAccum = 0.f;
		if (AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter, GameClient ? FString::Printf(TEXT("%d/%d/%d/%d/%d/%d/%d/%d/%d/%d"), GameClient->GetGensFamily(), GameClient->GetGensRank(), GameClient->GetGensSymbol(), GameClient->GetGensContribution(), GameClient->GetGensNextContribution(), GameClient->GetGensInsertResult(), GameClient->GetGensDeleteResult(), GameClient->GetGensRewardResult(), GameClient->GetSessionState(), GameClient->GetGensViewportCount()) : FString())) { RefreshFromModel(); }
	}
}

FReply UAoaClassicGensWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::F3 || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FString UAoaClassicGensWidget::DevClickFamily1()
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool b = GameClient->RequestGensInsert(1);
	SetFeedback(b ? TEXT("Pedido de entrada na familia Vanert enviado ao servidor.") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !b);
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicGensWidget::DevClickFamily2()
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool b = GameClient->RequestGensInsert(2);
	SetFeedback(b ? TEXT("Pedido de entrada na familia Duprian enviado ao servidor.") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !b);
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicGensWidget::DevClickLeave()
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool b = GameClient->RequestGensDelete();
	SetFeedback(b ? TEXT("Pedido de saida da familia Gens enviado ao servidor.") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !b);
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicGensWidget::DevClickReward()
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool b = GameClient->RequestGensReward();
	SetFeedback(b ? TEXT("Pedido de recompensa Gens enviado ao servidor.") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !b);
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicGensWidget::DevClickRefresh()
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool b = GameClient->RequestGensMember();
	SetFeedback(b ? TEXT("Solicitando dados do membro Gens ao servidor...") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !b);
	RefreshFromModel();
	return Feedback;
}

void UAoaClassicGensWidget::DevClickClose() { OnCloseRequested.Broadcast(); }
void UAoaClassicGensWidget::OnFamily1Clicked() { DevClickFamily1(); }
void UAoaClassicGensWidget::OnFamily2Clicked() { DevClickFamily2(); }
void UAoaClassicGensWidget::OnLeaveClicked() { DevClickLeave(); }
void UAoaClassicGensWidget::OnRewardClicked() { DevClickReward(); }
void UAoaClassicGensWidget::OnRefreshClicked() { DevClickRefresh(); }
void UAoaClassicGensWidget::OnCloseClicked() { DevClickClose(); }
