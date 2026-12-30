#include "UI/AoaClientMenuWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Foundation/AoaGameMode.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "GameFramework/PlayerController.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Engine/Engine.h"
#include "AudioDevice.h"
#include "Engine/Texture2D.h"

namespace
{
	const FLinearColor KMnGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KMnText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KMnLabel(0.70f, 0.68f, 0.62f, 1.f);
	const FLinearColor KMnErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KMnOk(0.52f, 0.92f, 0.58f, 1.f);
}

void UAoaClientMenuWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildRoot();
}

void UAoaClientMenuWidget::BuildRoot()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("MnScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MnDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MnCanvas"));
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
	bBuilt = true;
}

void UAoaClientMenuWidget::SetContext(AAoaCharacter* InOwner, AAoaGameMode* InGameMode)
{
	OwnerCharacter = InOwner;
	OwnerGameMode = InGameMode;
	if (!bBuilt) { BuildRoot(); }
	Rebuild();
}

void UAoaClientMenuWidget::OpenMode(bool bInOptions)
{
	bOptionsMode = bInOptions;
	Feedback.Empty();
	bFeedbackError = false;
	if (!bBuilt) { BuildRoot(); }
	Rebuild();
}

void UAoaClientMenuWidget::Rebuild()
{
	if (!RootCanvas) { return; }
	RootCanvas->ClearChildren();
	FeedbackText = nullptr;
	SummaryString = FString::Printf(TEXT("mode=%s options=%d feedback=%s"), bOptionsMode ? TEXT("options") : TEXT("menu"), bOptionsMode ? 1 : 0, *Feedback);
	if (bOptionsMode) { BuildOptions(); } else { BuildMenu(); }
}

void UAoaClientMenuWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg;
	bFeedbackError = bError;
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(Feedback));
		FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KMnErr : KMnOk));
	}
}

void UAoaClientMenuWidget::BuildMenu()
{
	// Popup no canto inferior direito, como no cliente original (tecla U)
	const FVector2D P(916.f, 168.f); const FVector2D S(340.f, 470.f);
	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, P, S, TEXT("MENU (U)"), 66.f, 52.f, 22.f);
	struct FItem { const TCHAR* Label; TFunction<void()> Fn; bool bGold; };
	TArray<FItem> Items;
	Items.Add({ TEXT("Continuar"), [this]() { OnContinueClicked(); }, false });
	Items.Add({ TEXT("Personagem  (C)"), [this]() { OnCharacterClicked(); }, false });
	Items.Add({ TEXT("Inventario  (V)"), [this]() { OnInventoryClicked(); }, false });
	Items.Add({ TEXT("Amigos  (F)"), [this]() { OnFriendsClicked(); }, false });
	Items.Add({ TEXT("Eventos  (H)"), [this]() { OnEventsClicked(); }, false });
	Items.Add({ TEXT("Opcoes  (Esc)"), [this]() { OnOptionsClicked(); }, true });
	Items.Add({ TEXT("Voltar ao Lobby"), [this]() { OnLogoutClicked(); }, false });
	Items.Add({ TEXT("Sair do Jogo"), [this]() { OnQuitClicked(); }, false });
	for (int32 i = 0; i < Items.Num(); ++i)
	{
		const FVector2D BP(P.X + 24.f, P.Y + 78.f + i * 43.f);
		AoaClientUi::AddButton(WidgetTree, RootCanvas, Items[i].Label, BP, FVector2D(S.X - 48.f, 36.f), Items[i].Fn, TEXT("aba"), 12, Items[i].bGold ? KMnGold : KMnText);
	}
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Age of Aether  ·  Cliente Original OGOCX"), FVector2D(P.X + 16.f, P.Y + S.Y - 28.f), FVector2D(S.X - 32.f, 18.f), KMnLabel, 9, false, ETextJustify::Center);
	if (!Feedback.IsEmpty())
	{
		FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, Feedback, FVector2D(360.f, 640.f), FVector2D(560.f, 30.f), bFeedbackError ? KMnErr : KMnOk, 12, false, ETextJustify::Center, true);
	}
}

void UAoaClientMenuWidget::BuildOptions()
{
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight), FLinearColor(0.f, 0.f, 0.f, 0.50f));
	const FVector2D P(340.f, 108.f); const FVector2D S(600.f, 504.f);
	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, P, S, TEXT("OPCOES (ESC)"), 66.f, 52.f, 22.f);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Salvar Personagem  (F5)"), FVector2D(P.X + 40.f, P.Y + 82.f), FVector2D(250.f, 38.f), [this]() { OnSaveClicked(); }, TEXT("aba"), 12, KMnGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Restaurar Camera  (F9)"), FVector2D(P.X + 310.f, P.Y + 82.f), FVector2D(250.f, 38.f), [this]() { OnCameraClicked(); }, TEXT("aba"), 12);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Voltar ao Lobby"), FVector2D(P.X + 40.f, P.Y + 132.f), FVector2D(250.f, 38.f), [this]() { OnLogoutClicked(); }, TEXT("aba"), 12);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Sair do Jogo"), FVector2D(P.X + 310.f, P.Y + 132.f), FVector2D(250.f, 38.f), [this]() { OnQuitClicked(); }, TEXT("aba"), 12, KMnErr);

	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(P.X + 40.f, P.Y + 188.f), FVector2D(S.X - 80.f, 1.f), FLinearColor(0.55f, 0.44f, 0.22f, 0.9f));
	// Controles de audio (estilo newui_option_volume01/02 do cliente original)
	if (UTexture2D* VolTex = AoaClientUi::LoadLegacy(TEXT("newui_option_volume02"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, VolTex, FVector2D(P.X + 40.f, P.Y + 196.f), FVector2D(24.f, 24.f)); }
	AoaClientUi::AddText(WidgetTree, RootCanvas, FString::Printf(TEXT("Volume Geral  %d%%"), FMath::RoundToInt(MasterVolume * 100.f)), FVector2D(P.X + 72.f, P.Y + 198.f), FVector2D(150.f, 22.f), KMnGold, 12, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("-"), FVector2D(P.X + 232.f, P.Y + 194.f), FVector2D(34.f, 30.f), [this]() { OnVolumeDown(); }, TEXT("aba"), 12);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("+"), FVector2D(P.X + 272.f, P.Y + 194.f), FVector2D(34.f, 30.f), [this]() { OnVolumeUp(); }, TEXT("aba"), 12);
	// Barra visual do volume
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(P.X + 318.f, P.Y + 203.f), FVector2D(180.f, 12.f), FLinearColor(0.10f, 0.09f, 0.08f, 0.95f));
	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(P.X + 318.f, P.Y + 203.f), FVector2D(180.f * MasterVolume, 12.f), FLinearColor(0.78f, 0.62f, 0.28f, 0.95f));

	AoaClientUi::AddRect(WidgetTree, RootCanvas, FVector2D(P.X + 40.f, P.Y + 236.f), FVector2D(S.X - 80.f, 1.f), FLinearColor(0.55f, 0.44f, 0.22f, 0.9f));
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Controles do cliente original"), FVector2D(P.X + 40.f, P.Y + 246.f), FVector2D(S.X - 80.f, 22.f), KMnGold, 13, true);
	const TCHAR* Lines[] = {
		TEXT("C  Personagem      V  Inventario      F  Amigos      P  Grupo      G  Guilda"),
		TEXT("S  Skills      Y  Missoes/Eventos      X  MU Item Shop      T  Troca      L  Loja NPC"),
		TEXT("H / J  Agenda de eventos      U  Menu do Sistema      Esc  Opcoes      K  Chat"),
		TEXT("Q  Ataque basico      Botao direito  Skill      E  Coletar loot      Clique  Mover/Interagir"),
		TEXT("F5 / F6  Salvar / Carregar rapido      F9  Camera padrao      F10  Camera livre"),
	};
	for (int32 i = 0; i < UE_ARRAY_COUNT(Lines); ++i)
	{
		AoaClientUi::AddText(WidgetTree, RootCanvas, Lines[i], FVector2D(P.X + 44.f, P.Y + 274.f + i * 25.f), FVector2D(S.X - 88.f, 22.f), KMnText, 10);
	}
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Video: tela cheia e resolucao sao controladas pelas configuracoes do Unreal."), FVector2D(P.X + 40.f, P.Y + 404.f), FVector2D(S.X - 80.f, 20.f), KMnLabel, 9, false, ETextJustify::Center);

	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, Feedback, FVector2D(P.X + 40.f, P.Y + 428.f), FVector2D(S.X - 80.f, 24.f), bFeedbackError ? KMnErr : KMnOk, 12, false, ETextJustify::Center, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Voltar ao Jogo"), FVector2D(P.X + 220.f, P.Y + 460.f), FVector2D(160.f, 36.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 13, KMnGold);
}

void UAoaClientMenuWidget::ApplyMasterVolume()
{
	MasterVolume = FMath::Clamp(MasterVolume, 0.f, 1.f);
	if (GEngine)
	{
		if (FAudioDevice* Device = GEngine->GetMainAudioDeviceRaw())
		{
			Device->SetTransientPrimaryVolume(MasterVolume);
		}
	}
}

void UAoaClientMenuWidget::OnVolumeDown() { DevAdjustVolume(-10); }
void UAoaClientMenuWidget::OnVolumeUp() { DevAdjustVolume(10); }

void UAoaClientMenuWidget::DevAdjustVolume(int32 DeltaPercent)
{
	MasterVolume = FMath::Clamp(MasterVolume + DeltaPercent / 100.f, 0.f, 1.f);
	ApplyMasterVolume();
	Feedback = FString::Printf(TEXT("Volume geral: %d%%"), FMath::RoundToInt(MasterVolume * 100.f));
	bFeedbackError = false;
	Rebuild();
}

FReply UAoaClientMenuWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::U)
	{
		OnCloseRequested.Broadcast();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClientMenuWidget::OnContinueClicked() { OnCloseRequested.Broadcast(); }
void UAoaClientMenuWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }

void UAoaClientMenuWidget::OnCharacterClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	OnCloseRequested.Broadcast();
	if (Char) { Char->ToggleCharacterPanel(); }
}
void UAoaClientMenuWidget::OnInventoryClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	OnCloseRequested.Broadcast();
	if (Char) { Char->ToggleInventory(); }
}
void UAoaClientMenuWidget::OnFriendsClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	OnCloseRequested.Broadcast();
	if (Char) { Char->ToggleClientFriendsPanel(); }
}
void UAoaClientMenuWidget::OnEventsClicked()
{
	AAoaCharacter* Char = OwnerCharacter;
	OnCloseRequested.Broadcast();
	if (Char) { Char->ToggleEventPanel(); }
}
void UAoaClientMenuWidget::OnOptionsClicked()
{
	OpenMode(true);
}
void UAoaClientMenuWidget::OnSaveClicked()
{
	if (OwnerCharacter)
	{
		const FAoaSaveResult R = OwnerCharacter->QuickSaveGame();
		SetFeedback(R.bSuccess ? FString::Printf(TEXT("Personagem salvo: %s"), *R.Detail) : FString::Printf(TEXT("Falha ao salvar: %s"), *R.Detail), !R.bSuccess);
	}
}
void UAoaClientMenuWidget::OnCameraClicked()
{
	if (OwnerCharacter) { OwnerCharacter->ReturnToFollowCamera(); }
	SetFeedback(TEXT("Camera padrao restaurada (F9)."), false);
}
void UAoaClientMenuWidget::OnLogoutClicked()
{
	AAoaGameMode* GM = OwnerGameMode;
	OnCloseRequested.Broadcast();
	if (GM) { GM->LogoutToLobby(); }
}
void UAoaClientMenuWidget::OnQuitClicked()
{
	OnCloseRequested.Broadcast();
	APlayerController* PC = GetOwningPlayer();
	UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
}
