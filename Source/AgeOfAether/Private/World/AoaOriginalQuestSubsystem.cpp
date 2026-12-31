#include "World/AoaOriginalQuestSubsystem.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Progression/AoaProgressionComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "World/AoaMonsterDefinition.h"
#include "Network/AoaGameClientSubsystem.h"
#include "Network/AoaGameServerSubsystem.h"
#include "Social/AoaSocialComponent.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Stats/Stats.h"

namespace
{
	TSharedPtr<FJsonObject> QReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	FString QStr(const TSharedPtr<FJsonObject>& O, const TCHAR* K, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::String) { return V->AsString(); }
		if (V->Type == EJson::Number) { return FString::SanitizeFloat(V->AsNumber()); }
		return Def;
	}

	int32 QInt(const TSharedPtr<FJsonObject>& O, const TCHAR* K, int32 Def = 0)
	{
		const FString S = QStr(O, K);
		if (S.IsEmpty() || S == TEXT("*")) { return Def; }
		return FCString::Atoi(*S);
	}

	bool QIsStar(const TSharedPtr<FJsonObject>& O, const TCHAR* K)
	{
		return QStr(O, K) == TEXT("*");
	}

	double QNum(const TSharedPtr<FJsonObject>& O, const TCHAR* K, double Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}

	bool QBool(const TSharedPtr<FJsonObject>& O, const TCHAR* K, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}

	TArray<TSharedPtr<FJsonValue>> QRows(const TSharedPtr<FJsonObject>& Root, const TCHAR* Key)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		if (!Root.IsValid()) { return Out; }
		const TSharedPtr<FJsonValue> KV = Root->TryGetField(Key);
		const TSharedPtr<FJsonObject> KO = (KV.IsValid() && KV->Type == EJson::Object) ? KV->AsObject() : nullptr;
		if (!KO.IsValid()) { return Out; }
		const TSharedPtr<FJsonValue> RV = KO->TryGetField(TEXT("rows"));
		if (RV.IsValid() && RV->Type == EJson::Array) { Out = RV->AsArray(); }
		return Out;
	}

	const TCHAR* QuestTitle(int32 Idx)
	{
		switch (Idx)
		{
		case 0: return TEXT("Prova de Marlon (Nv 150)");
		case 1: return TEXT("Primeira Mudanca de Classe (Nv 150)");
		case 2: return TEXT("Prova do Heroi (Nv 220)");
		case 3: return TEXT("Combo do Cavaleiro Sombrio (Nv 220)");
		case 4: return TEXT("Julgamento de Marlon (Nv 380)");
		case 5: return TEXT("Cacada de Marlon (Nv 400)");
		case 6: return TEXT("Segunda Mudanca de Classe (Nv 400)");
		default: return nullptr;
		}
	}

	const TCHAR* QuestDesc(int32 Idx)
	{
		switch (Idx)
		{
		case 0: return TEXT("Reuna 1.000.000 Zen e entregue o item 7191 para provar sua forca a Marlon.");
		case 1: return TEXT("Reuna 2.000.000 Zen e o item da sua classe (7192 DK / 7193 FE / 7194 DW / 7236 SU) para a primeira mudanca de classe.");
		case 2: return TEXT("Reuna 3.000.000 Zen e o item 7191 nivel 1 para receber o status de Heroi.");
		case 3: return TEXT("Reuna 2.000.000 Zen e o item 7192 nivel 1 para despertar o Combo (Dark Knight).");
		case 4: return TEXT("Reuna 5.000.000 Zen e um dos itens 7233 / 7234 / 7235 do Julgamento de Marlon.");
		case 5: return TEXT("Reuna 7.000.000 Zen e abata 20 monstros de cada tipo (409, 410, 411).");
		case 6: return TEXT("Reuna 10.000.000 Zen e abata o monstro 412 para a segunda mudanca de classe.");
		default: return TEXT("Ordem original do MuServer.");
		}
	}
}

TStatId UAoaOriginalQuestSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaOriginalQuestSubsystem, STATGROUP_Tickables);
}

void UAoaOriginalQuestSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	StoreFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("quest_progress.json")));
	ReloadConfig();
	LoadProgress(nullptr);
	NextConnectAttempt = 0.0;
}

void UAoaOriginalQuestSubsystem::Deinitialize()
{
	CloseSocket();
	Quests.Reset();
	States.Reset();
	KillsByMonster.Reset();
	Super::Deinitialize();
}

void UAoaOriginalQuestSubsystem::LoadRuntime()
{
	LevelScale = 1.0f;
	bConsumeZen = true;
	bConsumeItems = true;
	bPersistSave = true;
	bPersistServer = true;
	DefaultAccount = TEXT("teste");
	Host = TEXT("127.0.0.1");
	Port = 0;
	const TSharedPtr<FJsonObject> Root = QReadJson(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json")));
	const TSharedPtr<FJsonValue> QV = Root.IsValid() ? Root->TryGetField(TEXT("quests")) : nullptr;
	const TSharedPtr<FJsonObject> Q = (QV.IsValid() && QV->Type == EJson::Object) ? QV->AsObject() : nullptr;
	if (Q.IsValid())
	{
		LevelScale = FMath::Clamp(static_cast<float>(QNum(Q, TEXT("level_scale"), 1.0)), 0.001f, 10.f);
		bConsumeZen = QBool(Q, TEXT("consume_zen"), true);
		bConsumeItems = QBool(Q, TEXT("consume_items"), true);
		bPersistSave = QBool(Q, TEXT("persist_save"), true);
		bPersistServer = QBool(Q, TEXT("persist_server"), true);
		const FString Acc = QStr(Q, TEXT("default_account"), TEXT("teste"));
		if (!Acc.IsEmpty()) { DefaultAccount = Acc; }
		const FString H = QStr(Q, TEXT("host"), TEXT("127.0.0.1"));
		if (!H.IsEmpty()) { Host = H; }
		Port = static_cast<int32>(QNum(Q, TEXT("port"), 0.0));
	}
	if (Port <= 0 || Port > 65535)
	{
		Port = 55960;
		if (const UWorld* W = GetWorld())
		{
			if (const UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>())
			{
				if (!GD->IsLoaded()) { const_cast<UAoaGameDataSubsystem*>(GD)->ReloadAll(); }
				const int32 CfgPort = FCString::Atoi(*GD->GetServerConfigValue(TEXT("data_server"), TEXT("DataServerInfo"), TEXT("DataServerPort"), TEXT("55960")));
				if (CfgPort > 0 && CfgPort <= 65535) { Port = CfgPort; }
			}
		}
	}
}

void UAoaOriginalQuestSubsystem::LoadQuests()
{
	// preserva o progresso da sessao (estado por numero da quest) ao recarregar a configuracao
	TMap<int32, int32> PrevStates;
	for (int32 i = 0; i < Quests.Num() && i < States.Num(); ++i) { PrevStates.Add(Quests[i].Index, States[i]); }
	Quests.Reset();
	const TSharedPtr<FJsonObject> Root = QReadJson(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("quests.json")));
	const TArray<TSharedPtr<FJsonValue>> QRowsV = QRows(Root, TEXT("quest"));
	const TArray<TSharedPtr<FJsonValue>> ObjRows = QRows(Root, TEXT("questobjective"));
	const TArray<TSharedPtr<FJsonValue>> RewRows = QRows(Root, TEXT("questreward"));
	const UWorld* World = GetWorld();
	const UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;

	TArray<int32> Indices;
	auto AddIndex = [&Indices](const TArray<TSharedPtr<FJsonValue>>& Rows, const TCHAR* Key)
	{
		for (const TSharedPtr<FJsonValue>& V : Rows)
		{
			const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
			if (!O.IsValid()) { continue; }
			if (Key == FString(TEXT("RequireIndex")))
			{
				// objetivos/recompensas usam RequireIndex como numero da quest
				if (QIsStar(O, Key)) { continue; }
				const int32 Idx = QInt(O, Key, -1);
				if (Idx >= 0 && !Indices.Contains(Idx)) { Indices.Add(Idx); }
			}
			else
			{
				const int32 Idx = QInt(O, Key, -1);
				if (Idx >= 0 && !Indices.Contains(Idx)) { Indices.Add(Idx); }
			}
		}
	};
	AddIndex(QRowsV, TEXT("Index"));
	AddIndex(ObjRows, TEXT("RequireIndex"));
	AddIndex(RewRows, TEXT("RequireIndex"));
	Indices.Sort();

	for (const int32 Idx : Indices)
	{
		FQuestData D;
		D.Index = Idx;
		D.Title = QuestTitle(Idx) ? FString(QuestTitle(Idx)) : FString::Printf(TEXT("Ordem %d"), Idx);
		D.Description = QuestDesc(Idx) ? FString(QuestDesc(Idx)) : FString::Printf(TEXT("Missao original %d"), Idx);
		// linha representativa em quest.txt (prefere CurrentState == 0)
		const TSharedPtr<FJsonObject>* Rep = nullptr;
		int32 BestPrereq = 9999;
		for (const TSharedPtr<FJsonValue>& V : QRowsV)
		{
			const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
			if (!O.IsValid() || QInt(O, TEXT("Index"), -1) != Idx) { continue; }
			if (QInt(O, TEXT("CurrentState"), 0) == 0)
			{
				D.OrigMinLevel = FMath::Max(1, QInt(O, TEXT("RequireMinLevel"), 1));
				D.NpcMonsterId = QInt(O, TEXT("MonsterClass"), 0);
			}
			// '*' = sem pre-requisito apenas para classes especificas; se houver pre-requisito numerico, vale o menor
			if (!QIsStar(O, TEXT("RequireIndex")) && !QIsStar(O, TEXT("RequireState")) && QInt(O, TEXT("RequireState"), 2) == 2)
			{
				const int32 Req = QInt(O, TEXT("RequireIndex"), -1);
				if (Req >= 0 && Req < BestPrereq) { BestPrereq = Req; }
			}
		}
		D.PrereqQuest = (BestPrereq == 9999) ? -1 : BestPrereq;
		if (D.NpcMonsterId > 0 && GD)
		{
			FAoaGameMonsterRecord Mon;
			if (GD->FindMonster(D.NpcMonsterId, Mon)) { D.NpcName = Mon.Name; }
		}
		// objetivos
		for (const TSharedPtr<FJsonValue>& V : ObjRows)
		{
			const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
			if (!O.IsValid() || QInt(O, TEXT("RequireIndex"), -1) != Idx) { continue; }
			const int32 Type = QInt(O, TEXT("Type"), 0);
			const int32 ReqState = QInt(O, TEXT("RequireState"), -1);
			if (Type == 2)
			{
				D.RequiredZen = FMath::Max(D.RequiredZen, QInt(O, TEXT("Quantity"), 0));
			}
			else if (Type == 1 && ReqState == 1)
			{
				const int32 ItemId = QInt(O, TEXT("Index"), 0);
				if (ItemId > 0 && !D.ItemChoices.ContainsByPredicate([ItemId](const FAoaQuestItemChoice& C) { return C.ItemId == ItemId; }))
				{
					FAoaQuestItemChoice C;
					C.ItemId = ItemId;
					FString Label = FString::Printf(TEXT("Item %d"), ItemId);
					if (GD)
					{
						FAoaGameItemRecord It;
						if (GD->FindItem(ItemId, It)) { Label = It.Name; }
					}
					C.Label = Label;
					D.ItemChoices.Add(MoveTemp(C));
				}
			}
			else if (Type == 4 && ReqState == 1)
			{
				FQuestKill K;
				K.MonsterId = QInt(O, TEXT("Index"), 0);
				K.Required = FMath::Max(1, QInt(O, TEXT("Quantity"), 1));
				K.MonsterName = FString::Printf(TEXT("Monstro %d"), K.MonsterId);
				if (GD)
				{
					FAoaGameMonsterRecord Mon;
					if (GD->FindMonster(K.MonsterId, Mon)) { K.MonsterName = Mon.Name; }
				}
				D.KillObjectives.Add(MoveTemp(K));
			}
		}
		// recompensas
		TArray<FString> RewParts;
		for (const TSharedPtr<FJsonValue>& V : RewRows)
		{
			const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
			if (!O.IsValid() || QInt(O, TEXT("RequireIndex"), -1) != Idx) { continue; }
			const int32 Type = QInt(O, TEXT("Type"), 0);
			if (Type == 1)
			{
				const int32 Qty = QInt(O, TEXT("Quantity"), 0);
				D.RewardPoints += Qty;
				RewParts.Add(FString::Printf(TEXT("+%d pontos de atributo"), Qty));
			}
			else if (Type == 2) { D.bChange1 = true; RewParts.Add(TEXT("Mudanca de Classe 1 (2a classe)")); }
			else if (Type == 4) { D.bHero = true; RewParts.Add(TEXT("Status Hero")); }
			else if (Type == 8) { D.bCombo = true; RewParts.Add(TEXT("Combo (Dark Knight)")); }
			else if (Type == 16) { D.bChange2 = true; RewParts.Add(TEXT("Mudanca de Classe 2 (3a classe)")); }
		}
		D.RewardsText = FString::Join(RewParts, TEXT(" | "));
		Quests.Add(MoveTemp(D));
	}
	States.Reset();
	for (const FQuestData& Q : Quests)
	{
		States.Add(PrevStates.Contains(Q.Index) ? PrevStates[Q.Index] : 0);
	}
}

void UAoaOriginalQuestSubsystem::ReloadConfig()
{
	LoadRuntime();
	LoadQuests();
	AAoaCharacter* P = ResolvePlayer(nullptr);
	RefreshStates(P);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalQuest]: config recarregada quests=%d levelScale=%.3f consumeZen=%d consumeItems=%d"),
		Quests.Num(), LevelScale, bConsumeZen ? 1 : 0, bConsumeItems ? 1 : 0);
}

AAoaCharacter* UAoaOriginalQuestSubsystem::ResolvePlayer(AAoaCharacter* InPlayer) const
{
	if (InPlayer) { return InPlayer; }
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (AAoaCharacter* P = PC ? Cast<AAoaCharacter>(PC->GetPawn()) : nullptr) { return P; }
	for (TActorIterator<AAoaCharacter> It(World); It; ++It) { return *It; }
	return nullptr;
}

int32 UAoaOriginalQuestSubsystem::GetPlayerLevel(AAoaCharacter* Player) const
{
	if (!Player) { return 1; }
	if (const UAoaProgressionComponent* Prog = Player->GetProgression()) { return FMath::Max(1, Prog->GetLevel()); }
	return FMath::Max(1, Player->GetCharacterLevel());
}

int32 UAoaOriginalQuestSubsystem::ScaledMinLevel(int32 OrigMin) const
{
	return FMath::Clamp(FMath::RoundToInt(static_cast<float>(OrigMin) * LevelScale), 1, 400);
}

int32 UAoaOriginalQuestSubsystem::FindQuestIndex(int32 Index) const
{
	for (int32 i = 0; i < Quests.Num(); ++i) { if (Quests[i].Index == Index) { return i; } }
	return INDEX_NONE;
}

void UAoaOriginalQuestSubsystem::RefreshStates(AAoaCharacter* Player)
{
	if (States.Num() != Quests.Num()) { States.Init(0, Quests.Num()); }
	const int32 Level = GetPlayerLevel(Player);
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		if (States[i] == static_cast<int32>(EState::Completed) || States[i] == static_cast<int32>(EState::InProgress)) { continue; }
		const FQuestData& Q = Quests[i];
		bool bPrereqOk = true;
		if (Q.PrereqQuest >= 0)
		{
			const int32 PIdx = FindQuestIndex(Q.PrereqQuest);
			bPrereqOk = PIdx != INDEX_NONE && States[PIdx] == static_cast<int32>(EState::Completed);
		}
		const bool bLevelOk = Level >= ScaledMinLevel(Q.OrigMinLevel);
		States[i] = (bPrereqOk && bLevelOk) ? static_cast<int32>(EState::Available) : static_cast<int32>(EState::Locked);
	}
}

int32 UAoaOriginalQuestSubsystem::CountItem(AAoaCharacter* Player, int32 MuItemId) const
{
	if (!Player || !Player->GetInventory()) { return 0; }
	const FName DefId = FAoaItemRegistry::OriginalDefinitionId(MuItemId);
	int32 N = 0;
	const FAoaInventorySnapshot Snap = Player->GetInventory()->QuerySnapshot();
	for (const FAoaItemInstance& It : Snap.Items) { if (It.DefinitionId == DefId) { N += FMath::Max(0, It.Quantity); } }
	return N;
}

bool UAoaOriginalQuestSubsystem::HasAnyItem(AAoaCharacter* Player, const FQuestData& Q, int32& OutChoiceIdx) const
{
	OutChoiceIdx = INDEX_NONE;
	for (int32 i = 0; i < Q.ItemChoices.Num(); ++i)
	{
		if (CountItem(Player, Q.ItemChoices[i].ItemId) >= 1) { OutChoiceIdx = i; return true; }
	}
	return false;
}

bool UAoaOriginalQuestSubsystem::KillsSatisfied(const FQuestData& Q) const
{
	for (const FQuestKill& K : Q.KillObjectives)
	{
		const int32* Have = KillsByMonster.Find(K.MonsterId);
		if (!Have || *Have < K.Required) { return false; }
	}
	return true;
}

TArray<FAoaOriginalQuestInfo> UAoaOriginalQuestSubsystem::GetQuests() const
{
	TArray<FAoaOriginalQuestInfo> Out;
	AAoaCharacter* Player = ResolvePlayer(nullptr);
	const_cast<UAoaOriginalQuestSubsystem*>(this)->RefreshStates(Player);
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		const FQuestData& D = Quests[i];
		FAoaOriginalQuestInfo I;
		I.Index = D.Index; I.Title = D.Title; I.Description = D.Description;
		I.OrigMinLevel = D.OrigMinLevel; I.MinLevel = ScaledMinLevel(D.OrigMinLevel);
		I.NpcMonsterId = D.NpcMonsterId; I.NpcName = D.NpcName; I.PrereqQuest = D.PrereqQuest; I.RequiredZen = D.RequiredZen;
		I.ItemChoices = D.ItemChoices;
		for (const FQuestKill& K : D.KillObjectives) { FAoaQuestKillObjective O; O.MonsterId = K.MonsterId; O.MonsterName = K.MonsterName; O.Required = K.Required; I.KillObjectives.Add(O); }
		I.RewardPoints = D.RewardPoints; I.bRewardChange1 = D.bChange1; I.bRewardHero = D.bHero; I.bRewardCombo = D.bCombo; I.bRewardChange2 = D.bChange2;
		I.RewardsText = D.RewardsText;
		I.State = static_cast<EAoaOriginalQuestState>(States.IsValidIndex(i) ? States[i] : 0);
		Out.Add(MoveTemp(I));
	}
	return Out;
}

bool UAoaOriginalQuestSubsystem::GetQuest(int32 Index, FAoaOriginalQuestInfo& Out) const
{
	for (const FAoaOriginalQuestInfo& Q : GetQuests()) { if (Q.Index == Index) { Out = Q; return true; } }
	return false;
}

FString UAoaOriginalQuestSubsystem::GetProgressText(int32 Index, AAoaCharacter* Player) const
{
	const int32 i = FindQuestIndex(Index);
	if (i == INDEX_NONE) { return FString::Printf(TEXT("quest=%d not_found"), Index); }
	AAoaCharacter* P = ResolvePlayer(Player);
	const FQuestData& Q = Quests[i];
	FString Parts;
	if (Q.RequiredZen > 0)
	{
		const int64 Have = (P && P->GetWallet()) ? P->GetWallet()->GetBalance() : 0;
		Parts += FString::Printf(TEXT("Zen %lld/%d; "), Have, Q.RequiredZen);
	}
	for (const FAoaQuestItemChoice& C : Q.ItemChoices)
	{
		Parts += FString::Printf(TEXT("Item %s(mu.%d) %d/1; "), *C.Label, C.ItemId, CountItem(P, C.ItemId));
	}
	for (const FQuestKill& K : Q.KillObjectives)
	{
		const int32 Have = KillsByMonster.Contains(K.MonsterId) ? KillsByMonster[K.MonsterId] : 0;
		Parts += FString::Printf(TEXT("Abates %s(%d) %d/%d; "), *K.MonsterName, K.MonsterId, Have, K.Required);
	}
	return Parts.IsEmpty() ? TEXT("sem objetivos") : Parts;
}

FString UAoaOriginalQuestSubsystem::AcceptQuest(int32 Index, AAoaCharacter* Player)
{
	const int32 i = FindQuestIndex(Index);
	if (i == INDEX_NONE) { LastResult = FString::Printf(TEXT("quest=%d accept=0 reason=not_found"), Index); return LastResult; }
	AAoaCharacter* P = ResolvePlayer(Player);
	RefreshStates(P);
	if (States[i] != static_cast<int32>(EState::Available))
	{
		const FString Why = States[i] == static_cast<int32>(EState::Completed) ? TEXT("ja concluida")
			: (States[i] == static_cast<int32>(EState::InProgress) ? TEXT("ja em andamento") : FString::Printf(TEXT("bloqueada (prereq quest %d; nivel %d requer %d)"), Quests[i].PrereqQuest, GetPlayerLevel(P), ScaledMinLevel(Quests[i].OrigMinLevel)));
		LastResult = FString::Printf(TEXT("quest=%d accept=0 reason=%s"), Index, *Why);
		return LastResult;
	}
	States[i] = static_cast<int32>(EState::InProgress);
	LastResult = FString::Printf(TEXT("quest=%d (%s) accept=1 state=InProgress npc=%s | objetivos: %s | premios: %s"),
		Index, *Quests[i].Title, *Quests[i].NpcName, *GetProgressText(Index, P), *Quests[i].RewardsText);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalQuest]: %s"), *LastResult);
	PersistProgress(P);
	return LastResult;
}

FString UAoaOriginalQuestSubsystem::TurnInQuest(int32 Index, AAoaCharacter* Player)
{
	const int32 i = FindQuestIndex(Index);
	if (i == INDEX_NONE) { LastResult = FString::Printf(TEXT("quest=%d turnin=0 reason=not_found"), Index); return LastResult; }
	AAoaCharacter* P = ResolvePlayer(Player);
	if (!P) { LastResult = TEXT("turnin=0 reason=no_player"); return LastResult; }
	if (States[i] != static_cast<int32>(EState::InProgress))
	{
		LastResult = FString::Printf(TEXT("quest=%d turnin=0 reason=%s"), Index, States[i] == static_cast<int32>(EState::Completed) ? TEXT("ja concluida") : TEXT("nao aceita"));
		return LastResult;
	}
	const FQuestData& Q = Quests[i];
	UAoaWalletComponent* Wallet = P->GetWallet();
	UAoaInventoryComponent* Inv = P->GetInventory();
	TArray<FString> Missing;
	if (Q.RequiredZen > 0 && (!Wallet || Wallet->GetBalance() < Q.RequiredZen))
	{
		Missing.Add(FString::Printf(TEXT("Zen %lld/%d"), Wallet ? Wallet->GetBalance() : int64(0), Q.RequiredZen));
	}
	int32 ChoiceIdx = INDEX_NONE;
	if (Q.ItemChoices.Num() > 0 && !HasAnyItem(P, Q, ChoiceIdx))
	{
		Missing.Add(TEXT("item da quest"));
	}
	if (!KillsSatisfied(Q))
	{
		for (const FQuestKill& K : Q.KillObjectives)
		{
			const int32 Have = KillsByMonster.Contains(K.MonsterId) ? KillsByMonster[K.MonsterId] : 0;
			if (Have < K.Required) { Missing.Add(FString::Printf(TEXT("abates %d: %d/%d"), K.MonsterId, Have, K.Required)); }
		}
	}
	if (Missing.Num() > 0)
	{
		LastResult = FString::Printf(TEXT("quest=%d (%s) turnin=0 reason=faltam: %s"), Index, *Q.Title, *FString::Join(Missing, TEXT("; ")));
		return LastResult;
	}
	// consome Zen/itens
	int64 ZenSpent = 0;
	if (bConsumeZen && Q.RequiredZen > 0 && Wallet) { if (Wallet->TryDebit(Q.RequiredZen)) { ZenSpent = Q.RequiredZen; } }
	FString ItemUsed = TEXT("none");
	if (bConsumeItems && Q.ItemChoices.IsValidIndex(ChoiceIdx) && Inv)
	{
		const FName DefId = FAoaItemRegistry::OriginalDefinitionId(Q.ItemChoices[ChoiceIdx].ItemId);
		const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
		for (const FAoaItemInstance& It : Snap.Items)
		{
			if (It.DefinitionId == DefId && Inv->TryRemove(It.InstanceId, 1).bSuccess)
			{
				ItemUsed = FString::Printf(TEXT("mu.%d"), Q.ItemChoices[ChoiceIdx].ItemId);
				break;
			}
		}
	}
	// concede recompensas
	States[i] = static_cast<int32>(EState::Completed);
	GrantedPoints += Q.RewardPoints;
	if (Q.bChange1 && ClassChangeTier < 1) { ClassChangeTier = 1; }
	if (Q.bChange2 && ClassChangeTier < 2) { ClassChangeTier = 2; }
	NotifyGameServerTier(P);
	if (Q.bHero) { bHero = true; }
	if (Q.bCombo) { bCombo = true; }
	RefreshStates(P);
	P->Notify(FString::Printf(TEXT("Quest concluida: %s (%s)"), *Q.Title, *Q.RewardsText), 4.0f);
	LastResult = FString::Printf(TEXT("quest=%d (%s) turnin=1 state=Completed zenSpent=%lld itemUsed=%s rewards=[%s] points=%d classTier=%d hero=%d combo=%d wallet=%lld"),
		Index, *Q.Title, ZenSpent, *ItemUsed, *Q.RewardsText, GrantedPoints, ClassChangeTier, bHero ? 1 : 0, bCombo ? 1 : 0, Wallet ? Wallet->GetBalance() : int64(0));
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalQuest]: %s"), *LastResult);
	PersistProgress(P);
	return LastResult;
}

FString UAoaOriginalQuestSubsystem::PrepareQuestKit(int32 Index, AAoaCharacter* Player)
{
	const int32 i = FindQuestIndex(Index);
	if (i == INDEX_NONE) { return FString::Printf(TEXT("kit quest=%d not_found"), Index); }
	AAoaCharacter* P = ResolvePlayer(Player);
	if (!P) { return TEXT("kit no_player"); }
	const FQuestData& Q = Quests[i];
	int64 ZenGiven = 0;
	if (Q.RequiredZen > 0 && P->GetWallet() && P->GetWallet()->GetBalance() < Q.RequiredZen)
	{
		ZenGiven = Q.RequiredZen - P->GetWallet()->GetBalance();
		if (!P->GetWallet()->TryCredit(ZenGiven)) { ZenGiven = 0; }
	}
	FString ItemGiven = TEXT("none");
	int32 ChoiceIdx = INDEX_NONE;
	if (Q.ItemChoices.Num() > 0 && !HasAnyItem(P, Q, ChoiceIdx) && P->GetInventory())
	{
		for (const FAoaQuestItemChoice& C : Q.ItemChoices)
		{
			const FName DefId = FAoaItemRegistry::OriginalDefinitionId(C.ItemId);
			if (FAoaItemRegistry::Find(DefId) && P->GetInventory()->TryAdd(DefId, 1, -1, -1).bSuccess)
			{
				ItemGiven = FString::Printf(TEXT("mu.%d"), C.ItemId);
				break;
			}
		}
	}
	LastResult = FString::Printf(TEXT("kit quest=%d zenGiven=%lld itemGiven=%s wallet=%lld | %s"), Index, ZenGiven, *ItemGiven, P->GetWallet() ? P->GetWallet()->GetBalance() : int64(0), *GetProgressText(Index, P));
	return LastResult;
}

FString UAoaOriginalQuestSubsystem::DevRegisterKill(int32 MonsterId, int32 Count)
{
	KillsByMonster.FindOrAdd(MonsterId) += FMath::Max(1, Count);
	LastResult = FString::Printf(TEXT("kill monster=%d total=%d"), MonsterId, KillsByMonster[MonsterId]);
	PersistProgress(ResolvePlayer(nullptr));
	return LastResult;
}

void UAoaOriginalQuestSubsystem::NotifyEnemyKilled(AAoaCharacter* Player, AAoaEnemyActor* Enemy)
{
	if (!Enemy) { return; }
	int32 Id = 0;
	if (const UAoaMonsterDefinition* Def = Enemy->GetMonsterDefinition())
	{
		const FString IdStr = Def->MonsterId.ToString();
		if (IdStr.StartsWith(TEXT("mu.monster."))) { Id = FCString::Atoi(*IdStr.RightChop(11)); }
	}
	if (Id > 0)
	{
		KillsByMonster.FindOrAdd(Id) += 1;
		PersistProgress(Player ? Player : ResolvePlayer(nullptr));
	}
}

void UAoaOriginalQuestSubsystem::ResetProgress()
{
	States.Init(0, Quests.Num());
	KillsByMonster.Reset();
	GrantedPoints = 0;
	ClassChangeTier = 0;
	bHero = false;
	bCombo = false;
	LastResult = TEXT("progresso de quests resetado");
	PersistProgress(ResolvePlayer(nullptr));
}

// ===================== Persistencia de quests (UE-CP-077): save local + DataServer (C1 34 / C1 35) =====================

FString UAoaOriginalQuestSubsystem::ResolveAccount(AAoaCharacter* Player) const
{
	if (Player)
	{
		if (const UWorld* W = Player->GetWorld())
		{
			if (const UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>())
			{
				const FString Acc = GC->GetCurrentAccount();
				if (!Acc.IsEmpty()) { return Acc; }
			}
		}
	}
	return DefaultAccount;
}

FString UAoaOriginalQuestSubsystem::ResolveCharacter(AAoaCharacter* Player) const
{
	FString Name;
	if (Player)
	{
		if (const UAoaSocialComponent* Soc = Player->GetSocial()) { Name = Soc->GetPlayerName(); }
	}
	return Name.IsEmpty() ? FString(TEXT("Aventureiro")) : Name;
}

void UAoaOriginalQuestSubsystem::EncodeQuestBytes(TArray<uint8>& Out) const
{
	// Encoding documentado de Quest[50] (mesmo campo do DataServer):
	// [0..6] estado das quests 0..6 | [7] classTier | [8] hero | [9] combo | [10..13] GrantedPoints LE |
	// [14..17] abates de 409,410,411,412 (byte, clamp 255) | [18..49] zero
	Out.Init(0, 50);
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		const int32 Idx = Quests[i].Index;
		if (Idx >= 0 && Idx <= 6 && States.IsValidIndex(i)) { Out[Idx] = static_cast<uint8>(FMath::Clamp(States[i], 0, 255)); }
	}
	Out[7] = static_cast<uint8>(FMath::Clamp(ClassChangeTier, 0, 255));
	Out[8] = bHero ? 1 : 0;
	Out[9] = bCombo ? 1 : 0;
	Out[10] = static_cast<uint8>(GrantedPoints & 0xFF);
	Out[11] = static_cast<uint8>((GrantedPoints >> 8) & 0xFF);
	Out[12] = static_cast<uint8>((GrantedPoints >> 16) & 0xFF);
	Out[13] = static_cast<uint8>((GrantedPoints >> 24) & 0xFF);
	for (int32 k = 0; k < 4; ++k)
	{
		const int32 Mon = 409 + k;
		const int32 Val = KillsByMonster.Contains(Mon) ? KillsByMonster[Mon] : 0;
		Out[14 + k] = static_cast<uint8>(FMath::Clamp(Val, 0, 255));
	}
}

void UAoaOriginalQuestSubsystem::DecodeQuestBytes(const TArray<uint8>& In)
{
	if (In.Num() < 18) { return; }
	States.Init(0, Quests.Num());
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		const int32 Idx = Quests[i].Index;
		States[i] = (Idx >= 0 && Idx <= 6) ? static_cast<int32>(In[Idx]) : 0;
	}
	ClassChangeTier = FMath::Clamp(static_cast<int32>(In[7]), 0, 2);
	bHero = In[8] != 0;
	bCombo = In[9] != 0;
	GrantedPoints = static_cast<int32>(static_cast<uint32>(In[10]) | (static_cast<uint32>(In[11]) << 8) | (static_cast<uint32>(In[12]) << 16) | (static_cast<uint32>(In[13]) << 24));
	for (int32 k = 0; k < 4; ++k)
	{
		const int32 Mon = 409 + k;
		const int32 Val = static_cast<int32>(In[14 + k]);
		if (Val > 0) { KillsByMonster.Add(Mon, Val); } else { KillsByMonster.Remove(Mon); }
	}
}

FString UAoaOriginalQuestSubsystem::GetQuestBytesHex() const
{
	TArray<uint8> Bytes;
	EncodeQuestBytes(Bytes);
	static const TCHAR* Hex = TEXT("0123456789abcdef");
	FString Out;
	Out.Reserve(Bytes.Num() * 2);
	for (const uint8 B : Bytes) { Out.AppendChar(Hex[B >> 4]); Out.AppendChar(Hex[B & 0xF]); }
	return Out;
}

bool UAoaOriginalQuestSubsystem::LoadExtStore()
{
	return true;
}

bool UAoaOriginalQuestSubsystem::SaveExtStore() const
{
	return true;
}

bool UAoaOriginalQuestSubsystem::LoadStoreRecord(const FString& Account, const FString& Character)
{
	const TSharedPtr<FJsonObject> Root = QReadJson(StoreFile);
	if (!Root.IsValid()) { PersistLast = FString::Printf(TEXT("localLoad=missing account=%s char=%s"), *Account, *Character); return false; }
	const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("records"));
	if (!Arr.IsValid() || Arr->Type != EJson::Array) { return false; }
	for (const TSharedPtr<FJsonValue>& RV : Arr->AsArray())
	{
		const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
		if (!RO.IsValid()) { continue; }
		if (!QStr(RO, TEXT("account")).Equals(Account, ESearchCase::IgnoreCase)) { continue; }
		if (!QStr(RO, TEXT("character")).Equals(Character, ESearchCase::IgnoreCase)) { continue; }
		TArray<int32> St;
		const TSharedPtr<FJsonValue> SV = RO->TryGetField(TEXT("states"));
		if (SV.IsValid() && SV->Type == EJson::Array) { for (const TSharedPtr<FJsonValue>& V : SV->AsArray()) { St.Add(V.IsValid() && V->Type == EJson::Number ? static_cast<int32>(V->AsNumber()) : 0); } }
		States.Init(0, Quests.Num());
		for (int32 i = 0; i < Quests.Num(); ++i)
		{
			const int32 QIdx = Quests[i].Index;
			States[i] = (QIdx >= 0 && QIdx <= 6 && St.IsValidIndex(QIdx)) ? St[QIdx] : 0;
		}
		KillsByMonster.Reset();
		const TSharedPtr<FJsonValue> KV = RO->TryGetField(TEXT("kills"));
		if (KV.IsValid() && KV->Type == EJson::Object)
		{
			for (const auto& Pair : KV->AsObject()->Values)
			{
				const FString Key = FString(Pair.Key);
				const int32 Val = Pair.Value.IsValid() && Pair.Value->Type == EJson::Number ? static_cast<int32>(Pair.Value->AsNumber()) : 0;
				if (Val > 0) { KillsByMonster.Add(FCString::Atoi(*Key), Val); }
			}
		}
		GrantedPoints = static_cast<int32>(QNum(RO, TEXT("points"), 0.0));
		ClassChangeTier = FMath::Clamp(static_cast<int32>(QNum(RO, TEXT("class_tier"), 0.0)), 0, 2);
		bHero = QNum(RO, TEXT("hero"), 0.0) != 0.0;
		bCombo = QNum(RO, TEXT("combo"), 0.0) != 0.0;
		PersistLast = FString::Printf(TEXT("localLoad=ok account=%s char=%s points=%d tier=%d hero=%d combo=%d kills=%d"), *Account, *Character, GrantedPoints, ClassChangeTier, bHero ? 1 : 0, bCombo ? 1 : 0, KillsByMonster.Num());
		return true;
	}
	PersistLast = FString::Printf(TEXT("localLoad=not_found account=%s char=%s"), *Account, *Character);
	return false;
}

bool UAoaOriginalQuestSubsystem::SaveStoreRecord(const FString& Account, const FString& Character) const
{
	if (!bPersistSave || StoreFile.IsEmpty()) { return false; }
	TArray<TSharedPtr<FJsonValue>> OutArr;
	bool bReplaced = false;
	if (const TSharedPtr<FJsonObject> Root = QReadJson(StoreFile))
	{
		const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("records"));
		if (Arr.IsValid() && Arr->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& RV : Arr->AsArray())
			{
				const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
				if (!RO.IsValid()) { continue; }
				if (!bReplaced && QStr(RO, TEXT("account")).Equals(Account, ESearchCase::IgnoreCase) && QStr(RO, TEXT("character")).Equals(Character, ESearchCase::IgnoreCase))
				{
					bReplaced = true;
					continue; // substitui pelo registro atual
				}
				OutArr.Add(RV);
			}
		}
	}
	TSharedRef<FJsonObject> Rec = MakeShared<FJsonObject>();
	Rec->SetStringField(TEXT("account"), Account);
	Rec->SetStringField(TEXT("character"), Character);
	TArray<int32> St;
	St.Init(0, 7);
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		const int32 QIdx = Quests[i].Index;
		if (QIdx >= 0 && QIdx <= 6 && States.IsValidIndex(i)) { St[QIdx] = States[i]; }
	}
	TArray<TSharedPtr<FJsonValue>> StArr;
	for (int32 V : St) { StArr.Add(MakeShared<FJsonValueNumber>(V)); }
	Rec->SetArrayField(TEXT("states"), StArr);
	TSharedRef<FJsonObject> Kills = MakeShared<FJsonObject>();
	for (const TPair<int32, int32>& Pair : KillsByMonster) { Kills->SetNumberField(FString::FromInt(Pair.Key), Pair.Value); }
	Rec->SetObjectField(TEXT("kills"), Kills);
	Rec->SetNumberField(TEXT("points"), GrantedPoints);
	Rec->SetNumberField(TEXT("class_tier"), ClassChangeTier);
	Rec->SetNumberField(TEXT("hero"), bHero ? 1 : 0);
	Rec->SetNumberField(TEXT("combo"), bCombo ? 1 : 0);
	OutArr.Add(MakeShared<FJsonValueObject>(Rec));
	TSharedRef<FJsonObject> OutRoot = MakeShared<FJsonObject>();
	OutRoot->SetArrayField(TEXT("records"), OutArr);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(OutRoot, Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(StoreFile), true);
	const bool bOk = FFileHelper::SaveStringToFile(Out, *StoreFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	if (bOk) { const_cast<UAoaOriginalQuestSubsystem*>(this)->PersistLast = FString::Printf(TEXT("localSave=ok account=%s char=%s"), *Account, *Character); }
	return bOk;
}

void UAoaOriginalQuestSubsystem::PersistProgress(AAoaCharacter* Player)
{
	AAoaCharacter* P = ResolvePlayer(Player);
	const FString Acc = ResolveAccount(P);
	const FString Char = ResolveCharacter(P);
	SaveStoreRecord(Acc, Char);
	if (bPersistServer)
	{
		if (Socket && bServerRegistered)
		{
			if (SendQuestSave(Acc, Char)) { bServerDirty = false; }
			else { bServerDirty = true; }
		}
		else
		{
			bServerDirty = true;
		}
	}
}

bool UAoaOriginalQuestSubsystem::SaveProgress(AAoaCharacter* Player)
{
	AAoaCharacter* P = ResolvePlayer(Player);
	const FString Acc = ResolveAccount(P);
	const FString Char = ResolveCharacter(P);
	const bool bOk = SaveStoreRecord(Acc, Char);
	if (bPersistServer)
	{
		if (Socket && bServerRegistered && SendQuestSave(Acc, Char)) { bServerDirty = false; } else { bServerDirty = true; }
	}
	return bOk;
}

bool UAoaOriginalQuestSubsystem::LoadProgress(AAoaCharacter* Player)
{
	AAoaCharacter* P = ResolvePlayer(Player);
	const FString Acc = ResolveAccount(P);
	const FString Char = ResolveCharacter(P);
	const bool bOk = LoadStoreRecord(Acc, Char);
	if (bOk) { RefreshStates(P); }
	return bOk;
}

void UAoaOriginalQuestSubsystem::ClearMemoryOnly()
{
	States.Init(0, Quests.Num());
	KillsByMonster.Reset();
	GrantedPoints = 0;
	ClassChangeTier = 0;
	bHero = false;
	bCombo = false;
	PersistLast = TEXT("memory_cleared (sem salvar)");
}

bool UAoaOriginalQuestSubsystem::RequestServerLoad(AAoaCharacter* Player)
{
	if (!bPersistServer) { PersistLast = TEXT("serverLoad=0 persist_server_desabilitado"); return false; }
	AAoaCharacter* P = ResolvePlayer(Player);
	const FString Acc = ResolveAccount(P);
	const FString Char = ResolveCharacter(P);
	if (Socket && bServerRegistered)
	{
		bAwaitServerLoad = true;
		bServerLoadRequested = false;
		const bool bOk = SendQuestGet(Acc, Char);
		PersistLast = bOk ? FString::Printf(TEXT("serverLoad=requested account=%s char=%s"), *Acc, *Char) : FString(TEXT("serverLoad=0 send_failed"));
		return bOk;
	}
	bServerLoadRequested = true;
	NextConnectAttempt = 0.0;
	EnsureSocket();
	PersistLast = FString::Printf(TEXT("serverLoad=queued account=%s char=%s"), *Acc, *Char);
	return true;
}

FString UAoaOriginalQuestSubsystem::GetPersistenceSummary(AAoaCharacter* Player) const
{
	AAoaCharacter* P = ResolvePlayer(Player);
	return FString::Printf(TEXT("persist_save=%d persist_server=%d connected=%d registered=%d awaitingLoad=%d dirty=%d account=%s char=%s host=%s:%d counters={saves=%d loads=%d fails=%d} last=%s"),
		bPersistSave ? 1 : 0, bPersistServer ? 1 : 0, Socket ? 1 : 0, bServerRegistered ? 1 : 0, bAwaitServerLoad ? 1 : 0, bServerDirty ? 1 : 0,
		*ResolveAccount(P), *ResolveCharacter(P), *Host, Port, CounterServerSaves, CounterServerLoads, CounterServerFails, *PersistLast);
}

void UAoaOriginalQuestSubsystem::NotifyGameServerTier(AAoaCharacter* Player)
{
	AAoaCharacter* P = ResolvePlayer(Player);
	UWorld* W = P ? P->GetWorld() : nullptr;
	UAoaGameServerSubsystem* GS = W ? W->GetSubsystem<UAoaGameServerSubsystem>() : nullptr;
	if (!GS) { return; }
	const FString Char = ResolveCharacter(P);
	if (!Char.IsEmpty()) { GS->DevSetCharacterClassTier(Char, ClassChangeTier); }
	// Reapply the confirmed evolution to the live character immediately (presentation only; the raw
	// server-confirmed value stays in DataServer Quest[7]). Invalid counts for MG/DL/RF are rejected by
	// SetConfirmedClassTier and keep the last confirmed appearance.
	if (P) { P->SetConfirmedClassTier(ClassChangeTier); }
}

bool UAoaOriginalQuestSubsystem::EnsureSocket()
{
	if (Socket)
	{
		if (Socket->GetConnectionState() == SCS_Connected) { return true; }
		CloseSocket();
	}
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { return false; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(*Host, bValid);
	if (!bValid) { Addr->SetIp(TEXT("127.0.0.1"), bValid); }
	Addr->SetPort(Port);
	FSocket* S = SockSub->CreateSocket(NAME_Stream, TEXT("AoaQuestClient"), false);
	if (!S) { return false; }
	S->SetNonBlocking(false);
	if (!S->Connect(*Addr))
	{
		S->Close();
		SockSub->DestroySocket(S);
		++CounterServerFails;
		return false;
	}
	S->SetNonBlocking(true);
	Socket = S;
	NetBuffer.Reset();
	bServerRegistered = false;
	SendServerInfo();
	return true;
}

void UAoaOriginalQuestSubsystem::CloseSocket()
{
	if (Socket)
	{
		Socket->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(Socket); }
		Socket = nullptr;
	}
	NetBuffer.Reset();
	bServerRegistered = false;
}

bool UAoaOriginalQuestSubsystem::SendPacket(const TArray<uint8>& Data)
{
	if (!Socket || Data.Num() <= 0) { return false; }
	int32 Sent = 0;
	if (Socket->Send(Data.GetData(), Data.Num(), Sent) && Sent == Data.Num()) { return true; }
	CloseSocket();
	return false;
}

bool UAoaOriginalQuestSubsystem::SendServerInfo()
{
	TArray<uint8> R;
	R.SetNumZeroed(58);
	R[0] = 0xC1; R[1] = 0x3A; R[2] = 0x00; R[3] = 0;
	R[4] = 0; R[5] = 0;
	const TCHAR* Name = TEXT("AoaQuestClient");
	for (int32 i = 0; Name[i] != 0 && i < 49; ++i) { R[6 + i] = static_cast<uint8>(Name[i]); }
	R[56] = 0x85; R[57] = 0x03; // code 901
	return SendPacket(R);
}

bool UAoaOriginalQuestSubsystem::SendQuestGet(const FString& Account, const FString& Character)
{
	// C1 1C 34: pad@3 | index@4 | account@6(11) | name@17(11)
	TArray<uint8> R;
	R.SetNumZeroed(28);
	R[0] = 0xC1; R[1] = 0x1C; R[2] = 0x34;
	R[4] = 1; R[5] = 0;
	FTCHARToUTF8 A(*Account); FTCHARToUTF8 C(*Character);
	const int32 AC = FMath::Min<int32>(A.Length(), 10); if (AC > 0) { FMemory::Memcpy(R.GetData() + 6, A.Get(), AC); }
	const int32 CC = FMath::Min<int32>(C.Length(), 10); if (CC > 0) { FMemory::Memcpy(R.GetData() + 17, C.Get(), CC); }
	return SendPacket(R);
}

bool UAoaOriginalQuestSubsystem::SendQuestSave(const FString& Account, const FString& Character)
{
	// C1 4E 35: pad@3 | index@4 | account@6(11) | name@17(11) | quest[50]@28..77
	TArray<uint8> R;
	R.SetNumZeroed(78);
	R[0] = 0xC1; R[1] = 0x4E; R[2] = 0x35;
	R[4] = 1; R[5] = 0;
	FTCHARToUTF8 A(*Account); FTCHARToUTF8 C(*Character);
	const int32 AC = FMath::Min<int32>(A.Length(), 10); if (AC > 0) { FMemory::Memcpy(R.GetData() + 6, A.Get(), AC); }
	const int32 CC = FMath::Min<int32>(C.Length(), 10); if (CC > 0) { FMemory::Memcpy(R.GetData() + 17, C.Get(), CC); }
	TArray<uint8> Bytes;
	EncodeQuestBytes(Bytes);
	FMemory::Memcpy(R.GetData() + 28, Bytes.GetData(), 50);
	if (!SendPacket(R)) { ++CounterServerFails; return false; }
	++CounterServerSaves;
	PersistLast = FString::Printf(TEXT("serverSave=ok account=%s char=%s"), *Account, *Character);
	return true;
}

void UAoaOriginalQuestSubsystem::HandleNetPacket(const uint8* P, int32 Size, uint8 Head)
{
	if (Head == 0x00 && Size >= 8)
	{
		bServerRegistered = P[3] == 1;
		return;
	}
	if (Head == 0x34 && Size >= 79)
	{
		const uint8 Result = P[28];
		if (bAwaitServerLoad)
		{
			bAwaitServerLoad = false;
			bServerLoadRequested = false;
			if (Result == 1)
			{
				TArray<uint8> Bytes;
				Bytes.Append(P + 29, 50);
				DecodeQuestBytes(Bytes);
				RefreshStates(ResolvePlayer(nullptr));
				NotifyGameServerTier(ResolvePlayer(nullptr));
				++CounterServerLoads;
				PersistLast = TEXT("serverLoad=ok");
			}
			else
			{
				PersistLast = TEXT("serverLoad=not_found (result=0)");
			}
		}
	}
}

void UAoaOriginalQuestSubsystem::PollSocket()
{
	if (!Socket) { return; }
	uint8 Buf[1024];
	bool bClosed = false;
	for (int32 k = 0; k < 16; ++k)
	{
		int32 BytesRead = 0;
		if (!Socket->Recv(Buf, sizeof(Buf), BytesRead))
		{
			if (Socket->GetConnectionState() != SCS_Connected) { bClosed = true; }
			break;
		}
		if (BytesRead <= 0) { break; }
		NetBuffer.Append(Buf, BytesRead);
		int32 Offset = 0;
		while (true)
		{
			const int32 Remaining = NetBuffer.Num() - Offset;
			if (Remaining < 3) { break; }
			const uint8* P = NetBuffer.GetData() + Offset;
			const uint8 Type = P[0];
			int32 Size = 0;
			uint8 Head = 0;
			if (Type == 0xC1 || Type == 0xC3) { Size = P[1]; Head = P[2]; }
			else if (Type == 0xC2 || Type == 0xC4)
			{
				if (Remaining < 4) { break; }
				Size = (static_cast<int32>(P[1]) << 8) | P[2];
				Head = P[3];
			}
			else { NetBuffer.RemoveAt(0, NetBuffer.Num()); break; }
			if (Size < 3 || Size > 1024) { NetBuffer.RemoveAt(0, NetBuffer.Num()); break; }
			if (Remaining < Size) { break; }
			HandleNetPacket(P, Size, Head);
			Offset += Size;
		}
		if (Offset > 0) { NetBuffer.RemoveAt(0, Offset); }
	}
	if (bClosed) { CloseSocket(); }
}

void UAoaOriginalQuestSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bPersistServer) { return; }
	const double Now = FPlatformTime::Seconds();
	if (!Socket && Now >= NextConnectAttempt)
	{
		NextConnectAttempt = Now + 2.0;
		EnsureSocket();
	}
	PollSocket();
	if (Socket && bServerRegistered)
	{
		AAoaCharacter* P = ResolvePlayer(nullptr);
		if (bServerLoadRequested && !bAwaitServerLoad)
		{
			const FString Acc = ResolveAccount(P);
			const FString Char = ResolveCharacter(P);
			if (SendQuestGet(Acc, Char))
			{
				bAwaitServerLoad = true;
				bServerLoadRequested = false;
				PersistLast = FString::Printf(TEXT("serverLoad=sent account=%s char=%s"), *Acc, *Char);
			}
		}
		else if (bServerDirty)
		{
			if (SendQuestSave(ResolveAccount(P), ResolveCharacter(P))) { bServerDirty = false; }
		}
	}
}

FString UAoaOriginalQuestSubsystem::GetStatus() const
{
	AAoaCharacter* P = ResolvePlayer(nullptr);
	const_cast<UAoaOriginalQuestSubsystem*>(this)->RefreshStates(P);
	FString Out = FString::Printf(TEXT("quests=%d levelScale=%.3f playerLevel=%d points=%d classTier=%d hero=%d combo=%d kills={"), Quests.Num(), LevelScale, GetPlayerLevel(P), GrantedPoints, ClassChangeTier, bHero ? 1 : 0, bCombo ? 1 : 0);
	for (const auto& Pair : KillsByMonster) { Out += FString::Printf(TEXT("%d:%d "), Pair.Key, Pair.Value); }
	Out += TEXT("} | ");
	for (int32 i = 0; i < Quests.Num(); ++i)
	{
		static const TCHAR* Names[4] = { TEXT("Locked"), TEXT("Available"), TEXT("InProgress"), TEXT("Completed") };
		const int32 St = States.IsValidIndex(i) ? States[i] : 0;
		Out += FString::Printf(TEXT("%d:%s(Nv%d,zen%d,itens%d,abates%d,premios%d) "), Quests[i].Index, Names[FMath::Clamp(St, 0, 3)], ScaledMinLevel(Quests[i].OrigMinLevel), Quests[i].RequiredZen, Quests[i].ItemChoices.Num(), Quests[i].KillObjectives.Num(), Quests[i].RewardPoints + (Quests[i].bChange1 ? 100 : 0) + (Quests[i].bHero ? 100 : 0) + (Quests[i].bCombo ? 100 : 0) + (Quests[i].bChange2 ? 100 : 0));
	}
	Out += TEXT("| last=") + LastResult.Left(200);
	return Out;
}
