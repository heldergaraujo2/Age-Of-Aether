#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "AoaItemPreviewSubsystem.generated.h"

class AActor;
class USceneComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class USceneCaptureComponent2D;
class UDirectionalLightComponent;
class UPointLightComponent;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;

/** Estilo de apresentacao/rotacao por categoria de item (configuravel em runtime). */
USTRUCT(BlueprintType)
struct FAoaItemPreviewCategoryStyle
{
	GENERATED_BODY()

	/** Velocidade da rotacao de hover em graus por segundo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	float RotationSpeedDegPerSec = 55.f;

	/** Eixo de rotacao do hover (espaco do palco; padrao vertical Z). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	FVector RotationAxis = FVector(0.f, 0.f, 1.f);

	/** Pose de apresentacao (parada) aplicada antes da rotacao de hover. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	FRotator PresentationRotation = FRotator::ZeroRotator;

	/** Margem de enquadramento (fracao do tamanho projetado). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview", meta = (ClampMin = "0.0", ClampMax = "0.5"))
	float FramePadding = 0.08f;
};

/** Chave de cache de uma previa 3D (definicao + dados visuais reais + proporcao da celula). */
USTRUCT(BlueprintType)
struct FAoaItemPreviewKey
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	FName DefinitionId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	int32 EnhancementLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	int32 RarityTier = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	int32 AspectWidth = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "ItemPreview")
	int32 AspectHeight = 1;

	FString ToCacheKey() const;
	bool operator==(const FAoaItemPreviewKey& Other) const;
};

/** Parametros visuais derivados dos dados reais do item (sem aleatoriedade). */
USTRUCT(BlueprintType)
struct FAoaItemPreviewEffectParams
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview")
	bool bHasEffect = false;

	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview")
	float GlowIntensity = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview")
	float EmissiveBoost = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview")
	FLinearColor GlowColor = FLinearColor::White;

	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview")
	float OpacityScale = 1.f;

	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview")
	bool bUseParticles = false;
};

/** Metricas/estatisticas do sistema centralizado (para testes e telemetria de performance). */
USTRUCT(BlueprintType)
struct FAoaItemPreviewStats
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 CachedKeys = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 TargetsAllocated = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 PinnedKeys = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int64 EstimatedMemoryBytes = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 CacheHits = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 CacheMisses = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 Evictions = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 TotalRenders = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 DynamicRenders = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 StageActors = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 CaptureComponents = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 Resolution = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ItemPreview") int32 MaxTargets = 0;
};

/**
 * Sistema centralizado de visualizacao 3D de itens.
 *
 * - UM unico palco (ator + malhas + luzes proprias em canal de iluminacao dedicado) e UMA unica
 *   SceneCapture2D reutilizada para todas as previas: nunca cria uma camera por celula.
 * - Cache de Render Targets em pool com LRU, pinos por janela aberta e limite configuravel de
 *   resolucao/memoria; render targets sao reciclados (nao crescem com o numero de itens).
 * - Previa estatica renderizada sob demanda no primeiro uso; previa dinamica (hover) usa um RT
 *   dedicado e so renderiza enquanto o mouse esta sobre um item e durante o retorno suave.
 * - Fundo transparente via SceneColorHDR (canal alpha invertido da engine) + material UI
 *   M_AOA_UI_ItemPreview (Opacity = 1 - A). Luzes do cenario nao iluminam o palco (lighting channel 1).
 * - Sem tick ocioso: UTickableWorldSubsystem so ticka quando ha hover/retorno ativo.
 */
UCLASS()
class UAoaItemPreviewSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static constexpr int32 DefaultResolution = 192;
	static constexpr int32 DefaultMaxTargets = 48;
	static constexpr int32 DefaultDynamicResolution = 256;
	static constexpr int32 MinResolution = 64;
	static constexpr int32 MaxResolution = 512;
	static constexpr int32 MinTargets = 4;
	static constexpr int32 MaxTargets = 128;
	static constexpr float StageFOV = 30.f;
	static constexpr float ReturnLerpSpeed = 10.f;
	static constexpr float DynamicMaxFPS = 30.f;

	static UAoaItemPreviewSubsystem* Get(const UObject* WorldContextObject);

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual bool IsTickable() const override;
	virtual TStatId GetStatId() const override;

	// ---- Configuracao de limites (resolucao / memoria)
	void ConfigureLimits(int32 InResolution, int32 InMaxCachedTargets);
	int32 GetPreviewResolution() const { return PreviewResolution; }
	int32 GetMaxCachedTargets() const { return MaxCachedTargets; }
	int32 GetDynamicResolution() const { return DynamicResolution; }
	static int64 ComputeTargetBytes(int32 Width, int32 Height);
	int64 GetEstimatedMemoryBudgetBytes() const;

	// ---- Estilos por categoria (velocidade/eixo/pose configuraveis)
	void ResetDefaultCategoryStyles();
	void SetCategoryStyle(EAoaItemPreviewCategory Category, const FAoaItemPreviewCategoryStyle& InStyle);
	FAoaItemPreviewCategoryStyle GetCategoryStyle(EAoaItemPreviewCategory Category) const;

	// ---- Cache de previas estaticas (pin/release obrigatorio pelos widgets)
	UTextureRenderTarget2D* AcquirePreview(const FAoaItemPreviewKey& Key);
	void ReleasePreview(const FAoaItemPreviewKey& Key);
	void ReleaseAllPreviewResources();
	void ReleasePreviewCache();

	// ---- Previa dinamica (hover / retorno suave)
	void RequestHover(const FAoaItemPreviewKey& Key);
	void ClearHover(const FAoaItemPreviewKey& Key);
	bool IsHoverActive() const { return bHoverActive; }
	bool IsReturningToPresentation() const { return bReturning; }
	bool IsDynamicActiveForKey(const FAoaItemPreviewKey& Key) const;
	bool IsHoverFor(const FAoaItemPreviewKey& Key) const;
	FAoaItemPreviewKey GetHoverKey() const { return HoverKey; }
	float GetHoverAngleDegrees() const { return HoverAngleDeg; }
	UTextureRenderTarget2D* EnsureDynamicTarget(const FAoaItemPreviewKey& Key);
	UTextureRenderTarget2D* GetDynamicPreviewTarget() const { return DynamicTarget; }
	UMaterialInstanceDynamic* GetDynamicMaterial();
	UMaterialInstanceDynamic* CreatePreviewMaterial(UObject* Outer, UTextureRenderTarget2D* Target);
	void TickPreview(float DeltaSeconds);

	// ---- Helpers de dados/apresentacao
	static FString GetPreviewMeshPath(const FAoaItemDefinition& Def);
	static bool ResolveDefinitionAndKey(const FAoaItemPreviewKey& Key, const FAoaItemDefinition*& OutDef);
	static FAoaItemPreviewEffectParams ComputeEffectParams(int32 EnhancementLevel, int32 RarityTier);
	static FLinearColor GetRarityColor(int32 RarityTier);
	static FString GetRarityName(int32 RarityTier);
	static FString GetCategoryName(EAoaItemPreviewCategory Category);
	static FString FormatItemInfo(const FAoaItemDefinition& Def, const FAoaItemPreviewKey& Key);
	bool HasRenderablePreview(const FAoaItemPreviewKey& Key);

	FAoaItemPreviewStats GetStats() const;
	int32 GetStageActorCount() const { return StageActor ? 1 : 0; }
	int32 GetCaptureComponentCount() const { return StageCapture ? 1 : 0; }
	int32 GetOwnedTargetCount() const { return OwnedTargets.Num() + (DynamicTarget ? 1 : 0); }

protected:
	struct FPreviewCacheSlot
	{
		FString Key;
		int32 Pins = 0;
		double LastUsedSeconds = 0.0;
		int32 Width = 0;
		int32 Height = 0;
	};

	struct FPreviewMeshInfo
	{
		FString Path;
		bool bStatic = false;
		bool bValid = false;
		FBox Bounds = FBox(ForceInit);
	};

	bool EnsureStage();
	bool CanRenderStage() const;
	bool ResolveMeshInfo(const FAoaItemDefinition& Def, FPreviewMeshInfo& OutInfo, bool bAllowCache = true);
	void RenderItem(const FAoaItemPreviewKey& Key, float AngleDeg, UTextureRenderTarget2D* Target, int32 TargetWidth, int32 TargetHeight, bool bDynamic);
	bool ComputeFraming(const FPreviewMeshInfo& Info, const FAoaItemPreviewCategoryStyle& Style, const FQuat& FinalRot, int32 TargetWidth, int32 TargetHeight, float& OutDistance) const;
	void UpdateDynamicMaterialTarget();
	void RenderDynamicNow();

	UPROPERTY() TObjectPtr<AActor> StageActor = nullptr;
	UPROPERTY() TObjectPtr<USceneComponent> StageRoot = nullptr;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StageStaticMesh = nullptr;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> StageSkeletalMesh = nullptr;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StageVfxStatic = nullptr;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> StageVfxSkeletal = nullptr;
	UPROPERTY() TObjectPtr<USceneCaptureComponent2D> StageCapture = nullptr;
	UPROPERTY() TArray<TObjectPtr<UDirectionalLightComponent>> StageLights;
	UPROPERTY() TObjectPtr<UPointLightComponent> StageEffectLight = nullptr;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> DynamicTarget = nullptr;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> DynamicMID = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTextureRenderTarget2D>> OwnedTargets;

	TArray<FPreviewCacheSlot> Slots;
	TMap<FString, int32> KeyToSlot;
	TMap<EAoaItemPreviewCategory, FAoaItemPreviewCategoryStyle> CategoryStyles;
	TMap<FString, FPreviewMeshInfo> MeshInfoCache;
	TMap<FString, bool> MeshAvailabilityCache;

	int32 PreviewResolution = DefaultResolution;
	int32 MaxCachedTargets = DefaultMaxTargets;
	int32 DynamicResolution = DefaultDynamicResolution;

	int32 TotalRenders = 0;
	int32 DynamicRenders = 0;
	int32 CacheHits = 0;
	int32 CacheMisses = 0;
	int32 Evictions = 0;

	/** Chaves recem-adicionadas ao cache: re-render deterministico em 2 fases (prepara malha -> captura no tick seguinte). */
	TArray<FAoaItemPreviewKey> PendingRekeys;
	FAoaItemPreviewKey PreparedRekey;
	FAoaItemPreviewKey HoverKey;
	float HoverAngleDeg = 0.f;
	bool bHoverActive = false;
	bool bReturning = false;
	double DynamicRenderAccumulator = 0.0;
	int32 CurrentDynamicWidth = 0;
	int32 CurrentDynamicHeight = 0;
};
