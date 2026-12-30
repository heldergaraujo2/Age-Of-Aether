#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/AoaItemPreviewUi.h"
#include "AoaTradeWidget.generated.h"

class AAoaCharacter;
class UAoaPreviewSlotButton;
class UAoaItemPreviewSubsystem;
class UMaterialInstanceDynamic;
class UAoaTradeComponent;
class UCanvasPanel;
class UImage;
class UButton;
class UTextBlock;
class UTexture2D;
struct FAoaSecureTradeResult;

DECLARE_MULTICAST_DELEGATE(FOnAoaTradePanelCloseRequested);

/** U10: painel de Troca segura local (T). Apresenta UAoaTradeComponent e solicita ofertas/confirmacoes;
 *  o parceiro e local/sintetico (sem rede). Nenhuma transferencia acontece no widget. */
UCLASS()
class UAoaTradeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1040.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner);
	void RefreshFromModel();
	void SetFeedback(bool bSuccess, const FString& Message);
	FString GetFeedbackText() const { return FeedbackString; }
	bool VerifyLayoutWithinBounds(FString& OutViolation) const;
	bool IsBuilt() const { return bBuilt; }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	FString GetSelectedItemInfo() const { return SelectedItemInfoString; }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	int32 GetPreviewSlotCount() const;

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void ReleasePreviewResources() { ReleaseTradePreviews(); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevHoverPartner(int32 Index) { OnPreviewHovered(false, Index); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevUnhoverPartner(int32 Index) { OnPreviewUnhovered(false, Index); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevSelectPartner(int32 Index) { OnPreviewClicked(false, Index); }

	UFUNCTION(BlueprintCallable, Category = "UI|ItemPreview")
	void DevOfferFirstItem() { OnOfferItem(); }

	UFUNCTION() void OnOfferItem();
	UFUNCTION() void OnOfferGold();
	UFUNCTION() void OnClearOffer();
	UFUNCTION() void OnConfirmMine();
	UFUNCTION() void OnConfirmPartner();
	UFUNCTION() void OnCancelTrade();
	UFUNCTION() void OnCloseClicked();

	FOnAoaTradePanelCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaTradeComponent> Trade = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> MyOfferText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> MyStatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PartnerOfferText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PartnerStatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> HistoryText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ItemInfoText = nullptr;
	UPROPERTY() TArray<TObjectPtr<UImage>> MyPreviewImages;
	UPROPERTY() TArray<TObjectPtr<UImage>> PartnerPreviewImages;
	UPROPERTY() TArray<TObjectPtr<UAoaPreviewSlotButton>> PreviewButtons;
	UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMIDs;

	bool bBuilt = false;
	FString FeedbackString;
	FString SelectedItemInfoString;
	TArray<FAoaPreviewBinding> MyBindings;
	TArray<FAoaPreviewBinding> PartnerBindings;
	TArray<FAoaItemPreviewKey> MyKeys;
	TArray<FAoaItemPreviewKey> PartnerKeys;
	TArray<bool> MyHasItem;
	TArray<bool> PartnerHasItem;
	TArray<bool> MyShowingDynamic;
	TArray<bool> PartnerShowingDynamic;
	FAoaItemPreviewKey SelectedKey;
	FName SelectedDefId;
	bool bHasSelected = false;
	bool bHoverInfoActive = false;
	FName HoverInfoDefId;
	FAoaItemPreviewKey HoverInfoKey;
	bool bPostShowRefresh = false;
	int32 PostShowRefreshTicks = 0;

	UAoaItemPreviewSubsystem* GetPreviewSubsystem() const;
	void ReleaseTradePreviews();
	void OnPreviewHovered(bool bMine, int32 Index);
	void OnPreviewUnhovered(bool bMine, int32 Index);
	void OnPreviewClicked(bool bMine, int32 Index);
	void RefreshItemInfoText(bool bHover);
	void UpdateHoverVisuals();

	UTexture2D* LoadArt(const TCHAR* AssetName);
	UImage* MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size);
	UTextBlock* MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false);
	UButton* MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size);
	void BuildTree();
	void Report(const FAoaSecureTradeResult& R);
};
