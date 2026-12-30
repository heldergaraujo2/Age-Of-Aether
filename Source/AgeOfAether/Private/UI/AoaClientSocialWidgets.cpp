#include "UI/AoaClientSocialWidgets.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Social/AoaSocialComponent.h"
#include "Social/AoaGuildMark.h"
#include "Network/AoaGameClientSubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Engine/World.h"

namespace
{
	const FLinearColor KSoGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KSoText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KSoLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KSoErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KSoOk(0.56f, 0.92f, 0.60f, 1.f);
}

// ================================================================ PARTY
void UAoaClientPartyWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClientPartyWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("PtScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("PtDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PtCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	const float X = 340.f, Y = 78.f, W = 600.f, H = 548.f;
	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(X, Y), FVector2D(W, H), TEXT("Party  (P)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(X + W - 40.f, Y + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KSoGold);
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("PtDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	InvitesText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 282.f), FVector2D(W - 48.f, 20.f), KSoText, 10, false, ETextJustify::Left);
	TargetInput = AoaClientUi::AddInput(WidgetTree, RootCanvas, FVector2D(X + 24.f, Y + 306.f), FVector2D(190.f, 34.f), TEXT("nome"), FString(), false);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Criar Grupo"), FVector2D(X + 222.f, Y + 304.f), FVector2D(118.f, 36.f), [this]() { OnCreateClicked(); }, TEXT("aba"), 10, KSoGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Convidar"), FVector2D(X + 348.f, Y + 304.f), FVector2D(106.f, 36.f), [this]() { OnInviteClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Aceitar convite"), FVector2D(X + 462.f, Y + 304.f), FVector2D(114.f, 36.f), [this]() { OnAcceptClicked(); }, TEXT("aba"), 10);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Sair do Grupo"), FVector2D(X + 24.f, Y + 352.f), FVector2D(130.f, 36.f), [this]() { OnLeaveClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Expulsar"), FVector2D(X + 162.f, Y + 352.f), FVector2D(110.f, 36.f), [this]() { OnKickClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Transferir Lider"), FVector2D(X + 280.f, Y + 352.f), FVector2D(154.f, 36.f), [this]() { OnTransferClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Desfazer Grupo"), FVector2D(X + 442.f, Y + 352.f), FVector2D(134.f, 36.f), [this]() { OnDisbandClicked(); }, TEXT("aba"), 10, KSoErr);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 404.f), FVector2D(W - 48.f, 34.f), KSoOk, 10, false, ETextJustify::Center, true);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Grupo local (offline) - 5 membros maximos | tecla P fecha"), FVector2D(X + 24.f, Y + 448.f), FVector2D(W - 48.f, 20.f), KSoLabel, 9, false, ETextJustify::Center);
	bBuilt = true;
}

void UAoaClientPartyWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	Social = InOwner ? InOwner->GetSocial() : nullptr;
	if (!bBuilt) { BuildTree(); }
	SelectedMember.Empty(); Feedback.Empty();
	RefreshFromModel();
}

void UAoaClientPartyWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KSoErr : KSoOk)); }
}

void UAoaClientPartyWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	const float X = 340.f, Y = 78.f, W = 600.f;
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X + 24.f, Y + 82.f), FVector2D(W - 48.f, 24.f), FLinearColor(0.05f, 0.05f, 0.06f, 0.88f));
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Membro"), FVector2D(X + 34.f, Y + 84.f), FVector2D(260.f, 20.f), KSoGold, 10, true);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Nivel"), FVector2D(X + 340.f, Y + 84.f), FVector2D(60.f, 20.f), KSoGold, 10, true);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Cargo"), FVector2D(X + 418.f, Y + 84.f), FVector2D(120.f, 20.f), KSoGold, 10, true);
	if (!Social) { SummaryString = TEXT("social=null"); return; }
	const TArray<FAoaSocialMember>& Members = Social->GetPartyMembers();
	const TArray<FAoaSocialMember>& Invites = Social->GetPartyInvites();
	const FString Me = Social->GetPlayerName();
	const FString Leader = Social->GetPartyLeader();
	if (Members.Num() == 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Voce nao esta em um grupo.\nCrie um grupo ou aceite um convite."), FVector2D(X + 30.f, Y + 150.f), FVector2D(W - 60.f, 50.f), KSoLabel, 11, false, ETextJustify::Center, true);
	}
	for (int32 i = 0; i < Members.Num() && i < 5; ++i)
	{
		const FAoaSocialMember& M = Members[i];
		const bool bSel = M.Name.Equals(SelectedMember, ESearchCase::IgnoreCase);
		const FString Role = (M.Name.Equals(Leader, ESearchCase::IgnoreCase)) ? TEXT("Lider") : TEXT("Membro");
		const FString Row = FString::Printf(TEXT("%s%s      Nv %d      %s   %s"), *M.Name, M.Name.Equals(Me, ESearchCase::IgnoreCase) ? TEXT(" (voce)") : TEXT(""), M.Level, *Role, M.bOnline ? TEXT("Online") : TEXT("Offline"));
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row, FVector2D(X + 24.f, Y + 108.f + i * 34.f), FVector2D(W - 48.f, 32.f), [this, Name = M.Name]() { SelectedMember = Name; RebuildDynamic(); }, bSel ? TEXT("row_active") : TEXT("row"), 10, bSel ? KSoGold : KSoText);
	}
	if (InvitesText)
	{
		if (Invites.Num() > 0) { InvitesText->SetText(FText::FromString(FString::Printf(TEXT("Convites recebidos: %d (ex.: %s) - clique em Aceitar convite."), Invites.Num(), *Invites[0].Name))); }
		else { InvitesText->SetText(FText::FromString(TEXT("Nenhum convite de grupo pendente."))); }
	}
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KSoErr : KSoOk)); }
	SummaryString = FString::Printf(TEXT("leader=%s members=%d invites=%d selected=%s feedback=%s"), *Leader, Members.Num(), Invites.Num(), *SelectedMember, *Feedback);
}

void UAoaClientPartyWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClientPartyWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.5f) { TickAccum = 0.f; RefreshFromModel(); }
}

FReply UAoaClientPartyWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::P || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool UAoaClientPartyWidget::DevCreateParty()
{
	if (!Social || !OwnerCharacter) { return false; }
	const FAoaSocialResult R = Social->CreateParty(Social->GetPlayerName(), OwnerCharacter->GetCharacterLevel());
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientPartyWidget::DevInvite(const FString& Name)
{
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->InviteToParty(Social->GetPlayerName(), Name, 1);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientPartyWidget::DevAcceptFirstInvite()
{
	if (!Social || Social->GetPartyInvites().Num() == 0) { SetFeedback(TEXT("Nenhum convite pendente."), true); RefreshFromModel(); return false; }
	const FAoaSocialResult R = Social->AcceptPartyInvite(Social->GetPartyInvites()[0].Name);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientPartyWidget::DevLeave()
{
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->LeaveParty(Social->GetPlayerName());
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientPartyWidget::DevKickSelected()
{
	if (!Social) { return false; }
	if (SelectedMember.IsEmpty()) { SetFeedback(TEXT("Selecione um membro na lista."), true); RefreshFromModel(); return false; }
	const FAoaSocialResult R = Social->KickFromParty(Social->GetPlayerName(), SelectedMember);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	if (R.bSuccess) { SelectedMember.Empty(); }
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientPartyWidget::DevTransferSelected()
{
	if (!Social) { return false; }
	if (SelectedMember.IsEmpty()) { SetFeedback(TEXT("Selecione o novo lider na lista."), true); RefreshFromModel(); return false; }
	const FAoaSocialResult R = Social->TransferPartyLeader(Social->GetPlayerName(), SelectedMember);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientPartyWidget::DevDisband()
{
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->DisbandParty(Social->GetPlayerName());
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
void UAoaClientPartyWidget::OnCreateClicked() { DevCreateParty(); }
void UAoaClientPartyWidget::OnInviteClicked() { DevInvite(TargetInput ? TargetInput->GetText().ToString().TrimStartAndEnd() : FString()); }
void UAoaClientPartyWidget::OnAcceptClicked() { DevAcceptFirstInvite(); }
void UAoaClientPartyWidget::OnLeaveClicked() { DevLeave(); }
void UAoaClientPartyWidget::OnKickClicked() { DevKickSelected(); }
void UAoaClientPartyWidget::OnTransferClicked() { DevTransferSelected(); }
void UAoaClientPartyWidget::OnDisbandClicked() { DevDisband(); }
void UAoaClientPartyWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }

// ================================================================ GUILD
void UAoaClientGuildWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClientGuildWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("GdScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("GdDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("GdCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	const float X = 320.f, Y = 70.f, W = 640.f, H = 566.f;
	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(X, Y), FVector2D(W, H), TEXT("Guild  (G)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(X + W - 40.f, Y + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KSoGold);
	// UE-CP-095: botao do editor grafico de marca 8x8
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Marca 8x8"), FVector2D(X + W - 132.f, Y + 7.f), FVector2D(86.f, 28.f), [this]() { OnMarkButtonClicked(); }, TEXT("aba"), 9, KSoGold);
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("GdDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	InvitesText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 302.f), FVector2D(W - 48.f, 20.f), KSoText, 10, false, ETextJustify::Left);
	NameInput = AoaClientUi::AddInput(WidgetTree, RootCanvas, FVector2D(X + 24.f, Y + 330.f), FVector2D(196.f, 34.f), TEXT("nome"), FString(), false);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Criar Guilda"), FVector2D(X + 228.f, Y + 328.f), FVector2D(118.f, 36.f), [this]() { OnCreateClicked(); }, TEXT("aba"), 10, KSoGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Convidar"), FVector2D(X + 354.f, Y + 328.f), FVector2D(100.f, 36.f), [this]() { OnInviteClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Aceitar convite"), FVector2D(X + 462.f, Y + 328.f), FVector2D(154.f, 36.f), [this]() { OnAcceptClicked(); }, TEXT("aba"), 10);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Expulsar"), FVector2D(X + 24.f, Y + 378.f), FVector2D(102.f, 36.f), [this]() { OnKickClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Promover"), FVector2D(X + 134.f, Y + 378.f), FVector2D(102.f, 36.f), [this]() { OnPromoteClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Transferir Lider"), FVector2D(X + 244.f, Y + 378.f), FVector2D(154.f, 36.f), [this]() { OnTransferClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Sair"), FVector2D(X + 406.f, Y + 378.f), FVector2D(88.f, 36.f), [this]() { OnLeaveClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Desfazer"), FVector2D(X + 502.f, Y + 378.f), FVector2D(114.f, 36.f), [this]() { OnDisbandClicked(); }, TEXT("aba"), 10, KSoErr);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 430.f), FVector2D(W - 48.f, 34.f), KSoOk, 10, false, ETextJustify::Center, true);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Guilda local (offline) - 20 membros maximos | tecla G fecha"), FVector2D(X + 24.f, Y + 474.f), FVector2D(W - 48.f, 20.f), KSoLabel, 9, false, ETextJustify::Center);
	// UE-CP-102: editor de relacoes de guilda (alianca/uniao e rival) - campo alvo + botoes dinamicos
	RelationInput = AoaClientUi::AddInput(WidgetTree, RootCanvas, FVector2D(X + 24.f, Y + 520.f), FVector2D(180.f, 32.f), TEXT("guilda alvo"), FString(), false);
	bBuilt = true;
}

void UAoaClientGuildWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	Social = InOwner ? InOwner->GetSocial() : nullptr;
	if (!bBuilt) { BuildTree(); }
	SelectedMember.Empty(); Feedback.Empty();
	MarkDraftPixels.Reset(); bMarkEditorOpen = false; bMarkDirty = false; MarkSelectedColor = 1;
	LoadMarkDraftFromServer();
	RefreshFromModel();
}

void UAoaClientGuildWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KSoErr : KSoOk)); }
}

void UAoaClientGuildWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	const float X = 320.f, Y = 70.f, W = 640.f;
	if (!Social) { SummaryString = TEXT("social=null"); return; }
	const TArray<FAoaGuildMember>& Members = Social->GetGuildMembers();
	const TArray<FAoaSocialMember>& Invites = Social->GetGuildInvites();
	const FString GuildName = Social->GetGuildName();
	if (GuildName.IsEmpty())
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Sem guilda"), FVector2D(X + 30.f, Y + 82.f), FVector2D(W - 60.f, 26.f), KSoGold, 14, true, ETextJustify::Center);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Digite um nome abaixo e clique em Criar Guilda,\nou aceite um convite pendente."), FVector2D(X + 30.f, Y + 114.f), FVector2D(W - 60.f, 56.f), KSoLabel, 11, false, ETextJustify::Center, true);
	}
	else
	{
		// UE-CP-095: preview grafico da marca 8x8 (24 px) ao lado do titulo
		DrawGuildMarkPreview(X + 30.f, Y + 79.f, 3.f);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Guilda: %s   |   Membros: %d/%d"), *GuildName, Members.Num(), UAoaSocialComponent::MaxGuildMembers), FVector2D(X + 62.f, Y + 80.f), FVector2D(W - 86.f, 22.f), KSoGold, 12, true, ETextJustify::Center);
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X + 24.f, Y + 106.f), FVector2D(W - 48.f, 24.f), FLinearColor(0.05f, 0.05f, 0.06f, 0.88f));
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Membro"), FVector2D(X + 34.f, Y + 108.f), FVector2D(280.f, 20.f), KSoGold, 10, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Nivel"), FVector2D(X + 400.f, Y + 108.f), FVector2D(60.f, 20.f), KSoGold, 10, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Cargo"), FVector2D(X + 490.f, Y + 108.f), FVector2D(120.f, 20.f), KSoGold, 10, true);
		for (int32 i = 0; i < Members.Num() && i < 5; ++i)
		{
			const FAoaGuildMember& M = Members[i];
			const bool bSel = M.Name.Equals(SelectedMember, ESearchCase::IgnoreCase);
			const FString Row = FString::Printf(TEXT("%s      Nv %d      %s   %s"), *M.Name, M.Level, UAoaSocialComponent::GuildRankName(M.Rank), M.bOnline ? TEXT("Online") : TEXT("Offline"));
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row, FVector2D(X + 24.f, Y + 132.f + i * 32.f), FVector2D(W - 48.f, 30.f), [this, Name = M.Name]() { SelectedMember = Name; RebuildDynamic(); }, bSel ? TEXT("row_active") : TEXT("row"), 10, bSel ? KSoGold : KSoText);
		}
		if (Members.Num() > 5) { AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("+ %d membros"), Members.Num() - 5), FVector2D(X + 28.f, Y + 292.f), FVector2D(W - 56.f, 16.f), KSoLabel, 8); }
		if (bMarkEditorOpen) { DrawGuildMarkEditor(X, Y, W); }
		// UE-CP-102: relacoes de guilda (aliados/rivais/pendentes) - leitura + acoes
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("RELACOES DE GUILDA"), FVector2D(X + 24.f, Y + 500.f), FVector2D(160.f, 16.f), KSoGold, 9, true, ETextJustify::Left);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Social->FormatGuildRelations(), FVector2D(X + 186.f, Y + 500.f), FVector2D(W - 210.f, 18.f), KSoText, 9, false, ETextJustify::Right);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Alianca"), FVector2D(X + 210.f, Y + 520.f), FVector2D(78.f, 32.f), [this]() { OnAllianceClicked(); }, TEXT("aba"), 9, KSoOk);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Rival"), FVector2D(X + 292.f, Y + 520.f), FVector2D(68.f, 32.f), [this]() { OnRivalClicked(); }, TEXT("aba"), 9, KSoErr);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Aceitar"), FVector2D(X + 364.f, Y + 520.f), FVector2D(78.f, 32.f), [this]() { OnAcceptAllianceClicked(); }, TEXT("aba"), 9, KSoGold);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Remover"), FVector2D(X + 446.f, Y + 520.f), FVector2D(84.f, 32.f), [this]() { OnRemoveRelationClicked(); }, TEXT("aba"), 9, KSoText);
		{
			// UE-CP-116: mostra o estado do handshake C1 E5/E6 quando conectado ao GameServer
			UWorld* WidgetWorld = OwnerCharacter ? OwnerCharacter->GetWorld() : nullptr;
			UAoaGameClientSubsystem* WidgetGc = WidgetWorld ? WidgetWorld->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
			const FString RelHint = (WidgetGc && WidgetGc->IsConnected() && WidgetGc->GetSessionState() == 3)
				? FString::Printf(TEXT("Servidor (E5/E6): %s"), *WidgetGc->GetGuildRelationSummary())
				: FString(TEXT("Alianca: solicita e aguarda Aceitar | Rival: declara rivalidade | Remover: desfaz (offline: Social local)"));
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, RelHint, FVector2D(X + 24.f, Y + 558.f), FVector2D(W - 48.f, 16.f), KSoLabel, 8, false, ETextJustify::Left, true);
		}
	}
	if (InvitesText)
	{
		if (Invites.Num() > 0) { InvitesText->SetText(FText::FromString(FString::Printf(TEXT("Convites de guilda: %d (ex.: %s) - clique em Aceitar convite."), Invites.Num(), *Invites[0].Name))); }
		else { InvitesText->SetText(FText::FromString(TEXT("Nenhum convite de guilda pendente."))); }
	}
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KSoErr : KSoOk)); }
	SummaryString = FString::Printf(TEXT("guild=%s members=%d invites=%d selected=%s feedback=%s | %s | rel=[%s]"), *GuildName, Members.Num(), Invites.Num(), *SelectedMember, *Feedback, *GetMarkSummary(), *Social->FormatGuildRelations());
}

void UAoaClientGuildWidget::EnsureMarkDraft()
{
	if (MarkDraftPixels.Num() != AoaGuildMark::PixelCount) { MarkDraftPixels.Init(0, AoaGuildMark::PixelCount); }
}

void UAoaClientGuildWidget::LoadMarkDraftFromServer()
{
	EnsureMarkDraft();
	if (OwnerCharacter)
	{
		if (UWorld* W = OwnerCharacter->GetWorld())
		{
			if (UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>())
			{
				const TArray<uint8> Bytes = GC->GetGuildMarkBytes();
				if (Bytes.Num() >= AoaGuildMark::ByteCount) { MarkDraftPixels = AoaGuildMark::DecodePixels(Bytes); bMarkDirty = false; return; }
			}
		}
		// UE-CP-102: sem marca do GameClient, usa a marca guardada no Social local (mesma exibida no HUD)
		if (Social && Social->GetGuildMark().Num() >= AoaGuildMark::ByteCount) { MarkDraftPixels = AoaGuildMark::DecodePixels(Social->GetGuildMark()); }
	}
	bMarkDirty = false;
}

void UAoaClientGuildWidget::DrawGuildMarkPreview(float PX, float PY, float CellPx)
{
	EnsureMarkDraft();
	if (!WidgetTree || !DynamicCanvas) { return; }
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX - 2.f, PY - 2.f), FVector2D(8.f * CellPx + 4.f, 8.f * CellPx + 4.f), FLinearColor(0.45f, 0.36f, 0.18f, 0.95f));
	for (int32 i = 0; i < AoaGuildMark::PixelCount; ++i)
	{
		const int32 x = i % AoaGuildMark::GridSize, y = i / AoaGuildMark::GridSize;
		const FLinearColor C = AoaGuildMark::PaletteColor(MarkDraftPixels.IsValidIndex(i) ? MarkDraftPixels[i] : 0);
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX + x * CellPx, PY + y * CellPx), FVector2D(CellPx, CellPx), C);
	}
}

void UAoaClientGuildWidget::DrawGuildMarkEditor(float X, float Y, float W)
{
	EnsureMarkDraft();
	if (!WidgetTree || !DynamicCanvas) { return; }
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X + 20.f, Y + 78.f), FVector2D(W - 40.f, 216.f), FLinearColor(0.025f, 0.025f, 0.035f, 0.985f));
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Marca da Guilda 8x8 (16 cores) - clique na grade para pintar"), FVector2D(X + 30.f, Y + 82.f), FVector2D(W - 60.f, 20.f), KSoGold, 11, true, ETextJustify::Left);
	// grade 8x8 (celula 20 px) em X+36, Y+108..Y+268
	const float GX = X + 36.f, GY = Y + 108.f, Cell = 20.f;
	for (int32 y = 0; y < 8; ++y)
	{
		for (int32 x = 0; x < 8; ++x)
		{
			const int32 i = y * 8 + x;
			const FVector2D P(GX + x * Cell, GY + y * Cell);
			AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P, FVector2D(Cell, Cell), [this, x, y]() { DevSetMarkPixel(x, y, MarkSelectedColor); }, TEXT("rect"), 1);
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P + FVector2D(1.f, 1.f), FVector2D(Cell - 2.f, Cell - 2.f), AoaGuildMark::PaletteColor(MarkDraftPixels.IsValidIndex(i) ? MarkDraftPixels[i] : 0));
		}
	}
	// paleta de 16 cores (2 linhas x 8, swatch 18 px) em X+222, Y+108
	const float PalX = X + 222.f, PalY = Y + 108.f, Sw = 18.f, Gap = 2.f;
	for (int32 c = 0; c < 16; ++c)
	{
		const int32 cx = c % 8, cy = c / 8;
		const FVector2D P(PalX + cx * (Sw + Gap), PalY + cy * (Sw + Gap));
		if (c == MarkSelectedColor) { AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P - FVector2D(2.f, 2.f), FVector2D(Sw + 4.f, Sw + 4.f), KSoGold); }
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), P, FVector2D(Sw, Sw), [this, c]() { DevSelectMarkColor(c); }, TEXT("rect"), 1);
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, P + FVector2D(1.f, 1.f), FVector2D(Sw - 2.f, Sw - 2.f), AoaGuildMark::PaletteColor(c));
	}
	const float BX = X + 400.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Cor selecionada: %d | Pintados: %d/64"), MarkSelectedColor, AoaGuildMark::CountPainted(MarkDraftPixels)), FVector2D(BX, Y + 100.f), FVector2D(208.f, 34.f), KSoText, 9, false, ETextJustify::Left, true);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Esp. H"), FVector2D(BX, Y + 140.f), FVector2D(60.f, 28.f), [this]() { DevMirrorMarkH(); }, TEXT("aba"), 9, KSoText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Esp. V"), FVector2D(BX + 64.f, Y + 140.f), FVector2D(60.f, 28.f), [this]() { DevMirrorMarkV(); }, TEXT("aba"), 9, KSoText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Limpar"), FVector2D(BX + 128.f, Y + 140.f), FVector2D(76.f, 28.f), [this]() { DevClearMark(); }, TEXT("aba"), 9, KSoErr);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Preencher"), FVector2D(BX, Y + 172.f), FVector2D(96.f, 28.f), [this]() { DevFillMark(MarkSelectedColor); }, TEXT("aba"), 9, KSoText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Enviar"), FVector2D(BX + 100.f, Y + 172.f), FVector2D(104.f, 28.f), [this]() { DevSendMark(); }, TEXT("aba"), 9, KSoGold);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Recarregar"), FVector2D(BX, Y + 204.f), FVector2D(96.f, 28.f), [this]() { DevReloadMarkFromServer(); }, TEXT("aba"), 9, KSoText);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Fechar"), FVector2D(BX + 100.f, Y + 204.f), FVector2D(104.f, 28.f), [this]() { DevCloseMarkEditor(); }, TEXT("aba"), 9, KSoText);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("draft=%s"), *AoaGuildMark::BytesHex(AoaGuildMark::EncodeBytes(MarkDraftPixels))), FVector2D(X + 222.f, Y + 262.f), FVector2D(390.f, 14.f), KSoLabel, 7, false, ETextJustify::Left);
}

FString UAoaClientGuildWidget::GetMarkSummary() const
{
	TArray<uint8> Pixels = MarkDraftPixels;
	if (Pixels.Num() != AoaGuildMark::PixelCount) { Pixels.Init(0, AoaGuildMark::PixelCount); }
	TArray<uint8> ServerBytes;
	if (OwnerCharacter)
	{
		if (UWorld* W = OwnerCharacter->GetWorld())
		{
			if (UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>()) { ServerBytes = GC->GetGuildMarkBytes(); }
		}
	}
	const TArray<uint8> DraftBytes = AoaGuildMark::EncodeBytes(Pixels);
	return FString::Printf(TEXT("markDraftPixels=%s markDraftBytes=%s markServer=%s painted=%d editor=%d color=%d dirty=%d match=%d"),
		*AoaGuildMark::PixelsHex(Pixels), *AoaGuildMark::BytesHex(DraftBytes), *AoaGuildMark::BytesHex(ServerBytes),
		AoaGuildMark::CountPainted(Pixels), bMarkEditorOpen ? 1 : 0, MarkSelectedColor, bMarkDirty ? 1 : 0, DraftBytes == ServerBytes ? 1 : 0);
}

void UAoaClientGuildWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	// UE-CP-095: mantem o draft = marca do servidor quando nao ha edicao pendente; apos envio, limpa dirty quando o servidor confirma
	if (!bMarkEditorOpen)
	{
		EnsureMarkDraft();
		if (bMarkDirty)
		{
			TArray<uint8> ServerBytes;
			if (OwnerCharacter) { if (UWorld* W = OwnerCharacter->GetWorld()) { if (UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>()) { ServerBytes = GC->GetGuildMarkBytes(); } } }
			if (ServerBytes.Num() >= AoaGuildMark::ByteCount && ServerBytes == AoaGuildMark::EncodeBytes(MarkDraftPixels)) { bMarkDirty = false; }
		}
		else
		{
			LoadMarkDraftFromServer();
		}
	}
	RebuildDynamic();
}

void UAoaClientGuildWidget::DevOpenMarkEditor()
{
	bMarkEditorOpen = true;
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevCloseMarkEditor()
{
	bMarkEditorOpen = false;
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevSelectMarkColor(int32 Color)
{
	MarkSelectedColor = FMath::Clamp(Color, 0, 15);
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevSetMarkPixel(int32 X, int32 Y, int32 Color)
{
	EnsureMarkDraft();
	if (X >= 0 && X < 8 && Y >= 0 && Y < 8)
	{
		MarkDraftPixels[Y * 8 + X] = static_cast<uint8>(FMath::Clamp(Color, 0, 15));
		bMarkDirty = true;
	}
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevFillMark(int32 Color)
{
	EnsureMarkDraft();
	AoaGuildMark::Fill(MarkDraftPixels, Color);
	bMarkDirty = true;
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevClearMark()
{
	EnsureMarkDraft();
	AoaGuildMark::Clear(MarkDraftPixels);
	bMarkDirty = true;
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevMirrorMarkH()
{
	EnsureMarkDraft();
	AoaGuildMark::MirrorHorizontal(MarkDraftPixels);
	bMarkDirty = true;
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevMirrorMarkV()
{
	EnsureMarkDraft();
	AoaGuildMark::MirrorVertical(MarkDraftPixels);
	bMarkDirty = true;
	RefreshFromModel();
}

void UAoaClientGuildWidget::DevReloadMarkFromServer()
{
	LoadMarkDraftFromServer();
	RefreshFromModel();
}

bool UAoaClientGuildWidget::DevSendMark()
{
	EnsureMarkDraft();
	if (!OwnerCharacter) { return false; }
	UWorld* W = OwnerCharacter->GetWorld();
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!GC)
	{
		SetFeedback(TEXT("GameClient indisponivel - marca nao enviada."), true);
		RefreshFromModel();
		return false;
	}
	const bool bReq = GC->RequestGuildMarkUpdate(AoaGuildMark::EncodeBytes(MarkDraftPixels));
	SetFeedback(bReq ? TEXT("Marca de guilda enviada ao servidor (0x55).") : TEXT("Falha ao enviar marca (sem conexao)."), !bReq);
	if (bReq) { bMarkDirty = true; } // sera limpo quando o servidor confirmar (C2 0x52 com o mesmo Mark)
	RefreshFromModel();
	return bReq;
}

FString UAoaClientGuildWidget::DevGetMarkDraftPixelsHex() const
{
	TArray<uint8> P = MarkDraftPixels;
	if (P.Num() != AoaGuildMark::PixelCount) { P.Init(0, AoaGuildMark::PixelCount); }
	return AoaGuildMark::PixelsHex(P);
}

FString UAoaClientGuildWidget::DevGetMarkDraftBytesHex() const
{
	TArray<uint8> P = MarkDraftPixels;
	if (P.Num() != AoaGuildMark::PixelCount) { P.Init(0, AoaGuildMark::PixelCount); }
	return AoaGuildMark::BytesHex(AoaGuildMark::EncodeBytes(P));
}

void UAoaClientGuildWidget::OnMarkButtonClicked()
{
	if (bMarkEditorOpen) { DevCloseMarkEditor(); } else { DevOpenMarkEditor(); }
}

void UAoaClientGuildWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.5f) { TickAccum = 0.f; RefreshFromModel(); }
}

FReply UAoaClientGuildWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::G || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool UAoaClientGuildWidget::DevCreateGuild(const FString& Name)
{
	if (!Social || !OwnerCharacter) { return false; }
	const FAoaSocialResult R = Social->CreateGuild(Name, Social->GetPlayerName(), OwnerCharacter->GetCharacterLevel());
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevInvite(const FString& Name)
{
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->InviteToGuild(Social->GetPlayerName(), Name, 1);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevAcceptFirstInvite()
{
	if (!Social || Social->GetGuildInvites().Num() == 0) { SetFeedback(TEXT("Nenhum convite de guilda pendente."), true); RefreshFromModel(); return false; }
	const FAoaSocialResult R = Social->AcceptGuildInvite(Social->GetGuildInvites()[0].Name);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevKickSelected()
{
	if (!Social) { return false; }
	if (SelectedMember.IsEmpty()) { SetFeedback(TEXT("Selecione um membro."), true); RefreshFromModel(); return false; }
	const FAoaSocialResult R = Social->KickFromGuild(Social->GetPlayerName(), SelectedMember);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	if (R.bSuccess) { SelectedMember.Empty(); }
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevPromoteSelected()
{
	if (!Social) { return false; }
	if (SelectedMember.IsEmpty()) { SetFeedback(TEXT("Selecione um membro."), true); RefreshFromModel(); return false; }
	EAoaGuildRank Cur = EAoaGuildRank::Member;
	Social->GetGuildRank(SelectedMember, Cur);
	const EAoaGuildRank NewRank = (Cur == EAoaGuildRank::Member) ? EAoaGuildRank::Officer : EAoaGuildRank::Member;
	const FAoaSocialResult R = Social->SetGuildRank(Social->GetPlayerName(), SelectedMember, NewRank);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevTransferSelected()
{
	if (!Social) { return false; }
	if (SelectedMember.IsEmpty()) { SetFeedback(TEXT("Selecione o novo lider."), true); RefreshFromModel(); return false; }
	const FAoaSocialResult R = Social->TransferGuildLeadership(Social->GetPlayerName(), SelectedMember);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevLeave()
{
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->LeaveGuild(Social->GetPlayerName());
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevDisband()
{
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->DisbandGuild(Social->GetPlayerName());
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
// UE-CP-102: relacoes de guilda (alianca/uniao e rival) no Social local
bool UAoaClientGuildWidget::DevProposeAlliance(const FString& TargetGuild)
{
	// UE-CP-116: conectado e com guilda no servidor -> handshake original C1 07 E5 (rel=1 req=1) por nome de guilda
	UWorld* W = OwnerCharacter ? OwnerCharacter->GetWorld() : nullptr;
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (GC && GC->IsConnected() && GC->GetSessionState() == 3 && !GC->GetGuildNameText().IsEmpty())
	{
		if (TargetGuild.IsEmpty()) { SetFeedback(TEXT("Falha: informe a guilda alvo"), true); RefreshFromModel(); return false; }
		const bool bSent = GC->RequestGuildRelationByName(1, 1, TargetGuild);
		SetFeedback(bSent ? FString::Printf(TEXT("Alianca enviada ao servidor (C1 07 E5 rel=1 req=1 alvo=%s)"), *TargetGuild) : TEXT("Falha ao enviar C1 E5 ao GameServer"), !bSent);
		RefreshFromModel(); return bSent;
	}
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->ProposeGuildAlliance(Social->GetPlayerName(), TargetGuild, 0);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevAcceptAlliance()
{
	// UE-CP-116: com pedido E5 pendente do servidor -> responde C1 08 E6 (accept=1) ao GuildIndex requisitante
	UWorld* W = OwnerCharacter ? OwnerCharacter->GetWorld() : nullptr;
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (GC && GC->IsConnected() && GC->GetSessionState() == 3 && GC->HasGuildRelationRequest())
	{
		const bool bSent = GC->RequestGuildRelationAnswer(GC->GetRelationType(), GC->GetRelationRequestType(), true, GC->GetRelationTargetIndex());
		SetFeedback(bSent ? FString::Printf(TEXT("Resposta ao servidor enviada (C1 08 E6 aceitar rel=%d req=%d)"), GC->GetRelationType(), GC->GetRelationRequestType()) : TEXT("Falha ao enviar C1 E6"), !bSent);
		RefreshFromModel(); return bSent;
	}
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->AnswerGuildAlliance(Social->GetPlayerName(), true);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevDeclineAlliance()
{
	UWorld* W = OwnerCharacter ? OwnerCharacter->GetWorld() : nullptr;
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (GC && GC->IsConnected() && GC->GetSessionState() == 3 && GC->HasGuildRelationRequest())
	{
		const bool bSent = GC->RequestGuildRelationAnswer(GC->GetRelationType(), GC->GetRelationRequestType(), false, GC->GetRelationTargetIndex());
		SetFeedback(bSent ? FString::Printf(TEXT("Recusa enviada ao servidor (C1 08 E6 recusar rel=%d req=%d)"), GC->GetRelationType(), GC->GetRelationRequestType()) : TEXT("Falha ao enviar C1 E6"), !bSent);
		RefreshFromModel(); return bSent;
	}
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->AnswerGuildAlliance(Social->GetPlayerName(), false);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevDeclareRival(const FString& TargetGuild)
{
	UWorld* W = OwnerCharacter ? OwnerCharacter->GetWorld() : nullptr;
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (GC && GC->IsConnected() && GC->GetSessionState() == 3 && !GC->GetGuildNameText().IsEmpty())
	{
		if (TargetGuild.IsEmpty()) { SetFeedback(TEXT("Falha: informe a guilda alvo"), true); RefreshFromModel(); return false; }
		const bool bSent = GC->RequestGuildRelationByName(2, 1, TargetGuild);
		SetFeedback(bSent ? FString::Printf(TEXT("Rivalidade enviada ao servidor (C1 07 E5 rel=2 req=1 alvo=%s)"), *TargetGuild) : TEXT("Falha ao enviar C1 E5 ao GameServer"), !bSent);
		RefreshFromModel(); return bSent;
	}
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->DeclareGuildRival(Social->GetPlayerName(), TargetGuild, 0);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientGuildWidget::DevRemoveRelation(const FString& TargetGuild)
{
	UWorld* W = OwnerCharacter ? OwnerCharacter->GetWorld() : nullptr;
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (GC && GC->IsConnected() && GC->GetSessionState() == 3 && !GC->GetGuildNameText().IsEmpty() && Social)
	{
		int32 Rel = 0;
		if (Social->IsGuildAlly(TargetGuild)) { Rel = 1; }
		else if (Social->IsGuildRival(TargetGuild)) { Rel = 2; }
		if (Rel > 0)
		{
			const bool bSent = GC->RequestGuildRelationByName(Rel, 2, TargetGuild);
			SetFeedback(bSent ? FString::Printf(TEXT("Desfazer relacao enviado ao servidor (C1 07 E5 rel=%d req=2 alvo=%s)"), Rel, *TargetGuild) : TEXT("Falha ao enviar C1 E5 ao GameServer"), !bSent);
			RefreshFromModel(); return bSent;
		}
	}
	if (!Social) { return false; }
	const FAoaSocialResult R = Social->RemoveGuildRelation(Social->GetPlayerName(), TargetGuild);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
FString UAoaClientGuildWidget::GetRelationSummary() const
{
	return Social ? Social->FormatGuildRelations() : FString(TEXT("social=null"));
}
void UAoaClientGuildWidget::OnAllianceClicked() { DevProposeAlliance(RelationInput ? RelationInput->GetText().ToString().TrimStartAndEnd() : FString()); }
void UAoaClientGuildWidget::OnRivalClicked() { DevDeclareRival(RelationInput ? RelationInput->GetText().ToString().TrimStartAndEnd() : FString()); }
void UAoaClientGuildWidget::OnAcceptAllianceClicked() { DevAcceptAlliance(); }
void UAoaClientGuildWidget::OnRemoveRelationClicked() { DevRemoveRelation(RelationInput ? RelationInput->GetText().ToString().TrimStartAndEnd() : FString()); }
void UAoaClientGuildWidget::OnCreateClicked() { DevCreateGuild(NameInput ? NameInput->GetText().ToString().TrimStartAndEnd() : FString()); }
void UAoaClientGuildWidget::OnInviteClicked() { DevInvite(NameInput ? NameInput->GetText().ToString().TrimStartAndEnd() : FString()); }
void UAoaClientGuildWidget::OnAcceptClicked() { DevAcceptFirstInvite(); }
void UAoaClientGuildWidget::OnKickClicked() { DevKickSelected(); }
void UAoaClientGuildWidget::OnPromoteClicked() { DevPromoteSelected(); }
void UAoaClientGuildWidget::OnTransferClicked() { DevTransferSelected(); }
void UAoaClientGuildWidget::OnLeaveClicked() { DevLeave(); }
void UAoaClientGuildWidget::OnDisbandClicked() { DevDisband(); }
void UAoaClientGuildWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
