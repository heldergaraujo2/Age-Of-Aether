#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClientCharacterWidget.generated.h"

class AAoaCharacter;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClientCharacterCloseRequested);

/** Janela Personagem / Central de Status no estilo do cliente original OGOCX (tecla C). */
UCLASS()
class UAoaClientCharacterWidget : public UUserWidget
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

	UFUNCTION() void OnCloseClicked();
	UFUNCTION() void OnInventoryClicked();
	UFUNCTION() void OnFriendsClicked();
	UFUNCTION() void OnOptionsClicked();

	FOnAoaClientCharacterCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> NameText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> LevelText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> ExpText = nullptr;
	UPROPERTY() TArray<TObjectPtr<UTextBlock>> StatValues;
	UPROPERTY() TObjectPtr<UTextBlock> StatsText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FooterText = nullptr;

	FString SummaryString;
	float TickAccum = 0.f;
	bool bBuilt = false;

	void BuildTree();
};
