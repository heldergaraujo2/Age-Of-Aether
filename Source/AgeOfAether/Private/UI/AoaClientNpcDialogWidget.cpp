#include "UI/AoaClientNpcDialogWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Input/Events.h"
#include "Input/Reply.h"

namespace
{
	const FLinearColor KNpcGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KNpcText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KNpcLabel(0.70f, 0.68f, 0.62f, 1.f);
	const TCHAR* KTalkLines[] = {
		TEXT("Bem-vindo a Age of Aether, viajante. O que deseja?"),
		TEXT("Tenho equipamentos e suprimentos para a sua jornada."),
		TEXT("Dizem que Icarus II surgiu nos ceus de Lorencia. O Guia do Zenite sabe como chegar la."),
		TEXT("Cuide bem do seu equipamento antes de enfrentar os monstros das ruinas.")
	};
}

void UAoaClientNpcDialogWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClientNpcDialogWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("NpcScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("NpcDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("NpcCanvas"));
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

	// Moldura classica de dialogo do cliente (login_back com cabecalho e dragões)
	AoaClientUi::AddImage(WidgetTree, RootCanvas, AoaClientUi::LoadLegacy(TEXT("login_back")), FVector2D(395.f, 150.f), FVector2D(490.f, 365.f));
	AoaClientUi::AddImage(WidgetTree, RootCanvas, AoaClientUi::LoadCI(TEXT("pessoa")), FVector2D(430.f, 232.f), FVector2D(84.f, 102.f), KNpcGold);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("MU ONLINE  ·  NPC"), FVector2D(475.f, 192.f), FVector2D(360.f, 20.f), KNpcLabel, 10, false, ETextJustify::Center);
	TitleText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Comerciante"), FVector2D(520.f, 232.f), FVector2D(320.f, 28.f), KNpcGold, 16, true);
	BodyText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(520.f, 264.f), FVector2D(326.f, 92.f), KNpcText, 12, false, ETextJustify::Left, true);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Loja e Reparo"), FVector2D(520.f, 372.f), FVector2D(150.f, 38.f), [this]() { OnShopClicked(); }, TEXT("aba"), 12, KNpcGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Conversar"), FVector2D(680.f, 372.f), FVector2D(100.f, 38.f), [this]() { OnTalkClicked(); }, TEXT("aba"), 12);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Sair"), FVector2D(790.f, 372.f), FVector2D(80.f, 38.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 12);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Clique em Loja e Reparo para abrir a janela do NPC."), FVector2D(440.f, 438.f), FVector2D(410.f, 30.f), KNpcLabel, 10, false, ETextJustify::Center, true);
	bBuilt = true;
}

void UAoaClientNpcDialogWidget::SetContext(AAoaCharacter* InOwner, AAoaMerchantActor* InMerchant)
{
	OwnerCharacter = InOwner;
	OwnerMerchant = InMerchant;
	TalkIndex = 0;
	if (!bBuilt) { BuildTree(); }
	RefreshFromModel();
}

void UAoaClientNpcDialogWidget::RefreshFromModel()
{
	const FString NpcName = OwnerMerchant ? OwnerMerchant->GetMerchantDisplayName() : FString(TEXT("NPC"));
	if (TitleText) { TitleText->SetText(FText::FromString(NpcName)); }
	if (BodyText)
	{
		const TCHAR* Line = KTalkLines[TalkIndex % UE_ARRAY_COUNT(KTalkLines)];
		BodyText->SetText(FText::FromString(FString::Printf(TEXT("\"%s\"\n\n%s"), Line, *NpcName)));
	}
	const bool bHasShop = OwnerMerchant && OwnerMerchant->GetMerchant() != nullptr;
	SummaryString = FString::Printf(TEXT("npc=%s shop=%d talk=%d"), *NpcName, bHasShop ? 1 : 0, TalkIndex);
}

FReply UAoaClientNpcDialogWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	if (InKeyEvent.GetKey() == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClientNpcDialogWidget::OnShopClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	AAoaMerchantActor* Merchant = OwnerMerchant;
	OnCloseRequested.Broadcast();
	if (Char && Merchant) { Char->OpenMerchantWindow(Merchant); }
}

void UAoaClientNpcDialogWidget::OnTalkClicked()
{
	TalkIndex = (TalkIndex + 1) % UE_ARRAY_COUNT(KTalkLines);
	if (BodyText)
	{
		const FString NpcName = OwnerMerchant ? OwnerMerchant->GetMerchantDisplayName() : FString(TEXT("NPC"));
		BodyText->SetText(FText::FromString(FString::Printf(TEXT("\"%s\"\n\n%s"), KTalkLines[TalkIndex], *NpcName)));
	}
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(TEXT("O NPC responde com uma nova fala."))); }
	RefreshFromModel();
}

void UAoaClientNpcDialogWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
