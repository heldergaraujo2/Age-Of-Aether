#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/AoaItemPreviewUi.h"
#include "AoaStatusWidget.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;
class UAoaEquipmentComponent;
class UAoaItemPreviewSubsystem;
class UAoaPreviewSlotButton;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UButton;
class UTexture2D;
class UMaterialInstanceDynamic;

DECLARE_MULTICAST_DELEGATE(FOnAoaStatusCloseRequested);

/**
 * Janela de Status do personagem (interface original HD:ui_status_frame + arte Black Steel):
 * atributos reais do dominio + 8 slots de equipamento com previa 3D individual (hover gira o item
 * e mostra informacoes reais; clique seleciona para a previa maior).
 */
UCLASS()
class UAoaStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 860.f;
	static constexpr float DesignHeight = 540.f;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetContext(AAoaCharacter* InOwner);

	UFUNCTION(BlueprintCallable, Category = "UI")
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	FString GetSelectedItemInfo() const { return SelectedItemInfoString; }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	int32 GetEquippedPreviewCount() const;

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	FString GetStatusSummary() const { return StatusSummaryString; }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void ReleasePreviewResources() { ReleasePreviews(); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevHoverEquipSlot(int32 Index) { OnEquipHovered(Index); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevUnhoverEquipSlot(int32 Index) { OnEquipUnhovered(Index); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevSelectEquipSlot(int32 Index) { OnEquipClicked(Index); }

	UFUNCTION(BlueprintCallable, Category = "UI")
	bool VerifyLayoutWithinBounds(FString& OutViolation) const;

	FORCEINLINE bool IsBuilt() const { return bBuilt; }

	UFUNCTION() void OnCloseClicked();

	FOnAoaStatusCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TArray<TObjectPtr<UImage>> EquipPreviewImages;
	UPROPERTY() TArray<TObjectPtr<UAoaPreviewSlotButton>> EquipButtons;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMIDs;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> SummaryText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ItemInfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> EquipmentText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> HintText = nullptr;
	UPROPERTY() TObjectPtr<UImage> SelectedPreviewImage = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonClose = nullptr;

	bool bBuilt = false;
	FString StatusSummaryString;
	FString SelectedItemInfoString;
	TArray<FAoaPreviewBinding> EquipBindings;
	TArray<FAoaItemPreviewKey> EquipKeys;
	TArray<bool> EquipHasItem;
	TArray<bool> EquipShowingDynamic;
	FAoaPreviewBinding SelectedBinding;
	FAoaItemPreviewKey SelectedKey;
	FName SelectedDefId;
	bool bHasSelected = false;
	bool bHoverInfoActive = false;
	FName HoverInfoDefId;
	FAoaItemPreviewKey HoverInfoKey;
	bool bPostShowRefresh = false;
	int32 PostShowRefreshTicks = 0;

	UTexture2D* LoadArt(const TCHAR* AssetName);
	UImage* MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size);
	UTextBlock* MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false);
	UButton* MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size);
	void BuildTree();

	UAoaItemPreviewSubsystem* GetPreviewSubsystem() const;
	void ReleasePreviews();
	void RefreshSelectedPreview();
	void RefreshItemInfoText(bool bHover);
	void SelectKey(const FAoaItemPreviewKey& Key, FName DefId);
	void OnEquipHovered(int32 Index);
	void OnEquipUnhovered(int32 Index);
	void OnEquipClicked(int32 Index);
	void UpdateHoverVisuals();
};
