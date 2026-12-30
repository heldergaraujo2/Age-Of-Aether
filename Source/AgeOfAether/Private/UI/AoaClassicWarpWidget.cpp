#include "UI/AoaClassicWarpWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Network/AoaGameServerSubsystem.h"
#include "World/AoaOriginalWarpSubsystem.h"
#include "Items/AoaWalletComponent.h"
#include "Progression/AoaProgressionComponent.h"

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
	const FLinearColor KWpGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KWpText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KWpLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KWpErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KWpOk(0.56f, 0.92f, 0.60f, 1.f);
	const float KWpX = 320.f, KWpY = 80.f, KWpW = 640.f, KWpH = 560.f;
}

void UAoaClassicWarpWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicWarpWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("WpScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("WpDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WpCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KWpX, KWpY), FVector2D(KWpW, KWpH), TEXT("Warp / Viagem  (B)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KWpX + KWpW - 40.f, KWpY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KWpGold);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("WpDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(KWpX + 24.f, KWpY + 296.f), FVector2D(44.f, 30.f), [this]() { OnPrevClicked(); }, TEXT("aba"), 11);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(KWpX + 280.f, KWpY + 296.f), FVector2D(44.f, 30.f), [this]() { OnNextClicked(); }, TEXT("aba"), 11);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(KWpX + 72.f, KWpY + 302.f), FVector2D(204.f, 18.f), KWpGold, 10, true, ETextJustify::Center);

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Viajar  (Warp)"), FVector2D(KWpX + 220.f, KWpY + 450.f), FVector2D(200.f, 40.f), [this]() { OnWarpClicked(); }, TEXT("aba"), 12, KWpGold);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KWpX + 24.f, KWpY + 498.f), FVector2D(KWpW - 48.f, 32.f), KWpOk, 9, false, ETextJustify::Center, true);
	bBuilt = true;
}

void UAoaClassicWarpWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	UWorld* W = GetWorld();
	WarpSys = W ? W->GetSubsystem<UAoaOriginalWarpSubsystem>() : nullptr;
	if (!bBuilt) { BuildTree(); }
	const TArray<FAoaWarpEntryInfo> Avail = WarpSys ? WarpSys->GetAvailableWarps() : TArray<FAoaWarpEntryInfo>();
	if (SelectedMoveId <= 0 || !Avail.ContainsByPredicate([this](const FAoaWarpEntryInfo& E) { return E.MoveId == SelectedMoveId; }))
	{
		SelectedMoveId = Avail.Num() > 0 ? Avail[0].MoveId : 0;
	}
	Page = 0;
	Feedback.Empty(); bFeedbackError = false;
	RefreshFromModel();
}

void UAoaClassicWarpWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(180))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KWpErr : KWpOk)); }
}

void UAoaClassicWarpWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	Listed.Reset();
	if (!WarpSys)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Sistema de warp indisponivel."), FVector2D(KWpX + 40.f, KWpY + 120.f), FVector2D(KWpW - 80.f, 24.f), KWpLabel, 11, false, ETextJustify::Center);
		SummaryString = TEXT("warpsys=null");
		return;
	}
	const TArray<FAoaWarpEntryInfo> All = WarpSys->GetWarpEntries();
	const TArray<FAoaWarpEntryInfo> Avail = WarpSys->GetAvailableWarps();
	const int32 Pages = FMath::Max(1, (Avail.Num() + PerPage - 1) / PerPage);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, Pages))); }
	const int32 Start = Page * PerPage;
	for (int32 i = 0; i < PerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (!Avail.IsValidIndex(Idx)) { break; }
		const FAoaWarpEntryInfo& E = Avail[Idx];
		Listed.Add(E);
		const bool bSel = E.MoveId == SelectedMoveId;
		const FString Row = FString::Printf(TEXT("%s  ->  %s  (Nv %d+  |  %d Zen)"), *E.Name, *E.TargetMapName, E.MinLevel, E.RequireMoney);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row, FVector2D(KWpX + 24.f, KWpY + 84.f + i * 34.f), FVector2D(304.f, 32.f), [this, Id = E.MoveId]() { SelectedMoveId = Id; Feedback.Empty(); RebuildDynamic(); }, bSel ? TEXT("row_active") : TEXT("row"), 9, bSel ? KWpGold : KWpText);
	}
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%d warps disponiveis de %d originais (moves.json).\nApenas mapas ja existentes no Unreal: Lorencia, Dungeon, Devias, Noria, Tarkan.\nOs demais destinos originais nao foram adicionados para preservar os mapas atuais."), Avail.Num(), All.Num()), FVector2D(KWpX + 24.f, KWpY + 338.f), FVector2D(304.f, 90.f), KWpLabel, 8, false, ETextJustify::Left, true);

	// Painel de detalhes
	const float PX = KWpX + 344.f, PY = KWpY + 84.f, PW = 272.f;
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX, PY), FVector2D(PW, 344.f), FLinearColor(0.045f, 0.045f, 0.06f, 0.92f));
	const FAoaWarpEntryInfo* Sel = Avail.FindByPredicate([this](const FAoaWarpEntryInfo& E) { return E.MoveId == SelectedMoveId; });
	const int32 Level = OwnerCharacter && OwnerCharacter->GetProgression() ? OwnerCharacter->GetProgression()->GetLevel() : 1;
	const int64 Zen = OwnerCharacter && OwnerCharacter->GetWallet() ? OwnerCharacter->GetWallet()->GetBalance() : 0;
	// UE-CP-109: mostra o bloqueio de warp por PK (Move.cpp:181) antes de o jogador tentar viajar
	bool bPkBlocked = false; int32 PkLevel = -1; FString PkWhy;
	if (OwnerCharacter)
	{
		if (UWorld* WW = GetWorld())
		{
			if (UAoaGameServerSubsystem* GS = WW->GetSubsystem<UAoaGameServerSubsystem>())
			{
				bPkBlocked = GS->IsWarpBlockedByPk(OwnerCharacter->GetPvpName(), PkWhy, &PkLevel);
			}
		}
	}
	if (Sel)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Sel->Name, FVector2D(PX + 12.f, PY + 8.f), FVector2D(PW - 24.f, 22.f), KWpGold, 12, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Destino: %s (mapa %d)"), *Sel->TargetMapName, Sel->TargetMap), FVector2D(PX + 12.f, PY + 42.f), FVector2D(PW - 24.f, 20.f), KWpText, 10);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Coordenada MU: (%d, %d)  |  Gate %d"), Sel->TargetX, Sel->TargetY, Sel->GateId), FVector2D(PX + 12.f, PY + 66.f), FVector2D(PW - 24.f, 20.f), KWpLabel, 9);
		const bool bLvlOk = Level >= Sel->MinLevel && (Sel->MaxLevel <= 0 || Level <= Sel->MaxLevel);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Nivel: %d (requer %d+)"), Level, Sel->MinLevel), FVector2D(PX + 12.f, PY + 102.f), FVector2D(PW - 24.f, 20.f), bLvlOk ? KWpOk : KWpErr, 10);
		const bool bZenOk = Zen >= Sel->RequireMoney;
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Custo: %d Zen (tem %lld)"), Sel->RequireMoney, Zen), FVector2D(PX + 12.f, PY + 128.f), FVector2D(PW - 24.f, 20.f), bZenOk ? KWpOk : KWpErr, 10);
		FString StatusText; FLinearColor StatusCol = KWpOk;
		if (!bLvlOk) { StatusText = TEXT("Nivel insuficiente para este destino."); StatusCol = KWpErr; }
		else if (!bZenOk) { StatusText = TEXT("Zen insuficiente para esta viagem."); StatusCol = KWpErr; }
		else if (bPkBlocked) { StatusText = FString::Printf(TEXT("Bloqueado por PK (PKLevel %d): reduza o PK para viajar."), PkLevel); StatusCol = KWpErr; }
		else { StatusText = TEXT("Pronto para viajar!"); }
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, StatusText, FVector2D(PX + 12.f, PY + 172.f), FVector2D(PW - 24.f, 44.f), StatusCol, 10, false, ETextJustify::Left, true);
	}
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(180))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KWpErr : KWpOk)); }
	SummaryString = FString::Printf(TEXT("all=%d available=%d page=%d/%d listed=%d selected=%d level=%d wallet=%lld pkBlocked=%d pkLevel=%d feedback=%s"), All.Num(), Avail.Num(), Page + 1, Pages, Listed.Num(), SelectedMoveId, Level, Zen, bPkBlocked ? 1 : 0, PkLevel, *Feedback.Left(100));
}

void UAoaClassicWarpWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClassicWarpWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.5f) {
		TickAccum = 0.f;
		if (AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter)) { RefreshFromModel(); }
	}
}

FReply UAoaClassicWarpWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::B || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClassicWarpWidget::DevNextPage() { ++Page; RebuildDynamic(); }
void UAoaClassicWarpWidget::DevPrevPage() { Page = FMath::Max(0, Page - 1); RebuildDynamic(); }

bool UAoaClassicWarpWidget::DevSelectMove(int32 MoveId)
{
	if (!WarpSys) { return false; }
	const TArray<FAoaWarpEntryInfo> Avail = WarpSys->GetAvailableWarps();
	for (int32 i = 0; i < Avail.Num(); ++i)
	{
		if (Avail[i].MoveId == MoveId)
		{
			SelectedMoveId = MoveId;
			Page = i / PerPage;
			Feedback.Empty();
			RebuildDynamic();
			return true;
		}
	}
	return false;
}

FString UAoaClassicWarpWidget::DevWarpSelected()
{
	if (!WarpSys || !OwnerCharacter) { return TEXT("warp=unavailable"); }
	const FString R = WarpSys->TryWarp(SelectedMoveId, OwnerCharacter);
	const bool bOk = R.Contains(TEXT("warp=ok"));
	SetFeedback(R, !bOk);
	RefreshFromModel();
	return R;
}

void UAoaClassicWarpWidget::OnWarpClicked() { DevWarpSelected(); }
void UAoaClassicWarpWidget::OnPrevClicked() { DevPrevPage(); }
void UAoaClassicWarpWidget::OnNextClicked() { DevNextPage(); }
void UAoaClassicWarpWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
