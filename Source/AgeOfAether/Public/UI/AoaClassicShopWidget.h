#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicShopWidget.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;
class UAoaWalletComponent;
class UCanvasPanel;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicShopCloseRequested);

/** MU Item Shop (X) em estilo gótico original Season 6; catálogo do registro de itens do projeto com compra real em Zen. */
UCLASS()
class UAoaClassicShopWidget : public UUserWidget
{
	GENERATED_BODY()
public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;
	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	void SetContext(AAoaCharacter* InOwner, UAoaInventoryComponent* InInventory, UAoaWalletComponent* InWallet);
	void RefreshFromModel();
	void HandleWalletChanged(int64 NewBalance);

	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevBuyDefinition(const FString& DefinitionId);
	UFUNCTION(BlueprintCallable, Category = "UI") void DevSetCategory(int32 NewCat);
	UFUNCTION(BlueprintCallable, Category = "UI") void DevNextPage();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevPrevPage();
	UFUNCTION() void OnCloseClicked();
	FOnAoaClassicShopCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaWalletComponent> Wallet = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ZenText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;

	bool bBuilt = false;
	int32 Category = 0;
	int32 Page = 0;
	FString Info;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;

	UTexture2D* LoadLegacy(const FString& Name);
	int32 PriceFor(const FAoaItemDefinition& Def) const;
	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
	bool BuyInternal(FName DefId);
};
