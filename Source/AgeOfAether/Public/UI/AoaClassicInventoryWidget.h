#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicInventoryWidget.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;
class UAoaEquipmentComponent;
class UAoaWalletComponent;
class UCanvasPanel;
class UTextBlock;
class UImage;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicInventoryCloseRequested);

/**
 * Inventario no estilo original MU Online Season 6 (OGOCX):
 * moldura gotica de pedra (newui_item_back01/02/03), slots de equipamento com placeholders originais
 * (newui_item_fairy/cap/wing/weapon/upper/gloves/lower/boots/necklace/ring), grade 8x8 com celulas
 * newui_item_box, campo Zen (newui_item_money) e botoes de rodape. Funcionalidade real: clique em item
 * + clique em slot equipa; clique em slot equipado desequipa; botao X fecha.
 */
UCLASS()
class UAoaClassicInventoryWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment, UAoaWalletComponent* InWallet);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetInfoText() const { return InfoString; }
	UFUNCTION(BlueprintCallable, Category = "UI") void DevSelectItemIndex(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI") void DevEquipSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevUnequipDomainSlot(int32 SlotIndex);
	/** UE-CP-120: usa o item selecionado (ex.: Tomo de Magias) e retorna o feedback. */
	UFUNCTION(BlueprintCallable, Category = "UI") FString DevUseSelected();
	UFUNCTION() void OnCloseClicked();
	UFUNCTION() void OnRepairClicked();
	UFUNCTION() void OnExpandClicked();
	UFUNCTION() void OnJewelsClicked();
	UFUNCTION() void OnUseClicked();

	FOnAoaClassicInventoryCloseRequested OnCloseRequested;

protected:
	struct FSlotVisual
	{
		EAoaEquipmentSlot EquipSlot = EAoaEquipmentSlot::None;
		FVector2D Pos = FVector2D::ZeroVector;
		FVector2D Size = FVector2D::ZeroVector;
		TWeakObjectPtr<UButton> HitButton;
	};

	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaEquipmentComponent> Equipment = nullptr;
	UPROPERTY() TObjectPtr<UAoaWalletComponent> Wallet = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UImage> EquipmentLayer = nullptr;
	UPROPERTY() TArray<TObjectPtr<UImage>> GridBoxImages;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ZenText = nullptr;

	bool bBuilt = false;
	FString SummaryString;
	FString InfoString;
	FString Feedback;
	bool bFeedbackError = false;
	FGuid SelectedInstanceId;
	TArray<FSlotVisual> EquipSlots;
	TArray<FVector2D> GridCells; // 64 posicoes
	FVector2D GridOrigin = FVector2D::ZeroVector;
	float CellPx = 25.f;

	UTexture2D* LoadLegacy(const FString& Name);
	UTexture2D* LoadCI(const FString& Name);
	void BuildTree();
	void LayoutGrid();
	void RebuildItemLayer();
	void SetFeedback(const FString& Msg, bool bError);
	void SelectItem(const FGuid& Id);
	void HandleSlotClicked(int32 SlotIndex);
	void EquipSelected();
	void UnequipSlot(EAoaEquipmentSlot Slot);
	const FSlotVisual* FindSlotByEquip(EAoaEquipmentSlot Slot) const;
};
