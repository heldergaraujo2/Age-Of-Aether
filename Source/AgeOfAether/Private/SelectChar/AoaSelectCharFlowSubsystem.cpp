#include "SelectChar/AoaSelectCharFlowSubsystem.h"

void UAoaSelectCharFlowSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UAoaSelectCharFlowSubsystem::Deinitialize()
{
	ClearSession();
	Super::Deinitialize();
}

void UAoaSelectCharFlowSubsystem::BeginAccountSession(const FString& InAccount, const FString& InPassword)
{
	// Switching account/realm clears every visual, authorization and callback token of the previous session
	// before the first frame of the new one (generation increments invalidate all late responses).
	Account = InAccount;
	Password = InPassword;
	bHasAccount = !Account.IsEmpty();
	// DevFault is intentionally preserved here: the lobby can arm a controlled fault before opening the
	// Astrarium, and the controller consumes it once after login (T03/T21). ClearSession clears it.
	BeginSelectionCycle();
}

void UAoaSelectCharFlowSubsystem::BeginSelectionCycle()
{
	++Generation;
	if (Generation <= 0) { Generation = 1; }
	NextRequest = 1;
	LastAcceptedRequestId = -1;
	PreviewById.Reset();
	bAuthorized = false; bVisualCover = false; bConsumed = false; bRejected = false; RejectedResult = -1;
	AuthGen = -1; AuthReq = -1; AuthSlot = -1; AuthName.Empty(); AuthCharacterId.Empty();
	bWorldPending = false; WorldTicket = FAoaSelectCharEntryTicket();
	Phase = EAoaSelectCharFlowPhase::LoadingList;
}

void UAoaSelectCharFlowSubsystem::ClearSession()
{
	++Generation;
	if (Generation <= 0) { Generation = 1; }
	Account.Empty(); Password.Empty(); bHasAccount = false;
	LastAcceptedRequestId = -1;
	PreviewById.Reset();
	bAuthorized = false; bVisualCover = false; bConsumed = false; bRejected = false; RejectedResult = -1;
	AuthGen = -1; AuthReq = -1; AuthSlot = -1; AuthName.Empty(); AuthCharacterId.Empty();
	bWorldPending = false; WorldTicket = FAoaSelectCharEntryTicket();
	Phase = EAoaSelectCharFlowPhase::Idle;
	DevFault.Empty();
}

void UAoaSelectCharFlowSubsystem::BeginAuthorization(int32 InGeneration, int32 InRequestId, int32 InSlot, const FString& InName, const FString& InCharacterId)
{
	if (InGeneration != Generation) { return; }
	AuthGen = InGeneration; AuthReq = InRequestId; AuthSlot = InSlot; AuthName = InName; AuthCharacterId = InCharacterId;
	bAuthorized = false; bVisualCover = false; bConsumed = false; bRejected = false; RejectedResult = -1;
	Phase = EAoaSelectCharFlowPhase::Authorizing;
}

bool UAoaSelectCharFlowSubsystem::AuthorizeEntry(int32 InGeneration, int32 InRequestId)
{
	if (InGeneration != Generation || InRequestId != AuthReq || AuthGen != InGeneration || bConsumed || bRejected) { return false; }
	bAuthorized = true;
	return true;
}

void UAoaSelectCharFlowSubsystem::RejectEntry(int32 InGeneration, int32 InRequestId, int32 InResult)
{
	if (InGeneration != Generation || InRequestId != AuthReq || bConsumed) { return; }
	bRejected = true; RejectedResult = InResult;
}

bool UAoaSelectCharFlowSubsystem::MarkVisualCoverComplete(int32 InGeneration, int32 InRequestId)
{
	if (InGeneration != Generation || InRequestId != AuthReq || AuthGen != InGeneration || bConsumed || bRejected) { return false; }
	bVisualCover = true;
	return true;
}

bool UAoaSelectCharFlowSubsystem::TryConsumeAuthorizedEntry(int32 InGeneration, int32 InRequestId, FAoaSelectCharEntryTicket& OutTicket)
{
	// Authorized by the server AND covered by the portal animation; consumed exactly once.
	if (InGeneration != Generation || InRequestId != AuthReq || AuthGen != InGeneration) { return false; }
	if (!bAuthorized || !bVisualCover || bConsumed || bRejected) { return false; }
	bConsumed = true;
	OutTicket.Slot = AuthSlot;
	OutTicket.Name = AuthName;
	OutTicket.CharacterId = AuthCharacterId;
	OutTicket.Generation = InGeneration;
	OutTicket.RequestId = InRequestId;
	Phase = EAoaSelectCharFlowPhase::Departing;
	return true;
}

void UAoaSelectCharFlowSubsystem::CancelAuthorization(int32 InGeneration, int32 InRequestId)
{
	if (InGeneration != Generation || InRequestId != AuthReq) { return; }
	bAuthorized = false; bVisualCover = false; bConsumed = false; bRejected = false; RejectedResult = -1;
	AuthReq = -1; AuthSlot = -1; AuthName.Empty(); AuthCharacterId.Empty();
	Phase = EAoaSelectCharFlowPhase::Ready;
}

bool UAoaSelectCharFlowSubsystem::ConsumeWorldEntryPending(FAoaSelectCharEntryTicket& OutTicket)
{
	if (!bWorldPending) { return false; }
	bWorldPending = false;
	OutTicket = WorldTicket;
	WorldTicket = FAoaSelectCharEntryTicket();
	return true;
}

bool UAoaSelectCharFlowSubsystem::GetPreviewDataById(const FString& CharacterId, FAoaSelectCharPreviewData& Out) const
{
	if (const FAoaSelectCharPreviewData* Found = PreviewById.Find(CharacterId)) { Out = *Found; return true; }
	return false;
}

FString UAoaSelectCharFlowSubsystem::ConsumeDevFault()
{
	if (DevFault.IsEmpty()) { return FString(); }
	const FString Out = DevFault;
	DevFault.Empty();
	return Out;
}

FString UAoaSelectCharFlowSubsystem::GetSummary() const
{
	return FString::Printf(TEXT("account=%s hasSession=%d gen=%d phase=%d authorized=%d cover=%d consumed=%d rejected=%d slot=%d name=%s previews=%d worldPending=%d"),
		*Account, bHasAccount ? 1 : 0, Generation, static_cast<int32>(Phase), bAuthorized ? 1 : 0, bVisualCover ? 1 : 0, bConsumed ? 1 : 0, bRejected ? 1 : 0,
		AuthSlot, *AuthName, PreviewById.Num(), bWorldPending ? 1 : 0);
}
