#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/AoaItemPreviewUi.h"
#include "AoaMerchantWidget.generated.h"

class UAoaInventoryComponent;
class UAoaPreviewSlotButton;
class UAoaItemPreviewSubsystem;
class UMaterialInstanceDynamic;
class UAoaEquipmentComponent;
class UAoaMerchantComponent;
class UAoaWalletComponent;
class AAoaCharacter;
class UTextBlock;
class UButton;
class UCanvasPanel;
class UImage;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaMerchantCloseRequested);

/**
 * UI da loja do comerciante de teste (U06) com arte Black Steel ORIGINAL (janela_loja, card_loja, botoes
 * 4 estados, icones moedas/carteira/carrinho). Apenas solicita compra/venda ao dominio e apresenta o
 * resultado; preco/saldo/estoque exibidos vem do UAoaMerchantComponent/UAoaWalletComponent.
 */
UCLASS()
class UAoaMerchantWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1000.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetContext(AAoaCharacter* InOwner, UAoaMerchantComponent* InMerchant, UAoaWalletComponent* InWallet, UAoaInventoryComponent* InInventory, UAoaEquipmentComponent* InEquipment);

	UFUNCTION(BlueprintCallable, Category = "UI")
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI")
	void SetFeedback(bool bSuccess, const FString& Message);

	UFUNCTION(BlueprintCallable, Category = "UI")
	FString GetFeedbackText() const { return FeedbackString; }

	UFUNCTION(BlueprintCallable, Category = "UI")
	bool VerifyLayoutWithinBounds(FString& OutViolation) const;

	FORCEINLINE bool IsBuilt() const { return bBuilt; }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	FString GetSelectedItemInfo() const { return SelectedItemInfoString; }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	int32 GetPreviewSlotCount() const { return RowHasPreview.Num(); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void ReleasePreviewResources() { ReleaseRowPreviews(); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevHoverRow(int32 RowIndex) { OnRowHovered(RowIndex); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevUnhoverRow(int32 RowIndex) { OnRowUnhovered(RowIndex); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevSelectRow(int32 RowIndex) { OnRowClicked(RowIndex); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevBuyFirstRow() { OnBuyRow0(); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevSellFirst() { OnSellFirst(); }

	UFUNCTION() void OnBuyRow0();
	UFUNCTION() void OnBuyRow1();
	UFUNCTION() void OnBuyRow2();
	UFUNCTION() void OnBuyRow3();
	UFUNCTION() void OnSellFirst();
	UFUNCTION() void OnCloseClicked();

	FOnAoaMerchantCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaMerchantComponent> Merchant = nullptr;
	UPROPERTY() TObjectPtr<UAoaWalletComponent> Wallet = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaEquipmentComponent> Equipment = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowNameTexts;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowPriceTexts;
	UPROPERTY() TArray<TObjectPtr<UImage>> RowIcons;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> WalletText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ItemInfoText = nullptr;
	UPROPERTY() TObjectPtr<UImage> SelectedPreviewImage = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonSell = nullptr;
	UPROPERTY() TObjectPtr<UButton> ButtonClose = nullptr;
	UPROPERTY() TArray<TObjectPtr<UImage>> RowPreviewImages;
	UPROPERTY() TArray<TObjectPtr<UAoaPreviewSlotButton>> RowButtons;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMIDs;

	bool bBuilt = false;
	FString FeedbackString;
	FString SelectedItemInfoString;
	TArray<FAoaPreviewBinding> RowBindings;
	TArray<FAoaItemPreviewKey> RowKeys;
	TArray<bool> RowHasPreview;
	TArray<bool> RowShowingDynamic;
	FAoaPreviewBinding SelectedBinding;
	FAoaItemPreviewKey SelectedKey;
	FName SelectedDefId;
	int32 SelectedRow = 0;
	bool bHasSelected = false;
	bool bHoverInfoActive = false;
	FName HoverInfoDefId;
	FAoaItemPreviewKey HoverInfoKey;
	bool bPostShowRefresh = false;
	int32 PostShowRefreshTicks = 0;

	UAoaItemPreviewSubsystem* GetPreviewSubsystem() const;
	void ReleaseRowPreviews();
	void OnRowHovered(int32 RowIndex);
	void OnRowUnhovered(int32 RowIndex);
	void OnRowClicked(int32 RowIndex);
	void RefreshSelectedPreview();
	void RefreshItemInfoText(bool bHover);
	void UpdateHoverVisuals();

	UTexture2D* LoadArt(const TCHAR* AssetName);
	UImage* MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size);
	UTextBlock* MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false);
	UButton* MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size);
	void BuildTree();
	void BuyRow(int32 RowIndex);
};
