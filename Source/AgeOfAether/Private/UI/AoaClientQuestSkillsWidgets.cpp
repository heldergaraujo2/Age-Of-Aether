#include "UI/AoaClientQuestSkillsWidgets.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaCombatComponent.h"
#include "Combat/AoaAttributeComponent.h"
#include "Events/AoaEventSubsystem.h"
#include "Engine/World.h"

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
	const FLinearColor KQsGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KQsText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KQsLabel(0.72f, 0.69f, 0.62f, 1.f);
	const FLinearColor KQsErr(1.0f, 0.48f, 0.34f, 1.f);
	const FLinearColor KQsOk(0.56f, 0.92f, 0.60f, 1.f);

	// UE-CP-120: nome da classe pelo indice de classe do servidor (0 DW, 1 DK, 2 FE, 3 MG, 4 DL, 5 SU, 6 RF)
	FString AoaServerClassDisplayName(int32 ClassIndex)
	{
		switch (ClassIndex)
		{
		case 0: return TEXT("Dark Wizard");
		case 1: return TEXT("Dark Knight");
		case 2: return TEXT("Fairy Elf");
		case 3: return TEXT("Magic Gladiator");
		case 4: return TEXT("Dark Lord");
		case 5: return TEXT("Summoner");
		case 6: return TEXT("Rage Fighter");
		default: return TEXT("-");
		}
	}

	// UE-CP-120: skill visivel na janela Skills (filtro por classe do personagem + ataque basico)
	bool AoaSkillVisibleInWindow(const FAoaSkillDef& S, const AAoaCharacter* Char, bool bAll)
	{
		if (bAll || !Char) { return true; }
		if (S.bBasicAttack || S.SkillId == FAoaSkillRegistry::BasicAttackId) { return true; }
		const int32 ClassIndex = Char->GetCharacterClassIndex();
		if (ClassIndex < 0 || ClassIndex > 6) { return true; }
		return S.ClassMask != 0 && (S.ClassMask & (1 << ClassIndex)) != 0;
	}
}

// ================================================================ SKILLS
void UAoaClientSkillsWidget::NativeOnInitialized() { Super::NativeOnInitialized(); BuildTree(); }

void UAoaClientSkillsWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("SkScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("SkDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SkCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	const float X = 360.f, Y = 96.f, W = 560.f, H = 520.f;
	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(X, Y), FVector2D(W, H), TEXT("Skills  (S)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(X + W - 40.f, Y + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KQsGold);
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("SkDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 280.f), FVector2D(W - 48.f, 82.f), KQsText, 9, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 362.f), FVector2D(W - 48.f, 20.f), KQsOk, 9, false, ETextJustify::Center, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Ataque Basico  (F1)"), FVector2D(X + 24.f, Y + 386.f), FVector2D(160.f, 32.f), [this]() { OnBasicClicked(); }, TEXT("aba"), 10, KQsGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Habilidade  (Botao direito)"), FVector2D(X + 192.f, Y + 386.f), FVector2D(180.f, 32.f), [this]() { OnSkillClicked(); }, TEXT("aba"), 9, KQsGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("<"), FVector2D(X + 380.f, Y + 386.f), FVector2D(44.f, 32.f), [this]() { OnPrevPageClicked(); }, TEXT("aba"), 11);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT(">"), FVector2D(X + 492.f, Y + 386.f), FVector2D(44.f, 32.f), [this]() { OnNextPageClicked(); }, TEXT("aba"), 11);
	PageText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("1 / 1"), FVector2D(X + 428.f, Y + 392.f), FVector2D(60.f, 18.f), KQsGold, 10, true, ETextJustify::Center);
	AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("388 skills originais + base (skills.json)"), FVector2D(X + 24.f, Y + 424.f), FVector2D(W - 48.f, 18.f), KQsLabel, 8, false, ETextJustify::Center);
	// UE-CP-121: botoes 1..5 para atribuir a skill selecionada ao slot do hotbar (teclas 1..5 no HUD)
	for (int32 SlotIdx = 0; SlotIdx < 5; ++SlotIdx)
	{
		AoaClientUi::AddButton(WidgetTree, RootCanvas, FString::FromInt(SlotIdx + 1), FVector2D(X + 334.f + SlotIdx * 40.f, Y + 446.f), FVector2D(36.f, 30.f), [this, SlotIdx]() { AssignSelectedToSlot(SlotIdx); }, TEXT("aba"), 10, KQsGold);
	}
	bBuilt = true;
}

void UAoaClientSkillsWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	if (!bBuilt) { BuildTree(); }
	SelectedSkillId = (InOwner && !InOwner->GetSelectedSkillId().IsNone()) ? InOwner->GetSelectedSkillId() : FAoaSkillRegistry::BasicAttackId;
	if (FAoaSkillRegistry::Find(SelectedSkillId) == nullptr) { SelectedSkillId = FAoaSkillRegistry::BasicAttackId; }
	SkillsPage = 0;
	RefreshFromModel();
}

void UAoaClientSkillsWidget::SelectSkillInternal(FName SkillId)
{
	SelectedSkillId = SkillId;
	if (OwnerCharacter) { OwnerCharacter->SetSelectedSkill(SkillId); }
	RebuildDynamic();
}

void UAoaClientSkillsWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	ListedSkills.Reset();
	CooldownLabels.Reset();
	const float X = 360.f, Y = 96.f, W = 560.f;
	AAoaCharacter* Char = OwnerCharacter;
	UAoaCombatComponent* Combat = Char ? Char->GetCombat() : nullptr;
	const TArray<FAoaSkillDef>& Skills = Combat ? Combat->Skills : FAoaSkillRegistry::GetDefaults();
	// UE-CP-120: filtro por classe do personagem (default) ou todas as 388 skills
	TArray<const FAoaSkillDef*> Visible;
	Visible.Reserve(Skills.Num());
	for (const FAoaSkillDef& S : Skills)
	{
		if (AoaSkillVisibleInWindow(S, Char, bShowAllSkills)) { Visible.Add(&S); }
	}
	if (Visible.Num() == 0)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Nenhuma habilidade disponivel."), FVector2D(X + 30.f, Y + 120.f), FVector2D(W - 60.f, 24.f), KQsLabel, 11, false, ETextJustify::Center);
	}
	const int32 Pages = FMath::Max(1, (Visible.Num() + SkillsPerPage - 1) / SkillsPerPage);
	SkillsPage = FMath::Clamp(SkillsPage, 0, Pages - 1);
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("%d / %d"), SkillsPage + 1, Pages))); }
	const UWorld* NowWorld = Char ? Char->GetWorld() : nullptr;
	const double Now = NowWorld ? static_cast<double>(NowWorld->GetTimeSeconds()) : 0.0;
	const int32 Start = SkillsPage * SkillsPerPage;
	for (int32 i = 0; i < SkillsPerPage; ++i)
	{
		const int32 Idx = Start + i;
		if (!Visible.IsValidIndex(Idx)) { break; }
		const FAoaSkillDef& S = *Visible[Idx];
		ListedSkills.Add(S.SkillId);
		const bool bSel = (S.SkillId == SelectedSkillId);
		const bool bLearned = Combat && Combat->IsSkillLearned(S.SkillId);
		const double Cd = Combat ? Combat->GetCooldownRemaining(S.SkillId, Now) : 0.0;
		const FVector2D Pos(X + 24.f, Y + 80.f + i * 32.f);
		auto* Btn = AoaClientUi::AddButton(WidgetTree, DynamicCanvas, TEXT(""), Pos, FVector2D(W - 48.f, 30.f),
			[this, Id = S.SkillId]() { SelectSkillInternal(Id); }, bSel ? TEXT("row_active") : TEXT("row"), 9);
		if (Btn) { Btn->SetToolTipText(S.DisplayName); }
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("%d. %s"), Idx + 1, *S.DisplayName.ToString()),
			Pos + FVector2D(8,6), FVector2D(245,20), bSel ? KQsGold : (bLearned ? KQsOk : KQsText), 9, true);
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, FString::Printf(TEXT("MP %d    %.0f cm"), S.ManaCost, S.RangeCm),
			Pos + FVector2D(260,6), FVector2D(140,20), KQsText, 9);
		CooldownLabels.Add(AoaClientUi::AddText(WidgetTree, DynamicCanvas,
			Cd > 0.01 ? FString::Printf(TEXT("%.1f s"), Cd) : FString(TEXT("Pronta")),
			Pos + FVector2D(402,6), FVector2D(98,20), KQsGold, 9, false, ETextJustify::Right));
	}
	if (InfoText)
	{
		if (const FAoaSkillDef* S = FAoaSkillRegistry::Find(SelectedSkillId))
		{
			const bool bLearned = Combat && Combat->IsSkillLearned(S->SkillId);
			InfoText->SetText(FText::FromString(FString::Printf(TEXT("%s  (%s)%s\nMana: %d  |  Recarga: %.1fs  |  Dano: x%.2f  |  Alcance: %.0f cm\n%s"),
				*S->DisplayName.ToString(), *S->SkillId.ToString(), bLearned ? TEXT("  [APRENDIDA]") : TEXT(""), S->ManaCost, S->CooldownSeconds, S->DamageMultiplier, S->RangeCm,
				S->bBasicAttack ? TEXT("Ataque basico corpo a corpo (tecla F1).") : (Combat && Combat->IsSelfCast(S->SkillId) ? TEXT("Botao direito ou lateral para usar em si mesmo.") : TEXT("Botao direito ou lateral sobre o alvo. Confira mana e alcance.")))));
		}
	}
	const FString ClassName = AoaServerClassDisplayName(Char ? Char->GetCharacterClassIndex() : -1);
	const FString FilterLabel = bShowAllSkills
		? FString::Printf(TEXT("Filtro: Todas (%d)  - clique: minha classe"), Visible.Num())
		: FString::Printf(TEXT("Filtro: %s (%d)  - clique: todas"), *ClassName, Visible.Num());
	AoaClientUi::AddButton(WidgetTree, DynamicCanvas, FilterLabel, FVector2D(X + 24.f, Y + 446.f), FVector2D(300.f, 30.f), [this]() { OnFilterClicked(); }, TEXT("aba"), 9, KQsGold);
	const int32 Mana = (Char && Char->GetAttributes()) ? Char->GetAttributes()->GetCurrentMana() : 0;
	const FString FilterName = bShowAllSkills ? FString(TEXT("all")) : ClassName;
	SummaryString = FString::Printf(TEXT("skills=%d visible=%d filter=%s page=%d/%d listed=%d selected=%s learned=%d/%d mana=%d hotbar=[%s]"), Skills.Num(), Visible.Num(),
		*FilterName, SkillsPage + 1, Pages, ListedSkills.Num(), *SelectedSkillId.ToString(),
		Combat ? Combat->GetLearnedClassSkillCount(Char ? Char->GetCharacterClassIndex() : 0) : 0, Combat ? Combat->GetClassSkillCount(Char ? Char->GetCharacterClassIndex() : 0) : 0, Mana, *GetHotbarSummary());
}

void UAoaClientSkillsWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClientSkillsWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum < 0.15f || !OwnerCharacter || !OwnerCharacter->GetCombat() || !GetWorld()) { return; }
	TickAccum = 0.f;
	const double Now = GetWorld()->GetTimeSeconds();
	for (int32 I = 0; I < ListedSkills.Num() && I < CooldownLabels.Num(); ++I)
	{
		auto* Label = CooldownLabels[I].Get();
		if (!Label) { continue; }
		const double Cd = OwnerCharacter->GetCombat()->GetCooldownRemaining(ListedSkills[I], Now);
		const FString Value = Cd > 0.01 ? FString::Printf(TEXT("%.1f s"), Cd) : FString(TEXT("Pronta"));
		if (Label->GetText().ToString() != Value) { Label->SetText(FText::FromString(Value)); }
	}
}

FReply UAoaClientSkillsWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::S || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	// UE-CP-121: teclas 1..5 atribuem a skill selecionada ao slot correspondente do hotbar
	static const FKey NumKeys[5] = { EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five };
	for (int32 i = 0; i < 5; ++i)
	{
		if (K == NumKeys[i]) { AssignSelectedToSlot(i); return FReply::Handled(); }
	}
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

void UAoaClientSkillsWidget::AssignSelectedToSlot(int32 SlotIndex)
{
	if (!OwnerCharacter || SelectedSkillId.IsNone()) { return; }
	const FAoaSkillDef* Def = FAoaSkillRegistry::Find(SelectedSkillId);
	const bool bOk = OwnerCharacter->AssignSkillSlot(SlotIndex, SelectedSkillId);
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(bOk ? FString::Printf(TEXT("Skill %s atribuida ao slot %d (use a tecla %d no HUD)"), Def ? *Def->DisplayName.ToString() : *SelectedSkillId.ToString(), SlotIndex + 1, SlotIndex + 1) : FString(TEXT("Falha ao atribuir skill"))));
	}
	RefreshFromModel();
}

bool UAoaClientSkillsWidget::DevAssignSlot(int32 SlotIndex)
{
	if (!OwnerCharacter || SelectedSkillId.IsNone()) { return false; }
	const bool bOk = OwnerCharacter->AssignSkillSlot(SlotIndex, SelectedSkillId);
	RebuildDynamic();
	return bOk;
}

FString UAoaClientSkillsWidget::GetHotbarSummary() const
{
	FString Out;
	for (int32 i = 0; i < 5; ++i)
	{
		const FName Id = OwnerCharacter ? OwnerCharacter->GetSkillSlot(i) : NAME_None;
		Out += FString::Printf(TEXT("%d=%s%s"), i + 1, Id.IsNone() ? TEXT("-") : *Id.ToString(), i < 4 ? TEXT(" ") : TEXT(""));
	}
	return Out;
}

void UAoaClientSkillsWidget::DevNextPage() { ++SkillsPage; RebuildDynamic(); }
void UAoaClientSkillsWidget::DevPrevPage() { SkillsPage = FMath::Max(0, SkillsPage - 1); RebuildDynamic(); }
void UAoaClientSkillsWidget::OnPrevPageClicked() { DevPrevPage(); }
void UAoaClientSkillsWidget::OnNextPageClicked() { DevNextPage(); }

bool UAoaClientSkillsWidget::DevSelectSkillById(const FString& SkillId)
{
	FString Id = SkillId;
	if (Id.IsNumeric()) { Id = FString::Printf(TEXT("mu.%s"), *SkillId); }
	const FName Target(*Id);
	const TArray<FAoaSkillDef>& Skills = (OwnerCharacter && OwnerCharacter->GetCombat()) ? OwnerCharacter->GetCombat()->Skills : FAoaSkillRegistry::GetDefaults();
	bool bExistsInAll = false;
	for (int32 Attempt = 0; Attempt < 2; ++Attempt)
	{
		int32 VisibleIndex = 0;
		for (int32 i = 0; i < Skills.Num(); ++i)
		{
			if (Skills[i].SkillId == Target) { bExistsInAll = true; }
			const bool bVisible = AoaSkillVisibleInWindow(Skills[i], OwnerCharacter, bShowAllSkills);
			if (bVisible)
			{
				if (Skills[i].SkillId == Target)
				{
					SkillsPage = VisibleIndex / SkillsPerPage;
					SelectSkillInternal(Target);
					return true;
				}
				++VisibleIndex;
			}
		}
		if (Attempt == 0 && bExistsInAll && !bShowAllSkills)
		{
			// skill de outra classe: liga o filtro "Todas" para selecionar (hook dev)
			bShowAllSkills = true;
			continue;
		}
		break;
	}
	return false;
}

bool UAoaClientSkillsWidget::DevCastSelected()
{
	if (!OwnerCharacter) { return false; }
	const FString Before = OwnerCharacter->DevSkillCommand(FString::Printf(TEXT("cast %s"), *SelectedSkillId.ToString()));
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Before.Left(140))); }
	RefreshFromModel();
	return Before.Contains(TEXT("ok=1"));
}

void UAoaClientSkillsWidget::OnBasicClicked()
{
	if (OwnerCharacter) { OwnerCharacter->TryBasicAttackNearest(); if (FeedbackText) { FeedbackText->SetText(FText::FromString(TEXT("Ataque basico solicitado ao dominio."))); } }
	RefreshFromModel();
}
void UAoaClientSkillsWidget::OnSkillClicked()
{
	if (OwnerCharacter)
	{
		OwnerCharacter->SetSelectedSkill(SelectedSkillId);
		OwnerCharacter->TryUseSkillNearest();
		if (FeedbackText) { FeedbackText->SetText(FText::GetEmpty()); }
	}
	RefreshFromModel();
}
void UAoaClientSkillsWidget::OnFilterClicked()
{
	bShowAllSkills = !bShowAllSkills;
	SkillsPage = 0;
	RebuildDynamic();
}

void UAoaClientSkillsWidget::DevToggleFilter()
{
	bShowAllSkills = !bShowAllSkills;
	SkillsPage = 0;
	RebuildDynamic();
}

void UAoaClientSkillsWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }

// ================================================================ QUEST
void UAoaClientQuestWidget::NativeOnInitialized() { Super::NativeOnInitialized(); BuildTree(); }

void UAoaClientQuestWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("QtScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("QtDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("QtCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);

	const float X = 320.f, Y = 72.f, W = 640.f, H = 566.f;
	AoaClientUi::AddGothicFrame(WidgetTree, RootCanvas, FVector2D(X, Y), FVector2D(W, H), TEXT("Quest / Missoes  (Y)"), 66.f, 52.f, 22.f);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("X"), FVector2D(X + W - 40.f, Y + 7.f), FVector2D(30.f, 28.f), [this]() { OnCloseClicked(); }, TEXT("aba"), 10, KQsGold);
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("QtDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }

	InfoText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 330.f), FVector2D(W - 48.f, 76.f), KQsText, 10, false, ETextJustify::Left, true);
	FeedbackText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(X + 24.f, Y + 410.f), FVector2D(W - 48.f, 22.f), KQsOk, 9, false, ETextJustify::Center, true);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Inscrever / Entrar"), FVector2D(X + 120.f, Y + 444.f), FVector2D(160.f, 34.f), [this]() { OnEnterClicked(); }, TEXT("aba"), 10, KQsGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Coletar Recompensa"), FVector2D(X + 292.f, Y + 444.f), FVector2D(170.f, 34.f), [this]() { OnClaimClicked(); }, TEXT("aba"), 10, KQsGold);
	AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Sair do Evento"), FVector2D(X + 474.f, Y + 444.f), FVector2D(140.f, 34.f), [this]() { OnLeaveClicked(); }, TEXT("aba"), 10);
	bBuilt = true;
}

void UAoaClientQuestWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	if (!bBuilt) { BuildTree(); }
	SelectedEventId = NAME_None; Feedback.Empty();
	RefreshFromModel();
}

void UAoaClientQuestWidget::SetFeedback(const FString& Msg, bool bError)
{
	Feedback = Msg; bFeedbackError = bError;
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KQsErr : KQsOk)); }
}

void UAoaClientQuestWidget::RebuildDynamic()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	ListedEvents.Reset();
	const float X = 320.f, Y = 72.f, W = 640.f;
	UWorld* World = GetWorld();
	UAoaEventSubsystem* Ev = World ? World->GetSubsystem<UAoaEventSubsystem>() : nullptr;
	if (!Ev)
	{
		AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Sistema de eventos/missoes indisponivel."), FVector2D(X + 30.f, Y + 110.f), FVector2D(W - 60.f, 24.f), KQsLabel, 11, false, ETextJustify::Center);
		SummaryString = TEXT("events=null"); return;
	}
	Ev->UpdateSchedule();
	const TArray<FAoaEventState> States = Ev->GetEventStates();
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(X + 24.f, Y + 82.f), FVector2D(W - 48.f, 24.f), FLinearColor(0.05f, 0.05f, 0.06f, 0.88f));
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Missao / Evento"), FVector2D(X + 34.f, Y + 84.f), FVector2D(280.f, 20.f), KQsGold, 10, true);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Status"), FVector2D(X + 380.f, Y + 84.f), FVector2D(90.f, 20.f), KQsGold, 10, true);
	AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Progresso"), FVector2D(X + 480.f, Y + 84.f), FVector2D(130.f, 20.f), KQsGold, 10, true);
	for (int32 i = 0; i < States.Num() && ListedEvents.Num() < 6; ++i)
	{
		const FAoaEventState& St = States[i];
		const FAoaEventDefinition* Def = Ev->FindDefinition(St.EventId);
		if (!Def) { continue; }
		const int32 RowIdx = ListedEvents.Num();
		ListedEvents.Add(St.EventId);
		if (SelectedEventId.IsNone()) { SelectedEventId = St.EventId; }
		const TCHAR* Phase = (St.Phase == EAoaEventPhase::Active) ? (St.bParticipant ? TEXT("ATIVO/INSCRITO") : TEXT("ATIVO")) : (St.Phase == EAoaEventPhase::Scheduled ? TEXT("AGENDADO") : TEXT("ENCERRADO"));
		const FString Row = FString::Printf(TEXT("%s      [%s]      %d/%d"), *Def->DisplayName, Phase, St.Kills, FMath::Max(1, Def->ObjectiveKills));
		const bool bSel = (St.EventId == SelectedEventId);
		AoaClientUi::AddButton(WidgetTree, DynamicCanvas, Row, FVector2D(X + 24.f, Y + 108.f + RowIdx * 35.f), FVector2D(W - 48.f, 33.f), [this, Id = St.EventId]() { SelectedEventId = Id; RebuildDynamic(); }, bSel ? TEXT("row_active") : TEXT("row"), 10, bSel ? KQsGold : KQsText);
	}
	if (States.Num() == 0) { AoaClientUi::AddText(WidgetTree, DynamicCanvas, TEXT("Nenhuma missao/evento registrado neste mapa."), FVector2D(X + 30.f, Y + 140.f), FVector2D(W - 60.f, 24.f), KQsLabel, 11, false, ETextJustify::Center); }
	if (InfoText)
	{
		if (const FAoaEventDefinition* Def = Ev->FindDefinition(SelectedEventId))
		{
			FAoaEventState St;
			Ev->GetEventState(SelectedEventId, St);
			const TCHAR* Phase = (St.Phase == EAoaEventPhase::Active) ? TEXT("ATIVO") : (St.Phase == EAoaEventPhase::Scheduled ? TEXT("AGENDADO") : TEXT("ENCERRADO"));
			InfoText->SetText(FText::FromString(FString::Printf(TEXT("%s  [%s]\n%s\nObjetivo: %d abates | Recompensa: %d Zen%s | Nivel minimo: %d"),
				*Def->DisplayName, Phase, *Def->Description, FMath::Max(1, Def->ObjectiveKills), Def->RewardGold,
				Def->RewardItemQty > 0 ? *FString::Printf(TEXT(" + %dx %s"), Def->RewardItemQty, *Def->RewardItemId.ToString()) : TEXT(""), Def->MinLevel)));
		}
		else { InfoText->SetText(FText::FromString(TEXT("Selecione uma missao/evento na lista."))); }
	}
	if (FeedbackText) { FeedbackText->SetText(FText::FromString(Feedback)); FeedbackText->SetColorAndOpacity(FSlateColor(bFeedbackError ? KQsErr : KQsOk)); }
	SummaryString = FString::Printf(TEXT("events=%d selected=%s feedback=%s"), States.Num(), *SelectedEventId.ToString(), *Feedback);
}

void UAoaClientQuestWidget::RefreshFromModel() { if (!bBuilt) { BuildTree(); } RebuildDynamic(); }

void UAoaClientQuestWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum < 1.f || !GetWorld()) { return; }
	TickAccum = 0.f;
	auto* Ev = GetWorld()->GetSubsystem<UAoaEventSubsystem>();
	if (!Ev) { return; }
	Ev->UpdateSchedule();
	FString List;
	for (const auto& St : Ev->GetEventStates())
	{
		List += FString::Printf(TEXT("%s|%d|%d|%d;"), *St.EventId.ToString(), int32(St.Phase), int32(St.bParticipant), St.Kills);
	}
	if (List != LastEventList) { LastEventList = List; RefreshFromModel(); }
}

FReply UAoaClientQuestWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey K = InKeyEvent.GetKey();
	if (K == EKeys::Y || K == EKeys::Escape) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

bool UAoaClientQuestWidget::DevSelectEvent(int32 Index)
{
	if (!ListedEvents.IsValidIndex(Index)) { return false; }
	SelectedEventId = ListedEvents[Index]; RefreshFromModel(); return true;
}
bool UAoaClientQuestWidget::DevEnterSelected()
{
	UWorld* W = GetWorld(); UAoaEventSubsystem* Ev = W ? W->GetSubsystem<UAoaEventSubsystem>() : nullptr;
	if (!Ev || !OwnerCharacter || SelectedEventId.IsNone()) { SetFeedback(TEXT("Selecione uma missao/evento."), true); RefreshFromModel(); return false; }
	const FAoaEventActionResult R = Ev->TryEnterEvent(OwnerCharacter, SelectedEventId);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientQuestWidget::DevClaimSelected()
{
	UWorld* W = GetWorld(); UAoaEventSubsystem* Ev = W ? W->GetSubsystem<UAoaEventSubsystem>() : nullptr;
	if (!Ev || !OwnerCharacter || SelectedEventId.IsNone()) { SetFeedback(TEXT("Selecione uma missao/evento."), true); RefreshFromModel(); return false; }
	const FAoaEventActionResult R = Ev->ClaimReward(OwnerCharacter, SelectedEventId);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
bool UAoaClientQuestWidget::DevLeaveSelected()
{
	UWorld* W = GetWorld(); UAoaEventSubsystem* Ev = W ? W->GetSubsystem<UAoaEventSubsystem>() : nullptr;
	if (!Ev || !OwnerCharacter || SelectedEventId.IsNone()) { SetFeedback(TEXT("Selecione uma missao/evento."), true); RefreshFromModel(); return false; }
	const FAoaEventActionResult R = Ev->TryLeaveEvent(OwnerCharacter, SelectedEventId);
	SetFeedback(R.bSuccess ? R.Detail : FString::Printf(TEXT("Falha: %s"), *R.Detail), !R.bSuccess);
	RefreshFromModel(); return R.bSuccess;
}
void UAoaClientQuestWidget::OnEnterClicked() { DevEnterSelected(); }
void UAoaClientQuestWidget::OnClaimClicked() { DevClaimSelected(); }
void UAoaClientQuestWidget::OnLeaveClicked() { DevLeaveSelected(); }
void UAoaClientQuestWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
