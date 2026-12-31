#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Network/AoaGuildProtocol.h"
#include "AoaDataServerSubsystem.generated.h"

class FSocket;

/**
 * DataServer reconstruido dentro do Unreal (protocolo do SOURCE/MuServer/DataServer Season 6, TCP 55960, DATASERVER_UPDATE=603).
 * Persistencia de personagens/itens/opcoes entre GameServer e banco:
 *  - C1:00 ServerInfo -> C1:00 result=1 ItemCount=0
 *  - C1:01 CharacterList -> C2:01 lista de personagens (slot, nome, nivel, classe, CtlCode, icone de inventario[120], guild)
 *  - C1:02 CharacterCreate -> C1:02 result (0=falha, 1=ok, 2=cheio) + slot/classe/equipamento/level
 *  - C1:03 CharacterDelete -> C1:03 result 0/1
 *  - C1:04 CharacterInfo -> C2:04 ficha completa (stats, inventario 249x16, skills 60x3, quest, effects, etc.)
 *  - C1:07 CreateItem -> C1:07 Serial gerado + eco dos atributos
 *  - C1:08 OptionData -> C1:08 opcoes (SkillKey[20], GameOption, Q/W/E/R, ChatWindow, QWERLevel)
 *  - C2:09 PetItemInfo -> C2:09 niveis/exp dos pets
 *  - C1:0A CharacterNameCheck / C1:0B CharacterNameChange
 *  - C2:30 CharacterInfoSave / C2:31 InventoryItemSave / C1:33 OptionDataSave
 * Layouts seguem o empacotamento MSVC padrao dos structs SDHP_* do DataServer original (nao packed).
 * Store editavel: Saved/AoaSaves/dataserver_characters.json (semeado de gameserver_accounts.json).
 * Configuracao: Config/AoaGameData/server.json (data_server) + runtime.json -> "data_server".
 */
UCLASS()
class UAoaDataServerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bRunning; }

	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") bool StartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") void StopServer();
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") bool RestartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") bool ReloadStore();
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") bool SaveStore() const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") bool IsRunning() const { return bRunning; }
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") int32 GetPort() const { return Port; }
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetStatus() const { return Status; }
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetAccountsSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetAccountDetail(const FString& Account) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetWarehouseSummary(const FString& Account) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetQuestSummary(const FString& Account, const FString& Name) const;
	/** SC-01G: server-confirmed evolution tier stored in Quest[7] (raw 0..255), or -1 when the character is absent. */
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") int32 GetConfirmedClassTier(const FString& Account, const FString& Name) const;
	/** SC-01G dev/test: sets Quest[7] for a character found by name (local validation only). */
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") bool DevSetConfirmedClassTier(const FString& CharName, int32 Tier);
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetInventorySummary(const FString& Account, const FString& Name) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetWarehouseItemsSummary(const FString& Account, int32 Number) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetTradeXSummary(const FString& Account) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetCrywolfSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetRankingsSummary(const FString& Category) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetCastleSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetGuildsSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetGuildSummary(const FString& NameOrGuild) const;
	// UE-CP-096: subsistemas DS NpcTalk (0x0E: Leo the Helper / Santa Claus) e Gens (0x11: membros/rank/contribuicao/recompensas)
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetNpcTalkSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetNpcTalkState(const FString& EventName, const FString& CharacterName) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetGensSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetGensMemberSummary(const FString& Name) const;
	// UE-CP-100: Master Skill Tree (0x0D: MasterSkillTree) e Cash Shop (0x18: CashShopData/CashShopInventory) no DataServer dedicado
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetMasterSkillSummary(const FString& Name = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetCashShopSummary(const FString& Account = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "Network|DataServer") FString GetCounters() const;

private:
	struct FDataOption
	{
		TArray<uint8> SkillKey;
		int32 GameOption = 0x15;
		int32 QKey = 0xFF;
		int32 WKey = 0xFF;
		int32 EKey = 0xFF;
		int32 ChatWindow = 0x0F;
		int32 RKey = 0xFF;
		int64 QWERLevel = 0xFFFFFFFFLL;

		FDataOption() { SkillKey.Init(0xFF, 20); }
	};

	struct FDataCharacter
	{
		int32 Slot = 0;
		FString Name;
		int32 Class = 0;
		int32 Level = 1;
		int32 CtlCode = 0;
		int64 LevelUpPoint = 0;
		int64 Experience = 0;
		int64 Money = 0;
		int32 Strength = 0;
		int32 Dexterity = 0;
		int32 Vitality = 0;
		int32 Energy = 0;
		int32 Leadership = 0;
		int64 Life = 0, MaxLife = 0, Mana = 0, MaxMana = 0, BP = 0, MaxBP = 0, Shield = 0, MaxShield = 0;
		TArray<uint8> Inventory;
		TArray<uint8> Skill;
		TArray<uint8> Quest;
		TArray<uint8> Effect;
		int32 Map = 0, X = 125, Y = 120, Dir = 0;
		int64 PKCount = 0, PKLevel = 0, PKTime = 0;
		int32 FruitAdd = 0, FruitSub = 0, ExtInventory = 0;
		int32 GuildStatus = 0xFF;
		int64 Reset = 0;

		FDataCharacter()
		{
			Inventory.Init(0, 249 * 16);
			Skill.Init(0, 60 * 3);
			Quest.Init(0, 50);
			Effect.Init(0, 32 * 13);
		}
	};

	struct FDataAccount
	{
		FString Account;
		int32 MoveCnt = 0;
		int32 ExtClass = 0;
		int32 ExtWarehouse = 0;
		int32 MaxCharacter = 5;
		TArray<FDataCharacter> Characters;
		TMap<FString, FDataOption> Options;
	};

	struct FPetInfo
	{
		int32 Level = 1;
		int32 Experience = 0;
	};

	/** Armazem (Warehouse.h original: WAREHOUSE_SIZE=240, MAX_ITEM_OPTION=16). Number 0 = principal; >0 = estendido. */
	struct FWarehouseData
	{
		FString Account;
		int32 Number = 0;
		TArray<uint8> Items; // 240 x 16 (0xFF = vazio)
		int64 Money = 0;
		int32 Password = 0;

		FWarehouseData() { Items.Init(0xFF, 240 * 16); }
	};

	struct FTcpClient
	{
		FSocket* Socket = nullptr;
		TArray<uint8> Buffer;
		double ConnectedAt = 0.0;
		FString ServerName;
		int32 ServerPort = 0;
		int32 ServerCode = -1;
		bool bServerRegistered = false;
	};

	void LoadRuntimeConfig();
	void SeedStoreIfMissing();
	void PollClients();
	void ProcessBuffer(FTcpClient& Client);
	void HandlePacket(FTcpClient& Client, const uint8* P, int32 Size, uint8 Head);
	void CloseSockets();
	void SendTo(FSocket* Socket, const TArray<uint8>& Data);
	FDataAccount* FindAccount(const FString& Account);
	const FDataAccount* FindAccount(const FString& Account) const;
	FDataAccount& FindOrCreateAccount(const FString& Account);
	FDataCharacter* FindCharacter(FDataAccount& Acc, const FString& Name);
	const FDataCharacter* FindCharacter(const FDataAccount& Acc, const FString& Name) const;
	bool IsNameTaken(const FString& Name) const;
	int32 FindFreeSlot(const FDataAccount& Acc) const;
	bool IsValidName(const FString& Name) const;
	void HandleCharList(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleCharCreate(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleCharDelete(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleCharInfo(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleCreateItem(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleOptionData(FTcpClient& Client, const uint8* P, int32 Size);
	void HandlePetItemInfo(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleNameCheck(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleNameChange(FTcpClient& Client, const uint8* P, int32 Size);
	friend class FAoaCharacterMirrorTest;
	static void ApplyCharacterFields(FDataAccount& Acc, FDataCharacter& C, const uint8* P, bool bHadChar, bool bMirror);
	void HandleCharInfoSave(const uint8* P, int32 Size, bool bMirror);
	void HandleInventorySave(const uint8* P, int32 Size);
	void HandleOptionSave(const uint8* P, int32 Size);
	void HandleWarehouseGet(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleWarehouseSave(const uint8* P, int32 Size);
	/** Extensao UE-CP-077: persistencia isolada do campo Quest[50] do personagem (C1 34 get / C1 35 save). */
	void HandleQuestGet(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleQuestSave(const uint8* P, int32 Size);

	// ---- UE-CP-085: subsistemas DS restantes (TradeX, Crywolf, Rankings, CastleDB/Castle Siege) ----
	struct FTradeXRecord
	{
		FString Account;
		FString Name;
		FString Target;
		TArray<uint8> Items; // 120 x 16 (0xFF = vazio)
		int32 State = 0;
		FTradeXRecord() { Items.Init(0xFF, 120 * 16); }
	};
	struct FCrywolfState
	{
		int32 MapServerGroup = 0;
		uint32 CrywolfState = 0;
		uint32 OccupationState = 0;
	};
	struct FRankingEntry
	{
		FString Name;
		uint32 Score = 0;
		uint32 WinScore = 0;
		uint32 LoseScore = 0;
		uint32 Number = 0;
		uint32 Rank = 0;
	};
	struct FCastleNpc
	{
		int32 Number = 0;
		int32 Index = 0;
		int32 DfLevel = 0;
		int32 RgLevel = 0;
		int32 MaxHp = 0;
		int32 Hp = 0;
		uint8 X = 0, Y = 0, Dir = 0;
	};
	struct FCastleTotalGuild
	{
		FString Name;
		int32 CsGuildID = 0;
		int32 Involved = 0;
		int32 Score = 0;
	};
	struct FCastleSiege
	{
		int32 MapServerGroup = 0;
		uint16 StartYear = 0; uint8 StartMonth = 0; uint8 StartDay = 0;
		uint16 EndYear = 0; uint8 EndMonth = 0; uint8 EndDay = 0;
		bool bIsSiegeGuildList = false;
		bool bIsSiegeEnded = false;
		bool bIsCastleOccupied = false;
		FString OwnerGuild;
		FString OwnerGuildMaster;
		int64 Money = 0;
		int32 TaxRateChaos = 0;
		int32 TaxRateStore = 0;
		int32 TaxHuntZone = 0;
		int32 FirstCreate = 0;
		TMap<FString, int32> GuildMarks;
		TMap<FString, bool> GuildGiveUp;
		TArray<FCastleNpc> Npcs;
		TArray<FCastleTotalGuild> TotalGuilds;
	};
	// UE-CP-096: NpcTalk (EventLeoTheHelper / EventSantaClaus) e Gens (Gens_Rank / Gens_Reward)
	struct FNpcEventState { FString Name; uint8 Status = 0; };
	struct FGensMember { FString Name; int32 Family = 0; int32 Contribution = 0; };
	struct FGensReward { FString Name; int32 Family = 0; int32 Rank = 0; int32 Status = 0; };
	void HandleNpcTalk(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub);
	void HandleGens(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub);
	// UE-CP-100: Master Skill Tree (0x0D) e Cash Shop (0x18) - original MasterSkillTree.cpp / CashShop.cpp do DataServer
	struct FMasterSkillTreeData
	{
		FString Name;
		int32 MasterLevel = 0;
		int32 MasterPoint = 0;
		int64 MasterExperience = 0;
		TArray<uint8> Skills; // 120 x 3 bytes: [0]=index lo, [1]=level, [2]=index hi (SkillByteConvert)
		FMasterSkillTreeData() { Skills.Init(0xFF, 120 * 3); }
	};
	struct FCashShopItemData
	{
		// UE-CP-114: BaseItemCode/MainItemCode (chaves originais de CashShopInventory usadas por 0x18:02/03/04/33)
		int32 BaseItemCode = 0;
		int32 MainItemCode = 0;
		int32 InventoryType = 83;
		int32 PackageMainIndex = 0;
		int32 ProductBaseIndex = 0;
		int32 ProductMainIndex = 0;
		double CoinValue = 0.0;
		int32 ProductType = 80;
		FString GiftName;
		FString GiftText;
	};
	struct FCashShopAccountData
	{
		FString Account;
		int64 WCoinC = 0;
		int64 WCoinP = 0;
		int64 GoblinPoint = 0;
		TArray<FCashShopItemData> Items;
	};
	void HandleMasterSkillTree(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub);
	void HandleCashShop(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub);
	FMasterSkillTreeData* FindMasterTree(const FString& Name);
	const FMasterSkillTreeData* FindMasterTree(const FString& Name) const;
	FCashShopAccountData& FindOrCreateCashAccount(const FString& Account);
	const FCashShopAccountData* FindCashAccount(const FString& Account) const;
	// UE-CP-114: Cash Shop original DataServer 0x18:01..06/34 (CashShop.cpp)
	int32 AllocCashItemCode();
	FString FindAccountByCharacterName(const FString& CharName) const;
	FCashShopItemData* FindCashItemByBaseCode(int32 BaseItemCode);
	const FCashShopItemData* FindCashItemByBaseCode(int32 BaseItemCode) const;
	int32 CountCashItems(const FString& Account, int32 InventoryType) const;
	int32 FindGensMember(const FString& Name) const;
	int32 ComputeGensRank(const FString& Name, int32 Family) const;
	void SendGensCreateBroadcast(int32 Family, int32 RankStart, int32 RankFinal);
	void HandleTradeXGet(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleTradeXSave(const uint8* P, int32 Size);
	void HandleCrywolfSync(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleCrywolfInfo(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleCrywolfSave(const uint8* P, int32 Size);
	void HandleRankingSave(uint8 Head, const uint8* P, int32 Size);
	void HandleCastleSiege(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleCastleExtra(FTcpClient& Client, const uint8* P, int32 Size, uint8 Head);
	void HandleGuildGet(FTcpClient& Client, const uint8* P, int32 Size);
	void HandleGuildSave(FTcpClient& Client, const uint8* P, int32 Size);
	FTradeXRecord* FindTradeX(const FString& Account, const FString& Name);
	FCrywolfState& FindOrCreateCrywolf(int32 Group);
	FCastleSiege& FindOrCreateCastle(int32 Group);
	FWarehouseData* FindWarehouse(const FString& Account, int32 Number);
	const FWarehouseData* FindWarehouse(const FString& Account, int32 Number) const;

	FSocket* Listener = nullptr;
	TArray<FTcpClient> Clients;
	TArray<FDataAccount> Accounts;
	TMap<uint32, FPetInfo> Pets;
	TArray<FWarehouseData> Warehouses;
	TArray<FTradeXRecord> TradeX;
	TArray<FCrywolfState> CrywolfStates;
	TMap<FString, TArray<FRankingEntry>> Rankings;
	TArray<FCastleSiege> Castles;
	TArray<FAoaGuildRecordWire> Guilds;
	TArray<FNpcEventState> NpcLeoStates;
	TArray<FNpcEventState> NpcSantaStates;
	TArray<FGensMember> GensMembers;
	TArray<FGensReward> GensRewards;
	// UE-CP-100: Master Skill Tree + Cash Shop
	TArray<FMasterSkillTreeData> MasterTrees;
	TArray<FCashShopAccountData> CashAccounts;
	int32 NextCashItemCode = 1; // UE-CP-114: auto-incremento de BaseItemCode/MainItemCode (CashShopInventory)
	TMap<uint32, uint32> CashPeriodicItems; // UE-CP-114: CashShopPeriodicItem (ItemSerial -> Time)
	int64 NextSerial = 1000000;

	FString StoreFile;
	FString Status = TEXT("parado");
	int32 Port = 55960;
	int32 MaxCharacters = 5;
	int32 StartSerial = 1000000;
	bool bDisableCheckName = false;
	bool bConfigEnabled = true;
	bool bRunning = false;
	// UE-CP-087: custos de upgrade de NPC do Castle Siege (multiplicadores por unidade em runtime.json -> data_server)
	int32 CastleUpgradeDfCost = 500;
	int32 CastleUpgradeRgCost = 300;
	int32 CastleUpgradeHpCost = 5;

	// contadores
	int32 CounterFrames = 0;
	int32 CounterServerInfo = 0;
	int32 CounterCharLists = 0;
	int32 CounterCreates = 0;
	int32 CounterDeletes = 0;
	int32 CounterInfos = 0;
	int32 CounterInfoSaves = 0;
	int32 CounterInvSaves = 0;
	int32 CounterOptionGets = 0;
	int32 CounterOptionSaves = 0;
	int32 CounterNameChecks = 0;
	int32 CounterNameChanges = 0;
	int32 CounterItems = 0;
	int32 CounterPets = 0;
	int32 CounterWarehouseGets = 0;
	int32 CounterWarehouseSaves = 0;
	int32 CounterWarehouseFree = 0;
	int32 CounterQuestGets = 0;
	int32 CounterQuestSaves = 0;
	int32 CounterTradeXGets = 0;
	int32 CounterTradeXSaves = 0;
	int32 CounterCrywolfSyncs = 0;
	int32 CounterCrywolfInfos = 0;
	int32 CounterCrywolfSaves = 0;
	int32 CounterRankingSaves = 0;
	int32 CounterCastleOps = 0;
	int32 CounterCastleExtras = 0;
	int32 CounterGuildGets = 0;
	int32 CounterGuildSaves = 0;
	int32 CounterNpcTalkGets = 0;
	int32 CounterNpcTalkSaves = 0;
	int32 CounterMasterGets = 0;
	int32 CounterMasterSaves = 0;
	int32 CounterCashPoints = 0;
	int32 CounterCashPointSaves = 0;
	int32 CounterCashItemSaves = 0;
	int32 CounterCashItemBuys = 0;
	int32 CounterCashItemGifs = 0;
	int32 CounterCashItemNums = 0;
	int32 CounterCashItemUses = 0;
	int32 CounterCashPeriodicGets = 0;
	int32 CounterCashPeriodicSaves = 0;
	int32 CounterCashReceivePoints = 0;
	int32 CounterGensInserts = 0;
	int32 CounterGensDeletes = 0;
	int32 CounterGensGets = 0;
	int32 CounterGensUpdates = 0;
	int32 CounterGensRewards = 0;
	int32 CounterGensRewardSaves = 0;
	int32 CounterGensBroadcasts = 0;
	int32 CounterInvalid = 0;
};
