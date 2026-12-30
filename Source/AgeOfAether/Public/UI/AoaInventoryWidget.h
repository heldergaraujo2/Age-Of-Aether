#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "UI/AoaItemPreviewUi.h"
#include "AoaInventoryWidget.generated.h"

class UAoaInventoryComponent;
class UAoaPreviewSlotButton;
class UAoaItemPreviewSubsystem;
class UMaterialInstanceDynamic;
class UOverlay;
class UAoaEquipmentComponent;
class UAoaMerchantComponent;
class UAoaWalletComponent;
class AAoaCharacter;
class UBorder;
class UTextBlock;
class UButton;
class UCanvasPanel;
class UImage;
class UOverlay;
class UTexture2D;
class UTextureRenderTarget2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaCloseRequested);

/**
 * UI do inventario 8x8 (R03-F/U05): arte Black Steel ORIGINAL do proprietario (PNGs importados em R03-P:
 * moldura_externa, titulo, slot_grade, botoes 4 estados, fechar, slot_equipamento, icones, moldura_preview).
 * Apenas apresenta e SOLICITA operacoes ao dominio; nenhum widget decide saldo/dano/posse.
 * INV-23: feedback de erro dedicado e legivel (FeedbackText) sem alterar dados em falha.
 * Layout escalavel (ScaleBox 1280x720) sem clipping em viewports menores.
 */
UCLASS()
class UAoaInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetContext(AAoaCharacter* InOwner, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment, UAoaMerchantComponent* InMerchant, UAoaWalletComponent* InWallet, UTextureRenderTarget2D* InPreviewRT);

	UFUNCTION(BlueprintCallable, Category = "UI")
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetFeedback(bool bSuccess, const FString& Message);

	UFUNCTION(BlueprintCallable, Category = "UI")
	FString GetFeedbackText() const { return FeedbackString; }

	UFUNCTION(BlueprintCallable, Category = "UI")
	FString GetStatusText() const { return StatusString; }

	UFUNCTION(BlueprintCallable, Category = "UI")
	bool VerifyLayoutWithinBounds(FString& OutViolation) const;

	FORCEINLINE bool IsBuilt() const { return bBuilt; }

	/** Estado da visualizacao 3D de itens (para testes/telemetria). */
	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	FString GetSelectedItemInfo() const { return SelectedItemInfoString; }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	int32 GetItemPreviewSlotCount() const { return GridVisuals.Num(); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	int32 GetEquippedPreviewSlotCount() const;

	/** Hooks de verificacao PIE/automation do hover 3D (sem simular mouse fisico). */
	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevHoverFirstItem();

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevUnhoverFirstItem();

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevHoverEquipSlot(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevUnhoverEquipSlot(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevSelectEquipSlot(int32 Index);

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevHoverItemDefinition(FName DefinitionId);

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevUnhoverItemDefinition(FName DefinitionId);

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevMoveFirst() { OnMoveFirst(); }

	/** Move a primeira instancia de uma definicao para celula (X,Y) via dominio e atualiza as previas. */
	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	bool DevMoveItemToDefinition(FName DefinitionId, int32 X, int32 Y);

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevUnequipArmorSet() { OnUnequipArmorSet(); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	FString DevPreviewDiagnostics() const;

	/** Libera pinos/MIDs de previa (chamado no fechamento/destruicao da janela). */
	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void ReleasePreviewResources() { ReleaseItemPreviews(); }

	// Controles (operacoes reais sobre o dominio; feedback dedicado)
	UFUNCTION() void OnAddTestItem();
	UFUNCTION() void OnRemoveOne();
	UFUNCTION() void OnSplitFirst();
	UFUNCTION() void OnMergeFirstTwo();
	UFUNCTION() void OnMoveFirst();
	UFUNCTION() void OnEquipFirst();
	UFUNCTION() void OnUnequipWeapon();
	UFUNCTION() void OnUnequipShield();
	UFUNCTION() void OnUnequipArmorSet();
	UFUNCTION() void OnUnequipWings();
	UFUNCTION(BlueprintCallable, Category = "UI") void OnUnequipSlot(EAoaEquipmentSlot InSlot);
	UFUNCTION() void OnCloseClicked();

	FOnAoaCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaEquipmentComponent> Equipment = nullptr;
	UPROPERTY() TObjectPtr<UAoaMerchantComponent> Merchant = nullptr;
	UPROPERTY() TObjectPtr<UAoaWalletComponent> Wallet = nullptr;
	UPROPERTY() TObjectPtr<UTextureRenderTarget2D> PreviewRT = nullptr;

	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TArray<TObjectPtr<UImage>> CellImages;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> CellLabels;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatsPanelText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> WeaponLabel = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ShieldLabel = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> EquipmentText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ItemInfoText = nullptr;
	UPROPERTY() TObjectPtr<UImage> PreviewImage = nullptr;
	UPROPERTY() TObjectPtr<UImage> WeaponIcon = nullptr;
	UPROPERTY() TObjectPtr<UImage> ShieldIcon = nullptr;
	UPROPERTY() TArray<TObjectPtr<UImage>> EquipIcons;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMIDs;
	UPROPERTY() TArray<TObjectPtr<UImage>> EquipPreviewImages;
	UPROPERTY() TArray<TObjectPtr<UAoaPreviewSlotButton>> GridButtons;
	UPROPERTY() TArray<TObjectPtr<UAoaPreviewSlotButton>> EquipButtons;
	UPROPERTY() TObjectPtr<UButton> ButtonClose = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonAdd = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonEquip = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonUnequipW = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonUnequipS = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonUnequipArmor = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonUnequipWings = nullptr;

	bool bBuilt = false;
	FString StatusString;
	FString FeedbackString;
	FString SelectedItemInfoString;

	struct FItemVisual
	{
		FGuid InstanceId;
		FAoaItemPreviewKey Key;
		FAoaPreviewBinding Binding;
		TWeakObjectPtr<UImage> Image;
		TWeakObjectPtr<UAoaPreviewSlotButton> Button;
		bool bShowingDynamic = false;
	};
	TArray<FItemVisual> GridVisuals;
	TArray<FAoaPreviewBinding> EquipBindings;
	TArray<FAoaItemPreviewKey> EquipKeys;
	TArray<bool> EquipHasItem;
	TArray<bool> EquipShowingDynamic;
	FAoaPreviewBinding SelectedBinding;
	FAoaItemPreviewKey SelectedKey;
	FName SelectedDefId;
	bool bHasSelected = false;
	bool bWasHovering = false;
	bool bHoverInfoActive = false;
	FName HoverInfoDefId;
	FAoaItemPreviewKey HoverInfoKey;
	FGuid LastGridHoveredId;
	bool bPostShowRefresh = false;
	int32 PostShowRefreshTicks = 0;

	UAoaItemPreviewSubsystem* GetPreviewSubsystem() const;
	FItemVisual* FindGridVisual(const FGuid& InstanceId);
	void ReleaseItemPreviews();
	void RebuildItemVisuals(const FAoaInventorySnapshot& Snap);
	void RefreshSelectedPreview();
	void RefreshItemInfoText(bool bHover);
	void SelectKey(const FAoaItemPreviewKey& Key, FName DefId);
	void OnGridHovered(const FGuid& InstanceId);
	void OnGridUnhovered(const FGuid& InstanceId);
	void OnGridClicked(const FGuid& InstanceId);
	void OnEquipHovered(int32 Index);
	void OnEquipUnhovered(int32 Index);
	void OnEquipClicked(int32 Index);
	void UpdateItemHoverVisuals();

	UTexture2D* LoadArt(const TCHAR* AssetName);
	UImage* MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size);
	UTextBlock* MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false);
	UButton* MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size);

	void BuildTree();
};
