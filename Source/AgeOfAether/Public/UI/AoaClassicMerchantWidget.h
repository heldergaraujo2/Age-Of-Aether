#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicMerchantWidget.generated.h"

class AAoaCharacter;
class UAoaMerchantComponent;
class UAoaInventoryComponent;
class UAoaEquipmentComponent;
class UAoaWalletComponent;
class AAoaMerchantActor;
class UCanvasPanel;
class UTextBlock;
class UImage;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicMerchantCloseRequested);

/**
 * Janela de NPC / Merchant no estilo original MU Online Season 6:
 * moldura gotica de pedra, grade de estoque (celulas newui_item_box), campo Zen (newui_item_money),
 * botoes de rodape originais. Compra/venda reais via UAoaMerchantComponent.
 */
UCLASS()
class UAoaClassicMerchantWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner, AAoaMerchantActor* InActor, UAoaMerchantComponent* InMerchant, UAoaWalletComponent* InWallet, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI") void DevSelectStockIndex(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevBuySelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevSellFirst();
	UFUNCTION() void OnBuyClicked();
	UFUNCTION() void OnSellClicked();
	UFUNCTION() void OnRepairClicked();
	UFUNCTION() void OnInventoryClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicMerchantCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<AAoaMerchantActor> OwnerActor = nullptr;
	UPROPERTY() TObjectPtr<UAoaMerchantComponent> Merchant = nullptr;
	UPROPERTY() TObjectPtr<UAoaWalletComponent> Wallet = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaEquipmentComponent> Equipment = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ZenText = nullptr;

	bool bBuilt = false;
	FString SummaryString;
	FString Feedback;
	bool bFeedbackError = false;
	FName SelectedDefId;
	TArray<FName> StockOrder;
	TArray<int32> StockPages;
	int32 StockPage = 0;
	FVector2D GridOrigin = FVector2D::ZeroVector;
	float CellPx = 25.f;

	UTexture2D* LoadLegacy(const FString& Name);
	UTexture2D* LoadCI(const FString& Name);
	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
	bool BuySelectedInternal();
	bool SellFirstInternal();
};
