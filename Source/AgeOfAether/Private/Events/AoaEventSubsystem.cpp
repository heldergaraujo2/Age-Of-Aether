#include "Events/AoaEventSubsystem.h"
#include "Events/AoaEventInstanceLibrary.h"
#include "Progression/AoaBalanceLibrary.h"
#include "Character/AoaCharacter.h"
#include "Social/AoaSocialComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "World/AoaMonsterDefinition.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Combat/AoaAttributeComponent.h"
#include "Engine/World.h"
#include "Tickable.h"
#include "Stats/Stats.h"

void UAoaEventSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ResetCatalogToDefaults();
}

void UAoaEventSubsystem::Deinitialize()
{
	Definitions.Empty();
	States.Empty();
	Leaderboard.Empty();
	Cooldowns.Empty();
	PendingRewards.Empty();
	ForcedStartTimes.Empty();
	ForcedEndTimes.Empty();
	Participant.Reset();
	Super::Deinitialize();
}

void UAoaEventSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UpdateSchedule();
}

TStatId UAoaEventSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaEventSubsystem, STATGROUP_Tickables);
}

double UAoaEventSubsystem::GetNowSeconds() const
{
	if (DebugTimeOverride >= 0.0) { return DebugTimeOverride; }
	const UWorld* World = GetWorld();
	return World ? static_cast<double>(World->GetTimeSeconds()) : 0.0;
}

void UAoaEventSubsystem::ResetCatalogToDefaults()
{
	Definitions.Empty();
	States.Empty();
	Leaderboard.Empty();
	Cooldowns.Empty();
	PendingRewards.Empty();
	ForcedStartTimes.Empty();
	ForcedEndTimes.Empty();
	Participant.Reset();
	bScheduleDirty = true;

	FAoaEventDefinition Invasion;
	Invasion.EventId = TEXT("event.invasion.lorencia");
	Invasion.DisplayName = TEXT("Invasao de Lorencia");
	Invasion.Description = TEXT("Derrote 5 monstros durante a invasao para receber a recompensa.");
	Invasion.FirstStartSeconds = 45.f;
	Invasion.DurationSeconds = 180.f;
	Invasion.RepeatIntervalSeconds = 600.f;
	Invasion.MinLevel = 1;
	Invasion.ObjectiveKills = 5;
	Invasion.RewardGold = 150;
	Invasion.RewardItemId = TEXT("aoa.frasco.resina");
	Invasion.RewardItemQty = 1;
	Invasion.CooldownSeconds = 120.f;
	RegisterEvent(Invasion);

	FAoaEventDefinition Hunt;
	Hunt.EventId = TEXT("event.hunt.crepusculo");
	Hunt.DisplayName = TEXT("Cacada ao Crepusculo");
	Hunt.Description = TEXT("Derrote 3 monstros na cacada agendada.");
	Hunt.FirstStartSeconds = 300.f;
	Hunt.DurationSeconds = 240.f;
	Hunt.RepeatIntervalSeconds = 900.f;
	Hunt.MinLevel = 1;
	Hunt.ObjectiveKills = 3;
	Hunt.RewardGold = 220;
	Hunt.RewardItemId = TEXT("aoa.reliquia.monstro");
	Hunt.RewardItemQty = 1;
	Hunt.CooldownSeconds = 180.f;
	RegisterEvent(Hunt);

	UpdateSchedule();
}

int32 UAoaEventSubsystem::RegisterWorldEventInstances()
{
	int32 Added = 0;
	int32 Index = 0;
	for (const FAoaEventInstanceDef& Inst : UAoaEventInstanceLibrary::GetInstances())
	{
		const int32 MidLevel = FMath::Clamp((Inst.MinLevel + Inst.MaxLevel) / 2, 1, UAoaBalanceLibrary::AoAMaxLevel);
		const int32 Band = UAoaBalanceLibrary::BandForLevel(MidLevel);
		FAoaEventDefinition Def;
		Def.EventId = Inst.InstanceId;
		Def.DisplayName = Inst.DisplayName;
		Def.Description = FString::Printf(TEXT("%s | Nv.%d-%d | %s | %s"), *Inst.Biome, Inst.MinLevel, Inst.MaxLevel, *Inst.RewardNote, *Inst.AccessNote);
		Def.bEnabled = true;
		Def.FirstStartSeconds = 120.f + Index * 15.f;
		Def.DurationSeconds = 600.f;
		Def.RepeatIntervalSeconds = 1800.f;
		Def.MinLevel = Inst.MinLevel;
		Def.ObjectiveKills = 5 + Band;
		Def.RewardGold = 200 * Band;
		TArray<FName> GradeIds;
		UAoaBalanceLibrary::GradeItemIds(Band, GradeIds);
		Def.RewardItemId = GradeIds.Num() > 0 ? GradeIds[0] : NAME_None;
		Def.RewardItemQty = GradeIds.Num() > 0 ? 1 : 0;
		Def.CooldownSeconds = 300.f;
		if (RegisterEvent(Def)) { ++Added; }
		++Index;
	}
	if (Added > 0) { UpdateSchedule(); }
	return Added;
}

void UAoaEventSubsystem::DisableLegacyDefaultEvents()
{
	for (FAoaEventDefinition& D : Definitions)
	{
		if (D.EventId == FName(TEXT("event.invasion.lorencia")) || D.EventId == FName(TEXT("event.hunt.crepusculo")))
		{
			D.bEnabled = false;
		}
	}
	bScheduleDirty = true;
	UpdateSchedule();
}

bool UAoaEventSubsystem::ForceActivateEvent(FName EventId, float DurationSeconds, FString& OutError)
{
	OutError.Empty();
	UpdateSchedule();
	const FAoaEventDefinition* Def = FindDefinition(EventId);
	FAoaEventState* State = FindState(EventId);
	if (!Def || !State)
	{
		OutError = FString::Printf(TEXT("evento/instancia %s nao registrado"), *EventId.ToString());
		return false;
	}
	const double Now = GetNowSeconds();
	const double Dur = FMath::Max(1.0, static_cast<double>(DurationSeconds));
	ForcedStartTimes.Add(EventId, Now);
	ForcedEndTimes.Add(EventId, Now + Dur);
	ResetOccurrenceState(*State);
	if (IsValid(Participant.Get())) { Participant.Reset(); }
	State->Phase = EAoaEventPhase::Active;
	State->StartTime = Now;
	State->EndTime = Now + Dur;
	State->CooldownUntil = -1.0;
	BroadcastChanged();
	return true;
}

FAoaEventActionResult UAoaEventSubsystem::StartInstanceNow(AAoaCharacter* Player, FName EventId, float DurationSeconds)
{
	FString Why;
	if (!ForceActivateEvent(EventId, DurationSeconds, Why))
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::InvalidEvent, Why);
		return LastResult;
	}
	return TryEnterEvent(Player, EventId);
}

void UAoaEventSubsystem::ClearEvents()
{
	Definitions.Empty();
	States.Empty();
	Leaderboard.Empty();
	Cooldowns.Empty();
	PendingRewards.Empty();
	ForcedStartTimes.Empty();
	ForcedEndTimes.Empty();
	Participant.Reset();
	bScheduleDirty = true;
	BroadcastChanged();
}

int32 UAoaEventSubsystem::ComputeOccurrence(const FAoaEventDefinition& Def, double Now, EAoaEventPhase& OutPhase, double& OutStart, double& OutEnd) const
{
	const double First = FMath::Max(0.0, static_cast<double>(Def.FirstStartSeconds));
	const double Dur = FMath::Max(0.1, static_cast<double>(Def.DurationSeconds));
	const double Repeat = static_cast<double>(Def.RepeatIntervalSeconds);
	if (!Def.bEnabled || Now < First)
	{
		OutPhase = EAoaEventPhase::Scheduled;
		OutStart = First;
		OutEnd = First + Dur;
		return 0;
	}
	if (Repeat <= 0.0)
	{
		OutStart = First;
		OutEnd = First + Dur;
		OutPhase = (Now < OutEnd) ? EAoaEventPhase::Active : EAoaEventPhase::Ended;
		return 0;
	}
	const int32 K = FMath::FloorToInt((Now - First) / Repeat);
	const double Start = First + K * Repeat;
	const double End = Start + Dur;
	if (Now < End)
	{
		OutPhase = EAoaEventPhase::Active;
		OutStart = Start;
		OutEnd = End;
		return K;
	}
	OutPhase = EAoaEventPhase::Scheduled;
	OutStart = First + (K + 1) * Repeat;
	OutEnd = OutStart + Dur;
	return K + 1;
}

bool UAoaEventSubsystem::RegisterEvent(const FAoaEventDefinition& Def)
{
	if (Def.EventId.IsNone()) { return false; }
	for (const FAoaEventDefinition& E : Definitions) { if (E.EventId == Def.EventId) { return false; } }
	if (Def.DurationSeconds <= 0.f || Def.FirstStartSeconds < 0.f || Def.ObjectiveKills < 1) { return false; }
	if (Def.RepeatIntervalSeconds < 0.f) { return false; }
	if (Def.RepeatIntervalSeconds > 0.f && Def.RepeatIntervalSeconds < Def.DurationSeconds) { return false; }
	if (Def.RewardGold < 0) { return false; }
	if (Def.RewardItemQty > 0 && Def.RewardItemId.IsNone()) { return false; }
	if (Def.RewardItemId.IsNone() && Def.RewardItemQty != 0) { return false; }
	if (Def.RewardItemQty < 0) { return false; }
	if (Def.CooldownSeconds < 0.f) { return false; }

	FAoaEventDefinition Copy = Def;
	if (Copy.DisplayName.IsEmpty()) { Copy.DisplayName = Copy.EventId.ToString(); }
	Definitions.Add(Copy);

	FAoaEventState State;
	State.EventId = Copy.EventId;
	EAoaEventPhase Phase; double Start; double End;
	const int32 Occ = ComputeOccurrence(Copy, GetNowSeconds(), Phase, Start, End);
	State.Phase = Phase; State.Occurrence = Occ; State.StartTime = Start; State.EndTime = End;
	States.Add(State);
	bScheduleDirty = true;
	BroadcastChanged();
	return true;
}

const FAoaEventDefinition* UAoaEventSubsystem::FindDefinition(FName EventId) const
{
	for (const FAoaEventDefinition& D : Definitions) { if (D.EventId == EventId) { return &D; } }
	return nullptr;
}

FAoaEventState* UAoaEventSubsystem::FindState(FName EventId)
{
	for (FAoaEventState& S : States) { if (S.EventId == EventId) { return &S; } }
	return nullptr;
}

const FAoaEventState* UAoaEventSubsystem::FindState(FName EventId) const
{
	for (const FAoaEventState& S : States) { if (S.EventId == EventId) { return &S; } }
	return nullptr;
}

FAoaEventState* UAoaEventSubsystem::FindActiveState()
{
	for (FAoaEventState& S : States)
	{
		if (S.Phase == EAoaEventPhase::Active) { return &S; }
	}
	return nullptr;
}

const FAoaEventDefinition* UAoaEventSubsystem::FindActiveDefinition(FAoaEventState** OutState)
{
	UpdateSchedule();
	FAoaEventState* Active = FindActiveState();
	if (!Active) { return nullptr; }
	const FAoaEventDefinition* Def = FindDefinition(Active->EventId);
	if (OutState) { *OutState = Active; }
	return Def;
}

void UAoaEventSubsystem::ResetOccurrenceState(FAoaEventState& State)
{
	State.bParticipant = false;
	State.bCompleted = false;
	State.bFailed = false;
	State.bWasLeft = false;
	State.bRewardGranted = false;
	State.bRewardPending = false;
	State.Kills = 0;
	State.Score = 0;
	State.EnteredAt = -1.0;
	State.ResultDetail.Empty();
}

void UAoaEventSubsystem::UpdateSchedule()
{
	const double Now = GetNowSeconds();
	bool bChanged = bScheduleDirty;
	bScheduleDirty = false;
	for (int32 i = 0; i < Definitions.Num() && i < States.Num(); ++i)
	{
		const FAoaEventDefinition& Def = Definitions[i];
		FAoaEventState& State = States[i];
		EAoaEventPhase NewPhase; double NewStart; double NewEnd;
		const int32 NewOcc = ComputeOccurrence(Def, Now, NewPhase, NewStart, NewEnd);
		const double* FStart = ForcedStartTimes.Find(Def.EventId);
		const double* FEnd = ForcedEndTimes.Find(Def.EventId);
		if (FStart && FEnd && Now >= *FStart && Now < *FEnd)
		{
			NewPhase = EAoaEventPhase::Active;
			NewStart = *FStart;
			NewEnd = *FEnd;
		}
		const EAoaEventPhase OldPhase = State.Phase;
		const int32 OldOcc = State.Occurrence;
		const bool bWasActiveOcc = (OldPhase == EAoaEventPhase::Active && OldOcc == NewOcc && NewPhase == EAoaEventPhase::Active);
		const bool bNewActiveOcc = (NewPhase == EAoaEventPhase::Active && !bWasActiveOcc);

		if (OldPhase == EAoaEventPhase::Active && !(NewPhase == EAoaEventPhase::Active && NewOcc == OldOcc))
		{
			// Fim da ocorrencia ativa: participante que nao concluiu falha por tempo esgotado.
			if (State.bParticipant && !State.bCompleted && !State.bFailed)
			{
				FailActiveEvent(State, Def, Participant.Get(), TEXT("Tempo esgotado"));
			}
			bChanged = true;
		}
		if (bNewActiveOcc)
		{
			ResetOccurrenceState(State);
			if (IsValid(Participant.Get())) { Participant.Reset(); }
			bChanged = true;
		}
		else if (!bWasActiveOcc && (State.Occurrence != NewOcc || State.Phase != NewPhase || State.StartTime != NewStart || State.EndTime != NewEnd))
		{
			bChanged = true;
		}

		State.Phase = NewPhase;
		State.Occurrence = NewOcc;
		State.StartTime = NewStart;
		State.EndTime = NewEnd;
		const double* Cd = Cooldowns.Find(Def.EventId);
		State.CooldownUntil = (Cd && *Cd > Now) ? *Cd : -1.0;
	}
	if (bChanged) { BroadcastChanged(); }
}

TArray<FAoaEventState> UAoaEventSubsystem::GetEventStates()
{
	UpdateSchedule();
	return States;
}

bool UAoaEventSubsystem::GetEventState(FName EventId, FAoaEventState& OutState)
{
	UpdateSchedule();
	if (const FAoaEventState* S = FindState(EventId)) { OutState = *S; return true; }
	return false;
}

bool UAoaEventSubsystem::GetActiveEvent(FAoaEventState& OutState)
{
	UpdateSchedule();
	if (const FAoaEventState* S = FindActiveState()) { OutState = *S; return true; }
	return false;
}

bool UAoaEventSubsystem::HasActiveEvent()
{
	UpdateSchedule();
	return FindActiveState() != nullptr;
}

double UAoaEventSubsystem::GetCooldownRemaining(FName EventId) const
{
	const double* Cd = Cooldowns.Find(EventId);
	if (!Cd) { return 0.0; }
	return FMath::Max(0.0, *Cd - GetNowSeconds());
}

FAoaEventActionResult UAoaEventSubsystem::TryEnterEvent(AAoaCharacter* Player, FName EventId)
{
	UpdateSchedule();
	FAoaEventState* State = nullptr;
	const FAoaEventDefinition* Def = nullptr;
	if (EventId.IsNone())
	{
		State = FindActiveState();
		if (!State) { LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::NotActive, TEXT("Nenhum evento ativo na agenda")); return LastResult; }
		Def = FindDefinition(State->EventId);
	}
	else
	{
		State = FindState(EventId);
		Def = FindDefinition(EventId);
	}
	if (!State || !Def || !Def->bEnabled)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::InvalidEvent, TEXT("Evento nao encontrado"));
		return LastResult;
	}
	if (State->Phase != EAoaEventPhase::Active)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::NotActive, FString::Printf(TEXT("%s nao esta ativo no momento"), *Def->DisplayName));
		return LastResult;
	}
	if (!Player || Player->IsPlayerDead() || (Player->GetAttributes() && !Player->GetAttributes()->IsAlive()))
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::PlayerDead, TEXT("Jogador morto nao pode se inscrever"));
		return LastResult;
	}
	if (Player->GetCharacterLevel() < Def->MinLevel)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::LevelTooLow, FString::Printf(TEXT("Nivel minimo %d"), Def->MinLevel));
		return LastResult;
	}
	const double CooldownRemaining = GetCooldownRemaining(Def->EventId);
	if (CooldownRemaining > 0.001)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::OnCooldown, FString::Printf(TEXT("Aguarde %.1fs de cooldown"), CooldownRemaining));
		return LastResult;
	}
	if (State->bParticipant)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::AlreadyEntered, TEXT("Voce ja esta inscrito neste evento"));
		return LastResult;
	}
	if (State->bCompleted || State->bFailed)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::EventEnded, TEXT("Sua participacao neste evento ja foi encerrada"));
		return LastResult;
	}
	if (State->bWasLeft)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::LeftEvent, TEXT("Voce saiu deste evento nesta ocorrencia"));
		return LastResult;
	}
	if (State->bRewardPending)
	{
		// Participacao anterior ainda com recompensa pendente: nao bloqueia nova tentativa apos cooldown.
	}

	State->bParticipant = true;
	State->bWasLeft = false;
	State->bCompleted = false;
	State->bFailed = false;
	State->bRewardGranted = false;
	State->bRewardPending = false;
	State->Kills = 0;
	State->Score = 0;
	State->EnteredAt = GetNowSeconds();
	State->ResultDetail.Empty();
	Participant = Player;
	LastResult = FAoaEventActionResult::MakeOk(FString::Printf(TEXT("Inscrito em %s (objetivo: %d abates)"), *Def->DisplayName, Def->ObjectiveKills));
	PostSystem(Player, FString::Printf(TEXT("Evento %s iniciado para voce: %d abates ate %.0fs."), *Def->DisplayName, Def->ObjectiveKills, FMath::Max(0.0, State->EndTime - GetNowSeconds())));
	BroadcastChanged();
	return LastResult;
}

FAoaEventActionResult UAoaEventSubsystem::TryLeaveEvent(AAoaCharacter* Player, FName EventId)
{
	UpdateSchedule();
	FAoaEventState* State = EventId.IsNone() ? FindActiveState() : FindState(EventId);
	const FAoaEventDefinition* Def = State ? FindDefinition(State->EventId) : nullptr;
	if (!State || !Def)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::InvalidEvent, TEXT("Evento nao encontrado"));
		return LastResult;
	}
	if (!State->bParticipant || Participant.Get() != Player)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::NotEntered, TEXT("Voce nao esta participando deste evento"));
		return LastResult;
	}
	State->bParticipant = false;
	State->bWasLeft = true;
	State->ResultDetail = TEXT("Participante saiu do evento");
	Participant.Reset();
	LastResult = FAoaEventActionResult::MakeOk(FString::Printf(TEXT("Voce saiu de %s sem recompensa"), *Def->DisplayName));
	PostSystem(Player, FString::Printf(TEXT("Voce saiu do evento %s."), *Def->DisplayName));
	BroadcastChanged();
	return LastResult;
}

void UAoaEventSubsystem::NotifyEnemyKilled(AAoaCharacter* Player, AAoaEnemyActor* Enemy)
{
	if (!Player || !Enemy) { return; }
	UpdateSchedule();
	for (int32 i = 0; i < States.Num() && i < Definitions.Num(); ++i)
	{
		FAoaEventState& State = States[i];
		const FAoaEventDefinition& Def = Definitions[i];
		if (State.Phase != EAoaEventPhase::Active || !State.bParticipant || State.bCompleted || State.bFailed) { continue; }
		if (Participant.Get() != Player) { continue; }
		if (!Def.TargetMonsterId.IsNone())
		{
			const UAoaMonsterDefinition* MD = Enemy->GetMonsterDefinition();
			const FName EnemyId = MD ? MD->MonsterId : FName(TEXT("monster06"));
			if (EnemyId != Def.TargetMonsterId) { continue; }
		}
		++State.Kills;
		State.Score += GetScorePerKill();
		PostSystem(Player, FString::Printf(TEXT("Evento %s: %d/%d abates"), *Def.DisplayName, State.Kills, Def.ObjectiveKills));
		if (State.Kills >= Def.ObjectiveKills)
		{
			CompleteActiveEvent(State, Def, Player, TEXT("Objetivo cumprido"));
		}
		else
		{
			BroadcastChanged();
		}
		return;
	}
}

void UAoaEventSubsystem::CompleteActiveEvent(FAoaEventState& State, const FAoaEventDefinition& Def, AAoaCharacter* Player, const FString& Reason)
{
	const double Now = GetNowSeconds();
	State.bCompleted = true;
	State.bFailed = false;
	State.ResultDetail = Reason;
	State.bParticipant = false;
	State.CooldownUntil = Now + Def.CooldownSeconds;
	Cooldowns.FindOrAdd(Def.EventId) = State.CooldownUntil;
	Participant.Reset();

	RecordLeaderboard(Def.EventId, Player ? Player->GetSocial()->GetPlayerName() : FString(TEXT("Aventureiro")),
		State.Kills, State.Score, State.EnteredAt >= 0.0 ? (Now - State.EnteredAt) : 0.0, State.Occurrence);

	const FAoaEventActionResult RewardRes = TryGrantReward(Player, Def, false);
	FAoaEventActionResult Result = FAoaEventActionResult::MakeOk(FString::Printf(TEXT("%s concluido: %d abates, score %d"), *Def.DisplayName, State.Kills, State.Score));
	Result.bCompleted = true;
	Result.bRewardClaimed = RewardRes.bSuccess;
	Result.RewardGold = RewardRes.RewardGold;
	Result.RewardItemId = RewardRes.RewardItemId;
	Result.RewardItemQty = RewardRes.RewardItemQty;
	Result.ItemInstanceId = RewardRes.ItemInstanceId;
	if (!RewardRes.bSuccess)
	{
		Result.Detail += FString::Printf(TEXT(" | recompensa pendente: %s"), *RewardRes.Detail);
		Result.RewardGold = 0; Result.RewardItemId = NAME_None; Result.RewardItemQty = 0;
	}
	LastResult = Result;
	PostSystem(Player, RewardRes.bSuccess
		? FString::Printf(TEXT("Evento %s concluido! Recompensa recebida: %lld ouro + %s x%d."), *Def.DisplayName, RewardRes.RewardGold, *RewardRes.RewardItemId.ToString(), RewardRes.RewardItemQty)
		: FString::Printf(TEXT("Evento %s concluido! Recompensa pendente (%s) - libere espaco e resgate."), *Def.DisplayName, *RewardRes.Detail));
	// P-UE-44/46 (CP-046): conclusao de instancias-chave desbloqueia gates do mundo aberto (UnlockWorldGate).
	const FName UnlockKey = UAoaEventInstanceLibrary::UnlockKeyForInstance(Def.EventId);
	if (Player && !UnlockKey.IsNone())
	{
		Player->UnlockWorldGate(UnlockKey);
		PostSystem(Player, FString::Printf(TEXT("Evento %s desbloqueou o portao do mundo: %s."), *Def.DisplayName, *UnlockKey.ToString()));
	}
	BroadcastChanged();
}

void UAoaEventSubsystem::FailActiveEvent(FAoaEventState& State, const FAoaEventDefinition& Def, AAoaCharacter* Player, const FString& Reason)
{
	const double Now = GetNowSeconds();
	State.bFailed = true;
	State.bCompleted = false;
	State.bParticipant = false;
	State.ResultDetail = Reason;
	State.CooldownUntil = Now + Def.CooldownSeconds;
	Cooldowns.FindOrAdd(Def.EventId) = State.CooldownUntil;
	if (Player)
	{
		PostSystem(Player, FString::Printf(TEXT("Evento %s falhou: %s."), *Def.DisplayName, *Reason));
	}
	Participant.Reset();
	bScheduleDirty = true;
}

FAoaEventActionResult UAoaEventSubsystem::TryGrantReward(AAoaCharacter* Player, const FAoaEventDefinition& Def, bool bFromClaim)
{
	const bool bHasGold = Def.RewardGold > 0;
	const bool bHasItem = !Def.RewardItemId.IsNone() && Def.RewardItemQty > 0;
	if (!bHasGold && !bHasItem)
	{
		PendingRewards.Remove(Def.EventId);
		if (FAoaEventState* S = FindState(Def.EventId)) { S->bRewardGranted = true; S->bRewardPending = false; }
		FAoaEventActionResult R = FAoaEventActionResult::MakeOk(TEXT("Evento concluido sem recompensa material"));
		R.bRewardClaimed = true;
		return R;
	}
	if (!Player || !Player->GetWallet() || !Player->GetInventory())
	{
		if (!bFromClaim) { PendingRewards.Add(Def.EventId, FAoaPendingReward{ Def.RewardGold, Def.RewardItemId, Def.RewardItemQty }); }
		if (FAoaEventState* S = FindState(Def.EventId)) { S->bRewardPending = true; }
		return FAoaEventActionResult::MakeError(EAoaEventResultCode::RewardFailed, TEXT("dominio de carteira/inventario ausente"));
	}
	UAoaWalletComponent* Wallet = Player->GetWallet();
	UAoaInventoryComponent* Inventory = Player->GetInventory();
	if (bHasItem && !FAoaItemRegistry::Find(Def.RewardItemId))
	{
		if (!bFromClaim) { PendingRewards.Add(Def.EventId, FAoaPendingReward{ Def.RewardGold, Def.RewardItemId, Def.RewardItemQty }); }
		return FAoaEventActionResult::MakeError(EAoaEventResultCode::RewardFailed, TEXT("item de recompensa invalido"));
	}
	if (bHasItem)
	{
		FString Why;
		if (!Inventory->CanAddQuantity(Def.RewardItemId, Def.RewardItemQty, Why))
		{
			if (!bFromClaim) { PendingRewards.Add(Def.EventId, FAoaPendingReward{ Def.RewardGold, Def.RewardItemId, Def.RewardItemQty }); }
			if (FAoaEventState* S = FindState(Def.EventId)) { S->bRewardPending = true; }
			return FAoaEventActionResult::MakeError(EAoaEventResultCode::InventoryFull, Why.IsEmpty() ? TEXT("inventario cheio") : Why);
		}
	}
	if (bHasGold && Wallet->GetBalance() > MAX_int64 - Def.RewardGold)
	{
		if (!bFromClaim) { PendingRewards.Add(Def.EventId, FAoaPendingReward{ Def.RewardGold, Def.RewardItemId, Def.RewardItemQty }); }
		if (FAoaEventState* S = FindState(Def.EventId)) { S->bRewardPending = true; }
		return FAoaEventActionResult::MakeError(EAoaEventResultCode::RewardFailed, TEXT("saldo maximo excedido"));
	}

	const FAoaWalletBackup WalletBackup = Wallet->BackupState();
	const FAoaInventoryStateBackup InvBackup = Inventory->BackupState();
	bool bOk = true;
	if (bHasGold && !Wallet->TryCredit(Def.RewardGold)) { bOk = false; }
	FGuid ItemId;
	if (bOk && bHasItem)
	{
		TArray<FGuid> NewIds;
		const FAoaInvResult AddRes = Inventory->TryAddQuantity(Def.RewardItemId, Def.RewardItemQty, NewIds);
		if (!AddRes.bSuccess) { bOk = false; }
		else if (NewIds.Num() > 0) { ItemId = NewIds[0]; }
	}
	if (!bOk)
	{
		Inventory->RestoreState(InvBackup);
		Wallet->RestoreState(WalletBackup);
		if (!bFromClaim) { PendingRewards.Add(Def.EventId, FAoaPendingReward{ Def.RewardGold, Def.RewardItemId, Def.RewardItemQty }); }
		if (FAoaEventState* S = FindState(Def.EventId)) { S->bRewardPending = true; }
		return FAoaEventActionResult::MakeError(EAoaEventResultCode::RewardFailed, TEXT("falha ao entregar recompensa - estado restaurado"));
	}

	PendingRewards.Remove(Def.EventId);
	if (FAoaEventState* S = FindState(Def.EventId)) { S->bRewardGranted = true; S->bRewardPending = false; }
	FAoaEventActionResult R = FAoaEventActionResult::MakeOk(FString::Printf(TEXT("Recompensa entregue: %lld ouro + %s x%d"), bHasGold ? Def.RewardGold : int64(0), *Def.RewardItemId.ToString(), bHasItem ? Def.RewardItemQty : 0));
	R.bRewardClaimed = true;
	R.RewardGold = bHasGold ? Def.RewardGold : int64(0);
	R.RewardItemId = bHasItem ? Def.RewardItemId : NAME_None;
	R.RewardItemQty = bHasItem ? Def.RewardItemQty : 0;
	R.ItemInstanceId = ItemId;
	return R;
}

FAoaEventActionResult UAoaEventSubsystem::ClaimReward(AAoaCharacter* Player, FName EventId)
{
	UpdateSchedule();
	if (!Player)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::InvalidEvent, TEXT("personagem ausente"));
		return LastResult;
	}
	if (EventId.IsNone())
	{
		if (PendingRewards.Num() == 1) { for (const auto& Pair : PendingRewards) { EventId = Pair.Key; break; } }
		else if (FAoaEventState* Active = FindActiveState()) { EventId = Active->EventId; }
	}
	if (EventId.IsNone())
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::NotCompleted, TEXT("nenhuma recompensa pendente"));
		return LastResult;
	}
	const FAoaEventDefinition* Def = FindDefinition(EventId);
	if (!Def)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::InvalidEvent, TEXT("Evento nao encontrado"));
		return LastResult;
	}
	const FAoaEventState* State = FindState(EventId);
	const FAoaPendingReward* Pending = PendingRewards.Find(EventId);
	if (!Pending)
	{
		if (State && State->bRewardGranted)
		{
			LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::AlreadyRewarded, TEXT("Recompensa ja entregue"));
		}
		else
		{
			LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::NotCompleted, TEXT("Evento sem recompensa pendente"));
		}
		return LastResult;
	}
	FAoaEventDefinition RewardDef = *Def;
	RewardDef.RewardGold = Pending->Gold;
	RewardDef.RewardItemId = Pending->ItemId;
	RewardDef.RewardItemQty = Pending->ItemQty;
	const FAoaEventActionResult Res = TryGrantReward(Player, RewardDef, true);
	LastResult = Res;
	if (Res.bSuccess)
	{
		PostSystem(Player, FString::Printf(TEXT("Recompensa do evento %s resgatada: %lld ouro + %s x%d."), *Def->DisplayName, Res.RewardGold, *Res.RewardItemId.ToString(), Res.RewardItemQty));
	}
	BroadcastChanged();
	return LastResult;
}

FAoaEventActionResult UAoaEventSubsystem::ClaimAllPendingRewards(AAoaCharacter* Player)
{
	UpdateSchedule();
	int32 Claimed = 0;
	FString LastDetail;
	TArray<FName> Ids;
	for (const auto& Pair : PendingRewards) { Ids.Add(Pair.Key); }
	for (FName Id : Ids)
	{
		const FAoaEventActionResult R = ClaimReward(Player, Id);
		if (R.bSuccess) { ++Claimed; LastDetail = R.Detail; }
	}
	if (Claimed == 0)
	{
		LastResult = FAoaEventActionResult::MakeError(EAoaEventResultCode::NotCompleted, PendingRewards.Num() == 0 ? TEXT("Nenhuma recompensa pendente") : TEXT("Nao foi possivel resgatar (inventario cheio?)"));
		return LastResult;
	}
	LastResult = FAoaEventActionResult::MakeOk(FString::Printf(TEXT("%d recompensa(s) resgatada(s): %s"), Claimed, *LastDetail));
	return LastResult;
}

void UAoaEventSubsystem::RecordLeaderboard(FName EventId, const FString& Name, int32 Kills, int32 Score, double TimeSeconds, int32 Occurrence)
{
	FAoaEventLeaderboardEntry E;
	E.EventId = EventId; E.Name = Name; E.Kills = Kills; E.Score = Score; E.TimeSeconds = TimeSeconds; E.Occurrence = Occurrence;
	Leaderboard.Add(E);
	Leaderboard.Sort([](const FAoaEventLeaderboardEntry& A, const FAoaEventLeaderboardEntry& B)
	{
		if (A.EventId != B.EventId) { return A.EventId.LexicalLess(B.EventId); }
		if (A.Score != B.Score) { return A.Score > B.Score; }
		if (A.TimeSeconds != B.TimeSeconds) { return A.TimeSeconds < B.TimeSeconds; }
		return A.Name < B.Name;
	});
	int32 Rank = 0; FName Prev;
	for (FAoaEventLeaderboardEntry& Entry : Leaderboard)
	{
		if (Entry.EventId != Prev) { Prev = Entry.EventId; Rank = 0; }
		Entry.Rank = ++Rank;
	}
	while (Leaderboard.Num() > 200) { Leaderboard.Pop(); }
}

TArray<FAoaEventLeaderboardEntry> UAoaEventSubsystem::GetLeaderboard(FName EventId, int32 MaxEntries) const
{
	TArray<FAoaEventLeaderboardEntry> Out;
	for (const FAoaEventLeaderboardEntry& E : Leaderboard)
	{
		if (EventId.IsNone() || E.EventId == EventId) { Out.Add(E); }
	}
	Out.Sort([](const FAoaEventLeaderboardEntry& A, const FAoaEventLeaderboardEntry& B)
	{
		if (A.Score != B.Score) { return A.Score > B.Score; }
		if (A.TimeSeconds != B.TimeSeconds) { return A.TimeSeconds < B.TimeSeconds; }
		return A.Name < B.Name;
	});
	for (int32 i = 0; i < Out.Num(); ++i) { Out[i].Rank = i + 1; }
	if (MaxEntries > 0 && Out.Num() > MaxEntries) { Out.SetNum(MaxEntries); }
	return Out;
}

FAoaEventsPersistBackup UAoaEventSubsystem::BackupPersistState() const
{
	FAoaEventsPersistBackup B;
	B.Cooldowns = Cooldowns;
	B.Leaderboard = Leaderboard;
	B.PendingRewards = PendingRewards;
	return B;
}

void UAoaEventSubsystem::RestorePersistState(const TMap<FName, double>& InCooldowns, const TArray<FAoaEventLeaderboardEntry>& InLeaderboard, const TMap<FName, FAoaPendingReward>& InPending)
{
	Cooldowns = InCooldowns;
	Leaderboard = InLeaderboard;
	while (Leaderboard.Num() > 200) { Leaderboard.RemoveAt(0, 1, EAllowShrinking::No); }
	PendingRewards = InPending;
	ForcedStartTimes.Empty();
	ForcedEndTimes.Empty();
	Participant.Reset();
	for (FAoaEventState& S : States)
	{
		S.bParticipant = false;
		S.EnteredAt = -1.0;
		const double* Cd = Cooldowns.Find(S.EventId);
		S.CooldownUntil = Cd ? *Cd : -1.0;
	}
	BroadcastChanged();
}

void UAoaEventSubsystem::PostSystem(AAoaCharacter* Player, const FString& Message)
{
	if (Player && Player->GetSocial())
	{
		Player->GetSocial()->SystemMessage(Message);
	}
}

void UAoaEventSubsystem::BroadcastChanged()
{
	OnEventsChanged.Broadcast();
}
