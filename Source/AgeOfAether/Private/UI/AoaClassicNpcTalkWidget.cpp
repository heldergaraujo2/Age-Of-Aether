#include "UI/AoaClassicNpcTalkWidget.h"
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
	const FLinearColor KNtGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KNtText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KNtLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KNtErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KNtOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KNtX = 340.f, KNtY = 90.f, KNtW = 600.f, KNtH = 540.f;
}

void UAoaClassicNpcTalkWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicNpcTalkWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("NtScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("NtDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("NtInnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("NtInnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NtCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KNtX, KNtY), FVector2D(KNtW, KNtH), TEXT("NPC  -  Dialogo  (NpcTalk)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KNtX + KNtW - 40.f, KNtY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KNtGold);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NtDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KNtX + 24.f, KNtY + KNtH - 66.f), FVector2D(KNtW - 48.f, 40.f), KNtOk, 9, false, ETextJustify::Center, true);
	bBuilt = true;
}

void UAoaClassicNpcTalkWidget::SetContext(AAoaCharacter* InOwner, int32 InNpcClass)
{
	OwnerCharacter = InOwner;
	NpcClass = InNpcClass;
	UWorld* W = GetWorld();
	GameClient = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!bBuilt) { BuildTree(); }
	Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicNpcTalkWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(180)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KNtErr : KNtOk));
	}
}

int32 UAoaClassicNpcTalkWidget::ResolveKind() const
{
	if (GameClient && GameClient->GetNpcTalkKind() > 0) { return GameClient->GetNpcTalkKind(); }
	if (NpcClass == 371) { return 1; }
	if (NpcClass == 465) { return 2; }
	if (NpcClass == 543 || NpcClass == 544) { return 3; }
	if (NpcClass == 467) { return 4; }
	return 0;
}

FString UAoaClassicNpcTalkWidget::NpcDisplayName(int32 InClass)
{
	switch (InClass)
	{
	case 371: return TEXT("Leo, o Ajudante");
	case 465: return TEXT("Papai Noel (Santa Claus)");
	case 543: return TEXT("Mordomo Gens Duprian");
	case 544: return TEXT("Mordomo Gens Vanert");
	case 467: return TEXT("Snowman (Boneco de Neve)");
	default: return FString::Printf(TEXT("NPC %d"), InClass);
	}
}

FString UAoaClassicNpcTalkWidget::NpcDescription(int32 InClass)
{
	switch (InClass)
	{
	case 371:
		return TEXT("Leo, o Ajudante entrega um presente por personagem: um item de nivel 6 com Skill, Luck e Option sorteado da bag original \"Leo The Helper\" (item_bag 55, 65 itens). Cada personagem recebe uma unica vez (status salvo no DataServer npc_talk.leo).");
	case 465:
		return TEXT("Papai Noel (Santa Claus) entrega um presente por personagem sorteado da bag original \"Santa Claus\" (item_bag 69: Jewel of Chaos, Guardian Angel, Imp, Snowman Transformation Ring, Christmas Firecracker e outros). Cada personagem recebe uma unica vez (status salvo em npc_talk.santa).");
	case 543:
		return TEXT("Mordomo Gens Duprian (NPC 543): abre o dialogo QuestWorld do sistema Gens (C1 0A F9 01 com classe e contribuicao). O pacote F9 01 e identico ao original, inclusive a regra de contribuicao do codigo-fonte.");
	case 544:
		return TEXT("Mordomo Gens Vanert (NPC 544): abre o dialogo QuestWorld do sistema Gens (C1 0A F9 01 com classe e contribuicao). Use o botao para abrir a janela Gens System (F3).");
	case 467:
		return TEXT("Snowman (NPC 467): C1 05 30 467 -> F3 40 17 00 00. Ao confirmar, envia C1 04 D0 0A e o GameServer executa o MoveGate 22 original (Devias, 218,50), teleportando o personagem.");
	default:
		return FString::Printf(TEXT("NPC classe %d sem acao NpcTalk registrada no GameServer."), InClass);
	}
}

FString UAoaClassicNpcTalkWidget::RewardResultText(int32 Result)
{
	switch (Result)
	{
	case 0: return TEXT("Presente recebido! Item entregue no inventario.");
	case 1: return TEXT("Voce ja recebeu este presente.");
	case 3: return TEXT("Inventario cheio: libere espaco e tente novamente.");
	default: return TEXT("Aguardando pedido...");
	}
}

void UAoaClassicNpcTalkWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	const int32 Kind = ResolveKind();
	const bool bConnected = GameClient && GameClient->IsConnected();
	const int32 Session = GameClient ? GameClient->GetSessionState() : 0;
	const int32 RewardRes = GameClient ? GameClient->GetNpcTalkRewardResult() : -1;
	const bool bPending = GameClient && GameClient->IsNpcTalkPending();
	const int32 QwClass = GameClient ? GameClient->GetQuestWorldNpcClass() : 0;
	const int32 QwContrib = GameClient ? GameClient->GetQuestWorldContribution() : 0;
	const int32 ShopItems = GameClient ? GameClient->GetShopListCount() : 0;
	const int32 ShopRes = GameClient ? GameClient->GetNpcTalkShopResult() : -1;

	const float PX = KNtX + 24.f, PY = KNtY + 88.f, PW = KNtW - 48.f;
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX, PY), FVector2D(PW, 372.f), FLinearColor(0.045f, 0.045f, 0.06f, 0.92f));
	const bool bShopNpc = (ShopItems > 0 && NpcClass != 371 && NpcClass != 465 && NpcClass != 543 && NpcClass != 544 && NpcClass != 467);
	const FString TitleText = bShopNpc ? FString::Printf(TEXT("Comerciante (NPC %d)"), NpcClass) : NpcDisplayName(NpcClass);
	const FString DescText = bShopNpc
		? FString::Printf(TEXT("Loja original (NPC %d): itens de shops.json; compra C1 04 32 (resposta C1 16 32 com ItemInfo) e venda C1 04 33 (resposta C1 08 33 com Zen) validadas no GameServer com ItemValue.txt + CItem::Value. Use os botoes abaixo ou a janela do comerciante."), NpcClass)
		: NpcDescription(NpcClass);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TitleText, FVector2D(PX + 14.f, PY + 10.f), FVector2D(PW - 28.f, 26.f), KNtGold, 15, true);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Classe original: %d   |   Conexao: %s (sessao=%d)"), NpcClass, bConnected ? TEXT("conectado") : TEXT("desconectado"), Session),
		FVector2D(PX + 14.f, PY + 40.f), FVector2D(PW - 28.f, 18.f), bConnected ? KNtOk : KNtErr, 9);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, DescText, FVector2D(PX + 14.f, PY + 64.f), FVector2D(PW - 28.f, 92.f), KNtText, 10, false, ETextJustify::Left, true);

	float Y = PY + 166.f;
	if (Kind == 3)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("QuestWorld NPC talk (F9 01): classe=%d  contribuicao exibida=%d"), QwClass, QwContrib), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), QwClass > 0 ? KNtOk : KNtLabel, 10, true); Y += 24.f;
		const int32 Fam = GameClient ? GameClient->GetGensFamily() : 0;
		const int32 Contrib = GameClient ? GameClient->GetGensContribution() : 0;
		const FString FamName = Fam == 1 ? TEXT("Vanert") : (Fam == 2 ? TEXT("Duprian") : TEXT("Nenhuma"));
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Gens atual: familia=%s (%d)  contribuicao=%d  rank=%d  simbolo=%d"), *FamName, Fam, Contrib, GameClient ? GameClient->GetGensRank() : 0, GameClient ? GameClient->GetGensSymbol() : 0),
			FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), KNtLabel, 9); Y += 24.f;
	}
	else if (Kind == 1 || Kind == 2)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Pedido de presente: %s"), bPending ? TEXT("enviado, aguardando o servidor...") : TEXT("nenhum pendente")),
			FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), bPending ? KNtGold : KNtLabel, 10); Y += 24.f;
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Estado: %s"), *RewardResultText(RewardRes)),
			FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 22.f), RewardRes == 0 ? KNtOk : (RewardRes > 0 ? KNtErr : KNtLabel), 11, true); Y += 26.f;
	}
	else if (Kind == 4)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Snowman: clique em Viajar para o gate 22 (Devias 218,50) - C1 04 D0 0A."), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 22.f), KNtText, 10); Y += 26.f;
	}
	else if (ShopItems > 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Loja aberta (Interface.type=INTERFACE_SHOP): compre ou venda pelos botoes/pacotes originais."), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 22.f), KNtText, 10); Y += 26.f;
	}
	else
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Estado: %s"), *RewardResultText(RewardRes)), FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 22.f), KNtLabel, 10); Y += 26.f;
	}
	if (ShopRes >= 0 || ShopItems > 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Loja (0x30/0x31): result=%d itens=%d  %s"), ShopRes, ShopItems, GameClient ? *GameClient->GetShopListSummary().Left(120) : TEXT("")),
			FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 36.f), ShopRes == 0 ? KNtOk : KNtLabel, 8, false, ETextJustify::Left, true);
		Y += 38.f;
	}
	if (GameClient && !GameClient->GetShopTradeSummary().EndsWith(TEXT("count=0")))
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Compra/Venda (0x32/0x33): %s"), *GameClient->GetShopTradeSummary()),
			FVector2D(PX + 14.f, Y), FVector2D(PW - 28.f, 20.f), GameClient->GetShopBuyResult() == 0xFF || GameClient->GetShopSellResult() == 0 ? KNtErr : KNtOk, 9);
	}

	// Botoes
	const float BY = PY + 296.f;
	float BX = PX + 14.f;
	if (Kind == 1)
	{
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Receber Presente (Leo)"), FVector2D(BX, BY), FVector2D(250.f, 40.f), [this]() { OnRewardClicked(); }, TEXT("aba"), 11, KNtGold); BX += 264.f;
	}
	else if (Kind == 2)
	{
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Receber Presente (Papai Noel)"), FVector2D(BX, BY), FVector2D(270.f, 40.f), [this]() { OnRewardClicked(); }, TEXT("aba"), 11, KNtGold); BX += 284.f;
	}
	else if (Kind == 3)
	{
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Abrir Gens System (F3)"), FVector2D(BX, BY), FVector2D(250.f, 40.f), [this]() { OnGensClicked(); }, TEXT("aba"), 11, KNtGold); BX += 264.f;
	}
	else if (Kind == 4)
	{
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Viajar (Snowman -> Devias)"), FVector2D(BX, BY), FVector2D(270.f, 40.f), [this]() { DevClickSnowman(); }, TEXT("aba"), 11, KNtGold); BX += 284.f;
	}
	if (ShopItems > 0 && Kind == 0)
	{
		// UE-CP-115: compra/venda via pacotes originais da loja (slot 0 da lista; venda do slot 12 do inventario)
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Comprar slot 0"), FVector2D(BX, BY), FVector2D(160.f, 40.f), [this]() { DevClickShopBuy(0); }, TEXT("aba"), 10, KNtGold); BX += 168.f;
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Vender slot 12"), FVector2D(BX, BY), FVector2D(160.f, 40.f), [this]() { DevClickShopSell(12); }, TEXT("aba"), 10, KNtGold); BX += 168.f;
	}
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Fechar"), FVector2D(BX, BY), FVector2D(110.f, 40.f), [this]() { OnCloseClicked(); }, TEXT("row"), 11, KNtText);

	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback.Left(180)));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KNtErr : KNtOk));
	}
	const FString ClientSum = GameClient ? GameClient->GetNpcTalkSummary() : FString(TEXT("gameclient=null"));
	const FString TradeSum = GameClient ? GameClient->GetShopTradeSummary() : FString(TEXT("shoptrade=null"));
	SummaryString = FString::Printf(TEXT("npcdialog=1 class=%d kind=%d open=%d pending=%d reward=%d qwClass=%d contribution=%d shopResult=%d shopItems=%d feedback=%s | %s | %s"),
		NpcClass, Kind, (GameClient && GameClient->IsNpcTalkDialogOpen()) ? 1 : 0, bPending ? 1 : 0, RewardRes, QwClass, QwContrib, ShopRes, ShopItems, *Feedback.Left(60), *ClientSum, *TradeSum);
}

void UAoaClassicNpcTalkWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClassicNpcTalkWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.3f) {
		TickAccum = 0.f;
		if (AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter, GameClient ? FString::Printf(TEXT("%d/%d/%d/%d/%d/%d/%d/%d"), GameClient->GetSessionState(), GameClient->GetNpcTalkRewardResult(), GameClient->GetQuestWorldNpcClass(), GameClient->GetQuestWorldContribution(), GameClient->GetShopListCount(), GameClient->GetNpcTalkShopResult(), GameClient->GetGensFamily(), GameClient->GetGensContribution()) : FString())) { RefreshFromModel(); }
	}
}

FReply UAoaClassicNpcTalkWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

FString UAoaClassicNpcTalkWidget::DevClickReward()
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const int32 Kind = ResolveKind();
	bool bOk = false;
	if (Kind == 1) { bOk = GameClient->RequestLeoHelper(); SetFeedback(bOk ? TEXT("Pedido do presente do Leo enviado ao servidor.") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !bOk); }
	else if (Kind == 2) { bOk = GameClient->RequestSantaClaus(); SetFeedback(bOk ? TEXT("Pedido do presente do Papai Noel enviado ao servidor.") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !bOk); }
	else { SetFeedback(TEXT("Este NPC nao entrega presente."), true); }
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicNpcTalkWidget::DevClickGens()
{
	if (OwnerCharacter) { OwnerCharacter->ToggleClientGensPanel(); SetFeedback(TEXT("Abrindo Gens System..."), false); }
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicNpcTalkWidget::DevClickSnowman()
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool bOk = GameClient->RequestNpcSnowman();
	SetFeedback(bOk ? TEXT("Pedido de viagem do Snowman enviado (D0 0A -> gate 22).") : TEXT("Falha ao enviar o pedido (cliente desconectado)."), !bOk);
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicNpcTalkWidget::DevClickShopBuy(int32 ShopSlot)
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool bOk = GameClient->RequestShopBuy(ShopSlot);
	SetFeedback(bOk ? FString::Printf(TEXT("Compra da loja enviada (C1 32 slot=%d)."), ShopSlot) : TEXT("Falha ao enviar compra (cliente desconectado)."), !bOk);
	RefreshFromModel();
	return Feedback;
}

FString UAoaClassicNpcTalkWidget::DevClickShopSell(int32 InventorySlot)
{
	if (!GameClient) { SetFeedback(TEXT("GameClient indisponivel."), true); RefreshFromModel(); return Feedback; }
	const bool bOk = GameClient->RequestShopSell(InventorySlot);
	SetFeedback(bOk ? FString::Printf(TEXT("Venda da loja enviada (C1 33 slot=%d)."), InventorySlot) : TEXT("Falha ao enviar venda (cliente desconectado)."), !bOk);
	RefreshFromModel();
	return Feedback;
}

void UAoaClassicNpcTalkWidget::DevClickClose()
{
	if (GameClient) { GameClient->RequestNpcTalkClose(); }
	OnCloseRequested.Broadcast();
}

void UAoaClassicNpcTalkWidget::OnRewardClicked() { DevClickReward(); }
void UAoaClassicNpcTalkWidget::OnGensClicked() { DevClickGens(); }
void UAoaClassicNpcTalkWidget::OnCloseClicked() { DevClickClose(); }
