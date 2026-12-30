#include "UI/AoaClientUiStyle.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/EditableTextBox.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace
{
	TMap<FString, TStrongObjectPtr<UTexture2D>> GClientUiTexCache;

	const FLinearColor KClientText(0.93f, 0.90f, 0.82f, 1.f);
}

void UAoaClientButton::SetAction(TFunction<void()> InAction)
{
	Action = MoveTemp(InAction);
	OnClicked.AddUniqueDynamic(this, &UAoaClientButton::HandleClicked);
}

void UAoaClientButton::HandleClicked()
{
	if (Action) { Action(); }
}

namespace AoaClientUi
{
	static UTexture2D* LoadCached(const FString& FullPath)
	{
		if (TStrongObjectPtr<UTexture2D>* Found = GClientUiTexCache.Find(FullPath))
		{
			if (Found->IsValid()) { return Found->Get(); }
		}
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *FullPath);
		if (Tex) { GClientUiTexCache.Add(FullPath, TStrongObjectPtr<UTexture2D>(Tex)); }
		return Tex;
	}

	UTexture2D* LoadCI(const FString& Name)
	{
		const FString Asset = FString::Printf(TEXT("T_CI_%s"), *Name);
		return LoadCached(FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientOriginal/%s.%s"), *Asset, *Asset));
	}

	UTexture2D* LoadLegacy(const FString& Name)
	{
		const FString Asset = FString::Printf(TEXT("T_LEG_%s"), *Name);
		return LoadCached(FString::Printf(TEXT("/Game/AgeOfAether/UI/ClientLegacy/%s.%s"), *Asset, *Asset));
	}

	FSlateBrush MakeBrush(UTexture2D* Tex, const FVector2D& ImageSize, const FLinearColor& Tint, bool bUseUV, const FBox2d& UV)
	{
		FSlateBrush Br;
		Br.SetResourceObject(Tex);
		Br.ImageSize = ImageSize;
		Br.DrawAs = ESlateBrushDrawType::Image;
		Br.TintColor = FSlateColor(Tint);
		if (bUseUV) { Br.SetUVRegion(UV); }
		return Br;
	}

	void ApplyButtonStyle(UButton* Btn, const FString& Kind, const FVector2D& Size)
	{
		if (!Btn) { return; }
		FButtonStyle Style;
		if (Kind == TEXT("row"))
		{
			// linha de lista: normal transparente, hover linha_selecao, pressed linha_selecionada
			FSlateBrush None; None.DrawAs = ESlateBrushDrawType::NoDrawType;
			FSlateBrush Hover = MakeBrush(LoadCI(TEXT("linha_selecao")), FVector2D(303.f, 83.f), FLinearColor(1.f, 1.f, 1.f, 0.92f));
			FSlateBrush Pressed = MakeBrush(LoadCI(TEXT("linha_selecionada")), FVector2D(532.f, 114.f));
			Style.SetNormal(None); Style.SetHovered(Hover); Style.SetPressed(Pressed); Style.SetDisabled(None);
			Style.SetNormalPadding(FMargin(0.f)); Style.SetPressedPadding(FMargin(0.f));
		}
		else if (Kind == TEXT("row_active"))
		{
			FSlateBrush Selected = MakeBrush(LoadCI(TEXT("linha_selecionada")), FVector2D(532.f, 114.f));
			FSlateBrush Hover = MakeBrush(LoadCI(TEXT("linha_selecao")), FVector2D(303.f, 83.f));
			Style.SetNormal(Selected); Style.SetHovered(Hover); Style.SetPressed(Selected); Style.SetDisabled(Selected);
			Style.SetNormalPadding(FMargin(0.f)); Style.SetPressedPadding(FMargin(0.f));
		}
		else if (Kind == TEXT("quad"))
		{
			Style.SetNormal(MakeBrush(LoadCI(TEXT("quadrado_normal")), FVector2D(247.f, 243.f)));
			Style.SetHovered(MakeBrush(LoadCI(TEXT("quadrado_hover")), FVector2D(251.f, 243.f)));
			Style.SetPressed(MakeBrush(LoadCI(TEXT("quadrado_pressionado")), FVector2D(250.f, 243.f)));
			Style.SetDisabled(MakeBrush(LoadCI(TEXT("quadrado_desabilitado")), FVector2D(249.f, 243.f)));
			Style.SetNormalPadding(FMargin(0.f)); Style.SetPressedPadding(FMargin(0.f));
		}
		else if (Kind == TEXT("rect"))
		{
			Style.SetNormal(MakeBrush(LoadCI(TEXT("retangular_normal")), FVector2D(355.f, 207.f)));
			Style.SetHovered(MakeBrush(LoadCI(TEXT("retangular_hover")), FVector2D(355.f, 207.f)));
			Style.SetPressed(MakeBrush(LoadCI(TEXT("retangular_pressionado")), FVector2D(354.f, 207.f)));
			Style.SetDisabled(MakeBrush(LoadCI(TEXT("retangular_desabilitado")), FVector2D(352.f, 207.f)));
			Style.SetNormalPadding(FMargin(0.f)); Style.SetPressedPadding(FMargin(0.f));
		}
		else // "aba"
		{
			Style.SetNormal(MakeBrush(LoadCI(TEXT("aba_normal")), FVector2D(355.f, 90.f)));
			Style.SetHovered(MakeBrush(LoadCI(TEXT("aba_hover")), FVector2D(354.f, 90.f)));
			Style.SetPressed(MakeBrush(LoadCI(TEXT("aba_pressionado")), FVector2D(354.f, 90.f)));
			Style.SetDisabled(MakeBrush(LoadCI(TEXT("aba_desabilitado")), FVector2D(354.f, 90.f)));
			Style.SetNormalPadding(FMargin(0.f)); Style.SetPressedPadding(FMargin(1.f, 1.f));
		}
		Btn->SetStyle(Style);
		Btn->SetBackgroundColor(FLinearColor::White);
	}

	UImage* AddImage(UWidgetTree* Tree, UCanvasPanel* Canvas, UTexture2D* Tex, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint, bool bHitTest)
	{
		if (!Tree || !Canvas) { return nullptr; }
		UImage* Img = Tree->ConstructWidget<UImage>(UImage::StaticClass());
		if (Tex) { Img->SetBrushFromTexture(Tex, false); }
		Img->SetColorAndOpacity(Tint);
		Img->SetVisibility(bHitTest ? ESlateVisibility::Visible : ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(Img)) { S->SetPosition(Pos); S->SetSize(Size); }
		return Img;
	}

	UImage* AddImageByName(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& AssetName, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint, bool bHitTest)
	{
		UTexture2D* Tex = AssetName.StartsWith(TEXT("LEG:")) ? LoadLegacy(AssetName.RightChop(4)) : LoadCI(AssetName.StartsWith(TEXT("CI:")) ? AssetName.RightChop(3) : AssetName);
		return AddImage(Tree, Canvas, Tex, Pos, Size, Tint, bHitTest);
	}

	UBorder* AddRect(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		if (!Tree || !Canvas) { return nullptr; }
		UBorder* B = Tree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Color);
		B->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(B)) { S->SetPosition(Pos); S->SetSize(Size); }
		return B;
	}

	UTextBlock* AddText(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold, ETextJustify::Type Align, bool bWrap, bool bShadow)
	{
		if (!Tree || !Canvas) { return nullptr; }
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Text));
		T->SetColorAndOpacity(FSlateColor(Color));
		T->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), FontSize));
		T->SetJustification(Align);
		T->SetAutoWrapText(bWrap);
		if (bShadow)
		{
			T->SetShadowOffset(FVector2D(1.5f, 1.5f));
			T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
		}
		T->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(T)) { S->SetPosition(Pos); S->SetSize(Size); }
		return T;
	}

	UEditableTextBox* AddInput(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, const FString& Hint, const FString& Initial, bool bPassword)
	{
		if (!Tree || !Canvas) { return nullptr; }
		UEditableTextBox* In = Tree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
		In->SetHintText(FText::FromString(Hint));
		if (!Initial.IsEmpty()) { In->SetText(FText::FromString(Initial)); }
		In->SetIsPassword(bPassword);
		FEditableTextBoxStyle St = FCoreStyle::Get().GetWidgetStyle<FEditableTextBoxStyle>("NormalEditableTextBox");
		St.SetBackgroundImageNormal(FSlateColorBrush(FLinearColor(0.035f, 0.035f, 0.045f, 0.96f)));
		St.SetBackgroundImageHovered(FSlateColorBrush(FLinearColor(0.06f, 0.055f, 0.05f, 0.98f)));
		St.SetBackgroundImageFocused(FSlateColorBrush(FLinearColor(0.045f, 0.045f, 0.055f, 1.f)));
		St.SetBackgroundImageReadOnly(FSlateColorBrush(FLinearColor(0.035f, 0.035f, 0.045f, 0.96f)));
		St.SetForegroundColor(FSlateColor(FLinearColor(0.98f, 0.95f, 0.86f, 1.f)));
		St.SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Regular"), 11));
		In->SetWidgetStyle(St);
		UCanvasPanelSlot* S = Canvas->AddChildToCanvas(In);
		if (S) { S->SetPosition(Pos); S->SetSize(Size); }
		return In;
	}

	UAoaClientButton* AddButton(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& Label, const FVector2D& Pos, const FVector2D& Size, TFunction<void()> Action, const FString& Kind, int32 FontSize, const FLinearColor& TextColor)
	{
		if (!Tree || !Canvas) { return nullptr; }
		UAoaClientButton* B = Tree->ConstructWidget<UAoaClientButton>(UAoaClientButton::StaticClass());
		ApplyButtonStyle(B, Kind, Size);
		UTextBlock* T = Tree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetText(FText::FromString(Label));
		T->SetColorAndOpacity(FSlateColor(TextColor));
		T->SetFont(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), FontSize));
		T->SetJustification(ETextJustify::Center);
		T->SetVisibility(ESlateVisibility::HitTestInvisible);
		T->SetShadowOffset(FVector2D(1.f, 1.f));
		T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.8f));
		B->AddChild(T);
		if (UButtonSlot* BS = Cast<UButtonSlot>(B->GetContentSlot()))
		{
			BS->SetPadding(FMargin(4.f, 0.f));
			BS->SetHorizontalAlignment(HAlign_Center);
			BS->SetVerticalAlignment(VAlign_Center);
		}
		if (UCanvasPanelSlot* S = Canvas->AddChildToCanvas(B)) { S->SetPosition(Pos); S->SetSize(Size); }
		B->SetAction(MoveTemp(Action));
		return B;
	}

	void AddPanel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, bool bUseStoneTex, float Opacity)
	{
		if (!Tree || !Canvas) { return; }
		AddRect(Tree, Canvas, Pos - FVector2D(2.f, 2.f), Size + FVector2D(4.f, 4.f), FLinearColor(0.62f, 0.48f, 0.22f, 1.f));
		if (bUseStoneTex)
		{
			UTexture2D* Stone = LoadCI(TEXT("fundo_grafite"));
			AddImage(Tree, Canvas, Stone, Pos, Size, FLinearColor(0.85f, 0.85f, 0.85f, Opacity));
		}
		AddRect(Tree, Canvas, Pos, Size, FLinearColor(0.015f, 0.015f, 0.02f, FMath::Clamp(1.f - Opacity * 0.55f, 0.f, 0.8f)));
	}

	void AddFramedPanel(UWidgetTree* Tree, UCanvasPanel* Canvas, const FString& FrameAsset, const FVector2D& Pos, const FVector2D& Size, float InnerAlpha)
	{
		if (!Tree || !Canvas) { return; }
		UTexture2D* Frame = LoadLegacy(FrameAsset);
		AddImage(Tree, Canvas, Frame, Pos, Size, FLinearColor::White);
	}

	void AddGothicFrame(UWidgetTree* Tree, UCanvasPanel* Canvas, const FVector2D& Pos, const FVector2D& Size, const FString& Title, float TopBarH, float BottomBarH, float SideW)
	{
		if (!Tree || !Canvas) { return; }
		UTexture2D* Stone = LoadCI(TEXT("fundo_grafite"));
		// fundo de pedra escura
		AddImage(Tree, Canvas, Stone, Pos + FVector2D(6.f, TopBarH * 0.35f), Size - FVector2D(12.f, TopBarH * 0.35f + BottomBarH * 0.6f), FLinearColor(0.45f, 0.45f, 0.47f, 1.f));
		AddRect(Tree, Canvas, Pos + FVector2D(6.f, TopBarH * 0.35f), Size - FVector2D(12.f, TopBarH * 0.35f + BottomBarH * 0.6f), FLinearColor(0.015f, 0.015f, 0.02f, 0.40f));
		// orlas originais
		AddImage(Tree, Canvas, LoadLegacy(TEXT("newui_option_top")), Pos, FVector2D(Size.X, TopBarH), FLinearColor::White);
		const float MidTop = TopBarH * 0.85f;
		const float MidH = FMath::Max(10.f, Size.Y - MidTop - BottomBarH * 0.90f);
		AddImage(Tree, Canvas, LoadLegacy(TEXT("newui_item_back02_L")), FVector2D(Pos.X, Pos.Y + MidTop), FVector2D(SideW, MidH), FLinearColor::White);
		AddImage(Tree, Canvas, LoadLegacy(TEXT("newui_item_back02_R")), FVector2D(Pos.X + Size.X - SideW, Pos.Y + MidTop), FVector2D(SideW, MidH), FLinearColor::White);
		AddImage(Tree, Canvas, LoadLegacy(TEXT("newui_item_back03")), FVector2D(Pos.X, Pos.Y + Size.Y - BottomBarH), FVector2D(Size.X, BottomBarH), FLinearColor::White);
		// titulo dourado no topo
		AddText(Tree, Canvas, Title, FVector2D(Pos.X + 64.f, Pos.Y + TopBarH * 0.20f), FVector2D(Size.X - 128.f, 24.f), FLinearColor(0.97f, 0.82f, 0.48f, 1.f), 13, true, ETextJustify::Center);
	}

	FString ClassDisplayName(int32 ClassIndex)
	{
		switch (ClassIndex)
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

	FString ClassDescription(int32 ClassIndex)
	{
		switch (ClassIndex)
		{
		case 0: return TEXT("Guerreiro de corpo a corpo, resistente e forte com espadas.");
		case 1: return TEXT("Mago de dano elemental e controle a distancia.");
		case 2: return TEXT("Arqueira agil, precisa e abencoada pela natureza.");
		case 3: return TEXT("Combatente hibrido que usa espada e magia.");
		case 4: return TEXT("Lider de guilda com forca e comandos de grupo.");
		case 6: return TEXT("Lutador de curta distancia, especialista em ataques fisicos.");
		default: return TEXT("Invocadora que domina espiritos e maldicoes.");
		}
	}

	FLinearColor ClassColor(int32 ClassIndex)
	{
		switch (ClassIndex)
		{
		case 0: return FLinearColor(0.86f, 0.24f, 0.18f, 1.f);
		case 1: return FLinearColor(0.25f, 0.48f, 0.95f, 1.f);
		case 2: return FLinearColor(0.30f, 0.80f, 0.42f, 1.f);
		case 3: return FLinearColor(0.82f, 0.55f, 0.20f, 1.f);
		case 4: return FLinearColor(0.64f, 0.32f, 0.82f, 1.f);
		default: return FLinearColor(0.20f, 0.76f, 0.78f, 1.f);
		}
	}

	int32 ClassCount() { return 7; }
}
