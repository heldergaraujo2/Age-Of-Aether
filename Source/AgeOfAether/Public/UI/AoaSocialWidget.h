#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Social/AoaSocialComponent.h"
#include "AoaSocialWidget.generated.h"

class AAoaCharacter;
class UCanvasPanel;
class UImage;
class UButton;
class UTextBlock;
class UEditableTextBox;
class UTexture2D;

DECLARE_MULTICAST_DELEGATE(FOnAoaSocialPanelCloseRequested);

/** U10: painel Social/Chat (K): chat por canais, grupo, guilda, amigos e ranking local.
 *  Apenas apresenta UAoaSocialComponent e solicita operacoes; parceiros locais sao sinteticos. */
UCLASS()
class UAoaSocialWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1180.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativePreConstruct() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner);
	void RefreshFromModel();
	void SetFeedback(bool bSuccess, const FString& Message);
	FString GetFeedbackText() const { return FeedbackString; }
	EAoaChatChannel GetCurrentChannel() const { return CurrentChannel; }
	bool VerifyLayoutWithinBounds(FString& OutViolation) const;
	bool IsBuilt() const { return bBuilt; }

	UFUNCTION() void OnSendClicked();
	UFUNCTION() void OnChatTextCommitted(const FText& Text, ETextCommit::Type CommitMethod);
	UFUNCTION() void OnCycleChannel();
	UFUNCTION() void OnCreateParty();
	UFUNCTION() void OnInviteBia();
	UFUNCTION() void OnLeaveParty();
	UFUNCTION() void OnCreateGuild();
	UFUNCTION() void OnInviteCael();
	UFUNCTION() void OnLeaveGuild();
	UFUNCTION() void OnAddFriend();
	UFUNCTION() void OnRemoveFriend();
	UFUNCTION() void OnCloseClicked();

	FOnAoaSocialPanelCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaSocialComponent> Social = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTexture2D>> LoadedTextures;
	UPROPERTY() TObjectPtr<UTextBlock> ChatLogText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ChannelLabel = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> ChatInput = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PartyText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> GuildText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FriendsText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> RankingText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;

	bool bBuilt = false;
	EAoaChatChannel CurrentChannel = EAoaChatChannel::General;
	FString FeedbackString;

	UTexture2D* LoadArt(const TCHAR* AssetName);
	UImage* MakeArtImage(const TCHAR* AssetName, const FVector2D& Pos, const FVector2D& Size);
	UTextBlock* MakeLabel(const FString& Text, const FVector2D& Pos, const FVector2D& Size, const FLinearColor& Color, int32 FontSize, bool bBold = false);
	UButton* MakeArtButton(const FString& Label, const FVector2D& Pos, const FVector2D& Size);
	void BuildTree();
	void SendCurrentChat();
	void Report(const FAoaSocialResult& R);
};
