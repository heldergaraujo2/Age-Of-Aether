#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Network/AoaGameClientSubsystem.h"
#include "AstrariumStage.h"
#include "SelectChar/AoaSelectCharRules.h"
#include "AoaSelectCharPlayerController.generated.h"

class AAstrariumStage;
class AAoaSelectCharHeroActor;
class UAoaSelectCharWidget;
class UAoaSelectCharFlowSubsystem;
class UAoaSelectCharAssetCache;

UENUM()
enum class EAoaSelectCharState : uint8
{
	Boot,
	WaitingServer,
	LoginPending,
	ListPending,
	PreviewsPending,
	Ready,
	Empty,
	Error,
	Departing,
	Traveling,
	Creating,
	Deleting
};

/**
 * Frontend controller of the dedicated Astrarium level (L_SelectChar_Astrarium).
 * Owns the single AAstrariumStage, the modal UMG widget and the account session flow:
 * login -> character list + visual projection (F3 32) -> Astrarium roster -> single-use
 * entry authorization (F3 03) coordinated with the portal animation -> L_Aether_WorldOpen.
 */
UCLASS()
class AAoaSelectCharPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AAoaSelectCharPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION() void HandleClientEvent(EAoaGameClientEvent Event, int32 Result);
	UFUNCTION() void HandleStageSelected(int32 Index, const FString& CharacterId);
	UFUNCTION() void HandleStageCreate(int32 Index);
	UFUNCTION() void HandleStageConfirm(int32 Index, const FString& CharacterId);
	UFUNCTION() void HandleStageEnterWorld(int32 Index, const FString& CharacterId);
	UFUNCTION() void HandleStageVisualFailed(int32 Index);
	UFUNCTION() void HandleStagePhase(int32 Index, AActor* Preview, FName Phase);

	// ---- Dev/test API (same code paths as the UI)
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") FString DevGetState() const;
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") FString DevGetRosterSummary() const;
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevSelectSlot(int32 SeatIndex);
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevConfirm();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevBackToRoster();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevRetry();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevBackToLogin();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevSimulateDisconnect();
	/** SC-01: fecha apenas o socket TCP real do GameClient (sem chamar HandleClientEvent) para testar queda real de rede. */
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevForceSocketDisconnect();
	/** Dev/test: same action as the "Tentar novamente" button of the entry failure dialog. */
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevCloseModalAndRetryEntry();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevSetFault(const FString& Fault);
	/** SC-01G dev/test: confirms a class evolution tier on the in-process GameServer/DataServer projection. */
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") bool DevSetServerClassTier(const FString& CharName, int32 Tier);
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevOpenCreate(int32 SeatIndex);
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevSubmitCreate(const FString& Name, int32 LobbyClass);
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevCancelCreate();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevOpenDelete();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevConfirmDelete();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevCancelDelete();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") FString DevGetSeatSummary(int32 SeatIndex) const;
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") bool DevIsSeatActorVisible(int32 SeatIndex) const;
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") FString DevGetModalSummary() const;
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") FString DevRotate(float Degrees);
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevPresentSlot(int32 SlotIndex);
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevSalute();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevSpin360();
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") void DevSetHoverRotation(bool bEnabled);
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") FString DevGetPresentationSummary() const;
	UFUNCTION(BlueprintCallable, Category = "SelectChar|Dev") FString DevGetMatteSummary() const;

protected:
	UPROPERTY() TObjectPtr<AAstrariumStage> Stage = nullptr;
	UPROPERTY() TObjectPtr<UAoaSelectCharWidget> Widget = nullptr;
	UPROPERTY() TObjectPtr<UAoaGameClientSubsystem> GameClient = nullptr;
	UPROPERTY() TObjectPtr<UAoaSelectCharFlowSubsystem> Flow = nullptr;
	UPROPERTY() TObjectPtr<UAoaSelectCharAssetCache> AssetCache = nullptr;

	EAoaSelectCharState State = EAoaSelectCharState::Boot;
	int32 Generation = 0;
	int32 NextLocalRequestId = 1;
	int32 LoginRequestId = -1;
	int32 ListRequestId = -1;
	int32 CreateRequestId = -1;
	int32 DeleteRequestId = -1;
	bool bListReceived = false;
	bool bPreviewsReceived = false;
	bool bSkipPreviewsFault = false;
	// SC-01G: asynchronous load of only the modular sets referenced by the current roster.
	bool bWaitingModularAssets = false;
	int32 PendingModularGeneration = -1;
	TArray<FString> PendingModularPaths;
	// Dev/test command-line automation for packaged T27/PIE validation (inactive without -AoaSelectAuto)
	bool bAutoFlow = false;
	int32 AutoSeat = 0;
	bool bAutoConfirm = false;
	bool bAutoCreateOpened = false;
	bool bAutoCreateSubmitted = false;
	double AutoCreateOpenTime = 0.0;
	bool bAutoConfirmRequested = false;
	bool bAutoConfirmSent = false;
	double AutoConfirmStageTime = 0.0;
	FString AutoCreateName;
	int32 AutoCreateClass = 0;
	// SC-01: captura automática de tela (dev/test) em qualquer resolução, ex.: -AoaSelectAutoShot=C:\...\shot.png [-AoaSelectAutoShotSeat=2]
	FString AutoShotPath;
	int32 AutoShotSeat = -1;
	double AutoShotReadyAt = -1.0;
	double AutoShotAt = -1.0;
	bool bAutoShotSelectDone = false;
	bool bAutoShotRequested = false;
	uint8 LastLoggedAutoState = 255;
	bool bWidgetInspectActive = false;
	FString bWidgetInspectName;
	int32 CurrentPage = 0;
	int32 PageCount = 1;
	TArray<FAoaSelectCharRosterEntry> RosterEntries;
	TArray<FAoaSelectCharPreviewData> Previews;

	double BootElapsed = 0.0;
	double ServerRetryAt = 0.0;
	double BootStartedAt = 0.0;
	int32 LoginAttempts = 0;
	FString LoadingMessage;

	// Entry request (single-use authorization + portal cover)
	bool bEntryPending = false;
	int32 EntryRequestId = -1;
	int32 PendingSlot = -1;
	FString PendingName;
	FString PendingCharId;
	bool bEntryAuthReceived = false;
	bool bEntryVisualComplete = false;
	double EntryStartedAt = 0.0;
	double PendingSelectSendAt = -1.0;
	double FakeRejectAt = -1.0;
	int32 FakeRejectResult = 1;
	bool bSentSelectToServer = false;
	bool bTravelPending = false;

	// Creation / deletion
	bool bCreatePending = false;
	int32 PendingCreateSlot = -1;
	FString PendingCreateName;
	int32 PendingCreateLobbyClass = -1;
	int32 CreatedRevealSlot = -1;
	bool bDeletePending = false;
	int32 PendingDeleteSlot = -1;
	FString PendingDeleteName;

	void BindSubsystems();
	void SetInputModeUI();
	void SetInputModeGame();
	void TryStartLogin();
	void RetryFlow();
	void BackToLogin();
	void ShowListError(const FString& Message);
	void UpdateLoading(const FString& Message);
	void RequestRosterRefresh();
	void BuildRoster();
	void EnableStage();
	void DisableStage();
	void SetStageEmpty();
	void OpenCreateForSeat(int32 SeatIndex);
	void SubmitCreate(const FString& RawName, int32 LobbyClass);
	void CancelCreate();
	void OpenDeleteConfirm();
	void SubmitDelete();
	void CancelDelete();
	void HandleEntryRejected(int32 Result);
	void SendSelectRequest();
	void TryFinalizeEntry();
	int32 MapSeatToServerSlot(int32 SeatIndex) const;
	int32 FindEntryIndexBySlot(int32 Slot) const;
	int32 FindSeatIndexByCharacterId(const FString& CharacterId) const;
	AAoaSelectCharHeroActor* GetHeroActor(int32 SeatIndex) const;
	static FString LobbyClassName(int32 LobbyClass);
	static int32 LobbyToServerClass(int32 LobbyClass);
	static TArray<FAetherSeat> MakeEmptySeats();
};
