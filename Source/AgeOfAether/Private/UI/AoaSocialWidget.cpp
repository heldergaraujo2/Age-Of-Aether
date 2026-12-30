#include "UI/AoaSocialWidget.h"
#include "Character/AoaCharacter.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Brushes/SlateColorBrush.h"
#include "Styling/SlateTypes.h"

namespace
{
	const FLinearColor KSoText(0.90f, 0.88f, 0.82f, 1.f);
	const FLinearColor KSoLabel(0.72f, 0.68f, 0.58f, 1.f);
	const FLinearColor KSoGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KSoOk(0.45f, 0.90f, 0.50f, 1.f);
	const FLinearColor KSoErr(1.0f, 0.62f, 0.28f, 1.f);
	const TCHAR* KLocalPeer = TEXT("Bia");
	const TCHAR* KLocalGuildPeer = TEXT("Cael");
	const TCHAR* KLocalGuildName = TEXT("Lobos de Aether");
}

UTexture2D* UAoaSocialWidget::LoadArt(const TCHAR* AssetName)
{
	FString An(AssetName);
	FString Path;
	if (An.StartsWith(TEXT("HD:")))
	{
		const FString Name = FString::Printf(TEXT("T_HD_%s"), *An.RightChop(3));
		Path = FString::Printf(TEXT("/Game/AgeOfAether/UI/OriginalHD/%s.%s"), *Name, *Name);
	}
	else
	{
		Path = FString::Printf(TEXT("/Game/AgeOfAether/UI/BlackSteel/%s.%s"), AssetName, AssetName);
	}
	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path);
	if (Tex) { LoadedTextures.AddUnique(Tex); }
	return Tex;
}

UImage* UAoaSocialWidget::MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadArt(AssetName)) { Img->SetBrushFromTexture(Tex, false); }
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Img);
	S->SetPosition(Pos); S->SetSize(Size);
	return Img;
}

UTextBlock* UAoaSocialWidget::MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Text));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FontSize));
	T->SetVisibility(ESlateVisibility::HitTestInvisible);
	T->SetShadowOffset(FVector2D(1.f, 1.f));
	T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(T);
	S->SetPosition(Pos); S->SetSize(Size);
	return T;
}

UButton* UAoaSocialWidget::MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UTexture2D* Normal = LoadArt(TEXT("HD:ui_btn_normal"));
	UTexture2D* Hover = LoadArt(TEXT("HD:ui_btn_hover"));
	UTexture2D* Pressed = LoadArt(TEXT("HD:ui_btn_pressed"));
	UTexture2D* Disabled = LoadArt(TEXT("HD:ui_btn_disabled"));
	auto MakeBrush = [&Size](UTexture2D* Tex) -> FSlateBrush
	{
		FSlateBrush Br;
		Br.SetResourceObject(Tex);
		Br.ImageSize = Size;
		Br.DrawAs = ESlateBrushDrawType::Image;
		return Br;
	};
	FButtonStyle Style;
	Style.SetNormal(MakeBrush(Normal));
	Style.SetHovered(MakeBrush(Hover));
	Style.SetPressed(MakeBrush(Pressed));
	Style.SetDisabled(MakeBrush(Disabled));
	Style.SetNormalPadding(FMargin(0.f));
	Style.SetPressedPadding(FMargin(1.f, 1.f));
	B->SetStyle(Style);
	B->SetBackgroundColor(FLinearColor::White);
	UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Txt->SetText(FText::FromString(Label));
	Txt->SetColorAndOpacity(FSlateColor(KSoText));
	Txt->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 10));
	Txt->SetJustification(ETextJustify::Center);
	B->AddChild(Txt);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
	S->SetPosition(Pos); S->SetSize(Size);
	return B;
}

void UAoaSocialWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("RootScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DesignSize"));
	Design->SetWidthOverride(DesignWidth);
	Design->SetHeightOverride(DesignHeight);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	Design->AddChild(RootCanvas);

	auto MakeOpaque = [this](const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Color);
		B->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
		S->SetPosition(Pos); S->SetSize(Size);
	};
	auto MakeBorderedPanel = [&MakeOpaque](const FVector2D& Pos, const FVector2D& Size)
	{
		MakeOpaque(Pos, Size, FLinearColor(0.52f, 0.39f, 0.18f, 1.f));
		MakeOpaque(Pos + FVector2D(3.f, 3.f), Size - FVector2D(6.f, 6.f), FLinearColor(0.045f, 0.040f, 0.034f, 1.f));
	};

	MakeOpaque(FVector2D(8.f, 8.f), FVector2D(1164.f, 704.f), FLinearColor(0.032f, 0.029f, 0.025f, 1.f));
	MakeArtImage(TEXT("HD:ui_social_frame"), FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight));
	MakeLabel(TEXT("SOCIAL E CHAT"), FVector2D(44.f, 22.f), FVector2D(600.f, 42.f), KSoGold, 24, true);

	// ---- chat (esquerda)
	MakeBorderedPanel(FVector2D(40.f, 84.f), FVector2D(620.f, 434.f));
	ChatLogText = MakeLabel(TEXT(""), FVector2D(56.f, 98.f), FVector2D(588.f, 404.f), KSoText, 13);
	ChatLogText->SetAutoWrapText(true);

	UButton* ChanBtn = MakeArtButton(TEXT("Canal: GERAL"), FVector2D(44.f, 530.f), FVector2D(190.f, 40.f));
	ChanBtn->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnCycleChannel);
	ChannelLabel = Cast<UTextBlock>(ChanBtn->GetChildAt(0));
	ChatInput = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass(), TEXT("ChatInput"));
	ChatInput->SetHintText(FText::FromString(TEXT("Digite sua mensagem...")));
	ChatInput->SetForegroundColor(KSoText);
	{
		FEditableTextBoxStyle TbStyle = ChatInput->GetWidgetStyle();
		TbStyle.SetBackgroundImageNormal(FSlateColorBrush(FLinearColor(0.065f, 0.055f, 0.045f, 1.f)));
		TbStyle.SetBackgroundImageHovered(FSlateColorBrush(FLinearColor(0.095f, 0.080f, 0.060f, 1.f)));
		TbStyle.SetBackgroundImageFocused(FSlateColorBrush(FLinearColor(0.115f, 0.095f, 0.070f, 1.f)));
		TbStyle.SetBackgroundColor(FSlateColor(FLinearColor(0.065f, 0.055f, 0.045f, 1.f)));
		TbStyle.SetForegroundColor(FSlateColor(KSoText));
		TbStyle.SetFocusedForegroundColor(FSlateColor(KSoText));
		TbStyle.SetPadding(FMargin(8.f, 4.f));
		ChatInput->SetWidgetStyle(TbStyle);
	}
	ChatInput->OnTextCommitted.AddDynamic(this, &UAoaSocialWidget::OnChatTextCommitted);
	{
		UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(ChatInput);
		S->SetPosition(FVector2D(244.f, 530.f)); S->SetSize(FVector2D(300.f, 40.f));
	}
	UButton* SendBtn = MakeArtButton(TEXT("Enviar"), FVector2D(556.f, 530.f), FVector2D(104.f, 40.f));
	SendBtn->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnSendClicked);

	FeedbackText = MakeLabel(TEXT(""), FVector2D(44.f, 580.f), FVector2D(616.f, 44.f), KSoLabel, 13, true);
	FeedbackText->SetAutoWrapText(true);
	UTextBlock* Hint = MakeLabel(TEXT("Enter envia | K fecha | parceiros ao lado sao locais (sinteticos)"), FVector2D(44.f, 650.f), FVector2D(616.f, 30.f), KSoLabel, 11);
	Hint->SetAutoWrapText(false);

	// ---- grupo
	MakeBorderedPanel(FVector2D(684.f, 84.f), FVector2D(456.f, 154.f));
	MakeLabel(TEXT("GRUPO"), FVector2D(700.f, 94.f), FVector2D(240.f, 24.f), KSoGold, 16, true);
	PartyText = MakeLabel(TEXT("Sem grupo"), FVector2D(700.f, 122.f), FVector2D(424.f, 42.f), KSoText, 11);
	PartyText->SetAutoWrapText(true);
	UButton* BCreateParty = MakeArtButton(TEXT("Criar grupo"), FVector2D(700.f, 178.f), FVector2D(126.f, 38.f));
	BCreateParty->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnCreateParty);
	UButton* BInviteBia = MakeArtButton(TEXT("Convidar Bia"), FVector2D(834.f, 178.f), FVector2D(134.f, 38.f));
	BInviteBia->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnInviteBia);
	UButton* BLeaveParty = MakeArtButton(TEXT("Sair do grupo"), FVector2D(976.f, 178.f), FVector2D(146.f, 38.f));
	BLeaveParty->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnLeaveParty);

	// ---- guilda
	MakeBorderedPanel(FVector2D(684.f, 248.f), FVector2D(456.f, 154.f));
	MakeLabel(TEXT("GUILDA"), FVector2D(700.f, 258.f), FVector2D(240.f, 24.f), KSoGold, 16, true);
	GuildText = MakeLabel(TEXT("Sem guilda"), FVector2D(700.f, 286.f), FVector2D(424.f, 42.f), KSoText, 11);
	GuildText->SetAutoWrapText(true);
	UButton* BCreateGuild = MakeArtButton(TEXT("Criar guilda"), FVector2D(700.f, 342.f), FVector2D(140.f, 38.f));
	BCreateGuild->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnCreateGuild);
	UButton* BInviteCael = MakeArtButton(TEXT("Convidar Cael"), FVector2D(848.f, 342.f), FVector2D(142.f, 38.f));
	BInviteCael->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnInviteCael);
	UButton* BLeaveGuild = MakeArtButton(TEXT("Sair"), FVector2D(998.f, 342.f), FVector2D(124.f, 38.f));
	BLeaveGuild->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnLeaveGuild);

	// ---- amigos
	MakeBorderedPanel(FVector2D(684.f, 412.f), FVector2D(456.f, 112.f));
	MakeLabel(TEXT("AMIGOS"), FVector2D(700.f, 420.f), FVector2D(240.f, 22.f), KSoGold, 15, true);
	FriendsText = MakeLabel(TEXT("Sem amigos"), FVector2D(700.f, 446.f), FVector2D(424.f, 32.f), KSoText, 11);
	FriendsText->SetAutoWrapText(true);
	UButton* BAddFriend = MakeArtButton(TEXT("Add Bia"), FVector2D(700.f, 480.f), FVector2D(160.f, 32.f));
	BAddFriend->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnAddFriend);
	UButton* BRemoveFriend = MakeArtButton(TEXT("Remover Bia"), FVector2D(870.f, 480.f), FVector2D(160.f, 32.f));
	BRemoveFriend->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnRemoveFriend);

	// ---- ranking
	MakeBorderedPanel(FVector2D(684.f, 534.f), FVector2D(456.f, 110.f));
	MakeLabel(TEXT("RANKING LOCAL"), FVector2D(700.f, 541.f), FVector2D(260.f, 22.f), KSoGold, 14, true);
	RankingText = MakeLabel(TEXT(""), FVector2D(700.f, 565.f), FVector2D(426.f, 72.f), KSoText, 10);

	UButton* CloseBtn = MakeArtButton(TEXT("Fechar (K)"), FVector2D(1012.f, 660.f), FVector2D(126.f, 42.f));
	CloseBtn->OnClicked.AddDynamic(this, &UAoaSocialWidget::OnCloseClicked);

	bBuilt = true;
}

void UAoaSocialWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaSocialWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	BuildTree();
	RefreshFromModel();
}

FReply UAoaSocialWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::K) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaSocialWidget::SetContext(AAoaCharacter* InOwner)
{
	BuildTree();
	OwnerCharacter = InOwner;
	Social = InOwner ? InOwner->GetSocial() : nullptr;
	RefreshFromModel();
}

void UAoaSocialWidget::SetFeedback(bool bSuccess, const FString& Message)
{
	FeedbackString = FString::Printf(TEXT("%s: %s"), bSuccess ? TEXT("OK") : TEXT("Falha"), *Message);
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(FeedbackString));
		FeedbackText->SetColorAndOpacity(FSlateColor(bSuccess ? KSoOk : KSoErr));
	}
}

void UAoaSocialWidget::Report(const FAoaSocialResult& R)
{
	SetFeedback(R.bSuccess, R.Detail);
	RefreshFromModel();
}

void UAoaSocialWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !RootCanvas || !Social) { return; }
	if (ChatLogText) { ChatLogText->SetText(FText::FromString(Social->FormatRecentChat(12))); }
	if (ChannelLabel) { ChannelLabel->SetText(FText::FromString(FString::Printf(TEXT("Canal: %s"), UAoaSocialComponent::ChannelName(CurrentChannel)))); }
	if (PartyText) { PartyText->SetText(FText::FromString(Social->FormatParty())); }
	if (GuildText) { GuildText->SetText(FText::FromString(Social->FormatGuild())); }
	if (FriendsText) { FriendsText->SetText(FText::FromString(Social->FormatFriends())); }
	if (RankingText) { RankingText->SetText(FText::FromString(Social->FormatRanking(4))); }
}

bool UAoaSocialWidget::VerifyLayoutWithinBounds(FString& OutViolation) const
{
	OutViolation.Empty();
	if (!RootCanvas) { OutViolation = TEXT("RootCanvas ausente"); return false; }
	for (UWidget* Child : RootCanvas->GetAllChildren())
	{
		if (!Child) { continue; }
		if (const UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Child->Slot))
		{
			if (PanelSlot->GetAutoSize()) { continue; }
			const FVector2D P = PanelSlot->GetPosition();
			const FVector2D S = PanelSlot->GetSize();
			if (P.X < -0.5 || P.Y < -0.5 || P.X + S.X > DesignWidth + 0.5 || P.Y + S.Y > DesignHeight + 0.5)
			{
				OutViolation = FString::Printf(TEXT("%s fora do design: pos(%.0f,%.0f) size(%.0f,%.0f)"), *Child->GetName(), P.X, P.Y, S.X, S.Y);
				return false;
			}
		}
	}
	return true;
}

void UAoaSocialWidget::SendCurrentChat()
{
	if (!Social || !ChatInput) { SetFeedback(false, TEXT("dominio social ausente")); return; }
	const FString Text = ChatInput->GetText().ToString();
	const FString Target = (CurrentChannel == EAoaChatChannel::Whisper) ? FString(KLocalPeer) : FString();
	const FAoaSocialResult R = Social->SendChat(CurrentChannel, Text, Target);
	SetFeedback(R.bSuccess, R.Detail);
	if (R.bSuccess)
	{
		ChatInput->SetText(FText::GetEmpty());
		// eco local para canais com parceiro sintetico (demonstracao de chat recebido)
		if (CurrentChannel == EAoaChatChannel::Whisper) { Social->ReceiveChat(EAoaChatChannel::Whisper, KLocalPeer, TEXT("Recebido! Boa sorte na cacada."), Social->GetPlayerName()); }
		else if (CurrentChannel == EAoaChatChannel::General) { Social->ReceiveChat(EAoaChatChannel::General, KLocalPeer, TEXT("Boa sorte, aventureiro!")); }
	}
	RefreshFromModel();
}

void UAoaSocialWidget::OnSendClicked() { SendCurrentChat(); }

void UAoaSocialWidget::OnChatTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (CommitMethod == ETextCommit::OnEnter || CommitMethod == ETextCommit::OnUserMovedFocus) { SendCurrentChat(); }
}

void UAoaSocialWidget::OnCycleChannel()
{
	switch (CurrentChannel)
	{
	case EAoaChatChannel::General: CurrentChannel = EAoaChatChannel::Party; break;
	case EAoaChatChannel::Party: CurrentChannel = EAoaChatChannel::Guild; break;
	case EAoaChatChannel::Guild: CurrentChannel = EAoaChatChannel::Whisper; break;
	default: CurrentChannel = EAoaChatChannel::General; break;
	}
	SetFeedback(true, FString::Printf(TEXT("Canal selecionado: %s"), UAoaSocialComponent::ChannelName(CurrentChannel)));
	RefreshFromModel();
}

void UAoaSocialWidget::OnCreateParty()
{
	if (!Social || !OwnerCharacter) { return; }
	Report(Social->CreateParty(Social->GetPlayerName(), OwnerCharacter->GetCharacterLevel()));
}

void UAoaSocialWidget::OnInviteBia()
{
	if (!Social || !OwnerCharacter) { return; }
	FAoaSocialResult R = Social->InviteToParty(Social->GetPlayerName(), KLocalPeer, 5);
	if (R.bSuccess) { R = Social->AcceptPartyInvite(KLocalPeer); }
	Report(R);
}

void UAoaSocialWidget::OnLeaveParty()
{
	if (!Social) { return; }
	Report(Social->LeaveParty(Social->GetPlayerName()));
}

void UAoaSocialWidget::OnCreateGuild()
{
	if (!Social || !OwnerCharacter) { return; }
	Report(Social->CreateGuild(KLocalGuildName, Social->GetPlayerName(), OwnerCharacter->GetCharacterLevel()));
}

void UAoaSocialWidget::OnInviteCael()
{
	if (!Social) { return; }
	FAoaSocialResult R = Social->InviteToGuild(Social->GetPlayerName(), KLocalGuildPeer, 7);
	if (R.bSuccess) { R = Social->AcceptGuildInvite(KLocalGuildPeer); }
	Report(R);
}

void UAoaSocialWidget::OnLeaveGuild()
{
	if (!Social) { return; }
	Report(Social->LeaveGuild(Social->GetPlayerName()));
}

void UAoaSocialWidget::OnAddFriend()
{
	if (!Social) { return; }
	Report(Social->AddFriend(KLocalPeer, 5));
}

void UAoaSocialWidget::OnRemoveFriend()
{
	if (!Social) { return; }
	Report(Social->RemoveFriend(KLocalPeer));
}

void UAoaSocialWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
