#include "SelectChar/AoaSelectCharWidget.h"
#include "Character/AoaVisualCatalog.h"
#include "Engine/Texture2D.h"
#include "UI/AoaClientUiStyle.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Input/Reply.h"
#include "InputCoreTypes.h"

namespace
{
	// SC-01F (Edicao fosca): carvao, linho e vinho (sem dourado cromado) apenas no SelectChar.
	const FLinearColor KGold(0.61f, 0.55f, 0.456f, 1.f);      // Linho (destaque fosco)
	const FLinearColor KIvory(0.84f, 0.81f, 0.74f, 1.f);      // Marfim fosco
	const FLinearColor KLabel(0.56f, 0.53f, 0.48f, 1.f);
	const FLinearColor KErr(0.82f, 0.38f, 0.34f, 1.f);        // Vinho claro legivel
	const FLinearColor KOk(0.52f, 0.74f, 0.56f, 1.f);
	const FLinearColor KCharcoal(0.006f, 0.009f, 0.012f, 1.f);
	const FLinearColor KWine(0.16f, 0.037f, 0.034f, 1.f);

	static FString LobbyClassName(int32 LobbyClassIndex)
	{
		switch (LobbyClassIndex)
		{
		case 0: return TEXT("Dark Knight");
		case 1: return TEXT("Dark Wizard");
		case 2: return TEXT("Fairy Elf");
		case 3: return TEXT("Magic Gladiator");
		case 4: return TEXT("Dark Lord");
		case 6: return TEXT("Rage Fighter");
		default: return TEXT("Summoner");
		}
	}

	// SC-01F: modal SelectChar fosco (carvao/linho/vinho) sem alterar o estilo compartilhado do restante do jogo.
	static void AddMattePanel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size)
	{
		AoaClientUi::AddRect(Tree, Canvas, Pos - FVector2D(2.f, 2.f), Size + FVector2D(4.f, 4.f), FLinearColor(0.246f, 0.256f, 0.24f, 0.9f));
		AoaClientUi::AddRect(Tree, Canvas, Pos, Size, FLinearColor(0.006f, 0.009f, 0.012f, 0.96f));
		AoaClientUi::AddRect(Tree, Canvas, Pos, FVector2D(Size.X, 2.f), FLinearColor(0.61f, 0.55f, 0.456f, 0.75f));
		AoaClientUi::AddRect(Tree, Canvas, Pos + FVector2D(0.f, Size.Y - 2.f), FVector2D(Size.X, 2.f), FLinearColor(0.16f, 0.037f, 0.034f, 0.95f));
	}
	static UAoaClientButton* AddMatteButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, const FVector2D& Pos, const FVector2D& Size, TFunction<void()> Action, int32 FontSize, const FLinearColor& TextColor)
	{
		UAoaClientButton* Btn = AoaClientUi::AddButton(Tree, Canvas, Label, Pos, Size, MoveTemp(Action), TEXT("aba"), FontSize, TextColor);
		if (Btn) { Btn->SetBackgroundColor(FLinearColor(0.45f, 0.22f, 0.30f, 1.f)); }
		return Btn;
	}

	static int32 LobbyToServerClass(int32 LobbyClassIndex)
	{
		// Same mapping already used by the legacy lobby: DK=1, DW=0, others unchanged (server: 0 DW,1 DK,2 FE,3 MG,4 DL,5 SU,6 RF).
		switch (LobbyClassIndex)
		{
		case 0: return 1;
		case 1: return 0;
		default: return LobbyClassIndex;
		}
	}
}

void UAoaSelectCharWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	SetIsFocusable(true);
	BuildRoot();
	SetVisibility(ESlateVisibility::SelfHitTestInvisible);
}

void UAoaSelectCharWidget::BuildRoot()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("SelectScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SelectDesign"));
	Design->SetWidthOverride(2560.f);
	Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("SelectInnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill);
	InnerScale->SetStretchDirection(EStretchDirection::Both);
	Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SelectInnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth);
	InnerDesign->SetHeightOverride(DesignHeight);
	InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SelectRootCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	InnerDesign->AddChild(RootCanvas);

	auto AddLayer = [this](const TCHAR* Name) -> UCanvasPanel*
	{
		UCanvasPanel* Layer = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), FName(Name));
		Layer->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
		if (UCanvasPanelSlot* Slot = RootCanvas->AddChildToCanvas(Layer))
		{
			Slot->SetAnchors(FAnchors(0.f, 0.f, 0.f, 0.f));
			Slot->SetPosition(FVector2D(0.f, 0.f));
			Slot->SetSize(FVector2D(DesignWidth, DesignHeight));
		}
		return Layer;
	};
	PersistentLayer = AddLayer(TEXT("SelectPersistentLayer"));
	ModalLayer = AddLayer(TEXT("SelectModalLayer"));

	AccountText = AoaClientUi::AddText(WidgetTree, PersistentLayer, FString(), FVector2D(180.f, 16.f), FVector2D(420.f, 26.f), KLabel, 12, false, ETextJustify::Left, false);
	PersistentBackButton = AddMatteButton(WidgetTree, PersistentLayer, TEXT("< Voltar ao login"), FVector2D(20.f, 14.f), FVector2D(150.f, 34.f), [this]() { if (BackCallback) { BackCallback(); } }, 12, KIvory);
	PersistentDeleteButton = AddMatteButton(WidgetTree, PersistentLayer, TEXT("Excluir"), FVector2D(20.f, 56.f), FVector2D(150.f, 34.f), [this]() { if (DeleteCallback) { DeleteCallback(); } }, 12, KErr);
	PersistentDeleteButton->SetVisibility(ESlateVisibility::Collapsed);
	bBuilt = true;
}

void UAoaSelectCharWidget::SetAccountLabel(const FString& InAccountName)
{
	AccountLabel = InAccountName;
	if (AccountText) { AccountText->SetText(FText::FromString(AccountLabel.IsEmpty() ? FString() : FString::Printf(TEXT("Conta: %s"), *AccountLabel))); }
}

void UAoaSelectCharWidget::SetBackCallback(TFunction<void()> InBack) { BackCallback = MoveTemp(InBack); }
void UAoaSelectCharWidget::SetDeleteCallback(TFunction<void()> InDelete) { DeleteCallback = MoveTemp(InDelete); }

void UAoaSelectCharWidget::UpdatePersistentVisibility()
{
	if (PersistentLayer) { PersistentLayer->SetVisibility((bPersistentVisible && !IsModalOpen()) ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed); }
	if (PersistentDeleteButton) { PersistentDeleteButton->SetVisibility((bInspectionActive && !IsModalOpen()) ? ESlateVisibility::Visible : ESlateVisibility::Collapsed); }
}

void UAoaSelectCharWidget::SetPersistentVisible(bool bVisible)
{
	bPersistentVisible = bVisible;
	UpdatePersistentVisibility();
}

void UAoaSelectCharWidget::SetInspectionActive(bool bActive, const FString& CharName)
{
	bInspectionActive = bActive;
	UpdatePersistentVisibility();
}

void UAoaSelectCharWidget::ClearModal()
{
	if (ModalLayer) { ModalLayer->ClearChildren(); }
	ModalTitleText = nullptr; ModalMessageText = nullptr; CreateFeedbackText = nullptr; CreateNameInput = nullptr;
	CreateOkButton = nullptr; CreateCancelButton = nullptr;
}

void UAoaSelectCharWidget::AddModalDim(float Alpha)
{
	if (ModalLayer)
	{
		AoaClientUi::AddRect(WidgetTree, ModalLayer, FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight), FLinearColor(0.f, 0.f, 0.f, Alpha));
	}
}

bool UAoaSelectCharWidget::IsModalOpen() const { return ModalMode != EModalMode::None; }
FString UAoaSelectCharWidget::GetModalSummary() const { return ModalSummary; }
FString UAoaSelectCharWidget::GetCreateName() const { return CreateNameInput ? CreateNameInput->GetText().ToString() : CreateNameCache; }

void UAoaSelectCharWidget::ShowLoading(const FString& Message)
{
	BuildRoot();
	ClearModal();
	ModalMode = EModalMode::Loading;
	ModalSummary = FString::Printf(TEXT("mode=Loading msg=%s"), *Message);
	AddModalDim(0.18f);
	AddMattePanel(WidgetTree, ModalLayer, FVector2D(440.f, 620.f), FVector2D(400.f, 64.f));
	AoaClientUi::AddText(WidgetTree, ModalLayer, Message.IsEmpty() ? TEXT("Carregando personagens...") : Message, FVector2D(456.f, 638.f), FVector2D(368.f, 26.f), KIvory, 14, true, ETextJustify::Center);
	UpdatePersistentVisibility();
}

void UAoaSelectCharWidget::ShowError(const FString& Title, const FString& Message, TFunction<void()> InRetry)
{
	BuildRoot();
	ClearModal();
	ModalMode = EModalMode::Error;
	RetryCallback = MoveTemp(InRetry);
	ModalSummary = FString::Printf(TEXT("mode=Error title=%s msg=%s retry=%d"), *Title, *Message, RetryCallback ? 1 : 0);
	AddModalDim(0.55f);
	AddMattePanel(WidgetTree, ModalLayer, FVector2D(360.f, 220.f), FVector2D(560.f, 280.f));
	AoaClientUi::AddText(WidgetTree, ModalLayer, Title, FVector2D(380.f, 236.f), FVector2D(520.f, 32.f), KErr, 18, true, ETextJustify::Center);
	ModalMessageText = AoaClientUi::AddText(WidgetTree, ModalLayer, Message, FVector2D(396.f, 286.f), FVector2D(488.f, 96.f), KIvory, 12, false, ETextJustify::Center, true);
	const bool bRetry = static_cast<bool>(RetryCallback != nullptr);
	if (bRetry)
	{
		AddMatteButton(WidgetTree, ModalLayer, TEXT("Tentar novamente"), FVector2D(436.f, 426.f), FVector2D(176.f, 44.f), [this]() { if (RetryCallback) { TFunction<void()> Cb = RetryCallback; Cb(); } }, 13, KGold);
		AddMatteButton(WidgetTree, ModalLayer, TEXT("Voltar ao login"), FVector2D(628.f, 426.f), FVector2D(176.f, 44.f), [this]() { if (BackCallback) { BackCallback(); } }, 13, KIvory);
	}
	else
	{
		AddMatteButton(WidgetTree, ModalLayer, TEXT("Voltar ao login"), FVector2D(542.f, 426.f), FVector2D(196.f, 44.f), [this]() { if (BackCallback) { BackCallback(); } }, 13, KGold);
	}
	UpdatePersistentVisibility();
}

void UAoaSelectCharWidget::ShowCreate(int32 SeatIndex, TFunction<void(const FString&, int32)> InConfirm, TFunction<void(int32)> InCancel)
{
	BuildRoot();
	CreateSeatIndex = SeatIndex;
	CreateConfirmCallback = MoveTemp(InConfirm);
	CreateCancelCallback = MoveTemp(InCancel);
	CreateError.Empty();
	bCreateBusy = false;
	ModalMode = EModalMode::Create;
	RebuildCreatePanel();
	UpdatePersistentVisibility();
	bPendingFocusCreate = true;
}

void UAoaSelectCharWidget::RebuildCreatePanel()
{
	ClearModal();
	ModalMode = EModalMode::Create;
	ModalSummary = FString::Printf(TEXT("mode=Create seat=%d class=%s busy=%d error=%s"), CreateSeatIndex, *LobbyClassName(SelectedClass), bCreateBusy ? 1 : 0, CreateError.IsEmpty() ? TEXT("-") : *CreateError);
	AddModalDim(0.52f);
	AddMattePanel(WidgetTree, ModalLayer, FVector2D(164.f, 90.f), FVector2D(952.f, 544.f));
	AoaClientUi::AddText(WidgetTree, ModalLayer, CreateSeatIndex >= 0 ? FString::Printf(TEXT("CRIAR PERSONAGEM  -  VAGA %d"), CreateSeatIndex + 1) : TEXT("CRIAR PERSONAGEM"), FVector2D(290.f, 110.f), FVector2D(700.f, 34.f), KGold, 20, true, ETextJustify::Center);
	const FString Portrait = AoaVisualCatalog::Path(AoaVisualCatalog::ClassKey(LobbyToServerClass(SelectedClass), TEXT("portrait")));
	AoaClientUi::AddRect(WidgetTree, ModalLayer, FVector2D(194,160), FVector2D(315,423), KWine);
	AoaClientUi::AddRect(WidgetTree, ModalLayer, FVector2D(196,162), FVector2D(311,419), KCharcoal);
	if (auto* Tex = Portrait.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Portrait))
	{
		AoaClientUi::AddImage(WidgetTree, ModalLayer, Tex, FVector2D(207,163), FVector2D(288,384));
	}
	AoaClientUi::AddText(WidgetTree, ModalLayer, LobbyClassName(SelectedClass), FVector2D(197,545), FVector2D(309,26), KGold, 15, true, ETextJustify::Center);
	AoaClientUi::AddText(WidgetTree, ModalLayer, TEXT("Nome do personagem (2 a 14 letras ou numeros)"), FVector2D(540,172), FVector2D(522,24), KLabel, 12);
	CreateNameInput = AoaClientUi::AddInput(WidgetTree, ModalLayer, FVector2D(540.f, 202.f), FVector2D(330.f, 34.f), TEXT("ex.: Aventureiro"), CreateNameCache, false);
	if (CreateNameInput)
	{
		CreateNameInput->OnTextCommitted.AddDynamic(this, &UAoaSelectCharWidget::HandleCreateTextCommitted);
		if (bCreateBusy) { CreateNameInput->SetIsEnabled(false); }
	}
	AoaClientUi::AddText(WidgetTree, ModalLayer, TEXT("Escolha a classe:"), FVector2D(540.f, 253.f), FVector2D(522.f, 22.f), KLabel, 12);
	for (int32 I = 0; I < AoaClientUi::ClassCount(); ++I)
	{
		const int32 Col = I % 2; const int32 Row = I / 2;
		const FVector2D BP(540.f + Col * 268.f, 282.f + Row * 42.f);
		const bool bSel = I == SelectedClass;
		UAoaClientButton* Btn = AoaClientUi::AddButton(WidgetTree, ModalLayer, AoaClientUi::ClassDisplayName(I), BP, FVector2D(252.f, 38.f), [this, I]()
		{
			if (bCreateBusy) { return; }
			CreateNameCache = GetCreateName();
			SelectedClass = I;
			RebuildCreatePanel();
			bPendingFocusCreate = true;
		}, bSel ? TEXT("row_active") : TEXT("row"), 14, bSel ? KGold : AoaClientUi::ClassColor(I));
		if (Btn && bCreateBusy) { Btn->SetIsEnabled(false); }
	}
	AoaClientUi::AddText(WidgetTree, ModalLayer, AoaClientUi::ClassDescription(SelectedClass), FVector2D(540.f, 461.f), FVector2D(522.f, 40.f), AoaClientUi::ClassColor(SelectedClass), 11, true, ETextJustify::Center, true);
	CreateFeedbackText = AoaClientUi::AddText(WidgetTree, ModalLayer, CreateError, FVector2D(540.f, 507.f), FVector2D(522.f, 38.f), KErr, 12, false, ETextJustify::Center);
	CreateOkButton = AddMatteButton(WidgetTree, ModalLayer, bCreateBusy ? TEXT("Criando...") : TEXT("Criar"), FVector2D(632.f, 554.f), FVector2D(150.f, 44.f), [this]()
	{
		if (bCreateBusy) { return; }
		CreateNameCache = GetCreateName();
		CreateError.Empty();
		if (CreateConfirmCallback) { CreateConfirmCallback(CreateNameCache.TrimStartAndEnd(), SelectedClass); }
	}, 14, KGold);
	CreateCancelButton = AddMatteButton(WidgetTree, ModalLayer, TEXT("Cancelar"), FVector2D(829.f, 554.f), FVector2D(150.f, 44.f), [this]()
	{
		if (bCreateBusy) { return; }
		const int32 Seat = CreateSeatIndex;
		if (CreateCancelCallback) { CreateCancelCallback(Seat); }
	}, 14, KIvory);
	if (CreateOkButton && bCreateBusy) { CreateOkButton->SetIsEnabled(false); }
	if (CreateCancelButton && bCreateBusy) { CreateCancelButton->SetIsEnabled(false); }
	UpdatePersistentVisibility();
}

void UAoaSelectCharWidget::SetCreateError(const FString& Error)
{
	CreateError = Error;
	bCreateBusy = false;
	if (ModalMode == EModalMode::Create)
	{
		RebuildCreatePanel();
		bPendingFocusCreate = true;
	}
}

void UAoaSelectCharWidget::SetCreateBusy(bool bBusy, const FString& Message)
{
	bCreateBusy = bBusy;
	if (!Message.IsEmpty()) { CreateError = Message; }
	if (ModalMode == EModalMode::Create)
	{
		RebuildCreatePanel();
		bPendingFocusCreate = !bBusy;
	}
}

void UAoaSelectCharWidget::ShowDeleteConfirm(const FString& CharName, TFunction<void()> InConfirm, TFunction<void()> InCancel)
{
	BuildRoot();
	ClearModal();
	ModalMode = EModalMode::DeleteConfirm;
	DeleteConfirmCallback = MoveTemp(InConfirm);
	DeleteCancelCallback = MoveTemp(InCancel);
	ModalSummary = FString::Printf(TEXT("mode=DeleteConfirm char=%s"), *CharName);
	AddModalDim(0.55f);
	AddMattePanel(WidgetTree, ModalLayer, FVector2D(400.f, 240.f), FVector2D(480.f, 240.f));
	AoaClientUi::AddText(WidgetTree, ModalLayer, TEXT("EXCLUIR PERSONAGEM"), FVector2D(420.f, 254.f), FVector2D(440.f, 30.f), KGold, 18, true, ETextJustify::Center);
	AoaClientUi::AddText(WidgetTree, ModalLayer, FString::Printf(TEXT("Deseja realmente excluir '%s'?"), *CharName), FVector2D(420.f, 302.f), FVector2D(440.f, 44.f), KIvory, 13, false, ETextJustify::Center, true);
	AoaClientUi::AddText(WidgetTree, ModalLayer, TEXT("O personagem sera removido no GameServer/DataServer."), FVector2D(420.f, 350.f), FVector2D(440.f, 22.f), KErr, 11, false, ETextJustify::Center);
	AddMatteButton(WidgetTree, ModalLayer, TEXT("Sim, excluir"), FVector2D(472.f, 396.f), FVector2D(150.f, 44.f), [this]() { if (DeleteConfirmCallback) { DeleteConfirmCallback(); } }, 13, KErr);
	AddMatteButton(WidgetTree, ModalLayer, TEXT("Cancelar"), FVector2D(660.f, 396.f), FVector2D(130.f, 44.f), [this]() { if (DeleteCancelCallback) { DeleteCancelCallback(); } }, 13, KIvory);
	UpdatePersistentVisibility();
}

void UAoaSelectCharWidget::CloseModal()
{
	ModalMode = EModalMode::None;
	ModalSummary = TEXT("mode=None");
	ClearModal();
	RetryCallback = nullptr;
	CreateConfirmCallback = nullptr; CreateCancelCallback = nullptr;
	DeleteConfirmCallback = nullptr; DeleteCancelCallback = nullptr;
	bCreateBusy = false; bPendingFocusCreate = false;
	UpdatePersistentVisibility();
}

void UAoaSelectCharWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	if (bPendingFocusCreate && ModalMode == EModalMode::Create && CreateNameInput && !bCreateBusy)
	{
		bPendingFocusCreate = false;
		CreateNameInput->SetKeyboardFocus();
	}
}

FReply UAoaSelectCharWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (IsModalOpen())
	{
		const FKey Key = InKeyEvent.GetKey();
		if (ModalMode == EModalMode::Create)
		{
			if (Key == EKeys::Enter && !bCreateBusy)
			{
				CreateNameCache = GetCreateName();
				CreateError.Empty();
				if (CreateConfirmCallback) { CreateConfirmCallback(CreateNameCache.TrimStartAndEnd(), SelectedClass); }
				return FReply::Handled();
			}
			if (Key == EKeys::Escape && !bCreateBusy)
			{
				const int32 Seat = CreateSeatIndex;
				if (CreateCancelCallback) { CreateCancelCallback(Seat); }
				return FReply::Handled();
			}
		}
		else if (Key == EKeys::Escape && ModalMode == EModalMode::DeleteConfirm)
		{
			if (DeleteCancelCallback) { DeleteCancelCallback(); }
			return FReply::Handled();
		}
		// Never let Enter/Escape leak through an open modal into the stage (e.g. accidental Connect).
		if (Key == EKeys::Enter || Key == EKeys::Escape) { return FReply::Handled(); }
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaSelectCharWidget::HandleCreateTextCommitted(const FText& Text, ETextCommit::Type CommitMethod)
{
	if (ModalMode != EModalMode::Create || bCreateBusy) { return; }
	if (CommitMethod == ETextCommit::OnEnter)
	{
		CreateNameCache = Text.ToString().TrimStartAndEnd();
		CreateError.Empty();
		if (CreateConfirmCallback) { CreateConfirmCallback(CreateNameCache, SelectedClass); }
	}
}
