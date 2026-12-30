#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClientMenuWidget.generated.h"

class AAoaCharacter;
class AAoaGameMode;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClientMenuCloseRequested);

/** Menu do sistema (U) e janela de Opcoes (Esc) no estilo do cliente original OGOCX. */
UCLASS()
class UAoaClientMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner, AAoaGameMode* InGameMode);
	void OpenMode(bool bInOptions);
	bool IsOptionsMode() const { return bOptionsMode; }
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSummary() const { return SummaryString; }

	UFUNCTION() void OnContinueClicked();
	UFUNCTION() void OnCharacterClicked();
	UFUNCTION() void OnInventoryClicked();
	UFUNCTION() void OnFriendsClicked();
	UFUNCTION() void OnEventsClicked();
	UFUNCTION() void OnOptionsClicked();
	UFUNCTION() void OnSaveClicked();
	UFUNCTION() void OnCameraClicked();
	UFUNCTION() void OnLogoutClicked();
	UFUNCTION() void OnQuitClicked();
	UFUNCTION() void OnCloseClicked();
	UFUNCTION() void OnVolumeDown();
	UFUNCTION() void OnVolumeUp();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevAdjustVolume(int32 DeltaPercent);
	UFUNCTION(BlueprintCallable, Category = "UI") float GetMasterVolume() const { return MasterVolume; }

	FOnAoaClientMenuCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<AAoaGameMode> OwnerGameMode = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;

	bool bOptionsMode = false;
	bool bBuilt = false;
	float MasterVolume = 1.0f;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	void ApplyMasterVolume();

	void BuildRoot();
	void Rebuild();
	void BuildMenu();
	void BuildOptions();
	void SetFeedback(const FString& Msg, bool bError);
};
