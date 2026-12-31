#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/AoaClassicItemLayer.h"
#include "AoaClassicChaosMixWidget.generated.h"

class AAoaCharacter;
class UAoaChaosMixSubsystem;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicChaosMixCloseRequested);

/** Chaos Machine / Item Mix original (tecla M): molduras goticas, lista de receitas paginada, ingredientes, Zen e MIX. */
UCLASS()
class UAoaClassicChaosMixWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString GetSelectedRecipeId() const { return SelectedRecipeId; }
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") void DevNextPage();
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") void DevPrevPage();
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") bool DevSelectRecipe(const FString& RecipeId);
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString DevMix(int32 Seed = -1);
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") bool DevSetEnhanceMode(bool bEnable);
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") bool GetEnhanceMode() const { return bEnhanceMode; }
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") bool DevSelectEnhanceIndex(int32 InIndex);
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString DevEnhanceOp(const FString& Op, int32 Seed = -1);
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString GetEnhanceSummary() const { return EnhanceSummaryString; }
	// UE-CP-108: grade fisica 8x8 da Chaos Box (posicionamento/colisao/remocao/validacao da receita)
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") int32 GetBoxSize() const { return BoxSize; }
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString GetBoxSummary() const { return BoxSummary; }
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString GetBoxGridText() const;
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") bool DevBoxLoadRecipe();
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") void DevBoxClear();
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") bool DevBoxRemovePiece(int32 PieceIndex);
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString DevBoxPlacePiece(int32 MuItemId, int32 Quantity, int32 PrefX = -1, int32 PrefY = -1);
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") bool DevBoxIsValid() const;
	UFUNCTION(BlueprintCallable, Category = "UI|ChaosMix") FString DevBoxMix(int32 Seed = -1);
	UFUNCTION() void OnBoxLoadClicked();
	UFUNCTION() void OnBoxClearClicked();
	UFUNCTION() void OnEnhanceToggleClicked();
	UFUNCTION() void OnMixClicked();
	UFUNCTION() void OnPrevClicked();
	UFUNCTION() void OnNextClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicChaosMixCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaChaosMixSubsystem> MixSys = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ZenText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;

	bool bBuilt = false;
	FString SelectedRecipeId;
	TArray<FString> ListedRecipes;
	int32 Page = 0;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString EnhanceSummaryString;
	bool bEnhanceMode = false;
	int32 EnhanceSelected = 0;
	FString LastPanelRevision;
	float TickAccum = 0.f;
	FAoaClassicItemLayer ItemLayer;
	UPROPERTY(Transient) TArray<TObjectPtr<UMaterialInstanceDynamic>> PreviewMaterials;

	static constexpr int32 PerPage = 6;
	static constexpr int32 MaxBoxSize = 8;

	// UE-CP-108: Chaos Box fisica NxN (default 8x8)
	struct FChaosBoxPiece
	{
		FGuid InstanceId;
		FName DefinitionId;
		int32 MuItemId = 0;
		int32 X = 0;
		int32 Y = 0;
		int32 W = 1;
		int32 H = 1;
		int32 Qty = 1;
		FString Label;
	};
	TArray<FChaosBoxPiece> BoxPieces;
	int32 BoxSize = 8;
	FString BoxSummary;

	void BuildTree();
	void RebuildDynamic();
	void RebuildEnhanceDynamic();
	FString RunEnhanceOp(const FString& Op, int32 Seed = -1);
	int32 CountIngredient(int32 MuItemId) const;
	void SetFeedback(const FString& Msg, bool bError);
	void LoadBoxConfig();
	bool CanPlacePiece(int32 X, int32 Y, int32 W, int32 H) const;
	int32 FindPieceAtCell(int32 X, int32 Y) const;
	bool AutoFillBoxFromInventory(const FString& RecipeId, FString* OutErr = nullptr);
	bool ValidateBoxForRecipe(const struct FAoaChaosRecipe& Rec, FString* OutReason = nullptr) const;
	void RemoveBoxPiece(int32 Index);
	void OnBoxCellClicked(int32 X, int32 Y);
	void DrawBoxGrid(float X, float Y, float CellPx);
	void UpdateBoxSummary();
	FString DoMix(int32 Seed, bool bAutoFillIfEmpty);
};
