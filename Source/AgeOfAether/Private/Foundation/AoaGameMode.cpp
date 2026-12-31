#include "Foundation/AoaGameMode.h"

#include "Character/AoaCharacter.h"
#include "Foundation/AoaHud.h"
#include "Social/AoaSocialComponent.h"
#include "Events/AoaEventSubsystem.h"
#include "Progression/AoaProgressionComponent.h"
#include "Progression/AoaBalanceLibrary.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "NavMesh/NavMeshBoundsVolume.h"
#include "NavigationSystem.h"
#include "TimerManager.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Events/AoaEventSubsystem.h"
#include "Events/AoaEventInstanceLibrary.h"
#include "Kismet/GameplayStatics.h"
#include "World/AoaMonsterSpawner.h"
#include "Loot/AoaLootManager.h"
#include "World/AoaMonsterDefinition.h"
#include "UI/AoaClientLobbyWidget.h"
#include "Persistence/AoaSaveSubsystem.h"
#include "Network/AoaGameClientSubsystem.h"
#include "Network/AoaGameServerSubsystem.h"
#include "Network/AoaDataServerSubsystem.h"
#include "SelectChar/AoaSelectCharFlowSubsystem.h"
#include "SelectChar/AoaSelectCharRules.h"
#include "World/AoaOriginalMapLibrary.h"
#include "World/AoaOriginalQuestSubsystem.h"
#include "Engine/GameInstance.h"
#include "Blueprint/UserWidget.h"

AAoaGameMode::AAoaGameMode()
{
	DefaultPawnClass = AAoaCharacter::StaticClass();
	HUDClass = AAoaHud::StaticClass();
	PrimaryActorTick.bCanEverTick = true;
}

void AAoaGameMode::BeginPlay()
{
	Super::BeginPlay();
	if (UWorld* World = GetWorld())
	{
		if (World->GetMapName().Contains(TEXT("WorldOpen")) || World->GetMapName().Contains(TEXT("L_AoA_Event_")))
		{
			if (!AAoaLootManager::EnsureForWorld(World))
			{
				UE_LOG(LogTemp, Error, TEXT("AoaLoot: falha ao preparar gerenciador no mapa %s"), *World->GetMapName());
			}
		}
	}
	// P-UE-35: no executavel empacotado, -AoaPerfPoint=nome,x,y,z leva o pawn a um ponto de medicao.
	PerfPointSpec.Empty();
	FParse::Value(FCommandLine::Get(), TEXT("AoaPerfPoint="), PerfPointSpec);
	AutoLoginSpec.Empty();
	FParse::Value(FCommandLine::Get(), TEXT("AoaAutoLogin="), AutoLoginSpec);
	UE_LOG(LogTemp, Log, TEXT("AoaPerfPoint beginplay spec='%s'"), *PerfPointSpec);
	// No mapa de integracao (R03-X) o jogador recebe o kit de demonstracao (fixture de sessao do laboratorio).
	if (GetWorld() && GetWorld()->GetMapName().Contains(TEXT("IntegrationLab")))
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AAoaGameMode::TryGrantDemoKit);
	}
	// No mapa-mundo U09 o jogador recebe o kit inicial (400 ouro + 1 frasco) e o ponto de respawn seguro.
	if (GetWorld() && (GetWorld()->GetMapName().Contains(TEXT("WorldU09")) || GetWorld()->GetMapName().Contains(TEXT("Lorencia")) || GetWorld()->GetMapName().Contains(TEXT("World"))))
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AAoaGameMode::TryGrantWorldStarter);
		GetWorldTimerManager().SetTimerForNextTick(this, &AAoaGameMode::KickNavigationBounds);
	}
	// P-UE-46 (CP-049): mapa-template de evento aberto por portal/OpenLevel (?Instance=<id>).
	if (GetWorld() && GetWorld()->GetMapName().Contains(TEXT("L_AoA_Event_")))
	{
		GetWorldTimerManager().SetTimerForNextTick(this, &AAoaGameMode::TryPrepareEventMap);
	}
	// Cliente original: lobby/login/selecao de personagem no Mundo Aberto (pode ser pulado com -AoaSkipLobby).
	bLobbyEnabled = false;
	if (GetWorld() && GetWorld()->GetNetMode() != NM_DedicatedServer && GetWorld()->GetMapName().Contains(TEXT("WorldOpen")) && !FParse::Param(FCommandLine::Get(), TEXT("AoaSkipLobby")))
	{
		bLobbyEnabled = true;
		UGameInstance* GI = GetWorld()->GetGameInstance();
		UAoaSelectCharFlowSubsystem* Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr;
		if (Flow && Flow->HasWorldEntryPending())
		{
			// Astrario CP-122: entry already authorized and covered by the portal; bootstrap the server session
			// and enter the world with the exact selected character instead of showing the lobby again.
			StartPendingWorldEntry();
		}
		else
		{
			FTimerHandle LobbyInitTimer;
			GetWorldTimerManager().SetTimer(LobbyInitTimer, this, &AAoaGameMode::ShowLobby, 0.30f, false);
		}
	}
}

void AAoaGameMode::StartPendingWorldEntry()
{
	UWorld* W = GetWorld();
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	UAoaSelectCharFlowSubsystem* Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr;
	if (!W || !Flow || !Flow->HasAccountSession()) { EntryFailure = TEXT("sessao ausente"); EntryPhase = 6; EntryBootstrapSummary = EntryFailure; return; }
	FAoaSelectCharEntryTicket Ticket;
	if (!Flow->ConsumeWorldEntryPending(Ticket))
	{
		EntryPhase = 0;
		return;
	}
	EntryTicket = Ticket;
	bEntryBootstrap = true;
	EntryPhase = 1; // waiting server
	EntryPhaseStart = W->GetTimeSeconds();
	EntryNextRetry = EntryPhaseStart + 0.35;
	EntryAttempts = 0;
	EntryFailure.Empty();
	EntryBootstrapSummary = FString::Printf(TEXT("phase=wait_server slot=%d name=%s charId=%s gen=%d req=%d"), EntryTicket.Slot, *EntryTicket.Name, *EntryTicket.CharacterId, EntryTicket.Generation, EntryTicket.RequestId);
	if (UAoaGameClientSubsystem* Client = W->GetSubsystem<UAoaGameClientSubsystem>())
	{
		Client->OnEvent.RemoveAll(this);
		Client->OnEvent.AddUObject(this, &AAoaGameMode::HandleEntryClientEvent);
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: bootstrap de entrada no mundo iniciado slot=%d nome=%s gen=%d req=%d"), EntryTicket.Slot, *EntryTicket.Name, EntryTicket.Generation, EntryTicket.RequestId);
}

void AAoaGameMode::FailEntryBootstrap(const FString& Message)
{
	if (!bEntryBootstrap && EntryPhase == 0) { return; }
	bEntryBootstrap = false;
	EntryPhase = 6;
	EntryFailure = Message;
	EntryBootstrapSummary = FString::Printf(TEXT("phase=failed slot=%d name=%s reason=%s"), EntryTicket.Slot, *EntryTicket.Name, *Message);
	UE_LOG(LogTemp, Warning, TEXT("AOA_SELECTCHAR_AUTO failed slot=%d name=%s reason=%s"), EntryTicket.Slot, *EntryTicket.Name, *Message);
	UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: falha no bootstrap de entrada: %s"), *Message);
	if (UAoaGameClientSubsystem* Client = GetWorld() ? GetWorld()->GetSubsystem<UAoaGameClientSubsystem>() : nullptr) { Client->OnEvent.RemoveAll(this); }
	ShowLobby();
	if (LobbyWidget)
	{
		LobbyWidget->SetStage(EAoaLobbyStage::Login);
		LobbyWidget->SetExternalFeedback(Message, true);
	}
}

void AAoaGameMode::HandleEntryClientEvent(EAoaGameClientEvent Event, int32 Result)
{
	if (!bEntryBootstrap) { return; }
	UWorld* W = GetWorld();
	const double Now = W ? W->GetTimeSeconds() : 0.0;
	UAoaGameClientSubsystem* Client = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!Client) { FailEntryBootstrap(TEXT("GameClient indisponivel")); return; }
	if (Event == EAoaGameClientEvent::Login && EntryPhase == 2)
	{
		if (Result != 0) { FailEntryBootstrap(FString::Printf(TEXT("O GameServer recusou o login ao retomar a entrada (codigo %d)."), Result)); return; }
		if (!Client->RequestCharList()) { FailEntryBootstrap(TEXT("Falha ao pedir a lista de personagens ao retomar a entrada.")); return; }
		EntryPhase = 3; EntryPhaseStart = Now;
		EntryBootstrapSummary = FString::Printf(TEXT("phase=char_list slot=%d name=%s"), EntryTicket.Slot, *EntryTicket.Name);
		return;
	}
	if (Event == EAoaGameClientEvent::CharList && EntryPhase == 3)
	{
		if (Result != 0) { FailEntryBootstrap(FString::Printf(TEXT("O GameServer recusou a lista de personagens (codigo %d)."), Result)); return; }
		// GetCharacters() returns the array by value; keep the local copy alive while the pointer is used.
		const TArray<FAoaClientCharacterInfo> Chars = Client->GetCharacters();
		const FAoaClientCharacterInfo* Found = nullptr;
		for (const FAoaClientCharacterInfo& C : Chars) { if (C.Slot == EntryTicket.Slot) { Found = &C; break; } }
		if (!Found) { FailEntryBootstrap(TEXT("O personagem selecionado nao existe mais no servidor.")); return; }
		// The stable selection key is the native 0-based slot (CharacterId "slot:<n>"). A display-name change
		// (e.g. legacy DataServer names truncated to 10/11 bytes) does not replace the selected CharacterId and
		// never substitutes the next occupant; only the absence of the slot cancels the entry.
		if (!Found->Name.Equals(EntryTicket.Name, ESearchCase::IgnoreCase))
		{
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: nome do personagem na vaga %d difere da copia capturada (%s -> %s); mantendo o ID slot:%d."), EntryTicket.Slot, *EntryTicket.Name, *Found->Name, EntryTicket.Slot);
		}
		if (!Client->RequestSelectChar(EntryTicket.Slot)) { FailEntryBootstrap(TEXT("Falha ao pedir a entrada do personagem selecionado.")); return; }
		EntryPhase = 4; EntryPhaseStart = Now;
		EntryBootstrapSummary = FString::Printf(TEXT("phase=select slot=%d name=%s"), EntryTicket.Slot, *EntryTicket.Name);
		return;
	}
	if (Event == EAoaGameClientEvent::SelectChar && EntryPhase == 4)
	{
		if (Result != 0) { FailEntryBootstrap(FString::Printf(TEXT("O GameServer recusou a entrada do personagem selecionado (codigo %d)."), Result)); return; }
		const FAoaClientEnterInfo Info = Client->GetEnterInfo();
		if (Info.Result != 0 || Info.Slot != EntryTicket.Slot) { FailEntryBootstrap(TEXT("Resposta de entrada nao corresponde ao personagem selecionado.")); return; }
		APlayerController* PC = W->GetFirstPlayerController();
		AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
		if (!Char || !AoaSelectCharRules::ApplyEnterInfoToPlayer(Char, Info)) { FailEntryBootstrap(TEXT("Personagem do jogador indisponivel no mapa do mundo.")); return; }
		Char->SetRespawnPoint(Char->GetActorLocation());
		bEntryBootstrap = false;
		EntryPhase = 5;
		EntryBootstrapSummary = FString::Printf(TEXT("phase=entered slot=%d name=%s map=%d level=%d class=%d"), Info.Slot, *Info.Name, Info.Map, Info.Level, Info.Class);
		CloseLobbyAndEnterWorld(FString::Printf(TEXT("char_%d"), Info.Slot + 1));
		UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO entered id=%s slot=%d name=%s map=%d level=%d class=%d"), *EntryTicket.CharacterId, EntryTicket.Slot, *Info.Name, Info.Map, Info.Level, Info.Class);
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: entrada no mundo concluida id=%s slot=%d | %s"), *EntryTicket.CharacterId, EntryTicket.Slot, *EntryBootstrapSummary);
		return;
	}
	if (Event == EAoaGameClientEvent::Disconnected && EntryPhase >= 2 && EntryPhase <= 4)
	{
		FailEntryBootstrap(TEXT("Conexao com o GameServer encerrada durante a entrada no mundo."));
	}
}

void AAoaGameMode::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UWorld* W = GetWorld();
	if (!W) { return; }
	if (!bEntryBootstrap)
	{
		// SC-01: em jogo, informa ao GameServer a tile MU atual quando o pawn se move (F3 13 / ack F3 13).
		const double NowT = W->GetTimeSeconds();
		if (NowT >= NextMoveSyncTime)
		{
			NextMoveSyncTime = NowT + 0.4;
			APlayerController* PC = W->GetFirstPlayerController();
			AAoaCharacter* Pawn = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
			UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>();
			if (Pawn && GC && GC->GetSessionState() >= 3)
			{
				const FVector Loc = Pawn->GetActorLocation();
				const int32 Map = UAoaOriginalMapLibrary::FindMapAtWorld(Loc);
				int32 MX = -1, MY = -1;
				if (Map >= 0 && UAoaOriginalMapLibrary::WorldToMuTile(Map, Loc, MX, MY) && (MX != LastMoveSyncX || MY != LastMoveSyncY))
				{
					if (GC->RequestMove(MX, MY)) { LastMoveSyncX = MX; LastMoveSyncY = MY; }
				}
			}
		}
		return;
	}
	const double Now = W->GetTimeSeconds();
	UGameInstance* GI = W->GetGameInstance();
	UAoaSelectCharFlowSubsystem* Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr;
	UAoaGameClientSubsystem* Client = W->GetSubsystem<UAoaGameClientSubsystem>();
	if (!Flow || !Client || !Flow->HasAccountSession()) { FailEntryBootstrap(TEXT("Sessao do Astrario indisponivel ao entrar no mundo.")); return; }
	if (EntryPhase == 1 && Now >= EntryNextRetry)
	{
		if (Client->RequestLogin(Flow->GetAccount(), Flow->GetPassword()))
		{
			EntryPhase = 2; EntryPhaseStart = Now;
			EntryBootstrapSummary = FString::Printf(TEXT("phase=login slot=%d name=%s"), EntryTicket.Slot, *EntryTicket.Name);
		}
		else
		{
			++EntryAttempts;
			EntryNextRetry = Now + 0.4;
			if (EntryAttempts >= 25) { FailEntryBootstrap(FString::Printf(TEXT("GameServer indisponivel ao entrar no mundo: %s"), *Client->GetLastError())); }
		}
		return;
	}
	if (EntryPhase >= 2 && EntryPhase <= 4 && Now - EntryPhaseStart > 12.0)
	{
		FailEntryBootstrap(TEXT("Tempo esgotado aguardando o GameServer durante a entrada no mundo."));
	}
}

FString AAoaGameMode::GetSelectCharBootstrapSummary() const
{
	return FString::Printf(TEXT("bootstrap=%d phase=%d slot=%d name=%s | %s"), bEntryBootstrap ? 1 : 0, EntryPhase, EntryTicket.Slot, *EntryTicket.Name, *EntryBootstrapSummary);
}

FString AAoaGameMode::DevSetServerEquipment(const FString& CharName, int32 Row, int32 ItemId, int32 Level)
{
	UWorld* W = GetWorld();
	UAoaGameServerSubsystem* GS = W ? W->GetSubsystem<UAoaGameServerSubsystem>() : nullptr;
	if (!GS) { return TEXT("setequip=0 reason=gameserver_ausente"); }
	return GS->SetEquipmentItemDev(CharName, Row, ItemId, Level);
}

bool AAoaGameMode::DevSetServerClassTier(const FString& CharName, int32 Tier)
{
	UWorld* W = GetWorld();
	UAoaGameServerSubsystem* GS = W ? W->GetSubsystem<UAoaGameServerSubsystem>() : nullptr;
	if (!GS) { return false; }
	if (UAoaDataServerSubsystem* DS = W->GetSubsystem<UAoaDataServerSubsystem>())
	{
		// Persist the confirmed tier into DataServer Quest[7] so it survives reconnects and is the single source.
		DS->DevSetConfirmedClassTier(CharName, Tier);
	}
	return GS->DevSetCharacterClassTier(CharName, Tier);
}

void AAoaGameMode::DevReturnToLobby()
{
	LogoutToLobby();
}

FString AAoaGameMode::DevQuestCommand(const FString& Command)
{
	UWorld* W = GetWorld();
	UAoaOriginalQuestSubsystem* QS = W ? W->GetSubsystem<UAoaOriginalQuestSubsystem>() : nullptr;
	if (!QS) { return TEXT("quest=0 reason=subsistema_ausente"); }
	AAoaCharacter* P = Cast<AAoaCharacter>(UGameplayStatics::GetPlayerPawn(W, 0));
	if (!P)
	{
		for (TActorIterator<AAoaCharacter> It(W); It; ++It) { P = *It; break; }
	}
	TArray<FString> T; Command.ParseIntoArray(T, TEXT(" "), true);
	const FString Cmd = T.Num() > 0 ? T[0].ToLower() : FString();
	if (Cmd == TEXT("status")) { return QS->GetStatus(); }
	if (Cmd == TEXT("tier")) { return FString::Printf(TEXT("classTier=%d"), QS->GetClassChangeTier()); }
	if (Cmd == TEXT("prepare") && T.Num() > 1) { return QS->PrepareQuestKit(FCString::Atoi(*T[1]), P); }
	if (Cmd == TEXT("accept") && T.Num() > 1) { return QS->AcceptQuest(FCString::Atoi(*T[1]), P); }
	if (Cmd == TEXT("turnin") && T.Num() > 1) { return QS->TurnInQuest(FCString::Atoi(*T[1]), P); }
	if (Cmd == TEXT("progress") && T.Num() > 1) { return QS->GetProgressText(FCString::Atoi(*T[1]), P); }
	return QS->GetStatus();
}

bool AAoaGameMode::IsLobbyOpen() const
{
	return LobbyWidget && LobbyWidget->IsInViewport();
}

void AAoaGameMode::ShowLobby()
{
	if (bEntryBootstrap) { return; }
	UWorld* World = GetWorld();
	if (!World) { return; }
	APlayerController* PC = World->GetFirstPlayerController();
	if (!PC) { return; }
	AAoaCharacter* Char = Cast<AAoaCharacter>(PC->GetPawn());
	if (!Char) { return; }
	if (!LobbyWidget)
	{
		LobbyWidget = CreateWidget<UAoaClientLobbyWidget>(PC, UAoaClientLobbyWidget::StaticClass());
	}
	if (!LobbyWidget) { return; }
	if (Char->GetCharacterMovement()) { Char->GetCharacterMovement()->StopMovementImmediately(); }
	LobbyWidget->SetContext(Char, this);
	if (!ActiveCharacterSlot.IsEmpty())
	{
		LobbyWidget->SetStage(EAoaLobbyStage::CharacterSelect);
	}
	if (!LobbyWidget->IsInViewport())
	{
		LobbyWidget->AddToViewport(300);
	}
	PC->bShowMouseCursor = true;
	FInputModeUIOnly Mode;
	Mode.SetWidgetToFocus(LobbyWidget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	PC->SetInputMode(Mode);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Lobby]: tela de lobby/login/selecao aberta (mapa=%s)"), *World->GetMapName());
	if (!AutoLoginSpec.IsEmpty() && LobbyWidget)
	{
		FTimerHandle AutoLoginTimer;
		GetWorldTimerManager().SetTimer(AutoLoginTimer, this, &AAoaGameMode::ApplyAutoLogin, 1.5f, false);
	}
}

void AAoaGameMode::ApplyAutoLogin()
{
	if (AutoLoginSpec.IsEmpty() || !LobbyWidget) { return; }
	FString Acc = AutoLoginSpec, Pwd;
	if (AutoLoginSpec.Split(TEXT(":"), &Acc, &Pwd))
	{
		const bool bOk = LobbyWidget->DevLogin(Acc, Pwd);
		UE_LOG(LogTemp, Log, TEXT("AOA_SELECTCHAR_AUTO auto_login account=%s ok=%d"), *Acc, bOk ? 1 : 0);
	}
}

void AAoaGameMode::CloseLobbyAndEnterWorld(const FString& Slot)
{
	ActiveCharacterSlot = Slot;
	bLobbyShownOnce = true;
	if (LobbyWidget && LobbyWidget->IsInViewport())
	{
		LobbyWidget->RemoveFromParent();
	}
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
	if (PC && Char)
	{
		PC->SetShowMouseCursor(true);
		Char->ApplyGameplayInputMode();
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Lobby]: entrou no mundo slot=%s"), *Slot);
}

void AAoaGameMode::LogoutToLobby()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
	if (Char)
	{
		if (!ActiveCharacterSlot.IsEmpty())
		{
			if (UAoaSaveSubsystem* Save = World->GetSubsystem<UAoaSaveSubsystem>())
			{
				const FAoaSaveResult R = Save->SaveCharacter(Char, ActiveCharacterSlot);
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Lobby]: save ao voltar para o lobby slot=%s %s - %s"), *ActiveCharacterSlot, R.bSuccess ? TEXT("OK") : TEXT("FALHA"), *R.Detail);
			}
		}
		Char->CloseAllOverlays();
	}
	// Astrario CP-122: when returning from a server-authenticated session, go back to the Astrarium with a
	// fresh list/visual projection (no stale cache) instead of the legacy character select.
	UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	UAoaSelectCharFlowSubsystem* Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr;
	if (Flow && Flow->HasAccountSession())
	{
		Flow->SetFlowPhase(EAoaSelectCharFlowPhase::LoadingList);
		UGameplayStatics::OpenLevel(this, FName(TEXT("/Game/AgeOfAether/World/L_SelectChar_Astrarium")), true);
		return;
	}
	ShowLobby();
}

void AAoaGameMode::DevSkipLobby()
{
	bLobbyEnabled = false;
	if (LobbyWidget && LobbyWidget->IsInViewport())
	{
		LobbyWidget->RemoveFromParent();
	}
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (PC)
	{
		PC->SetShowMouseCursor(true);
		if (AAoaCharacter* Char = Cast<AAoaCharacter>(PC->GetPawn())) { Char->ApplyGameplayInputMode(); Char->AutoOpenClientMinimap(); }
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Lobby]: lobby pulado (DevSkipLobby)"));
}

void AAoaGameMode::TryPrepareEventMap()
{
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
	if (!World || !Char) { return; }
	if (UAoaProgressionComponent* Prog = Char->GetProgression())
	{
		Prog->bUseAoA400 = true;
		Prog->MaxLevel = UAoaBalanceLibrary::AoAMaxLevel;
	}
	if (UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>())
	{
		Ev->RegisterWorldEventInstances();
	}
	Char->GrantWorldStarterKit();
	Char->SetRespawnPoint(Char->GetActorLocation());
	FString SelectedRaw = UGameplayStatics::ParseOption(OptionsString, TEXT("Instance"));
	if (SelectedRaw.IsEmpty())
	{
		// Abertura direta/PIE sem ?Instance=: usa a primeira instancia da familia do mapa-template.
		FString Map = World->GetMapName();
		int32 Idx = Map.Find(TEXT("L_AoA_Event_"));
		const FString Suffix = Idx >= 0 ? Map.Mid(Idx + 12) : FString();
		for (const FAoaEventInstanceDef& D : UAoaEventInstanceLibrary::GetInstances())
		{
			if (!Suffix.IsEmpty() && Suffix.StartsWith(D.TemplateId.ToString()))
			{
				SelectedRaw = D.InstanceId.ToString();
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[EventPortal]: sem ?Instance=; usando instancia padrao da familia %s -> %s"), *D.TemplateId.ToString(), *SelectedRaw);
				break;
			}
		}
	}
	const FName SelectedId(*SelectedRaw);
	const FAoaEventInstanceDef* Inst = SelectedRaw.IsEmpty() ? nullptr : UAoaEventInstanceLibrary::FindInstance(SelectedId);
	if (UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>()) { Ev->DisableLegacyDefaultEvents(); }
	FString Msg;
	if (Inst)
	{
		Msg = FString::Printf(TEXT("Instancia %s (Nv.%d-%d) - %s"), *Inst->DisplayName, Inst->MinLevel, Inst->MaxLevel, *Inst->RewardNote);
		// P-UE-46 (CP-050): auto-inscricao na instancia selecionada (objetivo = abates) + encontros.
		if (UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>())
		{
			const FAoaEventActionResult Res = Ev->StartInstanceNow(Char, SelectedId, 1800.f);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[EventPortal]: auto-inscricao instancia=%s ok=%d detalhe=%s"), *SelectedRaw, Res.bSuccess ? 1 : 0, *Res.Detail);
		}
		SpawnEventEncounter(Char, *Inst);
	}
	else
	{
		Msg = TEXT("Mapa-template de evento aberto (sem instancia selecionada)");
	}
	Char->Notify(Msg, 5.0f);
	if (Char->GetSocial()) { Char->GetSocial()->SystemMessage(Msg); }
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[EventPortal]: mapa=%s instancia=%s (%s)"), *World->GetMapName(), SelectedRaw.IsEmpty() ? TEXT("(nenhuma)") : *SelectedRaw, Inst ? *Inst->TemplateId.ToString() : TEXT("template"));
}

void AAoaGameMode::SpawnEventEncounter(AAoaCharacter* Char, const FAoaEventInstanceDef& Inst)
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	const FAoaEventEncounterPlan Plan = UAoaEventInstanceLibrary::BuildEncounterPlan(Inst.InstanceId);
	if (Plan.Spawners.Num() == 0) { return; }
	const int32 MidLevel = FMath::Clamp((Inst.MinLevel + Inst.MaxLevel) / 2, 1, UAoaBalanceLibrary::AoAMaxLevel);
	auto LoadMonsterDef = [](const FString& AssetName) -> UAoaMonsterDefinition*
	{
		const FString Path = FString::Printf(TEXT("/Game/AgeOfAether/World/Monsters/%s.%s"), *AssetName, *AssetName);
		return LoadObject<UAoaMonsterDefinition>(nullptr, *Path);
	};
	UAoaMonsterDefinition* NormalDef = LoadMonsterDef(Plan.NormalMonsterAsset);
	UAoaMonsterDefinition* BossDef = LoadMonsterDef(Plan.BossMonsterAsset);
	const uint32 IdHash = GetTypeHash(Inst.InstanceId.ToString());
	int32 Spawned = 0;
	int32 MaxBossBonus = 0;
	for (int32 i = 0; i < Plan.Spawners.Num(); ++i)
	{
		const FAoaEventEncounterSpawnSpec& S = Plan.Spawners[i];
		UAoaMonsterDefinition* Def = S.bBoss ? BossDef : NormalDef;
		if (!Def) { continue; }
		const FVector Loc(S.Offset.X, S.Offset.Y, 140.f);
		const FTransform Xf(FRotator::ZeroRotator, Loc);
		AAoaMonsterSpawner* Sp = World->SpawnActorDeferred<AAoaMonsterSpawner>(AAoaMonsterSpawner::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!Sp) { continue; }
		Sp->MonsterDefinition = Def;
		Sp->MaxAlive = FMath::Max(1, S.MaxAlive);
		Sp->SpawnRadiusCm = 520.f;
		Sp->RespawnIntervalSeconds = FMath::Max(1.f, S.RespawnSeconds);
		Sp->PatrolRadiusCm = 700.f;
		Sp->LevelOverride = FMath::Clamp(MidLevel + S.LevelBonus, 1, UAoaBalanceLibrary::AoAMaxLevel);
		Sp->bBossSpawn = S.bBoss;
		Sp->AggroOverride = 1;
		Sp->SpawnSeed = static_cast<int32>((IdHash + i * 977u) & 0x7FFFFFFFu);
		Sp->FinishSpawning(Xf);
		if (S.bBoss) { MaxBossBonus = FMath::Max(MaxBossBonus, S.LevelBonus); }
#if WITH_EDITOR
		Sp->SetActorLabel(FString::Printf(TEXT("EVT_Encounter_%s_%s_%d"), *Inst.InstanceId.ToString(), S.bBoss ? TEXT("Boss") : TEXT("Normal"), i));
#endif
		++Spawned;
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[EventPortal]: encontro instancia=%s padrao=%s spawners=%d/%d chefe=%s nivelNormal=%d nivelChefe=%d objetivoAbates=%d"),
		*Inst.InstanceId.ToString(), *Plan.Signature, Spawned, Plan.Spawners.Num(), *Plan.BossTitle, MidLevel,
		FMath::Clamp(MidLevel + MaxBossBonus, 1, UAoaBalanceLibrary::AoAMaxLevel), 5 + UAoaBalanceLibrary::BandForLevel(MidLevel));
}

void AAoaGameMode::KickNavigationBounds()
{
	// No mapa-mundo (gerado por script) o volume de navegacao precisa de um update explicito ao iniciar o PIE
	// para o RecastNavMesh dinamico construir os tiles; sem isso os monstros usam apenas o fallback direto.
	UWorld* World = GetWorld();
	if (!World) { return; }
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys) { return; }
	int32 Count = 0;
	for (TActorIterator<ANavMeshBoundsVolume> It(World); It; ++It)
	{
		if (ANavMeshBoundsVolume* V = *It)
		{
			NavSys->OnNavigationBoundsUpdated(V);
			++Count;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09]: navegacao dinamica atualizada (%d NavMeshBoundsVolume)"), Count);
}

void AAoaGameMode::TryGrantWorldStarter()
{
	if (bWorldKitAttempted) { return; }
	bWorldKitAttempted = true;
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
	if (Char)
	{
		// P-UE-45: no Mundo Aberto a progressao usa a curva AoA 1-400 (XP_next(L)=100*L^2*(1+L/100)).
		if (UWorld* W = GetWorld())
		{
			if (W->GetMapName().Contains(TEXT("WorldOpen")))
			{
				if (UAoaProgressionComponent* Prog = Char->GetProgression())
				{
					Prog->bUseAoA400 = true;
					Prog->MaxLevel = UAoaBalanceLibrary::AoAMaxLevel;
				}
			}
		}
		// No pacote empacotado o PlayerStart espacial pode ainda nao estar carregado no 1o frame (pawn em 0,0,0):
		// garante o spawn seguro em Lorencia (500400, 239600) no mapa L_Aether_WorldOpen.
		if (World && World->GetMapName().Contains(TEXT("WorldOpen")) && Char->GetActorLocation().Size2D() < 5000.0)
		{
			Char->SetActorLocation(FVector(500400.0, 239600.0, 320.0), false, nullptr, ETeleportType::TeleportPhysics);
		}
		Char->SetRespawnPoint(Char->GetActorLocation());
		Char->GrantWorldStarterKit();
		if (UAoaSocialComponent* Soc = Char->GetSocial())
		{
			Soc->SystemMessage(TEXT("Bem-vindo a Age of Aether! Pressione J (Eventos), K (Social/Chat) e T (Troca)."));
			Soc->SystemMessage(TEXT("Agenda U10: Invasao de Lorencia (5 abates) e Cacada ao Crepusculo (3 abates)."));
		}
		// P-UE-46 (CP-046): no Mundo Aberto registra as 7 familias/38 instancias de evento na agenda.
		if (World && World->GetMapName().Contains(TEXT("WorldOpen")))
		{
			if (UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>())
			{
				const int32 Added = Ev->RegisterWorldEventInstances();
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09]: instancias de evento registradas=%d (catalogo=%d templates/%d instancias)"),
					Added, UAoaEventInstanceLibrary::GetTemplateCount(), UAoaEventInstanceLibrary::GetInstanceCount());
			}
		}
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09]: kit inicial do mundo concedido (400 ouro, 1 frasco) em (%.0f, %.0f, %.0f)"),
			Char->GetActorLocation().X, Char->GetActorLocation().Y, Char->GetActorLocation().Z);
		if (!PerfPointSpec.IsEmpty())
		{
			GetWorldTimerManager().SetTimer(PerfPointTimer, this, &AAoaGameMode::ApplyPerfPointTeleport, 3.0f, false);
		}
	}
}

void AAoaGameMode::ApplyPerfPointTeleport()
{
	UE_LOG(LogTemp, Log, TEXT("AoaPerfPoint timer fired spec='%s'"), *PerfPointSpec);
	TArray<FString> Parts;
	// A linha de comando da UE corta valores em virgula; usar ':' como separador (nome:x:y:z).
	PerfPointSpec.ParseIntoArray(Parts, TEXT(":"));
	if (Parts.Num() < 4) { return; }
	UE_LOG(LogTemp, Log, TEXT("AoaPerfPoint parsed n=%d name=%s x=%s y=%s z=%s"), Parts.Num(), *Parts[0], *Parts[1], *Parts[2], *Parts[3]);
	const float X = FCString::Atof(*Parts[1]);
	const float Y = FCString::Atof(*Parts[2]);
	const float Z = FCString::Atof(*Parts[3]);
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
	if (Char)
	{
		if (UCharacterMovementComponent* Move = Char->GetCharacterMovement())
		{
			Move->StopMovementImmediately();
			Move->SetMovementMode(MOVE_None);
		}
		Char->SetActorLocation(FVector(X, Y, Z), false, nullptr, ETeleportType::TeleportPhysics);
		UE_LOG(LogTemp, Log, TEXT("AoaPerfPoint teleported name=%s loc=(%.0f, %.0f, %.0f)"), *Parts[0], X, Y, Z);
	}
}

void AAoaGameMode::TryGrantDemoKit()
{
	if (bDemoKitAttempted) { return; }
	bDemoKitAttempted = true;
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr;
	if (Char)
	{
		Char->GrantDemoKit();
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[R03X]: kit de demonstracao concedido (300 ouro, Espada de Aco, 2 Frasco de Resina, Ferramenta Runica)"));
	}
}
