#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "AoaClientUiStyle.generated.h"

class UCanvasPanel;
class UCanvasPanelSlot;
class UEditableTextBox;
class UImage;
class UTextBlock;
class UTexture2D;
class UWidgetTree;
class UBorder;

/** Botao com acao por lambda (OnClicked e dynamic delegate; o handler fica nesta subclasse). */
UCLASS()
class UAoaClientButton : public UButton
{
	GENERATED_BODY()

public:
	TFunction<void()> Action;

	void SetAction(TFunction<void()> InAction);

	UFUNCTION()
	void HandleClicked();
};

/** Helpers compartilhados da camada de UI original do cliente (OGOCX_HD_BS_UI + legado OZT/OZJ). */
namespace AoaClientUi
{
	UTexture2D* LoadCI(const FString& Name);
	UTexture2D* LoadLegacy(const FString& Name);

	FSlateBrush MakeBrush(UTexture2D* Tex, const FVector2D& ImageSize, const FLinearColor& Tint = FLinearColor::White, bool bUseUV = false, const FBox2d& UV = FBox2d(FVector2D(0.f, 0.f), FVector2D(1.f, 1.f)));

	/** Aplica estilo de botao original. Kind: "aba" (padrao), "row", "row_active", "quad" (icone), "rect". */
	void ApplyButtonStyle(UButton* Btn, const FString& Kind, const FVector2D& Size);

	UImage* AddImage(UWidgetTree* Tree, UCanvasPanel* Canvas, UTexture2D* Tex, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint = FLinearColor::White, bool bHitTest = false);
	UImage* AddImageByName(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& AssetName, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint = FLinearColor::White, bool bHitTest = false);
	UBorder* AddRect(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color);
	UTextBlock* AddText(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false, ETextJustify::Type Align = ETextJustify::Left, bool bWrap = false, bool bShadow = true);
	UEditableTextBox* AddInput(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, const FString& Hint, const FString& Initial = FString(), bool bPassword = false);
	UAoaClientButton* AddButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, const FVector2D& Pos, const FVector2D& Size, TFunction<void()> Action, const FString& Kind = TEXT("aba"), int32 FontSize = 13, const FLinearColor& TextColor = FLinearColor(0.95f, 0.92f, 0.84f, 1.f));

	/** Painel escuro com borda dourada fina (estilo das janelas do cliente OGOCX). */
	void AddPanel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, bool bUseStoneTex = true, float Opacity = 0.94f);

	/** Caixa com moldura ornamentada 9-slice-like (imagem esticada) + preenchimento escuro. */
	void AddFramedPanel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& FrameAsset, const FVector2D& Pos, const FVector2D& Size, float InnerAlpha = 0.88f);

	/** Moldura gotica original MU Season 6 (newui_option_top + back02_L/R + back03 + pedra fundo_grafite) com titulo dourado. */
	void AddGothicFrame(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, const FString& Title, float TopBarH = 66.f, float BottomBarH = 52.f, float SideW = 22.f);

	FString ClassDisplayName(int32 ClassIndex);
	FString ClassDescription(int32 ClassIndex);
	FLinearColor ClassColor(int32 ClassIndex);
	int32 ClassCount();
}
