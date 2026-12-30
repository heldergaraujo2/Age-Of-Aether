#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Network/AoaGameClientSubsystem.h"
#include "AoaClientLobbyWidget.generated.h"

class UCanvasPanel;
class UEditableTextBox;
class UTextBlock;
class UCapsuleComponent;
class AAoaCharacter;
class AAoaGameMode;
class UAoaSaveSubsystem;

UENUM()
enum class EAoaLobbyStage : uint8
{
	Title,
	ServerList,
	Login,
	CharacterSelect,
	CreateCharacter
};

/**
 * Lobby / Login / Selecao de Personagem no estilo do cliente original OGOCX Windows Season 6.
 * Fluxo: Tela inicial -> Lista de servidores -> Caixa de login -> Selecao de personagem (8 slots)
 * -> Criar personagem / Excluir / Conectar. Persistencia local em Saved/AoaSaves (slots char_1..char_8
 * + lobby_profiles.json). Nao substitui mapas nem o dominio de jogo.
 */
UCLASS()
class UAoaClientLobbyWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	static constexpr float DesignWidth = 1280.f;
	static constexpr float DesignHeight = 720.f;

	virtual void NativeOnInitialized() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& InGeometry, float InDeltaTime) override;

	void SetContext(AAoaCharacter* InChar, AAoaGameMode* InGameMode);
	void SetStage(EAoaLobbyStage NewStage);
	FString GetStageName() const;
	void RefreshStage();

	// API de apresentacao/automacao (mesmo caminho dos botoes)
	UFUNCTION(BlueprintCallable, Category = "Lobby") void DevStart();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void DevOpenLogin();
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool DevLogin(const FString& Account, const FString& Password);
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool DevCreateCharacter(const FString& Name, const FString& ClassName);
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool DevSelectSlot(int32 Index);
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool DevEnterSelectedSlot();
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool DevDeleteSelectedCharacter();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void DevSetCreateClass(int32 ClassIndex);
	UFUNCTION(BlueprintCallable, Category = "Lobby") FString DevGetState() const;
	/** true quando a sessao atual fala com o GameServer real (protocolo F1/F3); false = fallback local/offline. */
	UFUNCTION(BlueprintCallable, Category = "Lobby") bool IsServerMode() const { return bServerMode; }
	UFUNCTION(BlueprintCallable, Category = "Lobby") FString GetPendingAction() const { return PendingAction; }
	void SetExternalFeedback(const FString& Msg, bool bError);
	/** Dev/test: inject a fault consumed by the Astrarium controller after login (T03/T21). */
	UFUNCTION(BlueprintCallable, Category = "Lobby") void DevSetNextSelectCharFault(const FString& Fault);

	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnStartClicked();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnLoginOkClicked();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnLoginCancelClicked();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnCreateOkClicked();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnCreateCancelClicked();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnConnectClicked();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnDeleteClicked();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnConfirmDeleteYes();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnConfirmDeleteNo();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnBackToTitle();
	UFUNCTION(BlueprintCallable, Category = "Lobby") void OnCreditClicked();

protected:
	struct FProfile
	{
		FString Slot;
		FString Name;
		FString ClassName;
		FString CreatedAt;
	};

	UPROPERTY() TObjectPtr<AAoaCharacter> OwnerChar = nullptr;
	UPROPERTY() TObjectPtr<AAoaGameMode> OwnerGameMode = nullptr;
	UPROPERTY() TObjectPtr<UCanvasPanel> RootCanvas = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> AccountInput = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> PasswordInput = nullptr;
	UPROPERTY() TObjectPtr<UEditableTextBox> CreateNameInput = nullptr;
	UPROPERTY() TObjectPtr<UTextBlock> FeedbackText = nullptr;

	EAoaLobbyStage Stage = EAoaLobbyStage::Title;
	int32 SelectedSlot = 0;
	int32 SelectedClass = 0;
	bool bDeleteConfirm = false;
	FString SavedAccount;
	FString Account;
	FString Feedback;
	bool bFeedbackError = false;
	bool bBuilt = false;
	float TickAccum = 0.f;

	TArray<FProfile> Profiles;
	TArray<bool> SlotFilled;
	TArray<FString> SlotNames;
	TArray<FString> SlotClasses;
	TArray<int32> SlotLevels;

	// Sessao real com o GameServer (protocolo F1/F3 via UAoaGameClientSubsystem)
	UPROPERTY() TObjectPtr<UAoaGameClientSubsystem> GameClient = nullptr;
	bool bServerMode = false;
	bool bServerPending = false;
	FString PendingAction;
	FString PendingName;
	FString PendingPassword;
	FString PendingClassName;
	int32 PendingSlot = -1;
	int32 PendingClass = 0;

	void BindGameClient();
	void HandleGameClientEvent(EAoaGameClientEvent Event, int32 Result);
	void RefreshFromServerCharacters();
	bool ApplyServerCharacterToPlayer(const FAoaClientEnterInfo& Info);
	int32 LobbyClassToServerClass(int32 LobbyClassIndex) const;
	FString ServerClassDisplayName(int32 ServerClass) const;
	FString ServerCreateErrorText(int32 Result) const;
	FString ServerDeleteErrorText(int32 Result) const;

	void BuildRoot();
	void ClearStage();
	void AddBackdrop(const FString& LegacyBackdrop, const FLinearColor& Tint, float DarkAlpha);
	void AddLogo(const FVector2D& Pos, const FVector2D& Size, float Opacity = 1.f);
	void SetFeedback(const FString& Msg, bool bError);
	void ShowStage(EAoaLobbyStage NewStage, const FString& Msg = FString(), bool bError = false);

	void BuildTitle();
	void BuildServerList();
	void BuildLogin();
	void BuildCharacterSelect();
	void BuildCreateCharacter();
	void BuildDeleteConfirm();

	UAoaSaveSubsystem* GetSave() const;
	FString GetSaveDir() const;
	FString GetProfilesPath() const;
	void LoadProfiles();
	void SaveProfiles();
	void RefreshSlotSummaries();
	int32 FindProfileIndex(const FString& Slot) const;
	bool ReadSaveSummary(const FString& Slot, FString& OutName, int32& OutLevel) const;
	FString SanitizeCharacterName(const FString& Raw) const;
	int32 ClassIndexFromName(const FString& ClassName) const;
	FString StageToString(EAoaLobbyStage InStage) const;
};
