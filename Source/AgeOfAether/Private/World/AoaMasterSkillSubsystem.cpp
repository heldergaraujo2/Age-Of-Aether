#include "World/AoaMasterSkillSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Network/AoaGameClientSubsystem.h"
#include "Progression/AoaProgressionComponent.h"
#include "Social/AoaSocialComponent.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	TSharedPtr<FJsonObject> MtReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	FString MtStr(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::String) { return V->AsString(); }
		return Def;
	}

	double MtNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}

	bool MtBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}
}

void UAoaMasterSkillSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	const FString Dir = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"));
	TreeFile = FPaths::Combine(Dir, TEXT("master_skill_tree.json"));
	SkillsFile = FPaths::Combine(Dir, TEXT("skills.json"));
	StoreFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("master_tree.json")));
	ReloadConfig();
	LoadTree();
	LoadStore();
}

void UAoaMasterSkillSubsystem::Deinitialize()
{
	Nodes.Reset();
	NodeOrder.Reset();
	Records.Reset();
	Super::Deinitialize();
}

void UAoaMasterSkillSubsystem::ReloadConfig()
{
	bConfigEnabled = true;
	ClassCode = TEXT("DK");
	StartingPoints = 30;
	PointsPerLevel = 1;
	MinLevel = 0;
	DefaultAccount = TEXT("teste");
	bApplyAttributes = true;
	bApplyCombatEffects = true;
	EffectScale = 1.0;
	CooldownReductionConfig = 0.0;
	BasePrimaryConfig = FAoaPrimaryAttrs();
	BasePrimaryConfig.Strength = 100;
	BasePrimaryConfig.Dexterity = 100;
	BasePrimaryConfig.Vitality = 100;
	BasePrimaryConfig.Energy = 100;
	BasePrimaryConfig.Leadership = 100;
	EffectOverrides.Reset();
	if (const TSharedPtr<FJsonObject> Root = MtReadJson(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"))))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("master_tree"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> M = V->AsObject();
			bConfigEnabled = MtBool(M, TEXT("enabled"), true);
			const FString C = MtStr(M, TEXT("class"), TEXT("DK"));
			if (!C.IsEmpty()) { ClassCode = C.ToUpper(); }
			StartingPoints = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("starting_points"), 30.0)), 0, 100000);
			PointsPerLevel = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("points_per_level"), 1.0)), 0, 1000);
			MinLevel = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("min_level"), 0.0)), 0, 1000);
			const FString Acc = MtStr(M, TEXT("default_account"), TEXT("teste"));
			if (!Acc.IsEmpty()) { DefaultAccount = Acc; }
			bApplyAttributes = MtBool(M, TEXT("apply_attributes"), true);
			bApplyCombatEffects = MtBool(M, TEXT("apply_combat_effects"), true);
			EffectScale = FMath::Clamp(MtNum(M, TEXT("effect_scale"), 1.0), 0.0, 100.0);
			CooldownReductionConfig = FMath::Clamp(MtNum(M, TEXT("cooldown_reduction"), 0.0), 0.0, 95.0);
			BasePrimaryConfig.Strength = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("base_strength"), 100.0)), 0, 100000000);
			BasePrimaryConfig.Dexterity = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("base_dexterity"), 100.0)), 0, 100000000);
			BasePrimaryConfig.Vitality = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("base_vitality"), 100.0)), 0, 100000000);
			BasePrimaryConfig.Energy = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("base_energy"), 100.0)), 0, 100000000);
			BasePrimaryConfig.Leadership = FMath::Clamp(static_cast<int32>(MtNum(M, TEXT("base_leadership"), 100.0)), 0, 100000000);
			const TSharedPtr<FJsonValue> Ov = M->TryGetField(TEXT("effect_overrides"));
			if (Ov.IsValid() && Ov->Type == EJson::Object)
			{
				for (const auto& Pair : Ov->AsObject()->Values)
				{
					const int32 NodeId = FCString::Atoi(*FString(Pair.Key));
					if (NodeId <= 0 || !Pair.Value.IsValid()) { continue; }
					if (Pair.Value->Type == EJson::String) { EffectOverrides.Add(NodeId, Pair.Value->AsString().ToLower()); }
				}
			}
		}
	}
}

bool UAoaMasterSkillSubsystem::LoadTree()
{
	Nodes.Reset();
	NodeOrder.Reset();
	// nomes de skills (id -> name)
	TMap<int32, FString> Names;
	if (const TSharedPtr<FJsonObject> SkillRoot = MtReadJson(SkillsFile))
	{
		const TSharedPtr<FJsonValue> Arr = SkillRoot->TryGetField(TEXT("skills"));
		if (Arr.IsValid() && Arr->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& SV : Arr->AsArray())
			{
				const TSharedPtr<FJsonObject> SO = SV.IsValid() ? SV->AsObject() : nullptr;
				if (!SO.IsValid()) { continue; }
				Names.Add(static_cast<int32>(MtNum(SO, TEXT("id"), 0.0)), MtStr(SO, TEXT("name")));
			}
		}
	}
	const TSharedPtr<FJsonObject> Root = MtReadJson(TreeFile);
	if (!Root.IsValid()) { LastResult = TEXT("tree=0 reason=master_skill_tree.json ausente"); return false; }
	const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("nodes"));
	if (!Arr.IsValid() || Arr->Type != EJson::Array) { return false; }
	for (const TSharedPtr<FJsonValue>& NV : Arr->AsArray())
	{
		const TSharedPtr<FJsonObject> NO = NV.IsValid() ? NV->AsObject() : nullptr;
		if (!NO.IsValid()) { continue; }
		FNode N;
		N.Id = static_cast<int32>(MtNum(NO, TEXT("id"), 0.0));
		N.Group = static_cast<int32>(MtNum(NO, TEXT("group"), 0.0));
		N.Rank = static_cast<int32>(MtNum(NO, TEXT("rank"), 0.0));
		N.MinLevel = FMath::Max(1, static_cast<int32>(MtNum(NO, TEXT("minLevel"), 1.0)));
		N.MaxLevel = FMath::Max(1, static_cast<int32>(MtNum(NO, TEXT("maxLevel"), 20.0)));
		N.RelatedSkill = static_cast<int32>(MtNum(NO, TEXT("relatedSkill"), 0.0));
		N.ReplaceSkill = static_cast<int32>(MtNum(NO, TEXT("replaceSkill"), 0.0));
		N.ReqSkill1 = static_cast<int32>(MtNum(NO, TEXT("reqSkill1"), 0.0));
		N.ReqSkill2 = static_cast<int32>(MtNum(NO, TEXT("reqSkill2"), 0.0));
		const FString* FoundName = Names.Find(N.Id);
		N.Name = FoundName ? *FoundName : FString::Printf(TEXT("Master Skill %d"), N.Id);
		const TSharedPtr<FJsonValue> ClV = NO->TryGetField(TEXT("classes"));
		if (ClV.IsValid() && ClV->Type == EJson::Object)
		{
			for (const auto& Pair : ClV->AsObject()->Values)
			{
				const int32 Val = Pair.Value.IsValid() && Pair.Value->Type == EJson::Number ? static_cast<int32>(Pair.Value->AsNumber()) : 0;
				N.Classes.Add(FString(Pair.Key).ToUpper(), Val);
			}
		}
		const TSharedPtr<FJsonValue> ValV = NO->TryGetField(TEXT("values"));
		if (ValV.IsValid() && ValV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& VV : ValV->AsArray())
			{
				if (VV.IsValid() && VV->Type == EJson::Number) { N.Values.Add(VV->AsNumber()); }
			}
		}
		NodeOrder.Add(N.Id);
		Nodes.Add(MoveTemp(N));
	}
	return Nodes.Num() > 0;
}

bool UAoaMasterSkillSubsystem::LoadStore()
{
	Records.Reset();
	const TSharedPtr<FJsonObject> Root = MtReadJson(StoreFile);
	if (!Root.IsValid()) { return false; }
	const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("records"));
	if (Arr.IsValid() && Arr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& RV : Arr->AsArray())
		{
			const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
			if (!RO.IsValid()) { continue; }
			FRecord Rec;
			Rec.Account = MtStr(RO, TEXT("account"));
			Rec.Character = MtStr(RO, TEXT("character"));
			const TSharedPtr<FJsonValue> LV = RO->TryGetField(TEXT("learned"));
			if (LV.IsValid() && LV->Type == EJson::Object)
			{
				for (const auto& Pair : LV->AsObject()->Values)
				{
					const int32 Level = Pair.Value.IsValid() && Pair.Value->Type == EJson::Number ? static_cast<int32>(Pair.Value->AsNumber()) : 0;
					const FString KeyStr = FString(Pair.Key);
					if (Level > 0) { Rec.Learned.Add(FCString::Atoi(*KeyStr), Level); }
				}
			}
			if (!Rec.Account.IsEmpty()) { Records.Add(MoveTemp(Rec)); }
		}
	}
	return true;
}

bool UAoaMasterSkillSubsystem::SaveStore() const
{
	if (StoreFile.IsEmpty()) { return false; }
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FRecord& R : Records)
	{
		TSharedRef<FJsonObject> RO = MakeShared<FJsonObject>();
		RO->SetStringField(TEXT("account"), R.Account);
		RO->SetStringField(TEXT("character"), R.Character);
		TSharedRef<FJsonObject> LO = MakeShared<FJsonObject>();
		for (const TPair<int32, int32>& Pair : R.Learned) { LO->SetNumberField(FString::FromInt(Pair.Key), Pair.Value); }
		RO->SetObjectField(TEXT("learned"), LO);
		Arr.Add(MakeShared<FJsonValueObject>(RO));
	}
	Root->SetArrayField(TEXT("records"), Arr);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(Root, Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(StoreFile), true);
	return FFileHelper::SaveStringToFile(Out, *StoreFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

FString UAoaMasterSkillSubsystem::ResolveAccount(AAoaCharacter* Player) const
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

FString UAoaMasterSkillSubsystem::ResolveCharacter(AAoaCharacter* Player, const FString& CharacterName) const
{
	if (!CharacterName.IsEmpty()) { return CharacterName; }
	FString Name;
	if (Player)
	{
		if (const UAoaSocialComponent* Soc = Player->GetSocial()) { Name = Soc->GetPlayerName(); }
	}
	return Name.IsEmpty() ? FString(TEXT("Aventureiro")) : Name;
}

bool UAoaMasterSkillSubsystem::SetClass(const FString& InClass)
{
	static const TCHAR* Valid[] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	const FString Upper = InClass.ToUpper();
	for (const TCHAR* V : Valid) { if (Upper == V) { ClassCode = Upper; LastResult = FString::Printf(TEXT("class=%s"), *ClassCode); return true; } }
	return false;
}

int32 UAoaMasterSkillSubsystem::FindRecord(const FString& Account, const FString& Character) const
{
	for (int32 i = 0; i < Records.Num(); ++i)
	{
		if (Records[i].Account.Equals(Account, ESearchCase::IgnoreCase) && Records[i].Character.Equals(Character, ESearchCase::IgnoreCase)) { return i; }
	}
	return INDEX_NONE;
}

UAoaMasterSkillSubsystem::FRecord& UAoaMasterSkillSubsystem::FindOrCreateRecord(const FString& Account, const FString& Character)
{
	const int32 Idx = FindRecord(Account, Character);
	if (Idx >= 0) { return Records[Idx]; }
	FRecord NewRec;
	NewRec.Account = Account;
	NewRec.Character = Character;
	return Records[Records.Add(MoveTemp(NewRec))];
}

const UAoaMasterSkillSubsystem::FNode* UAoaMasterSkillSubsystem::FindNode(int32 NodeId) const
{
	for (const FNode& N : Nodes) { if (N.Id == NodeId) { return &N; } }
	return nullptr;
}

bool UAoaMasterSkillSubsystem::GetNodeInfo(int32 NodeId, FAoaMasterNodeInfo& Out) const
{
	const FNode* N = FindNode(NodeId);
	if (!N) { return false; }
	Out = FAoaMasterNodeInfo();
	Out.Id = N->Id;
	Out.Name = N->Name;
	Out.Group = N->Group;
	Out.Rank = N->Rank;
	Out.MinLevel = N->MinLevel;
	Out.MaxLevel = N->MaxLevel;
	Out.CostPoints = N->MinLevel;
	Out.ReqSkill1 = N->ReqSkill1;
	Out.ReqSkill2 = N->ReqSkill2;
	Out.RelatedSkill = N->RelatedSkill;
	const int32* ClsVal = N->Classes.Find(ClassCode);
	Out.bClassAllowed = ClsVal && *ClsVal != 0;
	Out.FirstValue = N->Values.Num() > 0 ? FString::SanitizeFloat(N->Values[0]) : FString();
	Out.MaxValue = N->Values.Num() > 0 ? FString::SanitizeFloat(N->Values.Last()) : FString();
	return true;
}

TArray<int32> UAoaMasterSkillSubsystem::GetNodesByGroup(int32 Group) const
{
	TArray<int32> Out;
	for (const FNode& N : Nodes) { if (N.Group == Group) { Out.Add(N.Id); } }
	Out.Sort([this](int32 A, int32 B)
	{
		const FNode* NA = FindNode(A);
		const FNode* NB = FindNode(B);
		if (!NA || !NB) { return A < B; }
		if (NA->Rank != NB->Rank) { return NA->Rank < NB->Rank; }
		return NA->Id < NB->Id;
	});
	return Out;
}

int32 UAoaMasterSkillSubsystem::GetLearnedLevel(const FString& Account, const FString& Character, int32 NodeId) const
{
	const int32 Idx = FindRecord(Account, Character);
	if (Idx < 0) { return 0; }
	const int32* Found = Records[Idx].Learned.Find(NodeId);
	return Found ? *Found : 0;
}

int32 UAoaMasterSkillSubsystem::GetSpentPoints(const FString& Account, const FString& Character) const
{
	const int32 Idx = FindRecord(Account, Character);
	if (Idx < 0) { return 0; }
	int32 Spent = 0;
	for (const TPair<int32, int32>& Pair : Records[Idx].Learned)
	{
		const FNode* N = FindNode(Pair.Key);
		if (N) { Spent += Pair.Value * N->MinLevel; }
	}
	return Spent;
}

int32 UAoaMasterSkillSubsystem::GetTotalPoints(AAoaCharacter* Player) const
{
	if (!bConfigEnabled) { return 0; }
	int32 Level = 1;
	if (Player)
	{
		if (const UAoaProgressionComponent* Prog = Player->FindComponentByClass<UAoaProgressionComponent>()) { Level = Prog->GetLevel(); }
	}
	if (Level < MinLevel) { return 0; }
	return FMath::Max(0, StartingPoints + PointsPerLevel * (Level - MinLevel));
}

int32 UAoaMasterSkillSubsystem::GetAvailablePoints(AAoaCharacter* Player) const
{
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player);
	return FMath::Max(0, GetTotalPoints(Player) - GetSpentPoints(Acc, Char));
}

bool UAoaMasterSkillSubsystem::CheckPrereqs(const FRecord* Rec, const FNode& Node, FString& OutWhy) const
{
	if (Node.Rank > 1)
	{
		bool bRankOk = false;
		if (Rec)
		{
			for (const TPair<int32, int32>& Pair : Rec->Learned)
			{
				if (Pair.Value <= 0) { continue; }
				const FNode* Other = FindNode(Pair.Key);
				if (Other && Other->Group == Node.Group && Other->Rank == Node.Rank - 1) { bRankOk = true; break; }
			}
		}
		if (!bRankOk)
		{
			OutWhy = FString::Printf(TEXT("requer_rank_%d_no_grupo_%d"), Node.Rank - 1, Node.Group);
			return false;
		}
	}
	if (Node.ReqSkill1 > 0 && (!Rec || GetLearnedLevel(Rec->Account, Rec->Character, Node.ReqSkill1) <= 0))
	{
		OutWhy = FString::Printf(TEXT("requer_skill_%d"), Node.ReqSkill1);
		return false;
	}
	if (Node.ReqSkill2 > 0 && (!Rec || GetLearnedLevel(Rec->Account, Rec->Character, Node.ReqSkill2) <= 0))
	{
		OutWhy = FString::Printf(TEXT("requer_skill_%d"), Node.ReqSkill2);
		return false;
	}
	return true;
}

FString UAoaMasterSkillSubsystem::GetNodeStatusText(AAoaCharacter* Player, int32 NodeId) const
{
	const FNode* N = FindNode(NodeId);
	if (!N) { return TEXT("no inexistente"); }
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player);
	const int32 Cur = GetLearnedLevel(Acc, Char, NodeId);
	const int32* ClsVal = N->Classes.Find(ClassCode);
	const bool bClassOk = ClsVal && *ClsVal != 0;
	FString Extra;
	if (!bClassOk) { Extra += TEXT(" [classe nao permitida]"); }
	const int32 Idx = FindRecord(Acc, Char);
	FString Why;
	if (Cur <= 0 && !CheckPrereqs(Idx >= 0 ? &Records[Idx] : nullptr, *N, Why)) { Extra += FString::Printf(TEXT(" [requer %s]"), *Why); }
	return FString::Printf(TEXT("%s (id %d) g%d r%d | nivel %d/%d | custo %d pts | req %d/%d%s"),
		*N->Name, N->Id, N->Group, N->Rank, Cur, N->MaxLevel, N->MinLevel, N->ReqSkill1, N->ReqSkill2, *Extra);
}

FString UAoaMasterSkillSubsystem::GetSummary(AAoaCharacter* Player) const
{
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player);
	const int32 LearnedNodes = [&]() { const int32 Idx = FindRecord(Acc, Char); return Idx >= 0 ? Records[Idx].Learned.Num() : 0; }();
	const int32 Level = Player ? (Player->FindComponentByClass<UAoaProgressionComponent>() ? Player->FindComponentByClass<UAoaProgressionComponent>()->GetLevel() : 1) : 1;
	return FString::Printf(TEXT("enabled=%d class=%s level=%d minLevel=%d totalPoints=%d spent=%d available=%d learnedNodes=%d nodes=%d account=%s char=%s | %s"),
		bConfigEnabled ? 1 : 0, *ClassCode, Level, MinLevel, GetTotalPoints(Player), GetSpentPoints(Acc, Char), GetAvailablePoints(Player),
		LearnedNodes, Nodes.Num(), *Acc, *Char, *LastResult);
}

FString UAoaMasterSkillSubsystem::GetGroupSummary(AAoaCharacter* Player, int32 Group, int32 Page, int32 PerPage) const
{
	const TArray<int32> Ids = GetNodesByGroup(Group);
	const int32 Pages = FMath::Max(1, (Ids.Num() + FMath::Max(1, PerPage) - 1) / FMath::Max(1, PerPage));
	Page = FMath::Clamp(Page, 0, Pages - 1);
	FString Out = FString::Printf(TEXT("group=%d nodes=%d page=%d/%d | "), Group, Ids.Num(), Page + 1, Pages);
	const int32 Start = Page * PerPage;
	for (int32 i = Start; i < Ids.Num() && i < Start + PerPage; ++i)
	{
		Out += GetNodeStatusText(Player, Ids[i]) + TEXT("; ");
	}
	return Out;
}

FString UAoaMasterSkillSubsystem::LearnNode(AAoaCharacter* Player, int32 NodeId, const FString& CharacterName)
{
	if (!bConfigEnabled) { LastResult = TEXT("learn=0 reason=master_tree_desabilitada"); return LastResult; }
	const FNode* N = FindNode(NodeId);
	if (!N) { LastResult = FString::Printf(TEXT("learn=0 reason=no_%d_inexistente"), NodeId); return LastResult; }
	const int32* ClsVal = N->Classes.Find(ClassCode);
	if (!ClsVal || *ClsVal == 0) { LastResult = FString::Printf(TEXT("learn=0 id=%d reason=classe_%s_nao_permitida"), NodeId, *ClassCode); return LastResult; }
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player, CharacterName);
	const int32 RecIdx = FindRecord(Acc, Char);
	FString Why;
	if (!CheckPrereqs(RecIdx >= 0 ? &Records[RecIdx] : nullptr, *N, Why))
	{
		LastResult = FString::Printf(TEXT("learn=0 id=%d reason=%s"), NodeId, *Why);
		return LastResult;
	}
	const int32 Cur = GetLearnedLevel(Acc, Char, NodeId);
	if (Cur >= N->MaxLevel) { LastResult = FString::Printf(TEXT("learn=0 id=%d reason=nivel_maximo (%d/%d)"), NodeId, Cur, N->MaxLevel); return LastResult; }
	const int32 Cost = N->MinLevel;
	const int32 Avail = GetAvailablePoints(Player);
	if (Avail < Cost) { LastResult = FString::Printf(TEXT("learn=0 id=%d reason=pontos_insuficientes (precisa %d, tem %d)"), NodeId, Cost, Avail); return LastResult; }
	FRecord& Rec = FindOrCreateRecord(Acc, Char);
	Rec.Learned.FindOrAdd(NodeId) = Cur + 1;
	SaveStore();
	ApplyAttributeEffects(Player);
	const bool bSynced = SyncToServer(Player).StartsWith(TEXT("master_sync=1"));
	LastResult = FString::Printf(TEXT("learn=ok id=%d name=%s lvl=%d/%d cost=%d available=%d spent=%d total=%d sync=%d"),
		NodeId, *N->Name, Cur + 1, N->MaxLevel, Cost, GetAvailablePoints(Player), GetSpentPoints(Acc, Char), GetTotalPoints(Player), bSynced ? 1 : 0);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[MasterTree]: %s"), *LastResult);
	return LastResult;
}

FString UAoaMasterSkillSubsystem::UnlearnNode(AAoaCharacter* Player, int32 NodeId, const FString& CharacterName)
{
	const FNode* N = FindNode(NodeId);
	if (!N) { LastResult = FString::Printf(TEXT("unlearn=0 reason=no_%d_inexistente"), NodeId); return LastResult; }
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player, CharacterName);
	const int32 RecIdx = FindRecord(Acc, Char);
	if (RecIdx < 0) { LastResult = FString::Printf(TEXT("unlearn=0 id=%d reason=nao_aprendido"), NodeId); return LastResult; }
	FRecord& Rec = Records[RecIdx];
	const int32* CurPtr = Rec.Learned.Find(NodeId);
	if (!CurPtr || *CurPtr <= 0) { LastResult = FString::Printf(TEXT("unlearn=0 id=%d reason=nao_aprendido"), NodeId); return LastResult; }
	// bloqueia remocao se outro no aprendido depende deste (mesmo grupo rank+1, ou reqSkill1/2)
	for (const TPair<int32, int32>& Pair : Rec.Learned)
	{
		if (Pair.Key == NodeId || Pair.Value <= 0) { continue; }
		const FNode* Other = FindNode(Pair.Key);
		if (!Other) { continue; }
		if (Other->ReqSkill1 == NodeId || Other->ReqSkill2 == NodeId) { LastResult = FString::Printf(TEXT("unlearn=0 id=%d reason=dependencia_no_%d"), NodeId, Other->Id); return LastResult; }
		if (Other->Group == N->Group && Other->Rank == N->Rank + 1) { LastResult = FString::Printf(TEXT("unlearn=0 id=%d reason=dependencia_rank_no_%d"), NodeId, Other->Id); return LastResult; }
	}
	const int32 NewLevel = *CurPtr - 1;
	if (NewLevel <= 0) { Rec.Learned.Remove(NodeId); } else { Rec.Learned[NodeId] = NewLevel; }
	SaveStore();
	ApplyAttributeEffects(Player);
	const bool bSynced = SyncToServer(Player).StartsWith(TEXT("master_sync=1"));
	LastResult = FString::Printf(TEXT("unlearn=ok id=%d lvl=%d available=%d sync=%d"), NodeId, NewLevel, GetAvailablePoints(Player), bSynced ? 1 : 0);
	return LastResult;
}

FString UAoaMasterSkillSubsystem::ResetCharacter(AAoaCharacter* Player, const FString& CharacterName)
{
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player, CharacterName);
	const int32 Idx = FindRecord(Acc, Char);
	if (Idx >= 0) { Records.RemoveAt(Idx); SaveStore(); }
	ApplyAttributeEffects(Player);
	const bool bSynced = SyncToServer(Player).StartsWith(TEXT("master_sync=1"));
	LastResult = FString::Printf(TEXT("reset=ok account=%s char=%s sync=%d"), *Acc, *Char, bSynced ? 1 : 0);
	return LastResult;
}

// ---------------------------------------------------------------- UE-CP-100: sincronizacao com o DataServer (MasterSkillTree 0x0D via GameServer)

FString UAoaMasterSkillSubsystem::SyncToServer(AAoaCharacter* Player)
{
	UWorld* W = GetWorld();
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!GC || !GC->IsConnected() || GC->GetSessionState() != 3)
	{
		LastResult = TEXT("master_sync=0 reason=sem_sessao_no_jogo");
		return LastResult;
	}
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player);
	const int32 Idx = FindRecord(Acc, Char);
	TArray<int32> NodeIds; TArray<int32> Levels;
	if (Idx >= 0)
	{
		for (const TPair<int32, int32>& Pair : Records[Idx].Learned)
		{
			if (Pair.Value <= 0) { continue; }
			NodeIds.Add(Pair.Key); Levels.Add(Pair.Value);
		}
	}
	int32 PlayerLevel = 1;
	if (Player)
	{
		if (const UAoaProgressionComponent* Prog = Player->FindComponentByClass<UAoaProgressionComponent>()) { PlayerLevel = Prog->GetLevel(); }
	}
	// UE: MasterLevel = nivel do personagem alem de master_tree.min_level; MasterPoint = pontos disponiveis; MasterExperience = 0 (sem exp Master no UE)
	const int32 MasterLevel = FMath::Max(0, PlayerLevel - MinLevel);
	const int32 MasterPoint = GetAvailablePoints(Player);
	const bool bSent = GC->RequestMasterStatePush(MasterLevel, MasterPoint, 0, NodeIds, Levels);
	LastResult = FString::Printf(TEXT("master_sync=%d account=%s char=%s level=%d point=%d nodes=%d"), bSent ? 1 : 0, *Acc, *Char, MasterLevel, MasterPoint, NodeIds.Num());
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[MasterTree]: %s"), *LastResult);
	return LastResult;
}

FString UAoaMasterSkillSubsystem::PullFromServer(AAoaCharacter* Player)
{
	UWorld* W = GetWorld();
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!GC || !GC->HasMasterState())
	{
		LastResult = TEXT("master_pull=0 reason=sem_estado_do_servidor");
		return LastResult;
	}
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player, FString());
	const TArray<int32> Ids = GC->GetMasterSkillNodeIds();
	const TArray<int32> Lvls = GC->GetMasterSkillLevels();
	TMap<int32, int32> NewLearned;
	int32 Ignored = 0;
	for (int32 i = 0; i < Ids.Num() && i < Lvls.Num(); ++i)
	{
		const FNode* N = FindNode(Ids[i]);
		if (!N || Lvls[i] <= 0) { ++Ignored; continue; }
		NewLearned.Add(Ids[i], Lvls[i]);
	}
	Records.RemoveAll([&Acc, &Char](const FRecord& R) { return R.Account.Equals(Acc, ESearchCase::IgnoreCase) && R.Character.Equals(Char, ESearchCase::IgnoreCase); });
	if (NewLearned.Num() > 0)
	{
		FRecord& Rec = FindOrCreateRecord(Acc, Char);
		Rec.Learned = MoveTemp(NewLearned);
	}
	SaveStore();
	ApplyAttributeEffects(Player);
	LastResult = FString::Printf(TEXT("master_pull=ok account=%s char=%s server_level=%d server_point=%d server_experience=%lld skills=%d applied=%d ignored=%d"), *Acc, *Char, GC->GetMasterLevel(), GC->GetMasterPoints(), GC->GetMasterExperience(), Ids.Num(), Ids.Num() - Ignored, Ignored);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[MasterTree]: %s"), *LastResult);
	return LastResult;
}

FString UAoaMasterSkillSubsystem::GetServerStateText(AAoaCharacter* Player) const
{
	const UWorld* W = GetWorld();
	const UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	return GC ? GC->GetMasterStateSummary() : FString(TEXT("gameclient=null"));
}

// ---------------------------------------------------------------- Efeitos de atributo da Arvore Master

FAoaPrimaryAttrs UAoaMasterSkillSubsystem::GetBasePrimaryConfig() const
{
	return BasePrimaryConfig;
}

UAoaMasterSkillSubsystem::EEffect UAoaMasterSkillSubsystem::ParseEffectCategory(const FString& Name)
{
	const FString L = Name.ToLower();
	if (L == TEXT("max_hp") || L == TEXT("maxhp") || L == TEXT("hp")) { return EEffect::MaxHP; }
	if (L == TEXT("max_mana") || L == TEXT("maxmana") || L == TEXT("mp") || L == TEXT("mana")) { return EEffect::MaxMana; }
	if (L == TEXT("attack") || L == TEXT("atk")) { return EEffect::Attack; }
	if (L == TEXT("defense") || L == TEXT("def") || L == TEXT("defence")) { return EEffect::Defense; }
	if (L == TEXT("strength") || L == TEXT("str")) { return EEffect::Strength; }
	if (L == TEXT("dexterity") || L == TEXT("dex") || L == TEXT("agility")) { return EEffect::Dexterity; }
	if (L == TEXT("vitality") || L == TEXT("vit")) { return EEffect::Vitality; }
	if (L == TEXT("energy") || L == TEXT("ene")) { return EEffect::Energy; }
	if (L == TEXT("leadership") || L == TEXT("lead") || L == TEXT("command")) { return EEffect::Leadership; }
	if (L == TEXT("defense_by_leadership") || L == TEXT("def_by_leadership")) { return EEffect::DefenseByLeadership; }
	if (L == TEXT("critical_damage_rate") || L == TEXT("crit")) { return EEffect::CriticalDamageRate; }
	if (L == TEXT("double_damage_rate") || L == TEXT("double")) { return EEffect::DoubleDamageRate; }
	if (L == TEXT("excellent_damage_rate") || L == TEXT("excellent")) { return EEffect::ExcellentDamageRate; }
	if (L == TEXT("ignore_defense_rate") || L == TEXT("ignore_defense")) { return EEffect::IgnoreDefenseRate; }
	if (L == TEXT("reflect_damage") || L == TEXT("reflect")) { return EEffect::ReflectDamage; }
	if (L == TEXT("ice_storm_enhanced") || L == TEXT("icestorm_enhanced")) { return EEffect::IceStormEnhanced; }
	if (L == TEXT("fire_burst_enhanced") || L == TEXT("fireburst_enhanced")) { return EEffect::FireBurstEnhanced; }
	if (L == TEXT("earthquake_enhanced")) { return EEffect::EarthquakeEnhanced; }
	if (L == TEXT("mana_cost_reduction") || L == TEXT("mana_reduction")) { return EEffect::ManaCostReduction; }
	if (L == TEXT("cooldown_reduction") || L == TEXT("cooldown")) { return EEffect::CooldownReduction; }
	if (L == TEXT("wing_defense")) { return EEffect::WingDefense; }
	if (L == TEXT("wing_damage")) { return EEffect::WingDamage; }
	if (L == TEXT("shield_defense")) { return EEffect::ShieldDefense; }
	if (L == TEXT("weapon_damage_sword") || L == TEXT("sword_damage")) { return EEffect::WeaponDamageSword; }
	if (L == TEXT("weapon_damage_mace") || L == TEXT("mace_damage")) { return EEffect::WeaponDamageMace; }
	if (L == TEXT("weapon_damage_spear") || L == TEXT("spear_damage")) { return EEffect::WeaponDamageSpear; }
	if (L == TEXT("weapon_damage_staff") || L == TEXT("staff_damage")) { return EEffect::WeaponDamageStaff; }
	if (L == TEXT("weapon_damage_bow") || L == TEXT("bow_damage")) { return EEffect::WeaponDamageBow; }
	if (L == TEXT("skill_damage")) { return EEffect::SkillDamage; }
	return EEffect::None;
}

UAoaMasterSkillSubsystem::EEffect UAoaMasterSkillSubsystem::EffectCategoryForNode(int32 NodeId) const
{
	// override configuravel (runtime.json -> master_tree.effect_overrides -> { "<nodeId>": "attack|defense|..." })
	if (const FString* Ov = EffectOverrides.Find(NodeId))
	{
		return ParseEffectCategory(*Ov);
	}
	// Mapeamento padrao derivado do CMasterSkillTree::InsertOption original (S6, MasterSkillTree.h 300..617):
	//  - atributos primarios: 317/595 energia, 318/596 vitalidade, 319/597 destreza, 320/598 forca, 506 lideranca;
	//  - vida/mana/defesa/ataque incondicionais (dano fisico+mago unificados no ataque efetivo do Unreal).
	switch (NodeId)
	{
	case 334: case 600: return EEffect::MaxHP;
	case 338: case 601: return EEffect::MaxMana;
	case 309: case 587: return EEffect::Defense;
	case 335: case 361: case 364: case 386: case 405: case 407:
	case 421: case 442: case 443: case 457: case 471: case 473:
	case 485: case 488: case 513: case 607: case 609: return EEffect::Attack;
	case 317: case 595: return EEffect::Energy;
	case 318: case 596: return EEffect::Vitality;
	case 319: case 597: return EEffect::Dexterity;
	case 320: case 598: return EEffect::Strength;
	case 506: return EEffect::Leadership;
	case 533: return EEffect::DefenseByLeadership;
	// combate: criticos/duplo/excelente/ignorar defesa/reflexo e reducao de consumo de mana
	case 366: case 610: return EEffect::CriticalDamageRate;
	case 369: case 613: return EEffect::ExcellentDamageRate;
	case 370: case 614: return EEffect::DoubleDamageRate;
	case 371: case 615: return EEffect::IgnoreDefenseRate;
	case 316: case 594: return EEffect::ReflectDamage;
	case 393: return EEffect::IceStormEnhanced;
	case 514: return EEffect::FireBurstEnhanced;
	case 516: return EEffect::EarthquakeEnhanced;
	case 357: case 604: return EEffect::ManaCostReduction;
	// condicionais por equipamento: asas (defesa/dano), escudo (defesa) e tipo de arma (secao do item)
	case 322: case 375: case 410: case 446: case 476: case 505: return EEffect::WingDefense;
	case 324: case 377: case 412: case 447: case 478: case 507: return EEffect::WingDamage;
	case 399: case 402: case 437: case 440: case 528: case 532: return EEffect::ShieldDefense;
	case 348: case 349: case 352: case 353: return EEffect::WeaponDamageSword;
	case 350: case 354: case 527: case 531: return EEffect::WeaponDamageMace;
	case 351: case 355: return EEffect::WeaponDamageSpear;
	case 397: case 398: case 400: case 401: case 465: case 466: case 467: case 468: return EEffect::WeaponDamageStaff;
	case 435: case 436: case 438: case 439: return EEffect::WeaponDamageBow;
	default: return EEffect::None;
	}
}

void UAoaMasterSkillSubsystem::ComputeAttributeEffects(AAoaCharacter* Player, FAoaAttrMods& OutMods, FAoaPrimaryAttrs& OutPrimary, FString* OutDetail) const
{
	OutMods = FAoaAttrMods();
	OutPrimary = FAoaPrimaryAttrs();
	if (!bConfigEnabled || !bApplyAttributes) { if (OutDetail) { *OutDetail = TEXT("apply=0"); } return; }
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player);
	const int32 Idx = FindRecord(Acc, Char);
	if (Idx < 0) { if (OutDetail) { *OutDetail = TEXT("apply=1 nodes=0"); } return; }
	double Atk = 0, Def = 0, Hp = 0, Mp = 0;
	double Str = 0, Dex = 0, Vit = 0, Ene = 0, Lead = 0;
	int32 LearnedUsed = 0;
	TArray<double> LeadDivs;
	// estado do equipamento para os bonus condicionais (asas/escudo/tipo de arma pela secao do MuItemId)
	bool bHasWings = false, bHasShield = false;
	int32 WeaponSection = -1;
	if (Player)
	{
		if (const UAoaEquipmentComponent* Eq = Player->GetEquipment())
		{
			for (const FAoaEquippedEntry& Entry : Eq->GetEquippedEntriesCopy())
			{
				if (Entry.Slot == EAoaEquipmentSlot::Wings) { bHasWings = true; }
				else if (Entry.Slot == EAoaEquipmentSlot::Shield) { bHasShield = true; }
				else if (Entry.Slot == EAoaEquipmentSlot::Weapon)
				{
					const FAoaItemDefinition* D = FAoaItemRegistry::Find(Entry.DefinitionId);
					if (D && D->MuItemId >= 0) { WeaponSection = D->MuItemId / 512; }
				}
			}
		}
	}
	const TArray<TPair<int32, int32>> LearnedCopy = Records[Idx].Learned.Array();
	for (const TPair<int32, int32>& Pair : LearnedCopy)
	{
		if (Pair.Value <= 0) { continue; }
		const FNode* N = FindNode(Pair.Key);
		if (!N) { continue; }
		const EEffect Cat = EffectCategoryForNode(N->Id);
		if (Cat == EEffect::None) { continue; }
		const int32 LvlIdx = FMath::Clamp(Pair.Value - 1, 0, N->Values.Num() - 1);
		const double Raw = N->Values.IsValidIndex(LvlIdx) ? N->Values[LvlIdx] : 0.0;
		const double Scaled = Raw * EffectScale;
		bool bUsed = true;
		switch (Cat)
		{
		case EEffect::MaxHP: Hp += FMath::RoundToDouble(Scaled); break;
		case EEffect::MaxMana: Mp += FMath::RoundToDouble(Scaled); break;
		case EEffect::Attack: Atk += FMath::RoundToDouble(Scaled); break;
		case EEffect::Defense: Def += FMath::RoundToDouble(Scaled); break;
		case EEffect::Strength: Str += FMath::RoundToDouble(Scaled); break;
		case EEffect::Dexterity: Dex += FMath::RoundToDouble(Scaled); break;
		case EEffect::Vitality: Vit += FMath::RoundToDouble(Scaled); break;
		case EEffect::Energy: Ene += FMath::RoundToDouble(Scaled); break;
		case EEffect::Leadership: Lead += FMath::RoundToDouble(Scaled); break;
		case EEffect::DefenseByLeadership: LeadDivs.Add(FMath::Max(1.0, FMath::RoundToDouble(Scaled))); break;
		// condicionais: so somam quando o equipamento exigido esta equipado
		case EEffect::WingDefense: if (bHasWings) { Def += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		case EEffect::WingDamage: if (bHasWings) { Atk += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		case EEffect::ShieldDefense: if (bHasShield) { Def += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		case EEffect::WeaponDamageSword: if (WeaponSection == 0) { Atk += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		case EEffect::WeaponDamageMace: if (WeaponSection == 2) { Atk += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		case EEffect::WeaponDamageSpear: if (WeaponSection == 3) { Atk += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		case EEffect::WeaponDamageStaff: if (WeaponSection == 5) { Atk += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		case EEffect::WeaponDamageBow: if (WeaponSection == 4) { Atk += FMath::RoundToDouble(Scaled); } else { bUsed = false; } break;
		default: bUsed = false; break;
		}
		if (bUsed) { ++LearnedUsed; }
	}
	OutMods.MaxHP = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Hp)));
	OutMods.MaxMana = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Mp)));
	OutMods.Attack = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Atk)));
	OutMods.Defense = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Def)));
	OutPrimary.Strength = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Str)));
	OutPrimary.Dexterity = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Dex)));
	OutPrimary.Vitality = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Vit)));
	OutPrimary.Energy = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Ene)));
	OutPrimary.Leadership = FMath::Max(0, static_cast<int32>(FMath::RoundToDouble(Lead)));
	if (LeadDivs.Num() > 0)
	{
		// MASTER_SKILL_ADD_DEFENSE_BY_LEADERSHIP: Defense += (Leadership + AddLeadership) / value
		const int32 EffLead = FMath::Max(0, BasePrimaryConfig.Leadership + OutPrimary.Leadership);
		int32 ExtraDef = 0;
		for (double Div : LeadDivs) { ExtraDef += FMath::FloorToInt(static_cast<double>(EffLead) / Div); }
		OutMods.Defense += ExtraDef;
	}
	if (OutDetail)
	{
		*OutDetail = FString::Printf(TEXT("apply=1 scale=%.2f nodes=%d attack=+%d defense=+%d max_hp=+%d max_mana=+%d str=+%d dex=+%d vit=+%d ene=+%d lead=+%d"),
			EffectScale, LearnedUsed, OutMods.Attack, OutMods.Defense, OutMods.MaxHP, OutMods.MaxMana,
			OutPrimary.Strength, OutPrimary.Dexterity, OutPrimary.Vitality, OutPrimary.Energy, OutPrimary.Leadership);
	}
}

void UAoaMasterSkillSubsystem::ApplyAttributeEffects(AAoaCharacter* Player)
{
	if (!Player) { return; }
	UAoaAttributeComponent* Attr = Player->GetAttributes();
	if (!Attr) { return; }
	Attr->SetBasePrimary(GetBasePrimaryConfig());
	FAoaAttrMods Mods;
	FAoaPrimaryAttrs Primary;
	ComputeAttributeEffects(Player, Mods, Primary);
	Attr->SetMasterMods(Mods, Primary);
}

FString UAoaMasterSkillSubsystem::GetEffectsText(AAoaCharacter* Player) const
{
	FAoaAttrMods Mods;
	FAoaPrimaryAttrs Primary;
	FString Detail;
	ComputeAttributeEffects(Player, Mods, Primary, &Detail);
	FString Eff;
	if (Player)
	{
		if (const UAoaAttributeComponent* A = Player->GetAttributes())
		{
			const FAoaPrimaryAttrs P = A->GetEffectivePrimary();
			const FAoaAttrSet E = A->GetEffectiveAttributes();
			Eff = FString::Printf(TEXT(" | effective str=%d dex=%d vit=%d ene=%d lead=%d atk=%d def=%d maxhp=%d maxmana=%d"),
				P.Strength, P.Dexterity, P.Vitality, P.Energy, P.Leadership, E.Attack, E.Defense, E.MaxHP, E.MaxMana);
		}
	}
	const FString BaseLine = FString::Printf(TEXT(" | base str=%d dex=%d vit=%d ene=%d lead=%d"),
		BasePrimaryConfig.Strength, BasePrimaryConfig.Dexterity, BasePrimaryConfig.Vitality, BasePrimaryConfig.Energy, BasePrimaryConfig.Leadership);
	return Detail + BaseLine + Eff + TEXT(" | ") + GetCombatEffectsText(Player);
}

void UAoaMasterSkillSubsystem::ComputeCombatEffects(AAoaCharacter* Player, FAoaMasterCombatEffects& Out) const
{
	Out = FAoaMasterCombatEffects();
	if (!bConfigEnabled || !bApplyCombatEffects) { return; }
	const FString Acc = ResolveAccount(Player);
	const FString Char = ResolveCharacter(Player);
	const int32 Idx = FindRecord(Acc, Char);
	if (Idx < 0) { Out.CooldownReductionPct = static_cast<float>(CooldownReductionConfig); return; }
	double Crit = 0, Double = 0, Exc = 0, Ignore = 0, Reflect = 0, ManaRed = 0, CdRed = 0;
	double IceStormEnh = 0, FireBurstEnh = 0, EarthquakeEnh = 0;
	TMap<int32, double> SkillMap;
	double SkillAll = 0;
	const TArray<TPair<int32, int32>> LearnedCopy = Records[Idx].Learned.Array();
	for (const TPair<int32, int32>& Pair : LearnedCopy)
	{
		if (Pair.Value <= 0) { continue; }
		const FNode* N = FindNode(Pair.Key);
		if (!N) { continue; }
		const EEffect Cat = EffectCategoryForNode(N->Id);
		// nos "Improved/Enhanced/Mastered" de skill tem RelatedSkill = id original da skill (skills.json)
		const bool bSkillImprove = N->RelatedSkill > 0 && N->RelatedSkill != N->Id;
		if (Cat == EEffect::None && !bSkillImprove) { continue; }
		const int32 LvlIdx = FMath::Clamp(Pair.Value - 1, 0, N->Values.Num() - 1);
		const double Raw = N->Values.IsValidIndex(LvlIdx) ? N->Values[LvlIdx] : 0.0;
		const double Scaled = Raw * EffectScale;
		if (Cat == EEffect::SkillDamage)
		{
			if (bSkillImprove) { SkillMap.FindOrAdd(N->RelatedSkill) += Scaled; } else { SkillAll += Scaled; }
			continue;
		}
		// 393/514/516 sao procs Enhanced (controlam stun/imobilizacao), nao dano % adicional da skill
		const bool bControlEnh = Cat == EEffect::IceStormEnhanced || Cat == EEffect::FireBurstEnhanced || Cat == EEffect::EarthquakeEnhanced;
		if (bSkillImprove && !bControlEnh)
		{
			// RelatedSkill == id da skill, mas sem categoria de atributo: efeito de dano % daquela skill
			SkillMap.FindOrAdd(N->RelatedSkill) += Scaled;
			continue;
		}
		switch (Cat)
		{
		case EEffect::CriticalDamageRate: Crit += FMath::RoundToDouble(Scaled); break;
		case EEffect::DoubleDamageRate: Double += FMath::RoundToDouble(Scaled); break;
		case EEffect::ExcellentDamageRate: Exc += FMath::RoundToDouble(Scaled); break;
		case EEffect::IgnoreDefenseRate: Ignore += FMath::RoundToDouble(Scaled); break;
		case EEffect::ReflectDamage: Reflect += FMath::RoundToDouble(Scaled); break;
		case EEffect::IceStormEnhanced: IceStormEnh += FMath::RoundToDouble(Scaled); break;
		case EEffect::FireBurstEnhanced: FireBurstEnh += FMath::RoundToDouble(Scaled); break;
		case EEffect::EarthquakeEnhanced: EarthquakeEnh += FMath::RoundToDouble(Scaled); break;
		case EEffect::ManaCostReduction: ManaRed += FMath::RoundToDouble(Scaled); break;
		case EEffect::CooldownReduction: CdRed += FMath::RoundToDouble(Scaled); break;
		default: break;
		}
	}
	Out.CriticalDamageRate = static_cast<float>(FMath::Clamp(Crit, 0.0, 100.0));
	Out.DoubleDamageRate = static_cast<float>(FMath::Clamp(Double, 0.0, 100.0));
	Out.ExcellentDamageRate = static_cast<float>(FMath::Clamp(Exc, 0.0, 100.0));
	Out.IgnoreDefenseRate = static_cast<float>(FMath::Clamp(Ignore, 0.0, 100.0));
	Out.ReflectDamagePct = static_cast<float>(FMath::Clamp(Reflect, 0.0, 200.0));
	Out.IceStormEnhancedRate = static_cast<float>(FMath::Clamp(IceStormEnh, 0.0, 100.0));
	Out.FireBurstEnhancedRate = static_cast<float>(FMath::Clamp(FireBurstEnh, 0.0, 100.0));
	Out.EarthquakeEnhancedRate = static_cast<float>(FMath::Clamp(EarthquakeEnh, 0.0, 100.0));
	Out.ManaCostReductionPct = static_cast<float>(FMath::Clamp(ManaRed, 0.0, 95.0));
	Out.CooldownReductionPct = static_cast<float>(FMath::Clamp(CdRed + CooldownReductionConfig, 0.0, 95.0));
	Out.SkillDamageAllPct = static_cast<float>(SkillAll);
	for (const TPair<int32, double>& P : SkillMap) { Out.SkillDamageBySkill.Add(P.Key, static_cast<float>(P.Value)); }
}

FString UAoaMasterSkillSubsystem::GetCombatEffectsText(AAoaCharacter* Player) const
{
	FAoaMasterCombatEffects C;
	ComputeCombatEffects(Player, C);
	FString Skills;
	int32 N = 0;
	for (const TPair<int32, float>& P : C.SkillDamageBySkill)
	{
		Skills += FString::Printf(TEXT("%s%d:%.0f%%"), N > 0 ? TEXT(",") : TEXT(""), P.Key, P.Value);
		++N;
	}
	return FString::Printf(TEXT("combat apply=%d crit=%.0f%% double=%.0f%% excellent=%.0f%% ignoreDef=%.0f%% reflect=%.0f%% iceStormEnh=%.0f%% fireBurstEnh=%.0f%% eqEnh=%.0f%% manaRed=%.0f%% cdRed=%.0f%% skillAll=%.0f%% skills=[%s]"),
		bApplyCombatEffects ? 1 : 0, C.CriticalDamageRate, C.DoubleDamageRate, C.ExcellentDamageRate, C.IgnoreDefenseRate, C.ReflectDamagePct,
		C.IceStormEnhancedRate, C.FireBurstEnhancedRate, C.EarthquakeEnhancedRate,
		C.ManaCostReductionPct, C.CooldownReductionPct, C.SkillDamageAllPct, *Skills);
}
