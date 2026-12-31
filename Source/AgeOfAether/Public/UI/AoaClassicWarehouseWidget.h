#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicWarehouseWidget.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;
class UAoaWarehouseSubsystem;
class UCanvasPanel;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicWarehouseCloseRequested);

/**
 * Armazem (Warehouse) classico MU Season 6 (tecla Z): grade 8x15 por pagina (pagina 2 = slots 120..239
 * liberada pela Vault Expansion Certificate / mu.7331), lista do inventario (mochila), botoes
 * Guardar / Retirar e persistencia real no DataServer dedicado (C1 05:00 / C2 05:30).
 */
UCLASS()
class UAoaClassicWarehouseWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString GetDetailsText() const { return DetailsString; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString GetEquipmentSummary() const { return EquipSummary; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString GetSelectedEnhancement() const { return SelectedEnhancement; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString DevDepositIndex(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString DevWithdrawSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") void DevSelectInventoryIndex(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") void DevSelectWarehouseSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") void DevSetPage(int32 NewPage);
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") void DevReload();
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString DevGrantExpand();
	UFUNCTION(BlueprintCallable, Category = "UI|Warehouse") FString DevExpand();
	UFUNCTION() void OnDepositClicked();
	UFUNCTION() void OnWithdrawClicked();
	UFUNCTION() void OnExpandClicked();
	UFUNCTION() void OnGrantClicked();
	UFUNCTION() void OnReloadClicked();
	UFUNCTION() void OnPrevPageClicked();
	UFUNCTION() void OnNextPageClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicWarehouseCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaWarehouseSubsystem> WhSys = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> EquipText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;

	bool bBuilt = false;
	int32 Page = 0;
	int32 InvPage = 0;
	FGuid SelectedInvId;
	int32 SelectedSlot = -1;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString DetailsString;
	FString EquipSummary;
	FString SelectedEnhancement;
	FString LastPanelRevision;
	float TickAccum = 0.f;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;

	UTexture2D* LoadTex(const FString& Path);
	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};
