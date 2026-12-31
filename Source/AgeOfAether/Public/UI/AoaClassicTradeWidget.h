#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicTradeWidget.generated.h"

class AAoaCharacter;
class UAoaTradeComponent;
class UAoaInventoryComponent;
class UAoaWalletComponent;
class UCanvasPanel;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicTradeCloseRequested);

/** Troca (Trade) no estilo original MU Online Season 6: janela gotica com oferta do jogador, oferta do parceiro, Zen e confirmacao bilateral. */
UCLASS()
class UAoaClassicTradeWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner, UAoaTradeComponent* InTrade, UAoaInventoryComponent* InInventory, UAoaWalletComponent* InWallet);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevOfferFirstInventoryItem();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevConfirmMine();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevConfirmPartner();
	UFUNCTION() void OnOfferGoldClicked();
	UFUNCTION() void OnClearOfferClicked();
	UFUNCTION() void OnConfirmMineClicked();
	UFUNCTION() void OnConfirmPartnerClicked();
	UFUNCTION() void OnCancelClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicTradeCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaTradeComponent> Trade = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaWalletComponent> Wallet = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> MyGoldText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PartnerGoldText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;

	bool bBuilt = false;
	FString SummaryString;
	FString Feedback;
	bool bFeedbackError = false;
	FVector2D MyGridOrigin = FVector2D::ZeroVector;
	FVector2D PartnerGridOrigin = FVector2D::ZeroVector;
	FVector2D BagOrigin = FVector2D::ZeroVector;
	float CellPx = 22.f;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;

	UTexture2D* LoadLegacy(const FString& Name);
	UTexture2D* LoadCI(const FString& Name);
	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
	bool OfferFirstInternal();
	bool ConfirmMineInternal();
	bool ConfirmPartnerInternal();
};
