#include "UI/AoaEventInstanceWidget.h"
#include "Character/AoaCharacter.h"
#include "Events/AoaEventInstanceLibrary.h"
#include "World/AoaEventPortalActor.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Input/Events.h"
#include "Input/Reply.h"
#include "Styling/CoreStyle.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace
{
	const FLinearColor KInstText(0.90f, 0.88f, 0.82f, 1.f);
	const FLinearColor KInstLabel(0.72f, 0.68f, 0.58f, 1.f);
	const FLinearColor KInstGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KInstOk(0.45f, 0.90f, 0.50f, 1.f);
	const FLinearColor KInstErr(1.0f, 0.62f, 0.28f, 1.f);

	FString Shorten(const FString& In, int32 MaxChars)
	{
		return In.Len() <= MaxChars ? In : In.Left(MaxChars - 3) + TEXT("...");
	}
}

UTexture2D* UAoaEventInstanceWidget::LoadArt(const TCHAR* AssetName)
{
	FString An(AssetName);
	FString Path;
	if (An.StartsWith(TEXT("HD:")))
	{
		const FString Name = FString::Printf(TEXT("T_HD_%s"), *An.RightChop(3));
		Path = FString::Printf(TEXT("/Game/AgeOfAether/UI/OriginalHD/%s.%s"), *Name, *Name);
	}
	else
	{
		Path = FString::Printf(TEXT("/Game/AgeOfAether/UI/BlackSteel/%s.%s"), AssetName, AssetName);
	}
	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path);
	if (Tex) { LoadedTextures.AddUnique(Tex); }
	return Tex;
}

UImage* UAoaEventInstanceWidget::MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size)
{
	UImage* Img = WidgetTree->ConstructWidget<UImage>(UImage::StaticClass());
	if (UTexture2D* Tex = LoadArt(AssetName)) { Img->SetBrushFromTexture(Tex, false); }
	Img->SetVisibility(ESlateVisibility::HitTestInvisible);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(Img);
	S->SetPosition(Pos); S->SetSize(Size);
	return Img;
}

UTextBlock* UAoaEventInstanceWidget::MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold)
{
	UTextBlock* T = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	T->SetText(FText::FromString(Text));
	T->SetColorAndOpacity(FSlateColor(Color));
	T->SetFont(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", FontSize));
	T->SetVisibility(ESlateVisibility::HitTestInvisible);
	T->SetShadowOffset(FVector2D(1.f, 1.f));
	T->SetShadowColorAndOpacity(FLinearColor(0.f, 0.f, 0.f, 0.85f));
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(T);
	S->SetPosition(Pos); S->SetSize(Size);
	return T;
}

UButton* UAoaEventInstanceWidget::MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size)
{
	UButton* B = WidgetTree->ConstructWidget<UButton>(UButton::StaticClass());
	UTexture2D* Normal = LoadArt(TEXT("HD:ui_btn_normal"));
	UTexture2D* Hover = LoadArt(TEXT("HD:ui_btn_hover"));
	UTexture2D* Pressed = LoadArt(TEXT("HD:ui_btn_pressed"));
	UTexture2D* Disabled = LoadArt(TEXT("HD:ui_btn_disabled"));
	auto MakeBrush = [&Size](UTexture2D* Tex) -> FSlateBrush
	{
		FSlateBrush Br;
		Br.SetResourceObject(Tex);
		Br.ImageSize = Size;
		Br.DrawAs = ESlateBrushDrawType::Image;
		return Br;
	};
	FButtonStyle Style;
	Style.SetNormal(MakeBrush(Normal));
	Style.SetHovered(MakeBrush(Hover));
	Style.SetPressed(MakeBrush(Pressed));
	Style.SetDisabled(MakeBrush(Disabled));
	Style.SetNormalPadding(FMargin(0.f));
	Style.SetPressedPadding(FMargin(1.f, 1.f));
	B->SetStyle(Style);
	B->SetBackgroundColor(FLinearColor::White);
	UTextBlock* Txt = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Txt->SetText(FText::FromString(Label));
	Txt->SetColorAndOpacity(FSlateColor(KInstText));
	Txt->SetFont(FCoreStyle::GetDefaultFontStyle("Bold", 10));
	Txt->SetJustification(ETextJustify::Center);
	B->AddChild(Txt);
	UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
	S->SetPosition(Pos); S->SetSize(Size);
	return B;
}

void UAoaEventInstanceWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { return; }

	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("RootScale"));
	Scale->SetStretch(EStretch::ScaleToFit);
	Scale->SetStretchDirection(EStretchDirection::DownOnly);
	Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;

	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("DesignSize"));
	Design->SetWidthOverride(DesignWidth);
	Design->SetHeightOverride(DesignHeight);
	Scale->AddChild(Design);

	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("RootCanvas"));
	Design->AddChild(RootCanvas);

	auto MakeOpaque = [this](const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color)
	{
		UBorder* B = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
		B->SetBrushColor(Color);
		B->SetVisibility(ESlateVisibility::HitTestInvisible);
		UCanvasPanelSlot* S = RootCanvas->AddChildToCanvas(B);
		S->SetPosition(Pos); S->SetSize(Size);
	};
	auto MakeBorderedPanel = [&MakeOpaque](const FVector2D& Pos, const FVector2D& Size)
	{
		MakeOpaque(Pos, Size, FLinearColor(0.52f, 0.39f, 0.18f, 1.f));
		MakeOpaque(Pos + FVector2D(3.f, 3.f), Size - FVector2D(6.f, 6.f), FLinearColor(0.045f, 0.040f, 0.034f, 1.f));
	};

	MakeOpaque(FVector2D(8.f, 8.f), FVector2D(1024.f, 704.f), FLinearColor(0.032f, 0.029f, 0.025f, 1.f));
	MakeArtImage(TEXT("HD:ui_dialog_frame"), FVector2D(0.f, 0.f), FVector2D(DesignWidth, DesignHeight));

	TitleText = MakeLabel(TEXT("INSTANCIAS DE EVENTO (38)"), FVector2D(40.f, 20.f), FVector2D(700.f, 38.f), KInstGold, 22, true);
	InfoText = MakeLabel(TEXT("7 templates: DS, BC, CC, Kalima, IT, DG, IG  |  Selecione uma instancia e clique em Entrar"), FVector2D(40.f, 60.f), FVector2D(960.f, 26.f), KInstLabel, 12);

	for (int32 i = 0; i < RowsPerPage; ++i)
	{
		const float X = 32.f;
		const float Y = 92.f + i * 88.f;
		const float W = 976.f;
		MakeBorderedPanel(FVector2D(X, Y), FVector2D(W, 82.f));
		RowNameTexts.Add(MakeLabel(TEXT("(sem instancia)"), FVector2D(X + 12.f, Y + 4.f), FVector2D(700.f, 24.f), KInstGold, 15, true));
		RowStateTexts.Add(MakeLabel(TEXT(""), FVector2D(X + 12.f, Y + 28.f), FVector2D(700.f, 22.f), KInstText, 12, true));
		UTextBlock* Desc = MakeLabel(TEXT(""), FVector2D(X + 12.f, Y + 52.f), FVector2D(720.f, 26.f), KInstLabel, 10);
		Desc->SetAutoWrapText(true);
		RowDescTexts.Add(Desc);
		UButton* EnterBtn = MakeArtButton(TEXT("Entrar"), FVector2D(X + 796.f, Y + 20.f), FVector2D(164.f, 42.f));
		switch (i)
		{
		case 0: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnEnterRow0); break;
		case 1: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnEnterRow1); break;
		case 2: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnEnterRow2); break;
		case 3: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnEnterRow3); break;
		case 4: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnEnterRow4); break;
		default: EnterBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnEnterRow5); break;
		}
		RowEnterButtons.Add(EnterBtn);
	}

	UButton* PrevBtn = MakeArtButton(TEXT("Anterior"), FVector2D(40.f, 634.f), FVector2D(150.f, 42.f));
	PrevBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnPrevClicked);
	UButton* NextBtn = MakeArtButton(TEXT("Proxima"), FVector2D(204.f, 634.f), FVector2D(150.f, 42.f));
	NextBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnNextClicked);
	PageText = MakeLabel(TEXT("Pagina 1/7"), FVector2D(378.f, 642.f), FVector2D(420.f, 28.f), KInstGold, 14, true);
	FeedbackText = MakeLabel(TEXT(""), FVector2D(40.f, 684.f), FVector2D(760.f, 24.f), KInstLabel, 12, true);
	UButton* CloseBtn = MakeArtButton(TEXT("Fechar (Esc)"), FVector2D(876.f, 634.f), FVector2D(130.f, 42.f));
	CloseBtn->OnClicked.AddDynamic(this, &UAoaEventInstanceWidget::OnCloseClicked);

	bBuilt = true;
}

void UAoaEventInstanceWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaEventInstanceWidget::NativePreConstruct()
{
	Super::NativePreConstruct();
	BuildTree();
	RefreshFromModel();
}

FReply UAoaEventInstanceWidget::NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent)
{
	const FKey Key = InKeyEvent.GetKey();
	if (Key == EKeys::Escape || Key == EKeys::N) { OnCloseRequested.Broadcast(); return FReply::Handled(); }
	if (Key == EKeys::Left) { PrevPage(); return FReply::Handled(); }
	if (Key == EKeys::Right) { NextPage(); return FReply::Handled(); }
	return Super::NativeOnKeyDown(InGeometry, InKeyEvent);
}

int32 UAoaEventInstanceWidget::GetPageCount() const
{
	const int32 Total = UAoaEventInstanceLibrary::GetInstanceCount();
	return FMath::Max(1, FMath::DivideAndRoundUp(Total, RowsPerPage));
}

void UAoaEventInstanceWidget::SetContext(AAoaCharacter* InOwner, AAoaEventPortalActor* InPortal)
{
	BuildTree();
	OwnerCharacter = InOwner;
	Portal = InPortal;
	Page = 0;
	if (InPortal)
	{
		const FName Tpl = InPortal->GetTemplateId();
		const TArray<FAoaEventInstanceDef>& All = UAoaEventInstanceLibrary::GetInstances();
		for (int32 i = 0; i < All.Num(); ++i)
		{
			if (All[i].TemplateId == Tpl) { Page = i / RowsPerPage; break; }
		}
	}
	RefreshFromModel();
}

void UAoaEventInstanceWidget::SetFeedback(bool bSuccess, const FString& Message)
{
	FeedbackString = FString::Printf(TEXT("%s: %s"), bSuccess ? TEXT("OK") : TEXT("Falha"), *Message);
	if (FeedbackText)
	{
		FeedbackText->SetText(FText::FromString(FeedbackString));
		FeedbackText->SetColorAndOpacity(FSlateColor(bSuccess ? KInstOk : KInstErr));
	}
}

void UAoaEventInstanceWidget::RefreshFromModel()
{
	if (!bBuilt) { BuildTree(); }
	if (!bBuilt || !RootCanvas) { return; }
	const TArray<FAoaEventInstanceDef>& All = UAoaEventInstanceLibrary::GetInstances();
	const int32 PageCount = GetPageCount();
	Page = FMath::Clamp(Page, 0, PageCount - 1);
	DisplayedIds.Reset();
	if (PageText) { PageText->SetText(FText::FromString(FString::Printf(TEXT("Pagina %d/%d  |  %d instancias  |  Setas esquerda/direita"), Page + 1, PageCount, All.Num()))); }
	if (InfoText)
	{
		if (Portal) { InfoText->SetText(FText::FromString(FString::Printf(TEXT("%s  |  %d instancias nesta familia  |  Selecione e clique em Entrar"), *Portal->GetPortalTitle(), Portal->GetFamilyInstances().Num()))); }
		else { InfoText->SetText(FText::FromString(TEXT("7 templates: DS, BC, CC, Kalima, IT, DG, IG  |  Selecione uma instancia e clique em Entrar"))); }
	}
	for (int32 Row = 0; Row < RowsPerPage; ++Row)
	{
		if (!RowNameTexts.IsValidIndex(Row)) { continue; }
		const int32 Idx = Page * RowsPerPage + Row;
		if (All.IsValidIndex(Idx))
		{
			const FAoaEventInstanceDef& D = All[Idx];
			DisplayedIds.Add(D.InstanceId);
			RowNameTexts[Row]->SetText(FText::FromString(FString::Printf(TEXT("%s  [%s]"), *D.DisplayName, *D.OriginalId)));
			RowStateTexts[Row]->SetText(FText::FromString(FString::Printf(TEXT("Nv.%d-%d  |  %s  |  %s  |  id=%s"), D.MinLevel, D.MaxLevel, *D.Biome, *D.TemplateId.ToString(), *D.InstanceId.ToString())));
			RowDescTexts[Row]->SetText(FText::FromString(Shorten(FString::Printf(TEXT("%s  |  %s"), *D.RewardNote, *D.AccessNote), 118)));
			RowEnterButtons[Row]->SetVisibility(ESlateVisibility::Visible);
		}
		else
		{
			RowNameTexts[Row]->SetText(FText::FromString(TEXT("(sem instancia nesta pagina)")));
			RowStateTexts[Row]->SetText(FText::GetEmpty());
			RowDescTexts[Row]->SetText(FText::GetEmpty());
			RowEnterButtons[Row]->SetVisibility(ESlateVisibility::Hidden);
		}
	}
}

bool UAoaEventInstanceWidget::VerifyLayoutWithinBounds(FString& OutViolation) const
{
	OutViolation.Empty();
	if (!RootCanvas) { OutViolation = TEXT("RootCanvas ausente"); return false; }
	for (UWidget* Child : RootCanvas->GetAllChildren())
	{
		if (!Child) { continue; }
		if (const UCanvasPanelSlot* PanelSlot = Cast<UCanvasPanelSlot>(Child->Slot))
		{
			if (PanelSlot->GetAutoSize()) { continue; }
			const FVector2D P = PanelSlot->GetPosition();
			const FVector2D S = PanelSlot->GetSize();
			if (P.X < -0.5f || P.Y < -0.5f || P.X + S.X > DesignWidth + 0.5f || P.Y + S.Y > DesignHeight + 0.5f)
			{
				OutViolation = FString::Printf(TEXT("%s fora do design: pos(%.0f,%.0f) size(%.0f,%.0f)"), *Child->GetName(), P.X, P.Y, S.X, S.Y);
				return false;
			}
		}
	}
	return true;
}

void UAoaEventInstanceWidget::NextPage()
{
	const int32 PageCount = GetPageCount();
	Page = (Page + 1) % PageCount;
	RefreshFromModel();
}

void UAoaEventInstanceWidget::PrevPage()
{
	const int32 PageCount = GetPageCount();
	Page = (Page + PageCount - 1) % PageCount;
	RefreshFromModel();
}

void UAoaEventInstanceWidget::EnterInstance(FName InstanceId)
{
	const FAoaEventInstanceDef* Inst = UAoaEventInstanceLibrary::FindInstance(InstanceId);
	if (!Inst) { SetFeedback(false, TEXT("instancia desconhecida")); return; }
	AAoaEventPortalActor* UsePortal = Portal.Get();
	if (UsePortal && UsePortal->GetTemplateId() != Inst->TemplateId) { UsePortal = nullptr; }
	if (!UsePortal && OwnerCharacter && OwnerCharacter->GetWorld())
	{
		for (TActorIterator<AAoaEventPortalActor> It(OwnerCharacter->GetWorld()); It; ++It)
		{
			if (IsValid(*It) && It->GetTemplateId() == Inst->TemplateId) { UsePortal = *It; break; }
		}
	}
	FString Why;
	const bool bOk = UsePortal
		? UsePortal->TravelToInstance(OwnerCharacter, InstanceId, Why)
		: AAoaEventPortalActor::TravelStatic(OwnerCharacter ? static_cast<UObject*>(OwnerCharacter) : static_cast<UObject*>(GetWorld()), OwnerCharacter, InstanceId, Why);
	SetFeedback(bOk, bOk ? FString::Printf(TEXT("Viajando para %s..."), *Inst->DisplayName) : Why);
}

void UAoaEventInstanceWidget::EnterRow(int32 RowIndex)
{
	if (!DisplayedIds.IsValidIndex(RowIndex)) { SetFeedback(false, TEXT("nenhuma instancia nesta linha")); return; }
	EnterInstance(DisplayedIds[RowIndex]);
}

void UAoaEventInstanceWidget::OnEnterRow0() { EnterRow(0); }
void UAoaEventInstanceWidget::OnEnterRow1() { EnterRow(1); }
void UAoaEventInstanceWidget::OnEnterRow2() { EnterRow(2); }
void UAoaEventInstanceWidget::OnEnterRow3() { EnterRow(3); }
void UAoaEventInstanceWidget::OnEnterRow4() { EnterRow(4); }
void UAoaEventInstanceWidget::OnEnterRow5() { EnterRow(5); }
void UAoaEventInstanceWidget::OnPrevClicked() { PrevPage(); }
void UAoaEventInstanceWidget::OnNextClicked() { NextPage(); }
void UAoaEventInstanceWidget::OnCloseClicked() { OnCloseRequested.Broadcast(); }
