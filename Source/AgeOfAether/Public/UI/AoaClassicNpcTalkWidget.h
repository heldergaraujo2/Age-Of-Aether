#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClassicNpcTalkWidget.generated.h"

class AAoaCharacter;
class UAoaGameClientSubsystem;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicNpcTalkCloseRequested);

/**
 * Janela classica de dialogo NpcTalk (original NpcTalk.cpp do MuServer S6):
 *  - Leo, o Ajudante (NPC 371): C1 05 30 371 -> F3 40 15 01 00; C1 04 D0 09 -> DataServer 0x0E:00 -> bag 55 (event_bags.json)
 *  - Papai Noel / Santa Claus (NPC 465): C1 05 30 465 -> F3 40 16 00 00; C1 04 D0 10 -> DataServer 0x0E:01 -> bag 69
 *  - Mordomos Gens Duprian (543) / Vanert (544): C1 05 30 <classe> -> F9 01 (QuestWorld NPC talk: classe + contribuicao)
 *  - Fechar: C1 03 31 (NpcTalkClose)
 */
UCLASS()
class UAoaClassicNpcTalkWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner, int32 InNpcClass);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") int32 GetNpcClass() const { return NpcClass; }
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") FString DevClickReward();
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") FString DevClickGens();
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") FString DevClickSnowman();
	// UE-CP-115: compra/venda da loja original (C1 04 32 / C1 04 33 -> C1 32 / C1 33)
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") FString DevClickShopBuy(int32 ShopSlot);
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") FString DevClickShopSell(int32 InventorySlot);
	UFUNCTION(BlueprintCallable, Category = "UI|NpcTalk") void DevClickClose();
	UFUNCTION() void OnRewardClicked();
	UFUNCTION() void OnGensClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicNpcTalkCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaGameClientSubsystem> GameClient = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;

	bool bBuilt = false;
	int32 NpcClass = 0;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString LastPanelRevision;
	float TickAccum = 0.f;

	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);

	int32 ResolveKind() const;
	static FString NpcDisplayName(int32 InClass);
	static FString NpcDescription(int32 InClass);
	static FString RewardResultText(int32 Result);
};
