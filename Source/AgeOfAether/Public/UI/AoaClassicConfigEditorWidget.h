#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AoaClassicConfigEditorWidget.generated.h"

class AAoaCharacter;
class UCanvasPanel;
class UTextBlock;

DECLARE_MULTICAST_DELEGATE(FOnAoaClassicConfigEditorCloseRequested);

/**
 * Editor de Configuracoes em jogo (tecla F7): lista e edita todos os valores escalares de
 * Config/AoaGameData/runtime.json (secoes connect_server, game_server, protocol_c3c4, join_server, data_server,
 * events, chaos_mix, quests, cash_shop, expanded_inventory, warehouse, master_tree, minimap), salva o arquivo
 * preservando as demais chaves (arrays/objetos) e aplica recarregando os subsistemas (ReloadConfig/Reload/applyruntime).
 */
UCLASS()
class UAoaClassicConfigEditorWidget : public UUserWidget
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

	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetSummary() const { return SummaryString; }
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetFeedback() const { return Feedback; }
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetConfigPath() const { return ConfigPath; }
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") int32 GetEntryCount() const { return Entries.Num(); }
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") int32 FindEntry(const FString& Section, const FString& Key) const;
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetEntryText(int32 Index) const;
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevAdjust(int32 Index, int32 Delta);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevSetValue(const FString& Section, const FString& Key, const FString& Value);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevSave();
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevApply();
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevSaveAndApply();
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevReload();
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevFindText(const FString& Section, const FString& Key);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") void DevSetPage(int32 NewPage);
	// Arrays editaveis (events.rotation, expanded_inventory.expand_items, ...)
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") int32 GetArrayCount() const { return Arrays.Num(); }
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") int32 GetArrayElementCount(const FString& Section, const FString& Key) const;
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetArrayText(const FString& Section, const FString& Key) const;
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetArrayElementText(const FString& Section, const FString& Key, int32 Index) const;
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevSetArrayElement(const FString& Section, const FString& Key, int32 Index, const FString& Value);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevAddArrayElement(const FString& Section, const FString& Key, const FString& Value);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevRemoveArrayElement(const FString& Section, const FString& Key, int32 Index);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevArrayAdjust(const FString& Section, const FString& Key, int32 Index, int32 Delta);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") void DevSetArrayMode(bool bEnable);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") bool IsArrayMode() const { return bArrayMode; }
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetArraysDump() const;
	// UE-CP-105: arrays de objetos (ex.: game_server.pk_safe_zones) - campos por elemento
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetObjectFieldsText(const FString& Section, const FString& Key, int32 Index) const;
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString GetObjectFieldText(const FString& Section, const FString& Key, int32 Index, const FString& Field) const;
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevSetObjectField(const FString& Section, const FString& Key, int32 Index, const FString& Field, const FString& Value);
	UFUNCTION(BlueprintCallable, Category = "UI|ConfigEditor") FString DevAddObjectElement(const FString& Section, const FString& Key);
	UFUNCTION() void OnScalarModeClicked();
	UFUNCTION() void OnArrayModeClicked();
	UFUNCTION() void OnSaveClicked();
	UFUNCTION() void OnApplyClicked();
	UFUNCTION() void OnSaveApplyClicked();
	UFUNCTION() void OnReloadClicked();
	UFUNCTION() void OnPrevPageClicked();
	UFUNCTION() void OnNextPageClicked();
	UFUNCTION() void OnCloseClicked();

	FOnAoaClassicConfigEditorCloseRequested OnCloseRequested;

protected:
	struct FEntry
	{
		FString Section;
		FString Key;
		FString Type; // bool | int | float | string
		double Num = 0.0;
		bool bBool = false;
		FString Str;
		bool bDirty = false;
	};

	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerCharacter = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> DynamicCanvas = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> StatusText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> InfoText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> PageText = nullptr;

	struct FArrayEntry
	{
		FString Section;
		FString Key;
		FString ElemType; // string | int | float | bool
		int32 Count = 0;
		bool bDirty = false;
	};

	TArray<FEntry> Entries;
	TArray<FArrayEntry> Arrays;
	bool bArrayMode = false;
	TSharedPtr<class FJsonObject> RootObject;
	FString ConfigPath;
	FString Feedback;
	FString SummaryString;
	bool bFeedbackError = false;
	bool bBuilt = false;
	int32 Page = 0;
	int32 PerPage = 9;
	int32 Selected = 0;
	float TickAccum = 0.f;

	void BuildTree();
	void RebuildDynamic();
	void RebuildArrayDynamic();
	void SetFeedback(const FString& Msg, bool bError);
	int32 LoadFromDisk();
	bool WriteToDisk();
	void LoadArraysFromRoot();
	int32 FindArray(const FString& Section, const FString& Key) const;
	TSharedPtr<class FJsonObject> GetSectionObject(const FString& Section) const;
	TArray<TSharedPtr<class FJsonValue>>* GetArrayField(const FString& Section, const FString& Key) const;
	bool SyncArrayMeta(FArrayEntry& A);
	static FString EntryValueText(const FEntry& E);
	static FString EntryTypeLabel(const FEntry& E);
};
