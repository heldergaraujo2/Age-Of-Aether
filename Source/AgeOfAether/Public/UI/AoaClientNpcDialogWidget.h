#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClientNpcDialogWidget.generated.h"

class AAoaCharacter;
class AAoaMerchantActor;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClientNpcDialogCloseRequested);

/** Janela de dialogo de NPC (moldura classica do cliente + opcoes Loja/Conversar/Sair). */
UCLASS()
class UAoaClientNpcDialogWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner, AAoaMerchantActor* InMerchant);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI") void OnShopClicked();
	UFUNCTION(BlueprintCallable, Category = "UI") void OnTalkClicked();
	UFUNCTION(BlueprintCallable, Category = "UI") void OnCloseClicked();

	FOnAoaClientNpcDialogCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<AAoaMerchantActor> OwnerMerchant = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> TitleText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> BodyText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;

	int32 TalkIndex = 0;
	bool bBuilt = false;
	FString SummaryString;

	void BuildTree();
};
