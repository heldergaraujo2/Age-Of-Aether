#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClassicMasterTreeWidget.generated.h"

class AAoaCharacter;
class UAoaMasterSkillSubsystem;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicMasterTreeCloseRequested);

/**
 * Arvore Master classica (tecla R): 3 grupos de nos do MasterSkillTree.txt (275 nos), status de pontos
 * (total/gastos/disponiveis), nivel atual/maximo, custo em pontos (MinLevel), requisitos de rank/skill e
 * botoes Aprender/Remover. Persistencia em Saved/AoaSaves/master_tree.json.
 */
UCLASS()
class UAoaClassicMasterTreeWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") void DevSetGroup(int32 NewGroup);
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") void DevNextPage();
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") void DevPrevPage();
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") void DevSelectNode(int32 NodeId);
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") FString DevLearn(int32 NodeId);
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") FString DevUnlearn(int32 NodeId);
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") FString DevReset();
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") bool DevSetClass(const FString& InClass);
	UFUNCTION(BlueprintCallable, Category = "UI|MasterTree") int32 DevGetFirstNodeOfCurrentPage() const;
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicMasterTreeCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UAoaMasterSkillSubsystem> MasterSys = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;

	bool bBuilt = false;
	int32 Group = 1;
	int32 Page = 0;
	int32 PerPage = 7;
	int32 SelectedNode = 0;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString LastPanelRevision;
	float TickAccum = 0.f;

	void BuildTree();
	void RebuildDynamic();
	void SetFeedback(const FString& Msg, bool bError);
};
