#include "UI/AoaHudWidget.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Progression/AoaProgressionComponent.h"
#include "Foundation/AoaHud.h"
#include "Events/AoaEventSubsystem.h"
#include "Social/AoaSocialComponent.h"
#include "Social/AoaGuildMark.h"
#include "Engine/World.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "UI/AoaClientUiStyle.h"
#include "Components/ButtonSlot.h"
#include "Framework/Application/SlateApplication.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"

namespace
{
	const FLinearColor KHudGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KHudText(0.93f, 0.91f, 0.85f, 1.f);
	const FLinearColor KHudLabel(0.78f, 0.74f, 0.62f, 1.f);
	const FLinearColor KHudShadow(0.f, 0.f, 0.f, 0.9f);
}

UTexture2D* UAoaHudWidget::LoadTex(const TCHAR* Name)
{
	const FString Pkg = FString::Printf(TEXT("/Game/AgeOfAether/UI/OriginalHD/T_HD_%s"), Name);
	const FString Path = Pkg + TEXT(".") + FString::Printf(TEXT("T_HD_%s"), Name);
	return LoadObject<UTexture2D>(nullptr, *Path);
}

UImage* UAoaHudWidget::AddImage(const TCHAR* TexName, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadTex(TexName)) { Img->SetBrushFromTexture(Tex, false); }
	Img->SetColorAndOpacity(Tint);
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* CSlot = RootCanvas->AddChildToCanvas(Img);
	CSlot->SetPosition(Pos);
	CSlot->SetSize(Size);
	return Img;
}

UImage* UAoaHudWidget::AddImageUV(const TCHAR* TexName, const FVector2D& Pos, const FVector2D& Size, const FBox2d& UV)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadTex(TexName))
	{
		FSlateBrush Br;
		Br.SetResourceObject(Tex);
		Br.ImageSize = FVector2D(120.f, 656.f);
		Br.DrawAs = ESlateBrushDrawType::Image;
		Br.TintColor = FSlateColor(FLinearColor::White);
		Br.SetUVRegion(UV);
		Img->SetBrush(Br);
	}
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* CSlot = RootCanvas->AddChildToCanvas(Img);
	CSlot->SetPosition(Pos);
	CSlot->SetSize(Size);
	return Img;
}

UTextBlock* UAoaHudWidget::AddText(const FString& Text, const FVector2D& Pos, const FVector2D& Size, int32 FontSize, const FLinearColor& Color, bool bBold, bool bCenter)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Text));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? TEXT("Bold") : TEXT("Regular"), FontSize));
	T->SetJustification(bCenter ? ETextJustify::Center : ETextJustify::Left);
	T->SetAutoWrapText(false);
	T->SetShadowOffset(FVector2D(2.f, 2.f));
	T->SetShadowColorAndOpacity(KHudShadow);
	T->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* CSlot = RootCanvas->AddChildToCanvas(T);
	CSlot->SetPosition(Pos);
	CSlot->SetSize(Size);
	return T;
}

void UAoaHudWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaHudWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { return; }

	// Canvas 2560x1440 (mesmas dimensoes dos PNGs originais HD da HUD) escalado para o viewport.
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("HudScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::HitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("HudDesign"));
	Design->SetWidthOverride(2560.f);
	Design->SetHeightOverride(1440.f);
	Design->SetVisibility(ESlateVisibility::HitTestInvisible);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("HudCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::HitTestInvisible);
	Design->AddChild(RootCanvas);

	// ---------------- barra inferior original HD (2560x204)
	AddImage(TEXT("hud_bg_left"), FVector2D(0.f, 1236.f), FVector2D(1024.f, 204.f));
	AddImage(TEXT("hud_bg_center"), FVector2D(1024.f, 1236.f), FVector2D(512.f, 204.f));
	AddImage(TEXT("hud_bg_right"), FVector2D(1536.f, 1236.f), FVector2D(1024.f, 204.f));

	// ---------------- slots Q/W/E/R + 1..5 (originais HD)
	// UE-CP-121: Q=HP, W=MP, E=composto/SD, R=outra pocao; slots 1..5 = skill atribuida (setas/teclas 1..5)
	const TCHAR* KeyLeft[4] = { TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R") };
	PotionSlotIcons.Reset(); PotionSlotCounts.Reset();
	for (int32 i = 0; i < 4; ++i)
	{
		const FVector2D P(56.f + i * 130.f, 1264.f);
		AddImage(TEXT("hud_slot_frame"), P, FVector2D(120.f, 140.f));
		AddText(KeyLeft[i], P + FVector2D(8.f, 4.f), FVector2D(40.f, 30.f), 24, KHudGold, true, false);
		UImage* IconImg = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		IconImg->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* CS = RootCanvas->AddChildToCanvas(IconImg)) { CS->SetPosition(P + FVector2D(24.f, 36.f)); CS->SetSize(FVector2D(72.f, 72.f)); }
		PotionSlotIcons.Add(IconImg);
		UTextBlock* CountTxt = AddText(TEXT(""), P + FVector2D(4.f, 102.f), FVector2D(112.f, 30.f), 22, FLinearColor::White, true, true);
		PotionSlotCounts.Add(CountTxt);
	}

	const TCHAR* KeyNum[5] = { TEXT("1"), TEXT("2"), TEXT("3"), TEXT("4"), TEXT("5") };
	SkillSlotFrames.Reset(); SkillSlotLabels.Reset();
	for (int32 i = 0; i < 5; ++i)
	{
		const FVector2D P(866.f + i * 124.f, 1266.f);
		UImage* FrameImg = AddImage(i == 0 ? TEXT("hud_slot_frame_active") : TEXT("hud_slot_frame"), P, FVector2D(116.f, 136.f));
		SkillSlotFrames.Add(FrameImg);
		AddText(KeyNum[i], P + FVector2D(8.f, 4.f), FVector2D(40.f, 30.f), 24, KHudGold, true, false);
		UTextBlock* Label = AddText(TEXT("-"), P + FVector2D(6.f, 40.f), FVector2D(104.f, 86.f), 15, KHudText, true, true);
		if (Label) { Label->SetAutoWrapText(true); }
		SkillSlotLabels.Add(Label);
	}

	// ---------------- orbes de HP / MP (vidro vazio + liquido recortado por fracao)
	AddImage(TEXT("hud_orb_empty"), HpPos, HpSize);
	HpLiquid = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	HpLiquid->SetVisibility(ESlateVisibility::HitTestInvisible);
	HpLiquidSlot = RootCanvas->AddChildToCanvas(HpLiquid);
	HpLiquidSlot->SetPosition(HpPos); HpLiquidSlot->SetSize(HpSize);
	TexHpLiquid = LoadTex(TEXT("hud_orb_red_liquid"));

	AddImage(TEXT("hud_orb_empty"), MpPos, MpSize);
	MpLiquid = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	MpLiquid->SetVisibility(ESlateVisibility::HitTestInvisible);
	MpLiquidSlot = RootCanvas->AddChildToCanvas(MpLiquid);
	MpLiquidSlot->SetPosition(MpPos); MpLiquidSlot->SetSize(MpSize);
	TexMpLiquid = LoadTex(TEXT("hud_orb_blue_liquid"));

	// ---------------- barras SD / AG verticais
	AddImage(TEXT("hud_bar_empty"), SdPos, SdSize);
	SdLiquid = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	SdLiquid->SetVisibility(ESlateVisibility::HitTestInvisible);
	SdLiquidSlot = RootCanvas->AddChildToCanvas(SdLiquid);
	SdLiquidSlot->SetPosition(SdPos); SdLiquidSlot->SetSize(SdSize);
	TexSdLiquid = LoadTex(TEXT("hud_bar_sd_liquid"));

	AddImage(TEXT("hud_bar_empty"), AgPos, AgSize);
	AgLiquid = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	AgLiquid->SetVisibility(ESlateVisibility::HitTestInvisible);
	AgLiquidSlot = RootCanvas->AddChildToCanvas(AgLiquid);
	AgLiquidSlot->SetPosition(AgPos); AgLiquidSlot->SetSize(AgSize);
	TexAgLiquid = LoadTex(TEXT("hud_bar_ag_liquid"));

	// ---------------- botoes originais (tira de 4 estados: recorta o estado normal no topo)
	const TCHAR* BtnTex[5] = { TEXT("hud_button_inventory"), TEXT("hud_button_character"), TEXT("hud_button_menu"), TEXT("hud_button_friend"), TEXT("hud_button_itemshop") };
	for (int32 i = 0; i < 5; ++i)
	{
		AddImageUV(BtnTex[i], FVector2D(1784.f + i * 104.f, 1268.f), FVector2D(96.f, 131.f), FBox2d(FVector2D(0.0, 0.0), FVector2D(1.0, 0.25)));
	}

	// ---------------- barra de XP (fundo escuro + preenchimento original)
	AddImage(TEXT("hud_xp_normal"), ExpPos, ExpSize, FLinearColor(0.16f, 0.13f, 0.09f, 1.f));
	ExpFill = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	ExpFill->SetVisibility(ESlateVisibility::HitTestInvisible);
	ExpFillSlot = RootCanvas->AddChildToCanvas(ExpFill);
	ExpFillSlot->SetPosition(ExpPos); ExpFillSlot->SetSize(FVector2D(2.f, ExpSize.Y));
	TexExpFill = LoadTex(TEXT("hud_xp_normal"));

	// ---------------- localizacao (moldura original HD) + nome/nivel
	AddImage(TEXT("hud_bg_variant"), FVector2D(16.f, 12.f), FVector2D(620.f, 164.f));
	LocationText = AddText(TEXT("Lorencia  (132, 124)"), FVector2D(48.f, 62.f), FVector2D(560.f, 44.f), 34, KHudGold, true, false);
	ZoneText = AddText(TEXT(""), FVector2D(48.f, 110.f), FVector2D(560.f, 34.f), 22, FLinearColor(0.45f, 0.95f, 0.5f, 1.f), true, false);
	LevelText = AddText(TEXT("Nv 1"), FVector2D(64.f, 1384.f), FVector2D(300.f, 32.f), 24, KHudGold, true, false);

	// ---------------- painel de status em moldura original escura/opaca
	AddImage(TEXT("ui_dialog_frame"), FVector2D(1890.f, 16.f), FVector2D(654.f, 420.f));
	NameText = AddText(TEXT("AGE OF AETHER  |  Nv 1"), FVector2D(1936.f, 46.f), FVector2D(580.f, 38.f), 28, KHudGold, true, false);
	VitalsText = AddText(TEXT("HP 100/100   MP 60/60"), FVector2D(1936.f, 98.f), FVector2D(580.f, 34.f), 24, KHudText, true, false);
	StatsText = AddText(TEXT("ATQ 10   DEF 5   |   Ouro: 0"), FVector2D(1936.f, 142.f), FVector2D(580.f, 32.f), 22, KHudText, false, false);
	TargetText = AddText(TEXT("ALVO: (sem alvo)"), FVector2D(1936.f, 186.f), FVector2D(580.f, 32.f), 22, KHudText, true, false);
	CombatText = AddText(TEXT("ESTADO: PACIFICO"), FVector2D(1936.f, 230.f), FVector2D(580.f, 30.f), 18, KHudLabel, false, false);
	SkillsText = AddText(TEXT("Q Ataque | Botao direito Skill"), FVector2D(1936.f, 272.f), FVector2D(580.f, 30.f), 19, KHudLabel, false, false);
	// U10: evento/agenda ativa + resumo social dentro do painel opaco
	EventText = AddText(TEXT(""), FVector2D(1936.f, 304.f), FVector2D(588.f, 48.f), 15, KHudGold, true, false);
	EventText->SetAutoWrapText(true);
	SocialText = AddText(TEXT(""), FVector2D(1936.f, 356.f), FVector2D(588.f, 24.f), 14, KHudLabel, false, false);

	// UE-CP-102: emblema 8x8 da guilda (Mark[32] do 0x52/0x55) - moldura dourada + 64 celulas de 5 px
	EmblemFrame = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass(), TEXT("HudEmblemFrame"));
	EmblemFrame->SetBrushColor(FLinearColor(0.52f, 0.39f, 0.18f, 0.95f));
	EmblemFrame->SetVisibility(ESlateVisibility::HitTestInvisible);
	if (UCanvasPanelSlot* FS = RootCanvas->AddChildToCanvas(EmblemFrame)) { FS->SetPosition(FVector2D(1934.f, 382.f)); FS->SetSize(FVector2D(44.f, 44.f)); }
	EmblemCells.Reset();
	for (int32 i = 0; i < AoaGuildMark::PixelCount; ++i)
	{
		const int32 x = i % AoaGuildMark::GridSize, y = i / AoaGuildMark::GridSize;
		UImage* Cell = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
		Cell->SetColorAndOpacity(AoaGuildMark::PaletteColor(0));
		Cell->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* CS = RootCanvas->AddChildToCanvas(Cell)) { CS->SetPosition(FVector2D(1936.f + x * 5.f, 384.f + y * 5.f)); CS->SetSize(FVector2D(5.f, 5.f)); }
		EmblemCells.Add(Cell);
	}
	EmblemSummary = TEXT("visible=0 guild= mark=0000000000000000000000000000000000000000000000000000000000000000 painted=0 grid=8x8 cell=5");

	// U10: ultimas linhas de chat (canto inferior esquerdo, acima da barra da HUD)
	ChatText = AddText(TEXT(""), FVector2D(36.f, 990.f), FVector2D(1200.f, 200.f), 21, KHudText, false, false);
	ChatText->SetAutoWrapText(true);

	// numeros sobre os orbes
	HpOrbText = AddText(TEXT("100/100"), FVector2D(HpPos.X, HpPos.Y + HpSize.Y - 34.f), FVector2D(HpSize.X, 30.f), 24, KHudText, true, true);
	MpOrbText = AddText(TEXT("60/60"), FVector2D(MpPos.X, MpPos.Y + MpSize.Y - 34.f), FVector2D(MpSize.X, 30.f), 24, KHudText, true, true);

	// ---------------- mensagens (estilo chat do cliente original, sem fundo)
	ToastText = AddText(TEXT(""), FVector2D(36.f, 200.f), FVector2D(1500.f, 80.f), 30, KHudText, true, false);
	ToastText->SetAutoWrapText(true);
	ToastText->SetVisibility(ESlateVisibility::Collapsed);

	// UE-CP-119: botao "Voar Rapido" (5 velocidades; cada clique aumenta a velocidade de voo; visivel com as Asas de Dragao)
	FlightButton = AoaClientUi::AddButton(WidgetTree, RootCanvas, TEXT("Voar Rapido x1"), FVector2D(2060.f, 1110.f), FVector2D(360.f, 54.f), [this]() { ClickFlightButton(); }, TEXT("aba"), 18, KHudGold);
	if (FlightButton)
	{
		FlightButton->SetVisibility(ESlateVisibility::Collapsed);
		if (UButtonSlot* BS = Cast<UButtonSlot>(FlightButton->GetContentSlot())) { FlightButtonText = Cast<UTextBlock>(BS->Content); }
		FlightButtonSummary = TEXT("flight_button visible=0 label=Voar Rapido x1 level=0 speed=0 flying=0");
	}

	// UE-CP-121: pool de textos de dano flutuante (projetados do mundo no RefreshHud)
	FloatingTextPool.Reset();
	for (int32 i = 0; i < 24; ++i)
	{
		UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
		T->SetVisibility(ESlateVisibility::Collapsed);
		T->SetJustification(ETextJustify::Center);
		T->SetColorAndOpacity(FSlateColor(FLinearColor::White));
		if (UCanvasPanelSlot* CS = RootCanvas->AddChildToCanvas(T))
		{
			CS->SetPosition(FVector2D::ZeroVector); CS->SetSize(FVector2D(320.f, 48.f)); CS->SetZOrder(150);
		}
		FloatingTextPool.Add(T);
	}

	bBuilt = true;
}

void UAoaHudWidget::UpdateFloatingDamageTexts(AAoaCharacter* Char, double NowSeconds)
{
	if (!Char) { return; }
	const TArray<FAoaFloatingText>& Texts = Char->GetFloatingTexts();
	APlayerController* PC = Cast<APlayerController>(Char->GetController());
	FVector2D ViewportSize(1280.f, 720.f);
	if (GEngine && GEngine->GameViewport && GEngine->GameViewport->Viewport)
	{
		const FIntPoint Sz = GEngine->GameViewport->Viewport->GetSizeXY();
		if (Sz.X > 0 && Sz.Y > 0) { ViewportSize = FVector2D(Sz.X, Sz.Y); }
	}
	const FVector2D DesignScale(2560.f / ViewportSize.X, 1440.f / ViewportSize.Y);
	int32 Active = 0;
	FString LastText = TEXT("-");
	for (int32 i = 0; i < FloatingTextPool.Num(); ++i)
	{
		UTextBlock* T = FloatingTextPool[i];
		if (!T) { continue; }
		if (i >= Texts.Num() || !PC)
		{
			if (T->GetVisibility() != ESlateVisibility::Collapsed) { T->SetVisibility(ESlateVisibility::Collapsed); }
			continue;
		}
		const FAoaFloatingText& F = Texts[i];
		const float Dur = FMath::Max(0.05f, static_cast<float>(F.Duration));
		const float Progress = FMath::Clamp(static_cast<float>(NowSeconds - F.StartTime) / Dur, 0.f, 1.f);
		FVector2D ScreenPos;
		if (!PC->ProjectWorldLocationToScreen(F.WorldLoc, ScreenPos, true))
		{
			if (T->GetVisibility() != ESlateVisibility::Collapsed) { T->SetVisibility(ESlateVisibility::Collapsed); }
			continue;
		}
		// movimento estilo DamageTextObject do cliente original: burst direcional + arco curto + fade
		const float Seed = F.Seed;
		const float DirX = (FMath::Fmod(FMath::Abs(Seed) * 977.f, 1.f) < 0.5f) ? 1.f : -1.f;
		const float DirY = -0.45f - FMath::Fmod(FMath::Abs(Seed) * 331.f, 1.f) * 0.45f;
		const float Burst = 1.f - FMath::Pow(1.f - FMath::Clamp(Progress / 0.48f, 0.f, 1.f), 4.f);
		const float Coast = FMath::Pow(FMath::Clamp((Progress - 0.46f) / 0.54f, 0.f, 1.f), 3.f);
		const float Dist = (F.bCritical ? 62.f : 44.f) * Burst + (F.bCritical ? 12.f : 8.f) * Coast;
		const float ArcT = FMath::Clamp((Progress - 0.04f) / 0.8f, 0.f, 1.f);
		const float Arc = -FMath::Sin(ArcT * PI) * (F.bCritical ? 24.f : 16.f);
		const FVector2D Offset(DirX * Dist * 0.82f + DirX * 6.f, DirY * Dist + Arc);
		const FVector2D DesignPos(ScreenPos.X * DesignScale.X + Offset.X * 2.f, ScreenPos.Y * DesignScale.Y + Offset.Y * 2.f);
		float Scale = 1.f;
		if (Progress < 0.09f) { Scale = FMath::Lerp(F.bCritical ? 0.58f : 0.68f, F.bCritical ? 1.42f : 1.24f, FMath::Clamp(Progress / 0.09f, 0.f, 1.f)); }
		else if (Progress < 0.27f) { Scale = FMath::Lerp(F.bCritical ? 1.42f : 1.24f, F.bCritical ? 1.08f : 1.0f, (Progress - 0.09f) / 0.18f); }
		const float FadeStart = F.bCritical ? 0.82f : 0.79f;
		const float Opacity = 1.f - FMath::Clamp((Progress - FadeStart) / (1.f - FadeStart), 0.f, 1.f);
		const int32 FontSize = FMath::RoundToInt((F.bCritical ? 52.f : 38.f) * FMath::Clamp(Scale, 0.3f, 2.2f));
		FSlateFontInfo Font = T->GetFont();
		Font.Size = FontSize;
		T->SetFont(Font);
		T->SetText(FText::FromString(F.Text));
		T->SetColorAndOpacity(FSlateColor(FLinearColor(F.Color.R, F.Color.G, F.Color.B, Opacity)));
		if (UCanvasPanelSlot* CS = Cast<UCanvasPanelSlot>(T->Slot))
		{
			CS->SetPosition(DesignPos - FVector2D(160.f, 24.f));
		}
		if (T->GetVisibility() != ESlateVisibility::HitTestInvisible) { T->SetVisibility(ESlateVisibility::HitTestInvisible); }
		++Active;
		LastText = F.Text;
	}
	DamageTextSummary = FString::Printf(TEXT("floating pool=%d active=%d spawned=%d last=%s"), FloatingTextPool.Num(), Active, Char->GetFloatingTextSpawnedCount(), *LastText);
}

void UAoaHudWidget::UpdateLiquid(UImage* Liquid, UCanvasPanelSlot* InSlot, UTexture2D* Tex, const FVector2D& Pos, const FVector2D& Size, float Ratio)
{
	if (!Liquid || !InSlot) { return; }
	const float R = FMath::Clamp(Ratio, 0.f, 1.f);
	if (R <= 0.004f || !Tex)
	{
		Liquid->SetVisibility(ESlateVisibility::Hidden);
		return;
	}
	Liquid->SetVisibility(ESlateVisibility::HitTestInvisible);
	FSlateBrush Br;
	Br.SetResourceObject(Tex);
	Br.ImageSize = Size;
	Br.DrawAs = ESlateBrushDrawType::Image;
	Br.TintColor = FSlateColor(FLinearColor::White);
	Br.SetUVRegion(FBox2d(FVector2D(0.0, 1.0 - R), FVector2D(1.0, 1.0)));
	Liquid->SetBrush(Br);
	const float H = Size.Y * R;
	InSlot->SetPosition(FVector2D(Pos.X, Pos.Y + Size.Y - H));
	InSlot->SetSize(FVector2D(Size.X, H));
}

void UAoaHudWidget::UpdateEmblem(const UAoaSocialComponent* Soc)
{
	const bool bHasGuild = Soc && !Soc->GetGuildName().IsEmpty();
	TArray<uint8> Mark;
	if (Soc) { Mark = Soc->GetGuildMark(); }
	if (Mark.Num() < AoaGuildMark::ByteCount) { Mark.SetNumZeroed(AoaGuildMark::ByteCount); }
	const TArray<uint8> Pixels = AoaGuildMark::DecodePixels(Mark);
	const ESlateVisibility Vis = bHasGuild ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
	if (EmblemFrame) { EmblemFrame->SetVisibility(Vis); }
	for (int32 i = 0; i < EmblemCells.Num() && i < AoaGuildMark::PixelCount; ++i)
	{
		if (UImage* Cell = EmblemCells[i])
		{
			Cell->SetVisibility(Vis);
			Cell->SetColorAndOpacity(AoaGuildMark::PaletteColor(Pixels.IsValidIndex(i) ? Pixels[i] : 0));
		}
	}
	EmblemSummary = FString::Printf(TEXT("visible=%d guild=%s mark=%s painted=%d grid=8x8 cell=5"),
		bHasGuild ? 1 : 0, Soc ? *Soc->GetGuildName() : TEXT(""), *AoaGuildMark::BytesHex(Mark), bHasGuild ? AoaGuildMark::CountPainted(Pixels) : 0);
}

void UAoaHudWidget::RefreshHud(AAoaCharacter* Char, double NowSeconds)
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !Char || !RootCanvas) { return; }

	const UAoaAttributeComponent* Attr = Char->GetAttributes();
	const UAoaProgressionComponent* Prog = Char->GetProgression();
	const float HpRatio = Attr ? static_cast<float>(Attr->GetCurrentHP()) / FMath::Max(1, Attr->GetMaxHP()) : 0.f;
	const float MpRatio = Attr ? static_cast<float>(Attr->GetCurrentMana()) / FMath::Max(1, Attr->GetMaxMana()) : 0.f;
	const float XpRatio = Prog ? static_cast<float>(Prog->GetCurrentXP()) / FMath::Max(1, Prog->GetXPToNext()) : 0.f;

	UpdateLiquid(HpLiquid, HpLiquidSlot, TexHpLiquid, HpPos, HpSize, HpRatio);
	UpdateLiquid(MpLiquid, MpLiquidSlot, TexMpLiquid, MpPos, MpSize, MpRatio);
	UpdateLiquid(SdLiquid, SdLiquidSlot, TexSdLiquid, SdPos, SdSize, 1.0f);
	UpdateLiquid(AgLiquid, AgLiquidSlot, TexAgLiquid, AgPos, AgSize, FMath::Clamp(MpRatio * 0.5f + 0.5f, 0.f, 1.f));

	if (ExpFill && ExpFillSlot && TexExpFill)
	{
		FSlateBrush Br;
		Br.SetResourceObject(TexExpFill);
		Br.ImageSize = ExpSize;
		Br.DrawAs = ESlateBrushDrawType::Image;
		Br.TintColor = FSlateColor(FLinearColor::White);
		ExpFill->SetBrush(Br);
		ExpFillSlot->SetSize(FVector2D(FMath::Max(1.f, ExpSize.X * FMath::Clamp(XpRatio, 0.f, 1.f)), ExpSize.Y));
	}

	const FVector Pos = bHasPositionOverride ? PositionOverride : Char->GetActorLocation();
	const int32 Level = FMath::Max(1, Char->GetCharacterLevel());
	if (LocationText) { LocationText->SetText(FText::FromString(FAoaHudModel::FormatLocation(Pos))); }
	if (LevelText) { LevelText->SetText(FText::FromString(FString::Printf(TEXT("Nv %d    XP %d/%d"), Level, Prog ? Prog->GetCurrentXP() : 0, Prog ? Prog->GetXPToNext() : 100))); }
	if (NameText) { NameText->SetText(FText::FromString(FString::Printf(TEXT("AGE OF AETHER   |   Nv %d"), Level))); }
	if (VitalsText) { VitalsText->SetText(FText::FromString(FAoaHudModel::FormatVitals(Attr))); }
	if (StatsText)
	{
		const int32 Atk = Attr ? Attr->GetEffectiveAttack() : 0;
		const int32 Def = Attr ? Attr->GetEffectiveDefense() : 0;
		const int64 Gold = Char->GetWallet() ? Char->GetWallet()->GetBalance() : 0;
		StatsText->SetText(FText::FromString(FString::Printf(TEXT("ATQ %d   DEF %d   |   Ouro: %lld"), Atk, Def, Gold)));
	}
	if (TargetText) { TargetText->SetText(FText::FromString(FAoaHudModel::FormatTarget(Char->GetCurrentTarget() ? Char->GetCurrentTargetName() : FString(), Char->GetCurrentTargetHP(), Char->GetCurrentTargetMaxHP()))); }
	if (CombatText)
	{
		const FString State = FAoaHudModel::FormatCombatState(Char->IsInCombat(), Char->IsPlayerDead(), Char->GetRespawnRemaining(), Char->GetLastDamageDealt(), Char->GetLastDamageReceived());
		CombatText->SetText(FText::FromString(State));
	}
	if (HpOrbText && Attr) { HpOrbText->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Attr->GetCurrentHP(), Attr->GetMaxHP()))); }
	if (MpOrbText && Attr) { MpOrbText->SetText(FText::FromString(FString::Printf(TEXT("%d/%d"), Attr->GetCurrentMana(), Attr->GetMaxMana()))); }

	// U10: evento/agenda + social/chat no HUD (somente apresentacao do estado real)
	if (EventText)
	{
		if (UWorld* W = Char->GetWorld())
		{
			if (UAoaEventSubsystem* Ev = W->GetSubsystem<UAoaEventSubsystem>())
			{
				Ev->UpdateSchedule();
				FAoaEventState Act;
				FString Line = TEXT("EVENTO: nenhum evento (J)");
				if (Ev->GetActiveEvent(Act))
				{
					if (const FAoaEventDefinition* Def = Ev->FindDefinition(Act.EventId))
					{
						Line = FAoaHudModel::FormatEvent(Def->DisplayName, true, Act.bParticipant, Act.Kills, Def->ObjectiveKills, Act.EndTime - Ev->GetNowSeconds());
					}
				}
				else
				{
					const TArray<FAoaEventState> States = Ev->GetEventStates();
					const FAoaEventState* Next = nullptr;
					for (const FAoaEventState& S : States) { if (S.Phase == EAoaEventPhase::Scheduled && (!Next || S.StartTime < Next->StartTime)) { Next = &S; } }
					if (Next)
					{
						if (const FAoaEventDefinition* Def = Ev->FindDefinition(Next->EventId))
						{
							Line = FAoaHudModel::FormatEvent(Def->DisplayName, false, false, 0, Def->ObjectiveKills, Next->StartTime - Ev->GetNowSeconds());
						}
					}
				}
				EventText->SetText(FText::FromString(Line));
			}
		}
	}
	if (SocialText)
	{
		if (UAoaSocialComponent* Soc = Char->GetSocial())
		{
			SocialText->SetText(FText::FromString(FAoaHudModel::FormatSocial(Soc->GetPartyMembers().Num(), Soc->GetGuildName(), Soc->GetUnreadTotal())));
		}
	}
	if (ChatText)
	{
		ChatText->SetText(FText::FromString(Char->GetSocial() ? Char->GetSocial()->FormatRecentChat(5) : FString()));
	}
	UpdateEmblem(Char->GetSocial());

	// UE-CP-121: hotbar de pocoes (Q/W/E/R) + skills (1..5) + area segura/flutuacao + dano flutuante
	{
		static const TCHAR* PotionIconPaths[3] = {
			TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_pocao_hp.T_BS_Inv_Icones_Funcionais_pocao_hp"),
			TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_pocao_mp.T_BS_Inv_Icones_Funcionais_pocao_mp"),
			TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_pocao_ambar.T_BS_Inv_Icones_Funcionais_pocao_ambar") };
		FString PotSummary;
		static const TCHAR* SlotKeys[4] = { TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R") };
		for (int32 i = 0; i < PotionSlotCounts.Num() && i < 4; ++i)
		{
			FString IconName; const int32 N = Char->GetPotionSlotCountAndIcon(i, IconName);
			if (PotionSlotCounts[i]) { PotionSlotCounts[i]->SetText(FText::FromString(N > 0 ? FString::FromInt(N) : FString())); }
			if (PotionSlotIcons.IsValidIndex(i) && PotionSlotIcons[i])
			{
				const int32 Idx = (IconName == TEXT("hp")) ? 0 : (IconName == TEXT("mp") ? 1 : 2);
				UTexture2D* Tex = (N > 0) ? LoadObject<UTexture2D>(nullptr, PotionIconPaths[Idx]) : nullptr;
				PotionSlotIcons[i]->SetBrushFromTexture(Tex, false);
				PotionSlotIcons[i]->SetVisibility((N > 0 && Tex) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed);
			}
			PotSummary += FString::Printf(TEXT("%s=%d(%s) "), SlotKeys[i], N, *IconName);
		}
		PotionSlotSummary = PotSummary.TrimEnd();
		UTexture2D* FrameNormal = LoadTex(TEXT("hud_slot_frame"));
		UTexture2D* FrameActive = LoadTex(TEXT("hud_slot_frame_active"));
		FString SkillSummary;
		const int32 ActiveSlot = Char->GetActiveSkillSlot();
		for (int32 i = 0; i < 5; ++i)
		{
			if (SkillSlotFrames.IsValidIndex(i) && SkillSlotFrames[i])
			{
				UTexture2D* FT = (i == ActiveSlot) ? FrameActive : FrameNormal;
				if (FT) { SkillSlotFrames[i]->SetBrushFromTexture(FT, false); }
			}
			const FName Sid = Char->GetSkillSlot(i);
			const FAoaSkillDef* SDef = Sid.IsNone() ? nullptr : FAoaSkillRegistry::Find(Sid);
			FString Label = SDef ? SDef->DisplayName.ToString() : (Sid.IsNone() ? FString(TEXT("-")) : Sid.ToString());
			if (Label.Len() > 14) { Label = Label.Left(13) + TEXT("."); }
			if (SkillSlotLabels.IsValidIndex(i) && SkillSlotLabels[i]) { SkillSlotLabels[i]->SetText(FText::FromString(Label)); SkillSlotLabels[i]->SetColorAndOpacity(FSlateColor(i == ActiveSlot ? KHudGold : KHudText)); }
			SkillSummary += FString::Printf(TEXT("%d=%s%s "), i + 1, Sid.IsNone() ? TEXT("-") : *Sid.ToString(), i == ActiveSlot ? TEXT("*") : TEXT(""));
		}
		SkillSlotSummary = SkillSummary.TrimEnd();
	}
	if (SkillsText)
	{
		const FAoaSkillDef* SelDef = !Char->GetSelectedSkillId().IsNone() ? FAoaSkillRegistry::Find(Char->GetSelectedSkillId()) : nullptr;
		SkillsText->SetText(FText::FromString(FString::Printf(TEXT("Skill: %s | Botao direito usa | 1-5 troca slot (S atribui)"), SelDef ? *SelDef->DisplayName.ToString() : TEXT("Golpe Ardosiano"))));
	}
	if (ZoneText)
	{
		const bool bSafe = Char->IsInSafeZone();
		const bool bHover = Char->IsWingHoverMode();
		const FString Z = bSafe ? FString(TEXT("AREA SEGURA - caminhada normal")) : (bHover ? FString(TEXT("ZONA LIVRE - asas flutuando")) : FString(TEXT("ZONA LIVRE")));
		ZoneTextString = Z;
		ZoneText->SetText(FText::FromString(Z));
		ZoneText->SetColorAndOpacity(FSlateColor(bSafe ? FLinearColor(0.45f, 0.95f, 0.5f, 1.f) : (bHover ? FLinearColor(0.45f, 0.78f, 1.0f, 1.f) : FLinearColor(1.0f, 0.8f, 0.42f, 1.f))));
	}
	UpdateFloatingDamageTexts(Char, NowSeconds);
	HudGameplaySummary = FString::Printf(TEXT("potions[%s] skills[%s] dmg[%s] zone=%s"), *PotionSlotSummary, *SkillSlotSummary, *DamageTextSummary, *ZoneTextString);

	// UE-CP-119: botao "Voar Rapido" (estado real do voo das Asas de Dragao)
	LastChar = Char;
	if (FlightButton)
	{
		const bool bShowFlight = Char->IsFlightEnabled();
		const ESlateVisibility Vis = bShowFlight ? ESlateVisibility::Visible : ESlateVisibility::Collapsed;
		if (FlightButton->GetVisibility() != Vis) { FlightButton->SetVisibility(Vis); }
		const FString Label = FString::Printf(TEXT("Voar Rapido x%d"), Char->GetFlightSpeedLevel());
		if (FlightButtonText && FlightButtonText->GetText().ToString() != Label) { FlightButtonText->SetText(FText::FromString(Label)); }
		FlightButtonSummary = FString::Printf(TEXT("flight_button visible=%d label=%s level=%d speed=%.0f flying=%d"), bShowFlight ? 1 : 0, *Label, Char->GetFlightSpeedLevel(), Char->GetFlightSpeed(), Char->IsFlying() ? 1 : 0);
	}
}

void UAoaHudWidget::ShowToast(const FString& Message, bool bHighlight)
{
	if (!ToastText) { return; }
	ToastText->SetText(FText::FromString(Message));
	ToastText->SetColorAndOpacity(FSlateColor(bHighlight ? FLinearColor(1.f, 0.86f, 0.36f, 1.f) : KHudText));
	ToastText->SetVisibility(Message.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
}

void UAoaHudWidget::ClearToast()
{
	if (ToastText)
	{
		ToastText->SetText(FText::GetEmpty());
		ToastText->SetVisibility(ESlateVisibility::Collapsed);
	}
}

void UAoaHudWidget::SetPositionOverride(const FVector& Pos)
{
	bHasPositionOverride = true;
	PositionOverride = Pos;
}

bool UAoaHudWidget::ClickFlightButton()
{
	if (AAoaCharacter* C = LastChar.Get())
	{
		C->CycleFlightSpeedLevel();
		return true;
	}
	return false;
}

bool UAoaHudWidget::PressFlightButton()
{
	if (FlightButton && FlightButton->GetVisibility() == ESlateVisibility::Visible)
	{
		FlightButton->HandleClicked();
		return true;
	}
	return false;
}

bool UAoaHudWidget::IsPointerOverFlightButton() const
{
	if (!FlightButton || !FlightButton->IsInViewport() || FlightButton->GetVisibility() != ESlateVisibility::Visible) { return false; }
	if (!FSlateApplication::IsInitialized()) { return false; }
	const FVector2D MousePos = FSlateApplication::Get().GetCursorPos();
	return FlightButton->GetCachedGeometry().IsUnderLocation(MousePos);
}

bool UAoaHudWidget::IsAbsolutePositionOverFlightButton(const FVector2D& AbsPosition) const
{
	if (!FlightButton || !FlightButton->IsInViewport() || FlightButton->GetVisibility() != ESlateVisibility::Visible) { return false; }
	return FlightButton->GetCachedGeometry().IsUnderLocation(AbsPosition);
}

bool UAoaHudWidget::GetFlightButtonScreenCenter(FVector2D& OutViewportPos) const
{
	OutViewportPos = FVector2D::ZeroVector;
	if (!FlightButton || !FlightButton->IsInViewport()) { return false; }
	if (!GEngine || !GEngine->GameViewport) { return false; }
	TSharedPtr<SViewport> Vp = GEngine->GameViewport->GetGameViewportWidget();
	if (!Vp.IsValid()) { return false; }
	const FGeometry Geom = FlightButton->GetCachedGeometry();
	const FVector2D AbsCenter = Geom.LocalToAbsolute(Geom.GetLocalSize() * 0.5f);
	OutViewportPos = Vp->GetCachedGeometry().AbsoluteToLocal(AbsCenter);
	return true;
}
