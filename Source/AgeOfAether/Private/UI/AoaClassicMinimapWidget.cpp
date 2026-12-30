#include "UI/AoaClassicMinimapWidget.h"
#include "UI/AoaClientUiStyle.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaEnemyActor.h"
#include "Economy/AoaMerchantActor.h"
#include "World/AoaArenaPortalActor.h"
#include "World/AoaOriginalMapLibrary.h"

#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Dom/JsonObject.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	const FLinearColor KMmGold(0.97f, 0.82f, 0.48f, 1.f);
	const FLinearColor KMmText(0.93f, 0.90f, 0.84f, 1.f);
	const FLinearColor KMmBg(0.02f, 0.025f, 0.035f, 0.88f);
	const FLinearColor KMmBorder(0.55f, 0.43f, 0.20f, 0.95f);
	const FLinearColor KMmEnemy(0.95f, 0.25f, 0.22f, 1.f);
	const FLinearColor KMmNpc(0.35f, 0.92f, 0.52f, 1.f);
	const FLinearColor KMmPortal(0.72f, 0.42f, 1.0f, 1.f);
	const FLinearColor KMmPlayer(1.0f, 0.85f, 0.30f, 1.f);
	const float KMmX = 14.f, KMmY = 84.f;

	TSharedPtr<FJsonObject> MmReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	bool MmBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}

	double MmNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}
}

void UAoaClassicMinimapWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	BuildTree();
}

void UAoaClassicMinimapWidget::BuildTree()
{
	if (bBuilt) { return; }
	if (!WidgetTree) { WidgetTree = NewObject<UWidgetTree>(this, TEXT("WidgetTree")); }
	if (!WidgetTree || WidgetTree->RootWidget) { bBuilt = true; return; }
	UScaleBox* Scale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("MmScale"));
	Scale->SetStretch(EStretch::ScaleToFit); Scale->SetStretchDirection(EStretchDirection::DownOnly); Scale->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	WidgetTree->RootWidget = Scale;
	USizeBox* Design = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("MmDesign"));
	Design->SetWidthOverride(2560.f); Design->SetHeightOverride(1440.f); Scale->AddChild(Design);
	UScaleBox* InnerScale = WidgetTree->ConstructWidget<UScaleBox>(UScaleBox::StaticClass(), TEXT("InnerScale"));
	InnerScale->SetStretch(EStretch::ScaleToFill); InnerScale->SetStretchDirection(EStretchDirection::Both); Design->AddChild(InnerScale);
	USizeBox* InnerDesign = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass(), TEXT("InnerDesign"));
	InnerDesign->SetWidthOverride(DesignWidth); InnerDesign->SetHeightOverride(DesignHeight); InnerScale->AddChild(InnerDesign);
	RootCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MmCanvas"));
	RootCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible); InnerDesign->AddChild(RootCanvas);
	DynamicCanvas = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("MmDynamic"));
	DynamicCanvas->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	if (UCanvasPanelSlot* DS = RootCanvas->AddChildToCanvas(DynamicCanvas)) { DS->SetPosition(FVector2D::ZeroVector); DS->SetSize(FVector2D(DesignWidth, DesignHeight)); }
	RegionText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT("Minimapa"), FVector2D(KMmX, KMmY + Size + 4.f), FVector2D(Size, 16.f), KMmGold, 9, true, ETextJustify::Center);
	CoordText = AoaClientUi::AddText(WidgetTree, RootCanvas, TEXT(""), FVector2D(KMmX, KMmY + Size + 20.f), FVector2D(Size, 14.f), KMmText, 8, false, ETextJustify::Center);
	bBuilt = true;
}

void UAoaClassicMinimapWidget::SetContext(AAoaCharacter* InOwner)
{
	OwnerCharacter = InOwner;
	if (!bBuilt) { BuildTree(); }
	ReloadConfig();
	RefreshNow();
}

void UAoaClassicMinimapWidget::ReloadConfig()
{
	bConfigEnabled = true;
	Size = 190;
	Range = 7000;
	bShowEnemies = true;
	bShowNpcs = true;
	bShowPortals = true;
	bUseTexture = true;
	bShowGrid = true;
	TextureOpacity = 1.0f;
	UpdateInterval = 0.2f;
	if (const TSharedPtr<FJsonObject> Root = MmReadJson(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"))))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("minimap"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> M = V->AsObject();
			bConfigEnabled = MmBool(M, TEXT("enabled"), true);
			Size = FMath::Clamp(static_cast<int32>(MmNum(M, TEXT("size"), 190.0)), 120, 320);
			Range = FMath::Clamp(static_cast<int32>(MmNum(M, TEXT("range"), 7000.0)), 1000, 30000);
			bShowEnemies = MmBool(M, TEXT("show_enemies"), true);
			bShowNpcs = MmBool(M, TEXT("show_npcs"), true);
			bShowPortals = MmBool(M, TEXT("show_portals"), true);
			bUseTexture = MmBool(M, TEXT("use_texture"), true);
			bShowGrid = MmBool(M, TEXT("show_grid"), true);
			TextureOpacity = static_cast<float>(FMath::Clamp(MmNum(M, TEXT("texture_opacity"), 1.0), 0.0, 1.0));
			UpdateInterval = static_cast<float>(FMath::Clamp(MmNum(M, TEXT("update_interval"), 0.2), 0.1, 2.0));
		}
	}
}

FString UAoaClassicMinimapWidget::GetMapTextureName(int32 MuMap) const
{
	switch (MuMap)
	{
	case 0: return TEXT("T_LOR_mini_map");
	case 1: return TEXT("T_DGN_mini_map");
	case 2: return TEXT("T_DEV_mini_map");
	case 3: return TEXT("T_NOR_mini_map");
	case 8: return TEXT("T_TAR_mini_map");
	default: return FString();
	}
}

UTexture2D* UAoaClassicMinimapWidget::LoadMapTexture(int32 MuMap)
{
	if (const TObjectPtr<UTexture2D>* Found = MapTextures.Find(MuMap)) { return *Found; }
	const FString Name = GetMapTextureName(MuMap);
	if (Name.IsEmpty()) { return nullptr; }
	const TCHAR* Folder = nullptr;
	switch (MuMap)
	{
	case 0: Folder = TEXT("Lorencia"); break;
	case 1: Folder = TEXT("Dungeon"); break;
	case 2: Folder = TEXT("Devias"); break;
	case 3: Folder = TEXT("Noria"); break;
	case 8: Folder = TEXT("Tarkan"); break;
	default: return nullptr;
	}
	// UE-CP-103: textura real mini_map do mundo original ja preservada no projeto (Content/AgeOfAether/World/...)
	const FString Path = FString::Printf(TEXT("/Game/AgeOfAether/World/%s/Textures/%s.%s"), Folder, *Name, *Name);
	UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *Path);
	if (Tex) { MapTextures.Add(MuMap, Tex); }
	return Tex;
}

void UAoaClassicMinimapWidget::DevSetUseTexture(bool bEnabled)
{
	bUseTexture = bEnabled;
	RefreshNow();
}

void UAoaClassicMinimapWidget::DevSetShowGrid(bool bEnabled)
{
	bShowGrid = bEnabled;
	RefreshNow();
}

void UAoaClassicMinimapWidget::DevSetRange(int32 NewRange)
{
	Range = FMath::Clamp(NewRange, 1000, 30000);
	RefreshNow();
}

void UAoaClassicMinimapWidget::DevSetSize(int32 NewSize)
{
	Size = FMath::Clamp(NewSize, 120, 320);
	RefreshNow();
}

void UAoaClassicMinimapWidget::DevReloadConfig()
{
	ReloadConfig();
	RefreshNow();
}

void UAoaClassicMinimapWidget::NativeTick(const FGeometry& InGeometry, float InDeltaTime)
{
	Super::NativeTick(InGeometry, InDeltaTime);
	TickAccum += InDeltaTime;
	if (TickAccum >= UpdateInterval)
	{
		TickAccum = 0.f;
		RefreshNow();
	}
}

void UAoaClassicMinimapWidget::RefreshNow()
{
	if (!bBuilt) { BuildTree(); }
	DrawRadar();
}

void UAoaClassicMinimapWidget::DrawRadar()
{
	if (!DynamicCanvas) { return; }
	DynamicCanvas->ClearChildren();
	if (!OwnerCharacter || !bConfigEnabled) { SummaryString = TEXT("minimap=disabled"); return; }
	UWorld* W = OwnerCharacter->GetWorld();
	if (!W) { return; }
	const FVector PLoc = OwnerCharacter->GetActorLocation();
	const float FSize = static_cast<float>(Size);
	const float Half = FSize * 0.5f;

	// UE-CP-103: mapa MU atual + textura real mini_map do mundo (recortada por UV conforme posicao/alcance)
	const int32 MuMapNow = UAoaOriginalMapLibrary::FindMapAtWorld(PLoc);
	FVector MapCenter = FVector::ZeroVector; FString MapCenterName;
	const bool bHasMapCenter = MuMapNow >= 0 && UAoaOriginalMapLibrary::GetOriginalMapCenter(MuMapNow, MapCenter, MapCenterName);

	// moldura e fundo
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KMmX - 3.f, KMmY - 3.f), FVector2D(FSize + 6.f, FSize + 6.f), KMmBorder);
	AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KMmX, KMmY), FVector2D(FSize, FSize), KMmBg);

	UTexture2D* MapTex = (bUseTexture && bHasMapCenter) ? LoadMapTexture(MuMapNow) : nullptr;
	FString TexName; int32 TexW = 0, TexH = 0; bool bTexShown = false;
	float U0 = 0.f, V0 = 0.f, U1 = 0.f, V1 = 0.f;
	if (MapTex)
	{
		TexName = GetMapTextureName(MuMapNow);
		TexW = MapTex->GetSizeX(); TexH = MapTex->GetSizeY();
		const float Span = 256.f * 100.f; // 256 tiles MU x 100 unidades por tile (MuTileToWorld)
		const float MapMinX = MapCenter.X - Span * 0.5f, MapMaxX = MapCenter.X + Span * 0.5f;
		const float MapMinY = MapCenter.Y - Span * 0.5f, MapMaxY = MapCenter.Y + Span * 0.5f;
		const float RangeF = static_cast<float>(FMath::Max(1, Range));
		const float ViewMinX = PLoc.X - RangeF, ViewMaxX = PLoc.X + RangeF;
		const float ViewMinY = PLoc.Y - RangeF, ViewMaxY = PLoc.Y + RangeF;
		const float WX0 = FMath::Max(ViewMinX, MapMinX), WX1 = FMath::Min(ViewMaxX, MapMaxX);
		const float WY0 = FMath::Max(ViewMinY, MapMinY), WY1 = FMath::Min(ViewMaxY, MapMaxY);
		if (WX1 > WX0 && WY1 > WY0)
		{
			const float SX = KMmX + ((WX0 - ViewMinX) / (2.f * RangeF)) * FSize;
			const float SY = KMmY + ((ViewMaxY - WY1) / (2.f * RangeF)) * FSize;
			const float SW = ((WX1 - WX0) / (2.f * RangeF)) * FSize;
			const float SH = ((WY1 - WY0) / (2.f * RangeF)) * FSize;
			U0 = (WX0 - MapMinX) / Span; U1 = (WX1 - MapMinX) / Span;
			V0 = (MapMaxY - WY1) / Span; V1 = (MapMaxY - WY0) / Span;
			const FLinearColor Tint(1.f, 1.f, 1.f, TextureOpacity);
			UImage* Img = AoaClientUi::AddImage(WidgetTree, DynamicCanvas, MapTex, FVector2D(SX, SY), FVector2D(SW, SH), Tint);
			if (Img)
			{
				Img->SetBrush(AoaClientUi::MakeBrush(MapTex, FVector2D(SW, SH), Tint, true, FBox2d(FVector2D(U0, V0), FVector2D(U1, V1))));
				bTexShown = true;
			}
		}
	}

	// grade (4x4) e cruz central (configuravel: show_grid)
	if (bShowGrid)
	{
		for (int32 i = 1; i < 4; ++i)
		{
			const float O = static_cast<float>(i) * FSize * 0.25f;
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KMmX + O, KMmY), FVector2D(1.f, FSize), FLinearColor(0.22f, 0.22f, 0.28f, 0.38f));
			AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KMmX, KMmY + O), FVector2D(FSize, 1.f), FLinearColor(0.22f, 0.22f, 0.28f, 0.38f));
		}
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KMmX + Half, KMmY), FVector2D(1.f, FSize), FLinearColor(0.30f, 0.28f, 0.20f, 0.45f));
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, FVector2D(KMmX, KMmY + Half), FVector2D(FSize, 1.f), FLinearColor(0.30f, 0.28f, 0.20f, 0.45f));
	}

	const float Scale = Half / static_cast<float>(FMath::Max(1, Range));
	const float BaseX = KMmX, BaseY = KMmY;
	auto ToMap = [PLoc, BaseX, BaseY, Half, Scale](const FVector& WorldLoc, FVector2D& OutPos) -> bool
	{
		const float DX = (WorldLoc.X - PLoc.X) * Scale;
		// UE-CP-103: norte (+Y mundo) para cima, coerente com o UV da textura mini_map
		const float DY = -(WorldLoc.Y - PLoc.Y) * Scale;
		if (FMath::Abs(DX) > Half - 2.f || FMath::Abs(DY) > Half - 2.f) { return false; }
		OutPos = FVector2D(BaseX + Half + DX, BaseY + Half + DY);
		return true;
	};
	auto DrawDot = [this](const FVector2D& Pos, const FLinearColor& Color, float DotSize)
	{
		AoaClientUi::AddRect(WidgetTree, DynamicCanvas, Pos - FVector2D(DotSize * 0.5f, DotSize * 0.5f), FVector2D(DotSize, DotSize), Color);
	};

	int32 EnemyCount = 0, NpcCount = 0, PortalCount = 0;
	if (bShowEnemies)
	{
		for (TActorIterator<AAoaEnemyActor> It(W); It; ++It)
		{
			AAoaEnemyActor* E = *It;
			if (!IsValid(E) || E->IsDead()) { continue; }
			FVector2D Pos;
			if (ToMap(E->GetActorLocation(), Pos)) { DrawDot(Pos, KMmEnemy, 4.f); ++EnemyCount; }
		}
	}
	if (bShowNpcs)
	{
		for (TActorIterator<AAoaMerchantActor> It(W); It; ++It)
		{
			AAoaMerchantActor* M = *It;
			if (!IsValid(M)) { continue; }
			FVector2D Pos;
			if (ToMap(M->GetActorLocation(), Pos)) { DrawDot(Pos, KMmNpc, 5.f); ++NpcCount; }
		}
	}
	if (bShowPortals)
	{
		for (TActorIterator<AAoaArenaPortalActor> It(W); It; ++It)
		{
			AAoaArenaPortalActor* P = *It;
			if (!IsValid(P)) { continue; }
			FVector2D Pos;
			if (ToMap(P->GetActorLocation(), Pos)) { DrawDot(Pos, KMmPortal, 6.f); ++PortalCount; }
		}
	}
	// jogador no centro
	DrawDot(FVector2D(KMmX + Half, KMmY + Half), KMmPlayer, 7.f);

	// regiao / tile MU
	const int32 MuMap = MuMapNow;
	FString Region = TEXT("Fora do mapa original");
	int32 MuX = 0, MuY = 0;
	if (MuMap >= 0)
	{
		FVector Center; FString MapName;
		if (UAoaOriginalMapLibrary::GetOriginalMapCenter(MuMap, Center, MapName)) { Region = FString::Printf(TEXT("%s (mapa %d)"), *MapName, MuMap); }
		UAoaOriginalMapLibrary::WorldToMuTile(MuMap, PLoc, MuX, MuY);
	}
	if (RegionText) { RegionText->SetText(FText::FromString(Region)); }
	if (CoordText) { CoordText->SetText(FText::FromString(FString::Printf(TEXT("MU %d,%d  |  X %d Y %d  (alcance %d)"), MuX, MuY, static_cast<int32>(FMath::RoundToInt(PLoc.X)), static_cast<int32>(FMath::RoundToInt(PLoc.Y)), Range))); }
	LastEnemies = EnemyCount; LastNpcs = NpcCount; LastPortals = PortalCount; LastRegion = Region;
	SummaryString = FString::Printf(TEXT("enabled=1 size=%d range=%d pos=(%d,%d) region=%s tile=%d,%d enemies=%d npcs=%d portals=%d flags=enemies:%d npcs:%d portals:%d map=%d texture=%s textureSize=%dx%d textureShown=%d uv=(%.4f,%.4f,%.4f,%.4f) useTexture=%d grid=%d opacity=%.2f"),
		Size, Range, static_cast<int32>(FMath::RoundToInt(KMmX)), static_cast<int32>(FMath::RoundToInt(KMmY)), *Region, MuX, MuY, EnemyCount, NpcCount, PortalCount,
		bShowEnemies ? 1 : 0, bShowNpcs ? 1 : 0, bShowPortals ? 1 : 0,
		MuMap, TexName.IsEmpty() ? TEXT("none") : *TexName, TexW, TexH, bTexShown ? 1 : 0, U0, V0, U1, V1, bUseTexture ? 1 : 0, bShowGrid ? 1 : 0, TextureOpacity);
}
