#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "World/AoaOriginalQuestSubsystem.h"
#include "AoaClassicQuestChainWidget.generated.h"

class AAoaCharacter;
class UAoaOriginalQuestSubsystem;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicQuestChainCloseRequested);

/** Janela classica das Ordens de Marlon (tecla O): quests originais de quests.json com aceitar/entregar. */
UCLASS()
class UAoaClassicQuestChainWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI|Quest") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|Quest") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|Quest") int32 GetSelectedQuestIndex() const { return SelectedQuestIndex; }
	UFUNCTION(BlueprintCallable, Category = "UI|Quest") bool DevSelectQuest(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI|Quest") FString DevAcceptSelected();
	UFUNCTION(BlueprintCallable, Category = "UI|Quest") FString DevTurnInSelected();
	UFUNCTION() void OnAcceptClicked();
	UFUNCTION() void OnTurnInClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicQuestChainCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaOriginalQuestSubsystem> QuestSys = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;

	bool bBuilt = false;
	int32 SelectedQuestIndex = 0;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString LastPanelRevision;
	float TickAccum = 0.f;

	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};
