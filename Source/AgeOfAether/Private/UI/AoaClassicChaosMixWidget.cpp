#include "UI/AoaClassicChaosMixWidget.h"
#include "AoaPanelRevision.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "World/AoaChaosMixSubsystem.h"
#include "World/AoaItemEnhanceSubsystem.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/Image.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const FLinearColor KCmGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KCmText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KCmLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KCmErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KCmOk(0.56f, 0.92f, 0.60f, 1.f);
	// UE-CP-108: janela ampliada para 3 colunas (receitas | Chaos Box 8x8 | detalhes)
	const float KCmX = 230.f, KCmY = 64.f, KCmW = 840.f, KCmH = 600.f;
}

void UAoaClassicChaosMixWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicChaosMixWidget::NativeDestruct()
{
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	Super::NativeDestruct();
}

void UAoaClassicChaosMixWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("CmScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("CmDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CmCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(KCmX, KCmY), FVector2D(KCmW, KCmH), TEXT("Chaos Machine  (M)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(KCmX + KCmW - 40.f, KCmY + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KCmGold);

	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("CmDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(KCmX + 24.f, KCmY + 286.f), FVector2D(42.f, 28.f), [this]() { OnPrevClicked(); }, TEXT("aba"), 11);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(KCmX + 238.f, KCmY + 286.f), FVector2D(42.f, 28.f), [this]() { OnNextClicked(); }, TEXT("aba"), 11);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(KCmX + 70.f, KCmY + 292.f), FVector2D(164.f, 18.f), KCmGold, 10, true, ETextJustify::Center);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("MIX / APRIMORAR"), FVector2D(KCmX + KCmW - 180.f, KCmY + 24.f), FVector2D(126.f, 30.f), [this]() { OnEnhanceToggleClicked(); }, TEXT("aba"), 9, KCmGold);

	// Zen + MIX (rodape)
	if (UTexture2D* Money = AoaClientUi::LoadLegacy(TEXT("newui_item_money"))) { AoaClientUi::AddImage(WidgetTree, RootCanvas, Money, FVector2D(KCmX + 24.f, KCmY + 454.f), FVector2D(160.f, 30.f)); }
	ZenText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("0"), FVector2D(KCmX + 30.f, KCmY + 460.f), FVector2D(146.f, 18.f), KCmGold, 10, true, ETextJustify::Right);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("MIX  (Combinar)"), FVector2D(KCmX + 200.f, KCmY + 448.f), FVector2D(180.f, 40.f), [this]() { OnMixClicked(); }, TEXT("aba"), 11, KCmGold);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KCmX + 24.f, KCmY + 506.f), FVector2D(KCmW - 48.f, 38.f), KCmOk, 9, false, ETextJustify::Center, true);
	bBuilt = true;
}

void UAoaClassicChaosMixWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	UWorld* W = GetWorld();
	MixSys = W ? W->GetSubsystem<UAoaChaosMixSubsystem>() : nullptr;
	if (MixSys) { MixSys->ReloadConfig(); }
	if (!bBuilt) { BuildTree(); }
	const TArray<FString> Ids = MixSys ? MixSys->GetRecipeIds() : TArray<FString>();
	if (SelectedRecipeId.IsEmpty() || !Ids.Contains(SelectedRecipeId))
	{
		SelectedRecipeId = Ids.Num() > 0 ? Ids[0] : FString();
	}
	Page = 0;
	Feedback.Empty();
	bFeedbackError = false;
	LoadBoxConfig();
	BoxPieces.Reset();
	RefreshFromModel();
}

void UAoaClassicChaosMixWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(180))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCmErr : KCmOk)); }
}

int32 UAoaClassicChaosMixWidget::CountIngredient(int32 MuItemId) const
{
	if (!OwnerCharacter || !OwnerCharacter->GetInventory()) { return 0; }
	const FName DefId = FAoaItemRegistry::OriginalDefinitionId(MuItemId);
	int32 N = 0;
	const FAoaInventorySnapshot Snap = OwnerCharacter->GetInventory()->QuerySnapshot();
	for (const FAoaItemInstance& It : Snap.Items) { if (It.DefinitionId == DefId) { N += FMath::Max(0, It.Quantity); } }
	return N;
}

void UAoaClassicChaosMixWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	if (bEnhanceMode) { RebuildEnhanceDynamic(); return; }
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	DynamicCanvas->ClearChildren();
	ListedRecipes.Reset();
	if (!MixSys)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Sistema Chaos Mix indisponivel."), FVector2D(KCmX + 40.f, KCmY + 120.f), FVector2D(KCmW - 80.f, 24.f), KCmLabel, 11, false, ETextJustify::Center);
		SummaryString = TEXT("chaos=null");
		return;
	}
	const TArray<FString> Ids = MixSys->GetRecipeIds();
	const int32 Pages = FMath::Max(1, (Ids.Num() + PerPage - 1) / PerPage);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), Page + 1, Pages))); }
	const int32 Start = Page * PerPage;

	// Coluna esquerda: receitas
	for (int32 i = 0; i < PerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (!Ids.IsValidIndex(Idx)) { break; }
		FAoaChaosRecipe Rec;
		if (!MixSys->FindRecipe(Ids[Idx], Rec)) { continue; }
		ListedRecipes.Add(Rec.Id);
		const bool bSel = Rec.Id.Equals(SelectedRecipeId, ESearchCase::IgnoreCase);
		const FString Row = FString::Printf(TEXT("%s   [%.0f%%]"), *Rec.Name, MixSys->GetRecipeRate(Rec.Id));
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row.Left(36), FVector2D(KCmX + 24.f, KCmY + 80.f + i * 33.f), FVector2D(256.f, 31.f), [this, Id = Rec.Id]() { SelectedRecipeId = Id; BoxPieces.Reset(); Feedback.Empty(); bFeedbackError = false; RebuildDynamic(); }, bSel ? TEXT("row_active") : TEXT("row"), 8, bSel ? KCmGold : KCmText);
	}
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("1) Escolha a receita.\n2) Clique em Carregar receita para colocar os itens fisicos na Chaos Box 8x8 (ou clique numa peca da grade para remover).\n3) Clique MIX. Itens e Zen sao consumidos mesmo em falha (runtime.json -> chaos_mix)."), FVector2D(KCmX + 24.f, KCmY + 324.f), FVector2D(256.f, 112.f), KCmLabel, 8, false, ETextJustify::Left, true);

	// Coluna central: Chaos Box fisica 8x8
	const float GX = KCmX + 300.f, GY = KCmY + 96.f, Cell = 21.f;
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("CHAOS BOX %dx%d"), BoxSize, BoxSize), FVector2D(GX, KCmY + 74.f), FVector2D(BoxSize * Cell, 18.f), KCmGold, 10, true, ETextJustify::Center);
	DrawBoxGrid(GX, GY, Cell);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Carregar receita"), FVector2D(GX, KCmY + 278.f), FVector2D(86.f, 28.f), [this]() { OnBoxLoadClicked(); }, TEXT("aba"), 8, KCmGold);
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT("Limpar"), FVector2D(GX + 90.f, KCmY + 278.f), FVector2D(80.f, 28.f), [this]() { OnBoxClearClicked(); }, TEXT("aba"), 8, KCmText);
	int32 CellsUsed = 0;
	for (const FChaosBoxPiece& P : BoxPieces) { CellsUsed += P.W * P.H; }
	FString BoxStatus;
	if (BoxPieces.Num() == 0) { BoxStatus = TEXT("Caixa vazia"); }
	else
	{
		FAoaChaosRecipe SelRec;
		FString Why;
		if (MixSys->FindRecipe(SelectedRecipeId, SelRec) && ValidateBoxForRecipe(SelRec, &Why)) { BoxStatus = TEXT("Box pronta para MIX"); }
		else { BoxStatus = FString::Printf(TEXT("Box pendente: %s"), *Why.Left(60)); }
	}
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Pecas: %d | Celulas: %d/%d\n%s"), BoxPieces.Num(), CellsUsed, BoxSize * BoxSize, *BoxStatus), FVector2D(GX, KCmY + 310.f), FVector2D(BoxSize * Cell, 64.f), BoxPieces.Num() > 0 ? KCmText : KCmLabel, 8, false, ETextJustify::Left, true);

	// Coluna direita: detalhes da receita
	const float PX = KCmX + 492.f, PY = KCmY + 80.f, PW = 328.f;
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX, PY), FVector2D(PW, 348.f), FLinearColor(0.045f, 0.045f, 0.06f, 0.92f));
	FAoaChaosRecipe Sel;
	if (MixSys->FindRecipe(SelectedRecipeId, Sel))
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Sel.Name, FVector2D(PX + 12.f, PY + 8.f), FVector2D(PW - 24.f, 22.f), KCmGold, 12, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("Taxa de sucesso: %.1f%%   |   Zen: %d"), MixSys->GetRecipeRate(Sel.Id), Sel.Zen), FVector2D(PX + 12.f, PY + 30.f), FVector2D(PW - 24.f, 18.f), KCmText, 9);
		int64 WeightSum = 0;
		for (const auto& Reward : Sel.Rewards) { WeightSum += FMath::Max(0, Reward.Weight); }
		TArray<FString> Results;
		for (const auto& Reward : Sel.Rewards)
		{
			const FString Title = Reward.Label.IsEmpty() ? FString::Printf(TEXT("mu.%d"), Reward.ItemId) : Reward.Label;
			const FString Plus = Reward.Level > 0 ? FString::Printf(TEXT(" +%d"), Reward.Level) : FString();
			const double Percent = WeightSum > 0 ? 100.0 * Reward.Weight / WeightSum : 0.0;
			Results.Add(FString::Printf(TEXT("%s%s x%d (%.2f%%)"), *Title, *Plus, Reward.Quantity, Percent));
		}
		const FString RewardLine = Results.Num() == 1 ? Results[0] :
			FString::Printf(TEXT("%d resultados possiveis - passe o mouse"), Results.Num());
		if (UTextBlock* RewardText = AoaClientUi::AddText(WidgetTree, DynamicCanvas, RewardLine,
			FVector2D(PX + 12.f, PY + 50.f), FVector2D(PW - 24.f, 18.f), KCmGold, 9, true))
		{
			RewardText->SetVisibility(ESlateVisibility::Visible);
			RewardText->SetToolTipText(FText::FromString(TEXT("Se a mistura der certo, recebe um destes resultados\\n") +
				FString::Join(Results, TEXT("\\n"))));
		}
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Ingredientes necessarios:"), FVector2D(PX + 12.f, PY + 76.f), FVector2D(PW - 24.f, 18.f), KCmGold, 9, true);
		for (int32 k = 0; k < Sel.Ingredients.Num() && k < 6; ++k)
		{
			const FAoaChaosIngredient& Ing = Sel.Ingredients[k];
			const int32 Have = CountIngredient(Ing.ItemId);
			const bool bOk = Have >= Ing.Quantity;
			const FVector2D IngPreviewPos(PX + 12.f, PY + 99.f + k * 26.f);
			if (const FAoaItemDefinition* IngDef = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(Ing.ItemId)))
			{
				const int32 IngPreview = ItemLayer.Add(WidgetTree, DynamicCanvas, IngPreviewPos, FVector2D(22.f, 22.f), *IngDef, FAoaItemEnhancement(), PreviewMaterials);
				UAoaClientButton* IngBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), IngPreviewPos, FVector2D(22.f, 22.f), []() {}, TEXT("row"), 1);
				if (IngBtn) { IngBtn->SetVisibility(ESlateVisibility::Visible); }
				ItemLayer.Attach(IngPreview, IngBtn);
			}
			const FString Line = FString::Printf(TEXT("%s (mu.%d) x%d - tem %d"), *Ing.Label, Ing.ItemId, Ing.Quantity, Have);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, Line, FVector2D(PX + 38.f, PY + 100.f + k * 26.f), FVector2D(PW - 48.f, 20.f), bOk ? KCmOk : KCmErr, 8);
		}
		FString Reason;
		const bool bCan = MixSys->CanMix(Sel.Id, OwnerCharacter ? OwnerCharacter->GetInventory() : nullptr, OwnerCharacter ? OwnerCharacter->GetWallet() : nullptr, Reason);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, bCan ? TEXT("Inventario pronto para combinar!") : *FString::Printf(TEXT("Pendente: %s"), *Reason.Left(90)), FVector2D(PX + 12.f, PY + 280.f), FVector2D(PW - 24.f, 54.f), bCan ? KCmOk : KCmErr, 9, false, ETextJustify::Left, true);
	}
	UpdateBoxSummary();
	if (ZenText) { ZenText->SetText(FText::AsNumber(OwnerCharacter && OwnerCharacter->GetWallet() ? OwnerCharacter->GetWallet()->GetBalance() : int64(0))); }
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(180))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCmErr : KCmOk)); }
	SummaryString = FString::Printf(TEXT("recipes=%d page=%d/%d listed=%d selected=%s rate=%.1f%% wallet=%lld feedback=%s boxPieces=%d boxValid=%d"),
		Ids.Num(), Page + 1, Pages, ListedRecipes.Num(), *SelectedRecipeId, MixSys->GetRecipeRate(SelectedRecipeId),
		OwnerCharacter && OwnerCharacter->GetWallet() ? OwnerCharacter->GetWallet()->GetBalance() : int64(0), *Feedback.Left(120), BoxPieces.Num(), DevBoxIsValid() ? 1 : 0);
}

void UAoaClassicChaosMixWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClassicChaosMixWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	ItemLayer.Tick();
	TickAccum += InDeltaTime;
	if (TickAccum >= 0.4f) {
		TickAccum = 0.f;
		if (!ItemLayer.IsHovering() && AoaPanelRevision::Changed(LastPanelRevision, OwnerCharacter)) { RefreshFromModel(); }
	}
}

FReply UAoaClassicChaosMixWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::M || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClassicChaosMixWidget::DevNextPage() { ++Page; RebuildDynamic(); }
void UAoaClassicChaosMixWidget::DevPrevPage() { Page = FMath::Max(0, Page - 1); RebuildDynamic(); }

bool UAoaClassicChaosMixWidget::DevSelectRecipe(const FString& RecipeId)
{
	if (!MixSys) { return false; }
	const TArray<FString> Ids = MixSys->GetRecipeIds();
	for (int32 i = 0; i < Ids.Num(); ++i)
	{
		if (Ids[i].Equals(RecipeId, ESearchCase::IgnoreCase))
		{
			if (SelectedRecipeId != Ids[i]) { BoxPieces.Reset(); }
			SelectedRecipeId = Ids[i];
			Page = i / PerPage;
			Feedback.Empty(); bFeedbackError = false;
			RebuildDynamic();
			return true;
		}
	}
	return false;
}

// UE-CP-108: Chaos Box fisica 8x8 ------------------------------------------------
void UAoaClassicChaosMixWidget::LoadBoxConfig()
{
	BoxSize = MaxBoxSize;
	const FString Path = FPaths::ProjectConfigDir() / TEXT("AoaGameData/runtime.json");
	FString Raw;
	if (FFileHelper::LoadFileToString(Raw, *Path))
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Raw);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			const TSharedPtr<FJsonObject>* Cm = nullptr;
			if (Root->TryGetObjectField(TEXT("chaos_mix"), Cm) && Cm && Cm->IsValid())
			{
				double Size = MaxBoxSize;
				if ((*Cm)->TryGetNumberField(TEXT("box_size"), Size))
				{
					BoxSize = FMath::Clamp(FMath::RoundToInt(Size), 4, MaxBoxSize);
				}
			}
		}
	}
}

bool UAoaClassicChaosMixWidget::CanPlacePiece(int32 X, int32 Y, int32 W, int32 H) const
{
	if (X < 0 || Y < 0 || W < 1 || H < 1) { return false; }
	if (X + W > BoxSize || Y + H > BoxSize) { return false; }
	for (const FChaosBoxPiece& P : BoxPieces)
	{
		const bool bOverlapX = (X < P.X + P.W) && (P.X < X + W);
		const bool bOverlapY = (Y < P.Y + P.H) && (P.Y < Y + H);
		if (bOverlapX && bOverlapY) { return false; }
	}
	return true;
}

int32 UAoaClassicChaosMixWidget::FindPieceAtCell(int32 X, int32 Y) const
{
	for (int32 i = 0; i < BoxPieces.Num(); ++i)
	{
		const FChaosBoxPiece& P = BoxPieces[i];
		if (X >= P.X && X < P.X + P.W && Y >= P.Y && Y < P.Y + P.H) { return i; }
	}
	return INDEX_NONE;
}

void UAoaClassicChaosMixWidget::UpdateBoxSummary()
{
	int32 Cells = 0;
	FString Layout;
	for (int32 i = 0; i < BoxPieces.Num(); ++i)
	{
		const FChaosBoxPiece& P = BoxPieces[i];
		Cells += P.W * P.H;
		if (!Layout.IsEmpty()) { Layout += TEXT("; "); }
		Layout += FString::Printf(TEXT("mu.%d x%d@%d,%d %dx%d"), P.MuItemId, P.Qty, P.X, P.Y, P.W, P.H);
	}
	FAoaChaosRecipe Rec;
	const bool bHasRec = MixSys && MixSys->FindRecipe(SelectedRecipeId, Rec);
	const bool bValid = bHasRec && BoxPieces.Num() > 0 && ValidateBoxForRecipe(Rec);
	BoxSummary = FString::Printf(TEXT("box=%dx%d pieces=%d cells=%d/%d recipe=%s valid=%d layout=[%s]"),
		BoxSize, BoxSize, BoxPieces.Num(), Cells, BoxSize * BoxSize, *SelectedRecipeId, bValid ? 1 : 0, *Layout);
}

bool UAoaClassicChaosMixWidget::ValidateBoxForRecipe(const FAoaChaosRecipe& Rec, FString* OutReason) const
{
	if (BoxPieces.Num() == 0)
	{
		if (OutReason) { *OutReason = TEXT("caixa vazia"); }
		return false;
	}
	// 1) integridade fisica: limites e nao sobreposicao
	for (int32 i = 0; i < BoxPieces.Num(); ++i)
	{
		const FChaosBoxPiece& A = BoxPieces[i];
		if (A.X < 0 || A.Y < 0 || A.W < 1 || A.H < 1 || A.X + A.W > BoxSize || A.Y + A.H > BoxSize)
		{
			if (OutReason) { *OutReason = FString::Printf(TEXT("peca %d fora da grade %dx%d"), i, BoxSize, BoxSize); }
			return false;
		}
		if (A.Qty < 1) { if (OutReason) { *OutReason = FString::Printf(TEXT("peca %d quantidade invalida"), i); } return false; }
		for (int32 j = i + 1; j < BoxPieces.Num(); ++j)
		{
			const FChaosBoxPiece& B = BoxPieces[j];
			if ((A.X < B.X + B.W) && (B.X < A.X + A.W) && (A.Y < B.Y + B.H) && (B.Y < A.Y + A.H))
			{
				if (OutReason) { *OutReason = FString::Printf(TEXT("sobreposicao entre pecas %d e %d"), i, j); }
				return false;
			}
		}
	}
	// 2) composicao: a soma das pecas por MuItemId deve ser exatamente a da receita
	TMap<int32, int32> BoxCounts;
	for (const FChaosBoxPiece& P : BoxPieces) { BoxCounts.FindOrAdd(P.MuItemId) += P.Qty; }
	TMap<int32, int32> RecCounts;
	for (const FAoaChaosIngredient& Ing : Rec.Ingredients) { RecCounts.FindOrAdd(Ing.ItemId) += Ing.Quantity; }
	for (const TPair<int32, int32>& Pair : RecCounts)
	{
		const int32* InBox = BoxCounts.Find(Pair.Key);
		const int32 Have = InBox ? *InBox : 0;
		if (Have != Pair.Value)
		{
			if (OutReason) { *OutReason = FString::Printf(TEXT("mu.%d precisa x%d na caixa (tem x%d)"), Pair.Key, Pair.Value, Have); }
			return false;
		}
	}
	for (const TPair<int32, int32>& Pair : BoxCounts)
	{
		if (!RecCounts.Contains(Pair.Key))
		{
			if (OutReason) { *OutReason = FString::Printf(TEXT("item extra na caixa: mu.%d x%d"), Pair.Key, Pair.Value); }
			return false;
		}
	}
	if (OutReason) { *OutReason = TEXT("ok"); }
	return true;
}

bool UAoaClassicChaosMixWidget::AutoFillBoxFromInventory(const FString& RecipeId, FString* OutErr)
{
	if (!MixSys || !OwnerCharacter || !OwnerCharacter->GetInventory())
	{
		if (OutErr) { *OutErr = TEXT("sistema ou inventario indisponivel"); }
		return false;
	}
	FAoaChaosRecipe Rec;
	if (!MixSys->FindRecipe(RecipeId, Rec))
	{
		if (OutErr) { *OutErr = FString::Printf(TEXT("receita '%s' nao encontrada"), *RecipeId); }
		return false;
	}
	TArray<FChaosBoxPiece> Old = MoveTemp(BoxPieces);
	BoxPieces.Reset();
	bool bComplete = true;
	FString Missing;
	for (const FAoaChaosIngredient& Ing : Rec.Ingredients)
	{
		const int32 InInv = CountIngredient(Ing.ItemId);
		const int32 Qty = FMath::Min(Ing.Quantity, InInv);
		if (Qty < Ing.Quantity)
		{
			bComplete = false;
			if (!Missing.IsEmpty()) { Missing += TEXT("; "); }
			Missing += FString::Printf(TEXT("mu.%d x%d (tem %d)"), Ing.ItemId, Ing.Quantity, InInv);
		}
		if (Qty <= 0) { continue; }
		const FName DefId = FAoaItemRegistry::OriginalDefinitionId(Ing.ItemId);
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
		FChaosBoxPiece Piece;
		Piece.InstanceId = FGuid::NewGuid();
		Piece.DefinitionId = DefId;
		Piece.MuItemId = Ing.ItemId;
		Piece.Qty = Qty;
		Piece.W = Def ? FMath::Clamp(Def->WidthCells, 1, BoxSize) : 1;
		Piece.H = Def ? FMath::Clamp(Def->HeightCells, 1, BoxSize) : 1;
		Piece.Label = Def ? Def->DisplayName.ToString() : Ing.Label;
		bool bPlaced = false;
		for (int32 Y = 0; Y <= BoxSize - Piece.H && !bPlaced; ++Y)
		{
			for (int32 X = 0; X <= BoxSize - Piece.W && !bPlaced; ++X)
			{
				if (CanPlacePiece(X, Y, Piece.W, Piece.H))
				{
					Piece.X = X; Piece.Y = Y;
					BoxPieces.Add(Piece);
					bPlaced = true;
				}
			}
		}
		if (!bPlaced)
		{
			bComplete = false;
			if (!Missing.IsEmpty()) { Missing += TEXT("; "); }
			Missing += FString::Printf(TEXT("sem espaco para %s (%dx%d)"), *Piece.Label, Piece.W, Piece.H);
		}
	}
	if (BoxPieces.Num() == 0) { BoxPieces = MoveTemp(Old); }
	if (!bComplete)
	{
		if (OutErr) { *OutErr = Missing; }
		return false;
	}
	if (OutErr) { *OutErr = TEXT("ok"); }
	return true;
}

void UAoaClassicChaosMixWidget::RemoveBoxPiece(int32 Index)
{
	if (BoxPieces.IsValidIndex(Index))
	{
		BoxPieces.RemoveAt(Index);
	}
}

void UAoaClassicChaosMixWidget::OnBoxCellClicked(int32 X, int32 Y)
{
	const int32 Index = FindPieceAtCell(X, Y);
	if (Index != INDEX_NONE)
	{
		const FChaosBoxPiece P = BoxPieces[Index];
		RemoveBoxPiece(Index);
		SetFeedback(FString::Printf(TEXT("Removido da Chaos Box: %s x%d @ (%d,%d)"), *P.Label, P.Qty, P.X, P.Y), false);
	}
	else
	{
		SetFeedback(FString::Printf(TEXT("Celula (%d,%d) vazia."), X, Y), false);
	}
	RebuildDynamic();
}

void UAoaClassicChaosMixWidget::DrawBoxGrid(float X, float Y, float CellPx)
{
	const float W = BoxSize * CellPx, H = BoxSize * CellPx;
	// fundo e borda externa
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X - 2.f, Y - 2.f), FVector2D(W + 4.f, H + 4.f), FLinearColor(0.62f, 0.48f, 0.22f, 1.f));
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X, Y), FVector2D(W, H), FLinearColor(0.025f, 0.025f, 0.035f, 0.96f));
	// linhas da grade
	for (int32 i = 1; i < BoxSize; ++i)
	{
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X + i * CellPx, Y), FVector2D(1.f, H), FLinearColor(0.36f, 0.31f, 0.22f, 0.55f));
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X, Y + i * CellPx), FVector2D(W, 1.f), FLinearColor(0.36f, 0.31f, 0.22f, 0.55f));
	}
	// botoes invisiveis por celula (hover realce, clique remove peca sob a celula)
	TMap<FIntPoint, UAoaClientButton*> CellButtons;
	for (int32 CY = 0; CY < BoxSize; ++CY)
	{
		for (int32 CX = 0; CX < BoxSize; ++CX)
		{
			UAoaClientButton* CellBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), FVector2D(X + CX * CellPx, Y + CY * CellPx), FVector2D(CellPx, CellPx),
				[this, CX, CY]() { OnBoxCellClicked(CX, CY); }, TEXT("row"), 1, KCmText);
			if (CellBtn) { CellBtn->SetVisibility(ESlateVisibility::Visible); CellButtons.Add(FIntPoint(CX, CY), CellBtn); }
		}
	}
	// pecas ocupando suas celulas: previa 3D real do item (HitTestInvisible: nao bloqueiam o clique)
	for (int32 i = 0; i < BoxPieces.Num(); ++i)
	{
		const FChaosBoxPiece& P = BoxPieces[i];
		const FVector2D PP(X + P.X * CellPx + 2.f, Y + P.Y * CellPx + 2.f);
		const FVector2D PS(P.W * CellPx - 4.f, P.H * CellPx - 4.f);
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(P.DefinitionId);
		const int32 PreviewIndex = Def ? ItemLayer.Add(WidgetTree, DynamicCanvas, PP, PS, *Def, FAoaItemEnhancement(), PreviewMaterials) : INDEX_NONE;
		if (PreviewIndex != INDEX_NONE)
		{
			if (UAoaClientButton** BtnPtr = CellButtons.Find(FIntPoint(P.X, P.Y))) { ItemLayer.Attach(PreviewIndex, *BtnPtr); }
			if (P.Qty > 1)
			{
				AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("x%d"), P.Qty), PP + FVector2D(PS.X - 20.f, 0.f), FVector2D(20.f, 12.f), FLinearColor::White, 7, true, ETextJustify::Right);
			}
		}
		else
		{
			FLinearColor Col = (P.MuItemId == 6159) ? FLinearColor(0.72f, 0.42f, 0.16f, 0.92f) : FLinearColor(0.22f, 0.42f, 0.68f, 0.92f);
			if (P.W >= 3 || P.H >= 3) { Col = FLinearColor(0.55f, 0.35f, 0.68f, 0.92f); }
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, PP, PS, Col);
			const FString Short = (P.Qty > 1) ? FString::Printf(TEXT("x%d"), P.Qty) : P.Label.Left(3);
			AoaClientUi::AddText(WidgetTree, DynamicCanvas, Short, PP + FVector2D(1.f, 1.f), PS - FVector2D(2.f, 2.f), FLinearColor::White, 7, true, ETextJustify::Center);
		}
	}
}

FString UAoaClassicChaosMixWidget::GetBoxGridText() const
{
	FString Out;
	for (int32 Y = 0; Y < BoxSize; ++Y)
	{
		if (Y > 0) { Out += TEXT("\n"); }
		for (int32 X = 0; X < BoxSize; ++X)
		{
			if (X > 0) { Out += TEXT(" "); }
			const int32 Idx = FindPieceAtCell(X, Y);
			if (Idx == INDEX_NONE) { Out += TEXT("."); }
			else { Out += FString::Chr(TCHAR('A' + (Idx % 26))); }
		}
	}
	return Out;
}

bool UAoaClassicChaosMixWidget::DevBoxLoadRecipe()
{
	BoxPieces.Reset();
	FString Err;
	const bool bOk = AutoFillBoxFromInventory(SelectedRecipeId, &Err);
	if (bOk) { SetFeedback(FString::Printf(TEXT("Receita carregada na Chaos Box (%d pecas)."), BoxPieces.Num()), false); }
	else { SetFeedback(FString::Printf(TEXT("Chaos Box incompleta: %s"), *Err.Left(150)), true); }
	RebuildDynamic();
	return bOk;
}

void UAoaClassicChaosMixWidget::DevBoxClear()
{
	BoxPieces.Reset();
	SetFeedback(TEXT("Chaos Box limpa."), false);
	RebuildDynamic();
}

bool UAoaClassicChaosMixWidget::DevBoxRemovePiece(int32 PieceIndex)
{
	if (!BoxPieces.IsValidIndex(PieceIndex)) { return false; }
	RemoveBoxPiece(PieceIndex);
	SetFeedback(FString::Printf(TEXT("Peca %d removida da Chaos Box."), PieceIndex), false);
	RebuildDynamic();
	return true;
}

FString UAoaClassicChaosMixWidget::DevBoxPlacePiece(int32 MuItemId, int32 Quantity, int32 PrefX, int32 PrefY)
{
	FString Res;
	if (!OwnerCharacter || !OwnerCharacter->GetInventory())
	{
		Res = TEXT("place=error detail=inventario_indisponivel");
		SetFeedback(Res, true); RebuildDynamic(); return Res;
	}
	if (Quantity < 1)
	{
		Res = TEXT("place=error detail=quantidade_invalida");
		SetFeedback(Res, true); RebuildDynamic(); return Res;
	}
	const FName DefId = FAoaItemRegistry::OriginalDefinitionId(MuItemId);
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
	if (!Def)
	{
		Res = FString::Printf(TEXT("place=error detail=item_nao_registrado mu.%d"), MuItemId);
		SetFeedback(Res, true); RebuildDynamic(); return Res;
	}
	const int32 W = FMath::Clamp(Def->WidthCells, 1, BoxSize);
	const int32 H = FMath::Clamp(Def->HeightCells, 1, BoxSize);
	if (Def->WidthCells > BoxSize || Def->HeightCells > BoxSize)
	{
		Res = FString::Printf(TEXT("place=error detail=maior_que_grade mu.%d %dx%d box=%dx%d"), MuItemId, Def->WidthCells, Def->HeightCells, BoxSize, BoxSize);
		SetFeedback(Res, true); RebuildDynamic(); return Res;
	}
	int32 InBox = 0;
	for (const FChaosBoxPiece& P : BoxPieces) { if (P.MuItemId == MuItemId) { InBox += P.Qty; } }
	const int32 InInv = CountIngredient(MuItemId);
	if (InBox + Quantity > InInv)
	{
		Res = FString::Printf(TEXT("place=error detail=sem_item_no_inventario mu.%d precisa=%d tem=%d na_caixa=%d"), MuItemId, InBox + Quantity, InInv, InBox);
		SetFeedback(Res, true); RebuildDynamic(); return Res;
	}
	int32 PX = PrefX, PY = PrefY;
	bool bFound = false;
	if (PX >= 0 && PY >= 0)
	{
		if (PX + W > BoxSize || PY + H > BoxSize)
		{
			Res = FString::Printf(TEXT("place=error detail=fora_da_grade pos=%d,%d size=%dx%d box=%dx%d"), PX, PY, W, H, BoxSize, BoxSize);
			SetFeedback(Res, true); RebuildDynamic(); return Res;
		}
		if (!CanPlacePiece(PX, PY, W, H))
		{
			Res = FString::Printf(TEXT("place=error detail=colisao pos=%d,%d size=%dx%d"), PX, PY, W, H);
			SetFeedback(Res, true); RebuildDynamic(); return Res;
		}
		bFound = true;
	}
	else
	{
		for (int32 Y = 0; Y <= BoxSize - H && !bFound; ++Y)
		{
			for (int32 X = 0; X <= BoxSize - W && !bFound; ++X)
			{
				if (CanPlacePiece(X, Y, W, H)) { PX = X; PY = Y; bFound = true; }
			}
		}
		if (!bFound)
		{
			Res = FString::Printf(TEXT("place=error detail=sem_espaco size=%dx%d box=%dx%d"), W, H, BoxSize, BoxSize);
			SetFeedback(Res, true); RebuildDynamic(); return Res;
		}
	}
	FChaosBoxPiece Piece;
	Piece.InstanceId = FGuid::NewGuid();
	Piece.DefinitionId = DefId;
	Piece.MuItemId = MuItemId;
	Piece.X = PX; Piece.Y = PY; Piece.W = W; Piece.H = H; Piece.Qty = Quantity;
	Piece.Label = Def->DisplayName.ToString();
	BoxPieces.Add(Piece);
	Res = FString::Printf(TEXT("place=ok item=mu.%d name=%s qty=%d pos=%d,%d size=%dx%d pieces=%d"), MuItemId, *Piece.Label, Quantity, PX, PY, W, H, BoxPieces.Num());
	SetFeedback(Res, false);
	RebuildDynamic();
	return Res;
}

bool UAoaClassicChaosMixWidget::DevBoxIsValid() const
{
	if (!MixSys) { return false; }
	FAoaChaosRecipe Rec;
	if (!MixSys->FindRecipe(SelectedRecipeId, Rec)) { return false; }
	return ValidateBoxForRecipe(Rec);
}

FString UAoaClassicChaosMixWidget::DoMix(int32 Seed, bool bAutoFillIfEmpty)
{
	if (!MixSys || !OwnerCharacter) { return TEXT("mix=error detail=unavailable"); }
	FAoaChaosRecipe Rec;
	if (!MixSys->FindRecipe(SelectedRecipeId, Rec))
	{
		const FString R = FString::Printf(TEXT("mix=error detail=recipe_not_found recipe=%s"), *SelectedRecipeId);
		SetFeedback(R, true); RebuildDynamic(); return R;
	}
	if (BoxPieces.Num() == 0 && bAutoFillIfEmpty)
	{
		FString Err;
		if (AutoFillBoxFromInventory(SelectedRecipeId, &Err))
		{
			SetFeedback(FString::Printf(TEXT("Receita carregada automaticamente na Chaos Box (%d pecas)."), BoxPieces.Num()), false);
		}
	}
	if (BoxPieces.Num() > 0)
	{
		FString Why;
		if (!ValidateBoxForRecipe(Rec, &Why))
		{
			const FString R = FString::Printf(TEXT("mix=error detail=box_invalida recipe=%s reason=%s"), *SelectedRecipeId, *Why);
			SetFeedback(R, true); RebuildDynamic(); return R;
		}
	}
	else if (!bAutoFillIfEmpty)
	{
		const FString R = TEXT("mix=error detail=box_vazia");
		SetFeedback(R, true); RebuildDynamic(); return R;
	}
	const FString R = MixSys->Mix(SelectedRecipeId, OwnerCharacter, Seed);
	const bool bOk = R.Contains(TEXT("result=success"));
	const bool bFailedConsumed = R.Contains(TEXT("result=failed")) && R.Contains(TEXT("consumedItems=1"));
	if (bOk || bFailedConsumed) { BoxPieces.Reset(); }
	SetFeedback(R, !bOk);
	RefreshFromModel();
	return R;
}

FString UAoaClassicChaosMixWidget::DevBoxMix(int32 Seed)
{
	return DoMix(Seed, false);
}

FString UAoaClassicChaosMixWidget::DevMix(int32 Seed)
{
	return DoMix(Seed, true);
}

void UAoaClassicChaosMixWidget::OnEnhanceToggleClicked()
{
	bEnhanceMode = !bEnhanceMode;
	Feedback.Empty(); bFeedbackError = false;
	RebuildDynamic();
}

bool UAoaClassicChaosMixWidget::DevSetEnhanceMode(bool bEnable)
{
	bEnhanceMode = bEnable;
	Feedback.Empty(); bFeedbackError = false;
	RebuildDynamic();
	return bEnhanceMode;
}

bool UAoaClassicChaosMixWidget::DevSelectEnhanceIndex(int32 InIndex)
{
	if (!OwnerCharacter || !OwnerCharacter->GetInventory()) { return false; }
	const int32 Count = OwnerCharacter->GetInventory()->QuerySnapshot().Items.Num();
	if (InIndex < 0 || InIndex >= Count) { return false; }
	EnhanceSelected = InIndex;
	RebuildDynamic();
	return true;
}

FString UAoaClassicChaosMixWidget::RunEnhanceOp(const FString& Op, int32 Seed)
{
	UWorld* W = GetWorld();
	UAoaItemEnhanceSubsystem* EH = W ? W->GetSubsystem<UAoaItemEnhanceSubsystem>() : nullptr;
	if (!EH || !OwnerCharacter) { return TEXT("op=enhance result=error detail=unavailable"); }
	const FString O = Op.ToLower();
	FString R;
	if (O == TEXT("bless") || O == TEXT("soul") || O == TEXT("life") || O == TEXT("harmony") || O == TEXT("smelt_low") || O == TEXT("smelt_high"))
	{
		R = EH->UseJewel(OwnerCharacter, EnhanceSelected, O, Seed);
	}
	else if (O.StartsWith(TEXT("plus")))
	{
		const int32 Type = FCString::Atoi(*O.Mid(4));
		R = EH->PlusMix(OwnerCharacter, EnhanceSelected, Type, Seed);
	}
	else if (O == TEXT("380"))
	{
		R = EH->Mix380(OwnerCharacter, EnhanceSelected, Seed);
	}
	else if (O == TEXT("init"))
	{
		R = EH->InitSockets(OwnerCharacter, EnhanceSelected, -1);
	}
	else if (O == TEXT("seed"))
	{
		R = EH->CreateSeed(OwnerCharacter, EnhanceSelected, Seed);
	}
	else if (O == TEXT("sphere") || O == TEXT("mount"))
	{
		const FAoaInventorySnapshot Snap = OwnerCharacter->GetInventory()->QuerySnapshot();
		int32 SeedIdx = INDEX_NONE, SphereIdx = INDEX_NONE, SeedSphereIdx = INDEX_NONE;
		UAoaItemEnhanceSubsystem* EH2 = EH;
		for (int32 i = 0; i < Snap.Items.Num(); ++i)
		{
			const FAoaItemDefinition* D = FAoaItemRegistry::Find(Snap.Items[i].DefinitionId);
			if (!D) { continue; }
			if (SeedIdx == INDEX_NONE && D->MuItemId >= 6204 && D->MuItemId <= 6209) { SeedIdx = i; }
			if (SphereIdx == INDEX_NONE && D->MuItemId >= 6214 && D->MuItemId <= 6216) { SphereIdx = i; }
			if (SeedSphereIdx == INDEX_NONE && EH2->GetSeedSocketType(D->MuItemId) > 0) { SeedSphereIdx = i; }
		}
		if (O == TEXT("sphere")) { R = (SeedIdx != INDEX_NONE && SphereIdx != INDEX_NONE) ? EH->CreateSeedSphere(OwnerCharacter, SeedIdx, SphereIdx, Seed) : TEXT("op=sphere result=error detail=seed_or_sphere_missing"); }
		else { R = (SeedSphereIdx != INDEX_NONE) ? EH->MountSeedSphere(OwnerCharacter, EnhanceSelected, SeedSphereIdx, 0) : TEXT("op=mount result=error detail=seed_sphere_missing"); }
	}
	else if (O == TEXT("unmount"))
	{
		R = EH->UnmountSeedSphere(OwnerCharacter, EnhanceSelected, 0);
	}
	else { R = FString::Printf(TEXT("op=%s result=error detail=unknown_op"), *Op); }
	const bool bError = !(R.Contains(TEXT("result=success")) || R.Contains(TEXT("result=failed")));
	SetFeedback(R, bError);
	RebuildDynamic();
	return R;
}

FString UAoaClassicChaosMixWidget::DevEnhanceOp(const FString& Op, int32 Seed)
{
	if (!bEnhanceMode) { bEnhanceMode = true; }
	return RunEnhanceOp(Op, Seed);
}

void UAoaClassicChaosMixWidget::RebuildEnhanceDynamic()
{
	if (!DynamicCanvas) { return; }
	ItemLayer.Clear();
	PreviewMaterials.Reset();
	DynamicCanvas->ClearChildren();
	if (PageText) { PageText->SetText(FText::FromString(TEXT("ENHANCE"))); }
	UWorld* W = GetWorld();
	UAoaItemEnhanceSubsystem* EH = W ? W->GetSubsystem<UAoaItemEnhanceSubsystem>() : nullptr;
	if (!EH || !OwnerCharacter || !OwnerCharacter->GetInventory())
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Sistema de aprimoramento indisponivel."), FVector2D(KCmX + 40.f, KCmY + 120.f), FVector2D(KCmW - 80.f, 24.f), KCmLabel, 11, false, ETextJustify::Center);
		EnhanceSummaryString = TEXT("enhance=null");
		return;
	}
	const FAoaInventorySnapshot Snap = OwnerCharacter->GetInventory()->QuerySnapshot();
	if (Snap.Items.Num() == 0) { EnhanceSelected = 0; }
	else { EnhanceSelected = FMath::Clamp(EnhanceSelected, 0, Snap.Items.Num() - 1); }
	const int32 MaxRows = 6;
	const int32 Pages = FMath::Max(1, (Snap.Items.Num() + MaxRows - 1) / MaxRows);
	Page = FMath::Clamp(Page, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("ENH %d/%d"), Page + 1, Pages))); }
	const int32 Start = Page * MaxRows;
	for (int32 i = 0; i < MaxRows; ++i)
	{
		const int32 Idx = Start + i;
		if (!Snap.Items.IsValidIndex(Idx)) { break; }
		const FAoaItemInstance& It = Snap.Items[Idx];
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(It.DefinitionId);
		if (!Def) { continue; }
		const bool bSel = (Idx == EnhanceSelected);
		FString Row = FString::Printf(TEXT("+%d %s"), It.Enhancement.UpgradeLevel, *Def->DisplayName.ToString());
		if (It.Quantity > 1) { Row += FString::Printf(TEXT(" x%d"), It.Quantity); }
		const int32 RowPreview = ItemLayer.Add(WidgetTree, DynamicCanvas, FVector2D(KCmX + 24.f, KCmY + 83.f + i * 33.f), FVector2D(24.f, 24.f), *Def, It.Enhancement, PreviewMaterials);
		UAoaClientButton* RowBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row.Left(26), FVector2D(KCmX + 52.f, KCmY + 80.f + i * 33.f), FVector2D(274.f, 31.f), [this, Index = Idx]() { EnhanceSelected = Index; Feedback.Empty(); RebuildDynamic(); }, bSel ? TEXT("row_active") : TEXT("row"), 9, bSel ? KCmGold : KCmText);
		if (RowBtn) { RowBtn->SetVisibility(ESlateVisibility::Visible); }
		ItemLayer.Attach(RowPreview, RowBtn);
	}
	const float PX = KCmX + 340.f, PY = KCmY + 80.f, PW = 324.f;
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(PX, PY), FVector2D(PW, 386.f), FLinearColor(0.045f, 0.045f, 0.06f, 0.92f));
	const FString Detail = Snap.Items.IsValidIndex(EnhanceSelected) ? EH->DescribeInventoryItem(OwnerCharacter, EnhanceSelected) : FString(TEXT("Nenhum item no inventario."));
	const FAoaItemInstance* SelIt = Snap.Items.IsValidIndex(EnhanceSelected) ? &Snap.Items[EnhanceSelected] : nullptr;
	const FAoaItemDefinition* SelDef = SelIt ? FAoaItemRegistry::Find(SelIt->DefinitionId) : nullptr;
	if (SelDef)
	{
		const int32 SelPreview = ItemLayer.Add(WidgetTree, DynamicCanvas, FVector2D(PX + 10.f, PY + 6.f), FVector2D(54.f, 54.f), *SelDef, SelIt->Enhancement, PreviewMaterials);
		UAoaClientButton* SelBtn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), FVector2D(PX + 10.f, PY + 6.f), FVector2D(54.f, 54.f), []() {}, TEXT("row"), 1);
		if (SelBtn) { SelBtn->SetVisibility(ESlateVisibility::Visible); }
		ItemLayer.Attach(SelPreview, SelBtn);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Detail.Left(430), FVector2D(PX + 72.f, PY + 6.f), FVector2D(PW - 82.f, 110.f), KCmText, 8, false, ETextJustify::Left, true);
	}
	else
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, Detail.Left(430), FVector2D(PX + 10.f, PY + 6.f), FVector2D(PW - 20.f, 110.f), KCmText, 8, false, ETextJustify::Left, true);
	}
	// Botoes de operacao (2 colunas)
	struct FOpBtn { const TCHAR* Label; const TCHAR* Op; };
	static const FOpBtn Ops[] = {
		{ TEXT("+Bless"), TEXT("bless") }, { TEXT("+Soul"), TEXT("soul") },
		{ TEXT("+Life"), TEXT("life") }, { TEXT("Harmonia"), TEXT("harmony") },
		{ TEXT("Refinar"), TEXT("smelt_low") }, { TEXT("Refinar+"), TEXT("smelt_high") },
		{ TEXT("Mix+10"), TEXT("plus0") }, { TEXT("Mix+11"), TEXT("plus1") },
		{ TEXT("Mix+12"), TEXT("plus2") }, { TEXT("Mix+13"), TEXT("plus3") },
		{ TEXT("Mix+14"), TEXT("plus4") }, { TEXT("Mix+15"), TEXT("plus5") },
		{ TEXT("Opcao 380"), TEXT("380") }, { TEXT("Sockets"), TEXT("init") },
		{ TEXT("Criar Seed"), TEXT("seed") }, { TEXT("Criar Esfera"), TEXT("sphere") },
		{ TEXT("Encaixar"), TEXT("mount") }, { TEXT("Desencaixar"), TEXT("unmount") },
	};
	for (int32 k = 0; k < 18; ++k)
	{
		const int32 Col = k % 2, RowIdx = k / 2;
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Ops[k].Label, FVector2D(PX + 10.f + Col * 156.f, PY + 124.f + RowIdx * 27.f), FVector2D(148.f, 25.f), [this, Op = FString(Ops[k].Op)]() { RunEnhanceOp(Op, -1); }, TEXT("aba"), 8, KCmGold);
	}
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Ouro/falha: Souls podem cair de nivel, Life zera AddOpt; +10..+15 e 380 usam Chaos + joias + Zen (config em item_enhance.json / runtime.json)."), FVector2D(KCmX + 24.f, KCmY + 486.f), FVector2D(KCmW - 48.f, 42.f), KCmLabel, 8, false, ETextJustify::Left, true);
	EnhanceSummaryString = FString::Printf(TEXT("enhance items=%d selected=%d detail=[%s] wallet=%lld feedback=[%s]"),
		Snap.Items.Num(), EnhanceSelected, *Detail.Left(160), OwnerCharacter->GetWallet() ? OwnerCharacter->GetWallet()->GetBalance() : int64(0), *Feedback.Left(120));
	if (ZenText) { ZenText->SetText(FText::AsNumber(OwnerCharacter->GetWallet() ? OwnerCharacter->GetWallet()->GetBalance() : int64(0))); }
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback.Left(180))); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KCmErr : KCmOk)); }
}

void UAoaClassicChaosMixWidget::OnBoxLoadClicked() { DevBoxLoadRecipe(); }
void UAoaClassicChaosMixWidget::OnBoxClearClicked() { DevBoxClear(); }
void UAoaClassicChaosMixWidget::OnMixClicked() { DevMix(-1); }
void UAoaClassicChaosMixWidget::OnPrevClicked() { DevPrevPage(); }
void UAoaClassicChaosMixWidget::OnNextClicked() { DevNextPage(); }
void UAoaClassicChaosMixWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
