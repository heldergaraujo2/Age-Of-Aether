#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaEventWidget.generated.h"

class AAoaCharacter;
class UAoaEventSubsystem;
class UCanvasPanel;
class UImage;
class UButton;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaEventPanelCloseRequested);

/** U10: painel de Agenda/Eventos (J). Apenas apresenta o estado do UAoaEventSubsystem e solicita
 *  inscricao/saida/resgate; nenhuma regra de elegibilidade/premiacao vive no widget. */
UCLASS()
class UAoaEventWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1040.f;
	static constexpr float DesignHeight = 720.f;
	static constexpr int32 MaxRows = 3;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner);
	void RefreshFromModel();
	void SetFeedback(bool bSuccess, const FString& Message);
	FString GetFeedbackText() const { return FeedbackString; }
	bool VerifyLayoutWithinBounds(FString& OutViolation) const;
	bool IsBuilt() const { return bBuilt; }

	UFUNCTION() void OnEnterRow0();
	UFUNCTION() void OnEnterRow1();
	UFUNCTION() void OnEnterRow2();
	UFUNCTION() void OnLeaveRow0();
	UFUNCTION() void OnLeaveRow1();
	UFUNCTION() void OnLeaveRow2();
	UFUNCTION() void OnClaimRow0();
	UFUNCTION() void OnClaimRow1();
	UFUNCTION() void OnClaimRow2();
	UFUNCTION() void OnCloseClicked();

	FOnAoaEventPanelCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaEventSubsystem> Events = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ClockText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowNameTexts;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowStateTexts;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowDescTexts;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowProgressTexts;
	UPROPERTY() TArray<TObjectPtr<UButton>> RowEnterButtons;
	UPROPERTY() TArray<TObjectPtr<UButton>> RowLeaveButtons;
	UPROPERTY() TArray<TObjectPtr<UButton>> RowClaimButtons;
	UPROPERTY() TArray<FName> RowEventIds;

	bool bBuilt = false;
	FString FeedbackString;

	UTexture2D* LoadArt(const TCHAR* AssetName);
	UImage* MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size);
	UTextBlock* MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false);
	UButton* MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size);
	void BuildTree();
	void EnterRow(int32 RowIndex);
	void LeaveRow(int32 RowIndex);
	void ClaimRow(int32 RowIndex);
};
