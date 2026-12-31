#pragma once

#include "CoreMinimal.h"
#include "UI/AoaItemPreviewUi.h"

class UButton;
class UCanvasPanel;

// A janela mantem os materiais vivos e libera cada chave ao reconstruir a pagina.
struct FAoaClassicItemLayer
{
	int32 Add(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Position, const FVector2D& Size,
		const FAoaItemDefinition& Definition, const FAoaItemEnhancement& Enhancement,
		TArray<TObjectPtr<UMaterialInstanceDynamic>>& Materials);
	void Attach(int32 Index, UButton* Button, const FString& Extra = FString());
	void Tick();
	void Clear();
	/** True enquanto o mouse esta sobre algum item com previa (usado para pausar rebuilds periodicos). */
	bool IsHovering() const;

private:
	struct FEntry
	{
		TWeakObjectPtr<UImage> Image;
		TWeakObjectPtr<UButton> Button;
		FAoaPreviewBinding Binding;
		FString Hint;
		bool bDynamic = false;
	};
	TWeakObjectPtr<UAoaItemPreviewSubsystem> Service;
	TArray<FEntry> Entries;
	int32 Active = INDEX_NONE;
};
