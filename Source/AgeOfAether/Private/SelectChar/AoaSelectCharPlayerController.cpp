#include "SelectChar/AoaSelectCharPlayerController.h"
#include "Character/AoaModularBody.h"
#include "Network/AoaGameServerSubsystem.h"
#include "Network/AoaDataServerSubsystem.h"
#include "SelectChar/AoaSelectCharAssetCache.h"
#include "SelectChar/AoaSelectCharFlowSubsystem.h"
#include "SelectChar/AoaSelectCharHeroActor.h"
#include "SelectChar/AoaSelectCharTypes.h"
#include "SelectChar/AoaSelectCharWidget.h"
#include "AstrariumStage.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemRowCodec.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UnrealClient.h"

namespace
{
	const TCHAR* kWorldOpenMap = TEXT("/Game/AgeOfAether/World/L_Aether_WorldOpen");
	const double kEntryTimeoutSeconds = 25.0;
	const int32 kMaxLoginAttempts = 16;
}

AAoaSelectCharPlayerController::AAoaSelectCharPlayerController()
{
	bAutoManageActiveCameraTarget = false;
	bShowMouseCursor = true;
	PrimaryActorTick.bCanEverTick = true;
}

void AAoaSelectCharPlayerController::BindSubsystems()
{
	UWorld* W = GetWorld();
	if (!W) { return; }
	GameClient = W->GetSubsystem<UAoaGameClientSubsystem>();
	UGameInstance* GI = W->GetGameInstance();
	Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr;
	AssetCache = GI ? GI->GetSubsystem<UAoaSelectCharAssetCache>() : nullptr;
	if (GameClient)
	{
		GameClient->OnEvent.RemoveAll(this);
		GameClient->OnEvent.AddUObject(this, &AAoaSelectCharPlayerController::HandleClientEvent);
	}
}

TArray<FAetherSeat> AAoaSelectCharPlayerController::MakeEmptySeats()
{
	TArray<FAetherSeat> Seats;
	Seats.SetNum(5);
	return Seats;
}

void AAoaSelectCharPlayerController::BeginPlay()
{
	Super::BeginPlay();
	BindSubsystems();
	SetShowMouseCursor(true);
	SetInputMode(FInputModeUIOnly());

	UWorld* W = GetWorld();
	if (!W || !Flow || !AssetCache) { UE_LOG(LogTemp, Error, TEXT("AgeOfAether[SelectChar]: subsistemas ausentes no mapa do Astrario.")); return; }

	// Single owner of the stage and of the overlay UI: the plugin HUD is never used and no second stage is spawned.
	for (TActorIterator<AAstrariumStage> It(W); It; ++It) { Stage = *It; break; }
	if (!Stage)
	{
		Stage = W->SpawnActor<AAstrariumStage>(AAstrariumStage::StaticClass(), FTransform::Identity);
	}
	if (Stage)
	{
		Stage->UseDemoWhenEmpty = false;
		Stage->EnableInputPolling = false;
		Stage->ShowOverlay = false;
		Stage->OwnCamera = true;
		Stage->OnSelected.AddDynamic(this, &AAoaSelectCharPlayerController::HandleStageSelected);
		Stage->OnCreateCharacter.AddDynamic(this, &AAoaSelectCharPlayerController::HandleStageCreate);
		Stage->OnConfirmRequested.AddDynamic(this, &AAoaSelectCharPlayerController::HandleStageConfirm);
		Stage->OnEnterWorld.AddDynamic(this, &AAoaSelectCharPlayerController::HandleStageEnterWorld);
		Stage->OnSeatVisualFailed.AddDynamic(this, &AAoaSelectCharPlayerController::HandleStageVisualFailed);
		Stage->OnPreviewPhase.AddDynamic(this, &AAoaSelectCharPlayerController::HandleStagePhase);
		if (Stage->Ready && Stage->OwnCamera) { SetViewTarget(Stage); }
	}
	Widget = CreateWidget<UAoaSelectCharWidget>(this, UAoaSelectCharWidget::StaticClass());
	if (Widget)
	{
		Widget->SetBackCallback([this]() { BackToLogin(); });
		Widget->SetDeleteCallback([this]() { OpenDeleteConfirm(); });
		Widget->AddToViewport(10);
		Widget->SetAccountLabel(Flow->GetAccount());
	}
	AssetCache->EnsureRequested();

	if (!Flow->HasAccountSession())
	{
		State = EAoaSelectCharState::Error;
		Flow->SetFlowPhase(EAoaSelectCharFlowPhase::Error);
		if (Widget) { Widget->ShowError(TEXT("Sessao indisponivel"), TEXT("Nenhuma conta autenticada. Volte ao login para entrar."), nullptr); }
		SetInputMode(FInputModeUIOnly());
		return;
	}
	// Optional dev/test automation driven by command line (never active without -AoaSelectAuto).
	{
		const TCHAR* Cmd = FCommandLine::Get();
		if (FParse::Param(Cmd, TEXT("AoaSelectAuto")))
		{
			bAutoFlow = true;
			FString V;
			if (FParse::Value(Cmd, TEXT("AoaSelectSeat="), V)) { AutoSeat = FMath::Clamp(FCString::Atoi(*V), 0, 4); }
			if (FParse::Value(Cmd, TEXT("AoaSelectAutoConfirm="), V)) { bAutoConfirm = FCString::Atoi(*V) != 0; }
			if (FParse::Value(Cmd, TEXT("AoaSelectAutoCreate="), V))
			{
				FString NamePart = V, ClassPart;
				if (V.Split(TEXT(","), &NamePart, &ClassPart)) { AutoCreateName = NamePart.TrimStartAndEnd(); AutoCreateClass = FMath::Clamp(FCString::Atoi(*ClassPart), 0, 6); }
				else { AutoCreateName = V.TrimStartAndEnd(); AutoCreateClass = 0; }
			}
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO enabled seat=%d confirm=%d create=%s class=%d"), AutoSeat, bAutoConfirm ? 1 : 0, *AutoCreateName, AutoCreateClass);
		}
		if (FParse::Value(Cmd, TEXT("AoaSelectAutoShot="), AutoShotPath))
		{
			FString ShotSeat;
			if (FParse::Value(Cmd, TEXT("AoaSelectAutoShotSeat="), ShotSeat)) { AutoShotSeat = FMath::Clamp(FCString::Atoi(*ShotSeat), 0, 4); }
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTOSHOT enabled path=%s seat=%d"), *AutoShotPath, AutoShotSeat);
		}
	}
	// New selection cycle for the authenticated account: increments generation, clears stale previews/auth.
	Flow->BeginSelectionCycle();
	Flow->SetFlowPhase(EAoaSelectCharFlowPhase::LoadingList);
	Generation = Flow->GetGeneration();
	State = EAoaSelectCharState::Boot;
	BootStartedAt = W->GetTimeSeconds();
	LoginAttempts = 0;
	UpdateLoading(TEXT("Carregando personagens..."));
	SetStageEmpty();
	DisableStage();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: Astrario iniciado conta=%s gen=%d stageReady=%d cacheReady=%d"), *Flow->GetAccount(), Generation, (Stage && Stage->Ready) ? 1 : 0, AssetCache->IsReady() ? 1 : 0);
}

void AAoaSelectCharPlayerController::EndPlay(const EEndPlayReason::Type Reason)
{
	if (GameClient) { GameClient->OnEvent.RemoveAll(this); }
	if (Stage)
	{
		Stage->OnSelected.RemoveAll(this);
		Stage->OnCreateCharacter.RemoveAll(this);
		Stage->OnConfirmRequested.RemoveAll(this);
		Stage->OnEnterWorld.RemoveAll(this);
		Stage->OnSeatVisualFailed.RemoveAll(this);
		Stage->OnPreviewPhase.RemoveAll(this);
	}
	Super::EndPlay(Reason);
}

void AAoaSelectCharPlayerController::UpdateLoading(const FString& Message)
{
	LoadingMessage = Message;
	if (Widget) { Widget->ShowLoading(Message); }
}

void AAoaSelectCharPlayerController::SetInputModeUI()
{
	SetInputMode(FInputModeUIOnly());
	if (Widget) { Widget->SetKeyboardFocus(); }
}

void AAoaSelectCharPlayerController::SetInputModeGame()
{
	SetShowMouseCursor(true);
	FInputModeGameAndUI Mode;
	Mode.SetHideCursorDuringCapture(false);
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	SetInputMode(Mode);
}

void AAoaSelectCharPlayerController::DisableStage()
{
	if (Stage) { Stage->SetInputEnabled(false); Stage->ShowOverlay = false; }
	if (Widget) { Widget->SetPersistentVisible(false); }
	SetShowMouseCursor(true);
	SetInputMode(FInputModeUIOnly());
	if (Widget) { Widget->SetKeyboardFocus(); }
}

void AAoaSelectCharPlayerController::EnableStage()
{
	if (Widget) { Widget->SetPersistentVisible(true); }
	if (Stage)
	{
		Stage->ShowOverlay = true;
		Stage->SetInputEnabled(true);
	}
	SetInputModeGame();
}

void AAoaSelectCharPlayerController::SetStageEmpty()
{
	if (Stage) { Stage->SetRoster(MakeEmptySeats()); }
}

void AAoaSelectCharPlayerController::TryStartLogin()
{
	if (!GameClient || !Flow) { return; }
	// A list/preview retry happens on the same authenticated session (the GameServer ignores a second F1 01
	// on a socket that is already logged in). Reuse the session and request a fresh list + projection.
	if (GameClient->GetSessionState() >= 2 && GameClient->GetCurrentAccount().Equals(Flow->GetAccount(), ESearchCase::IgnoreCase))
	{
		RequestRosterRefresh();
		return;
	}
	const bool bOk = GameClient->RequestLogin(Flow->GetAccount(), Flow->GetPassword());
	if (!bOk)
	{
		++LoginAttempts;
		if (LoginAttempts >= kMaxLoginAttempts)
		{
			State = EAoaSelectCharState::Error;
			Flow->SetFlowPhase(EAoaSelectCharFlowPhase::Error);
			UpdateLoading(TEXT("Carregando personagens..."));
			if (Widget)
			{
				Widget->ShowError(TEXT("GameServer indisponivel"), FString::Printf(TEXT("Nao foi possivel conectar ao GameServer: %s"), *GameClient->GetLastError()),
					[this]() { RetryFlow(); });
			}
			SetInputModeUI();
			return;
		}
		State = EAoaSelectCharState::WaitingServer;
		ServerRetryAt = GetWorld()->GetTimeSeconds() + 0.5;
		UpdateLoading(TEXT("Conectando ao GameServer..."));
		return;
	}
	LoginAttempts = 0;
	State = EAoaSelectCharState::LoginPending;
	LoginRequestId = Flow->NextRequestId();
	Flow->SetLastAcceptedRequest(LoginRequestId);
	Flow->SetFlowPhase(EAoaSelectCharFlowPhase::LoadingList);
	UpdateLoading(TEXT("Autenticando conta..."));
}

void AAoaSelectCharPlayerController::RetryFlow()
{
	if (!Flow || !Flow->HasAccountSession()) { BackToLogin(); return; }
	if (Widget) { Widget->CloseModal(); }
	if (Stage) { Stage->CancelDeparture(); Stage->SetRoster(MakeEmptySeats()); Stage->ShowOverlay = false; Stage->SetInputEnabled(false); }
	Flow->BeginSelectionCycle();
	Flow->SetFlowPhase(EAoaSelectCharFlowPhase::LoadingList);
	Generation = Flow->GetGeneration();
	RosterEntries.Reset(); Previews.Reset();
	bListReceived = false; bPreviewsReceived = false; bSkipPreviewsFault = false;
	bEntryPending = false; bEntryAuthReceived = false; bEntryVisualComplete = false;
	PendingSelectSendAt = -1.0; FakeRejectAt = -1.0; bSentSelectToServer = false; bTravelPending = false;
	bCreatePending = false; bDeletePending = false; CreatedRevealSlot = -1;
	CurrentPage = 0; PageCount = 1;
	State = EAoaSelectCharState::Boot;
	BootStartedAt = GetWorld()->GetTimeSeconds();
	LoginAttempts = 0;
	DisableStage();
	UpdateLoading(TEXT("Carregando personagens..."));
}

void AAoaSelectCharPlayerController::BackToLogin()
{
	if (State == EAoaSelectCharState::Traveling) { return; }
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: voltando ao login (estado=%d)."), static_cast<int32>(State));
	if (Flow) { Flow->ClearSession(); }
	if (Stage) { Stage->SetInputEnabled(false); Stage->ShowOverlay = false; }
	UGameplayStatics::OpenLevel(this, FName(kWorldOpenMap), true);
}

void AAoaSelectCharPlayerController::ShowListError(const FString& Message)
{
	State = EAoaSelectCharState::Error;
	if (Flow)
	{
		Flow->SetFlowPhase(EAoaSelectCharFlowPhase::Error);
		Flow->ClearPreviewData();
	}
	if (Stage) { Stage->SetRoster(MakeEmptySeats()); Stage->SetInputEnabled(false); Stage->ShowOverlay = false; }
	if (Widget)
	{
		Widget->ShowError(TEXT("Erro ao carregar personagens"), Message, [this]() { RetryFlow(); });
	}
	SetInputModeUI();
	UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: erro de lista: %s"), *Message);
}

void AAoaSelectCharPlayerController::RequestRosterRefresh()
{
	if (!GameClient || !Flow) { return; }
	State = EAoaSelectCharState::ListPending;
	Flow->SetFlowPhase(EAoaSelectCharFlowPhase::LoadingList);
	bListReceived = false; bPreviewsReceived = false;
	bWaitingModularAssets = false; PendingModularPaths.Reset();
	RosterEntries.Reset(); Previews.Reset();
	Flow->ClearPreviewData();
	ListRequestId = Flow->NextRequestId();
	Flow->SetLastAcceptedRequest(ListRequestId);
	const bool bListOk = GameClient->RequestCharList();
	const bool bPrevOk = bListOk && GameClient->RequestCharacterPreviews();
	if (!bListOk || !bPrevOk)
	{
		ShowListError(TEXT("Falha ao solicitar a lista de personagens ao GameServer."));
	}
}

void AAoaSelectCharPlayerController::HandleClientEvent(EAoaGameClientEvent Event, int32 Result)
{
	if (!Flow || !GameClient) { return; }
	if (Generation != Flow->GetGeneration()) { return; }
	if (Event == EAoaGameClientEvent::Login)
	{
		if (State != EAoaSelectCharState::LoginPending) { return; }
		if (Result != 0)
		{
			State = EAoaSelectCharState::Error;
			Flow->SetFlowPhase(EAoaSelectCharFlowPhase::Error);
			if (Widget)
			{
				const FString Msg = Result == 1 ? TEXT("Conta ou senha invalidos no GameServer.") : FString::Printf(TEXT("Falha de autenticacao no GameServer (codigo %d)."), Result);
				Widget->ShowError(TEXT("Falha no login"), Msg, [this]() { RetryFlow(); });
			}
			SetInputModeUI();
			return;
		}
		const FString Fault = Flow->ConsumeDevFault();
		if (Fault == TEXT("charlist"))
		{
			ShowListError(TEXT("Falha ao carregar a lista de personagens (falha simulada de teste)."));
			return;
		}
		bSkipPreviewsFault = (Fault == TEXT("previews"));
		if (!GameClient->RequestCharList())
		{
			ShowListError(FString::Printf(TEXT("Falha ao pedir a lista de personagens: %s"), *GameClient->GetLastError()));
			return;
		}
		if (!bSkipPreviewsFault && !GameClient->RequestCharacterPreviews())
		{
			ShowListError(FString::Printf(TEXT("Falha ao pedir a projecao visual dos personagens: %s"), *GameClient->GetLastError()));
			return;
		}
		ListRequestId = Flow->NextRequestId();
		Flow->SetLastAcceptedRequest(ListRequestId);
		State = EAoaSelectCharState::ListPending;
		bListReceived = false; bPreviewsReceived = false;
		RosterEntries.Reset(); Previews.Reset();
		Flow->ClearPreviewData();
		UpdateLoading(TEXT("Carregando personagens..."));
		return;
	}
	if (Event == EAoaGameClientEvent::CharList)
	{
		if (State != EAoaSelectCharState::ListPending && State != EAoaSelectCharState::PreviewsPending) { return; }
		if (Result != 0)
		{
			ShowListError(FString::Printf(TEXT("O GameServer recusou a lista de personagens (codigo %d)."), Result));
			return;
		}
		if (bSkipPreviewsFault)
		{
			ShowListError(TEXT("Falha ao carregar a aparencia dos personagens (falha simulada de teste)."));
			return;
		}
		RosterEntries.Reset();
		for (const FAoaClientCharacterInfo& C : GameClient->GetCharacters())
		{
			FAoaSelectCharRosterEntry E;
			E.Slot = C.Slot; E.Class = C.Class; E.ClassTier = C.ClassTier; E.Level = C.Level; E.Map = C.Map; E.X = C.X; E.Y = C.Y; E.Zen = C.Zen; E.Name = C.Name;
			RosterEntries.Add(MoveTemp(E));
		}
		bListReceived = true;
		if (bPreviewsReceived) { BuildRoster(); }
		else { State = EAoaSelectCharState::PreviewsPending; }
		return;
	}
	if (Event == EAoaGameClientEvent::CharacterPreviews)
	{
		if (State != EAoaSelectCharState::ListPending && State != EAoaSelectCharState::PreviewsPending) { return; }
		if (Result != 0)
		{
			ShowListError(FString::Printf(TEXT("O GameServer recusou a projecao visual dos personagens (codigo %d)."), Result));
			return;
		}
		Previews = GameClient->GetCharacterPreviews();
		bPreviewsReceived = true;
		if (bListReceived) { BuildRoster(); }
		else { State = EAoaSelectCharState::PreviewsPending; }
		return;
	}
	if (Event == EAoaGameClientEvent::CreateChar)
	{
		if (!bCreatePending) { return; }
		bCreatePending = false;
		if (Result == 0)
		{
			CreatedRevealSlot = PendingCreateSlot;
			if (Widget) { Widget->SetCreateBusy(true, TEXT("Personagem criado. Atualizando lista...")); }
			RequestRosterRefresh();
			if (State != EAoaSelectCharState::ListPending && State != EAoaSelectCharState::PreviewsPending)
			{
				// refresh failed: fall back to normal loading flow
			}
		}
		else
		{
			FString Msg;
			switch (Result)
			{
			case 1: Msg = TEXT("Nome invalido no servidor: use 2 a 14 letras/numeros."); break;
			case 2: Msg = TEXT("Espaco ocupado no servidor."); break;
			case 3: Msg = TEXT("Classe invalida no servidor."); break;
			case 4: Msg = TEXT("Sessao nao autenticada no servidor."); break;
			case 5: Msg = TEXT("Espaco de personagem invalido."); break;
			case 6: Msg = TEXT("Ja existe personagem com esse nome no servidor."); break;
			default: Msg = FString::Printf(TEXT("Servidor recusou a criacao (codigo %d)."), Result); break;
			}
			PendingCreateSlot = -1;
			if (Widget) { Widget->SetCreateError(Msg); }
		}
		return;
	}
	if (Event == EAoaGameClientEvent::DeleteChar)
	{
		if (!bDeletePending) { return; }
		bDeletePending = false;
		if (Result == 0)
		{
			if (Widget) { Widget->ShowLoading(TEXT("Personagem excluido. Atualizando lista...")); }
			RequestRosterRefresh();
		}
		else
		{
			FString Msg = Result == 4 ? TEXT("Sessao nao autenticada no servidor.") : Result == 1 ? TEXT("Personagem nao encontrado no servidor.") : FString::Printf(TEXT("Servidor recusou a exclusao (codigo %d)."), Result);
			if (Widget) { Widget->CloseModal(); }
			EnableStage();
			if (Stage) { Stage->ShowNotice(FString::Printf(TEXT("Falha ao excluir: %s"), *Msg), 4.f); }
		}
		return;
	}
	if (Event == EAoaGameClientEvent::SelectChar)
	{
		if (!bEntryPending || State != EAoaSelectCharState::Departing || !bSentSelectToServer) { return; }
		if (Result == 0)
		{
			const FAoaClientEnterInfo Info = GameClient->GetEnterInfo();
			if (Info.Result != 0 || Info.Slot != PendingSlot)
			{
				HandleEntryRejected(-4);
				return;
			}
			bEntryAuthReceived = Flow->AuthorizeEntry(Generation, EntryRequestId);
			if (!bEntryAuthReceived) { HandleEntryRejected(-4); return; }
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: entrada autorizada slot=%d nome=%s req=%d"), PendingSlot, *PendingName, EntryRequestId);
			TryFinalizeEntry();
		}
		else
		{
			HandleEntryRejected(Result);
		}
		return;
	}
	if (Event == EAoaGameClientEvent::Disconnected)
	{
		if (State == EAoaSelectCharState::Ready || State == EAoaSelectCharState::Empty) { return; }
		if (State == EAoaSelectCharState::Traveling) { return; }
		if (bEntryPending) { HandleEntryRejected(-3); return; }
		State = EAoaSelectCharState::Error;
		Flow->SetFlowPhase(EAoaSelectCharFlowPhase::Error);
		if (Widget)
		{
			Widget->ShowError(TEXT("Conexao encerrada"), TEXT("A conexao com o GameServer foi encerrada."), [this]() { RetryFlow(); });
		}
		SetInputModeUI();
		return;
	}
}

void AAoaSelectCharPlayerController::BuildRoster()
{
	if (!Flow || !Stage) { return; }
	const FAoaSelectCharRosterValidation Validation = AoaSelectCharRules::ValidateRoster(RosterEntries, Previews, CurrentPage, 8, 5);
	if (!Validation.bValid)
	{
		ShowListError(Validation.Error);
		return;
	}
	CurrentPage = Validation.PageIndex;
	PageCount = Validation.PageCount;
	const TArray<FAoaSelectCharSeatSlot> SeatSlots = AoaSelectCharRules::BuildSeatSlots(RosterEntries, CurrentPage, 5);
	// SC-01G: resolve each preview's confirmed class+tier and request only the referenced modular sets.
	// Late list arrivals/changes are handled naturally because every BuildRoster recomputes the required paths.
	if (AoaModularBody::IsModularVisualEnabled() && AssetCache)
	{
		TArray<FString> Required;
		for (const FAoaSelectCharPreviewData& P : Previews)
		{
			int32 Tier = P.ClassTier;
			if (Tier == 0)
			{
				for (const FAoaSelectCharRosterEntry& E : RosterEntries) { if (E.Slot == P.Slot) { Tier = FMath::Max(Tier, E.ClassTier); break; } }
			}
			if (const FAoaModularBodyEntry* Entry = AoaModularBody::Resolve(P.Class, Tier))
			{
				Required.Add(Entry->IdlePath);
				for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { Required.Add(Entry->RegionPaths[R]); }
			}
			else
			{
				UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: preview slot=%d class=%d tier=%d sem aparencia modular valida; vaga falhara isoladamente."), P.Slot, P.Class, Tier);
			}
		}
		AssetCache->EnsureAdditionalPaths(Required);
		if (!AssetCache->ArePathsLoaded(Required))
		{
			// Same account/session with already visible seats: keep the last valid lobby assembly until the
			// new resources arrive (final confirmed form never drops to legacy/intermediate while loading).
			bool bSameVisibleRoster = false;
			if (Stage && Stage->GetActiveActorCount() > 0)
			{
				const TArray<FAoaSelectCharSeatSlot> CurrentSlots = AoaSelectCharRules::BuildSeatSlots(RosterEntries, CurrentPage, 5);
				bSameVisibleRoster = true;
				for (int32 I = 0; I < 5; ++I)
				{
					const FString WantId = (CurrentSlots.IsValidIndex(I) && CurrentSlots[I].SourceSlot >= 0) ? AoaSelectCharRules::MakeCharacterId(CurrentSlots[I].SourceSlot) : FString();
					const FString HaveId = Stage->Roster.IsValidIndex(I) ? Stage->Roster[I].CharacterId : FString();
					if (WantId != HaveId) { bSameVisibleRoster = false; break; }
				}
			}
			bWaitingModularAssets = true;
			PendingModularGeneration = Flow ? Flow->GetGeneration() : -1;
			PendingModularPaths = MoveTemp(Required);
			if (bSameVisibleRoster)
			{
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: recursos modulares em atraso; mantendo o ultimo conjunto valido das vagas visiveis ate o lote concluir."));
				return;
			}
			// Initial build / changed roster: build now (delayed seats fail isolated and stay on the safe
			// loading state; other seats remain available) and rebuild automatically when the batch finishes.
		}
		else
		{
			bWaitingModularAssets = false;
			PendingModularPaths.Reset();
		}
	}
	Flow->ClearPreviewData();
	TArray<FAetherSeat> Seats; Seats.SetNum(5);
	for (int32 I = 0; I < 5; ++I)
	{
		FAetherSeat& Seat = Seats[I];
		Seat.Color = FLinearColor(1.f, 0.42f, 0.12f, 1.f); // only used by the stage fire light; never applied to hero materials
		Seat.PreviewClass = AAoaSelectCharHeroActor::StaticClass();
		Seat.ModelOffset = FTransform::Identity;
		if (!SeatSlots.IsValidIndex(I) || SeatSlots[I].SourceSlot < 0) { continue; }
		const int32 Slot = SeatSlots[I].SourceSlot;
		const int32 EntryIdx = FindEntryIndexBySlot(Slot);
		if (EntryIdx == INDEX_NONE) { continue; }
		const FAoaSelectCharRosterEntry& E = RosterEntries[EntryIdx];
		const FString CharId = AoaSelectCharRules::MakeCharacterId(Slot);
		Seat.CharacterId = CharId;
		Seat.DisplayName = E.Name;
		Seat.Archetype = AoaSelectCharRules::ClassDisplayName(E.Class);
		Seat.Level = FMath::Max(1, E.Level);
		Seat.Region = AoaSelectCharRules::MapDisplayName(E.Map);
		Seat.Color = AoaSelectCharRules::ClassAccentColor(E.Class);
		Seat.VisualRevision = 0;
		FAoaSelectCharPreviewData Prev;
		if (AoaSelectCharRules::FindPreviewForSlot(Previews, Slot, Prev))
		{
			// Preserve the server name/class/level as authority; if the projection carries a newer level/name, keep native list.
			Prev.Slot = Slot;
			Prev.Name = E.Name;
			Prev.Class = E.Class;
			// Confirmed evolution tier: both F3 00 and F3 32 tails carry the raw server value; fallback keeps 0 (safe start).
			Prev.ClassTier = Prev.ClassTier != 0 ? Prev.ClassTier : E.ClassTier;
			Prev.Level = E.Level;
			Prev.Map = E.Map;
			Flow->SetPreviewDataById(CharId, Prev);
			const FAoaSelectCharPresentationProfile Profile = AoaSelectCharRules::ResolvePresentationProfile(Prev);
			Seat.bCanFly = Profile.bCanFly;
			Seat.VisualRevision = Prev.ComputeVisualRevision();
			// Real equipment names for the inspection side panel (8 slots: Helm, Armor, Gloves, Pants, Boots, Weapon, Shield, Wings).
			TArray<FString> EquipNames; EquipNames.SetNum(8);
			auto EquipSlotIndex = [](EAoaEquipmentSlot S) -> int32
			{
				switch (S)
				{
				case EAoaEquipmentSlot::Helm: return 0;
				case EAoaEquipmentSlot::Armor: return 1;
				case EAoaEquipmentSlot::Gloves: return 2;
				case EAoaEquipmentSlot::Pants: return 3;
				case EAoaEquipmentSlot::Boots: return 4;
				case EAoaEquipmentSlot::Weapon: return 5;
				case EAoaEquipmentSlot::Shield: return 6;
				case EAoaEquipmentSlot::Wings: return 7;
				default: return -1;
				}
			};
			for (const FAoaSelectCharItemData& It : Prev.Items)
			{
				const FAoaItemDefinition* ItDef = It.DefinitionId.IsEmpty() ? nullptr : FAoaItemRegistry::Find(FName(*It.DefinitionId));
				if (!ItDef && It.ItemId > 0) { ItDef = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(It.ItemId)); }
				if (!ItDef) { continue; }
				const int32 SlotIdx = EquipSlotIndex(ItDef->EquipSlot);
				if (!EquipNames.IsValidIndex(SlotIdx)) { continue; }
				FString Label = ItDef->DisplayName.ToString();
				const FString EnhText = AoaItemRow::EnhancementText(It.Enhancement);
				if (!EnhText.IsEmpty()) { Label += TEXT(" ") + EnhText; }
				if (!EquipNames[SlotIdx].IsEmpty()) { EquipNames[SlotIdx] += TEXT(" / "); }
				EquipNames[SlotIdx] += Label;
			}
			Seat.EquipmentNames = MoveTemp(EquipNames);
			Seat.VisualRevision += 0;
		}
		else
		{
			// Missing visual projection: occupied character stays occupied and its actor reports a visual failure.
			// It is never treated as unarmed and never replaced by a demonstration model.
			Seat.bCanFly = false;
			Seat.VisualRevision = -1;
		}
	}
	Stage->SetRoster(Seats);
	int32 FailedSeats = 0;
	for (int32 I = 0; I < 5; ++I) { if (!Seats[I].CharacterId.IsEmpty() && !Stage->IsSeatReady(I)) { ++FailedSeats; } }
	const bool bAny = RosterEntries.Num() > 0;
	State = bAny ? EAoaSelectCharState::Ready : EAoaSelectCharState::Empty;
	Flow->SetFlowPhase(bAny ? EAoaSelectCharFlowPhase::Ready : EAoaSelectCharFlowPhase::Empty);
	if (Widget) { Widget->CloseModal(); }
	EnableStage();
	if (Stage)
	{
		if (!bAny) { Stage->ShowNotice(TEXT("Conta sem personagens. Crie seu primeiro personagem."), 4.f); }
		else if (CreatedRevealSlot >= 0)
		{
			const int32 SeatIdx = FindSeatIndexByCharacterId(AoaSelectCharRules::MakeCharacterId(CreatedRevealSlot));
			if (SeatIdx != INDEX_NONE && Stage->IsSeatReady(SeatIdx))
			{
				Stage->SelectSeat(SeatIdx);
				Stage->ShowNotice(FString::Printf(TEXT("%s criado no GameServer."), *PendingCreateName), 3.5f);
			}
			else { Stage->ShowNotice(TEXT("Personagem criado, mas o visual falhou ao carregar."), 4.f); }
		}
		else if (FailedSeats > 0)
		{
			Stage->ShowNotice(FString::Printf(TEXT("Falha ao carregar o visual de %d vaga(s). As demais continuam disponiveis."), FailedSeats), 4.5f);
		}
	}
	CreatedRevealSlot = -1;
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: roster aplicado chars=%d atores=%d page=%d/%d state=%d | %s"), RosterEntries.Num(), Stage ? Stage->GetActiveActorCount() : 0, CurrentPage + 1, PageCount, static_cast<int32>(State), Stage ? *Stage->GetRosterSummary() : TEXT("sem stage"));
}

int32 AAoaSelectCharPlayerController::FindEntryIndexBySlot(int32 Slot) const
{
	for (int32 I = 0; I < RosterEntries.Num(); ++I) { if (RosterEntries[I].Slot == Slot) { return I; } }
	return INDEX_NONE;
}

int32 AAoaSelectCharPlayerController::FindSeatIndexByCharacterId(const FString& CharacterId) const
{
	if (!Stage) { return INDEX_NONE; }
	for (int32 I = 0; I < Stage->Roster.Num(); ++I)
	{
		if (Stage->Roster[I].CharacterId == CharacterId) { return I; }
	}
	return INDEX_NONE;
}

AAoaSelectCharHeroActor* AAoaSelectCharPlayerController::GetHeroActor(int32 SeatIndex) const
{
	if (!Stage) { return nullptr; }
	return Cast<AAoaSelectCharHeroActor>(Stage->GetSeatActor(SeatIndex));
}

int32 AAoaSelectCharPlayerController::MapSeatToServerSlot(int32 SeatIndex) const
{
	if (SeatIndex < 0 || SeatIndex >= 5) { return -1; }
	if (RosterEntries.Num() <= 5)
	{
		// Seats 0..4 are the native 0-based server slots, preserving holes (I, III, V => II and IV free).
		return SeatIndex;
	}
	const int32 Slot = CurrentPage * 5 + SeatIndex;
	return Slot <= 7 ? Slot : -1;
}

void AAoaSelectCharPlayerController::HandleStageSelected(int32 Index, const FString& CharacterId)
{
	if (State != EAoaSelectCharState::Ready) { return; }
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: herói selecionado index=%d id=%s"), Index, *CharacterId);
	if (Widget && Stage && !Stage->ShowingRoster) { Widget->SetInspectionActive(true, Stage->Roster.IsValidIndex(Index) ? Stage->Roster[Index].DisplayName : FString()); }
}

void AAoaSelectCharPlayerController::HandleStageCreate(int32 Index)
{
	if (State != EAoaSelectCharState::Ready && State != EAoaSelectCharState::Empty) { return; }
	if (bEntryPending || (Stage && Stage->Transitioning())) { return; }
	if (Widget && Widget->IsModalOpen()) { return; }
	OpenCreateForSeat(Index);
}

void AAoaSelectCharPlayerController::OpenCreateForSeat(int32 SeatIndex)
{
	if (!Stage || !Flow) { return; }
	const int32 TargetSlot = MapSeatToServerSlot(SeatIndex);
	if (TargetSlot < 0 || TargetSlot > 7) { Stage->ShowNotice(TEXT("Vaga invalida para criacao."), 2.5f); return; }
	for (const FAoaSelectCharRosterEntry& E : RosterEntries)
	{
		if (E.Slot == TargetSlot) { Stage->ShowNotice(TEXT("Esta vaga ja esta ocupada."), 2.5f); return; }
	}
	if (RosterEntries.Num() >= 5)
	{
		Stage->ShowNotice(TEXT("Limite de 5 personagens por conta atingido."), 3.f);
		return;
	}
	PendingCreateSlot = TargetSlot;
	PendingCreateName.Empty();
	PendingCreateLobbyClass = -1;
	DisableStage();
	if (Widget)
	{
		Widget->ShowCreate(TargetSlot, [this](const FString& Name, int32 LobbyClass) { SubmitCreate(Name, LobbyClass); }, [this](int32) { CancelCreate(); });
	}
}

void AAoaSelectCharPlayerController::SubmitCreate(const FString& RawName, int32 LobbyClass)
{
	if (!GameClient || !Flow || bCreatePending || PendingCreateSlot < 0) { return; }
	const FString Name = RawName.TrimStartAndEnd();
	bool bNameOk = Name.Len() >= 2 && Name.Len() <= 14;
	for (TCHAR C : Name) { if (!(FChar::IsAlnum(C) || C == TEXT('_') || C == TEXT('-'))) { bNameOk = false; break; } }
	if (!bNameOk)
	{
		if (Widget) { Widget->SetCreateError(TEXT("Nome invalido: use 2 a 14 letras/numeros (sem espacos).")); }
		return;
	}
	if (LobbyClass < 0 || LobbyClass >= 7)
	{
		if (Widget) { Widget->SetCreateError(TEXT("Classe invalida.")); }
		return;
	}
	for (const FAoaSelectCharRosterEntry& E : RosterEntries)
	{
		if (E.Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			if (Widget) { Widget->SetCreateError(TEXT("Ja existe um personagem com esse nome no servidor.")); }
			return;
		}
	}
	bCreatePending = true;
	PendingCreateName = Name;
	PendingCreateLobbyClass = LobbyClass;
	CreateRequestId = Flow->NextRequestId();
	if (Widget) { Widget->SetCreateBusy(true, TEXT("Criando personagem no GameServer...")); }
	if (!GameClient->RequestCreateChar(PendingCreateSlot, LobbyToServerClass(LobbyClass), Name))
	{
		bCreatePending = false;
		if (Widget) { Widget->SetCreateError(FString::Printf(TEXT("Falha ao enviar criacao ao GameServer: %s"), *GameClient->GetLastError())); }
	}
}

void AAoaSelectCharPlayerController::CancelCreate()
{
	if (bCreatePending) { return; }
	PendingCreateSlot = -1;
	if (Widget) { Widget->CloseModal(); }
	EnableStage();
}

void AAoaSelectCharPlayerController::OpenDeleteConfirm()
{
	if (!Stage || !Flow || State != EAoaSelectCharState::Ready || Stage->ShowingRoster || Stage->Transitioning()) { return; }
	if (Widget && Widget->IsModalOpen()) { return; }
	if (!Stage->Roster.IsValidIndex(Stage->ActiveSeat)) { return; }
	const FAetherSeat& Seat = Stage->Roster[Stage->ActiveSeat];
	int32 Slot = -1;
	if (!AoaSelectCharRules::ParseCharacterId(Seat.CharacterId, Slot)) { return; }
	const int32 EntryIdx = FindEntryIndexBySlot(Slot);
	if (EntryIdx == INDEX_NONE) { return; }
	PendingDeleteSlot = Slot;
	PendingDeleteName = RosterEntries[EntryIdx].Name;
	DisableStage();
	if (Widget)
	{
		Widget->ShowDeleteConfirm(PendingDeleteName, [this]() { SubmitDelete(); }, [this]() { CancelDelete(); });
	}
}

void AAoaSelectCharPlayerController::SubmitDelete()
{
	if (!GameClient || !Flow || bDeletePending || PendingDeleteSlot < 0) { return; }
	bDeletePending = true;
	DeleteRequestId = Flow->NextRequestId();
	if (!GameClient->RequestDeleteChar(PendingDeleteSlot, PendingDeleteName))
	{
		bDeletePending = false;
		if (Widget) { Widget->CloseModal(); }
		EnableStage();
		if (Stage) { Stage->ShowNotice(TEXT("Falha ao enviar exclusao ao GameServer."), 3.5f); }
	}
}

void AAoaSelectCharPlayerController::CancelDelete()
{
	if (bDeletePending) { return; }
	PendingDeleteSlot = -1;
	if (Widget) { Widget->CloseModal(); }
	EnableStage();
}

void AAoaSelectCharPlayerController::HandleStageConfirm(int32 Index, const FString& CharacterId)
{
	if (State != EAoaSelectCharState::Ready || !Stage || !Flow || bEntryPending) { return; }
	if (Stage->ShowingRoster || !Stage->IsSeatReady(Index)) { return; }
	int32 Slot = -1;
	if (!AoaSelectCharRules::ParseCharacterId(CharacterId, Slot)) { return; }
	const int32 EntryIdx = FindEntryIndexBySlot(Slot);
	if (EntryIdx == INDEX_NONE) { return; }
	const FAoaSelectCharRosterEntry& E = RosterEntries[EntryIdx];
	// Capture a stable copy of the selection/account/request identity at confirmation; never derive it later.
	bEntryPending = true;
	bEntryAuthReceived = false;
	bEntryVisualComplete = false;
	PendingSlot = Slot;
	PendingName = E.Name;
	PendingCharId = CharacterId;
	EntryStartedAt = GetWorld()->GetTimeSeconds();
	PendingSelectSendAt = -1.0;
	FakeRejectAt = -1.0;
	bSentSelectToServer = false;
	State = EAoaSelectCharState::Departing;
	EntryRequestId = Flow->NextRequestId();
	Flow->SetLastAcceptedRequest(EntryRequestId);
	Flow->BeginAuthorization(Generation, EntryRequestId, Slot, PendingName, PendingCharId);
	if (Widget) { Widget->SetPersistentVisible(false); Widget->CloseModal(); }
	DisableStage();
	// Keep the Vigilia HUD transition overlay visible while the stage walks the hero through the portal.
	if (Stage) { Stage->ShowOverlay = true; }
	// The portal cover and the server authorization are coordinated; the animation never authorizes the travel.
	const FString Fault = Flow->ConsumeDevFault();
	if (Fault.StartsWith(TEXT("select_deny")))
	{
		FakeRejectResult = 1;
		FakeRejectAt = EntryStartedAt + 0.35;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: recusa de entrada simulada (fault=%s)."), *Fault);
		return;
	}
	if (Fault.StartsWith(TEXT("select_delay:")))
	{
		const float Delay = FMath::Clamp(FCString::Atof(*Fault.Mid(13)), 0.1f, 30.f);
		PendingSelectSendAt = EntryStartedAt + Delay;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: autorizacao atrasada simulada %.2fs."), Delay);
		return;
	}
	SendSelectRequest();
}

void AAoaSelectCharPlayerController::SendSelectRequest()
{
	if (!bEntryPending || !GameClient || bSentSelectToServer) { return; }
	bSentSelectToServer = true;
	if (!GameClient->RequestSelectChar(PendingSlot))
	{
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: falha ao enviar F3 03 select slot=%d: %s"), PendingSlot, *GameClient->GetLastError());
		HandleEntryRejected(-3);
	}
}

void AAoaSelectCharPlayerController::HandleEntryRejected(int32 Result)
{
	if (!bEntryPending) { return; }
	UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: entrada recusada/cancelada result=%d slot=%d req=%d"), Result, PendingSlot, EntryRequestId);
	bEntryPending = false;
	bEntryAuthReceived = false;
	bEntryVisualComplete = false;
	bTravelPending = false;
	PendingSelectSendAt = -1.0; FakeRejectAt = -1.0; bSentSelectToServer = false;
	if (Flow)
	{
		Flow->RejectEntry(Generation, EntryRequestId, Result);
		Flow->CancelAuthorization(Generation, EntryRequestId);
		Flow->SetFlowPhase(RosterEntries.Num() > 0 ? EAoaSelectCharFlowPhase::Ready : EAoaSelectCharFlowPhase::Empty);
	}
	PendingSlot = -1;
	const int32 UseResult = Result;
	if (Stage) { Stage->CancelDeparture(); }
	if (Widget) { Widget->SetPersistentVisible(true); Widget->CloseModal(); }
	if (UseResult == 4)
	{
		// Expired session: clear visual data and send the player back to login.
		State = EAoaSelectCharState::Error;
		if (Flow) { Flow->SetFlowPhase(EAoaSelectCharFlowPhase::Error); Flow->ClearPreviewData(); }
		if (Stage) { Stage->SetRoster(MakeEmptySeats()); Stage->SetInputEnabled(false); Stage->ShowOverlay = false; }
		if (Widget) { Widget->ShowError(TEXT("Sessao expirada"), TEXT("Sua sessao no GameServer expirou. Volte ao login para autenticar novamente."), nullptr); }
		SetInputModeUI();
		return;
	}
	State = RosterEntries.Num() > 0 ? EAoaSelectCharState::Ready : EAoaSelectCharState::Empty;
	FString Msg;
	switch (UseResult)
	{
	case 1: Msg = TEXT("Personagem indisponivel ou nao encontrado no servidor."); break;
	case -2: Msg = TEXT("Tempo esgotado aguardando autorizacao do GameServer."); break;
	case -3: Msg = TEXT("Falha de conexao ao pedir entrada no GameServer."); break;
	case -4: Msg = TEXT("Resposta de entrada invalida ou pedido expirado."); break;
	default: Msg = FString::Printf(TEXT("O GameServer recusou a entrada (codigo %d)."), UseResult); break;
	}
	if (Widget)
	{
		Widget->ShowError(TEXT("Falha ao entrar no mundo"), Msg, [this]() { if (Widget) { Widget->CloseModal(); } EnableStage(); if (Stage) { Stage->ShowNotice(TEXT("Pronto para tentar novamente."), 2.5f); } });
	}
	SetInputModeUI();
	// Keep the recovered camera/stage visible behind the dialog; the retry button restores the controls.
	UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: %s"), *Msg);
}

void AAoaSelectCharPlayerController::HandleStageEnterWorld(int32 Index, const FString& CharacterId)
{
	if (!bEntryPending || CharacterId != PendingCharId || !Flow) { return; }
	bEntryVisualComplete = Flow->MarkVisualCoverComplete(Generation, EntryRequestId);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: cobertura visual concluida id=%s authorized=%d"), *CharacterId, bEntryAuthReceived ? 1 : 0);
	TryFinalizeEntry();
}

void AAoaSelectCharPlayerController::TryFinalizeEntry()
{
	if (!bEntryPending || !Flow || State != EAoaSelectCharState::Departing) { return; }
	if (!bEntryAuthReceived || !bEntryVisualComplete) { return; }
	if (Generation != Flow->GetGeneration()) { return; }
	FAoaSelectCharEntryTicket Ticket;
	if (!Flow->TryConsumeAuthorizedEntry(Generation, EntryRequestId, Ticket))
	{
		// Already consumed or expired: never trigger a second travel with the same authorization.
		return;
	}
	if (Ticket.Slot != PendingSlot || Ticket.CharacterId != PendingCharId)
	{
		HandleEntryRejected(-4);
		return;
	}
	Flow->MarkWorldEntryPending(Ticket);
	State = EAoaSelectCharState::Traveling;
	bEntryPending = false;
	// Never open a level or destroy the socket from inside the GameClient OnEvent dispatch; the Tick below
	// performs the single travel on the next frame (also avoids re-entrancy in PollSocket / world teardown).
	bTravelPending = true;
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: autorizacao consumida; viajando para o mundo slot=%d nome=%s ticketReq=%d"), Ticket.Slot, *Ticket.Name, Ticket.RequestId);
}

void AAoaSelectCharPlayerController::HandleStageVisualFailed(int32 Index)
{
	if (!Stage) { return; }
	UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: falha visual isolada na vaga %d: %s (outras vagas seguem disponiveis)."), Index, *Stage->GetSeatError(Index));
}

void AAoaSelectCharPlayerController::HandleStagePhase(int32 Index, AActor* Preview, FName Phase)
{
	UE_LOG(LogTemp, Verbose, TEXT("AgeOfAether[SelectChar]: fase=%s vaga=%d ator=%s"), *Phase.ToString(), Index, Preview ? *Preview->GetName() : TEXT("none"));
}

void AAoaSelectCharPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W || !Flow || !AssetCache) { return; }
	const double Now = W->GetTimeSeconds();
	if (AssetCache) { AssetCache->EnsureRequested(); }
	if (bTravelPending && State == EAoaSelectCharState::Traveling)
	{
		bTravelPending = false;
		if (GameClient) { GameClient->Disconnect(); }
		UGameplayStatics::OpenLevel(this, FName(kWorldOpenMap), true);
		return;
	}
	if (bWaitingModularAssets)
	{
		if (PendingModularGeneration != Flow->GetGeneration())
		{
			// Stale async batch from a previous account/session: discard.
			bWaitingModularAssets = false;
			PendingModularPaths.Reset();
		}
		else if (AssetCache->ArePathsLoaded(PendingModularPaths))
		{
			bWaitingModularAssets = false;
			PendingModularPaths.Reset();
			BuildRoster();
			return;
		}
		else { return; }
	}

	if (State == EAoaSelectCharState::Boot)
	{
		if (Now - BootStartedAt >= 0.50 && AssetCache->IsReady() && Stage && Stage->Ready)
		{
			TryStartLogin();
		}
		return;
	}
	if (State == EAoaSelectCharState::WaitingServer)
	{
		if (Now >= ServerRetryAt) { TryStartLogin(); }
		return;
	}
	if (State == EAoaSelectCharState::Departing && bEntryPending)
	{
		if (PendingSelectSendAt >= 0.0 && Now >= PendingSelectSendAt)
		{
			PendingSelectSendAt = -1.0;
			SendSelectRequest();
		}
		if (FakeRejectAt >= 0.0 && Now >= FakeRejectAt)
		{
			FakeRejectAt = -1.0;
			HandleEntryRejected(FakeRejectResult);
			return;
		}
		if (!bSentSelectToServer && PendingSelectSendAt < 0.0 && FakeRejectAt < 0.0)
		{
			// Defensive recovery: a request must always be sent once.
			SendSelectRequest();
		}
		if (!bEntryAuthReceived && Now - EntryStartedAt > kEntryTimeoutSeconds)
		{
			HandleEntryRejected(-2);
			return;
		}
	}
	if (bAutoFlow)
	{
		const uint8 StByte = static_cast<uint8>(State);
		if (StByte != LastLoggedAutoState)
		{
			LastLoggedAutoState = StByte;
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO state=%d chars=%d previews=%d actors=%d modal=%s"), static_cast<int32>(State), RosterEntries.Num(), Previews.Num(), Stage ? Stage->GetActiveActorCount() : 0, Widget ? *Widget->GetModalSummary() : TEXT("none"));
		}
		if (!AutoCreateName.IsEmpty() && State == EAoaSelectCharState::Empty && !bAutoCreateOpened)
		{
			bAutoCreateOpened = true;
			AutoCreateOpenTime = Now;
			OpenCreateForSeat(0);
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO create_open name=%s class=%d"), *AutoCreateName, AutoCreateClass);
		}
		if (!AutoCreateName.IsEmpty() && bAutoCreateOpened && !bAutoCreateSubmitted && State == EAoaSelectCharState::Empty && Now - AutoCreateOpenTime >= 0.8)
		{
			bAutoCreateSubmitted = true;
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO create_submit name=%s class=%d"), *AutoCreateName, AutoCreateClass);
			SubmitCreate(AutoCreateName, AutoCreateClass);
		}
		if (bAutoConfirm && State == EAoaSelectCharState::Ready && Stage && !bAutoConfirmRequested)
		{
			bAutoConfirmRequested = true;
			AutoConfirmStageTime = Now + 1.0;
			Stage->SelectSeat(AutoSeat);
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO select_sent seat=%d"), AutoSeat);
		}
		if (bAutoConfirm && bAutoConfirmRequested && !bAutoConfirmSent && State == EAoaSelectCharState::Ready && Stage && Now >= AutoConfirmStageTime)
		{
			bAutoConfirmSent = true;
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO confirm_sent seat=%d transition=%d"), Stage->ActiveSeat, Stage->Transitioning() ? 1 : 0);
			Stage->Confirm();
		}
	}
	if (!AutoShotPath.IsEmpty() && State == EAoaSelectCharState::Ready && Stage)
	{
		if (AutoShotReadyAt < 0.0) { AutoShotReadyAt = Now; }
		if (AutoShotSeat >= 0 && !bAutoShotSelectDone && Now - AutoShotReadyAt >= 0.4)
		{
			bAutoShotSelectDone = true;
			Stage->SelectSeat(AutoShotSeat);
			AutoShotAt = Now + 1.9;
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTOSHOT select seat=%d"), AutoShotSeat);
		}
		if (!bAutoShotRequested && AutoShotAt < 0.0) { AutoShotAt = AutoShotReadyAt + 1.5; }
		if (!bAutoShotRequested && AutoShotAt > 0.0 && Now >= AutoShotAt)
		{
			bAutoShotRequested = true;
			FScreenshotRequest::RequestScreenshot(AutoShotPath, true, false);
			UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTOSHOT requested path=%s seat=%d"), *AutoShotPath, AutoShotSeat);
		}
	}
	if (Stage && Widget)
	{
		const bool bInspect = (State == EAoaSelectCharState::Ready) && !Stage->ShowingRoster && !Stage->Transitioning() && Stage->Roster.IsValidIndex(Stage->ActiveSeat) && !Stage->Roster[Stage->ActiveSeat].CharacterId.IsEmpty();
		const FString Name = bInspect ? Stage->Roster[Stage->ActiveSeat].DisplayName : FString();
		if (bInspect != bWidgetInspectActive || Name != bWidgetInspectName)
		{
			bWidgetInspectActive = bInspect;
			bWidgetInspectName = Name;
			Widget->SetInspectionActive(bInspect, Name);
		}
	}
}

// ---------------------------------------------------------------- dev/test API
void AAoaSelectCharPlayerController::DevSelectSlot(int32 SeatIndex) { if (Stage) { Stage->SelectSeat(SeatIndex); } }
void AAoaSelectCharPlayerController::DevConfirm() { if (Stage) { Stage->Confirm(); } }
void AAoaSelectCharPlayerController::DevBackToRoster() { if (Stage) { Stage->ReturnToRoster(); } }
void AAoaSelectCharPlayerController::DevRetry() { RetryFlow(); }
void AAoaSelectCharPlayerController::DevBackToLogin() { BackToLogin(); }
void AAoaSelectCharPlayerController::DevSimulateDisconnect()
{
	if (GameClient) { GameClient->Disconnect(); }
	// Mirror the real socket-drop notification path (PollSocket emits Disconnected) for controlled tests.
	HandleClientEvent(EAoaGameClientEvent::Disconnected, 0);
}
void AAoaSelectCharPlayerController::DevForceSocketDisconnect()
{
	// SC-01: closes the real TCP socket underneath the subsystem; the controller must receive Disconnected from the normal PollSocket path.
	if (GameClient) { GameClient->DevDropSocketKeepObject(); }
}
void AAoaSelectCharPlayerController::DevCloseModalAndRetryEntry()
{
	if (State != EAoaSelectCharState::Ready && State != EAoaSelectCharState::Empty) { return; }
	if (Widget) { Widget->CloseModal(); }
	EnableStage();
	if (Stage) { Stage->ShowNotice(TEXT("Pronto para tentar novamente."), 2.5f); }
}
void AAoaSelectCharPlayerController::DevSetFault(const FString& Fault) { if (Flow) { Flow->SetDevFault(Fault); } }
bool AAoaSelectCharPlayerController::DevSetServerClassTier(const FString& CharName, int32 Tier)
{
	UWorld* W = GetWorld();
	UAoaGameServerSubsystem* GS = W ? W->GetSubsystem<UAoaGameServerSubsystem>() : nullptr;
	UAoaDataServerSubsystem* DS = W ? W->GetSubsystem<UAoaDataServerSubsystem>() : nullptr;
	if (DS) { DS->DevSetConfirmedClassTier(CharName, Tier); }
	return GS ? GS->DevSetCharacterClassTier(CharName, Tier) : false;
}
void AAoaSelectCharPlayerController::DevOpenCreate(int32 SeatIndex) { HandleStageCreate(SeatIndex); }
void AAoaSelectCharPlayerController::DevSubmitCreate(const FString& Name, int32 LobbyClass) { SubmitCreate(Name, LobbyClass); }
void AAoaSelectCharPlayerController::DevCancelCreate() { CancelCreate(); }
void AAoaSelectCharPlayerController::DevOpenDelete() { OpenDeleteConfirm(); }
void AAoaSelectCharPlayerController::DevConfirmDelete() { SubmitDelete(); }
void AAoaSelectCharPlayerController::DevCancelDelete() { CancelDelete(); }
FString AAoaSelectCharPlayerController::DevGetModalSummary() const { return Widget ? Widget->GetModalSummary() : TEXT("sem widget"); }
FString AAoaSelectCharPlayerController::DevRotate(float Degrees) { if (Stage) { Stage->SetInspection(true); Stage->RotatePreview(Degrees); } return TEXT("rotated"); }
void AAoaSelectCharPlayerController::DevPresentSlot(int32 SlotIndex) { if (Stage) { Stage->PresentEquipmentSlot(SlotIndex); } }
void AAoaSelectCharPlayerController::DevSalute() { if (Stage) { Stage->Salute(); } }
void AAoaSelectCharPlayerController::DevSpin360() { if (Stage) { Stage->StartFullSpin(); } }
void AAoaSelectCharPlayerController::DevSetHoverRotation(bool bEnabled) { if (Stage) { Stage->SetHoverRotation(bEnabled); } }
FString AAoaSelectCharPlayerController::DevGetPresentationSummary() const { return Stage ? Stage->GetPresentationSummary() : TEXT("no-stage"); }
FString AAoaSelectCharPlayerController::DevGetMatteSummary() const
{
	FString Out = Stage ? FString::Printf(TEXT("stage: %s"), *Stage->GetMatteSummary()) : FString(TEXT("stage: no-stage"));
	if (Stage)
	{
		for (int32 I = 0; I < 5; ++I)
		{
			if (AAstrariumPreviewActor* P = Cast<AAstrariumPreviewActor>(Stage->GetSeatActor(I)))
			{
				Out += FString::Printf(TEXT(" | seat%d[%s]: %s"), I, *P->GetName(), *P->GetMatteSummary());
			}
		}
	}
	return Out;
}
bool AAoaSelectCharPlayerController::DevIsSeatActorVisible(int32 SeatIndex) const
{
	if (!Stage) { return false; }
	AActor* A = Stage->GetSeatActor(SeatIndex);
	return IsValid(A) && !A->IsHidden() && A->GetActorEnableCollision() == false;
}

FString AAoaSelectCharPlayerController::DevGetSeatSummary(int32 SeatIndex) const
{
	if (AAoaSelectCharHeroActor* A = GetHeroActor(SeatIndex)) { return A->GetVisualSummary(); }
	if (Stage && Stage->Roster.IsValidIndex(SeatIndex) && !Stage->GetSeatError(SeatIndex).IsEmpty()) { return FString::Printf(TEXT("seat=%d error=%s"), SeatIndex, *Stage->GetSeatError(SeatIndex)); }
	return FString::Printf(TEXT("seat=%d sem ator"), SeatIndex);
}
FString AAoaSelectCharPlayerController::DevGetRosterSummary() const
{
	FString Out = FString::Printf(TEXT("state=%d chars=%d previews=%d page=%d/%d entryPending=%d auth=%d visual=%d req=%d sent=%d loading=%s | widget: %s | stage: %s"),
		static_cast<int32>(State), RosterEntries.Num(), Previews.Num(), CurrentPage + 1, PageCount, bEntryPending ? 1 : 0, bEntryAuthReceived ? 1 : 0, bEntryVisualComplete ? 1 : 0,
		EntryRequestId, bSentSelectToServer ? 1 : 0, *LoadingMessage, *DevGetModalSummary(), Stage ? *Stage->GetRosterSummary() : TEXT("no-stage"));
	for (int32 I = 0; I < RosterEntries.Num(); ++I)
	{
		Out += FString::Printf(TEXT(" [char slot=%d name=%s class=%d level=%d map=%d items=%d]"), RosterEntries[I].Slot, *RosterEntries[I].Name, RosterEntries[I].Class, RosterEntries[I].Level, RosterEntries[I].Map,
			[this, I]() { FAoaSelectCharPreviewData P; int32 N = Previews.Num(); for (int32 K = 0; K < N; ++K) { if (Previews[K].Slot == RosterEntries[I].Slot) return Previews[K].Items.Num(); } return 0; }());
	}
	return Out;
}
FString AAoaSelectCharPlayerController::DevGetState() const
{
	return DevGetRosterSummary() + (Flow ? FString::Printf(TEXT(" || flow: %s"), *Flow->GetSummary()) : FString());
}

FString AAoaSelectCharPlayerController::LobbyClassName(int32 LobbyClass)
{
	switch (LobbyClass)
	{
	case 0: return TEXT("Dark Knight");
	case 1: return TEXT("Dark Wizard");
	case 2: return TEXT("Fairy Elf");
	case 3: return TEXT("Magic Gladiator");
	case 4: return TEXT("Dark Lord");
	case 6: return TEXT("Rage Fighter");
	default: return TEXT("Summoner");
	}
}

int32 AAoaSelectCharPlayerController::LobbyToServerClass(int32 LobbyClass)
{
	// Lobby: 0 DK, 1 DW, 2 FE, 3 MG, 4 DL, 5 SU, 6 RF -> Server: 0 DW, 1 DK, 2 FE, 3 MG, 4 DL, 5 SU, 6 RF
	switch (LobbyClass)
	{
	case 0: return 1;
	case 1: return 0;
	default: return LobbyClass;
	}
}
