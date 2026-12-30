#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClassicMinimapWidget.generated.h"

class AAoaCharacter;
class UCanvasPanel;
class UTextBlock;
class UTexture2D;

/**
 * Minimapa (radar) classico no HUD (tecla Tab): mapa local com jogador ao centro, inimigos (AAoaEnemyActor),
 * NPCs/mercadores (AAoaMerchantActor), portais de arena (AAoaArenaPortalActor), nome da regiao e tile MU.
 * UE-CP-103: fundo com a textura real mini_map do mundo (T_LOR/T_DGN/T_DEV/T_NOR/T_TAR_mini_map) recortada
 * por UV conforme a posicao/alcance do jogador, com fallback para fundo escuro + grade.
 * Config: runtime.json -> "minimap" (enabled, size, range, show_enemies, show_npcs, show_portals, update_interval,
 * use_texture, show_grid, texture_opacity).
 */
UCLASS()
class UAoaClassicMinimapWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;

	void SetContext(AAoaCharacter* InOwner);
	void ReloadConfig();
	void RefreshNow();

	UFUNCTION(BlueprintCallable, Category = "UI|Minimap") void DevSetRange(int32 NewRange);
	UFUNCTION(BlueprintCallable, Category = "UI|Minimap") void DevSetSize(int32 NewSize);
	UFUNCTION(BlueprintCallable, Category = "UI|Minimap") void DevSetUseTexture(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = "UI|Minimap") void DevSetShowGrid(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = "UI|Minimap") void DevReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "UI|Minimap") FString GetSummary() const { return SummaryString; }

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> RegionText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> CoordText = nullptr;

	bool bBuilt = false;
	bool bConfigEnabled = true;
	int32 Size = 190;
	int32 Range = 7000;
	bool bShowEnemies = true;
	bool bShowNpcs = true;
	bool bShowPortals = true;
	bool bUseTexture = true;
	bool bShowGrid = true;
	float TextureOpacity = 1.0f;
	float UpdateInterval = 0.2f;
	float TickAccum = 0.f;
	int32 LastEnemies = 0;
	int32 LastNpcs = 0;
	int32 LastPortals = 0;
	FString LastRegion;
	FString SummaryString;
	// UE-CP-103: texturas reais mini_map dos mapas originais preservados no projeto
	UPROPERTY() TMap<int32, TObjectPtr<UTexture2D>> MapTextures;
	UTexture2D* LoadMapTexture(int32 MuMap);
	FString GetMapTextureName(int32 MuMap) const;

	void BuildTree();
	void DrawRadar();
};
