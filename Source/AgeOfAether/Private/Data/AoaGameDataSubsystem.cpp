#include "Data/AoaGameDataSubsystem.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	int32 JFInt(const TSharedPtr<FJsonObject>& O, const FString& K, int32 Default = 0)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Number) { return FMath::RoundToInt(V->AsNumber()); }
		if (V->Type == EJson::String) { return FCString::Atoi(*V->AsString()); }
		if (V->Type == EJson::Boolean) { return V->AsBool() ? 1 : 0; }
		return Default;
	}

	double JFDouble(const TSharedPtr<FJsonObject>& O, const FString& K, double Default = 0.0)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Default;
	}

	FString JFStr(const TSharedPtr<FJsonObject>& O, const FString& K, const FString& Default = FString())
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::String) { return V->AsString(); }
		if (V->Type == EJson::Number) { return FString::SanitizeFloat(V->AsNumber()); }
		if (V->Type == EJson::Boolean) { return V->AsBool() ? TEXT("1") : TEXT("0"); }
		return Default;
	}

	TSharedPtr<FJsonObject> JFObj(const TSharedPtr<FJsonObject>& O, const FString& K)
	{
		if (!O.IsValid()) { return nullptr; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (V.IsValid() && V->Type == EJson::Object) { return V->AsObject(); }
		return nullptr;
	}

	TArray<TSharedPtr<FJsonValue>> JFArr(const TSharedPtr<FJsonObject>& O, const FString& K)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		if (!O.IsValid()) { return Out; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (V.IsValid() && V->Type == EJson::Array) { Out = V->AsArray(); }
		return Out;
	}

	int32 ClassMaskFrom(const TSharedPtr<FJsonObject>& O)
	{
		const TSharedPtr<FJsonObject> C = JFObj(O, TEXT("classes"));
		if (!C.IsValid()) { return 0; }
		const TCHAR* Names[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
		int32 Mask = 0;
		for (int32 i = 0; i < 7; ++i)
		{
			if (JFInt(C, Names[i], 0) > 0) { Mask |= (1 << i); }
		}
		return Mask;
	}

	bool ReadJsonFile(const FString& Path, TSharedPtr<FJsonObject>& Out, FString& OutError)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path))
		{
			OutError = FString::Printf(TEXT("falha ao ler %s"), *Path);
			return false;
		}
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Out) || !Out.IsValid())
		{
			OutError = FString::Printf(TEXT("JSON invalido em %s"), *Path);
			return false;
		}
		return true;
	}

	FString JoinPath(const FString& Dir, const TCHAR* File)
	{
		return FPaths::Combine(Dir, File);
	}
}

void UAoaGameDataSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	DataDir = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData")));
	Summary = TEXT("nao carregado");
}

void UAoaGameDataSubsystem::Deinitialize()
{
	Items.Reset(); ItemIndexById.Reset();
	Monsters.Reset(); MonsterIndexById.Reset();
	Spawns.Reset(); InvasionSpawns.Reset();
	Shops.Reset(); Skills.Reset(); SkillIndexById.Reset(); Moves.Reset();
	ServerConfig.Reset();
	bLoaded = false;
	Super::Deinitialize();
}

bool UAoaGameDataSubsystem::ReloadAll()
{
	bLoaded = false;
	LoadedFileCount = 0;
	LastError.Empty();
	Items.Reset(); ItemIndexById.Reset();
	Monsters.Reset(); MonsterIndexById.Reset();
	Spawns.Reset(); InvasionSpawns.Reset();
	Shops.Reset(); ShopItemTotal = 0;
	EventBags.Reset(); EventFileNames.Reset(); EventFileRawById.Reset();
	Skills.Reset(); SkillIndexById.Reset();
	Moves.Reset(); Gates.Reset();
	ServerList.Reset();
	ServerConfig.Reset();
	MasterSkillCount = 0; EventBagCount = 0; EventBagItemTotal = 0; EventFileCount = 0;
	GateCount = 0; QuestCount = 0; CashShopProductCount = 0; CashShopPackageCount = 0; LuaScriptCount = 0;

	const bool bItems = LoadItems(JoinPath(DataDir, TEXT("items.json")));
	const bool bMonsters = LoadMonsters(JoinPath(DataDir, TEXT("monsters.json")));
	const bool bSpawns = LoadSpawns(JoinPath(DataDir, TEXT("spawns.json")));
	const bool bShops = LoadShops(JoinPath(DataDir, TEXT("shops.json")));
	const bool bSkills = LoadSkills(JoinPath(DataDir, TEXT("skills.json")));
	const bool bMaster = LoadMasterSkills(JoinPath(DataDir, TEXT("master_skill_tree.json")));
	const bool bBags = LoadEventBags(JoinPath(DataDir, TEXT("event_bags.json")));
	const bool bEvents = LoadEvents(JoinPath(DataDir, TEXT("events.json")));
	const bool bMoves = LoadMoves(JoinPath(DataDir, TEXT("moves.json")));
	const bool bGates = LoadGates(JoinPath(DataDir, TEXT("gates.json")));
	const bool bQuests = LoadQuests(JoinPath(DataDir, TEXT("quests.json")));
	const bool bCash = LoadCashShop(JoinPath(DataDir, TEXT("cashshop.json")));
	const bool bServer = LoadServerConfig(JoinPath(DataDir, TEXT("server.json")));
	int32 RulesFiles = 0;
	const bool bRules = LoadSimpleCount(JoinPath(DataDir, TEXT("item_rules.json")), TEXT("files"), RulesFiles);
	if (bRules) { LoadedFileCount += RulesFiles; }
	int32 MiscFiles = 0;
	const bool bMisc = LoadSimpleCount(JoinPath(DataDir, TEXT("misc.json")), TEXT("classes"), MiscFiles);
	if (bMisc) { LoadedFileCount += 1; }
	CountLuaScripts();

	bLoaded = bItems && bMonsters && bSpawns && bShops && bSkills && bServer;
	Summary = FString::Printf(
		TEXT("loaded=%d files=%d | items=%d monsters=%d spawns=%d (invasion=%d) shops=%d/%d itens skills=%d master=%d eventBags=%d/%d events=%d moves=%d gates=%d quests=%d cashShop=%d/%d itemRules=%d lua=%d | lastError=%s"),
		bLoaded ? 1 : 0, LoadedFileCount, Items.Num(), Monsters.Num(), Spawns.Num(), InvasionSpawns.Num(),
		Shops.Num(), ShopItemTotal, Skills.Num(), MasterSkillCount, EventBagCount, EventBagItemTotal,
		EventFileCount, Moves.Num(), GateCount, QuestCount, CashShopProductCount, CashShopPackageCount,
		RulesFiles, LuaScriptCount, *LastError);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameData]: %s"), *Summary);
	return bLoaded;
}

void UAoaGameDataSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (InWorld.IsGameWorld())
	{
		ReloadAll();
	}
}

bool UAoaGameDataSubsystem::LoadItems(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("items")))
	{
		const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaGameItemRecord It;
		It.Id = JFInt(R, TEXT("id"));
		It.Section = JFInt(R, TEXT("section"));
		It.Index = JFInt(R, TEXT("index"));
		It.Slot = JFInt(R, TEXT("slot"));
		It.Skill = JFInt(R, TEXT("skill"));
		It.Width = FMath::Max(1, JFInt(R, TEXT("width"), 1));
		It.Height = FMath::Max(1, JFInt(R, TEXT("height"), 1));
		It.Name = JFStr(R, TEXT("name"));
		It.Level = JFInt(R, TEXT("level"));
		It.DamageMin = JFInt(R, TEXT("damageMin"));
		It.DamageMax = JFInt(R, TEXT("damageMax"));
		It.AttackSpeed = JFInt(R, TEXT("attackSpeed"));
		It.Durability = JFInt(R, TEXT("durability"));
		It.MagicDurability = JFInt(R, TEXT("magicDurability"));
		It.MagicDamageRate = JFInt(R, TEXT("magicDamageRate"));
		It.ReqLevel = JFInt(R, TEXT("reqLevel"));
		It.ReqStrength = JFInt(R, TEXT("reqStrength"));
		It.ReqDexterity = JFInt(R, TEXT("reqDexterity"));
		It.ReqEnergy = JFInt(R, TEXT("reqEnergy"));
		It.ReqVitality = JFInt(R, TEXT("reqVitality"));
		It.ReqLeadership = JFInt(R, TEXT("reqLeadership"));
		It.ClassMask = ClassMaskFrom(R);
		ItemIndexById.Add(It.Id, Items.Num());
		Items.Add(MoveTemp(It));
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadMonsters(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("monsters")))
	{
		const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaGameMonsterRecord M;
		M.Id = JFInt(R, TEXT("id"));
		M.Name = JFStr(R, TEXT("name"));
		M.Level = JFInt(R, TEXT("level"));
		M.MaxLife = JFDouble(R, TEXT("maxLife"));
		M.MaxMana = JFDouble(R, TEXT("maxMana"));
		M.DamageMin = JFDouble(R, TEXT("damageMin"));
		M.DamageMax = JFDouble(R, TEXT("damageMax"));
		M.Defense = JFDouble(R, TEXT("defense"));
		M.MagicDefense = JFDouble(R, TEXT("magicDefense"));
		M.AttackRate = JFDouble(R, TEXT("attackRate"));
		M.DefenseRate = JFDouble(R, TEXT("defenseRate"));
		M.MoveRange = JFDouble(R, TEXT("moveRange"));
		M.AttackRange = JFDouble(R, TEXT("attackRange"));
		M.ViewRange = JFDouble(R, TEXT("viewRange"));
		M.MoveSpeed = JFDouble(R, TEXT("moveSpeed"));
		M.AttackSpeed = JFDouble(R, TEXT("attackSpeed"));
		M.RegenTime = JFDouble(R, TEXT("regenTime"));
		M.Attribute = JFInt(R, TEXT("attribute"));
		M.ItemRate = JFDouble(R, TEXT("itemRate"));
		M.MoneyRate = JFDouble(R, TEXT("moneyRate"));
		M.MaxItemLevel = JFInt(R, TEXT("maxItemLevel"));
		M.MonsterSkill = JFInt(R, TEXT("monsterSkill"));
		MonsterIndexById.Add(M.Id, Monsters.Num());
		Monsters.Add(MoveTemp(M));
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadSpawns(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	auto ParseOne = [](const TSharedPtr<FJsonObject>& R, bool bInv) -> FAoaGameSpawnRecord
	{
		FAoaGameSpawnRecord S;
		S.MapNumber = JFInt(R, bInv ? TEXT("mapNumber") : TEXT("mapNumber"));
		S.MapName = JFStr(R, TEXT("mapName"));
		S.MonsterIndex = JFInt(R, TEXT("monsterIndex"));
		S.Range = JFInt(R, TEXT("range"));
		S.X = bInv ? JFInt(R, TEXT("x1")) : JFInt(R, TEXT("x"));
		S.Y = bInv ? JFInt(R, TEXT("y1")) : JFInt(R, TEXT("y"));
		S.EndX = bInv ? JFInt(R, TEXT("x2")) : JFInt(R, TEXT("endX"));
		S.EndY = bInv ? JFInt(R, TEXT("y2")) : JFInt(R, TEXT("endY"));
		S.Dir = JFInt(R, TEXT("dir"));
		S.Quantity = FMath::Max(1, JFInt(R, TEXT("quantity"), 1));
		S.Group = JFInt(R, TEXT("group"));
		S.bInvasion = bInv;
		S.bArea = bInv || JFStr(R, TEXT("format")) == TEXT("area");
		S.Comment = JFStr(R, TEXT("comment"));
		return S;
	};
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("normal")))
	{
		if (V.IsValid() && V->Type == EJson::Object) { Spawns.Add(ParseOne(V->AsObject(), false)); }
	}
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("invasion")))
	{
		if (V.IsValid() && V->Type == EJson::Object) { InvasionSpawns.Add(ParseOne(V->AsObject(), true)); }
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadShops(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("shops")))
	{
		const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaGameShopRecord Shop;
		Shop.Id = JFInt(R, TEXT("id"));
		Shop.Name = JFStr(R, TEXT("name"));
		Shop.File = JFStr(R, TEXT("file"));
		R->TryGetBoolField(TEXT("includeDragon"), Shop.bIncludeDragon);
		for (const TSharedPtr<FJsonValue>& IV : JFArr(R, TEXT("items")))
		{
			const TSharedPtr<FJsonObject> I = IV.IsValid() ? IV->AsObject() : nullptr;
			if (!I.IsValid()) { continue; }
			FAoaGameShopItemRecord Rec;
			Rec.ItemId = JFInt(I, TEXT("itemId"));
			Rec.Section = JFInt(I, TEXT("section"));
			Rec.Type = JFInt(I, TEXT("type"));
			Rec.Level = JFInt(I, TEXT("level"));
			Rec.Dur = JFInt(I, TEXT("dur"));
			Rec.Skill = JFInt(I, TEXT("skill"));
			Rec.Luck = JFInt(I, TEXT("luck"));
			Rec.Option = JFInt(I, TEXT("option"));
			Rec.Excellent = JFInt(I, TEXT("excellent"));
			Rec.Price = FMath::Clamp(JFInt(I, TEXT("price"), 0), 0, 2000000000);
			Rec.SellPrice = FMath::Clamp(JFInt(I, TEXT("sellPrice"), -1), -1, 2000000000);
			Rec.Stock = FMath::Clamp(JFInt(I, TEXT("stock"), -1), -1, 1000000);
			Shop.Items.Add(Rec);
		}
		ShopItemTotal += Shop.Items.Num();
		Shops.Add(MoveTemp(Shop));
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadSkills(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("skills")))
	{
		const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaGameSkillRecord S;
		S.Id = JFInt(R, TEXT("id"));
		S.Name = JFStr(R, TEXT("name"));
		S.Damage = JFDouble(R, TEXT("damage"));
		S.MP = JFInt(R, TEXT("mp"));
		S.BP = JFInt(R, TEXT("bp"));
		S.Range = JFDouble(R, TEXT("range"));
		S.Radio = JFDouble(R, TEXT("radio"));
		S.Delay = JFDouble(R, TEXT("delay"));
		S.Type = JFStr(R, TEXT("type"));
		S.Effect = JFInt(R, TEXT("effect"));
		S.ReqLevel = JFInt(R, TEXT("reqLevel"));
		S.ReqEnergy = JFInt(R, TEXT("reqEnergy"));
		S.ReqLeadership = JFInt(R, TEXT("reqLeadership"));
		S.ClassMask = ClassMaskFrom(R);
		SkillIndexById.Add(S.Id, Skills.Num());
		Skills.Add(MoveTemp(S));
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadMasterSkills(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	MasterSkillCount = JFArr(Obj, TEXT("nodes")).Num();
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadEventBags(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	const TArray<TSharedPtr<FJsonValue>> Bags = JFArr(Obj, TEXT("bags"));
	EventBagCount = Bags.Num();
	EventBagItemTotal = 0;
	EventBags.Reset();
	for (const TSharedPtr<FJsonValue>& V : Bags)
	{
		const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaGameEventBag B;
		B.Id = JFInt(R, TEXT("id"));
		B.Name = JFStr(R, TEXT("name"));
		if (const TSharedPtr<FJsonObject> H = JFObj(R, TEXT("header")))
		{
			B.DropZen = JFInt(H, TEXT("dropZen"));
			B.ItemDropRate = JFInt(H, TEXT("itemDropRate"));
			B.ItemDropCount = JFInt(H, TEXT("itemDropCount"));
			B.SetItemDropRate = JFInt(H, TEXT("setItemDropRate"));
			B.ItemDropType = JFInt(H, TEXT("itemDropType"));
		}
		for (const TSharedPtr<FJsonValue>& SV : JFArr(R, TEXT("sections")))
		{
			const TSharedPtr<FJsonObject> S = SV.IsValid() ? SV->AsObject() : nullptr;
			if (!S.IsValid()) { continue; }
			for (const TSharedPtr<FJsonValue>& IV : JFArr(S, TEXT("items")))
			{
				const TSharedPtr<FJsonObject> I = IV.IsValid() ? IV->AsObject() : nullptr;
				if (!I.IsValid()) { continue; }
				FAoaGameEventBagItem It;
				It.ItemId = JFInt(I, TEXT("itemId"));
				It.Section = JFInt(I, TEXT("section"));
				It.Type = JFInt(I, TEXT("type"));
				It.MinLevel = JFInt(I, TEXT("minLevel"));
				It.MaxLevel = JFInt(I, TEXT("maxLevel"));
				It.Skill = JFInt(I, TEXT("skill"));
				It.Luck = JFInt(I, TEXT("luck"));
				It.Option = JFInt(I, TEXT("option"));
				It.Excellent = JFInt(I, TEXT("excellent"));
				B.Items.Add(It);
			}
		}
		EventBagItemTotal += B.Items.Num();
		EventBags.Add(MoveTemp(B));
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadEvents(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	EventFileNames.Reset();
	EventFileRawById.Reset();
	const TSharedPtr<FJsonObject> Files = JFObj(Obj, TEXT("files"));
	if (Files.IsValid())
	{
		for (const TSharedPtr<FJsonValue>& NV : JFArr(Obj, TEXT("names")))
		{
			if (!NV.IsValid() || NV->Type != EJson::String) { continue; }
			const FString Name = NV->AsString();
			const TSharedPtr<FJsonObject> F = JFObj(Files, Name);
			if (!F.IsValid()) { continue; }
			EventFileNames.Add(Name);
			EventFileRawById.Add(Name, JFStr(F, TEXT("raw")));
		}
	}
	EventFileNames.Sort();
	EventFileCount = EventFileNames.Num();
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadSimpleCount(const FString& File, const FString& ArrayField, int32& OutCount, int32* OutSecondary, const FString& SecondaryArray)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	TSharedPtr<FJsonValue> V;
	if (Obj.IsValid()) { V = Obj->TryGetField(ArrayField); }
	if (V.IsValid() && V->Type == EJson::Array) { OutCount = V->AsArray().Num(); }
	else if (V.IsValid() && V->Type == EJson::Object) { const TSharedPtr<FJsonObject> Sub = V->AsObject(); OutCount = Sub.IsValid() ? Sub->Values.Num() : 0; }
	else { OutCount = JFInt(Obj, ArrayField, 0); }
	if (OutSecondary) { *OutSecondary = JFInt(Obj, SecondaryArray, 0); }
	return true;
}

bool UAoaGameDataSubsystem::LoadMoves(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("moves")))
	{
		const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
		if (R.IsValid())
		{
			FAoaGameMoveInfo M;
			M.Id = JFInt(R, TEXT("id"));
			M.Name = JFStr(R, TEXT("name"));
			M.Gate = JFInt(R, TEXT("gate"));
			M.MinLevel = JFInt(R, TEXT("minLevel"));
			M.MaxLevel = JFInt(R, TEXT("maxLevel"), 400);
			M.RequireMoney = JFInt(R, TEXT("requireMoney"));
			Moves.Add(MoveTemp(M));
		}
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadGates(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	Gates.Reset();
	for (const TSharedPtr<FJsonValue>& V : JFArr(Obj, TEXT("gates")))
	{
		const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaGameGateInfo G;
		G.Id = JFInt(R, TEXT("id"));
		G.Flag = JFInt(R, TEXT("flag"));
		G.Map = JFInt(R, TEXT("map"));
		G.X = JFInt(R, TEXT("x"));
		G.Y = JFInt(R, TEXT("y"));
		G.Tx = JFInt(R, TEXT("tx"));
		G.Ty = JFInt(R, TEXT("ty"));
		G.TargetGate = JFInt(R, TEXT("targetGate"));
		G.TargetDir = JFInt(R, TEXT("targetDir"));
		G.MinLevel = JFInt(R, TEXT("minLevel"));
		G.MaxLevel = JFInt(R, TEXT("maxLevel"), 400);
		Gates.Add(G);
	}
	GateCount = Gates.Num();
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::FindMove(int32 Id, FAoaGameMoveInfo& Out) const
{
	for (const FAoaGameMoveInfo& M : Moves) { if (M.Id == Id) { Out = M; return true; } }
	return false;
}

bool UAoaGameDataSubsystem::FindGate(int32 GateId, FAoaGameGateInfo& Out) const
{
	for (const FAoaGameGateInfo& G : Gates) { if (G.Id == GateId) { Out = G; return true; } }
	return false;
}

bool UAoaGameDataSubsystem::LoadQuests(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	QuestCount = 0;
	for (const TCHAR* Key : { TEXT("quest"), TEXT("questobjective"), TEXT("questreward") })
	{
		if (const TSharedPtr<FJsonObject> Sub = JFObj(Obj, Key))
		{
			QuestCount += JFArr(Sub, TEXT("rows")).Num();
		}
	}
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadCashShop(const FString& File)
{
	TSharedPtr<FJsonObject> Obj;
	FString Err;
	if (!ReadJsonFile(File, Obj, Err)) { LastError = Err; return false; }
	if (const TSharedPtr<FJsonObject> P = JFObj(Obj, TEXT("product"))) { CashShopProductCount = JFArr(P, TEXT("rows")).Num(); }
	if (const TSharedPtr<FJsonObject> P = JFObj(Obj, TEXT("package"))) { CashShopPackageCount = JFArr(P, TEXT("rows")).Num(); }
	++LoadedFileCount;
	return true;
}

bool UAoaGameDataSubsystem::LoadServerConfig(const FString& File)
{
	FString Err;
	if (!ReadJsonFile(File, ServerConfig, Err)) { LastError = Err; return false; }
	ServerList.Reset();
	if (const TSharedPtr<FJsonObject> SL = JFObj(ServerConfig, TEXT("server_list")))
	{
		for (const TSharedPtr<FJsonValue>& V : JFArr(SL, TEXT("servers")))
		{
			const TSharedPtr<FJsonObject> R = V.IsValid() ? V->AsObject() : nullptr;
			if (!R.IsValid()) { continue; }
			FAoaGameServerListEntry E;
			E.ServerCode = JFInt(R, TEXT("serverCode"));
			E.ServerName = JFStr(R, TEXT("serverName"));
			E.Address = JFStr(R, TEXT("address"));
			E.Port = JFInt(R, TEXT("port"));
			E.bShow = JFStr(R, TEXT("type")).Equals(TEXT("SHOW"), ESearchCase::IgnoreCase);
			ServerList.Add(MoveTemp(E));
		}
	}
	++LoadedFileCount;
	return true;
}

void UAoaGameDataSubsystem::CountLuaScripts()
{
	LuaScriptCount = 0;
	const FString ScriptsDir = FPaths::Combine(DataDir, TEXT("Scripts"));
	if (!IFileManager::Get().DirectoryExists(*ScriptsDir)) { return; }
	TArray<FString> Files;
	IFileManager::Get().FindFilesRecursive(Files, *ScriptsDir, TEXT("*.lua"), true, false);
	LuaScriptCount = Files.Num();
}

bool UAoaGameDataSubsystem::FindItem(int32 Id, FAoaGameItemRecord& Out) const
{
	if (const int32* Idx = ItemIndexById.Find(Id))
	{
		Out = Items[*Idx];
		return true;
	}
	return false;
}

bool UAoaGameDataSubsystem::FindMonster(int32 Id, FAoaGameMonsterRecord& Out) const
{
	if (const int32* Idx = MonsterIndexById.Find(Id))
	{
		Out = Monsters[*Idx];
		return true;
	}
	return false;
}

bool UAoaGameDataSubsystem::FindShop(int32 ShopId, FAoaGameShopRecord& Out) const
{
	for (const FAoaGameShopRecord& S : Shops)
	{
		if (S.Id == ShopId) { Out = S; return true; }
	}
	return false;
}

bool UAoaGameDataSubsystem::FindEventBag(int32 BagId, FAoaGameEventBag& Out) const
{
	for (const FAoaGameEventBag& B : EventBags)
	{
		if (B.Id == BagId) { Out = B; return true; }
	}
	return false;
}

TArray<FString> UAoaGameDataSubsystem::GetEventFiles() const
{
	return EventFileNames;
}

FString UAoaGameDataSubsystem::GetEventFileRaw(const FString& FileName) const
{
	if (const FString* Found = EventFileRawById.Find(FileName)) { return *Found; }
	return FString();
}

bool UAoaGameDataSubsystem::FindSkill(int32 Id, FAoaGameSkillRecord& Out) const
{
	if (const int32* Idx = SkillIndexById.Find(Id))
	{
		Out = Skills[*Idx];
		return true;
	}
	return false;
}

TArray<FAoaGameSpawnRecord> UAoaGameDataSubsystem::GetSpawnsForMap(int32 MapNumber) const
{
	TArray<FAoaGameSpawnRecord> Out;
	for (const FAoaGameSpawnRecord& S : Spawns)
	{
		if (S.MapNumber == MapNumber) { Out.Add(S); }
	}
	for (const FAoaGameSpawnRecord& S : InvasionSpawns)
	{
		if (S.MapNumber == MapNumber) { Out.Add(S); }
	}
	return Out;
}

FString UAoaGameDataSubsystem::GetSpawnSummaryForMap(int32 MapNumber) const
{
	int32 PointCount = 0, AreaCount = 0, TotalUnits = 0, InvCount = 0;
	FString MapName;
	for (const FAoaGameSpawnRecord& S : Spawns)
	{
		if (S.MapNumber != MapNumber) { continue; }
		MapName = S.MapName;
		if (S.bArea) { ++AreaCount; } else { ++PointCount; }
		TotalUnits += FMath::Max(1, S.Quantity);
	}
	for (const FAoaGameSpawnRecord& S : InvasionSpawns)
	{
		if (S.MapNumber == MapNumber) { ++InvCount; }
	}
	return FString::Printf(TEXT("map=%d name=%s points=%d areas=%d units=%d invasion=%d"), MapNumber, *MapName, PointCount, AreaCount, TotalUnits, InvCount);
}

namespace
{
	TSharedPtr<FJsonObject> ResolveServerObject(const TSharedPtr<FJsonObject>& Root, const FString& ObjectPath)
	{
		TSharedPtr<FJsonObject> Cur = Root;
		TArray<FString> Parts;
		ObjectPath.ParseIntoArray(Parts, TEXT("."), true);
		for (const FString& P : Parts)
		{
			Cur = JFObj(Cur, P);
			if (!Cur.IsValid()) { return nullptr; }
		}
		return Cur;
	}

	TSharedPtr<FJsonObject> ResolveSection(const TSharedPtr<FJsonObject>& Obj, const FString& Section)
	{
		if (!Obj.IsValid()) { return nullptr; }
		if (Section.IsEmpty()) { return Obj; }
		const TSharedPtr<FJsonObject> Sections = JFObj(Obj, TEXT("sections"));
		if (Sections.IsValid()) { return JFObj(Sections, Section); }
		return JFObj(Obj, Section);
	}
}

FString UAoaGameDataSubsystem::GetServerConfigValue(const FString& ObjectPath, const FString& Section, const FString& Key, const FString& Default) const
{
	const TSharedPtr<FJsonObject> Obj = ResolveServerObject(ServerConfig, ObjectPath);
	const TSharedPtr<FJsonObject> Sec = ResolveSection(Obj, Section);
	const TSharedPtr<FJsonObject> Target = Sec.IsValid() ? Sec : Obj;
	if (!Target.IsValid()) { return Default; }
	const TSharedPtr<FJsonValue> V = Target->TryGetField(Key);
	if (!V.IsValid()) { return Default; }
	if (V->Type == EJson::String) { return V->AsString(); }
	if (V->Type == EJson::Number) { return FString::SanitizeFloat(V->AsNumber()); }
	if (V->Type == EJson::Boolean) { return V->AsBool() ? TEXT("1") : TEXT("0"); }
	return Default;
}

bool UAoaGameDataSubsystem::SetServerConfigValue(const FString& ObjectPath, const FString& Section, const FString& Key, const FString& Value, bool bSaveToDisk)
{
	if (!ServerConfig.IsValid()) { return false; }
	const TSharedPtr<FJsonObject> Obj = ResolveServerObject(ServerConfig, ObjectPath);
	if (!Obj.IsValid()) { return false; }
	TSharedPtr<FJsonObject> Target = ResolveSection(Obj, Section);
	if (!Target.IsValid())
	{
		// cria a secao se nao existir (dentro de "sections" quando o objeto usa esse formato)
		TSharedPtr<FJsonObject> Sections = JFObj(Obj, TEXT("sections"));
		if (!Sections.IsValid() && !Section.IsEmpty())
		{
			Sections = MakeShared<FJsonObject>();
			Obj->SetObjectField(TEXT("sections"), Sections);
		}
		if (Sections.IsValid() && !Section.IsEmpty())
		{
			Target = MakeShared<FJsonObject>();
			Sections->SetObjectField(Section, Target);
		}
		else
		{
			Target = Obj;
		}
	}
	Target->SetStringField(Key, Value);
	if (bSaveToDisk) { return SaveServerConfig(); }
	return true;
}

FString UAoaGameDataSubsystem::ListServerConfig(const FString& ObjectPath) const
{
	FString Out;
	const TSharedPtr<FJsonObject> Obj = ResolveServerObject(ServerConfig, ObjectPath);
	if (!Obj.IsValid()) { return FString::Printf(TEXT("(objeto '%s' nao encontrado)"), *ObjectPath); }
	TArray<FString> Lines;
	const TSharedPtr<FJsonObject> Sections = JFObj(Obj, TEXT("sections"));
	if (Sections.IsValid())
	{
		for (const auto& SecPair : Sections->Values)
		{
			const TSharedPtr<FJsonObject> Sec = (SecPair.Value.IsValid() && SecPair.Value->Type == EJson::Object) ? SecPair.Value->AsObject() : nullptr;
			if (!Sec.IsValid()) { continue; }
			for (const auto& Pair : Sec->Values)
			{
				const FString Val = (Pair.Value.IsValid() && Pair.Value->Type == EJson::String) ? Pair.Value->AsString() : TEXT("?");
				Lines.Add(FString::Printf(TEXT("%s/%s=%s"), *SecPair.Key, *Pair.Key, *Val));
			}
		}
	}
	else
	{
		for (const auto& Pair : Obj->Values)
		{
			if (Pair.Value.IsValid() && (Pair.Value->Type == EJson::String || Pair.Value->Type == EJson::Number || Pair.Value->Type == EJson::Boolean))
			{
				const FString Val = (Pair.Value->Type == EJson::String) ? Pair.Value->AsString() : FString::SanitizeFloat(Pair.Value->AsNumber());
				Lines.Add(FString::Printf(TEXT("%s=%s"), *Pair.Key, *Val));
			}
		}
	}
	Lines.Sort();
	Out = FString::Join(Lines, TEXT("\n"));
	return Out;
}

bool UAoaGameDataSubsystem::SaveServerConfig() const
{
	if (!ServerConfig.IsValid()) { return false; }
	FString OutText;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&OutText);
	if (!FJsonSerializer::Serialize(ServerConfig.ToSharedRef(), Writer)) { return false; }
	const FString Path = JoinPath(DataDir, TEXT("server.json"));
	return FFileHelper::SaveStringToFile(OutText, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}
