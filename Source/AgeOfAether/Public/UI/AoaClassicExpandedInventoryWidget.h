#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicExpandedInventoryWidget.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;
class UAoaExpandedInventorySubsystem;
class UCanvasPanel;
class UImage;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicExpandedInventoryCloseRequested);

/**
 * Inventario Expandido classico (tecla K): grade 8 x linhas (8 base + ate 8 linhas de expansao),
 * visualiza itens em todas as celulas liberadas, mostra linhas bloqueadas e permite usar o item de
 * expansao original (mu.7330 Inventory Expansion / Magic Backpack) para liberar +4 linhas (+32 celulas).
 */
UCLASS()
class UAoaClassicExpandedInventoryWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI|ExpandedInventory") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|ExpandedInventory") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|ExpandedInventory") FString DevExpand();
	UFUNCTION(BlueprintCallable, Category = "UI|ExpandedInventory") FString DevGrant();
	UFUNCTION(BlueprintCallable, Category = "UI|ExpandedInventory") FString DevReset();
	UFUNCTION(BlueprintCallable, Category = "UI|ExpandedInventory") void DevSelectItemIndex(int32 Index);
	UFUNCTION() void OnExpandClicked();
	UFUNCTION() void OnGrantClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicExpandedInventoryCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaInventoryComponent> Inventory = nullptr;
	UPROPERTY() TObjectPtr<UAoaExpandedInventorySubsystem> ExpSys = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UImage> CellLayer = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> HintText = nullptr;

	bool bBuilt = false;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString LastPanelRevision;
	float TickAccum = 0.f;
	FGuid SelectedInstanceId;
	int32 LastRows = -1;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;

	UTexture2D* LoadTex(const FString& Path);
	void BuildTree();
	void RebuildGrid();
	void SetFeedback(const FString& Msg, bool bError);
};
