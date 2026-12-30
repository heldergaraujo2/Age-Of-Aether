#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaSelectCharWidget.generated.h"

class UCanvasPanel;
class UEditableTextBox;
class UTextBlock;
class UAoaClientButton;

/**
 * Thin UMG overlay used by the Astrarium frontend for modal/status states (loading, list error,
 * create character, delete confirmation) and for clickable back/delete actions. The 3D scene,
 * roster labels and primary actions remain owned by AAstrariumStage/AAstrariumHUD; while a modal
 * is open the controller disables the stage polling so there is a single input owner.
 */
UCLASS()
class UAoaSelectCharWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetAccountLabel(const FString& AccountName);
	void SetBackCallback(TFunction<void()> InBack);
	void SetDeleteCallback(TFunction<void()> InDelete);
	void SetPersistentVisible(bool bVisible);
	void SetInspectionActive(bool bActive, const FString& CharName);

	void ShowLoading(const FString& Message);
	void ShowError(const FString& Title, const FString& Message, TFunction<void()> InRetry = nullptr);
	void ShowCreate(int32 SeatIndex, TFunction<void(const FString&, int32)> InConfirm, TFunction<void(int32)> InCancel);
	void SetCreateError(const FString& Error);
	void SetCreateBusy(bool bBusy, const FString& Message = FString());
	void ShowDeleteConfirm(const FString& CharName, TFunction<void()> InConfirm, TFunction<void()> InCancel);
	void CloseModal();

	bool IsModalOpen() const;
	FString GetModalSummary() const;
	FString GetCreateName() const;

	UFUNCTION() void HandleCreateTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);

protected:
	enum class EModalMode : uint8 { None, Loading, Error, Create, DeleteConfirm };

	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> PersistentLayer = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> ModalLayer = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> AccountText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ModalTitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ModalMessageText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> CreateFeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> CreateNameInput = nullptr;
	UPROPERTY() TObjectPtr<UAoaClientButton> PersistentBackButton = nullptr;
	UPROPERTY() TObjectPtr<UAoaClientButton> PersistentDeleteButton = nullptr;
	UPROPERTY() TObjectPtr<UAoaClientButton> CreateOkButton = nullptr;
	UPROPERTY() TObjectPtr<UAoaClientButton> CreateCancelButton = nullptr;

	EModalMode ModalMode = EModalMode::None;
	bool bBuilt = false;
	bool bPersistentVisible = true;
	bool bInspectionActive = false;
	bool bPendingFocusCreate = false;
	bool bCreateBusy = false;
	int32 CreateSeatIndex = -1;
	int32 SelectedClass = 0;
	FString CreateError;
	FString CreateNameCache;
	FString AccountLabel;
	FString ModalSummary;

	TFunction<void()> BackCallback;
	TFunction<void()> DeleteCallback;
	TFunction<void()> RetryCallback;
	TFunction<void(const FString&, int32)> CreateConfirmCallback;
	TFunction<void(int32)> CreateCancelCallback;
	TFunction<void()> DeleteConfirmCallback;
	TFunction<void()> DeleteCancelCallback;

	void BuildRoot();
	void ClearModal();
	void AddModalDim(float Alpha);
	void UpdatePersistentVisibility();
	void RebuildCreatePanel();
};
