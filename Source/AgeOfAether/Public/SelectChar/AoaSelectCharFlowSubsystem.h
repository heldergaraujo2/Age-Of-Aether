#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SelectChar/AoaSelectCharTypes.h"
#include "AoaSelectCharFlowSubsystem.generated.h"

/**
 * In-memory coordination of the account session -> Astrarium -> world entry flow.
 * It is a GameInstanceSubsystem so the credentials (kept only in memory), generation,
 * single-use entry authorization and the lean visual projection survive the level travel
 * between L_Aether_WorldOpen and L_SelectChar_Astrarium. Nothing here is written to disk.
 */
UCLASS()
class UAoaSelectCharFlowSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	// ---- account session (transient, never persisted)
	void BeginAccountSession(const FString& InAccount, const FString& InPassword);
	/** Starts a new selection cycle for the same account: increments generation and drops stale state. */
	void BeginSelectionCycle();
	void ClearSession();
	bool HasAccountSession() const { return bHasAccount; }
	FString GetAccount() const { return Account; }
	FString GetPassword() const { return Password; }
	int32 GetGeneration() const { return Generation; }
	int32 NextRequestId() { return NextRequest++; }
	bool IsCurrent(int32 InGeneration, int32 InRequestId) const { return InGeneration == Generation && InRequestId == LastAcceptedRequestId; }
	bool IsCurrentGeneration(int32 InGeneration) const { return InGeneration == Generation; }
	void SetLastAcceptedRequest(int32 InRequestId) { LastAcceptedRequestId = InRequestId; }

	// ---- entry authorization + visual cover: both required, consumed exactly once
	void BeginAuthorization(int32 InGeneration, int32 InRequestId, int32 InSlot, const FString& InName, const FString& InCharacterId);
	bool AuthorizeEntry(int32 InGeneration, int32 InRequestId);
	void RejectEntry(int32 InGeneration, int32 InRequestId, int32 InResult);
	bool MarkVisualCoverComplete(int32 InGeneration, int32 InRequestId);
	bool TryConsumeAuthorizedEntry(int32 InGeneration, int32 InRequestId, FAoaSelectCharEntryTicket& OutTicket);
	void CancelAuthorization(int32 InGeneration, int32 InRequestId);
	int32 GetAuthorizationSlot() const { return AuthSlot; }
	FString GetAuthorizationCharacterId() const { return AuthCharacterId; }
	int32 GetAuthorizationRequestId() const { return AuthReq; }
	bool IsEntryAuthorized() const { return bAuthorized && !bConsumed; }
	bool IsEntryRejected() const { return bRejected; }
	int32 GetRejectedResult() const { return RejectedResult; }

	// ---- world entry ticket after the portal cover completes (consumed once by L_Aether_WorldOpen)
	void MarkWorldEntryPending(const FAoaSelectCharEntryTicket& Ticket) { bWorldPending = true; WorldTicket = Ticket; }
	bool ConsumeWorldEntryPending(FAoaSelectCharEntryTicket& OutTicket);
	bool HasWorldEntryPending() const { return bWorldPending; }

	// ---- visual projection cache keyed by CharacterId
	void ClearPreviewData() { PreviewById.Reset(); }
	void SetPreviewDataById(const FString& CharacterId, const FAoaSelectCharPreviewData& Data) { PreviewById.Add(CharacterId, Data); }
	bool GetPreviewDataById(const FString& CharacterId, FAoaSelectCharPreviewData& Out) const;
	const TMap<FString, FAoaSelectCharPreviewData>& GetAllPreviewData() const { return PreviewById; }

	// ---- flow phase + dev fault injection for error scenarios (T03/T21); never affects production unless set
	void SetFlowPhase(EAoaSelectCharFlowPhase InPhase) { Phase = InPhase; }
	EAoaSelectCharFlowPhase GetFlowPhase() const { return Phase; }
	void SetDevFault(const FString& Fault) { DevFault = Fault.ToLower(); }
	/** Returns and clears the pending injected fault, if any. */
	FString ConsumeDevFault();
	FString GetSummary() const;

private:
	FString Account;
	FString Password;
	bool bHasAccount = false;
	int32 Generation = 0;
	int32 NextRequest = 1;
	int32 LastAcceptedRequestId = -1;
	EAoaSelectCharFlowPhase Phase = EAoaSelectCharFlowPhase::Idle;

	bool bAuthorized = false;
	bool bVisualCover = false;
	bool bConsumed = false;
	bool bRejected = false;
	int32 RejectedResult = -1;
	int32 AuthGen = -1;
	int32 AuthReq = -1;
	int32 AuthSlot = -1;
	FString AuthName;
	FString AuthCharacterId;

	bool bWorldPending = false;
	FAoaSelectCharEntryTicket WorldTicket;

	TMap<FString, FAoaSelectCharPreviewData> PreviewById;
	FString DevFault;
};
