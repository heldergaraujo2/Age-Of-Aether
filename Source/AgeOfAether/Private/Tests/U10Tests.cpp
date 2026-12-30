// Testes Automation U10 - Eventos/Agenda, Social/Chat, Trade seguro, HUD/Widgets (U10)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "Events/AoaEventSubsystem.h"
#include "Social/AoaSocialComponent.h"
#include "Trade/AoaTradeComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Foundation/AoaHud.h"
#include "UI/AoaEventWidget.h"
#include "UI/AoaSocialWidget.h"
#include "UI/AoaTradeWidget.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Blueprint/UserWidget.h"
#include "EngineUtils.h"

namespace
{
	UWorld* MakeU10World(const FString& Name)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, *Name);
		if (!World) { return nullptr; }
		FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
		Ctx.SetCurrentWorld(World);
		World->AddToRoot();
		World->InitializeActorsForPlay(FURL());
		World->GetWorldSettings()->NotifyBeginPlay();
		return World;
	}

	void EndU10World(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	AAoaCharacter* SpawnU10Char(UWorld* World, const FVector& Loc = FVector(0.f, 0.f, 100.f))
	{
		AAoaCharacter* C = World ? World->SpawnActor<AAoaCharacter>(Loc, FRotator::ZeroRotator) : nullptr;
		if (C && C->GetCharacterMovement()) { C->GetCharacterMovement()->SetComponentTickEnabled(false); }
		return C;
	}

	FAoaEventDefinition MakeEventDef(const TCHAR* Id, float FirstStart, float Duration, float Repeat, int32 Kills, int32 Gold, const TCHAR* ItemId, int32 ItemQty, float Cooldown)
	{
		FAoaEventDefinition D;
		D.EventId = FName(Id);
		D.DisplayName = Id;
		D.FirstStartSeconds = FirstStart;
		D.DurationSeconds = Duration;
		D.RepeatIntervalSeconds = Repeat;
		D.ObjectiveKills = Kills;
		D.RewardGold = Gold;
		D.RewardItemId = ItemId ? FName(ItemId) : NAME_None;
		D.RewardItemQty = ItemQty;
		D.CooldownSeconds = Cooldown;
		return D;
	}

	FAoaSecurePartnerItem MakePartnerItem(const TCHAR* Id, int32 Qty)
	{
		FAoaSecurePartnerItem P;
		P.DefinitionId = FName(Id);
		P.Quantity = Qty;
		return P;
	}

	void FillInventoryFull(UAoaInventoryComponent* Inv)
	{
		FGuid Id;
		for (int32 i = 0; i < UAoaInventoryComponent::CellCount; ++i)
		{
			// luvas 102 sao 1x1 nao-empilhaveis (MaxStack=1): 64 chamadas lotam as 64 celulas.
			if (!Inv->TryAdd(TEXT("aoa.set102.luvas"), 1, -1, -1, Id).bSuccess) { break; }
		}
	}

	int32 TotalFrag(const UAoaInventoryComponent* Inv) { return Inv ? Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")) : 0; }
	int32 TotalEscudo(const UAoaInventoryComponent* Inv) { return Inv ? Inv->CountTotalQuantity(TEXT("aoa.escudo.aco")) : 0; }
	int32 TotalEspada(const UAoaInventoryComponent* Inv) { return Inv ? Inv->CountTotalQuantity(TEXT("aoa.espada.aco")) : 0; }
}

// U10-01: agenda/relogio deterministico, ocorrencias, fase ativa/agendada/encerrada e validacao do catalogo
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10Agenda, "AgeOfAether.U10.Eventos_AgendaRelogioFases",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10Agenda::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10AgendaWorld"));
	if (!World) { return false; }
	UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>();
	TestNotNull(TEXT("subsistema de eventos"), Ev);
	if (!Ev) { EndU10World(World); return false; }

	// catalogo padrao U10: 2 eventos (invasao + cacada)
	Ev->ResetCatalogToDefaults();
	TestEqual(TEXT("catalogo padrao tem 2 eventos"), Ev->GetDefinitions().Num(), 2);
	TestTrue(TEXT("evento padrao invasao"), Ev->FindDefinition(TEXT("event.invasion.lorencia")) != nullptr);
	TestTrue(TEXT("evento padrao cacada"), Ev->FindDefinition(TEXT("event.hunt.crepusculo")) != nullptr);

	Ev->ClearEvents();
	TestTrue(TEXT("evento valido registra"), Ev->RegisterEvent(MakeEventDef(TEXT("evt.agenda"), 10.f, 20.f, 50.f, 1, 10, TEXT("aoa.frag.ardosia"), 1, 15.f)));
	TestTrue(TEXT("evento unico registra"), Ev->RegisterEvent(MakeEventDef(TEXT("evt.unico"), 100.f, 10.f, 0.f, 1, 0, nullptr, 0, 0.f)));
	TestFalse(TEXT("id duplicado rejeitado"), Ev->RegisterEvent(MakeEventDef(TEXT("evt.agenda"), 0.f, 5.f, 0.f, 1, 0, nullptr, 0, 0.f)));
	TestFalse(TEXT("repeat menor que duracao rejeitado"), Ev->RegisterEvent(MakeEventDef(TEXT("evt.invalido1"), 0.f, 20.f, 10.f, 1, 0, nullptr, 0, 0.f)));
	TestFalse(TEXT("objetivo zero rejeitado"), Ev->RegisterEvent(MakeEventDef(TEXT("evt.invalido2"), 0.f, 10.f, 0.f, 0, 0, nullptr, 0, 0.f)));
	TestFalse(TEXT("item sem qtd ou qtd sem item rejeitado"), Ev->RegisterEvent(MakeEventDef(TEXT("evt.invalido3"), 0.f, 10.f, 0.f, 1, 0, nullptr, 2, 0.f)));

	FAoaEventState S;
	Ev->SetDebugTimeOverride(0.0); Ev->UpdateSchedule();
	TestTrue(TEXT("estado existe"), Ev->GetEventState(TEXT("evt.agenda"), S));
	TestTrue(TEXT("t=0 agendado occ0"), S.Phase == EAoaEventPhase::Scheduled && S.Occurrence == 0 && FMath::IsNearlyEqual(S.StartTime, 10.0));
	TestFalse(TEXT("sem evento ativo em t=0"), Ev->HasActiveEvent());

	Ev->SetDebugTimeOverride(9.9); Ev->UpdateSchedule();
	TestTrue(TEXT("t=9.9 ainda agendado"), Ev->GetEventState(TEXT("evt.agenda"), S) && S.Phase == EAoaEventPhase::Scheduled);

	Ev->SetDebugTimeOverride(10.0); Ev->UpdateSchedule();
	TestTrue(TEXT("t=10 ativo occ0"), Ev->GetEventState(TEXT("evt.agenda"), S) && S.Phase == EAoaEventPhase::Active && S.Occurrence == 0 && FMath::IsNearlyEqual(S.EndTime, 30.0));
	TestTrue(TEXT("ha evento ativo"), Ev->HasActiveEvent());

	Ev->SetDebugTimeOverride(29.9); Ev->UpdateSchedule();
	TestTrue(TEXT("t=29.9 ativo occ0"), Ev->GetEventState(TEXT("evt.agenda"), S) && S.Phase == EAoaEventPhase::Active && S.Occurrence == 0);

	Ev->SetDebugTimeOverride(30.0); Ev->UpdateSchedule();
	TestTrue(TEXT("t=30 agendado occ1 (inicio 60)"), Ev->GetEventState(TEXT("evt.agenda"), S) && S.Phase == EAoaEventPhase::Scheduled && S.Occurrence == 1 && FMath::IsNearlyEqual(S.StartTime, 60.0));

	Ev->SetDebugTimeOverride(60.0); Ev->UpdateSchedule();
	TestTrue(TEXT("t=60 ativo occ1"), Ev->GetEventState(TEXT("evt.agenda"), S) && S.Phase == EAoaEventPhase::Active && S.Occurrence == 1);

	// ocorrencia unica: ativa e depois encerra para sempre
	Ev->SetDebugTimeOverride(99.0); Ev->UpdateSchedule();
	TestTrue(TEXT("unico agendado antes de 100"), Ev->GetEventState(TEXT("evt.unico"), S) && S.Phase == EAoaEventPhase::Scheduled);
	Ev->SetDebugTimeOverride(100.0); Ev->UpdateSchedule();
	TestTrue(TEXT("unico ativo em 100"), Ev->GetEventState(TEXT("evt.unico"), S) && S.Phase == EAoaEventPhase::Active);
	Ev->SetDebugTimeOverride(110.0); Ev->UpdateSchedule();
	TestTrue(TEXT("unico encerrado em 110"), Ev->GetEventState(TEXT("evt.unico"), S) && S.Phase == EAoaEventPhase::Ended);
	Ev->SetDebugTimeOverride(500.0); Ev->UpdateSchedule();
	TestTrue(TEXT("unico continua encerrado (nao repete)"), Ev->GetEventState(TEXT("evt.unico"), S) && S.Phase == EAoaEventPhase::Ended);

	Ev->ClearDebugTimeOverride();
	EndU10World(World);
	return true;
}

// U10-02: elegibilidade (ativo/nivel/morto/inscricao/saida/cooldown) e falha por tempo esgotado
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10Elegibilidade, "AgeOfAether.U10.Eventos_ElegibilidadeParticipacao",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10Elegibilidade::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10ElegWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>();
	if (!Char || !Ev) { EndU10World(World); return false; }
	Ev->ClearEvents();
	Ev->RegisterEvent(MakeEventDef(TEXT("evt.rep"), 0.f, 10.f, 20.f, 1, 30, TEXT("aoa.frag.ardosia"), 1, 15.f));

	FAoaEventState S;
	Ev->SetDebugTimeOverride(1.0); Ev->UpdateSchedule();
	Char->CharacterLevel = 3;
	TestTrue(TEXT("inscricao valida"), Ev->TryEnterEvent(Char, TEXT("evt.rep")).bSuccess);
	TestTrue(TEXT("participante marcado"), Ev->GetEventState(TEXT("evt.rep"), S) && S.bParticipant && S.Kills == 0);
	TestTrue(TEXT("dupla inscricao recusada"), Ev->TryEnterEvent(Char, TEXT("evt.rep")).Code == EAoaEventResultCode::AlreadyEntered);
	TestTrue(TEXT("saida ok"), Ev->TryLeaveEvent(Char, TEXT("evt.rep")).bSuccess);
	TestTrue(TEXT("nao pode reentrar na mesma ocorrencia"), Ev->TryEnterEvent(Char, TEXT("evt.rep")).Code == EAoaEventResultCode::LeftEvent);

	// fim da ocorrencia sem participante: proxima ocorrencia ativa em 20
	Ev->SetDebugTimeOverride(10.0); Ev->UpdateSchedule();
	TestTrue(TEXT("occ1 agendada"), Ev->GetEventState(TEXT("evt.rep"), S) && S.Phase == EAoaEventPhase::Scheduled && S.Occurrence == 1);
	Ev->SetDebugTimeOverride(20.0); Ev->UpdateSchedule();
	TestTrue(TEXT("occ1 ativa e estado resetado"), Ev->GetEventState(TEXT("evt.rep"), S) && S.Phase == EAoaEventPhase::Active && S.Occurrence == 1 && !S.bWasLeft && !S.bFailed);

	// nivel insuficiente
	Char->CharacterLevel = 1;
	Ev->GetEventState(TEXT("evt.rep"), S); // no-op
	Ev->ClearDebugTimeOverride();
	Ev->ClearEvents();
	{
		FAoaEventDefinition NivelDef = MakeEventDef(TEXT("evt.nivel"), 0.f, 100.f, 0.f, 1, 0, nullptr, 0, 0.f);
		NivelDef.MinLevel = 3;
		Ev->RegisterEvent(NivelDef);
	}
	Ev->SetDebugTimeOverride(1.0); Ev->UpdateSchedule();
	TestTrue(TEXT("nivel insuficiente"), Ev->TryEnterEvent(Char, TEXT("evt.nivel")).Code == EAoaEventResultCode::LevelTooLow);
	Char->CharacterLevel = 3;

	// morto nao entra; apos respawn entra
	Char->GetAttributes()->ApplyIncomingDamage(10000);
	TestTrue(TEXT("jogador morto"), Char->IsPlayerDead());
	TestTrue(TEXT("morto recusado"), Ev->TryEnterEvent(Char, TEXT("evt.nivel")).Code == EAoaEventResultCode::PlayerDead);
	Char->RespawnPlayer();
	TestTrue(TEXT("vivo apos respawn"), !Char->IsPlayerDead());
	TestTrue(TEXT("entra apos respawn"), Ev->TryEnterEvent(Char, TEXT("evt.nivel")).bSuccess);
	TestTrue(TEXT("sai ok"), Ev->TryLeaveEvent(Char, TEXT("evt.nivel")).bSuccess);
	TestTrue(TEXT("sair de novo = NotEntered"), Ev->TryLeaveEvent(Char, TEXT("evt.nivel")).Code == EAoaEventResultCode::NotEntered);

	// timeout -> falha, cooldown e bloqueio ate cooldown expirar
	Ev->ClearDebugTimeOverride();
	Ev->ClearEvents();
	Ev->RegisterEvent(MakeEventDef(TEXT("evt.timeout"), 0.f, 10.f, 20.f, 1, 30, nullptr, 0, 15.f));
	Ev->SetDebugTimeOverride(1.0); Ev->UpdateSchedule();
	TestTrue(TEXT("entra no evento timeout"), Ev->TryEnterEvent(Char, TEXT("evt.timeout")).bSuccess);
	Ev->SetDebugTimeOverride(10.0); Ev->UpdateSchedule();
	TestTrue(TEXT("falhou por tempo esgotado"), Ev->GetEventState(TEXT("evt.timeout"), S) && S.bFailed && !S.bCompleted && S.Phase == EAoaEventPhase::Scheduled);
	TestTrue(TEXT("cooldown ativo de 15s (10..25)"), Ev->GetCooldownRemaining(TEXT("evt.timeout")) > 14.9);
	Ev->SetDebugTimeOverride(20.0); Ev->UpdateSchedule();
	TestTrue(TEXT("occ1 ativa mas em cooldown"), Ev->TryEnterEvent(Char, TEXT("evt.timeout")).Code == EAoaEventResultCode::OnCooldown);
	Ev->SetDebugTimeOverride(40.0); Ev->UpdateSchedule();
	TestTrue(TEXT("cooldown expirou -> nova inscricao ok em occ2"), Ev->TryEnterEvent(Char, TEXT("evt.timeout")).bSuccess);
	Ev->ClearDebugTimeOverride();
	EndU10World(World);
	return true;
}

// U10-03: objetivo por abates via morte real de AAoaEnemyActor, recompensa unica, cooldown e ranking
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10Objetivo, "AgeOfAether.U10.Eventos_ObjetivoRecompensaRanking",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10Objetivo::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10ObjWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>();
	if (!Char || !Ev) { EndU10World(World); return false; }
	Char->GetWallet()->GrantInitial(10);
	Ev->ClearEvents();
	Ev->RegisterEvent(MakeEventDef(TEXT("evt.abates"), 0.f, 120.f, 0.f, 3, 150, TEXT("aoa.frag.ardosia"), 2, 20.f));
	Ev->SetDebugTimeOverride(1.0); Ev->UpdateSchedule();
	TestTrue(TEXT("inscricao ok"), Ev->TryEnterEvent(Char, TEXT("evt.abates")).bSuccess);

	FAoaEventState S;
	for (int32 i = 1; i <= 3; ++i)
	{
		AAoaEnemyActor* E = World->SpawnActor<AAoaEnemyActor>(FVector(150.f + i * 350.f, 0.f, 100.f), FRotator::ZeroRotator);
		TestNotNull(TEXT("inimigo spawnado"), E);
		if (!E) { break; }
		E->GetAttributes()->ApplyIncomingDamage(10000);
		Ev->UpdateSchedule();
		Ev->GetEventState(TEXT("evt.abates"), S);
		TestEqual(TEXT("abates contabilizados"), S.Kills, i);
		if (i < 3)
		{
			TestFalse(TEXT("ainda nao concluido"), S.bCompleted);
			TestEqual(TEXT("ouro inalterado antes de concluir"), Char->GetWallet()->GetBalance(), int64(10));
		}
	}
	Ev->GetEventState(TEXT("evt.abates"), S);
	TestTrue(TEXT("concluido com 3 abates"), S.bCompleted && !S.bFailed && S.Kills == 3 && S.Score == 300);
	TestTrue(TEXT("recompensa paga uma vez"), S.bRewardGranted && !S.bRewardPending);
	TestEqual(TEXT("ouro com recompensa"), Char->GetWallet()->GetBalance(), int64(160));
	TestEqual(TEXT("item de recompensa x2"), TotalFrag(Char->GetInventory()), 2);
	TestTrue(TEXT("cooldown pos-conclusao"), Ev->GetCooldownRemaining(TEXT("evt.abates")) > 19.0);

	const TArray<FAoaEventLeaderboardEntry> Lb = Ev->GetLeaderboard(TEXT("evt.abates"));
	TestEqual(TEXT("ranking tem 1 entrada"), Lb.Num(), 1);
	if (Lb.Num() == 1)
	{
		TestEqual(TEXT("ranking nome"), Lb[0].Name, FString(TEXT("Aventureiro")));
		TestEqual(TEXT("ranking score"), Lb[0].Score, 300);
		TestEqual(TEXT("ranking kills"), Lb[0].Kills, 3);
		TestEqual(TEXT("ranking posicao"), Lb[0].Rank, 1);
	}
	// segunda reivindicacao e bloqueada (sem pagamento duplicado)
	Ev->GetEventState(TEXT("evt.abates"), S);
	TestTrue(TEXT("claim duplicado recusado"), Ev->ClaimReward(Char, TEXT("evt.abates")).Code == EAoaEventResultCode::AlreadyRewarded);
	TestEqual(TEXT("ouro nao duplica"), Char->GetWallet()->GetBalance(), int64(160));
	TestEqual(TEXT("item nao duplica"), TotalFrag(Char->GetInventory()), 2);
	// abates apos concluido nao contam
	AAoaEnemyActor* Extra = World->SpawnActor<AAoaEnemyActor>(FVector(300.f, 50.f, 100.f), FRotator::ZeroRotator);
	if (Extra) { Extra->GetAttributes()->ApplyIncomingDamage(10000); }
	Ev->GetEventState(TEXT("evt.abates"), S);
	TestEqual(TEXT("abate extra nao altera objetivo concluido"), S.Kills, 3);
	TestEqual(TEXT("score final permanece 300"), S.Score, 300);

	// sem evento ativo / evento inexistente
	TestTrue(TEXT("evento inexistente"), Ev->TryEnterEvent(Char, TEXT("evt.naoexiste")).Code == EAoaEventResultCode::InvalidEvent);
	Ev->SetDebugTimeOverride(500.0); Ev->UpdateSchedule();
	TestTrue(TEXT("evento unico encerrado apos duracao"), Ev->TryEnterEvent(Char, TEXT("evt.abates")).Code == EAoaEventResultCode::NotActive);
	Ev->ClearDebugTimeOverride();
	EndU10World(World);
	return true;
}

// U10-04: recompensa pendente atomica (inventario cheio) + resgate posterior idempotente
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10Pendente, "AgeOfAether.U10.Eventos_RecompensaPendenteAtomica",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10Pendente::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10PendWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>();
	if (!Char || !Ev) { EndU10World(World); return false; }
	FillInventoryFull(Char->GetInventory());
	TestEqual(TEXT("inventario lotado (64 celulas)"), Char->GetInventory()->GetOccupiedCellCount(), 64);
	const int32 FragBefore = TotalFrag(Char->GetInventory());
	Ev->ClearEvents();
	Ev->RegisterEvent(MakeEventDef(TEXT("evt.pend"), 0.f, 60.f, 0.f, 1, 50, TEXT("aoa.frag.ardosia"), 1, 10.f));
	Ev->SetDebugTimeOverride(1.0); Ev->UpdateSchedule();
	TestTrue(TEXT("entra"), Ev->TryEnterEvent(Char, TEXT("evt.pend")).bSuccess);
	AAoaEnemyActor* E = World->SpawnActor<AAoaEnemyActor>(FVector(120.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("inimigo"), E);
	if (E) { E->GetAttributes()->ApplyIncomingDamage(10000); }

	FAoaEventState S;
	Ev->GetEventState(TEXT("evt.pend"), S);
	TestTrue(TEXT("concluido com recompensa pendente"), S.bCompleted && S.bRewardPending && !S.bRewardGranted);
	TestEqual(TEXT("ouro NAO foi pago parcialmente"), Char->GetWallet()->GetBalance(), int64(0));
	TestEqual(TEXT("inventario intacto (sem pagamento parcial)"), TotalFrag(Char->GetInventory()), FragBefore);
	TestEqual(TEXT("ranking registrado mesmo pendente"), Ev->GetLeaderboard(TEXT("evt.pend")).Num(), 1);
	TestTrue(TEXT("resgate com inventario cheio falha"), Ev->ClaimReward(Char, TEXT("evt.pend")).Code == EAoaEventResultCode::InventoryFull);
	TestEqual(TEXT("ouro continua 0"), Char->GetWallet()->GetBalance(), int64(0));

	// libera 1 celula e resgata
	const FAoaInventorySnapshot Snap = Char->GetInventory()->QuerySnapshot();
	TestTrue(TEXT("remove 1 item para liberar espaco"), Snap.Items.Num() > 0 && Char->GetInventory()->TryRemove(Snap.Items[0].InstanceId, 1).bSuccess);
	const int32 FragAfterFree = TotalFrag(Char->GetInventory());
	const FAoaEventActionResult Claim = Ev->ClaimReward(Char, TEXT("evt.pend"));
	TestTrue(TEXT("resgate ok com espaco"), Claim.bSuccess && Claim.bRewardClaimed);
	TestEqual(TEXT("ouro pago uma vez"), Char->GetWallet()->GetBalance(), int64(50));
	TestEqual(TEXT("item entregue"), TotalFrag(Char->GetInventory()), FragAfterFree + 1);
	Ev->GetEventState(TEXT("evt.pend"), S);
	TestTrue(TEXT("estado atualizado"), S.bRewardGranted && !S.bRewardPending);
	TestTrue(TEXT("segundo resgate recusado"), Ev->ClaimReward(Char, TEXT("evt.pend")).Code == EAoaEventResultCode::AlreadyRewarded);
	TestEqual(TEXT("ouro nao duplica"), Char->GetWallet()->GetBalance(), int64(50));
	Ev->ClearDebugTimeOverride();
	EndU10World(World);
	return true;
}

// U10-05: chat por canais, limite de texto/rate, mute/ignore/whisper e retencao do log
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10Chat, "AgeOfAether.U10.Social_ChatCanaisModeracao",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10Chat::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10ChatWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	UAoaSocialComponent* Soc = Char ? Char->GetSocial() : nullptr;
	TestNotNull(TEXT("componente social"), Soc);
	if (!Soc) { EndU10World(World); return false; }

	TestTrue(TEXT("system message"), Soc->SystemMessage(TEXT("Bem-vindo"), 1.0).bSuccess);
	TestEqual(TEXT("unread sistema"), Soc->GetUnread(EAoaChatChannel::System), 1);
	TestTrue(TEXT("send geral"), Soc->SendChat(EAoaChatChannel::General, TEXT("  ola mundo  "), FString(), 2.0).bSuccess);
	TestEqual(TEXT("texto normalizado"), Soc->GetChatLog().Last().Text, FString(TEXT("ola mundo")));
	TestEqual(TEXT("remetente = jogador"), Soc->GetChatLog().Last().Sender, FString(TEXT("Aventureiro")));
	TestTrue(TEXT("rate limit"), Soc->SendChat(EAoaChatChannel::General, TEXT("spam"), FString(), 2.1).Code == EAoaSocialCode::RateLimited);
	TestTrue(TEXT("texto vazio"), Soc->SendChat(EAoaChatChannel::General, TEXT("   "), FString(), 3.0).Code == EAoaSocialCode::InvalidText);
	TestTrue(TEXT("texto longo"), Soc->SendChat(EAoaChatChannel::General, FString::ChrN(UAoaSocialComponent::MaxChatTextLength + 1, TEXT('a')), FString(), 3.5).Code == EAoaSocialCode::TextTooLong);
	TestTrue(TEXT("canal somente leitura"), Soc->SendChat(EAoaChatChannel::Combat, TEXT("x"), FString(), 4.0).Code == EAoaSocialCode::NotInChannel);
	TestTrue(TEXT("whisper exige destinatario"), Soc->SendChat(EAoaChatChannel::Whisper, TEXT("oi"), FString(), 4.5).Code == EAoaSocialCode::InvalidRequest);
	TestTrue(TEXT("whisper valido"), Soc->SendChat(EAoaChatChannel::Whisper, TEXT("oi"), TEXT("Bia"), 5.0).bSuccess);
	TestTrue(TEXT("grupo sem party"), Soc->SendChat(EAoaChatChannel::Party, TEXT("oi"), FString(), 5.5).Code == EAoaSocialCode::NotInParty);
	TestTrue(TEXT("guilda sem guilda"), Soc->SendChat(EAoaChatChannel::Guild, TEXT("oi"), FString(), 6.0).Code == EAoaSocialCode::NotInGuild);

	// recebidas + unread + ignore/mute
	const int32 LogBefore = Soc->GetChatLog().Num();
	TestTrue(TEXT("recebe geral de Bia"), Soc->ReceiveChat(EAoaChatChannel::General, TEXT("Bia"), TEXT("Boa sorte"), FString(), 7.0).bSuccess);
	TestEqual(TEXT("unread geral"), Soc->GetUnread(EAoaChatChannel::General), 1);
	TestTrue(TEXT("ignora Bia"), Soc->IgnorePlayer(TEXT("Bia")).bSuccess);
	TestTrue(TEXT("bloqueia recebida de ignorado"), Soc->ReceiveChat(EAoaChatChannel::General, TEXT("Bia"), TEXT("bloqueada"), FString(), 8.0).Code == EAoaSocialCode::Ignored);
	TestEqual(TEXT("log nao cresce com ignorado"), Soc->GetChatLog().Num(), LogBefore + 1);
	TestTrue(TEXT("desbloqueia Bia"), Soc->UnignorePlayer(TEXT("Bia")).bSuccess);
	TestTrue(TEXT("mute Bia"), Soc->MutePlayer(TEXT("Bia"), 10.0, 9.0).bSuccess);
	TestTrue(TEXT("Bia muda em 9..19"), Soc->IsMuted(TEXT("Bia"), 10.0) && !Soc->IsMuted(TEXT("Bia"), 19.5));
	TestTrue(TEXT("recebida de Bia silenciado"), Soc->ReceiveChat(EAoaChatChannel::General, TEXT("Bia"), TEXT("calada"), FString(), 10.0).Code == EAoaSocialCode::Muted);
	TestTrue(TEXT("mute jogador"), Soc->MutePlayer(TEXT("Aventureiro"), 5.0, 11.0).bSuccess);
	TestTrue(TEXT("jogador silenciado nao envia"), Soc->SendChat(EAoaChatChannel::General, TEXT("x"), FString(), 12.0).Code == EAoaSocialCode::Muted);
	Soc->UnmutePlayer(TEXT("Aventureiro"));
	TestTrue(TEXT("apos unmute envia"), Soc->SendChat(EAoaChatChannel::General, TEXT("voltei"), FString(), 13.0).bSuccess);
	TestTrue(TEXT("sussurro para outro destinatario rejeitado"), Soc->ReceiveChat(EAoaChatChannel::Whisper, TEXT("Bia"), TEXT("oi"), TEXT("Cael"), 20.0).Code == EAoaSocialCode::InvalidRequest);
	TestTrue(TEXT("sussurro para mim aceito"), Soc->ReceiveChat(EAoaChatChannel::Whisper, TEXT("Bia"), TEXT("sussurro"), TEXT("Aventureiro"), 21.0).bSuccess);

	// retencao: no maximo MaxChatEntries
	double T = 30.0;
	for (int32 i = 0; i < UAoaSocialComponent::MaxChatEntries + 15; ++i) { Soc->SystemMessage(FString::Printf(TEXT("msg %d"), i), T); T += 0.01; }
	TestEqual(TEXT("log limitado a 100"), Soc->GetChatLog().Num(), UAoaSocialComponent::MaxChatEntries);
	TestTrue(TEXT("mais recente preservada"), Soc->GetChatLog().Last().Text.Contains(TEXT("114")));
	const FString Recent = Soc->FormatRecentChat(3);
	TestTrue(TEXT("formatacao recente contem tag"), Recent.Contains(TEXT("[SISTEMA]")));
	TArray<FString> RecentLines; Recent.ParseIntoArray(RecentLines, TEXT("\n"), false);
	TestTrue(TEXT("limite de linhas recentes"), RecentLines.Num() <= 3);
	const int32 TotalUnread = Soc->GetUnreadTotal();
	Soc->MarkChannelRead(EAoaChatChannel::System);
	TestTrue(TEXT("marcar lido reduz unread"), Soc->GetUnread(EAoaChatChannel::System) == 0 && Soc->GetUnreadTotal() < TotalUnread);
	EndU10World(World);
	return true;
}

// U10-06: grupo (lideranca/limite/convidar/aceitar), guilda (cargos/permissões), amigos e ranking
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10Social, "AgeOfAether.U10.Social_GrupoGuildaAmigosRanking",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10Social::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10SocialWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	UAoaSocialComponent* Soc = Char ? Char->GetSocial() : nullptr;
	if (!Soc) { EndU10World(World); return false; }

	// ---- grupo
	TestTrue(TEXT("cria grupo"), Soc->CreateParty(TEXT("Aventureiro"), 1).bSuccess);
	TestTrue(TEXT("grupo duplicado"), Soc->CreateParty(TEXT("Aventureiro"), 1).Code == EAoaSocialCode::AlreadyInParty);
	TestTrue(TEXT("nao-lider nao convida (fora do grupo)"), Soc->InviteToParty(TEXT("Bia"), TEXT("Cael"), 5).Code == EAoaSocialCode::NotInParty);
	TestTrue(TEXT("lider convida Bia"), Soc->InviteToParty(TEXT("Aventureiro"), TEXT("Bia"), 5).bSuccess);
	TestTrue(TEXT("convite duplicado"), Soc->InviteToParty(TEXT("Aventureiro"), TEXT("Bia"), 5).Code == EAoaSocialCode::InviteExists);
	TestTrue(TEXT("aceitar sem convite"), Soc->AcceptPartyInvite(TEXT("Cael")).Code == EAoaSocialCode::NotInvited);
	TestTrue(TEXT("Bia aceita"), Soc->AcceptPartyInvite(TEXT("Bia")).bSuccess);
	TestEqual(TEXT("grupo com 2"), Soc->GetPartyMembers().Num(), 2);
	TestTrue(TEXT("membro comum nao convida"), Soc->InviteToParty(TEXT("Bia"), TEXT("Cael"), 7).Code == EAoaSocialCode::NotLeader);
	TestTrue(TEXT("lider convida Cael"), Soc->InviteToParty(TEXT("Aventureiro"), TEXT("Cael"), 7).bSuccess);
	TestTrue(TEXT("Cael aceita"), Soc->AcceptPartyInvite(TEXT("Cael")).bSuccess);
	TestTrue(TEXT("membro comum nao expulsa"), Soc->KickFromParty(TEXT("Bia"), TEXT("Cael")).Code == EAoaSocialCode::NotLeader);
	TestTrue(TEXT("transfere lideranca"), Soc->TransferPartyLeader(TEXT("Aventureiro"), TEXT("Cael")).bSuccess);
	TestEqual(TEXT("novo lider Cael"), Soc->GetPartyLeader(), FString(TEXT("Cael")));
	TestTrue(TEXT("lider antigo nao expulsa mais"), Soc->KickFromParty(TEXT("Aventureiro"), TEXT("Bia")).Code == EAoaSocialCode::NotLeader);
	TestTrue(TEXT("Cael expulsa Aventureiro"), Soc->KickFromParty(TEXT("Cael"), TEXT("Aventureiro")).bSuccess);
	TestFalse(TEXT("Aventureiro fora"), Soc->IsInParty(TEXT("Aventureiro")));
	// limite de 5: Cael + Bia + 3 = 5; sexto recusado
	TestTrue(TEXT("convida Dara"), Soc->InviteToParty(TEXT("Cael"), TEXT("Dara"), 3).bSuccess && Soc->AcceptPartyInvite(TEXT("Dara")).bSuccess);
	TestTrue(TEXT("convida Eko"), Soc->InviteToParty(TEXT("Cael"), TEXT("Eko"), 3).bSuccess && Soc->AcceptPartyInvite(TEXT("Eko")).bSuccess);
	TestTrue(TEXT("convida Fael"), Soc->InviteToParty(TEXT("Cael"), TEXT("Fael"), 3).bSuccess && Soc->AcceptPartyInvite(TEXT("Fael")).bSuccess);
	TestEqual(TEXT("grupo cheio 5"), Soc->GetPartyMembers().Num(), 5);
	TestTrue(TEXT("sexto membro recusado"), Soc->InviteToParty(TEXT("Cael"), TEXT("Gael"), 3).Code == EAoaSocialCode::PartyFull);
	// lider sai -> transfere para o primeiro restante
	TestTrue(TEXT("Cael sai"), Soc->LeaveParty(TEXT("Cael")).bSuccess);
	TestEqual(TEXT("lideranca transferida"), Soc->GetPartyLeader(), FString(TEXT("Bia")));
	TestTrue(TEXT("Bia desfaz grupo"), Soc->DisbandParty(TEXT("Bia")).bSuccess);
	TestEqual(TEXT("grupo vazio"), Soc->GetPartyMembers().Num(), 0);
	TestTrue(TEXT("sair sem grupo"), Soc->LeaveParty(TEXT("Bia")).Code == EAoaSocialCode::NotInParty);

	// ---- amigos
	TestTrue(TEXT("add amigo"), Soc->AddFriend(TEXT("Bia"), 5).bSuccess);
	TestTrue(TEXT("amigo duplicado"), Soc->AddFriend(TEXT("Bia"), 5).Code == EAoaSocialCode::AlreadyFriend);
	TestTrue(TEXT("nao adiciona a si"), Soc->AddFriend(TEXT("Aventureiro"), 1).Code == EAoaSocialCode::InvalidRequest);
	TestTrue(TEXT("remover amigo inexistente"), Soc->RemoveFriend(TEXT("Cael")).Code == EAoaSocialCode::NotFound);
	TestTrue(TEXT("offline"), Soc->SetFriendOnline(TEXT("Bia"), false).bSuccess);
	TestTrue(TEXT("format amigos offline"), Soc->FormatFriends().Contains(TEXT("offline")));
	TestTrue(TEXT("remove amigo"), Soc->RemoveFriend(TEXT("Bia")).bSuccess);
	TestFalse(TEXT("nao e mais amigo"), Soc->IsFriend(TEXT("Bia")));

	// ---- guilda: cargos e permissoes
	TestTrue(TEXT("fala guilda sem guilda"), Soc->SendChat(EAoaChatChannel::Guild, TEXT("oi"), FString(), 1.0).Code == EAoaSocialCode::NotInGuild);
	TestTrue(TEXT("cria guilda"), Soc->CreateGuild(TEXT("Lobos de Aether"), TEXT("Aventureiro"), 1).bSuccess);
	TestTrue(TEXT("guilda duplicada"), Soc->CreateGuild(TEXT("Outra"), TEXT("Bia"), 5).Code == EAoaSocialCode::GuildNameTaken);
	TestTrue(TEXT("lider convida Bia"), Soc->InviteToGuild(TEXT("Aventureiro"), TEXT("Bia"), 5).bSuccess);
	TestTrue(TEXT("Bia aceita guilda"), Soc->AcceptGuildInvite(TEXT("Bia")).bSuccess);
	TestTrue(TEXT("lider convida Cael"), Soc->InviteToGuild(TEXT("Aventureiro"), TEXT("Cael"), 7).bSuccess && Soc->AcceptGuildInvite(TEXT("Cael")).bSuccess);
	TestTrue(TEXT("membro nao convida"), Soc->InviteToGuild(TEXT("Bia"), TEXT("Dara"), 4).Code == EAoaSocialCode::PermissionDenied);
	EAoaGuildRank Rank = EAoaGuildRank::Member;
	TestTrue(TEXT("Bia membro"), Soc->GetGuildRank(TEXT("Bia"), Rank) && Rank == EAoaGuildRank::Member);
	TestTrue(TEXT("promove Bia a oficial"), Soc->SetGuildRank(TEXT("Aventureiro"), TEXT("Bia"), EAoaGuildRank::Officer).bSuccess);
	TestTrue(TEXT("nao promove a lider"), Soc->SetGuildRank(TEXT("Aventureiro"), TEXT("Bia"), EAoaGuildRank::Leader).Code == EAoaSocialCode::InvalidRank);
	TestTrue(TEXT("lider promove Cael a oficial"), Soc->SetGuildRank(TEXT("Aventureiro"), TEXT("Cael"), EAoaGuildRank::Officer).bSuccess);
	TestTrue(TEXT("oficial convida Dara"), Soc->InviteToGuild(TEXT("Bia"), TEXT("Dara"), 4).bSuccess && Soc->AcceptGuildInvite(TEXT("Dara")).bSuccess);
	TestTrue(TEXT("oficial expulsa membro"), Soc->KickFromGuild(TEXT("Bia"), TEXT("Dara")).bSuccess);
	TestTrue(TEXT("oficial nao expulsa oficial"), Soc->KickFromGuild(TEXT("Bia"), TEXT("Cael")).Code == EAoaSocialCode::PermissionDenied);
	TestTrue(TEXT("membro comum sem permissao"), !Soc->HasPermission(TEXT("Dara"), EAoaSocialPermission::Chat));
	TestTrue(TEXT("oficial permissoes"), Soc->HasPermission(TEXT("Bia"), EAoaSocialPermission::Chat) && Soc->HasPermission(TEXT("Bia"), EAoaSocialPermission::Invite) && Soc->HasPermission(TEXT("Bia"), EAoaSocialPermission::Kick) && !Soc->HasPermission(TEXT("Bia"), EAoaSocialPermission::Promote) && !Soc->HasPermission(TEXT("Bia"), EAoaSocialPermission::Disband));
	TestTrue(TEXT("lider permissoes"), Soc->HasPermission(TEXT("Aventureiro"), EAoaSocialPermission::Promote) && Soc->HasPermission(TEXT("Aventureiro"), EAoaSocialPermission::Disband));
	TestTrue(TEXT("chat guilda ok"), Soc->SendChat(EAoaChatChannel::Guild, TEXT("avante"), FString(), 2.0).bSuccess);
	TestTrue(TEXT("lider expulsa oficial Cael"), Soc->KickFromGuild(TEXT("Aventureiro"), TEXT("Cael")).bSuccess);
	TestTrue(TEXT("transfere lideranca guilda"), Soc->TransferGuildLeadership(TEXT("Aventureiro"), TEXT("Bia")).bSuccess);
	TestTrue(TEXT("ex-lider agora oficial nao dissolve"), Soc->DisbandGuild(TEXT("Aventureiro")).Code == EAoaSocialCode::PermissionDenied);
	TestTrue(TEXT("nova lider dissolver"), Soc->DisbandGuild(TEXT("Bia")).bSuccess);
	TestTrue(TEXT("guilda vazia"), Soc->GetGuildName().IsEmpty() && Soc->GetGuildMembers().Num() == 0);

	// ---- ranking local
	TestEqual(TEXT("ranking inicial: Cael 1, Bia 2"), Soc->GetRankingPosition(TEXT("Cael")), 1);
	TestEqual(TEXT("Bia posicao 2"), Soc->GetRankingPosition(TEXT("Bia")), 2);
	TestTrue(TEXT("atualiza Aventureiro"), Soc->UpdateRankingEntry(TEXT("Aventureiro"), 1, 0, 750).bSuccess);
	TestEqual(TEXT("Aventureiro lider"), Soc->GetRankingPosition(TEXT("Aventureiro")), 1);
	TestTrue(TEXT("add score"), Soc->AddRankingScore(TEXT("Aventureiro"), 50).bSuccess);
	TestTrue(TEXT("refresh preserva score"), Soc->RefreshPlayerRanking(TEXT("Aventureiro"), 2, 30).bSuccess);
	TestEqual(TEXT("posicao preservada"), Soc->GetRankingPosition(TEXT("Aventureiro")), 1);
	TestTrue(TEXT("format ranking"), Soc->FormatRanking(3).Contains(TEXT("1. Aventureiro")) && Soc->FormatRanking(3).Contains(TEXT("SC800")));
	TestTrue(TEXT("score negativo rejeitado"), Soc->AddRankingScore(TEXT("Aventureiro"), -5).Code == EAoaSocialCode::InvalidRequest);
	EndU10World(World);
	return true;
}

// U10-07: trade bilateral feliz (item+ouro x item+ouro), conservacao, replay idempotente e item por ouro
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10TradeHappy, "AgeOfAether.U10.Trade_TrocaBilateralConservacao",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10TradeHappy::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10TradeHappyWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	UAoaTradeComponent* Trade = Char ? Char->GetTrade() : nullptr;
	if (!Char || !Trade) { EndU10World(World); return false; }
	UAoaInventoryComponent* Inv = Char->GetInventory();
	UAoaWalletComponent* Wallet = Char->GetWallet();
	Wallet->GrantInitial(100);
	FGuid SwordId, FragId, ShieldId;
	TestTrue(TEXT("adiciona espada"), Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId).bSuccess);
	TestTrue(TEXT("adiciona fragmentos"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 3, 1, 0, FragId).bSuccess);
	TestTrue(TEXT("adiciona escudo"), Inv->TryAdd(TEXT("aoa.escudo.aco"), 1, 2, 0, ShieldId).bSuccess);

	// validacoes de abertura
	TestTrue(TEXT("sem sessao: ofertar falha"), Trade->AddMyItem(FragId, 1).Code == EAoaSecureTradeCode::NoSession);
	TestTrue(TEXT("parceiro vazio"), Trade->OpenTrade(TEXT("  "), 0, {}).Code == EAoaSecureTradeCode::InvalidPartner);
	TestTrue(TEXT("ouro negativo"), Trade->OpenTrade(TEXT("Bia"), -5, {}).Code == EAoaSecureTradeCode::InvalidOffer);
	TArray<FAoaSecurePartnerItem> BadOffer; BadOffer.Add(MakePartnerItem(TEXT("item.inexistente"), 1));
	TestTrue(TEXT("item invalido do parceiro"), Trade->OpenTrade(TEXT("Bia"), 10, BadOffer).Code == EAoaSecureTradeCode::InvalidOffer);
	BadOffer.Reset(); BadOffer.Add(MakePartnerItem(TEXT("aoa.escudo.aco"), 2));
	TestTrue(TEXT("nao empilhavel qty 2"), Trade->OpenTrade(TEXT("Bia"), 10, BadOffer).Code == EAoaSecureTradeCode::InvalidOffer);

	TArray<FAoaSecurePartnerItem> Holdings;
	Holdings.Add(MakePartnerItem(TEXT("aoa.frag.ardosia"), 2));
	Holdings.Add(MakePartnerItem(TEXT("aoa.escudo.aco"), 1));
	TestTrue(TEXT("abre troca"), Trade->OpenTrade(TEXT("Bia"), 40, Holdings).bSuccess);
	TestTrue(TEXT("segunda abertura recusada"), Trade->OpenTrade(TEXT("Bia"), 10, {}).Code == EAoaSecureTradeCode::SessionActive);
	TestTrue(TEXT("item nao possuido"), Trade->AddMyItem(FGuid::NewGuid(), 1).Code == EAoaSecureTradeCode::NotOwned);
	TestTrue(TEXT("quantidade acima da pilha"), Trade->AddMyItem(FragId, 4).Code == EAoaSecureTradeCode::InvalidQuantity);
	TestTrue(TEXT("oferta fragmentos x2"), Trade->AddMyItem(FragId, 2).bSuccess);
	TestTrue(TEXT("oferta duplicada"), Trade->AddMyItem(FragId, 1).Code == EAoaSecureTradeCode::DuplicateOffer);
	TestTrue(TEXT("oferta 20 ouro"), Trade->SetMyGold(20).bSuccess);
	TestTrue(TEXT("ouro acima do saldo"), Trade->SetMyGold(101).Code == EAoaSecureTradeCode::InsufficientGold);
	TestEqual(TEXT("saldo ofertado preservado em 20"), Trade->GetView().MyGold, int64(20));
	// oferta do parceiro: erros e alteracao reseta confirmacoes
	TestTrue(TEXT("parceiro sem ouro"), Trade->SetPartnerOffer(50, {}).Code == EAoaSecureTradeCode::PartnerInsufficientGold);
	TArray<FAoaSecurePartnerItem> BadPartner; BadPartner.Add(MakePartnerItem(TEXT("aoa.frag.ardosia"), 3));
	TestTrue(TEXT("parceiro sem itens"), Trade->SetPartnerOffer(0, BadPartner).Code == EAoaSecureTradeCode::PartnerItemUnavailable);
	TArray<FAoaSecurePartnerItem> PartnerOffer;
	PartnerOffer.Add(MakePartnerItem(TEXT("aoa.frag.ardosia"), 1));
	PartnerOffer.Add(MakePartnerItem(TEXT("aoa.escudo.aco"), 1));
	TestTrue(TEXT("oferta do parceiro ok"), Trade->SetPartnerOffer(15, PartnerOffer).bSuccess);
	TestTrue(TEXT("minha confirmacao"), Trade->ConfirmMyOffer().bSuccess);
	TestTrue(TEXT("meu lado confirmado"), Trade->GetView().bMyConfirmed && !Trade->GetView().bPartnerConfirmed);
	TestTrue(TEXT("alterar oferta reseta confirmacoes"), Trade->SetPartnerOffer(15, PartnerOffer).bSuccess);
	TestFalse(TEXT("confirmacoes resetadas"), Trade->GetView().bMyConfirmed || Trade->GetView().bPartnerConfirmed);
	TestTrue(TEXT("confirmo novamente"), Trade->ConfirmMyOffer().bSuccess);
	const FAoaSecureTradeResult Commit = Trade->ConfirmPartnerOffer();
	TestTrue(TEXT("commit ok"), Commit.bSuccess && Commit.bCommitted && Commit.OpId.IsValid());
	TestEqual(TEXT("ouro jogador 95 (100-20+15)"), Wallet->GetBalance(), int64(95));
	TestEqual(TEXT("ouro parceiro 45 (40-15+20)"), Trade->GetView().PartnerHoldingsGold, int64(45));
	TestEqual(TEXT("fragmentos jogador 2 (3-2+1)"), Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 2);
	TestEqual(TEXT("escudo jogador 2 (1 inicial + 1 recebido)"), Inv->CountTotalQuantity(TEXT("aoa.escudo.aco")), 2);
	TestEqual(TEXT("espada jogador 1"), Inv->CountTotalQuantity(TEXT("aoa.espada.aco")), 1);
	int32 PartnerFrag = 0; int32 PartnerShield = 0;
	for (const FAoaSecurePartnerItem& P : Trade->GetView().PartnerHoldings)
	{
		if (P.DefinitionId == FName(TEXT("aoa.frag.ardosia"))) { PartnerFrag += P.Quantity; }
		if (P.DefinitionId == FName(TEXT("aoa.escudo.aco"))) { PartnerShield += P.Quantity; }
	}
	TestEqual(TEXT("fragmentos parceiro 3 (2-1+2)"), PartnerFrag, 3);
	TestEqual(TEXT("escudo parceiro 0 (1-1)"), PartnerShield, 0);
	TestEqual(TEXT("conservacao total ouro"), Wallet->GetBalance() + Trade->GetView().PartnerHoldingsGold, int64(140));
	TestEqual(TEXT("conservacao total fragmentos"), Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")) + PartnerFrag, 5);
	TestEqual(TEXT("conservacao total escudos"), Inv->CountTotalQuantity(TEXT("aoa.escudo.aco")) + PartnerShield, 2);
	TestTrue(TEXT("sessao encerrada apos commit"), !Trade->IsOpen() && Trade->GetState() == EAoaSecureTradeState::None);
	TestEqual(TEXT("historico 1"), Trade->GetHistory().Num(), 1);

	// replay idempotente com o mesmo OpId: nao muta nada
	const int64 GoldBefore = Wallet->GetBalance();
	const int32 FragBefore = Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia"));
	const FAoaSecureTradeResult Replay = Trade->ConfirmPartnerOffer(Commit.OpId);
	TestTrue(TEXT("replay retorna mesmo sucesso"), Replay.bSuccess && Replay.bCommitted && Replay.OpId == Commit.OpId);
	TestEqual(TEXT("replay nao altera ouro"), Wallet->GetBalance(), GoldBefore);
	TestEqual(TEXT("replay nao altera itens"), Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")), FragBefore);
	TestEqual(TEXT("replay nao cria historico"), Trade->GetHistory().Num(), 1);
	TestTrue(TEXT("replay por ConfirmMyOffer tambem ok"), Trade->ConfirmMyOffer(Commit.OpId).bSuccess);

	// segunda troca: espada por 30 ouro (item por dinheiro)
	TArray<FAoaSecurePartnerItem> Holdings2; Holdings2.Add(MakePartnerItem(TEXT("aoa.frag.ardosia"), 0)); // invalido? qty 0 -> rejeitado
	TestTrue(TEXT("holding qty 0 rejeitado"), Trade->OpenTrade(TEXT("Cael"), 30, Holdings2).Code == EAoaSecureTradeCode::InvalidOffer);
	TestTrue(TEXT("abre troca 2"), Trade->OpenTrade(TEXT("Cael"), 30, {}).bSuccess);
	TestTrue(TEXT("oferece espada"), Trade->AddMyItem(SwordId, 1).bSuccess);
	TestTrue(TEXT("parceiro oferece 30 ouro"), Trade->SetPartnerOffer(30, {}).bSuccess);
	TestTrue(TEXT("confirma jogador"), Trade->ConfirmMyOffer().bSuccess);
	const FAoaSecureTradeResult Commit2 = Trade->ConfirmPartnerOffer();
	TestTrue(TEXT("commit 2 ok"), Commit2.bSuccess && Commit2.bCommitted);
	TestEqual(TEXT("ouro +30 (95+30=125)"), Wallet->GetBalance(), int64(125));
	TestEqual(TEXT("parceiro ficou com 0 ouro"), Trade->GetView().PartnerHoldingsGold, int64(0));
	TestEqual(TEXT("espada saiu do jogador"), Inv->CountTotalQuantity(TEXT("aoa.espada.aco")), 0);
	int32 PartnerSword = 0; for (const FAoaSecurePartnerItem& P : Trade->GetView().PartnerHoldings) { if (P.DefinitionId == FName(TEXT("aoa.espada.aco"))) { PartnerSword += P.Quantity; } }
	TestEqual(TEXT("espada foi para o parceiro"), PartnerSword, 1);
	TestEqual(TEXT("conservacao ouro total 2"), Wallet->GetBalance() + Trade->GetView().PartnerHoldingsGold, int64(125));
	TestEqual(TEXT("historico 2"), Trade->GetHistory().Num(), 2);
	EndU10World(World);
	return true;
}

// U10-08: falhas atomicas (inventario cheio, item removido, morto), rollback e cancelamento
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10TradeFail, "AgeOfAether.U10.Trade_FalhasAtomicasRollback",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10TradeFail::RunTest(const FString&)
{
	UWorld* World = MakeU10World(TEXT("AoaU10TradeFailWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	UAoaTradeComponent* Trade = Char ? Char->GetTrade() : nullptr;
	if (!Char || !Trade) { EndU10World(World); return false; }
	UAoaInventoryComponent* Inv = Char->GetInventory();
	UAoaWalletComponent* Wallet = Char->GetWallet();
	Wallet->GrantInitial(50);
	// inventario lotado com 64 fragmentos (1x1): sem espaco para receber escudo 2x2
	FillInventoryFull(Inv);
	TestEqual(TEXT("64 itens no inventario"), Inv->GetInstanceCount(), 64);
	const int32 FragBefore = TotalFrag(Inv);
	const int32 InvRevBefore = Inv->GetRevision();
	const int32 WalletRevBefore = Wallet->GetRevision();

	TArray<FAoaSecurePartnerItem> Holdings; Holdings.Add(MakePartnerItem(TEXT("aoa.escudo.aco"), 1));
	TestTrue(TEXT("abre troca (parceiro 30 ouro + escudo)"), Trade->OpenTrade(TEXT("Bia"), 30, Holdings).bSuccess);
	// jogador oferece 10 ouro; parceiro oferece 20 ouro + escudo
	TArray<FAoaSecurePartnerItem> POffer; POffer.Add(MakePartnerItem(TEXT("aoa.escudo.aco"), 1));
	TestTrue(TEXT("oferta parceiro"), Trade->SetPartnerOffer(20, POffer).bSuccess);
	TestTrue(TEXT("oferta jogador 10 ouro"), Trade->SetMyGold(10).bSuccess);
	TestTrue(TEXT("confirma jogador"), Trade->ConfirmMyOffer().bSuccess);
	const FAoaSecureTradeResult Fail = Trade->ConfirmPartnerOffer();
	TestTrue(TEXT("commit falha por inventario cheio"), !Fail.bSuccess && !Fail.bCommitted && Fail.Code == EAoaSecureTradeCode::InventoryFull);
	TestEqual(TEXT("rollback: ouro identico"), Wallet->GetBalance(), int64(50));
	TestEqual(TEXT("rollback: revisao da carteira identica"), Wallet->GetRevision(), WalletRevBefore);
	TestEqual(TEXT("rollback: inventario identico (qtd)"), TotalFrag(Inv), FragBefore);
	TestEqual(TEXT("rollback: inventario identico (instancias/revisao)"), Inv->GetInstanceCount(), 64);
	TestEqual(TEXT("rollback: revisao do inventario identica"), Inv->GetRevision(), InvRevBefore);
	TestEqual(TEXT("rollback: escudo segue com parceiro"), Trade->GetView().PartnerHoldings.Num(), 1);
	TestEqual(TEXT("rollback: ouro do parceiro intacto (30)"), Trade->GetView().PartnerHoldingsGold, int64(30));
	TestTrue(TEXT("sessao continua aberta"), Trade->IsOpen());
	TestFalse(TEXT("confirmacoes resetadas apos falha"), Trade->GetView().bMyConfirmed || Trade->GetView().bPartnerConfirmed);

	// cancelar sem transferencias
	TestTrue(TEXT("cancela troca"), Trade->CancelTrade().bSuccess);
	TestFalse(TEXT("sessao fechada"), Trade->IsOpen());
	TestEqual(TEXT("cancelar nao altera ouro"), Wallet->GetBalance(), int64(50));
	TestEqual(TEXT("cancelar nao altera inventario"), TotalFrag(Inv), FragBefore);
	TestTrue(TEXT("cancelar de novo = NoSession"), Trade->CancelTrade().Code == EAoaSecureTradeCode::NoSession);

	// item removido do inventario apos confirmacao: commit falha InventoryChanged sem mutacao
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	const FGuid FirstId = Snap.Items.Num() > 0 ? Snap.Items[0].InstanceId : FGuid();
	TestTrue(TEXT("abre troca 2"), Trade->OpenTrade(TEXT("Cael"), 10, {}).bSuccess);
	TestTrue(TEXT("oferece 1 fragmento"), Trade->AddMyItem(FirstId, 1).bSuccess);
	TestTrue(TEXT("confirma jogador"), Trade->ConfirmMyOffer().bSuccess);
	TestTrue(TEXT("remove item ofertado externamente"), Inv->TryRemove(FirstId, 1).bSuccess);
	const int32 FragNow = TotalFrag(Inv);
	const int32 InstNow = Inv->GetInstanceCount();
	const int32 RevNow = Inv->GetRevision();
	const FAoaSecureTradeResult Fail2 = Trade->ConfirmPartnerOffer();
	TestTrue(TEXT("commit falha InventoryChanged"), !Fail2.bSuccess && Fail2.Code == EAoaSecureTradeCode::InventoryChanged);
	TestEqual(TEXT("sem mutacao adicional: ouro"), Wallet->GetBalance(), int64(50));
	TestEqual(TEXT("sem mutacao adicional: itens"), TotalFrag(Inv), FragNow);
	TestEqual(TEXT("sem mutacao adicional: instancias"), Inv->GetInstanceCount(), InstNow);
	TestEqual(TEXT("sem mutacao adicional: revisao"), Inv->GetRevision(), RevNow);
	TestEqual(TEXT("parceiro intacto"), Trade->GetView().PartnerHoldingsGold, int64(10));
	TestTrue(TEXT("cancela troca 2"), Trade->CancelTrade().bSuccess);

	// morto nao abre/confirma; apos respawn volta a funcionar
	Char->GetAttributes()->ApplyIncomingDamage(10000);
	TestTrue(TEXT("morto nao abre troca"), Trade->OpenTrade(TEXT("Bia"), 10, {}).Code == EAoaSecureTradeCode::PlayerDead);
	Char->RespawnPlayer();
	TestTrue(TEXT("vivo abre troca"), Trade->OpenTrade(TEXT("Bia"), 10, {}).bSuccess);
	TestTrue(TEXT("cancela"), Trade->CancelTrade().bSuccess);
	TestTrue(TEXT("confirmar sem sessao"), Trade->ConfirmMyOffer().Code == EAoaSecureTradeCode::NoSession);
	EndU10World(World);
	return true;
}

// U10-09: modelos do HUD (evento/social) e widgets U10 (construcao, limites, handlers e feedback)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU10Ui, "AgeOfAether.U10.UI_WidgetsHudModelo",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU10Ui::RunTest(const FString&)
{
	// modelos puros do HUD
	const FString EvActive = FAoaHudModel::FormatEvent(TEXT("Invasao"), true, true, 2, 5, 65.2);
	TestTrue(TEXT("HUD evento ativo"), EvActive.Contains(TEXT("ATIVO 01:06")) && EvActive.Contains(TEXT("2/5")) && EvActive.Contains(TEXT("INSCRITO")));
	const FString EvSched = FAoaHudModel::FormatEvent(TEXT("Cacada"), false, false, 0, 3, 30.0);
	TestTrue(TEXT("HUD evento agendado"), EvSched.Contains(TEXT("AGENDADO 00:30")));
	TestTrue(TEXT("HUD sem evento"), FAoaHudModel::FormatEvent(FString(), false, false, 0, 0, 0.0).Contains(TEXT("nenhum evento")));
	TestTrue(TEXT("HUD social"), FAoaHudModel::FormatSocial(2, TEXT("Lobos"), 3).Contains(TEXT("GRUPO 2/5")) && FAoaHudModel::FormatSocial(2, TEXT("Lobos"), 3).Contains(TEXT("GUILDA Lobos")) && FAoaHudModel::FormatSocial(2, TEXT("Lobos"), 3).Contains(TEXT("CHAT 3")));
	TestTrue(TEXT("HUD social vazio"), FAoaHudModel::FormatSocial(0, FString(), 0).Contains(TEXT("nenhum")));

	UWorld* World = MakeU10World(TEXT("AoaU10UiWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU10Char(World);
	if (!Char) { EndU10World(World); return false; }
	Char->GetSocial()->SystemMessage(TEXT("teste UI"), 1.0);

	// Event widget
	UAoaEventWidget* EvW = CreateWidget<UAoaEventWidget>(World, UAoaEventWidget::StaticClass());
	TestNotNull(TEXT("event widget criado"), EvW);
	if (EvW)
	{
		EvW->SetContext(Char);
		TestTrue(TEXT("event widget construido"), EvW->IsBuilt());
		FString Viol;
		TestTrue(TEXT("event widget layout dentro dos limites"), EvW->VerifyLayoutWithinBounds(Viol));
		if (!Viol.IsEmpty()) { AddInfo(Viol); }
		EvW->RefreshFromModel();
		EvW->OnEnterRow0(); // sem evento ativo no relogio 0 -> erro tratado no dominio
		TestTrue(TEXT("event widget feedback de falha legivel"), EvW->GetFeedbackText().StartsWith(TEXT("Falha:")));
		bool bClosed = false; EvW->OnCloseRequested.AddLambda([&bClosed]() { bClosed = true; });
		EvW->OnCloseClicked();
		TestTrue(TEXT("event widget fechar dispara delegate"), bClosed);
	}

	// Social widget
	UAoaSocialWidget* SoW = CreateWidget<UAoaSocialWidget>(World, UAoaSocialWidget::StaticClass());
	TestNotNull(TEXT("social widget criado"), SoW);
	if (SoW)
	{
		SoW->SetContext(Char);
		TestTrue(TEXT("social widget construido"), SoW->IsBuilt());
		FString Viol;
		TestTrue(TEXT("social widget layout dentro dos limites"), SoW->VerifyLayoutWithinBounds(Viol));
		if (!Viol.IsEmpty()) { AddInfo(Viol); }
		SoW->OnCreateParty();
		TestTrue(TEXT("social widget cria grupo"), SoW->GetFeedbackText().StartsWith(TEXT("OK:")) && Char->GetSocial()->GetPartyMembers().Num() == 1);
		SoW->OnInviteBia();
		TestTrue(TEXT("social widget convida Bia"), Char->GetSocial()->GetPartyMembers().Num() == 2);
		SoW->OnCreateGuild();
		SoW->OnInviteCael();
		TestTrue(TEXT("social widget guilda com Cael"), Char->GetSocial()->GetGuildMembers().Num() == 2);
		SoW->OnAddFriend();
		TestTrue(TEXT("social widget amigo"), Char->GetSocial()->IsFriend(TEXT("Bia")));
		SoW->OnAddFriend();
		TestTrue(TEXT("social widget duplicado mostra falha"), SoW->GetFeedbackText().StartsWith(TEXT("Falha:")));
		SoW->OnCycleChannel();
		TestTrue(TEXT("canal cicla para grupo"), SoW->GetCurrentChannel() == EAoaChatChannel::Party);
		SoW->RefreshFromModel();
		bool bClosed = false; SoW->OnCloseRequested.AddLambda([&bClosed]() { bClosed = true; });
		SoW->OnCloseClicked();
		TestTrue(TEXT("social widget fechar dispara delegate"), bClosed);
	}

	// Trade widget
	UAoaTradeWidget* TrW = CreateWidget<UAoaTradeWidget>(World, UAoaTradeWidget::StaticClass());
	TestNotNull(TEXT("trade widget criado"), TrW);
	if (TrW)
	{
		TrW->SetContext(Char);
		TestTrue(TEXT("trade widget construido"), TrW->IsBuilt());
		FString Viol;
		TestTrue(TEXT("trade widget layout dentro dos limites"), TrW->VerifyLayoutWithinBounds(Viol));
		if (!Viol.IsEmpty()) { AddInfo(Viol); }
		TrW->OnOfferItem(); // sem sessao -> falha legivel
		TestTrue(TEXT("trade widget sem sessao feedback falha"), TrW->GetFeedbackText().StartsWith(TEXT("Falha:")));
		Char->GetWallet()->GrantInitial(40);
		FGuid FragId;
		Char->GetInventory()->TryAdd(TEXT("aoa.frag.ardosia"), 2, 0, 0, FragId);
		TArray<FAoaSecurePartnerItem> Holdings; Holdings.Add(MakePartnerItem(TEXT("aoa.frag.ardosia"), 1));
		TestTrue(TEXT("abre troca para widget"), Char->GetTrade()->OpenTrade(TEXT("Bia"), 20, Holdings).bSuccess);
		TArray<FAoaSecurePartnerItem> Offer; Offer.Add(MakePartnerItem(TEXT("aoa.frag.ardosia"), 1));
		Char->GetTrade()->SetPartnerOffer(10, Offer);
		TrW->RefreshFromModel();
		TrW->OnOfferItem();
		TestTrue(TEXT("trade widget oferece item"), TrW->GetFeedbackText().StartsWith(TEXT("OK:")) && Char->GetTrade()->GetView().MyItems.Num() == 1);
		TrW->OnOfferGold();
		TestTrue(TEXT("trade widget oferece ouro (limitado ao saldo 40)"), Char->GetTrade()->GetView().MyGold == 40);
		TrW->OnClearOffer();
		TestTrue(TEXT("trade widget limpa oferta"), Char->GetTrade()->GetView().MyItems.Num() == 0 && Char->GetTrade()->GetView().MyGold == 0);
		TrW->OnOfferItem();
		TrW->OnConfirmMine();
		const FAoaSecureTradeResult R = Char->GetTrade()->ConfirmPartnerOffer();
		TestTrue(TEXT("troca pelo dominio ok"), R.bSuccess && R.bCommitted);
		TrW->RefreshFromModel();
		bool bClosed = false; TrW->OnCloseRequested.AddLambda([&bClosed]() { bClosed = true; });
		TrW->OnCloseClicked();
		TestTrue(TEXT("trade widget fechar dispara delegate"), bClosed);
	}
	EndU10World(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
