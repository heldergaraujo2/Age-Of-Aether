#include "UI/AoaClientFriendsWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Social/AoaSocialComponent.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Input/Events.h"
#include "Input/Reply.h"

namespace
{
	const FLinearColor KFrGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KFrText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KFrLabel(0.70f, 0.68f, 0.62f, 1.f);
	const FLinearColor KFrErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KFrOk(0.52f, 0.92f, 0.58f, 1.f);
	const FVector2D KWinPos(390.f, 150.f);
	const FVector2D KWinSize(600.f, 492.f);
}

void UAoaClientFriendsWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClientFriendsWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("FrScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("FrDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("FrCanvas"));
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

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, KWinPos, KWinSize, TEXT("My Friend"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), KWinPos + FVector2D(KWinSize.X - 40.f, 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KFrGold);

	// Abas
	const float TabY = KWinPos.Y + 72.f;
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Friends List"), FVector2D(KWinPos.X + 12.f, TabY), FVector2D(138.f, 34.f), [this]() { OnFriendsTab(); }, TEXT("aba"), 11, KFrGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Letter Box"), FVector2D(KWinPos.X + 156.f, TabY), FVector2D(120.f, 34.f), [this]() { OnLettersTab(); }, TEXT("aba"), 11);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Window List"), FVector2D(KWinPos.X + 282.f, TabY), FVector2D(126.f, 34.f), [this]() { OnWindowsTab(); }, TEXT("aba"), 11);
	RefuseText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("[ ] Refuse Chat"), FVector2D(KWinPos.X + 424.f, TabY + 7.f), FVector2D(150.f, 22.f), KFrLabel, 11);
	UAoaClientButton* RefuseBtn = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(""), FVector2D(KWinPos.X + 418.f, TabY + 1.f), FVector2D(166.f, 32.f), [this]() { OnRefuseChatClicked(); }, TEXT("row"), 1);
	if (RefuseBtn) { RefuseBtn->SetVisibility(ESlateVisibility::Visible); }

	// Area de conteudo (recriada por aba)
	ContentCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("FrContent"));
	ContentCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* CS = RootCanvas->AddChildToCanvas(ContentCanvas)) { CS->SetPosition(KWinPos + FVector2D(12.f, 114.f)); CS->SetSize(FVector2D(KWinSize.X - 24.f, 240.f)); }

	// Rodape: adicionar/excluir/chat
	const float BotY = KWinPos.Y + 364.f;
	FriendInput = AoaClientUi::AddInput(WidgetTree, RootCanvas, FVector2D(KWinPos.X + 16.f, BotY), FVector2D(220.f, 34.f), TEXT("nome"), FString(), false);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Add Friend"), FVector2D(KWinPos.X + 246.f, BotY - 2.f), FVector2D(104.f, 36.f), [this]() { OnAddFriendClicked(); }, TEXT("aba"), 10, KFrGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Delete"), FVector2D(KWinPos.X + 356.f, BotY - 2.f), FVector2D(86.f, 36.f), [this]() { OnDeleteFriendClicked(); }, TEXT("aba"), 10);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Chat"), FVector2D(KWinPos.X + 448.f, BotY - 2.f), FVector2D(86.f, 36.f), [this]() { OnChatClicked(); }, TEXT("aba"), 10);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KWinPos.X + 16.f, BotY + 42.f), FVector2D(KWinSize.X - 32.f, 22.f), KFrLabel, 11, false, ETextJustify::Left, true);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Status: lista local de amigos (cliente original OGOCX)  |  tecla F fecha"), FVector2D(KWinPos.X + 16.f, BotY + 68.f), FVector2D(KWinSize.X - 32.f, 18.f), KFrLabel, 9, false, ETextJustify::Center);

	bBuilt = true;
	RebuildContent();
}

void UAoaClientFriendsWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	if (!bBuilt) { BuildTree(); }
	RefreshFromModel();
}

void UAoaClientFriendsWidget::SetTab(int32 NewTab)
{
	ActiveTab = FMath::Clamp(NewTab, 0, 2);
	SelectedFriend = -1;
	SelectedFriendName.Empty();
	RebuildContent();
}

void UAoaClientFriendsWidget::RefreshFromModel()
{
	UAoaSocialComponent* Soc = OwnerCharacter ? OwnerCharacter->GetSocial() : nullptr;
	if (!Soc)
	{
		SummaryString = TEXT("social=null");
		return;
	}
	const int32 NumFriends = Soc->GetFriends().Num();
	if (SelectedFriend >= NumFriends) { SelectedFriend = -1; SelectedFriendName.Empty(); }
	SummaryString = FString::Printf(TEXT("tab=%d friends=%d selected=%s refuse=%d party=%d guild=%s"),
		ActiveTab, NumFriends, *SelectedFriendName, bRefuseChat ? 1 : 0, Soc->GetPartyMembers().Num(), *Soc->GetGuildName());
	RebuildContent();
}

void UAoaClientFriendsWidget::RebuildContent()
{
	if (!ContentCanvas) { return; }
	ContentCanvas->ClearChildren();
	UAoaSocialComponent* Soc = OwnerCharacter ? OwnerCharacter->GetSocial() : nullptr;
	if (!Soc)
	{
		AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Componente social indisponivel."), FVector2D(8.f, 8.f), FVector2D(520.f, 24.f), KFrErr, 12);
		return;
	}
	if (ActiveTab == 0)
	{
		AoaClientUi::AddRect(WidgetTree, ContentCanvas, FVector2D(0.f, 0.f), FVector2D(576.f, 26.f), FLinearColor(0.08f, 0.08f, 0.09f, 0.92f));
		AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Friend's Name"), FVector2D(12.f, 4.f), FVector2D(260.f, 20.f), KFrGold, 11, true);
		AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Level"), FVector2D(330.f, 4.f), FVector2D(60.f, 20.f), KFrGold, 11, true);
		AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Status"), FVector2D(430.f, 4.f), FVector2D(130.f, 20.f), KFrGold, 11, true);
		const TArray<FAoaSocialMember>& Friends = Soc->GetFriends();
		if (Friends.Num() == 0)
		{
			AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Nenhum amigo adicionado ainda.\nDigite o nome abaixo e clique em Add Friend."), FVector2D(12.f, 58.f), FVector2D(552.f, 60.f), KFrLabel, 12, false, ETextJustify::Center, true);
		}
		const int32 MaxVisible = FMath::Min(Friends.Num(), 5);
		for (int32 i = 0; i < MaxVisible; ++i)
		{
			const FAoaSocialMember& M = Friends[i];
			const bool bSel = (i == SelectedFriend);
			const FString RowText = FString::Printf(TEXT("%-24s      Nv %-3d    %s"), *M.Name, M.Level, M.bOnline ? TEXT("Online") : TEXT("Offline"));
			AoaClientUi::AddButton(WidgetTree, ContentCanvas, RowText, FVector2D(0.f, 30.f + i * 34.f), FVector2D(576.f, 32.f),
				[this, i, Name = M.Name]() { SelectedFriend = i; SelectedFriendName = Name; RebuildContent(); }, bSel ? TEXT("row_active") : TEXT("row"), 11, bSel ? KFrGold : KFrText);
		}
		if (Friends.Num() > MaxVisible)
		{
			AoaClientUi::AddText(WidgetTree, ContentCanvas, FString::Printf(TEXT("+ %d amigos (lista local)"), Friends.Num() - MaxVisible), FVector2D(8.f, 204.f), FVector2D(560.f, 16.f), KFrLabel, 9);
		}
		AoaClientUi::AddText(WidgetTree, ContentCanvas, FString::Printf(TEXT("Grupo: %s   |   Guilda: %s"), Soc->GetPartyMembers().Num() > 0 ? *Soc->FormatParty() : TEXT("nenhum"), Soc->GetGuildName().IsEmpty() ? TEXT("nenhuma") : *Soc->GetGuildName()), FVector2D(0.f, 220.f), FVector2D(576.f, 18.f), KFrLabel, 9, false, ETextJustify::Center);
	}
	else if (ActiveTab == 1)
	{
		AoaClientUi::AddRect(WidgetTree, ContentCanvas, FVector2D(0.f, 0.f), FVector2D(576.f, 26.f), FLinearColor(0.08f, 0.08f, 0.09f, 0.92f));
		AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Letter Box - mensagens"), FVector2D(12.f, 4.f), FVector2D(260.f, 20.f), KFrGold, 11, true);
		const TArray<FAoaChatMessage>& Log = Soc->GetChatLog();
		if (Log.Num() == 0)
		{
			AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Nenhuma carta no momento."), FVector2D(12.f, 60.f), FVector2D(552.f, 24.f), KFrLabel, 13, false, ETextJustify::Center);
		}
		else
		{
			const int32 Start = FMath::Max(0, Log.Num() - 8);
			for (int32 i = Start; i < Log.Num(); ++i)
			{
				const FString Line = FString::Printf(TEXT("[%s] %s: %s"), UAoaSocialComponent::ChannelName(Log[i].Channel), *Log[i].Sender, *Log[i].Text);
				AoaClientUi::AddText(WidgetTree, ContentCanvas, Line, FVector2D(8.f, 32.f + (i - Start) * 28.f), FVector2D(560.f, 26.f), KFrText, 11);
			}
		}
	}
	else
	{
		AoaClientUi::AddRect(WidgetTree, ContentCanvas, FVector2D(0.f, 0.f), FVector2D(576.f, 26.f), FLinearColor(0.08f, 0.08f, 0.09f, 0.92f));
		AoaClientUi::AddText(WidgetTree, ContentCanvas, TEXT("Window List - janelas do cliente"), FVector2D(12.f, 4.f), FVector2D(320.f, 20.f), KFrGold, 11, true);
		const TCHAR* Lines[] = {
			TEXT("C  -  Personagem / Central de Status"),
			TEXT("V  -  Inventario"),
			TEXT("F  -  My Friend (esta janela)"),
			TEXT("H / J  -  Eventos e Invasoes"),
			TEXT("U  -  Menu do sistema"),
			TEXT("T  -  Troca segura"),
			TEXT("Esc  -  Opcoes")
		};
		for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i)
		{
			AoaClientUi::AddText(WidgetTree, ContentCanvas, Lines[i], FVector2D(14.f, 38.f + i * 28.f), FVector2D(540.f, 24.f), KFrText, 12);
		}
	}
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KFrErr : KFrOk));
	}
}

void UAoaClientFriendsWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg;
	bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KFrErr : KFrOk));
	}
}

void UAoaClientFriendsWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.5f)
	{
		TickAccum = 0.f;
		UAoaSocialComponent* Soc = OwnerCharacter ? OwnerCharacter->GetSocial() : nullptr;
		if (Soc)
		{
			const int32 NumFriends = Soc->GetFriends().Num();
			SummaryString = FString::Printf(TEXT("tab=%d friends=%d selected=%s refuse=%d party=%d guild=%s"),
				ActiveTab, NumFriends, *SelectedFriendName, bRefuseChat ? 1 : 0, Soc->GetPartyMembers().Num(), *Soc->GetGuildName());
			if (ActiveTab == 0 && NumFriends != LastFriendCount) { RebuildContent(); }
			LastFriendCount = NumFriends;
		}
	}
}

FReply UAoaClientFriendsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::F || Key == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClientFriendsWidget::OnFriendsTab() { SetTab(0); }
void UAoaClientFriendsWidget::OnLettersTab() { SetTab(1); }
void UAoaClientFriendsWidget::OnWindowsTab() { SetTab(2); }

void UAoaClientFriendsWidget::OnAddFriendClicked()
{
	UAoaSocialComponent* Soc = OwnerCharacter ? OwnerCharacter->GetSocial() : nullptr;
	if (!Soc) { return; }
	const FString Name = FriendInput ? FriendInput->GetText().ToString().TrimStartAndEnd() : FString();
	if (Name.Len() < 2 || Name.Len() > 16) { SetFeedback(TEXT("Nome invalido: use 2 a 16 caracteres."), true); return; }
	const FAoaSocialResult R = Soc->AddFriend(Name, 1);
	SetFeedback(R.bSuccess ? FString::Printf(TEXT("Amigo '%s' adicionado."), *Name) : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	if (R.bSuccess && FriendInput) { FriendInput->SetText(FText::FromString(FString())); }
	RefreshFromModel();
}

void UAoaClientFriendsWidget::OnDeleteFriendClicked()
{
	if (SelectedFriendName.IsEmpty()) { SetFeedback(TEXT("Selecione um amigo na lista para excluir."), true); return; }
	if (UAoaSocialComponent* Soc = OwnerCharacter ? OwnerCharacter->GetSocial() : nullptr)
	{
		const FAoaSocialResult R = Soc->RemoveFriend(SelectedFriendName);
		SetFeedback(R.bSuccess ? FString::Printf(TEXT("Amigo '%s' removido."), *SelectedFriendName) : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
		if (R.bSuccess) { SelectedFriendName.Empty(); SelectedFriend = -1; }
		RefreshFromModel();
	}
}

void UAoaClientFriendsWidget::OnChatClicked()
{
	if (OwnerCharacter)
	{
		AAoaCharacter* Char = OwnerCharacter;
		OnCloseRequested.Broadcast();
		Char->ToggleSocialPanel();
	}
}

void UAoaClientFriendsWidget::OnRefuseChatClicked()
{
	bRefuseChat = !bRefuseChat;
	if (RefuseText) { RefuseText->SetText(FText::FromString(bRefuseChat ? TEXT("[X] Refuse Chat") : TEXT("[ ] Refuse Chat"))); }
	SetFeedback(bRefuseChat ? TEXT("Chat recusado para a sessao local.") : TEXT("Chat liberado."), false);
}

void UAoaClientFriendsWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
