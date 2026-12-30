#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "World/AoaOriginalWarpSubsystem.h"
#include "AoaClassicWarpWidget.generated.h"

class AAoaCharacter;
class UAoaOriginalWarpSubsystem;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicWarpCloseRequested);

/** Janela classica de Warp / Viagem (tecla B): warps originais de moves.json+gates.json nos mapas existentes. */
UCLASS()
class UAoaClassicWarpWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI|Warp") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warp") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warp") int32 GetSelectedMoveId() const { return SelectedMoveId; }
	UFUNCTION(BlueprintCallable, Category = "UI|Warp") void DevNextPage();
	UFUNCTION(BlueprintCallable, Category = "UI|Warp") void DevPrevPage();
	UFUNCTION(BlueprintCallable, Category = "UI|Warp") bool DevSelectMove(int32 MoveId);
	UFUNCTION(BlueprintCallable, Category = "UI|Warp") FString DevWarpSelected();
	UFUNCTION() void OnWarpClicked();
	UFUNCTION() void OnPrevClicked();
	UFUNCTION() void OnNextClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicWarpCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaOriginalWarpSubsystem> WarpSys = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;

	bool bBuilt = false;
	int32 SelectedMoveId = 0;
	int32 Page = 0;
	TArray<FAoaWarpEntryInfo> Listed;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString LastPanelRevision;
	float TickAccum = 0.f;

	static constexpr int32 PerPage = 6;

	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};
