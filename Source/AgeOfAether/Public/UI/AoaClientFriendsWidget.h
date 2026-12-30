#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClientFriendsWidget.generated.h"

class AAoaCharacter;
class UCanvasPanel;
class UEditableTextBox;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClientFriendsCloseRequested);

/** Janela "My Friend" (F) no estilo do cliente original OGOCX: Friends List / Letter Box / Window List. */
UCLASS()
class UAoaClientFriendsWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI") void SetTab(int32 NewTab);

	UFUNCTION() void OnFriendsTab();
	UFUNCTION() void OnLettersTab();
	UFUNCTION() void OnWindowsTab();
	UFUNCTION() void OnAddFriendClicked();
	UFUNCTION() void OnDeleteFriendClicked();
	UFUNCTION() void OnChatClicked();
	UFUNCTION() void OnRefuseChatClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClientFriendsCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> ContentCanvas = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> FriendInput = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> RefuseText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> AddButtonLabel = nullptr;

	int32 ActiveTab = 0;
	int32 LastFriendCount = -1;
	int32 SelectedFriend = -1;
	bool bRefuseChat = false;
	FString SelectedFriendName;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	float TickAccum = 0.f;
	bool bBuilt = false;

	void BuildTree();
	void RebuildContent();
	void SetFeedback(const FString& Msg, bool bError);
};
