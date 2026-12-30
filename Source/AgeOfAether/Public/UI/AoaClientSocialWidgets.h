#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClientSocialWidgets.generated.h"

class AAoaCharacter;
class UAoaSocialComponent;
class UCanvasPanel;
class UEditableTextBox;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClientSocialCloseRequested);

/** Janela Party (P) no estilo gótico original Season 6; usa UAoaSocialComponent (grupo local). */
UCLASS()
class UAoaClientPartyWidget : public UUserWidget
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
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevCreateParty();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevInvite(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevAcceptFirstInvite();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevLeave();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevKickSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevTransferSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevDisband();
	UFUNCTION() void OnCreateClicked();
	UFUNCTION() void OnInviteClicked();
	UFUNCTION() void OnAcceptClicked();
	UFUNCTION() void OnLeaveClicked();
	UFUNCTION() void OnKickClicked();
	UFUNCTION() void OnTransferClicked();
	UFUNCTION() void OnDisbandClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClientSocialCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaSocialComponent> Social = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> TargetInput = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InvitesText = nullptr;
	bool bBuilt = false;
	FString SelectedMember;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	float TickAccum = 0.f;

	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};

/** Janela Guild (G) no estilo gótico original Season 6; usa UAoaSocialComponent (guilda local). */
UCLASS()
class UAoaClientGuildWidget : public UUserWidget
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
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevCreateGuild(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevInvite(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevAcceptFirstInvite();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevKickSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevPromoteSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevTransferSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevLeave();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevDisband();
	// UE-CP-095: marca de guilda 8x8 (16 cores) - preview + editor grafico + envio ao GameServer
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetMarkSummary() const;
	UFUNCTION(BlueprintCallable, Category = "UI") void DevOpenMarkEditor();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevCloseMarkEditor();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevSelectMarkColor(int32 Color);
	UFUNCTION(BlueprintCallable, Category = "UI") void DevSetMarkPixel(int32 X, int32 Y, int32 Color);
	UFUNCTION(BlueprintCallable, Category = "UI") void DevFillMark(int32 Color);
	UFUNCTION(BlueprintCallable, Category = "UI") void DevClearMark();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevMirrorMarkH();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevMirrorMarkV();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevReloadMarkFromServer();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevSendMark();
	UFUNCTION(BlueprintCallable, Category = "UI") FString DevGetMarkDraftPixelsHex() const;
	UFUNCTION(BlueprintCallable, Category = "UI") FString DevGetMarkDraftBytesHex() const;
	// UE-CP-102: relacoes de guilda locais (alianca/uniao e rival) no editor da janela Guild
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevProposeAlliance(const FString& TargetGuild);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevAcceptAlliance();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevDeclineAlliance();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevDeclareRival(const FString& TargetGuild);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevRemoveRelation(const FString& TargetGuild);
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetRelationSummary() const;
	UFUNCTION() void OnAllianceClicked();
	UFUNCTION() void OnRivalClicked();
	UFUNCTION() void OnAcceptAllianceClicked();
	UFUNCTION() void OnRemoveRelationClicked();
	UFUNCTION() void OnCreateClicked();
	UFUNCTION() void OnInviteClicked();
	UFUNCTION() void OnAcceptClicked();
	UFUNCTION() void OnKickClicked();
	UFUNCTION() void OnPromoteClicked();
	UFUNCTION() void OnTransferClicked();
	UFUNCTION() void OnLeaveClicked();
	UFUNCTION() void OnDisbandClicked();
	UFUNCTION() void OnMarkButtonClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClientSocialCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaSocialComponent> Social = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> NameInput = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> RelationInput = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InvitesText = nullptr;
	bool bBuilt = false;
	FString SelectedMember;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	float TickAccum = 0.f;
	// UE-CP-095: marca de guilda (draft 64 pixels 0..15) + estado do editor grafico
	TArray<uint8> MarkDraftPixels;
	bool bMarkEditorOpen = false;
	bool bMarkDirty = false;
	int32 MarkSelectedColor = 1;
	void EnsureMarkDraft();
	void LoadMarkDraftFromServer();
	void DrawGuildMarkPreview(float PX, float PY, float CellPx);
	void DrawGuildMarkEditor(float X, float Y, float W);

	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};
