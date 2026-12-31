#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaGameDataSubsystem.generated.h"

class FJsonObject;

/** Registro de item original (Config/AoaGameData/items.json, extraido de Data/Item/Item.txt). */
USTRUCT(BlueprintType)
struct FAoaGameItemRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Section = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Index = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Skill = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Width = 1;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Height = 1;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Level = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 DamageMin = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 DamageMax = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 AttackSpeed = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Durability = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MagicDurability = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MagicDamageRate = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqStrength = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqDexterity = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqEnergy = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqVitality = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqLeadership = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ClassMask = 0;
};

/** Registro de monstro/NPC original (monsters.json, Data/Monster/Monster.txt). */
USTRUCT(BlueprintType)
struct FAoaGameMonsterRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Level = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double MaxLife = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double MaxMana = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double DamageMin = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double DamageMax = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double Defense = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double MagicDefense = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double AttackRate = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double DefenseRate = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double MoveRange = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double AttackRange = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double ViewRange = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double MoveSpeed = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double AttackSpeed = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double RegenTime = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Attribute = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double ItemRate = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double MoneyRate = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MaxItemLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MonsterSkill = 0;
};

/** Spawn original de MonsterSetBase (spawns.json). */
USTRUCT(BlueprintType)
struct FAoaGameSpawnRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MapNumber = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString MapName;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MonsterIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Range = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 X = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Y = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 EndX = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 EndY = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Dir = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Quantity = 1;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Group = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") bool bArea = false;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") bool bInvasion = false;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Comment;
};

/** Item de loja original (shops.json, Data/Shop). */
USTRUCT(BlueprintType)
struct FAoaGameShopItemRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Section = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Type = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Level = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Dur = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Skill = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Luck = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Option = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Excellent = 0;
	// Valores ausentes mantem a formula e o estoque padrao.
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Price = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Stock = -1;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 SellPrice = -1;
};

USTRUCT(BlueprintType)
struct FAoaGameShopRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString File;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") TArray<FAoaGameShopItemRecord> Items;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") bool bIncludeDragon = true;
};

/** Skill original (skills.json, Data/Skill/Skill.txt). */
USTRUCT(BlueprintType)
struct FAoaGameSkillRecord
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double Damage = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MP = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 BP = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double Range = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double Radio = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") double Delay = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Type;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Effect = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqEnergy = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ReqLeadership = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ClassMask = 0;
};

/** Item de um EventItemBag original (event_bags.json). */
USTRUCT(BlueprintType)
struct FAoaGameEventBagItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Section = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Type = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MinLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MaxLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Skill = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Luck = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Option = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Excellent = 0;
};

/** EventItemBag original (Data/EventItemBag). */
USTRUCT(BlueprintType)
struct FAoaGameEventBag
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 DropZen = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ItemDropRate = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ItemDropCount = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 SetItemDropRate = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ItemDropType = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") TArray<FAoaGameEventBagItem> Items;
};

/** Warp original (moves.json, Data/Move/Move.txt). */
USTRUCT(BlueprintType)
struct FAoaGameMoveInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 RequireMoney = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MinLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MaxLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Gate = 0;
};

/** Gate original (gates.json, Data/Move/Gate.txt). */
USTRUCT(BlueprintType)
struct FAoaGameGateInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Flag = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Map = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 X = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Y = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Tx = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Ty = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 TargetGate = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 TargetDir = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MinLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 MaxLevel = 0;
};

/** Entrada de ServerList.dat (ConnectServer). */
USTRUCT(BlueprintType)
struct FAoaGameServerListEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 ServerCode = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString ServerName;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") FString Address;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") int32 Port = 0;
	UPROPERTY(BlueprintReadOnly, Category = "GameData") bool bShow = true;
};

/**
 * Camada de dados configuravel do jogo original (MuServerX603_OGOCX Season 6).
 * Le os JSON editaveis de Config/AoaGameData (gerados por Tools/FullGameData/extract_muserver_data.py).
 */
UCLASS()
class UAoaGameDataSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Recarrega todos os arquivos de Config/AoaGameData. */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool ReloadAll();

	UFUNCTION(BlueprintCallable, Category = "GameData")
	FString GetSummary() const { return Summary; }

	UFUNCTION(BlueprintCallable, Category = "GameData")
	FString GetDataDirectory() const { return DataDir; }

	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool IsLoaded() const { return bLoaded; }

	// ---- Contagens
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetItemCount() const { return Items.Num(); }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetMonsterCount() const { return Monsters.Num(); }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetSpawnCount() const { return Spawns.Num() + InvasionSpawns.Num(); }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetInvasionSpawnCount() const { return InvasionSpawns.Num(); }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetShopCount() const { return Shops.Num(); }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetShopItemCount() const { return ShopItemTotal; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetSkillCount() const { return Skills.Num(); }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetMasterSkillCount() const { return MasterSkillCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetEventBagCount() const { return EventBagCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetEventBagItemCount() const { return EventBagItemTotal; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetEventFileCount() const { return EventFileCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetMoveCount() const { return Moves.Num(); }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetGateCount() const { return GateCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetQuestCount() const { return QuestCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetCashShopProductCount() const { return CashShopProductCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetCashShopPackageCount() const { return CashShopPackageCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetLuaScriptCount() const { return LuaScriptCount; }
	UFUNCTION(BlueprintCallable, Category = "GameData") int32 GetLoadedFileCount() const { return LoadedFileCount; }

	// ---- Consultas
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool FindItem(int32 Id, FAoaGameItemRecord& Out) const;
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool FindMonster(int32 Id, FAoaGameMonsterRecord& Out) const;
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool FindSkill(int32 Id, FAoaGameSkillRecord& Out) const;
	UFUNCTION(BlueprintCallable, Category = "GameData")
	TArray<FAoaGameSpawnRecord> GetSpawnsForMap(int32 MapNumber) const;
	UFUNCTION(BlueprintCallable, Category = "GameData")
	FString GetSpawnSummaryForMap(int32 MapNumber) const;

	// ---- Configuracoes editaveis (server.json)
	/** ObjectPath: "connect_server", "join_server", "data_server", "game_server.common", "game_server.chaosmix"... */
	UFUNCTION(BlueprintCallable, Category = "GameData|Config")
	FString GetServerConfigValue(const FString& ObjectPath, const FString& Section, const FString& Key, const FString& Default) const;

	/** Altera um valor em memoria e (se bSaveToDisk) grava de volta em Config/AoaGameData/server.json. */
	UFUNCTION(BlueprintCallable, Category = "GameData|Config")
	bool SetServerConfigValue(const FString& ObjectPath, const FString& Section, const FString& Key, const FString& Value, bool bSaveToDisk = true);

	/** Lista "section/key=value" de um objeto de configuracao (para UI/console). */
	UFUNCTION(BlueprintCallable, Category = "GameData|Config")
	FString ListServerConfig(const FString& ObjectPath) const;

	/** Entradas de ConnectServer/ServerList.dat. */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	TArray<FAoaGameServerListEntry> GetServerList() const { return ServerList; }

	/** Busca uma loja original pelo id (Data/Shop/NNN - Nome.txt). */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool FindShop(int32 ShopId, FAoaGameShopRecord& Out) const;

	/** Busca um EventItemBag original pelo id (Data/EventItemBag). */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool FindEventBag(int32 BagId, FAoaGameEventBag& Out) const;

	/** Nomes dos arquivos de evento originais (Data/Event/*.dat). */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	TArray<FString> GetEventFiles() const;

	/** Texto original de um arquivo de evento (events.json -> files[nome].raw). */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	FString GetEventFileRaw(const FString& FileName) const;

	/** Lista de warps originais (moves.json). */
	UFUNCTION(BlueprintCallable, Category = "GameData")
	TArray<FAoaGameMoveInfo> GetMoves() const { return Moves; }
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool FindMove(int32 Id, FAoaGameMoveInfo& Out) const;
	UFUNCTION(BlueprintCallable, Category = "GameData")
	bool FindGate(int32 GateId, FAoaGameGateInfo& Out) const;

	/** Grava o server.json atual em disco (sem alterar origem original). */
	UFUNCTION(BlueprintCallable, Category = "GameData|Config")
	bool SaveServerConfig() const;

private:
	bool LoadItems(const FString& File);
	bool LoadMonsters(const FString& File);
	bool LoadSpawns(const FString& File);
	bool LoadShops(const FString& File);
	bool LoadSkills(const FString& File);
	bool LoadMasterSkills(const FString& File);
	bool LoadEventBags(const FString& File);
	bool LoadEvents(const FString& File);
	bool LoadSimpleCount(const FString& File, const FString& ArrayField, int32& OutCount, int32* OutSecondary = nullptr, const FString& SecondaryArray = FString());
	bool LoadMoves(const FString& File);
	bool LoadGates(const FString& File);
	bool LoadQuests(const FString& File);
	bool LoadCashShop(const FString& File);
	bool LoadServerConfig(const FString& File);
	void CountLuaScripts();

	FString DataDir;
	FString Summary;
	FString LastError;
	bool bLoaded = false;
	int32 LoadedFileCount = 0;
	int32 MasterSkillCount = 0;
	int32 EventBagCount = 0;
	int32 EventBagItemTotal = 0;
	int32 EventFileCount = 0;
	int32 GateCount = 0;
	int32 QuestCount = 0;
	int32 CashShopProductCount = 0;
	int32 CashShopPackageCount = 0;
	int32 LuaScriptCount = 0;
	int32 ShopItemTotal = 0;

	TArray<FAoaGameItemRecord> Items;
	TMap<int32, int32> ItemIndexById;
	TArray<FAoaGameMonsterRecord> Monsters;
	TMap<int32, int32> MonsterIndexById;
	TArray<FAoaGameSpawnRecord> Spawns;
	TArray<FAoaGameSpawnRecord> InvasionSpawns;
	TArray<FAoaGameShopRecord> Shops;
	TArray<FAoaGameEventBag> EventBags;
	TArray<FString> EventFileNames;
	TMap<FString, FString> EventFileRawById;
	TArray<FAoaGameSkillRecord> Skills;
	TMap<int32, int32> SkillIndexById;
	TArray<FAoaGameMoveInfo> Moves;
	TArray<FAoaGameGateInfo> Gates;
	TArray<FAoaGameServerListEntry> ServerList;
	TSharedPtr<FJsonObject> ServerConfig;
};
