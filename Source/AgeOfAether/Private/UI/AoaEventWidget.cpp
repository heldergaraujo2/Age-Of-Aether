#include "UI/AoaEventWidget.h"
#include "Character/AoaCharacter.h"
#include "Events/AoaEventSubsystem.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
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
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace
{
	const FLinearColor KEvText(0.90f, 0.88f, 0.82f, 1.f);
	const FLinearColor KEvLabel(0.72f, 0.68f, 0.58f, 1.f);
	const FLinearColor KEvGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KEvOk(0.45f, 0.90f, 0.50f, 1.f);
	const FLinearColor KEvErr(1.0f, 0.62f, 0.28f, 1.f);
}

UTexture2D* UAoaEventWidget::LoadArt(const TCHAR* AssetName)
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

UImage* UAoaEventWidget::MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadArt(AssetName)) { Img->SetBrushFromTexture(Tex, false); }
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Img);
	S->SetPosition(Pos); S->SetSize(Size);
	return Img;
}

UTextBlock* UAoaEventWidget::MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold)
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

UButton* UAoaEventWidget::MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size)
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
	Txt->SetColorAndOpacity(FSlateColor(KEvText));
	Txt->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 10));
	Txt->SetJustification(ETextJustify::Center);
	B->AddChild(Txt);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
	S->SetPosition(Pos); S->SetSize(Size);
	return B;
}

void UAoaEventWidget::BuildTree()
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

	MakeOpaque(FVector2D(8.f, 8.f), FVector2D(1024.f, 704.f), FLinearColor(0.032f, 0.029f, 0.025f, 1.f));
	MakeArtImage(TEXT("HD:ui_dialog_frame"), FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight));

	TitleText = MakeLabel(TEXT("AGENDA DE EVENTOS"), FVector2D(44.f, 26.f), FVector2D(700.f, 42.f), KEvGold, 24, true);
	ClockText = MakeLabel(TEXT(""), FVector2D(44.f, 70.f), FVector2D(950.f, 28.f), KEvLabel, 14);

	RowEventIds.SetNum(MaxRows);
	for (int32 i = 0; i < MaxRows; ++i)
	{
		const float X = 36.f;
		const float Y = 106.f + i * 170.f;
		const float W = 968.f;
		MakeBorderedPanel(FVector2D(X, Y), FVector2D(W, 158.f));
		RowNameTexts.Add(MakeLabel(TEXT("(sem evento)"), FVector2D(X + 14.f, Y + 8.f), FVector2D(600.f, 28.f), KEvGold, 18, true));
		RowStateTexts.Add(MakeLabel(TEXT(""), FVector2D(X + 14.f, Y + 38.f), FVector2D(630.f, 24.f), KEvText, 14, true));
		UTextBlock* Desc = MakeLabel(TEXT(""), FVector2D(X + 14.f, Y + 64.f), FVector2D(620.f, 40.f), KEvLabel, 12);
		Desc->SetAutoWrapText(true);
		RowDescTexts.Add(Desc);
		RowProgressTexts.Add(MakeLabel(TEXT(""), FVector2D(X + 14.f, Y + 108.f), FVector2D(620.f, 38.f), KEvText, 13));

		UButton* EnterBtn = MakeArtButton(TEXT("Inscrever"), FVector2D(X + 650.f, Y + 14.f), FVector2D(140.f, 42.f));
		UButton* LeaveBtn = MakeArtButton(TEXT("Sair"), FVector2D(X + 802.f, Y + 14.f), FVector2D(150.f, 42.f));
		UButton* ClaimBtn = MakeArtButton(TEXT("Resgatar"), FVector2D(X + 650.f, Y + 66.f), FVector2D(140.f, 42.f));
		switch (i)
		{
		case 0: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnEnterRow0); LeaveBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnLeaveRow0); ClaimBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnClaimRow0); break;
		case 1: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnEnterRow1); LeaveBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnLeaveRow1); ClaimBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnClaimRow1); break;
		default: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnEnterRow2); LeaveBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnLeaveRow2); ClaimBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnClaimRow2); break;
		}
		RowEnterButtons.Add(EnterBtn);
		RowLeaveButtons.Add(LeaveBtn);
		RowClaimButtons.Add(ClaimBtn);
	}

	FeedbackText = MakeLabel(TEXT(""), FVector2D(40.f, 662.f), FVector2D(800.f, 40.f), KEvLabel, 13, true);
	UButton* CloseBtn = MakeArtButton(TEXT("Fechar (J)"), FVector2D(886.f, 658.f), FVector2D(118.f, 44.f));
	CloseBtn->OnClicked.AddDynamic(this, &UAoaEventWidget::OnCloseClicked);

	bBuilt = true;
}

void UAoaEventWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaEventWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	BuildTree();
	RefreshFromModel();
}

FReply UAoaEventWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::J) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaEventWidget::SetContext(AAoaCharacter* InOwner)
{
	BuildTree();
	OwnerCharacter = InOwner;
	Events = (InOwner && InOwner->GetWorld()) ? InOwner->GetWorld()->GetSubsystem<UAoaEventSubsystem>() : nullptr;
	RefreshFromModel();
}

void UAoaEventWidget::SetFeedback(bool bSuccess, const FString& Message)
{
	FeedbackString = FString::Printf(TEXT("%s: %s"), bSuccess ? TEXT("OK") : TEXT("Falha"), *Message);
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(FeedbackString));
		FeedbackText->SetColorAndOpacity(FSlateColor(bSuccess ? KEvOk : KEvErr));
	}
}

namespace
{
	FString FormatMMSS(double Seconds)
	{
		const int32 Total = FMath::Max(0, FMath::CeilToInt(Seconds));
		return FString::Printf(TEXT("%02d:%02d"), Total / 60, Total % 60);
	}
}

void UAoaEventWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !RootCanvas) { return; }
	if (!Events && OwnerCharacter && OwnerCharacter->GetWorld()) { Events = OwnerCharacter->GetWorld()->GetSubsystem<UAoaEventSubsystem>(); }
	if (!Events) { return; }

	const TArray<FAoaEventDefinition> Defs = Events->GetDefinitions();
	const TArray<FAoaEventState> States = Events->GetEventStates();
	const double Now = Events->GetNowSeconds();
	if (ClockText)
	{
		int32 ActiveCount = 0;
		for (const FAoaEventState& S : States) { if (S.Phase == EAoaEventPhase::Active) { ++ActiveCount; } }
		ClockText->SetText(FText::FromString(FString::Printf(TEXT("Relogio do mundo: %s   |   Eventos ativos: %d   |   Tecla J fecha"), *FormatMMSS(Now), ActiveCount)));
	}

	for (int32 i = 0; i < MaxRows; ++i)
	{
		if (!RowNameTexts.IsValidIndex(i)) { continue; }
		if (Defs.IsValidIndex(i) && States.IsValidIndex(i))
		{
			const FAoaEventDefinition& D = Defs[i];
			const FAoaEventState& S = States[i];
			RowEventIds[i] = D.EventId;
			RowNameTexts[i]->SetText(FText::FromString(D.DisplayName));
			FString StateStr;
			if (S.Phase == EAoaEventPhase::Active)
			{
				StateStr = FString::Printf(TEXT("ATIVO  |  termina em %s  |  ocorrencia %d"), *FormatMMSS(S.EndTime - Now), S.Occurrence + 1);
				if (S.bParticipant) { StateStr += TEXT("  |  INSCRITO"); }
				else if (S.bCompleted) { StateStr += FString::Printf(TEXT("  |  CONCLUIDO%s"), S.bRewardGranted ? TEXT(" (pago)") : (S.bRewardPending ? TEXT(" (recompensa pendente)") : TEXT(""))); }
				else if (S.bFailed) { StateStr += TEXT("  |  FALHOU"); }
				else if (S.bWasLeft) { StateStr += TEXT("  |  SAIU"); }
			}
			else if (S.Phase == EAoaEventPhase::Scheduled)
			{
				StateStr = FString::Printf(TEXT("AGENDADO  |  comeca em %s  |  ocorrencia %d"), *FormatMMSS(S.StartTime - Now), S.Occurrence + 1);
			}
			else
			{
				StateStr = TEXT("ENCERRADO (ocorrencia unica)");
			}
			const double Cd = Events->GetCooldownRemaining(D.EventId);
			if (Cd > 0.001) { StateStr += FString::Printf(TEXT("  |  cooldown %s"), *FormatMMSS(Cd)); }
			RowStateTexts[i]->SetText(FText::FromString(StateStr));
			RowDescTexts[i]->SetText(FText::FromString(D.Description));
			const FString ItemName = D.RewardItemId.IsNone() ? FString(TEXT("sem item")) : FString::Printf(TEXT("%s x%d"), *D.RewardItemId.ToString(), D.RewardItemQty);
			RowProgressTexts[i]->SetText(FText::FromString(FString::Printf(TEXT("Progresso: %d/%d abates  |  Score: %d  |  Recompensa: %d ouro + %s  |  Nv min %d"),
				S.Kills, D.ObjectiveKills, S.Score, D.RewardGold, *ItemName, D.MinLevel)));

			const bool bCanEnter = S.Phase == EAoaEventPhase::Active && !S.bParticipant && !S.bCompleted && !S.bFailed && !S.bWasLeft && Cd <= 0.001;
			RowEnterButtons[i]->SetVisibility(bCanEnter ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
			RowLeaveButtons[i]->SetVisibility((S.Phase == EAoaEventPhase::Active && S.bParticipant) ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
			const bool bCanClaim = (S.bRewardPending || (S.bCompleted && !S.bRewardGranted));
			RowClaimButtons[i]->SetVisibility(bCanClaim ? ESlateVisibility::Visible : ESlateVisibility::Hidden);
		}
		else
		{
			RowEventIds[i] = NAME_None;
			RowNameTexts[i]->SetText(FText::FromString(TEXT("(sem evento na agenda)")));
			RowStateTexts[i]->SetText(FText::GetEmpty());
			RowDescTexts[i]->SetText(FText::GetEmpty());
			RowProgressTexts[i]->SetText(FText::GetEmpty());
			RowEnterButtons[i]->SetVisibility(ESlateVisibility::Hidden);
			RowLeaveButtons[i]->SetVisibility(ESlateVisibility::Hidden);
			RowClaimButtons[i]->SetVisibility(ESlateVisibility::Hidden);
		}
	}
}

bool UAoaEventWidget::VerifyLayoutWithinBounds(FString& OutViolation) const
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

void UAoaEventWidget::EnterRow(int32 RowIndex)
{
	if (!Events || !OwnerCharacter || !RowEventIds.IsValidIndex(RowIndex) || RowEventIds[RowIndex].IsNone()) { SetFeedback(false, TEXT("evento indisponivel")); return; }
	const FAoaEventActionResult R = Events->TryEnterEvent(OwnerCharacter, RowEventIds[RowIndex]);
	SetFeedback(R.bSuccess, R.Detail);
	RefreshFromModel();
}

void UAoaEventWidget::LeaveRow(int32 RowIndex)
{
	if (!Events || !OwnerCharacter || !RowEventIds.IsValidIndex(RowIndex) || RowEventIds[RowIndex].IsNone()) { SetFeedback(false, TEXT("evento indisponivel")); return; }
	const FAoaEventActionResult R = Events->TryLeaveEvent(OwnerCharacter, RowEventIds[RowIndex]);
	SetFeedback(R.bSuccess, R.Detail);
	RefreshFromModel();
}

void UAoaEventWidget::ClaimRow(int32 RowIndex)
{
	if (!Events || !OwnerCharacter || !RowEventIds.IsValidIndex(RowIndex) || RowEventIds[RowIndex].IsNone()) { SetFeedback(false, TEXT("evento indisponivel")); return; }
	const FAoaEventActionResult R = Events->ClaimReward(OwnerCharacter, RowEventIds[RowIndex]);
	SetFeedback(R.bSuccess, R.Detail);
	RefreshFromModel();
}

void UAoaEventWidget::OnEnterRow0() { EnterRow(0); }
void UAoaEventWidget::OnEnterRow1() { EnterRow(1); }
void UAoaEventWidget::OnEnterRow2() { EnterRow(2); }
void UAoaEventWidget::OnLeaveRow0() { LeaveRow(0); }
void UAoaEventWidget::OnLeaveRow1() { LeaveRow(1); }
void UAoaEventWidget::OnLeaveRow2() { LeaveRow(2); }
void UAoaEventWidget::OnClaimRow0() { ClaimRow(0); }
void UAoaEventWidget::OnClaimRow1() { ClaimRow(1); }
void UAoaEventWidget::OnClaimRow2() { ClaimRow(2); }
void UAoaEventWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
