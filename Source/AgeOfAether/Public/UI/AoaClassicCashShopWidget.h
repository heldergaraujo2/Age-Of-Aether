#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "World/AoaCashShopSubsystem.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicCashShopWidget.generated.h"

class AAoaCharacter;
class UAoaCashShopSubsystem;
class UCanvasPanel;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicCashShopCloseRequested);

/** MU Cash Shop clássico (tecla X): produtos e pacotes originais de cashshop.json, compra real com Cash Points. */
UCLASS()
class UAoaClassicCashShopWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") int64 GetCashBalance() const;
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") void DevSetTab(int32 NewTab);
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") void DevNextPage();
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") void DevPrevPage();
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") FString DevBuyProduct(int32 BaseIndex, int32 MainIndex);
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") FString DevBuyPackage(int32 BaseIndex, int32 MainIndex);
	UFUNCTION(BlueprintCallable, Category = "UI|CashShop") bool DevAddCash(int64 Amount);
	UFUNCTION() void OnTabProductsClicked();
	UFUNCTION() void OnTabPackagesClicked();
	UFUNCTION() void OnPrevClicked();
	UFUNCTION() void OnNextClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicCashShopCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaCashShopSubsystem> CashSys = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> CashText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> HintText = nullptr;

	bool bBuilt = false;
	int32 Tab = 0; // 0 = produtos, 1 = pacotes
	int32 Page = 0;
	FString Info;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	float TickAccum = 0.f;
	int64 LastBalance = -1;
	FString LastPanelRevision;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;

	static constexpr int32 PerPage = 12;

	UTexture2D* LoadTex(const FString& Path);
	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};
