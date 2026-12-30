#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaHudWidget.generated.h"

class UCanvasPanel;
class UCanvasPanelSlot;
class UImage;
class UTextBlock;
class UTexture2D;
class AAoaCharacter;
class UAoaClientButton;

/**
 * HUD principal U09.2 no estilo do cliente original (Interface/OGOCX_HD_HUD + OGOCX_HD_UI do acervo):
 * barra inferior com slots Q/W/E/R + 1..5, orbes de HP/MP com preenchimento liquido, barras SD/AG,
 * botoes de menu, barra de XP, localizacao no topo esquerdo e painel de status em moldura escura opaca.
 */
UCLASS()
class UAoaHudWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void RefreshHud(AAoaCharacter* Char, double NowSeconds);
	void ShowToast(const FString& Message, bool bHighlight);
	void ClearToast();
	void SetPositionOverride(const FVector& Pos);
	/** UE-CP-102: resumo do emblema 8x8 da guilda exibido no HUD (para testes). */
	UFUNCTION(BlueprintCallable, Category = "HUD")
	FString GetEmblemSummary() const { return EmblemSummary; }
	// UE-CP-119: botao "Voar Rapido" (5 velocidades; cada clique aumenta a velocidade de voo)
	UFUNCTION(BlueprintCallable, Category = "HUD")
	FString GetFlightButtonSummary() const { return FlightButtonSummary; }
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool ClickFlightButton();
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool PressFlightButton();
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool IsPointerOverFlightButton() const;
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool IsAbsolutePositionOverFlightButton(const FVector2D& AbsPosition) const;
	UFUNCTION(BlueprintCallable, Category = "HUD")
	bool GetFlightButtonScreenCenter(FVector2D& OutViewportPos) const;

	// UE-CP-121: hotbar de pocoes (Q/W/E/R), skills (1..5), area segura/flutuacao e numeros de dano flutuantes
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetPotionSlotSummary() const { return PotionSlotSummary; }
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetSkillSlotSummary() const { return SkillSlotSummary; }
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetDamageTextSummary() const { return DamageTextSummary; }
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetHudGameplaySummary() const { return HudGameplaySummary; }
	UFUNCTION(BlueprintCallable, Category = "HUD") FString GetZoneText() const { return ZoneTextString; }

protected:
	virtual void NativeOnInitialized() override;
	void BuildTree();
	void UpdateFloatingDamageTexts(AAoaCharacter* Char, double NowSeconds);

	UTexture2D* LoadTex(const TCHAR* Name);
	UImage* AddImage(const TCHAR* TexName, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Tint = FLinearColor::White);
	UImage* AddImageUV(const TCHAR* TexName, const FVector2D& Pos, const FVector2D& Size, const FBox2d& UV);
	UTextBlock* AddText(const FString& Text, const FVector2D& Pos, const FVector2D& Size, int32 FontSize, const FLinearColor& Color, bool bBold, bool bCenter);
	void UpdateLiquid(UImage* Liquid, UCanvasPanelSlot* InSlot, UTexture2D* Tex, const FVector2D& Pos, const FVector2D& Size, float Ratio);
	void UpdateEmblem(const class UAoaSocialComponent* Soc);

	UPROPERTY()
	TObjectPtr<UCanvasPanel> RootCanvas;

	UPROPERTY()
	TObjectPtr<UImage> HpLiquid;
	UPROPERTY()
	TObjectPtr<UImage> MpLiquid;
	UPROPERTY()
	TObjectPtr<UImage> SdLiquid;
	UPROPERTY()
	TObjectPtr<UImage> AgLiquid;
	UPROPERTY()
	TObjectPtr<UImage> ExpFill;

	UPROPERTY()
	TObjectPtr<UTexture2D> TexHpLiquid;
	UPROPERTY()
	TObjectPtr<UTexture2D> TexMpLiquid;
	UPROPERTY()
	TObjectPtr<UTexture2D> TexSdLiquid;
	UPROPERTY()
	TObjectPtr<UTexture2D> TexAgLiquid;
	UPROPERTY()
	TObjectPtr<UTexture2D> TexExpFill;

	UPROPERTY()
	TObjectPtr<UTextBlock> LocationText;
	UPROPERTY()
	TObjectPtr<UTextBlock> NameText;
	UPROPERTY()
	TObjectPtr<UTextBlock> VitalsText;
	UPROPERTY()
	TObjectPtr<UTextBlock> StatsText;
	UPROPERTY()
	TObjectPtr<UTextBlock> TargetText;
	UPROPERTY()
	TObjectPtr<UTextBlock> CombatText;
	UPROPERTY()
	TObjectPtr<UTextBlock> SkillsText;
	UPROPERTY()
	TObjectPtr<UTextBlock> HpOrbText;
	UPROPERTY()
	TObjectPtr<UTextBlock> MpOrbText;
	UPROPERTY()
	TObjectPtr<UTextBlock> LevelText;
	UPROPERTY()
	TObjectPtr<UTextBlock> ToastText;
	UPROPERTY()
	TObjectPtr<UTextBlock> EventText;
	UPROPERTY()
	TObjectPtr<UTextBlock> SocialText;
	UPROPERTY()
	TObjectPtr<UTextBlock> ChatText;
	// UE-CP-121: elementos dinamicos da hotbar (pocoes Q/W/E/R, skills 1..5), area segura e dano flutuante
	UPROPERTY() TArray<TObjectPtr<UImage>> PotionSlotIcons;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> PotionSlotCounts;
	UPROPERTY() TArray<TObjectPtr<UImage>> SkillSlotFrames;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> SkillSlotLabels;
	UPROPERTY() TObjectPtr<UTextBlock> ZoneText = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> FloatingTextPool;
	FString PotionSlotSummary;
	FString SkillSlotSummary;
	FString DamageTextSummary;
	FString HudGameplaySummary;
	FString ZoneTextString;

	// UE-CP-119: botao "Voar Rapido" do HUD (visivel apenas com as Asas de Dragao equipadas)
	UPROPERTY()
	TObjectPtr<UAoaClientButton> FlightButton = nullptr;
	UPROPERTY()
	TObjectPtr<UTextBlock> FlightButtonText = nullptr;
	TWeakObjectPtr<AAoaCharacter> LastChar;
	FString FlightButtonSummary;

	// UE-CP-102: emblema 8x8 da guilda (Mark[32], 64 celulas de 5 px) no painel de status do HUD
	UPROPERTY()
	TObjectPtr<class UBorder> EmblemFrame;
	UPROPERTY()
	TArray<TObjectPtr<UImage>> EmblemCells;
	FString EmblemSummary;

	UCanvasPanelSlot* HpLiquidSlot = nullptr;
	UCanvasPanelSlot* MpLiquidSlot = nullptr;
	UCanvasPanelSlot* SdLiquidSlot = nullptr;
	UCanvasPanelSlot* AgLiquidSlot = nullptr;
	UCanvasPanelSlot* ExpFillSlot = nullptr;

	FVector2D HpPos = FVector2D(580.f, 1244.f);
	FVector2D HpSize = FVector2D(196.f, 170.f);
	FVector2D MpPos = FVector2D(1500.f, 1244.f);
	FVector2D MpSize = FVector2D(196.f, 170.f);
	FVector2D SdPos = FVector2D(788.f, 1252.f);
	FVector2D SdSize = FVector2D(54.f, 134.f);
	FVector2D AgPos = FVector2D(1704.f, 1252.f);
	FVector2D AgSize = FVector2D(54.f, 134.f);
	FVector2D ExpPos = FVector2D(60.f, 1420.f);
	FVector2D ExpSize = FVector2D(1500.f, 10.f);

	bool bBuilt = false;
	bool bHasPositionOverride = false;
	FVector PositionOverride = FVector::ZeroVector;
};
