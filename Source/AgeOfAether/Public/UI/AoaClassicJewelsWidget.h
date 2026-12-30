#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Items/AoaItemTypes.h"
#include "AoaClassicJewelsWidget.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicJewelsCloseRequested);

/**
 * UE-CP-107: janela classica "Jewels / Opcoes" (tecla F4) - lista o inventario com Exc/Set/Skill/Harmony/380/sockets
 * e aplica as joias originais (Jewel of Bless/Soul/Life/Harmony/Smelt Stone) via UAoaItemEnhanceSubsystem::UseJewel,
 * com transacao real no dominio (consome a joia do inventario e atualiza o item alvo).
 */
UCLASS()
class UAoaClassicJewelsWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	void SetContext(AAoaCharacter* InOwner);
	void RefreshFromModel();

	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") FString GetDetailText() const { return DetailString; }
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") int32 GetSelectedIndex() const { return SelectedIndex; }
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") int32 GetPage() const { return Page; }
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") int32 GetPageCount() const { return PageCount; }
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") void DevSelectIndex(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") void DevNextPage();
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") void DevPrevPage();
	UFUNCTION(BlueprintCallable, Category = "UI|Jewels") FString DevUseJewel(const FString& Kind, int32 Seed = -1);
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicJewelsCloseRequested OnCloseRequested;

protected:
	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> DetailsText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> HintText = nullptr;

	bool bBuilt = false;
	FGuid SelectedInstanceId;
	int32 SelectedIndex = 0;
	int32 Page = 0;
	int32 PageCount = 1;
	FString Feedback;
	bool bFeedbackError = false;
	FString SummaryString;
	FString DetailString;
	FString LastPanelRevision;
	float TickAccum = 0.f;

	static constexpr int32 PerPage = 10;

	void BuildTree();
	void RebuildDynamic();
	int32 ResolveSelectedIndex(const TArray<FAoaItemInstance>& Items);
	void SetFeedback(const FString& Msg, bool bError);
	FString FormatItemDetails(const FAoaItemInstance& Inst, const FAoaItemDefinition& Def) const;
	static FString ExcellentBitsText(int32 Excellent);
};
