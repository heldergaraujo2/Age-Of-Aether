#include "UI/AoaClassicItemLayer.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Materials/MaterialInstanceDynamic.h"

int32 FAoaClassicItemLayer::Add(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Position,
	const FVector2D& Size, const FAoaItemDefinition& Definition, const FAoaItemEnhancement& Enhancement,
	TArray<TObjectPtr<UMaterialInstanceDynamic>>& Materials)
{
	if (!Tree || !Canvas) { return INDEX_NONE; }
	UImage* Image = Tree->ConstructWidget<UImage>(UImage::StaticClass());
	UCanvasPanelSlot* Slot = Canvas->AddChildToCanvas(Image);
	if (!Slot) { return INDEX_NONE; }
	Slot->SetPosition(Position);
	Slot->SetSize(Size);
	if (!Service.IsValid()) { Service = UAoaItemPreviewSubsystem::Get(Canvas); }
	FEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.Image = Image;
	FAoaItemDefinition Display = Definition;
	Display.PreviewEnhancementLevel = FMath::Max(Display.PreviewEnhancementLevel, Enhancement.UpgradeLevel);
	if (Enhancement.HasExcellent() || Enhancement.HasSetOption()) { Display.PreviewRarityTier = FMath::Max(2, Display.PreviewRarityTier); }
	const int32 W = FMath::Max(1, FMath::RoundToInt(static_cast<float>(4.0 * Size.X / FMath::Max(1.0, Size.Y))));
	AoaPreviewUi::Bind(Image, Display, W, 4, Service.Get(), Canvas, Materials, Entry.Binding);
	if (!Entry.Binding.bHas3D && Image->GetVisibility() == ESlateVisibility::Collapsed) { Entries.Pop(); return INDEX_NONE; }
	// Tooltip detalhado: usa as mesmas informacoes formatadas da previa (categoria, raridade, nivel, atributos)
	// e acrescenta os dados reais da instancia (melhoria, Luck, AddOpt, Skill, Excellent, Set).
	FString Hint = Entry.Binding.bHas3D
		? UAoaItemPreviewSubsystem::FormatItemInfo(Display, Entry.Binding.Key)
		: Display.DisplayName.ToString();
	if (!Entry.Binding.bHas3D && Enhancement.UpgradeLevel > 0) { Hint += FString::Printf(TEXT(" +%d"), Enhancement.UpgradeLevel); }
	FString Extra;
	if (Enhancement.Luck > 0) { Extra += TEXT("  Luck"); }
	if (Enhancement.AddOption > 0) { Extra += FString::Printf(TEXT("  AddOpt +%d"), Enhancement.AddOption); }
	if (Enhancement.HasSkill()) { Extra += TEXT("  Skill"); }
	if (Enhancement.HasExcellent()) { Extra += TEXT("  Excellent"); }
	if (Enhancement.HasSetOption()) { Extra += TEXT("  Set"); }
	if (!Extra.IsEmpty()) { Hint += FString::Printf(TEXT("\n%s"), *Extra.TrimStart()); }
	Entry.Hint = Hint;
	return Entries.Num() - 1;
}

void FAoaClassicItemLayer::Attach(int32 Index, UButton* Button, const FString& Extra)
{
	if (!Entries.IsValidIndex(Index) || !Button) { return; }
	Entries[Index].Button = Button;
	Button->SetToolTipText(FText::FromString(Entries[Index].Hint + Extra));
}

void FAoaClassicItemLayer::Tick()
{
	UAoaItemPreviewSubsystem* Sub = Service.Get();
	if (!Sub) { return; }
	int32 Next = INDEX_NONE;
	for (int32 I = 0; I < Entries.Num(); ++I)
	{
		const FEntry& Entry = Entries[I];
		if (Entry.Binding.bHas3D && Entry.Image.IsValid() && Entry.Button.IsValid() && Entry.Button->IsHovered())
		{
			Next = I;
			break;
		}
	}
	if (Next != Active)
	{
		if (Entries.IsValidIndex(Active)) { Sub->ClearHover(Entries[Active].Binding.Key); }
		Active = Next;
		if (Entries.IsValidIndex(Active))
		{
			FEntry& Entry = Entries[Active];
			Sub->RequestHover(Entry.Binding.Key);
			Entry.bDynamic = AoaPreviewUi::ShowDynamic(Entry.Image.Get(), Entry.Binding, Sub);
		}
	}
	for (FEntry& Entry : Entries)
	{
		if (Entry.bDynamic && Entry.Image.IsValid() && (!Entry.Button.IsValid() || !Entry.Button->IsHovered()) &&
			Sub->IsHoverFor(Entry.Binding.Key))
		{
			AoaPreviewUi::ShowStatic(Entry.Image.Get(), Entry.Binding);
			Entry.bDynamic = false;
		}
		AoaPreviewUi::UpdateAfterHover(Entry.Image.Get(), Entry.Binding, Sub, Entry.bDynamic);
	}
}

bool FAoaClassicItemLayer::IsHovering() const
{
	for (const FEntry& Entry : Entries)
	{
		if (Entry.Button.IsValid() && Entry.Button->IsHovered()) { return true; }
	}
	return false;
}

void FAoaClassicItemLayer::Clear()
{
	UAoaItemPreviewSubsystem* Sub = Service.Get();
	if (Sub && Entries.IsValidIndex(Active)) { Sub->ClearHover(Entries[Active].Binding.Key); }
	for (FEntry& Entry : Entries) { AoaPreviewUi::Release(Entry.Binding, Sub); }
	Entries.Reset();
	Active = INDEX_NONE;
	Service.Reset();
}
