#pragma once

#include "CoreMinimal.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaItemPreviewSubsystem.h"

class UImage;
class UWidgetTree;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class UAoaPreviewSlotButton;

/** Vinculo de um UImage a uma previa 3D (RT estatico cacheado + MID). Deve ser liberado com Release. */
struct FAoaPreviewBinding
{
	FAoaItemPreviewKey Key;
	TWeakObjectPtr<UTextureRenderTarget2D> StaticRT;
	TWeakObjectPtr<UMaterialInstanceDynamic> StaticMID;
	bool bPinned = false;
	bool bHas3D = false;
};

namespace AoaPreviewUi
{
	FAoaItemPreviewKey MakeKey(const FAoaItemDefinition& Def, int32 AspectW, int32 AspectH);

	/** Libera o pino no cache (idempotente). */
	void Release(FAoaPreviewBinding& Binding, UAoaItemPreviewSubsystem* Sub);

	/**
	 * Vincula a imagem a previa 3D em cache (RT + MID do material UI transparente).
	 * Sem modelo 3D valido/renderizavel, usa o icone original do item como fallback.
	 * Retorna true quando a previa 3D foi vinculada.
	 */
	bool Bind(UImage* Image, const FAoaItemDefinition& Def, int32 AspectW, int32 AspectH, UAoaItemPreviewSubsystem* Sub, UObject* MidOuter, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Keep, FAoaPreviewBinding& OutBinding);

	bool BindFallback(UImage* Image, const FAoaItemDefinition& Def);
	bool ShowStatic(UImage* Image, const FAoaPreviewBinding& Binding);
	bool ShowDynamic(UImage* Image, const FAoaPreviewBinding& Binding, UAoaItemPreviewSubsystem* Sub);

	/** Recoloca a imagem na pose de apresentacao (RT estatico) quando o hover/retorno termina. */
	bool UpdateAfterHover(UImage* Image, const FAoaPreviewBinding& Binding, UAoaItemPreviewSubsystem* Sub, bool& bInOutShowingDynamic);

	/** Cria botao transparente (sem arte) para receber hover/click de um slot. */
	UAoaPreviewSlotButton* MakeTransparentButton(UWidgetTree* Tree, const FVector2D& Size);
}
