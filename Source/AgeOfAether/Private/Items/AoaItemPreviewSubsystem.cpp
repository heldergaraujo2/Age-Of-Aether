#include "Items/AoaItemPreviewSubsystem.h"
#include "Items/AoaInventoryComponent.h"

#include "Animation/AnimSequence.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "CoreGlobals.h"
#include "RenderingThread.h"
#include "Stats/Stats.h"

namespace
{
	const TCHAR* const PreviewMaterialPath = TEXT("/Game/AgeOfAether/UI/Materials/M_AOA_UI_ItemPreview.M_AOA_UI_ItemPreview");
	const TCHAR* const PlayerIdleAnimPath = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act00.PlayerHero_Act00");
	const TCHAR* const WingIdleAnimPath = TEXT("/Game/AgeOfAether/Equipment/Wing02/Wing02_Act00.Wing02_Act00");

	void ComputeTargetSize(int32 AspectW, int32 AspectH, int32 MaxDimension, int32& OutW, int32& OutH)
	{
		const int32 AW = FMath::Clamp(AspectW, 1, 16);
		const int32 AH = FMath::Clamp(AspectH, 1, 16);
		const int32 MaxDim = FMath::Clamp(MaxDimension, 16, 1024);
		if (AW >= AH)
		{
			OutW = MaxDim;
			OutH = FMath::Clamp(FMath::RoundToInt(static_cast<float>(MaxDim) * static_cast<float>(AH) / static_cast<float>(AW)), 1, MaxDim);
		}
		else
		{
			OutH = MaxDim;
			OutW = FMath::Clamp(FMath::RoundToInt(static_cast<float>(MaxDim) * static_cast<float>(AW) / static_cast<float>(AH)), 1, MaxDim);
		}
	}

	FEngineShowFlagsSetting MakeFlag(const TCHAR* Name, bool bEnabled)
	{
		FEngineShowFlagsSetting S;
		S.ShowFlagName = Name;
		S.Enabled = bEnabled;
		return S;
	}
}

FString FAoaItemPreviewKey::ToCacheKey() const
{
	const int32 AW = FMath::Clamp(AspectWidth, 1, 16);
	const int32 AH = FMath::Clamp(AspectHeight, 1, 16);
	return FString::Printf(TEXT("%s|e%d|r%d|%dx%d"), *DefinitionId.ToString(), FMath::Clamp(EnhancementLevel, 0, 99), FMath::Clamp(RarityTier, 0, 9), AW, AH);
}

bool FAoaItemPreviewKey::operator==(const FAoaItemPreviewKey& Other) const
{
	return DefinitionId == Other.DefinitionId
		&& EnhancementLevel == Other.EnhancementLevel
		&& RarityTier == Other.RarityTier
		&& AspectWidth == Other.AspectWidth
		&& AspectHeight == Other.AspectHeight;
}

UAoaItemPreviewSubsystem* UAoaItemPreviewSubsystem::Get(const UObject* WorldContextObject)
{
	if (!GEngine || !WorldContextObject) { return nullptr; }
	UWorld* World = GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull);
	return World ? World->GetSubsystem<UAoaItemPreviewSubsystem>() : nullptr;
}

void UAoaItemPreviewSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ResetDefaultCategoryStyles();
	PreviewResolution = DefaultResolution;
	MaxCachedTargets = DefaultMaxTargets;
	DynamicResolution = DefaultDynamicResolution;
	Slots.SetNum(MaxCachedTargets);
}

void UAoaItemPreviewSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	// Palco criado no inicio do mundo (antes de qualquer UI): luzes/proxies ficam prontos antes da
	// primeira captura, evitando RTs vazios na primeira abertura de janela. Sem custo ocioso:
	// a captura nao renderiza por frame (bCaptureEveryFrame=false) e o tick fica desligado.
	if (CanRenderStage() && EnsureStage() && GetWorld())
	{
		GetWorld()->SendAllEndOfFrameUpdates();
	}
}

void UAoaItemPreviewSubsystem::Deinitialize()
{
	ReleaseAllPreviewResources();
	Super::Deinitialize();
}

void UAoaItemPreviewSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	TickPreview(FMath::Clamp(DeltaTime, 0.f, 0.25f));
}

bool UAoaItemPreviewSubsystem::IsTickable() const
{
	// Sem hover/retorno/re-render pendente o subsistema nao ticka: custo ocioso zero.
	return bHoverActive || bReturning || PendingRekeys.Num() > 0 || !PreparedRekey.DefinitionId.IsNone();
}

TStatId UAoaItemPreviewSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaItemPreviewSubsystem, STATGROUP_Tickables);
}

int64 UAoaItemPreviewSubsystem::ComputeTargetBytes(int32 Width, int32 Height)
{
	return static_cast<int64>(FMath::Max(1, Width)) * static_cast<int64>(FMath::Max(1, Height)) * 4;
}

int64 UAoaItemPreviewSubsystem::GetEstimatedMemoryBudgetBytes() const
{
	return static_cast<int64>(MaxCachedTargets) * ComputeTargetBytes(PreviewResolution, PreviewResolution)
		+ ComputeTargetBytes(DynamicResolution, DynamicResolution);
}

void UAoaItemPreviewSubsystem::ConfigureLimits(int32 InResolution, int32 InMaxCachedTargets)
{
	PreviewResolution = FMath::Clamp(InResolution, MinResolution, MaxResolution);
	MaxCachedTargets = FMath::Clamp(InMaxCachedTargets, MinTargets, MaxTargets);
	// Mantem o palco/luzes (sem recriar iluminacao); apenas libera/recria o pool de RTs.
	ReleasePreviewCache();
	Slots.SetNum(MaxCachedTargets);
	if (CanRenderStage()) { EnsureStage(); }
}

void UAoaItemPreviewSubsystem::ResetDefaultCategoryStyles()
{
	CategoryStyles.Reset();
	auto Add = [this](EAoaItemPreviewCategory Cat, float Speed, const FVector& Axis, const FRotator& BaseRot, float Padding = 0.08f)
	{
		FAoaItemPreviewCategoryStyle S;
		S.RotationSpeedDegPerSec = Speed;
		S.RotationAxis = Axis;
		S.PresentationRotation = BaseRot;
		S.FramePadding = Padding;
		CategoryStyles.Add(Cat, S);
	};
	// Armas longas (espada/machado/lanca): eixo longo importado em Y -> roll -90 verticaliza.
	Add(EAoaItemPreviewCategory::Generic, 50.f, FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator);
	Add(EAoaItemPreviewCategory::Sword, 60.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, 0.f, -90.f));
	Add(EAoaItemPreviewCategory::Axe, 55.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, 0.f, -90.f));
	Add(EAoaItemPreviewCategory::Spear, 55.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, 0.f, -90.f));
	// Escudos: plano YZ ja de frente para a camera (+X olhando -X).
	Add(EAoaItemPreviewCategory::Shield, 65.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, -12.f, 0.f));
	// Pecas de personagem (frente local +Y -> yaw -90 encara a camera).
	Add(EAoaItemPreviewCategory::Armor, 45.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, -90.f, 0.f));
	Add(EAoaItemPreviewCategory::Helm, 50.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, -90.f, 0.f));
	Add(EAoaItemPreviewCategory::Pants, 45.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, -90.f, 0.f));
	Add(EAoaItemPreviewCategory::Gloves, 50.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, -90.f, 0.f));
	Add(EAoaItemPreviewCategory::Boots, 50.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, -90.f, 0.f));
	// Asas: largura local em X -> yaw -90 coloca a envergadura na horizontal da tela.
	Add(EAoaItemPreviewCategory::Wings, 35.f, FVector(0.f, 0.f, 1.f), FRotator(0.f, -90.f, 0.f), 0.10f);
	// Itens compactos.
	Add(EAoaItemPreviewCategory::Potion, 80.f, FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator);
	Add(EAoaItemPreviewCategory::Gem, 80.f, FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator);
	Add(EAoaItemPreviewCategory::Accessory, 70.f, FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator);
	Add(EAoaItemPreviewCategory::Relic, 45.f, FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator);
	Add(EAoaItemPreviewCategory::Material, 60.f, FVector(0.f, 0.f, 1.f), FRotator::ZeroRotator);
}

void UAoaItemPreviewSubsystem::SetCategoryStyle(EAoaItemPreviewCategory Category, const FAoaItemPreviewCategoryStyle& InStyle)
{
	FAoaItemPreviewCategoryStyle S = InStyle;
	S.RotationSpeedDegPerSec = FMath::Clamp(S.RotationSpeedDegPerSec, 0.f, 720.f);
	if (S.RotationAxis.IsNearlyZero()) { S.RotationAxis = FVector(0.f, 0.f, 1.f); }
	S.RotationAxis = S.RotationAxis.GetSafeNormal();
	S.FramePadding = FMath::Clamp(S.FramePadding, 0.f, 0.5f);
	CategoryStyles.Add(Category, S);
}

FAoaItemPreviewCategoryStyle UAoaItemPreviewSubsystem::GetCategoryStyle(EAoaItemPreviewCategory Category) const
{
	if (const FAoaItemPreviewCategoryStyle* Found = CategoryStyles.Find(Category))
	{
		return *Found;
	}
	FAoaItemPreviewCategoryStyle Default;
	Default.RotationAxis = Default.RotationAxis.GetSafeNormal();
	return Default;
}

FString UAoaItemPreviewSubsystem::GetPreviewMeshPath(const FAoaItemDefinition& Def)
{
	// Preferencia: AppearanceAsset (equipamento real) e fallback WorldMeshAsset (itens/loot).
	if (!Def.AppearanceAsset.IsEmpty()) { return Def.AppearanceAsset; }
	return Def.WorldMeshAsset;
}

bool UAoaItemPreviewSubsystem::ResolveDefinitionAndKey(const FAoaItemPreviewKey& Key, const FAoaItemDefinition*& OutDef)
{
	OutDef = FAoaItemRegistry::Find(Key.DefinitionId);
	return OutDef != nullptr;
}

bool UAoaItemPreviewSubsystem::ResolveMeshInfo(const FAoaItemDefinition& Def, FPreviewMeshInfo& OutInfo, bool bAllowCache)
{
	OutInfo = FPreviewMeshInfo();
	const FString Path = GetPreviewMeshPath(Def);
	if (Path.IsEmpty()) { return false; }
	if (bAllowCache)
	{
		if (const FPreviewMeshInfo* Found = MeshInfoCache.Find(Path))
		{
			OutInfo = *Found;
			return OutInfo.bValid;
		}
	}
	UObject* Obj = StaticLoadObject(UObject::StaticClass(), nullptr, *Path);
	if (UStaticMesh* SM = Cast<UStaticMesh>(Obj))
	{
		const FBoxSphereBounds B = SM->GetBounds();
		OutInfo.Path = Path;
		OutInfo.bStatic = true;
		OutInfo.bValid = true;
		OutInfo.Bounds = B.GetBox();
	}
	else if (USkeletalMesh* SK = Cast<USkeletalMesh>(Obj))
	{
		const FBoxSphereBounds B = SK->GetBounds();
		OutInfo.Path = Path;
		OutInfo.bStatic = false;
		OutInfo.bValid = true;
		OutInfo.Bounds = B.GetBox();
	}
	else
	{
		OutInfo.Path = Path;
		OutInfo.bValid = false;
	}
	if (bAllowCache) { MeshInfoCache.Add(Path, OutInfo); }
	return OutInfo.bValid;
}

bool UAoaItemPreviewSubsystem::HasRenderablePreview(const FAoaItemPreviewKey& Key)
{
	const FAoaItemDefinition* Def = nullptr;
	if (!ResolveDefinitionAndKey(Key, Def) || !Def) { return false; }
	FPreviewMeshInfo Info;
	return ResolveMeshInfo(*Def, Info, true);
}

bool UAoaItemPreviewSubsystem::CanRenderStage() const
{
	if (!FApp::CanEverRender() || IsRunningCommandlet()) { return false; }
	if (!GetWorld() || !GetWorld()->IsGameWorld()) { return false; }
	return true;
}

bool UAoaItemPreviewSubsystem::EnsureStage()
{
	if (IsValid(StageActor)) { return true; }
	if (!CanRenderStage()) { return false; }
	UWorld* World = GetWorld();
	if (!World) { return false; }
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	// Palco isolado muito abaixo do mapa; ShowOnlyActors garante que apenas o palco e capturado.
	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FVector(0.f, 0.f, -250000.f), FRotator::ZeroRotator, Params);
	if (!Actor) { return false; }
	Actor->SetActorTickEnabled(false);
	Actor->SetActorEnableCollision(false);
	Actor->SetCanBeDamaged(false);

	USceneComponent* Root = NewObject<USceneComponent>(Actor, TEXT("ItemPreviewRoot"));
	Root->SetMobility(EComponentMobility::Movable);
	Actor->SetRootComponent(Root);
	Actor->AddInstanceComponent(Root);
	Root->RegisterComponent();
	StageRoot = Root;
	Actor->SetActorLocation(FVector(0.f, 0.f, -250000.f));

	auto SetupMeshComp = [Actor, Root](USceneComponent* Comp, const TCHAR* Name)
	{
		Comp->SetupAttachment(Root);
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->RegisterComponent();
		Actor->AddInstanceComponent(Comp);
	};
	StageStaticMesh = NewObject<UStaticMeshComponent>(Actor, TEXT("ItemPreviewStatic"));
	SetupMeshComp(StageStaticMesh, TEXT("ItemPreviewStatic"));
	StageStaticMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StageStaticMesh->SetGenerateOverlapEvents(false);
	StageStaticMesh->SetCastShadow(false);
	StageStaticMesh->SetLightingChannels(false, true, false);
	StageStaticMesh->SetVisibility(false);

	StageSkeletalMesh = NewObject<USkeletalMeshComponent>(Actor, TEXT("ItemPreviewSkeletal"));
	SetupMeshComp(StageSkeletalMesh, TEXT("ItemPreviewSkeletal"));
	StageSkeletalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StageSkeletalMesh->SetGenerateOverlapEvents(false);
	StageSkeletalMesh->SetCastShadow(false);
	StageSkeletalMesh->SetLightingChannels(false, true, false);
	StageSkeletalMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	StageSkeletalMesh->SetVisibility(false);

	StageVfxStatic = NewObject<UStaticMeshComponent>(Actor, TEXT("ItemPreviewVfxStatic"));
	SetupMeshComp(StageVfxStatic, TEXT("ItemPreviewVfxStatic"));
	StageVfxStatic->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StageVfxStatic->SetGenerateOverlapEvents(false);
	StageVfxStatic->SetCastShadow(false);
	StageVfxStatic->SetLightingChannels(false, true, false);
	StageVfxStatic->SetVisibility(false);

	StageVfxSkeletal = NewObject<USkeletalMeshComponent>(Actor, TEXT("ItemPreviewVfxSkeletal"));
	SetupMeshComp(StageVfxSkeletal, TEXT("ItemPreviewVfxSkeletal"));
	StageVfxSkeletal->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	StageVfxSkeletal->SetGenerateOverlapEvents(false);
	StageVfxSkeletal->SetCastShadow(false);
	StageVfxSkeletal->SetLightingChannels(false, true, false);
	StageVfxSkeletal->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	StageVfxSkeletal->SetVisibility(false);

	// Iluminacao propria do palco: apenas canal 1; luzes do cenario (canal 0) nao afetam os itens.
	auto AddDirLight = [this, Actor, Root](const TCHAR* Name, const FRotator& Rot, float Intensity, const FLinearColor& Color)
	{
		UDirectionalLightComponent* L = NewObject<UDirectionalLightComponent>(Actor, Name);
		L->SetupAttachment(Root);
		L->SetMobility(EComponentMobility::Movable);
		L->RegisterComponent();
		Actor->AddInstanceComponent(L);
		L->SetRelativeRotation(Rot);
		L->SetIntensity(Intensity);
		L->SetLightColor(Color);
		L->SetCastShadows(false);
		L->SetLightingChannels(false, true, false);
		// A luz existe apenas para a view do canal 1 (captura do palco); nao aparece em outras views/capturas.
		L->ViewLightingChannels.bViewChannel0 = false;
		L->ViewLightingChannels.bViewChannel1 = true;
		L->ViewLightingChannels.bViewChannel2 = false;
		L->ViewLightingChannels.bViewChannel3 = false;
		L->ViewLightingChannels.bViewChannel4 = false;
		StageLights.Add(L);
	};
	AddDirLight(TEXT("ItemPreviewKeyLight"), FRotator(-35.f, 140.f, 0.f), 8.5f, FLinearColor(1.0f, 0.95f, 0.86f));
	AddDirLight(TEXT("ItemPreviewFillLight"), FRotator(-10.f, -140.f, 0.f), 3.4f, FLinearColor(0.78f, 0.88f, 1.0f));
	AddDirLight(TEXT("ItemPreviewRimLight"), FRotator(-18.f, 15.f, 0.f), 4.8f, FLinearColor(0.97f, 0.98f, 1.0f));

	StageEffectLight = NewObject<UPointLightComponent>(Actor, TEXT("ItemPreviewEffectLight"));
	StageEffectLight->SetupAttachment(Root);
	StageEffectLight->SetMobility(EComponentMobility::Movable);
	StageEffectLight->RegisterComponent();
	Actor->AddInstanceComponent(StageEffectLight);
	StageEffectLight->SetRelativeLocation(FVector(40.f, 45.f, 45.f));
	StageEffectLight->SetAttenuationRadius(500.f);
	StageEffectLight->SetIntensity(0.f);
	StageEffectLight->SetCastShadows(false);
	StageEffectLight->SetLightingChannels(false, true, false);
	StageEffectLight->ViewLightingChannels.bViewChannel0 = false;
	StageEffectLight->ViewLightingChannels.bViewChannel1 = true;
	StageEffectLight->ViewLightingChannels.bViewChannel2 = false;
	StageEffectLight->ViewLightingChannels.bViewChannel3 = false;
	StageEffectLight->ViewLightingChannels.bViewChannel4 = false;
	StageEffectLight->SetVisibility(false);

	StageCapture = NewObject<USceneCaptureComponent2D>(Actor, TEXT("ItemPreviewCapture"));
	StageCapture->SetupAttachment(Root);
	StageCapture->SetMobility(EComponentMobility::Movable);
	StageCapture->RegisterComponent();
	Actor->AddInstanceComponent(StageCapture);
	StageCapture->bCaptureEveryFrame = false;
	StageCapture->bCaptureOnMovement = false;
	StageCapture->bAlwaysPersistRenderingState = false;
	StageCapture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
	StageCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	StageCapture->FOVAngle = StageFOV;
	StageCapture->bOverride_CustomNearClippingPlane = true;
	StageCapture->CustomNearClippingPlane = 1.f;
	// A captura enxerga SOMENTE o canal de iluminacao 1 (luzes proprias do palco); luzes do mapa (canal 0) ficam de fora.
	StageCapture->ViewLightingChannels.bViewChannel0 = false;
	StageCapture->ViewLightingChannels.bViewChannel1 = true;
	StageCapture->ViewLightingChannels.bViewChannel2 = false;
	StageCapture->ViewLightingChannels.bViewChannel3 = false;
	StageCapture->ViewLightingChannels.bViewChannel4 = false;
	StageCapture->ShowOnlyActors.Reset();
	StageCapture->ShowOnlyActors.Add(Actor);
	// Fundo transparente: sem atmosfera/skybox/fog/pos-processamento; RGB de fundo = 0.
	TArray<FEngineShowFlagsSetting> Flags;
	Flags.Add(MakeFlag(TEXT("Atmosphere"), false));
	Flags.Add(MakeFlag(TEXT("SkyBox"), false));
	Flags.Add(MakeFlag(TEXT("Fog"), false));
	Flags.Add(MakeFlag(TEXT("Cloud"), false));
	Flags.Add(MakeFlag(TEXT("VolumetricCloud"), false));
	Flags.Add(MakeFlag(TEXT("PostProcessing"), false));
	Flags.Add(MakeFlag(TEXT("Bloom"), false));
	Flags.Add(MakeFlag(TEXT("MotionBlur"), false));
	Flags.Add(MakeFlag(TEXT("TemporalAA"), false));
	Flags.Add(MakeFlag(TEXT("StaticMeshes"), true));
	Flags.Add(MakeFlag(TEXT("SkeletalMeshes"), true));
	Flags.Add(MakeFlag(TEXT("Translucency"), true));
	Flags.Add(MakeFlag(TEXT("AntiAliasing"), true));
	StageCapture->SetShowFlagSettings(Flags);
	StageCapture->SetRelativeLocationAndRotation(FVector(200.f, 0.f, 0.f), FRotator(0.f, 180.f, 0.f));

	StageActor = Actor;
	// Garante que malhas/luzes/captura estejam registradas na cena antes da primeira captura.
	if (World) { World->SendAllEndOfFrameUpdates(); }
	return true;
}

UTextureRenderTarget2D* UAoaItemPreviewSubsystem::AcquirePreview(const FAoaItemPreviewKey& Key)
{
	const FAoaItemDefinition* Def = nullptr;
	if (!ResolveDefinitionAndKey(Key, Def) || !Def) { return nullptr; }
	FPreviewMeshInfo Info;
	if (!ResolveMeshInfo(*Def, Info, true)) { return nullptr; }

	const FString KeyStr = Key.ToCacheKey();
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : FPlatformTime::Seconds();
	auto TouchSlot = [this](int32 Index) -> UTextureRenderTarget2D*
	{
		if (!OwnedTargets.IsValidIndex(Index)) { return nullptr; }
		return OwnedTargets[Index];
	};
	if (const int32* Found = KeyToSlot.Find(KeyStr))
	{
		const int32 Idx = *Found;
		if (Slots.IsValidIndex(Idx) && Slots[Idx].Key == KeyStr)
		{
			Slots[Idx].Pins++;
			Slots[Idx].LastUsedSeconds = Now;
			CacheHits++;
			return TouchSlot(Idx);
		}
	}

	int32 SlotIdx = INDEX_NONE;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (Slots[i].Key.IsEmpty() && Slots[i].Pins <= 0) { SlotIdx = i; break; }
	}
	if (SlotIdx == INDEX_NONE)
	{
		double Oldest = TNumericLimits<double>::Max();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			if (Slots[i].Pins <= 0 && Slots[i].LastUsedSeconds < Oldest)
			{
				Oldest = Slots[i].LastUsedSeconds;
				SlotIdx = i;
			}
		}
		if (SlotIdx != INDEX_NONE)
		{
			if (!Slots[SlotIdx].Key.IsEmpty())
			{
				KeyToSlot.Remove(Slots[SlotIdx].Key);
				Evictions++;
			}
			Slots[SlotIdx] = FPreviewCacheSlot();
		}
	}
	if (SlotIdx == INDEX_NONE) { return nullptr; } // todas as previas estao em uso (pinadas) por janelas abertas

	int32 W = 1, H = 1;
	ComputeTargetSize(Key.AspectWidth, Key.AspectHeight, PreviewResolution, W, H);
	if (OwnedTargets.Num() <= SlotIdx) { OwnedTargets.SetNum(SlotIdx + 1); }
	UTextureRenderTarget2D* RT = OwnedTargets[SlotIdx];
	if (!RT)
	{
		RT = NewObject<UTextureRenderTarget2D>(this);
		RT->RenderTargetFormat = RTF_RGBA8;
		RT->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
		RT->bForceLinearGamma = true;
		RT->InitAutoFormat(W, H);
		RT->UpdateResourceImmediate(true);
		OwnedTargets[SlotIdx] = RT;
	}
	else if (RT->SizeX != W || RT->SizeY != H)
	{
		RT->ResizeTarget(W, H);
		RT->UpdateResourceImmediate(true);
	}

	Slots[SlotIdx].Key = KeyStr;
	Slots[SlotIdx].Pins = 1;
	Slots[SlotIdx].LastUsedSeconds = Now;
	Slots[SlotIdx].Width = W;
	Slots[SlotIdx].Height = H;
	KeyToSlot.Add(KeyStr, SlotIdx);
	CacheMisses++;

	if (CanRenderStage() && EnsureStage())
	{
		RenderItem(Key, 0.f, RT, W, H, false);
		// Malhas estaticas recem-atribuidas ao StageStaticMesh precisam de um frame para o proxy
		// entrar na cena; agenda re-render em 2 fases (prepara neste tick, captura no seguinte).
		if (Info.bStatic) { PendingRekeys.AddUnique(Key); }
	}
	return RT;
}

void UAoaItemPreviewSubsystem::ReleasePreview(const FAoaItemPreviewKey& Key)
{
	const FString KeyStr = Key.ToCacheKey();
	if (const int32* Found = KeyToSlot.Find(KeyStr))
	{
		const int32 Idx = *Found;
		if (Slots.IsValidIndex(Idx) && Slots[Idx].Key == KeyStr && Slots[Idx].Pins > 0)
		{
			Slots[Idx].Pins--;
		}
	}
}

void UAoaItemPreviewSubsystem::ReleasePreviewCache()
{
	DynamicTarget = nullptr;
	DynamicMID = nullptr;
	OwnedTargets.Reset();
	Slots.Reset();
	KeyToSlot.Reset();
	HoverKey = FAoaItemPreviewKey();
	HoverAngleDeg = 0.f;
	bHoverActive = false;
	bReturning = false;
	DynamicRenderAccumulator = 0.0;
	CurrentDynamicWidth = 0;
	CurrentDynamicHeight = 0;
	TotalRenders = 0;
	DynamicRenders = 0;
	CacheHits = 0;
	CacheMisses = 0;
	Evictions = 0;
	PendingRekeys.Reset();
	PreparedRekey = FAoaItemPreviewKey();
}

void UAoaItemPreviewSubsystem::ReleaseAllPreviewResources()
{
	ReleasePreviewCache();
	if (IsValid(StageActor) && GetWorld())
	{
		StageActor->Destroy();
	}
	StageActor = nullptr;
	StageRoot = nullptr;
	StageStaticMesh = nullptr;
	StageSkeletalMesh = nullptr;
	StageVfxStatic = nullptr;
	StageVfxSkeletal = nullptr;
	StageCapture = nullptr;
	StageLights.Reset();
	StageEffectLight = nullptr;
	MeshInfoCache.Reset();
	MeshAvailabilityCache.Reset();
}

UMaterialInstanceDynamic* UAoaItemPreviewSubsystem::CreatePreviewMaterial(UObject* Outer, UTextureRenderTarget2D* Target)
{
	if (!Target) { return nullptr; }
	UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, PreviewMaterialPath);
	if (!BaseMat) { return nullptr; }
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, Outer ? Outer : static_cast<UObject*>(this));
	if (MID)
	{
		MID->SetTextureParameterValue(TEXT("PreviewTexture"), Target);
		MID->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
		MID->SetScalarParameterValue(TEXT("OpacityScale"), 1.0f);
	}
	return MID;
}

void UAoaItemPreviewSubsystem::UpdateDynamicMaterialTarget()
{
	if (DynamicMID && DynamicTarget)
	{
		DynamicMID->SetTextureParameterValue(TEXT("PreviewTexture"), DynamicTarget);
		DynamicMID->SetScalarParameterValue(TEXT("Brightness"), 1.0f);
		DynamicMID->SetScalarParameterValue(TEXT("OpacityScale"), 1.0f);
	}
}

UMaterialInstanceDynamic* UAoaItemPreviewSubsystem::GetDynamicMaterial()
{
	if (!DynamicMID)
	{
		UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, PreviewMaterialPath);
		if (!BaseMat) { return nullptr; }
		DynamicMID = UMaterialInstanceDynamic::Create(BaseMat, this);
	}
	UpdateDynamicMaterialTarget();
	return DynamicMID;
}

UTextureRenderTarget2D* UAoaItemPreviewSubsystem::EnsureDynamicTarget(const FAoaItemPreviewKey& Key)
{
	const FAoaItemDefinition* Def = nullptr;
	if (!ResolveDefinitionAndKey(Key, Def) || !Def) { return nullptr; }
	FPreviewMeshInfo Info;
	if (!ResolveMeshInfo(*Def, Info, true)) { return nullptr; }
	int32 W = 1, H = 1;
	ComputeTargetSize(Key.AspectWidth, Key.AspectHeight, DynamicResolution, W, H);
	if (!DynamicTarget)
	{
		DynamicTarget = NewObject<UTextureRenderTarget2D>(this);
		DynamicTarget->RenderTargetFormat = RTF_RGBA8;
		DynamicTarget->ClearColor = FLinearColor(0.f, 0.f, 0.f, 1.f);
		DynamicTarget->bForceLinearGamma = true;
		DynamicTarget->InitAutoFormat(W, H);
		DynamicTarget->UpdateResourceImmediate(true);
	}
	else if (DynamicTarget->SizeX != W || DynamicTarget->SizeY != H)
	{
		DynamicTarget->ResizeTarget(W, H);
		DynamicTarget->UpdateResourceImmediate(true);
	}
	CurrentDynamicWidth = W;
	CurrentDynamicHeight = H;
	UpdateDynamicMaterialTarget();
	return DynamicTarget;
}

void UAoaItemPreviewSubsystem::RequestHover(const FAoaItemPreviewKey& Key)
{
	const FAoaItemDefinition* Def = nullptr;
	if (!ResolveDefinitionAndKey(Key, Def) || !Def) { return; }
	if (!HasRenderablePreview(Key)) { return; }
	if (!(HoverKey == Key))
	{
		HoverKey = Key;
		HoverAngleDeg = 0.f;
	}
	bHoverActive = true;
	bReturning = false;
	DynamicRenderAccumulator = 1.0 / DynamicMaxFPS;
	EnsureDynamicTarget(Key);
	if (CanRenderStage() && EnsureStage())
	{
		RenderDynamicNow();
	}
}

void UAoaItemPreviewSubsystem::ClearHover(const FAoaItemPreviewKey& Key)
{
	if (!(HoverKey == Key)) { return; }
	if (!bHoverActive && !bReturning) { return; }
	bHoverActive = false;
	const float Delta = FMath::FindDeltaAngleDegrees(HoverAngleDeg, 0.f);
	if (FMath::Abs(Delta) < 0.35f)
	{
		HoverAngleDeg = 0.f;
		bReturning = false;
		DynamicRenderAccumulator = 0.0;
	}
	else
	{
		bReturning = true;
	}
}

bool UAoaItemPreviewSubsystem::IsDynamicActiveForKey(const FAoaItemPreviewKey& Key) const
{
	return (bHoverActive || bReturning) && (HoverKey == Key);
}

bool UAoaItemPreviewSubsystem::IsHoverFor(const FAoaItemPreviewKey& Key) const
{
	return HoverKey == Key;
}

void UAoaItemPreviewSubsystem::RenderDynamicNow()
{
	if (!CanRenderStage() || !EnsureStage()) { return; }
	if (!EnsureDynamicTarget(HoverKey)) { return; }
	RenderItem(HoverKey, HoverAngleDeg, DynamicTarget, CurrentDynamicWidth, CurrentDynamicHeight, true);
	UpdateDynamicMaterialTarget();
}

void UAoaItemPreviewSubsystem::TickPreview(float DeltaSeconds)
{
	if ((!PreparedRekey.DefinitionId.IsNone() || PendingRekeys.Num() > 0) && CanRenderStage() && EnsureStage())
	{
		// Fase 2: captura a chave preparada no tick anterior (malha ja registrada na cena).
		if (!PreparedRekey.DefinitionId.IsNone())
		{
			const FAoaItemPreviewKey K = PreparedRekey;
			PreparedRekey = FAoaItemPreviewKey();
			const FString KS = K.ToCacheKey();
			if (const int32* Idx = KeyToSlot.Find(KS))
			{
				if (Slots.IsValidIndex(*Idx) && OwnedTargets.IsValidIndex(*Idx) && OwnedTargets[*Idx])
				{
					RenderItem(K, 0.f, OwnedTargets[*Idx], Slots[*Idx].Width, Slots[*Idx].Height, false);
				}
			}
		}
		// Fase 1: prepara a proxima chave (sem capturar; a captura ocorre no proximo tick).
		if (PendingRekeys.Num() > 0)
		{
			const FAoaItemPreviewKey K = PendingRekeys[0];
			PendingRekeys.RemoveAt(0);
			const FString KS = K.ToCacheKey();
			if (const int32* Idx = KeyToSlot.Find(KS))
			{
				if (Slots.IsValidIndex(*Idx) && OwnedTargets.IsValidIndex(*Idx) && OwnedTargets[*Idx])
				{
					RenderItem(K, 0.f, nullptr, Slots[*Idx].Width, Slots[*Idx].Height, false);
					PreparedRekey = K;
				}
			}
		}
	}
	if (HoverKey.DefinitionId.IsNone()) { return; }
	const float Dt = FMath::Max(0.f, DeltaSeconds);
	if (bHoverActive)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(HoverKey.DefinitionId);
		const float Speed = Def ? GetCategoryStyle(Def->PreviewCategory).RotationSpeedDegPerSec : 50.f;
		HoverAngleDeg = FMath::UnwindDegrees(HoverAngleDeg + Speed * Dt);
		DynamicRenderAccumulator += Dt;
		if (DynamicRenderAccumulator >= 1.0 / FMath::Max(1.f, DynamicMaxFPS))
		{
			DynamicRenderAccumulator = 0.0;
			RenderDynamicNow();
		}
	}
	else if (bReturning)
	{
		const float Delta = FMath::FindDeltaAngleDegrees(HoverAngleDeg, 0.f);
		const float Alpha = FMath::Clamp(Dt * ReturnLerpSpeed, 0.f, 1.0f);
		const float NewAngle = FMath::UnwindDegrees(HoverAngleDeg + Delta * Alpha);
		DynamicRenderAccumulator += Dt;
		const bool bNearZero = FMath::Abs(FMath::FindDeltaAngleDegrees(NewAngle, 0.f)) < 0.35f;
		HoverAngleDeg = bNearZero ? 0.f : NewAngle;
		if (bNearZero)
		{
			bReturning = false;
			DynamicRenderAccumulator = 0.0;
			RenderDynamicNow();
		}
		else if (DynamicRenderAccumulator >= 1.0 / FMath::Max(1.f, DynamicMaxFPS))
		{
			DynamicRenderAccumulator = 0.0;
			RenderDynamicNow();
		}
	}
}

bool UAoaItemPreviewSubsystem::ComputeFraming(const FPreviewMeshInfo& Info, const FAoaItemPreviewCategoryStyle& Style, const FQuat& FinalRot, int32 TargetWidth, int32 TargetHeight, float& OutDistance) const
{
	const FVector Center = Info.Bounds.GetCenter();
	const FVector Extent = Info.Bounds.GetExtent();
	const float Aspect = static_cast<float>(FMath::Max(1, TargetWidth)) / static_cast<float>(FMath::Max(1, TargetHeight));
	const float TanHalfH = FMath::Tan(FMath::DegreesToRadians(StageFOV * 0.5f));
	const float TanHalfV = TanHalfH / FMath::Max(0.05f, Aspect);
	float Dist = 0.f;
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector Corner(
			Center.X + ((i & 1) ? Extent.X : -Extent.X),
			Center.Y + ((i & 2) ? Extent.Y : -Extent.Y),
			Center.Z + ((i & 4) ? Extent.Z : -Extent.Z));
		const FVector P = FinalRot.RotateVector(Corner - Center);
		const float NeedH = P.X + FMath::Abs(P.Y) / TanHalfH;
		const float NeedV = P.X + FMath::Abs(P.Z) / TanHalfV;
		Dist = FMath::Max(Dist, FMath::Max(NeedH, NeedV));
	}
	Dist = FMath::Max(Dist, 1.f) * (1.f + FMath::Clamp(Style.FramePadding, 0.f, 0.5f));
	OutDistance = FMath::Max(Dist, 20.f);
	return true;
}

void UAoaItemPreviewSubsystem::RenderItem(const FAoaItemPreviewKey& Key, float AngleDeg, UTextureRenderTarget2D* Target, int32 TargetWidth, int32 TargetHeight, bool bDynamic)
{
	if (!StageCapture || !StageActor) { return; }
	const FAoaItemDefinition* Def = nullptr;
	if (!ResolveDefinitionAndKey(Key, Def) || !Def) { return; }
	FPreviewMeshInfo Info;
	if (!ResolveMeshInfo(*Def, Info, true) || !Info.bValid) { return; }

	UObject* Obj = StaticLoadObject(UObject::StaticClass(), nullptr, *Info.Path);
	UStaticMesh* StaticMesh = Info.bStatic ? Cast<UStaticMesh>(Obj) : nullptr;
	USkeletalMesh* SkeletalMesh = !Info.bStatic ? Cast<USkeletalMesh>(Obj) : nullptr;
	if (!StaticMesh && !SkeletalMesh) { return; }

	bool bStageStructureChanged = false;
	if (StageStaticMesh)
	{
		const bool bMeshChanged = StageStaticMesh->GetStaticMesh() != StaticMesh;
		if (bMeshChanged)
		{
			StageStaticMesh->SetStaticMesh(StaticMesh);
			StageStaticMesh->RecreateRenderState_Concurrent();
			bStageStructureChanged = true;
		}
		StageStaticMesh->SetVisibility(StaticMesh != nullptr);
	}
	if (StageSkeletalMesh)
	{
		const bool bMeshChanged = StageSkeletalMesh->GetSkeletalMeshAsset() != SkeletalMesh;
		if (bMeshChanged)
		{
			StageSkeletalMesh->SetSkeletalMeshAsset(SkeletalMesh);
			StageSkeletalMesh->RecreateRenderState_Concurrent();
			bStageStructureChanged = true;
		}
		StageSkeletalMesh->SetVisibility(SkeletalMesh != nullptr);
		if (SkeletalMesh)
		{
			StageSkeletalMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			UAnimSequence* Anim = nullptr;
			if (Info.Path.Contains(TEXT("Characters/PlayerHero")))
			{
				Anim = LoadObject<UAnimSequence>(nullptr, PlayerIdleAnimPath);
			}
			else if (Info.Path.Contains(TEXT("Wing02")))
			{
				Anim = LoadObject<UAnimSequence>(nullptr, WingIdleAnimPath);
			}
			if (Anim)
			{
				StageSkeletalMesh->PlayAnimation(Anim, true);
				StageSkeletalMesh->SetPlayRate(1.0f);
				// Asas: usa um quadro intermediario da animacao original (envergadura aberta) como pose de apresentacao.
				const float PreviewPos = Info.Path.Contains(TEXT("Wing02")) ? Anim->GetPlayLength() * 0.5f : 0.f;
				StageSkeletalMesh->SetPosition(PreviewPos, false);
				StageSkeletalMesh->TickAnimation(0.f, false);
				StageSkeletalMesh->RefreshBoneTransforms();
			}
		}
	}

	// VFX opcional do item (somente se o dado real do item apontar um asset validado).
	bool bHasVfx = false;
	if (!Def->PreviewVfxAsset.IsEmpty())
	{
		UObject* VfxObj = StaticLoadObject(UObject::StaticClass(), nullptr, *Def->PreviewVfxAsset);
		if (USkeletalMesh* VfxSK = Cast<USkeletalMesh>(VfxObj))
		{
			if (StageVfxSkeletal)
			{
				StageVfxSkeletal->SetSkeletalMeshAsset(VfxSK);
				StageVfxSkeletal->SetVisibility(true);
				if (UAnimSequence* VfxAnim = Def->PreviewVfxAnim.IsEmpty() ? nullptr : LoadObject<UAnimSequence>(nullptr, *Def->PreviewVfxAnim))
				{
					StageVfxSkeletal->PlayAnimation(VfxAnim, true);
					StageVfxSkeletal->SetPosition(0.f, false);
					StageVfxSkeletal->TickAnimation(0.f, false);
					StageVfxSkeletal->RefreshBoneTransforms();
				}
			}
			bHasVfx = true;
		}
		else if (UStaticMesh* VfxSM = Cast<UStaticMesh>(VfxObj))
		{
			if (StageVfxStatic)
			{
				StageVfxStatic->SetStaticMesh(VfxSM);
				StageVfxStatic->SetVisibility(true);
			}
			bHasVfx = true;
		}
	}
	if (!bHasVfx)
	{
		if (StageVfxStatic) { StageVfxStatic->SetStaticMesh(nullptr); StageVfxStatic->SetVisibility(false); }
		if (StageVfxSkeletal) { StageVfxSkeletal->SetSkeletalMeshAsset(nullptr); StageVfxSkeletal->SetVisibility(false); }
	}
	else
	{
		if (StageVfxStatic && StageVfxStatic->GetStaticMesh() == nullptr) { StageVfxStatic->SetVisibility(false); }
		if (StageVfxSkeletal && StageVfxSkeletal->GetSkeletalMeshAsset() == nullptr) { StageVfxSkeletal->SetVisibility(false); }
	}

	const FAoaItemPreviewCategoryStyle Style = GetCategoryStyle(Def->PreviewCategory);
	FVector Axis = Style.RotationAxis.GetSafeNormal();
	if (Axis.IsNearlyZero()) { Axis = FVector(0.f, 0.f, 1.f); }
	const FQuat BaseQ = Style.PresentationRotation.Quaternion();
	const FQuat HoverQ(Axis, FMath::DegreesToRadians(AngleDeg));
	const FQuat FinalQ = HoverQ * BaseQ;
	const FVector Center = Info.Bounds.GetCenter();
	const FVector Offset = -FinalQ.RotateVector(Center);

	USceneComponent* ActiveComp = StaticMesh ? Cast<USceneComponent>(StageStaticMesh) : Cast<USceneComponent>(StageSkeletalMesh);
	if (ActiveComp)
	{
		ActiveComp->SetRelativeLocation(Offset, false, nullptr, ETeleportType::None);
		ActiveComp->SetRelativeRotation(FinalQ, false, nullptr, ETeleportType::None);
		ActiveComp->SetRelativeScale3D(FVector(1.f));
	}

	float Dist = 200.f;
	ComputeFraming(Info, Style, FinalQ, TargetWidth, TargetHeight, Dist);
	StageCapture->SetRelativeLocation(FVector(Dist, 0.f, 0.f), false, nullptr, ETeleportType::None);
	StageCapture->SetRelativeRotation(FRotator(0.f, 180.f, 0.f), false, nullptr, ETeleportType::None);

	// Efeitos parametrizaveis derivados apenas dos dados reais (aprimoramento/raridade).
	const FAoaItemPreviewEffectParams Fx = ComputeEffectParams(Key.EnhancementLevel, Key.RarityTier);
	if (StageEffectLight)
	{
		if (Fx.bHasEffect && Fx.GlowIntensity > 0.f)
		{
			StageEffectLight->SetVisibility(true);
			StageEffectLight->SetLightColor(Fx.GlowColor);
			StageEffectLight->SetIntensity(Fx.GlowIntensity * 1600.f);
			const FVector LightLoc = FVector(FMath::Max(20.f, Dist * 0.25f), 35.f, 40.f);
			StageEffectLight->SetRelativeLocation(LightLoc);
		}
		else
		{
			StageEffectLight->SetIntensity(0.f);
			StageEffectLight->SetVisibility(false);
		}
	}

	// Forca a atualizacao de proxy/mesh/transform/luzes do palco.
	if (UWorld* PreviewWorld = GetWorld()) { PreviewWorld->SendAllEndOfFrameUpdates(); }
	if (bStageStructureChanged) { FlushRenderingCommands(); }
	if (!Target) { return; } // fase de preparacao (captura no tick seguinte)
	StageCapture->TextureTarget = Target;
	StageCapture->ShowOnlyActors.Reset();
	StageCapture->ShowOnlyActors.Add(StageActor);
	StageCapture->CaptureScene();
	TotalRenders++;
	if (bDynamic) { DynamicRenders++; }
}

FAoaItemPreviewEffectParams UAoaItemPreviewSubsystem::ComputeEffectParams(int32 EnhancementLevel, int32 RarityTier)
{
	FAoaItemPreviewEffectParams P;
	const int32 Enh = FMath::Clamp(EnhancementLevel, 0, 15);
	const int32 Tier = FMath::Clamp(RarityTier, 0, 4);
	if (Enh <= 0 && Tier <= 0)
	{
		P.bHasEffect = false;
		P.GlowIntensity = 0.f;
		P.EmissiveBoost = 0.f;
		P.GlowColor = FLinearColor::White;
		P.OpacityScale = 1.f;
		P.bUseParticles = false;
		return P;
	}
	P.bHasEffect = true;
	P.GlowColor = GetRarityColor(Tier);
	if (Tier <= 0 && Enh > 0) { P.GlowColor = FLinearColor(1.0f, 0.82f, 0.42f); }
	P.GlowIntensity = static_cast<float>(Enh) * 0.08f + static_cast<float>(Tier) * 0.12f;
	P.EmissiveBoost = static_cast<float>(Enh) * 0.02f + static_cast<float>(Tier) * 0.05f;
	P.OpacityScale = 1.f;
	P.bUseParticles = Tier >= 3;
	return P;
}

FLinearColor UAoaItemPreviewSubsystem::GetRarityColor(int32 RarityTier)
{
	switch (FMath::Clamp(RarityTier, 0, 4))
	{
	case 1: return FLinearColor(0.36f, 0.95f, 0.48f, 1.f); // Incomum
	case 2: return FLinearColor(0.32f, 0.62f, 1.0f, 1.f);   // Raro
	case 3: return FLinearColor(0.74f, 0.38f, 1.0f, 1.f);   // Epico
	case 4: return FLinearColor(1.0f, 0.72f, 0.22f, 1.f);   // Lendario
	default: return FLinearColor(0.90f, 0.90f, 0.90f, 1.f);
	}
}

FString UAoaItemPreviewSubsystem::GetRarityName(int32 RarityTier)
{
	switch (FMath::Clamp(RarityTier, 0, 4))
	{
	case 1: return TEXT("Incomum");
	case 2: return TEXT("Raro");
	case 3: return TEXT("Epico");
	case 4: return TEXT("Lendario");
	default: return TEXT("Comum");
	}
}

FString UAoaItemPreviewSubsystem::GetCategoryName(EAoaItemPreviewCategory Category)
{
	switch (Category)
	{
	case EAoaItemPreviewCategory::Sword: return TEXT("Espada");
	case EAoaItemPreviewCategory::Axe: return TEXT("Machado");
	case EAoaItemPreviewCategory::Spear: return TEXT("Lanca");
	case EAoaItemPreviewCategory::Shield: return TEXT("Escudo");
	case EAoaItemPreviewCategory::Armor: return TEXT("Armadura");
	case EAoaItemPreviewCategory::Helm: return TEXT("Capacete");
	case EAoaItemPreviewCategory::Pants: return TEXT("Calca");
	case EAoaItemPreviewCategory::Gloves: return TEXT("Luvas");
	case EAoaItemPreviewCategory::Boots: return TEXT("Botas");
	case EAoaItemPreviewCategory::Wings: return TEXT("Asas");
	case EAoaItemPreviewCategory::Potion: return TEXT("Pocao");
	case EAoaItemPreviewCategory::Gem: return TEXT("Gema");
	case EAoaItemPreviewCategory::Accessory: return TEXT("Acessorio");
	case EAoaItemPreviewCategory::Relic: return TEXT("Reliquia");
	case EAoaItemPreviewCategory::Material: return TEXT("Material");
	default: return TEXT("Item");
	}
}

FString UAoaItemPreviewSubsystem::FormatItemInfo(const FAoaItemDefinition& Def, const FAoaItemPreviewKey& Key)
{
	const int32 Enh = Key.EnhancementLevel > 0 ? Key.EnhancementLevel : Def.PreviewEnhancementLevel;
	const int32 Tier = Key.RarityTier > 0 ? Key.RarityTier : Def.PreviewRarityTier;
	FString Info = Def.DisplayName.ToString();
	if (Enh > 0) { Info += FString::Printf(TEXT(" +%d"), Enh); }
	Info += FString::Printf(TEXT("\n%s"), *GetCategoryName(Def.PreviewCategory));
	if (Tier > 0) { Info += FString::Printf(TEXT(" | %s"), *GetRarityName(Tier)); }
	if (Def.RequiredLevel > 0) { Info += FString::Printf(TEXT(" | Nv %d"), Def.RequiredLevel); }
	bool bAnyStat = false;
	auto AppendStat = [&Info, &bAnyStat](const TCHAR* Label, int32 Value)
	{
		if (Value == 0) { return; }
		Info += FString::Printf(TEXT("%s%s +%d"), bAnyStat ? TEXT("  ") : TEXT("\n"), Label, Value);
		bAnyStat = true;
	};
	AppendStat(TEXT("ATQ"), Def.AttrMods.Attack);
	AppendStat(TEXT("DEF"), Def.AttrMods.Defense);
	AppendStat(TEXT("HP"), Def.AttrMods.MaxHP);
	AppendStat(TEXT("MP"), Def.AttrMods.MaxMana);
	if (!bAnyStat)
	{
		if (Def.MaxStack > 1) { Info += FString::Printf(TEXT("\nEmpilhavel (max %d) | %dx%d"), Def.MaxStack, Def.WidthCells, Def.HeightCells); }
		else { Info += FString::Printf(TEXT("\nEspaco %dx%d celulas"), Def.WidthCells, Def.HeightCells); }
	}
	return Info;
}

FAoaItemPreviewStats UAoaItemPreviewSubsystem::GetStats() const
{
	FAoaItemPreviewStats S;
	S.Resolution = PreviewResolution;
	S.MaxTargets = MaxCachedTargets;
	S.TargetsAllocated = OwnedTargets.Num() + (DynamicTarget ? 1 : 0);
	S.CacheHits = CacheHits;
	S.CacheMisses = CacheMisses;
	S.Evictions = Evictions;
	S.TotalRenders = TotalRenders;
	S.DynamicRenders = DynamicRenders;
	S.StageActors = StageActor ? 1 : 0;
	S.CaptureComponents = StageCapture ? 1 : 0;
	int64 Bytes = DynamicTarget ? ComputeTargetBytes(DynamicTarget->SizeX, DynamicTarget->SizeY) : 0;
	for (int32 i = 0; i < Slots.Num(); ++i)
	{
		if (!Slots[i].Key.IsEmpty())
		{
			S.CachedKeys++;
			if (Slots[i].Pins > 0) { S.PinnedKeys++; }
			Bytes += ComputeTargetBytes(Slots[i].Width, Slots[i].Height);
		}
	}
	S.EstimatedMemoryBytes = Bytes;
	return S;
}
