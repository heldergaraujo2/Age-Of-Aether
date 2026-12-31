#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClientQuestSkillsWidgets.generated.h"

class AAoaCharacter;
class UAoaCombatComponent;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClientQuestSkillsCloseRequested);

/** Janela de Skills (S) no estilo gótico Season 6: lista habilidades reais do UAoaCombatComponent. */
UCLASS()
class UAoaClientSkillsWidget : public UUserWidget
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
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetSelectedSkillId() const { return SelectedSkillId.ToString(); }
	UFUNCTION(BlueprintCallable, Category = "UI") void DevNextPage();
	UFUNCTION(BlueprintCallable, Category = "UI") void DevPrevPage();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevSelectSkillById(const FString& SkillId);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevCastSelected();
	/** UE-CP-120: alterna o filtro "Minha classe" <-> "Todas". */
	UFUNCTION(BlueprintCallable, Category = "UI") void DevToggleFilter();
	UFUNCTION(BlueprintCallable, Category = "UI") int32 GetListedSkillCount() const { return ListedSkills.Num(); }
	/** UE-CP-121: atribui a skill selecionada ao slot do hotbar (0..4 = teclas 1..5). */
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevAssignSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "UI") FString GetHotbarSummary() const;
	UFUNCTION() void OnBasicClicked();
	UFUNCTION() void OnSkillClicked();
	UFUNCTION() void OnPrevPageClicked();
	UFUNCTION() void OnNextPageClicked();
	UFUNCTION() void OnFilterClicked();
	UFUNCTION() void OnCloseClicked();
	FOnAoaClientQuestSkillsCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;
	bool bBuilt = false;
	FName SelectedSkillId;
	FString SummaryString;
	float TickAccum = 0.f;
	int32 SkillsPage = 0;
	bool bShowAllSkills = false; // UE-CP-120: por padrao mostra apenas skills da classe do personagem
	TArray<FName> ListedSkills;
	TArray<TWeakObjectPtr<UTextBlock>> CooldownLabels;
	static constexpr int32 SkillsPerPage = 6;
	void BuildTree();
	void RebuildDynamic();
	void SelectSkillInternal(FName SkillId);
	void AssignSelectedToSlot(int32 SlotIndex);
};

/** Janela Quest/Missões (Y) em estilo gótico: usa os eventos/missões reais do UAoaEventSubsystem. */
UCLASS()
class UAoaClientQuestWidget : public UUserWidget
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
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevSelectEvent(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevEnterSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevClaimSelected();
	UFUNCTION(BlueprintCallable, Category = "UI") bool DevLeaveSelected();
	UFUNCTION() void OnEnterClicked();
	UFUNCTION() void OnClaimClicked();
	UFUNCTION() void OnLeaveClicked();
	UFUNCTION() void OnCloseClicked();
	FOnAoaClientQuestSkillsCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	bool bBuilt = false;
	FName SelectedEventId;
	TArray<FName> ListedEvents;
	FString LastEventList;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	float TickAccum = 0.f;
	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};
