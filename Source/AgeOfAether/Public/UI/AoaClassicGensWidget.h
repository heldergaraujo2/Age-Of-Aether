#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClassicGensWidget.generated.h"

class AAoaCharacter;
class UAoaGameClientSubsystem;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicGensCloseRequested);

/**
 * Janela classica do sistema Gens (tecla F3) - original GensSystem do MuServer S6:
 * familias Vanert (1) e Duprian (2), rank, simbolo, contribuicao, proximo simbolo e resgate da recompensa.
 * Fala com o GameServer pelo GameClient (C1 F8 01 insert / 03 delete / 09 reward / 0B member
 * -> respostas C1 F8 02 / 04 / 07 / 0A). A recompensa credita os itens no inventario do personagem (GDCreateItemSend).
 */
UCLASS()
class UAoaClassicGensWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI|Gens") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|Gens") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|Gens") FString DevClickFamily1();
	UFUNCTION(BlueprintCallable, Category = "UI|Gens") FString DevClickFamily2();
	UFUNCTION(BlueprintCallable, Category = "UI|Gens") FString DevClickLeave();
	UFUNCTION(BlueprintCallable, Category = "UI|Gens") FString DevClickReward();
	UFUNCTION(BlueprintCallable, Category = "UI|Gens") FString DevClickRefresh();
	UFUNCTION(BlueprintCallable, Category = "UI|Gens") void DevClickClose();
	UFUNCTION() void OnFamily1Clicked();
	UFUNCTION() void OnFamily2Clicked();
	UFUNCTION() void OnLeaveClicked();
	UFUNCTION() void OnRewardClicked();
	UFUNCTION() void OnRefreshClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicGensCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaGameClientSubsystem> GameClient = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;

	bool bBuilt = false;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString LastPanelRevision;
	float TickAccum = 0.f;

	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);

	static FString FamilyDisplayName(int32 Family);
	static FString InsertResultText(int32 Result);
	static FString DeleteResultText(int32 Result);
	static FString RewardResultText(int32 Result);
	static FString RewardTableText();
};
