#include "World/AoaOriginalEventDirector.h"
#include "World/AoaOriginalMapLibrary.h"
#include "World/AoaMonsterSpawner.h"
#include "World/AoaArenaPortalActor.h"
#include "Combat/AoaEnemyActor.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatFormulas.h"
#include "Character/AoaCharacter.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaWalletComponent.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Stats/Stats.h"

namespace
{
	TSharedPtr<FJsonObject> ReadEventsRuntime()
	{
		FString Text;
		const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	bool EvBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, bool Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Default;
	}

	double EvNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Default;
	}
}

TStatId UAoaOriginalEventDirector::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaOriginalEventDirector, STATGROUP_Tickables);
}

void UAoaOriginalEventDirector::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Rotation = {
		TEXT("InvasionManager.dat"), TEXT("BloodCastle.dat"), TEXT("DevilSquare.dat"), TEXT("ChaosCastle.dat"),
		TEXT("Crywolf.dat"), TEXT("Kanturu.dat"), TEXT("DoubleGoer.dat"), TEXT("IllusionTemple.dat"),
		TEXT("ImperialGuardian.dat"), TEXT("Raklion.dat"), TEXT("CastleDeepEvent.dat")
	};
}

void UAoaOriginalEventDirector::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	ReloadConfig();
	NextScheduleTime = 0.0;
}

void UAoaOriginalEventDirector::Deinitialize()
{
	InvasionActors.Reset();
	ArenaActors.Reset();
	ArenaEnemies.Reset();
	Super::Deinitialize();
}

void UAoaOriginalEventDirector::LoadArenas()
{
	Arenas.Reset();
	TSharedPtr<FJsonObject> Root = ReadEventsRuntime();
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("arenas.json"));
	if (!FFileHelper::LoadFileToString(Text, *Path)) { return; }
	TSharedPtr<FJsonObject> AObj;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, AObj) || !AObj.IsValid()) { return; }
	const TSharedPtr<FJsonValue> AV = AObj->TryGetField(TEXT("arenas"));
	if (!AV.IsValid() || AV->Type != EJson::Array) { return; }
	for (const TSharedPtr<FJsonValue>& V : AV->AsArray())
	{
		const TSharedPtr<FJsonObject> R = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		auto Str = [&R](const TCHAR* K) { const TSharedPtr<FJsonValue> F = R->TryGetField(K); return (F.IsValid() && F->Type == EJson::String) ? F->AsString() : FString(); };
		auto Num = [&R](const TCHAR* K, double D) { const TSharedPtr<FJsonValue> F = R->TryGetField(K); if (!F.IsValid()) return D; if (F->Type == EJson::Number) return F->AsNumber(); if (F->Type == EJson::String) return FCString::Atod(*F->AsString()); return D; };
		auto Bool = [&R](const TCHAR* K, bool D) { const TSharedPtr<FJsonValue> F = R->TryGetField(K); if (!F.IsValid()) return D; if (F->Type == EJson::Boolean) return F->AsBool(); if (F->Type == EJson::Number) return F->AsNumber() != 0.0; return D; };
		FAoaArenaDef A;
		A.EventFile = Str(TEXT("eventFile"));
		A.Name = Str(TEXT("name"));
		A.Objective = Str(TEXT("objective"));
		A.ObjectiveLabel = Str(TEXT("objectiveLabel"));
		A.KillsRequired = FMath::Max(1, FMath::RoundToInt(Num(TEXT("killsRequired"), 5.0)));
		A.WaveSize = FMath::Max(1, FMath::RoundToInt(Num(TEXT("waveSize"), 3.0)));
		A.bInteractAfterKills = Bool(TEXT("interactAfterKills"), false) || A.Objective.Equals(TEXT("KillAndInteract"), ESearchCase::IgnoreCase);
		A.BossMonsterId = FMath::RoundToInt(Num(TEXT("bossMonsterId"), -1.0));
		A.RewardBagId = FMath::RoundToInt(Num(TEXT("rewardBagId"), 0.0));
		A.RewardBagName = Str(TEXT("rewardBagName"));
		A.ArenaRadiusCm = FMath::Clamp(static_cast<float>(Num(TEXT("arenaRadiusCm"), 700.0)), 250.f, 2500.f);
		const TSharedPtr<FJsonValue> MV = R->TryGetField(TEXT("monsterIds"));
		if (MV.IsValid() && MV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& M : MV->AsArray())
			{
				if (M.IsValid() && M->Type == EJson::Number) { A.MonsterIds.Add(FMath::RoundToInt(M->AsNumber())); }
			}
		}
		if (!A.EventFile.IsEmpty() && (A.MonsterIds.Num() > 0 || A.BossMonsterId >= 0)) { Arenas.Add(MoveTemp(A)); }
	}
}

void UAoaOriginalEventDirector::ReloadConfig()
{
	TSharedPtr<FJsonObject> Root = ReadEventsRuntime();
	const TSharedPtr<FJsonValue> EV = Root.IsValid() ? Root->TryGetField(TEXT("events")) : nullptr;
	const TSharedPtr<FJsonObject> E = (EV.IsValid() && EV->Type == EJson::Object) ? EV->AsObject() : nullptr;
	bEnabled = EvBool(E, TEXT("enabled"), true);
	bAutoSchedule = EvBool(E, TEXT("auto_schedule"), false);
	bInvasionOnEventStart = EvBool(E, TEXT("invasion_on_event_start"), true);
	bAnnounce = EvBool(E, TEXT("announce"), true);
	ScheduleInterval = FMath::Clamp(static_cast<float>(EvNum(E, TEXT("schedule_interval_seconds"), 60.0)), 1.f, 86400.f);
	EventDuration = FMath::Clamp(static_cast<float>(EvNum(E, TEXT("event_duration_seconds"), 120.0)), 3.f, 86400.f);
	InvasionGroup = FMath::RoundToInt(EvNum(E, TEXT("invasion_group"), 3.0));
	InvasionDensity = FMath::Clamp(static_cast<float>(EvNum(E, TEXT("invasion_density"), 0.25)), 0.05f, 1.f);
	MaxInvasionSpawners = FMath::Clamp(FMath::RoundToInt(EvNum(E, TEXT("max_invasion_spawners"), 4.0)), 1, 64);
	bArenaEnabled = EvBool(E, TEXT("arena_enabled"), true);
	bArenaRewardOnComplete = EvBool(E, TEXT("arena_reward_on_complete"), true);
	ArenaDefaultDuration = FMath::Clamp(static_cast<float>(EvNum(E, TEXT("arena_default_duration_seconds"), 300.0)), 15.f, 7200.f);
	LoadArenas();
	if (E.IsValid())
	{
		const TSharedPtr<FJsonValue> RV = E->TryGetField(TEXT("rotation"));
		if (RV.IsValid() && RV->Type == EJson::Array)
		{
			TArray<FString> NewRotation;
			for (const TSharedPtr<FJsonValue>& V : RV->AsArray())
			{
				if (V.IsValid() && V->Type == EJson::String && !V->AsString().IsEmpty()) { NewRotation.Add(V->AsString()); }
			}
			if (NewRotation.Num() > 0) { Rotation = NewRotation; }
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: config events enabled=%d auto=%d interval=%.0fs duration=%.0fs group=%d density=%.2f maxSpawners=%d rotation=%d"),
		bEnabled ? 1 : 0, bAutoSchedule ? 1 : 0, ScheduleInterval, EventDuration, InvasionGroup, InvasionDensity, MaxInvasionSpawners, Rotation.Num());
}

void UAoaOriginalEventDirector::NotifyPlayers(const FString& Message)
{
	if (!bAnnounce) { return; }
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (AAoaCharacter* Char = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr)
	{
		Char->Notify(Message, 5.0f);
	}
}

int32 UAoaOriginalEventDirector::StartInvasion(int32 Group, float Density, int32 MaxSpawners)
{
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!World || !GD) { return 0; }
	ClearInvasion();
	Density = FMath::Clamp(Density, 0.05f, 1.0f);
	MaxSpawners = FMath::Clamp(MaxSpawners, 1, 64);
	const int32 MappedMaps[5] = { 0, 1, 2, 3, 8 };
	int32 CountSpawners = 0, CountEnemies = 0;
	FString Details;
	for (const int32 MapNum : MappedMaps)
	{
		if (CountSpawners >= MaxSpawners) { break; }
		const TArray<FAoaGameSpawnRecord> All = GD->GetSpawnsForMap(MapNum);
		for (const FAoaGameSpawnRecord& Rec : All)
		{
			if (!Rec.bInvasion || Rec.Group != Group) { continue; }
			if (CountSpawners >= MaxSpawners) { break; }
			FAoaGameMonsterRecord Mon;
			if (!GD->FindMonster(Rec.MonsterIndex, Mon)) { continue; }
			const int32 Cx = (Rec.X + Rec.EndX) / 2;
			const int32 Cy = (Rec.Y + Rec.EndY) / 2;
			const float HalfW = FMath::Abs(Rec.EndX - Rec.X) * 50.f;
			const float HalfH = FMath::Abs(Rec.EndY - Rec.Y) * 50.f;
			const float Radius = FMath::Clamp(FMath::Sqrt(HalfW * HalfW + HalfH * HalfH) * 0.35f, 150.f, 1800.f);
			FVector Loc;
			if (!UAoaOriginalMapLibrary::MuTileToWorld(MapNum, Cx, Cy, Loc)) { continue; }
			Loc.Z = 320.f;
			const int32 Alive = FMath::Clamp(FMath::RoundToInt(Rec.Quantity * Density), 1, 4);
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
			AAoaMonsterSpawner* Spawner = World->SpawnActor<AAoaMonsterSpawner>(AAoaMonsterSpawner::StaticClass(), Loc, FRotator::ZeroRotator, SP);
			if (!Spawner) { continue; }
			Spawner->Tags.AddUnique(TEXT("AoaOrigInvasion"));
			Spawner->bSpawnOnBeginPlay = false;
			Spawner->MaxAlive = Alive;
			Spawner->SpawnRadiusCm = Radius;
			Spawner->SpawnSeed = 5000 + CountSpawners * 131 + Rec.MonsterIndex * 7;
			if (!Spawner->ConfigureFromOriginalMonster(Rec.MonsterIndex)) { Spawner->Destroy(); continue; }
			InvasionActors.Add(Spawner);
			for (int32 k = 0; k < Alive; ++k)
			{
				if (AAoaEnemyActor* E = Spawner->SpawnOne())
				{
					E->Tags.AddUnique(TEXT("AoaOrigInvasion"));
					InvasionActors.Add(E);
					++CountEnemies;
				}
			}
			++CountSpawners;
			Details += FString::Printf(TEXT("%s x%d mapa=%d mu(%d,%d)->(%.0f,%.0f); "), *Mon.Name, Alive, MapNum, Cx, Cy, Loc.X, Loc.Y);
		}
	}
	InvasionReport = FString::Printf(TEXT("grupo=%d spawners=%d inimigos=%d | %s"), Group, CountSpawners, CountEnemies, *Details.Left(600));
	++CounterInvasionsStarted;
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: invasao iniciada %s"), *InvasionReport);
	if (CountSpawners > 0) { NotifyPlayers(FString::Printf(TEXT("Invasao original (grupo %d): %d monstros em %d pontos!"), Group, CountEnemies, CountSpawners)); }
	return CountSpawners;
}

int32 UAoaOriginalEventDirector::ClearInvasion()
{
	int32 Removed = 0;
	UWorld* World = GetWorld();
	if (World)
	{
		TArray<AActor*> ToDestroy;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("AoaOrigInvasion"))) { ToDestroy.Add(*It); }
		}
		for (AActor* A : ToDestroy)
		{
			if (IsValid(A)) { A->Destroy(); ++Removed; }
		}
	}
	for (AActor* A : InvasionActors)
	{
		if (IsValid(A)) { A->Destroy(); }
	}
	InvasionActors.Reset();
	InvasionReport = FString::Printf(TEXT("invasao limpa (%d atores removidos)"), Removed);
	bInvasionOwnedByEvent = false;
	return Removed;
}

int32 UAoaOriginalEventDirector::GetActiveInvasionSpawners() const
{
	int32 N = 0;
	for (const AActor* A : InvasionActors)
	{
		if (IsValid(A) && A->IsA<AAoaMonsterSpawner>()) { ++N; }
	}
	return N;
}

bool UAoaOriginalEventDirector::StartEvent(const FString& EventKey, float DurationSeconds)
{
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!World || !GD) { return false; }
	const TArray<FString> Files = GD->GetEventFiles();
	FString Matched;
	for (const FString& F : Files)
	{
		if (F.Equals(EventKey, ESearchCase::IgnoreCase) || F.Equals(EventKey + TEXT(".dat"), ESearchCase::IgnoreCase)) { Matched = F; break; }
	}
	if (Matched.IsEmpty()) { LastBagReport = FString::Printf(TEXT("evento '%s' nao encontrado em events.json"), *EventKey); return false; }
	if (!ActiveEvent.IsEmpty()) { StopActiveEvent(); }
	const double Now = static_cast<double>(World->GetTimeSeconds());
	const float ParsedSecs = static_cast<float>(ParseEventTimeSeconds(Matched, 0));
	const float UseDuration = DurationSeconds > 0.f ? DurationSeconds : (ParsedSecs > 0.f ? ParsedSecs : EventDuration);
	ActiveEvent = Matched;
	ActiveEventStart = Now;
	ActiveEventUntil = Now + UseDuration;
	++CounterEventsStarted;
	const FString Raw = GD->GetEventFileRaw(Matched);
	int32 LineCount = 0;
	for (const TCHAR C : Raw) { if (C == TEXT('\n')) { ++LineCount; } }
	FAoaArenaDef Def;
	if (bArenaEnabled && FindArenaDef(Matched, Def))
	{
		StartArena(Matched, ResolveArenaPlayer(), UseDuration);
	}
	else if (Matched.Equals(TEXT("InvasionManager.dat"), ESearchCase::IgnoreCase) && bInvasionOnEventStart)
	{
		StartInvasion(InvasionGroup, InvasionDensity, MaxInvasionSpawners);
		bInvasionOwnedByEvent = true;
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: evento original iniciado '%s' duracao=%.0fs linhas=%d arena=%d invasao=%d"), *ActiveEvent, ActiveEventUntil - Now, LineCount, bArenaActive ? 1 : 0, bInvasionOwnedByEvent ? 1 : 0);
	NotifyPlayers(FString::Printf(TEXT("Evento original iniciado: %s"), *ActiveEvent));
	return true;
}

bool UAoaOriginalEventDirector::StopActiveEvent()
{
	const bool bHadEvent = !ActiveEvent.IsEmpty();
	if (bInvasionOwnedByEvent) { ClearInvasion(); }
	ClearArena();
	bInvasionOwnedByEvent = false;
	if (!ActiveEvent.IsEmpty())
	{
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: evento encerrado '%s'"), *ActiveEvent);
		NotifyPlayers(FString::Printf(TEXT("Evento encerrado: %s"), *ActiveEvent));
	}
	ActiveEvent.Empty();
	ActiveEventStart = 0.0;
	ActiveEventUntil = 0.0;
	return bHadEvent;
}

FString UAoaOriginalEventDirector::GetEventsList() const
{
	const UWorld* World = GetWorld();
	const UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { return TEXT("events=null"); }
	const TArray<FString> Files = GD->GetEventFiles();
	FString Out = FString::Printf(TEXT("files=%d enabled=%d auto=%d interval=%.0fs duration=%.0fs | "), Files.Num(), bEnabled ? 1 : 0, bAutoSchedule ? 1 : 0, ScheduleInterval, EventDuration);
	for (const FString& F : Files) { Out += F + TEXT("; "); }
	Out += TEXT("| rotation=") + FString::Join(Rotation, TEXT(","));
	return Out;
}

FString UAoaOriginalEventDirector::GetStatus() const
{
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;
	return FString::Printf(TEXT("enabled=%d auto=%d interval=%.0fs duration=%.0fs rotationIdx=%d/%d active='%s' timeLeft=%.1fs invasionGroup=%d density=%.2f maxInvSpawners=%d invasionSpawners=%d eventsStarted=%d invasionsStarted=%d bagRolls=%d | %s"),
		bEnabled ? 1 : 0, bAutoSchedule ? 1 : 0, ScheduleInterval, EventDuration, RotationIndex, Rotation.Num(),
		*ActiveEvent, ActiveEvent.IsEmpty() ? 0.0 : FMath::Max(0.0, ActiveEventUntil - Now),
		InvasionGroup, InvasionDensity, MaxInvasionSpawners, GetActiveInvasionSpawners(),
		CounterEventsStarted, CounterInvasionsStarted, CounterBagRolls, *InvasionReport.Left(300));
}

FString UAoaOriginalEventDirector::RollEventBagForCharacter(int32 BagId, AAoaCharacter* Player, int32 Seed)
{
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD || !Player) { return TEXT("bag=no_gamedata_or_player"); }
	FAoaGameEventBag Bag;
	if (!GD->FindEventBag(BagId, Bag)) { return FString::Printf(TEXT("bag=%d not_found"), BagId); }
	++CounterBagRolls;
	int64 ZenGiven = 0;
	if (Bag.DropZen > 0 && Player->GetWallet() && Player->GetWallet()->TryCredit(Bag.DropZen)) { ZenGiven = Bag.DropZen; }
	FString ItemInfo = TEXT("item=none");
	bool bAdded = false;
	if (Bag.Items.Num() > 0)
	{
		FRandomStream Rng(Seed >= 0 ? Seed : FPlatformTime::Cycles());
		const FAoaItemDefinition* Def = nullptr;
		FAoaGameEventBagItem Picked;
		for (int32 Attempt = 0; Attempt < 12; ++Attempt)
		{
			Picked = Bag.Items[Rng.RandRange(0, Bag.Items.Num() - 1)];
			Def = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(Picked.ItemId));
			if (Def) { break; }
		}
		if (Def)
		{
			const int32 Level = Rng.RandRange(FMath::Min(Picked.MinLevel, Picked.MaxLevel), FMath::Max(Picked.MinLevel, Picked.MaxLevel));
			if (Player->GetInventory())
			{
				bAdded = Player->GetInventory()->TryAdd(Def->DefinitionId, 1, -1, -1).bSuccess;
			}
			ItemInfo = FString::Printf(TEXT("item=%s (%s) level=%d added=%d"), *Def->DefinitionId.ToString(), *Def->DisplayName.ToString(), Level, bAdded ? 1 : 0);
		}
		else
		{
			ItemInfo = FString::Printf(TEXT("item=mu.%d (nao registrado)"), Picked.ItemId);
		}
	}
	LastBagReport = FString::Printf(TEXT("bag=%d (%s) zen=+%lld %s wallet=%lld"), Bag.Id, *Bag.Name, ZenGiven, *ItemInfo, Player->GetWallet() ? Player->GetWallet()->GetBalance() : int64(0));
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: event bag %s"), *LastBagReport);
	return LastBagReport;
}

void UAoaOriginalEventDirector::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	UWorld* World = GetWorld();
	if (!World) { return; }
	const double Now = static_cast<double>(World->GetTimeSeconds());
	if (bEnabled && bAutoSchedule && Rotation.Num() > 0 && Now >= NextScheduleTime)
	{
		const FString Key = Rotation[RotationIndex % Rotation.Num()];
		++RotationIndex;
		NextScheduleTime = Now + ScheduleInterval;
		StartEvent(Key, EventDuration);
	}
	TickArena(Now);
	if (bEnabled && !ActiveEvent.IsEmpty() && ActiveEventUntil > 0.0 && Now >= ActiveEventUntil)
	{
		StopActiveEvent();
	}
}

// ================================================================ ARENAS DE EVENTO

bool UAoaOriginalEventDirector::FindArenaDef(const FString& EventFile, FAoaArenaDef& Out) const
{
	for (const FAoaArenaDef& A : Arenas)
	{
		if (A.EventFile.Equals(EventFile, ESearchCase::IgnoreCase) || A.EventFile.Equals(EventFile + TEXT(".dat"), ESearchCase::IgnoreCase)) { Out = A; return true; }
	}
	return false;
}

int32 UAoaOriginalEventDirector::ParseEventTimeSeconds(const FString& EventFile, int32 DefaultSeconds) const
{
	const UWorld* World = GetWorld();
	const UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { return DefaultSeconds; }
	FString FileName = EventFile;
	for (const FString& F : GD->GetEventFiles()) { if (F.Equals(EventFile, ESearchCase::IgnoreCase) || F.Equals(EventFile + TEXT(".dat"), ESearchCase::IgnoreCase)) { FileName = F; break; } }
	const FString Raw = GD->GetEventFileRaw(FileName);
	if (Raw.IsEmpty()) { return DefaultSeconds; }
	TArray<FString> Lines;
	Raw.ParseIntoArrayLines(Lines, false);
	for (int32 i = 0; i < Lines.Num(); ++i)
	{
		const FString L = Lines[i].TrimStartAndEnd();
		if (!L.StartsWith(TEXT("//"))) { continue; }
		TArray<FString> Head;
		L.Mid(2).ParseIntoArrayWS(Head);
		int32 Pos = INDEX_NONE;
		for (int32 h = 0; h < Head.Num(); ++h) { if (Head[h].Equals(TEXT("EventTime"), ESearchCase::IgnoreCase)) { Pos = h; break; } }
		if (Pos == INDEX_NONE) { continue; }
		for (int32 j = i + 1; j < Lines.Num() && j < i + 6; ++j)
		{
			const FString D = Lines[j].TrimStartAndEnd();
			if (D.IsEmpty() || D.StartsWith(TEXT("//"))) { continue; }
			if (D.Equals(TEXT("end"), ESearchCase::IgnoreCase)) { break; }
			TArray<FString> Tok;
			D.ParseIntoArrayWS(Tok);
			if (Tok.IsValidIndex(Pos))
			{
				const int32 Val = FCString::Atoi(*Tok[Pos]);
				if (Val > 0) { return FMath::Clamp(Val * 60, 15, 7200); }
			}
			break;
		}
		break;
	}
	return DefaultSeconds;
}

FString UAoaOriginalEventDirector::GetArenasList() const
{
	FString Out = FString::Printf(TEXT("arenas=%d | "), Arenas.Num());
	for (const FAoaArenaDef& A : Arenas)
	{
		const int32 Secs = ParseEventTimeSeconds(A.EventFile, 0);
		Out += FString::Printf(TEXT("%s:%s:kills=%d:wave=%d:boss=%d:bag=%d(%s):interact=%d:duration=%ds; "),
			*A.EventFile, *A.Name, A.KillsRequired, A.WaveSize, A.BossMonsterId, A.RewardBagId, *A.RewardBagName, A.bInteractAfterKills ? 1 : 0, Secs > 0 ? Secs : FMath::RoundToInt(ArenaDefaultDuration));
	}
	return Out;
}

FString UAoaOriginalEventDirector::GetArenaStatus() const
{
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;
	int32 Alive = 0;
	for (const AAoaEnemyActor* E : ArenaEnemies) { if (IsValid(E) && !E->IsDead()) { ++Alive; } }
	return FString::Printf(TEXT("active=%d completed=%d file='%s' objective=%s kills=%d/%d alive=%d wave=%d interactReady=%d interactDone=%d timeLeft=%.1fs started=%d completedCount=%d | last=%s"),
		bArenaActive ? 1 : 0, bArenaCompleted ? 1 : 0, *ActiveArenaFile, *ArenaObjective, ArenaKills, ArenaKillsRequired, Alive, ArenaWave,
		bArenaInteractReady ? 1 : 0, bArenaInteractDone ? 1 : 0, bArenaActive ? FMath::Max(0.0, ArenaUntil - Now) : 0.0,
		CounterArenasStarted, CounterArenasCompleted, *LastArenaReport.Left(260));
}

AAoaCharacter* UAoaOriginalEventDirector::ResolveArenaPlayer() const
{
	if (AAoaCharacter* P = ArenaPlayer.Get()) { return P; }
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (AAoaCharacter* P = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr) { return P; }
	for (TActorIterator<AAoaCharacter> It(World); It; ++It) { return *It; }
	return nullptr;
}

AAoaArenaPortalActor* UAoaOriginalEventDirector::SpawnArenaPortal(const FString& EventFile, AAoaCharacter* Player)
{
	UWorld* World = GetWorld();
	if (!World) { return nullptr; }
	FAoaArenaDef Def;
	const bool bDef = FindArenaDef(EventFile, Def);
	FString FileName = bDef ? Def.EventFile : EventFile;
	if (!bDef)
	{
		if (const UAoaGameDataSubsystem* GD = World->GetSubsystem<UAoaGameDataSubsystem>())
		{
			for (const FString& F : GD->GetEventFiles()) { if (F.Equals(EventFile, ESearchCase::IgnoreCase) || F.Equals(EventFile + TEXT(".dat"), ESearchCase::IgnoreCase)) { FileName = F; break; } }
		}
	}
	AAoaCharacter* P = Player ? Player : ResolveArenaPlayer();
	const FVector Base = P ? P->GetActorLocation() : FVector(500400.f, 239600.f, 320.f);
	const FVector Loc = Base + FVector(170.f, 70.f, 0.f);
	FActorSpawnParameters SP;
	SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	AAoaArenaPortalActor* Portal = World->SpawnActor<AAoaArenaPortalActor>(AAoaArenaPortalActor::StaticClass(), Loc, FRotator::ZeroRotator, SP);
	if (!Portal) { return nullptr; }
	Portal->Tags.AddUnique(TEXT("AoaArenaActor"));
	Portal->ConfigurePortal(FileName, bDef ? Def.Name : FileName);
	ArenaActors.Add(Portal);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: portal de arena criado file=%s titulo=%s loc=(%.0f,%.0f,%.0f)"), *FileName, bDef ? *Def.Name : *FileName, Loc.X, Loc.Y, Loc.Z);
	return Portal;
}

void UAoaOriginalEventDirector::DestroyArenaActors()
{
	if (UWorld* World = GetWorld())
	{
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (It->ActorHasTag(TEXT("AoaArenaActor")) || It->ActorHasTag(TEXT("AoaArenaEnemy")))
			{
				if (IsValid(*It)) { It->Destroy(); }
			}
		}
	}
	for (AActor* A : ArenaActors) { if (IsValid(A)) { A->Destroy(); } }
	for (AAoaEnemyActor* E : ArenaEnemies) { if (IsValid(E)) { E->Destroy(); } }
	ArenaActors.Reset();
	ArenaEnemies.Reset();
	ArenaEnemyCounted.Reset();
	ArenaInteractMarker.Reset();
}

void UAoaOriginalEventDirector::ClearArena()
{
	DestroyArenaActors();
	bArenaActive = false;
	bArenaCompleted = false;
	bArenaInteractReady = false;
	bArenaInteractDone = false;
	ActiveArenaFile.Empty();
	ArenaObjective.Empty();
	ArenaKills = 0;
	ArenaKillsRequired = 0;
	ArenaWave = 0;
	ArenaUntil = 0.0;
}

AAoaEnemyActor* UAoaOriginalEventDirector::SpawnArenaEnemy(int32 MonsterIndex)
{
	UWorld* World = GetWorld();
	if (!World) { return nullptr; }
	FRandomStream Rng(static_cast<int32>(FPlatformTime::Cycles()) ^ (ArenaWave * 7919) ^ (ArenaEnemies.Num() * 104729));
	const float Angle = Rng.FRandRange(0.f, 2.f * PI);
	const float Radius = Rng.FRandRange(300.f, FMath::Max(360.f, 700.f));
	const FVector Loc = ArenaCenter + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 6.f);
	AAoaEnemyActor* Enemy = AAoaMonsterSpawner::SpawnOriginalEnemyAt(World, MonsterIndex, Loc, Rng.FRandRange(0.f, 360.f), 7000 + ArenaEnemies.Num() * 31 + MonsterIndex);
	if (Enemy)
	{
		Enemy->Tags.AddUnique(TEXT("AoaArenaEnemy"));
		ArenaEnemies.Add(Enemy);
		ArenaEnemyCounted.Add(false);
	}
	return Enemy;
}

void UAoaOriginalEventDirector::SpawnArenaWave()
{
	if (!bArenaActive) { return; }
	FAoaArenaDef Def;
	if (!FindArenaDef(ActiveArenaFile, Def)) { return; }
	if (Def.Objective.Equals(TEXT("BossKill"), ESearchCase::IgnoreCase))
	{
		const int32 BossId = Def.BossMonsterId >= 0 ? Def.BossMonsterId : (Def.MonsterIds.Num() > 0 ? Def.MonsterIds[0] : 0);
		SpawnArenaEnemy(BossId);
		++ArenaWave;
		return;
	}
	const int32 Remaining = FMath::Max(0, ArenaKillsRequired - ArenaKills);
	const int32 N = FMath::Min(Def.WaveSize, Remaining);
	if (N <= 0 || Def.MonsterIds.Num() == 0) { return; }
	for (int32 i = 0; i < N; ++i)
	{
		const int32 Idx = (ArenaWave * Def.WaveSize + i) % Def.MonsterIds.Num();
		SpawnArenaEnemy(Def.MonsterIds[Idx]);
	}
	++ArenaWave;
}

bool UAoaOriginalEventDirector::StartArena(const FString& EventFile, AAoaCharacter* Player, float DurationSeconds)
{
	UWorld* World = GetWorld();
	if (!World) { return false; }
	FAoaArenaDef Def;
	if (!FindArenaDef(EventFile, Def))
	{
		LastArenaReport = FString::Printf(TEXT("eventFile=%s arena_def=not_found (ver arenas.json)"), *EventFile);
		return false;
	}
	AAoaCharacter* P = Player ? Player : ResolveArenaPlayer();
	if (!P) { LastArenaReport = TEXT("arena=no_player"); return false; }
	if (bArenaActive) { ClearArena(); }
	ArenaPlayer = P;
	ActiveArenaFile = Def.EventFile;
	ArenaObjective = Def.Objective;
	ArenaKills = 0;
	ArenaKillsRequired = FMath::Max(1, Def.KillsRequired);
	ArenaWave = 0;
	bArenaActive = true;
	bArenaCompleted = false;
	bArenaInteractReady = false;
	bArenaInteractDone = false;
	ArenaCenter = P->GetActorLocation();
	const int32 ParsedSecs = ParseEventTimeSeconds(Def.EventFile, 0);
	const float UseDur = DurationSeconds > 0.f ? DurationSeconds : (ParsedSecs > 0 ? static_cast<float>(ParsedSecs) : ArenaDefaultDuration);
	ArenaUntil = static_cast<double>(World->GetTimeSeconds()) + UseDur;
	++CounterArenasStarted;
	AAoaArenaPortalActor* Portal = SpawnArenaPortal(Def.EventFile, P);
	if (Portal) { Portal->ConfigurePortal(Def.EventFile, Def.Name); ArenaPortalLocation = Portal->GetActorLocation(); }
	else { ArenaPortalLocation = ArenaCenter + FVector(170.f, 70.f, 0.f); }
	SpawnArenaWave();
	LastArenaReport = FString::Printf(TEXT("arena=%s (%s) started=1 objective=%s (%s) killsRequired=%d waveSize=%d boss=%d duration=%.0fs bag=%d(%s) portal=(%.0f,%.0f,%.0f) center=(%.0f,%.0f,%.0f) enemies=%d"),
		*Def.EventFile, *Def.Name, *Def.Objective, *Def.ObjectiveLabel, ArenaKillsRequired, Def.WaveSize, Def.BossMonsterId, UseDur, Def.RewardBagId, *Def.RewardBagName,
		ArenaPortalLocation.X, ArenaPortalLocation.Y, ArenaPortalLocation.Z, ArenaCenter.X, ArenaCenter.Y, ArenaCenter.Z, ArenaEnemies.Num());
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: arena iniciada %s"), *LastArenaReport);
	NotifyPlayers(FString::Printf(TEXT("Arena %s iniciada: %s"), *Def.Name, *Def.ObjectiveLabel));
	return true;
}

bool UAoaOriginalEventDirector::EnterArenaFromPortal(const FString& EventFile, AAoaCharacter* Player)
{
	if (bArenaActive && ActiveArenaFile.Equals(EventFile, ESearchCase::IgnoreCase))
	{
		NotifyPlayers(FString::Printf(TEXT("Arena em andamento: %d/%d abates"), ArenaKills, ArenaKillsRequired));
		return false;
	}
	return StartArena(EventFile, Player);
}

void UAoaOriginalEventDirector::CompleteArena(AAoaCharacter* Player)
{
	FAoaArenaDef Def;
	const bool bDef = FindArenaDef(ActiveArenaFile, Def);
	FString Reward = TEXT("reward=none");
	if (bArenaRewardOnComplete && bDef && Player)
	{
		Reward = RollEventBagForCharacter(Def.RewardBagId, Player, -1);
	}
	++CounterArenasCompleted;
	LastArenaReport = FString::Printf(TEXT("arena=%s (%s) completed=1 kills=%d/%d objective=%s interact=%d wave=%d | %s"),
		*ActiveArenaFile, bDef ? *Def.Name : TEXT("?"), ArenaKills, ArenaKillsRequired, *ArenaObjective, bArenaInteractDone ? 1 : 0, ArenaWave, *Reward);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: arena concluida %s"), *LastArenaReport);
	NotifyPlayers(FString::Printf(TEXT("Arena %s concluida! Recompensa entregue."), bDef ? *Def.Name : *ActiveArenaFile));
	const FString KeepReport = LastArenaReport;
	const FString KeepFile = ActiveArenaFile;
	const int32 KeepKills = ArenaKills, KeepReq = ArenaKillsRequired, KeepWave = ArenaWave;
	const bool bKeepInteract = bArenaInteractDone;
	DestroyArenaActors();
	bArenaActive = false;
	bArenaCompleted = true;
	bArenaInteractReady = false;
	bArenaInteractDone = bKeepInteract;
	ArenaKills = KeepKills;
	ArenaKillsRequired = KeepReq;
	ArenaWave = KeepWave;
	ActiveArenaFile = KeepFile;
	LastArenaReport = KeepReport;
}

bool UAoaOriginalEventDirector::TryInteractArenaObjective(AAoaCharacter* Player)
{
	if (!bArenaActive || !bArenaInteractReady || bArenaInteractDone) { return false; }
	AAoaCharacter* P = Player ? Player : ResolveArenaPlayer();
	if (!P) { return false; }
	bArenaInteractDone = true;
	CompleteArena(P);
	return true;
}

void UAoaOriginalEventDirector::TickArena(double Now)
{
	if (!bArenaActive) { return; }
	AAoaCharacter* Player = ResolveArenaPlayer();
	if (!Player) { return; }
	// 1) contabiliza inimigos mortos
	for (int32 i = 0; i < ArenaEnemies.Num(); ++i)
	{
		if (ArenaEnemyCounted.IsValidIndex(i) && ArenaEnemyCounted[i]) { continue; }
		AAoaEnemyActor* E = ArenaEnemies[i];
		if (!IsValid(E) || E->IsDead())
		{
			if (ArenaEnemyCounted.IsValidIndex(i)) { ArenaEnemyCounted[i] = true; }
			++ArenaKills;
		}
	}
	FAoaArenaDef Def;
	const bool bDef = FindArenaDef(ActiveArenaFile, Def);
	// 2) objetivo atingido
	if (ArenaKills >= ArenaKillsRequired && !bArenaCompleted)
	{
		if (bDef && Def.bInteractAfterKills)
		{
			if (!bArenaInteractReady)
			{
				const FVector Loc = ArenaPortalLocation + FVector(-140.f, 160.f, 0.f);
				FActorSpawnParameters SP;
				SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
				AAoaArenaPortalActor* Marker = GetWorld()->SpawnActor<AAoaArenaPortalActor>(AAoaArenaPortalActor::StaticClass(), Loc, FRotator::ZeroRotator, SP);
				if (Marker)
				{
					Marker->Tags.AddUnique(TEXT("AoaArenaActor"));
					Marker->ConfigureObjective(ActiveArenaFile, FString::Printf(TEXT("%s - Interaja para concluir"), *Def.Name));
					ArenaActors.Add(Marker);
					ArenaInteractMarker = Marker;
				}
				bArenaInteractReady = true;
				NotifyPlayers(FString::Printf(TEXT("%s: objetivo pronto - interaja com o marcador verde!"), *Def.Name));
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: arena %s aguardando interacao no marcador verde"), *ActiveArenaFile);
			}
			// aguarda TryInteractArenaObjective
		}
		else
		{
			CompleteArena(Player);
			return;
		}
	}
	// 3) proxima onda quando nao restam inimigos vivos
	if (!bArenaCompleted && ArenaKills < ArenaKillsRequired)
	{
		int32 Alive = 0;
		for (const AAoaEnemyActor* E : ArenaEnemies) { if (IsValid(E) && !E->IsDead()) { ++Alive; } }
		if (Alive == 0) { SpawnArenaWave(); }
	}
	// 4) tempo esgotado
	if (!bArenaCompleted && ArenaUntil > 0.0 && Now >= ArenaUntil)
	{
		const FString Name = bDef ? Def.Name : ActiveArenaFile;
		LastArenaReport = FString::Printf(TEXT("arena=%s (%s) completed=0 result=timeout kills=%d/%d wave=%d"), *ActiveArenaFile, *Name, ArenaKills, ArenaKillsRequired, ArenaWave);
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: arena tempo esgotado %s"), *LastArenaReport);
		NotifyPlayers(FString::Printf(TEXT("Arena %s: tempo esgotado!"), *Name));
		DestroyArenaActors();
		bArenaActive = false;
		bArenaCompleted = false;
		bArenaInteractReady = false;
	}
}

int32 UAoaOriginalEventDirector::DevKillArenaEnemies(int32 Count)
{
	if (!bArenaActive) { return 0; }
	int32 Done = 0;
	FAoaCombatParams Params;
	for (AAoaEnemyActor* E : ArenaEnemies)
	{
		if (Done >= Count) { break; }
		if (!IsValid(E) || E->IsDead()) { continue; }
		if (UAoaAttributeComponent* Attr = E->GetAttributes())
		{
			Attr->ForceKill();
			++Done;
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalEvent]: DevKillArenaEnemies count=%d done=%d"), Count, Done);
	return Done;
}
