#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaEventInstanceWidget.generated.h"

class AAoaCharacter;
class AAoaEventPortalActor;
class UCanvasPanel;
class UImage;
class UButton;
class UTextBlock;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaEventInstancePanelCloseRequested);

/**
 * P-UE-46 (CP-049): painel de selecao das 38 instancias de evento (7 familias/templates).
 * Lista paginada (6 por pagina, 7 paginas), valida nivel minimo e viaja via AAoaEventPortalActor/OpenLevel.
 */
UCLASS()
class UAoaEventInstanceWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1040.f;
	static constexpr float DesignHeight = 720.f;
	static constexpr int32 RowsPerPage = 6;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner, AAoaEventPortalActor* InPortal = nullptr);
	void RefreshFromModel();
	void SetFeedback(bool bSuccess, const FString& Message);
	FString GetFeedbackText() const { return FeedbackString; }
	bool VerifyLayoutWithinBounds(FString& OutViolation) const;
	bool IsBuilt() const { return bBuilt; }

	int32 GetPage() const { return Page; }
	int32 GetPageCount() const;
	TArray<FName> GetDisplayedInstanceIds() const { return DisplayedIds; }

	void NextPage();
	void PrevPage();
	void EnterInstance(FName InstanceId);
	void EnterRow(int32 RowIndex);

	UFUNCTION() void OnEnterRow0();
	UFUNCTION() void OnEnterRow1();
	UFUNCTION() void OnEnterRow2();
	UFUNCTION() void OnEnterRow3();
	UFUNCTION() void OnEnterRow4();
	UFUNCTION() void OnEnterRow5();
	UFUNCTION() void OnPrevClicked();
	UFUNCTION() void OnNextClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaEventInstancePanelCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<AAoaEventPortalActor> Portal = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowNameTexts;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowStateTexts;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> RowDescTexts;
	UPROPERTY() TArray<TObjectPtr<UButton>> RowEnterButtons;

	TArray<FName> DisplayedIds;
	int32 Page = 0;
	bool bBuilt = false;
	FString FeedbackString;

	UTexture2D* LoadArt(const TCHAR* AssetName);
	UImage* MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size);
	UTextBlock* MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false);
	UButton* MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size);
	void BuildTree();
};
