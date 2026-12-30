#include "UI/AoaItemPreviewUi.h"
#include "UI/AoaPreviewSlotButton.h"

#include "Blueprint/WidgetTree.h"
#include "Components/Image.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Styling/SlateBrush.h"
#include "Styling/SlateTypes.h"

namespace AoaPreviewUi
{
	FAoaItemPreviewKey MakeKey(const FAoaItemDefinition& Def, int32 AspectW, int32 AspectH)
	{
		FAoaItemPreviewKey Key;
		Key.DefinitionId = Def.DefinitionId;
		Key.EnhancementLevel = Def.PreviewEnhancementLevel;
		Key.RarityTier = Def.PreviewRarityTier;
		Key.AspectWidth = FMath::Max(1, AspectW);
		Key.AspectHeight = FMath::Max(1, AspectH);
		return Key;
	}

	void Release(FAoaPreviewBinding& Binding, UAoaItemPreviewSubsystem* Sub)
	{
		if (Binding.bPinned && Sub)
		{
			Sub->ReleasePreview(Binding.Key);
		}
		Binding = FAoaPreviewBinding();
	}

	bool BindFallback(UImage* Image, const FAoaItemDefinition& Def)
	{
		if (!Image) { return false; }
		UTexture2D* Icon = Def.IconTexture.IsEmpty() ? nullptr : LoadObject<UTexture2D>(nullptr, *Def.IconTexture);
		if (Icon)
		{
			Image->SetBrushFromTexture(Icon, false);
			Image->SetColorAndOpacity(FLinearColor::White);
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			return true;
		}
		Image->SetVisibility(ESlateVisibility::Collapsed);
		return false;
	}

	bool Bind(UImage* Image, const FAoaItemDefinition& Def, int32 AspectW, int32 AspectH, UAoaItemPreviewSubsystem* Sub, UObject* MidOuter, TArray<TObjectPtr<UMaterialInstanceDynamic>>& Keep, FAoaPreviewBinding& OutBinding)
	{
		if (Image) { Image->SetVisibility(ESlateVisibility::HitTestInvisible); }
		if (Sub)
		{
			const FAoaItemPreviewKey Key = MakeKey(Def, AspectW, AspectH);
			UTextureRenderTarget2D* RT = Sub->AcquirePreview(Key);
			if (RT)
			{
				UMaterialInstanceDynamic* MID = Sub->CreatePreviewMaterial(MidOuter, RT);
				if (MID)
				{
					Keep.Add(MID);
					OutBinding = FAoaPreviewBinding();
					OutBinding.Key = Key;
					OutBinding.StaticRT = RT;
					OutBinding.StaticMID = MID;
					OutBinding.bPinned = true;
					OutBinding.bHas3D = true;
					ShowStatic(Image, OutBinding);
					return true;
				}
				Sub->ReleasePreview(Key);
			}
		}
		OutBinding = FAoaPreviewBinding();
		BindFallback(Image, Def);
		return false;
	}

	bool ShowStatic(UImage* Image, const FAoaPreviewBinding& Binding)
	{
		if (!Image) { return false; }
		if (UMaterialInstanceDynamic* MID = Binding.StaticMID.Get())
		{
			FSlateBrush Br;
			Br.SetResourceObject(MID);
			Br.DrawAs = ESlateBrushDrawType::Image;
			Br.ImageSize = FVector2D(64.f, 64.f);
			Br.TintColor = FSlateColor(FLinearColor::White);
			Image->SetBrush(Br);
			Image->SetColorAndOpacity(FLinearColor::White);
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			return true;
		}
		return false;
	}

	bool ShowDynamic(UImage* Image, const FAoaPreviewBinding& Binding, UAoaItemPreviewSubsystem* Sub)
	{
		if (!Image || !Sub || !Binding.bHas3D) { return false; }
		if (UMaterialInstanceDynamic* Dyn = Sub->GetDynamicMaterial())
		{
			FSlateBrush Br;
			Br.SetResourceObject(Dyn);
			Br.DrawAs = ESlateBrushDrawType::Image;
			Br.ImageSize = FVector2D(64.f, 64.f);
			Br.TintColor = FSlateColor(FLinearColor::White);
			Image->SetBrush(Br);
			Image->SetColorAndOpacity(FLinearColor::White);
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			return true;
		}
		return false;
	}

	bool UpdateAfterHover(UImage* Image, const FAoaPreviewBinding& Binding, UAoaItemPreviewSubsystem* Sub, bool& bShowingDynamic)
	{
		if (!bShowingDynamic) { return false; }
		if (!Sub || !Sub->IsDynamicActiveForKey(Binding.Key))
		{
			ShowStatic(Image, Binding);
			bShowingDynamic = false;
			return true;
		}
		return false;
	}

	UAoaPreviewSlotButton* MakeTransparentButton(UWidgetTree* Tree, const FVector2D& Size)
	{
		if (!Tree) { return nullptr; }
		UAoaPreviewSlotButton* B = Tree->ConstructWidget<UAoaPreviewSlotButton>(UAoaPreviewSlotButton::StaticClass());
		if (!B) { return nullptr; }
		FSlateBrush Empty;
		Empty.DrawAs = ESlateBrushDrawType::NoDrawType;
		FButtonStyle Style;
		Style.SetNormal(Empty);
		Style.SetHovered(Empty);
		Style.SetPressed(Empty);
		Style.SetDisabled(Empty);
		Style.SetNormalPadding(FMargin(0.f));
		Style.SetPressedPadding(FMargin(0.f));
		B->SetStyle(Style);
		B->SetBackgroundColor(FLinearColor(1.f, 1.f, 1.f, 0.f));
		B->SetVisibility(ESlateVisibility::Visible);
		return B;
	}
}
