#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Network/AoaPacketCrypt.h"
#include "Network/AoaGuildProtocol.h"
#include "AoaGameServerSubsystem.generated.h"

class FSocket;
struct FAoaGameShopItemRecord;

/**
 * GameServer reconstruido dentro do Unreal (porta/servidor lidos de Config/AoaGameData/server.json).
 * - Listener TCP na porta do GameServer (ServerPort=55901): sessoes de jogador com framing MU C1/C2.
 * - Fluxo de sessao: Login (F1 01) -> Lista de personagens (F3 00) -> Criar (F3 01) / Excluir (F3 02)
 *   -> Selecionar/Entrar no mundo (F3 03) -> Ping (F3 10) / Chat (F3 11 broadcast F3 12) / Mover (F3 13) / Logout (F3 20).
 * - Persistencia editavel: Saved/AoaSaves/gameserver_accounts.json.
 * - Envia live packets reais ao ConnectServer (TCP): GameServer live C1 0E 01 ... e, se simulate_join_server,
 *   JoinServer live C1 07 02 ...; assim o servidor aparece na lista do ConnectServer (protocolo original).
 */
UCLASS()
class UAoaGameServerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bRunning; }

	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") bool StartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") void StopServer();
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") bool RestartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") bool ReloadAccounts();
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") bool SaveAccounts();
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") bool IsRunning() const { return bRunning; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetStatus() const { return Status; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetSessionSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetCounters() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") int32 GetPort() const { return Port; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") int32 GetOnlineSessions() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") int32 GetAccountsInGame() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") int32 GetAccountCount() const { return Accounts.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetAccountsFilePath() const { return AccountsFile; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") bool SendLiveNow();
	/** Le personagens/inventario/ExtInventory/ExtWarehouse do DataServer dedicado (C1 01 + C1 04) e atualiza o espelho local. */
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") void RequestDataPull();
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetAccountCharsSummary(const FString& Account) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetAccountInventorySummary(const FString& Account, int32 Slot) const;

	// ---- Guild sync com o DataServer (UE-CP-086): relay C1 36 (get) / C2 37 (save) / C1 36 resposta
	void SendDataGuildGet(const FString& Account, const FString& Name);
	void SendDataGuildSave(const FString& Account, const FString& Name, const FAoaGuildRecordWire& Rec);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetLastGuildSyncSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetGuildSessionsSummary() const;
	bool GetLastGuildRecord(FAoaGuildRecordWire& Out) const;
	/** UE-CP-090: pontua guerra de guilda por kill (killer/victim por nome de personagem); retorna resumo. */
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString AwardGuildWarKill(const FString& KillerName, const FString& VictimName);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetGuildUnionSummary(const FString& GuildName) const;
	// ---- UE-CP-097: Gens (cliente C1:F8:01/03/09/0B -> respostas 02/04/07/0A; relay DataServer 0x11)
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString AwardGensKill(const FString& KillerName, const FString& VictimName);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetGensSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetGensMemberSummary(const FString& Name) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetLastGensSummary() const { return LastGensResult; }
	// UE-CP-111: gens_party_lock, viewport 0xF8:05, disable move 0xF8:08 e flood time de contribuicao
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString SetGensPartyState(const FString& Name, bool bInParty);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString SendGensDisableMoveTo(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetGensViewportSummary() const;
	/** UE-CP-098: utilitario dev/teste - preenche (Count linhas) ou limpa (Count=0) as linhas 12..248 do inventario do personagem. */
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString FillInventoryBag(const FString& AccountName, int32 Slot, int32 Count, int32 ItemId = 7309);
	// ---- UE-CP-099: NpcTalk (Leo 371 / Santa 465 / stewards Gens 543-544; C1 30/31/D0 + relay DataServer 0x0E)
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetNpcTalkSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetNpcTalkMemberSummary(const FString& Name) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetLastNpcTalkResult() const { return LastNpcTalkResult; }
// UE-CP-113: Snowman (D0 0A), loja 0x30/0x31 (ShopManager.txt) e sync de Zen ao cliente
UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GiveZenTo(const FString& Name, int64 Amount);
	// ---- UE-CP-100: Master Skill Tree (DataServer 0x0D) e Cash Shop (DataServer 0x18)
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetMasterSummary(const FString& Name = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetCashSummary(const FString& Account = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetLastMasterResult() const { return LastMasterResult; }
// UE-CP-112: F3 51 (level up) e F3 52 (aprender skill validado no GameServer com master_skill_tree.json)
UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString SendMasterLevelUpTo(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetLastCashResult() const { return LastCashResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GiveCashTo(const FString& Account, int64 WCoinC, int64 WCoinP, int64 GoblinPoint);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetCashClientSummary(const FString& Account = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString CashPeriodicDev(const FString& Account, const FString& Action, int32 Serial, int32 Time);
	// UE-CP-115: loja de NPC original (C1 03 32 compra / C1 03 33 venda; ItemValue.txt + CItem::Value)
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetShopTradeSummary() const;
	// UE-CP-117: Castle Siege (B2:00..04,08,09,10 / B9:02; carga 0x80:00/01 do DataServer; config castle_siege)
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetCastleSiegeSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString CastleSiegeDev(const FString& Action, const FString& Arg1, const FString& Arg2, const FString& Arg3 = FString(), const FString& Arg4 = FString());
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString AddInventoryItemDev(const FString& Name, int32 Slot, int32 ItemId, int32 Level, int32 Qty);
	/** Astrario/dev: define (ou limpa com ItemId=0) uma linha de equipamento original 0..11 do personagem. */
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString SetEquipmentItemDev(const FString& Name, int32 Row, int32 ItemId, int32 Level);
	/** SC-01G dev/test: defines the server-confirmed evolution tier (Quest[7]) for one character. */
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") bool DevSetCharacterClassTier(const FString& CharName, int32 Tier);
	// ---- UE-CP-101: PK / duelo / area segura (gObjPlayerKiller, gObjPKDownCheckTime, PKZone, Duel)
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString ApplyPvpKill(const FString& KillerName, const FString& VictimName, int32 Map = -1, int32 X = -1, int32 Y = -1);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString PkAddTime(const FString& Name, int32 DeltaSeconds);
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetPkSummary(const FString& Name = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetDuelSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetLastPvpRuleResult() const { return LastPvpRuleResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString GetLastDuelResult() const { return LastDuelResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString SetCharLevel(const FString& AccountName, int32 Slot, int32 NewLevel);
	// UE-CP-109: bloqueio de dano PvP (area segura/NonPK/nivel minimo; duelo ativo permitido) e warpBlocked por PK
	bool CanPvpAttack(const FString& AttackerName, const FString& VictimName, int32 Map, int32 X, int32 Y, FString& OutReason) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString CheckPvpAttack(const FString& AttackerName, const FString& VictimName, int32 Map = -1, int32 X = -1, int32 Y = -1) const;
	bool IsWarpBlockedByPk(const FString& Name, FString& OutReason, int32* OutPkLevel = nullptr) const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameServer") FString CheckWarpBlocked(const FString& Name) const;

private:
	struct FGensCharState
	{
		int32 Family = 0;
		int32 Rank = 0;
		int32 Contribution = 0;
		int32 Symbol = 0;
		int32 NextContribution = 0;
		int32 RewardStatus = 0;
		int32 RewardRank = 0;
		bool bLoaded = false;
	};

	struct FCharRecord
	{
		int32 Slot = 0;
		FString Name;
		int32 Class = 0;
		int32 Level = 1;
		int32 Map = 0;
		int32 X = 125;
		int32 Y = 120;
		int64 Zen = 0;
		/** UE-CP-101: estado PK original (User.h PKCount/PKLevel/PKTime; DataServer offsets 4264/4268/4272). */
		int32 PKCount = 0;
		int32 PKLevel = 0;
		int32 PKTime = 0;
		/** Inventario completo do DataServer (249 x 16 bytes; codec AoaItemRow com aprimoramento). */
		TArray<uint8> Inventory;
		int32 ExtInventory = 0;
		/** SC-01G: projecao do DataServer Quest[50] (Quest[7] = class_tier confirmado pelo servidor). */
		TArray<uint8> Quest;
		int32 ClassTier = 0;
		void EnsureInventory() { if (Inventory.Num() != 249 * 16) { Inventory.Init(0xFF, 249 * 16); } }
		void EnsureQuest() { if (Quest.Num() != 50) { Quest.Init(0, 50); } }
		void SetQuestBytes(const uint8* Data, int32 Num)
		{
			Quest.SetNumZeroed(50);
			if (Data && Num > 0) { FMemory::Memcpy(Quest.GetData(), Data, FMath::Min(Num, 50)); }
			ClassTier = static_cast<int32>(Quest[7]);
		}
	};

	struct FAccountRecord
	{
		FString Account;
		FString Password;
		TArray<FCharRecord> Characters;
		int32 ExtWarehouse = 0;
	};

	struct FClientSession
	{
		FSocket* Socket = nullptr;
		TArray<uint8> Buffer;
		int32 State = 0;       // 0=conectado, 1=logado, 2=no jogo
		int32 AccountIdx = -1;
		int32 SelectedSlot = -1;
		int32 GuildIndex = 0;  // indice do jogador no mundo para o protocolo de guilda (0x50/0x51/0x54)
		bool bGensMemberPending = false; // UE-CP-097: aguardando resposta 0x11:02 do DataServer para enviar 0xF8:07
		bool bGensInParty = false;       // UE-CP-111: estado de party para gens_party_lock (party server-side ainda sem protocolo proprio)
		bool bGensMoveDisabled = false;  // UE-CP-111: 0xF8:08 disable move enviado a sessao
		bool bCashShopOpen = false;      // UE-CP-114: Interface.type == INTERFACE_CASH_SHOP (C1 D2 02 OpenType 0/1)
		bool bShopOpen = false;          // UE-CP-115: Interface.type == INTERFACE_SHOP (loja 0x30 aberta, fecha em 0x31)
		int32 InterfaceType = 0;         // UE-CP-115: 0=none, 1=shop (0x30 loja), 2=cash shop, 3=npctalk (Interface.type original)
		int32 TargetShopId = -1;         // UE-CP-115: TargetShopNumber da loja aberta (C1 05 30 classe mapeada em shop_npcs.json)
		int32 PendingStewardClass = 0;   // UE-CP-099: classe do mordomo Gens aguardando carga do estado Gens (0x11:02)
		// UE-CP-101: duelo original (User.h DuelUserReserved/DuelUserRequested/DuelUser/DuelScore/DuelTickCount) - indices = GuildIndex
		int32 DuelUserReserved = -1;
		int32 DuelUserRequested = -1;
		int32 DuelUser = -1;
		int32 DuelScore = 0;
		double DuelTickCount = 0.0;
		double ConnectedAt = 0.0;
		// autenticacao delegada ao JoinServer dedicado (C1 01 async)
		bool bPendingLogin = false;
		int32 PendingIndex = 0;
		FString PendingAccount;
		double PendingSince = 0.0;
		bool bJoinAuthenticated = false;
		FString JoinAccount;
		int32 JoinUserIndex = 0;
		// C3/C4 (SimpleModulus): serial esperado no recebido (0xFF -> primeiro 0) e serial enviado
		uint8 RecvSerial = 0xFF;
		uint8 SendSerial = 0;
		bool bLastEncrypted = false;
		bool bUseC4 = false; // sessao ja enviou C3/C4 (broadcasts/eventos usam C4)
	};

	void LoadRuntimeConfig();
	void SeedAccountsIfMissing();
	void PollClients();
	void ProcessBuffer(TArray<uint8>& Buffer, FClientSession& Session);
	void HandlePacket(const uint8* P, int32 Size, FClientSession& Session);
	void CloseSession(FClientSession& Session);
	void RemoveAllClients();
	void CloseSockets();

	void SendToSession(FClientSession& Session, const TArray<uint8>& Data);
	void SendReply(FClientSession& Session, uint8 Head, uint8 Sub, uint8 Result);
	void HandleLogin(FClientSession& Session, const uint8* P, int32 Size);
	void HandleCharList(FClientSession& Session);
	void HandleCreateChar(FClientSession& Session, const uint8* P, int32 Size);
	void HandleDeleteChar(FClientSession& Session, const uint8* P, int32 Size);
	void HandleSelectChar(FClientSession& Session, const uint8* P, int32 Size);
	void HandleChat(FClientSession& Session, const uint8* P, int32 Size);
	void HandleMove(FClientSession& Session, const uint8* P, int32 Size);
	void HandleLogout(FClientSession& Session);
	void HandleCharacterSheet(FClientSession& Session);
	void HandleCharacterItems(FClientSession& Session);
	/** Astrario: projecao visual (equipamento ativo 0..11) de todos os personagens da conta (C2 F3 32). */
	void HandleCharacterPreviews(FClientSession& Session);
	/** UE-CP-122: recebe do cliente as 12 linhas de equipamento ativas (F3 33, 192 B) e persiste no personagem selecionado. */
	void HandleSyncEquipment(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildList(FClientSession& Session);
	void HandleGuildCreate(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildDelete(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildRequest(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildResult(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildMasterAnswer(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildAssignStatus(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildAssignType(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildWar(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildViewport(FClientSession& Session, const uint8* P, int32 Size);
	// ---- UE-CP-097: Gens (GameServer <-> DataServer 0x11 e cliente 0xF8)
	void HandleGensClient(FClientSession& Session, const uint8* P, int32 Size);
	void HandleDataGens(const uint8* P, int32 Size);
	void SendDataGensPacket(uint8 Sub, const FString& Account, const FString& Name, int32 Family = -1, int32 Rank = -1, int32 Contribution = -1, int32 Status = -1);
	void GensCalcMember(FGensCharState& State) const;
	int32 GensRewardSymbol(int32 InRank) const;
	int32 GensRewardAmount(int32 Symbol) const;
	int32 GensRewardItemId(int32 Symbol) const;
	void SendGensMemberPacket(FClientSession& Session, const FGensCharState& State);
	// UE-CP-111: viewport 0xF8:05, disable move 0xF8:08, party lock e flood time
	void SendGensViewportPacket(FClientSession& Session, int32 Index, const FGensCharState& State);
	void BroadcastGensViewport(const FString& Name, const FGensCharState& State);
	void SendGensDisableMovePacket(FClientSession& Session);
	FClientSession* FindSessionByCharName(const FString& Name);
	const FCharRecord* FindCharRecordByName(const FString& Name, FString* OutAccount = nullptr) const;
	/** UE-CP-098: vagas livres de bolsa (linhas 12..248 do inventario 249x16) para entrega da recompensa Gens. */
	int32 CountFreeInventorySlots(const FCharRecord& C) const;
	// ---- UE-CP-099: NpcTalk (Leo/Santa/stewards Gens + DataServer 0x0E)
	struct FNpcTalkCharState
	{
		int32 LeoStatus = -1;   // -1 desconhecido; 0 disponivel; !=0 ja recebido (DataServer npc_talk.leo)
		int32 SantaStatus = -1; // -1 desconhecido; 0 disponivel; !=0 ja recebido (DataServer npc_talk.santa)
		bool bLeoLoaded = false;
		bool bSantaLoaded = false;
	};
	void HandleNpcTalkClient(FClientSession& Session, const uint8* P, int32 Size);
	void HandleNpcTalkExtra(FClientSession& Session, const uint8* P, int32 Size);
	void HandleNpcTalkClose(FClientSession& Session);
	void HandleDataNpcTalk(const uint8* P, int32 Size);
	void SendDataNpcTalkGet(uint8 Sub, FClientSession& Session);
	void SendDataNpcTalkSave(uint8 Sub, const FString& Account, const FString& Name, uint8 InStatus);
void LoadShopNpcConfig();
void SendNpcTalkShopOpen(FClientSession& Session, int32 ShopId, int32 NpcClass);
void SendServerTeleportToClient(FClientSession& Session, int32 Map, int32 X, int32 Y);
void SendServerZenToClient(FClientSession& Session, int64 Zen);
	bool SendServerCommand(FClientSession& Session, uint8 Type, uint8 Cmd1, uint8 Cmd2);
	bool SendQuestWorldNpcTalk(FClientSession& Session, int32 MonsterClass, int32 Contribution);
	int32 GensStewardContribution(int32 StewardClass, const FGensCharState& State) const;
	bool DeliverNpcBagReward(FClientSession* Sess, int32 BagId, const FString& Account, const FString& Name, FString& OutDetail);
	int32 RollBagExcellentOption(FRandomStream& Rng, int32 Count) const;
	FCharRecord* FindMutableCharRecord(const FString& Name, FAccountRecord** OutAcc = nullptr);
	// ---- UE-CP-100: Master Skill Tree (0x0D) e Cash Shop (0x18) no DataServer
	struct FMasterCharState
	{
		int32 MasterLevel = 0;
		int32 MasterPoint = 0;
		int64 MasterExperience = 0;
		TArray<uint8> Skills; // 120 x 3 ([0]=index lo, [1]=level, [2]=index hi)
		bool bLoaded = false;
		FMasterCharState() { Skills.Init(0xFF, 120 * 3); }
	};
	struct FCashReconItem
	{
		int32 Base = 0;
		int32 Main = 0;
		int32 Package = 0;
		double Coin = 0.0;
		int32 ProductType = 80;
	};
	struct FCashAccountState
	{
		int64 WCoinC = 0;
		int64 WCoinP = 0;
		int64 GoblinPoint = 0;
		TArray<FCashReconItem> Items;
		bool bLoaded = false;
	};
	void HandleMasterClient(FClientSession& Session, const uint8* P, int32 Size);
	void HandleDataMaster(const uint8* P, int32 Size);
	void SendDataMasterGet(int32 Index, const FString& Account, const FString& Name);
	void SendDataMasterSave(const FString& Account, const FString& Name, const FMasterCharState& State);
	void SendMasterInfoToClient(FClientSession& Session, const FMasterCharState& State);
	void SendMasterSkillListToClient(FClientSession& Session, const FMasterCharState& State);
	// UE-CP-112: F3 51/F3 52 e validacao server-side da Arvore Master
	struct FMasterNodeCfg
	{
		int32 Id = 0; int32 Group = 0; int32 Rank = 0; int32 MinLevel = 1; int32 MaxLevel = 20;
		int32 ReqSkill1 = 0; int32 ReqSkill2 = 0; TMap<FString, int32> Classes;
	};
	void LoadMasterTreeConfig();
	void HandleMasterSkillLearn(FClientSession& Session, const uint8* P, int32 Size);
	void SendMasterLevelUpToClient(FClientSession& Session, const FMasterCharState& State);
	void SendMasterSkillResultToClient(FClientSession& Session, uint8 Type, uint8 Flag, int32 MasterPoint);
	int32 FindMasterSkillSlot(const FMasterCharState& State, int32 NodeId) const;
	int32 GetMasterSkillLevel(const FMasterCharState& State, int32 NodeId) const;
	FString MasterClassCodeForRecord(const FCharRecord& Rec) const;
	/** SC-01G: confirmed class tier for presentation projection (fresh DataServer Quest[7], fallback cached FCharRecord). */
	int32 GetProjectedClassTier(const FAccountRecord& Acc, const FCharRecord& C) const;
	void HandleCashSyncClient(FClientSession& Session, const uint8* P, int32 Size);
	void HandleDataCash(const uint8* P, int32 Size);
	void SendCashWalletToClient(FClientSession& Session, int64 WCoinC, int64 WCoinP, int64 GoblinPoint);
	void SendDataCashPoint(int32 Index, const FString& Account);
	void SendDataCashSavePoint(bool bAdd, int32 Index, const FString& Account, int64 WCoinC, int64 WCoinP, int64 GoblinPoint);
	void SendDataCashSavePointTo(bool bAdd, int32 Index, const FString& Account, const FString& GiftAccount, int64 WCoinC, int64 WCoinP, int64 GoblinPoint);
	void SendDataCashInsertItem(const FString& Account, const FCashReconItem& Item);
	void SendDataCashInsertItemFull(const FString& Account, const FString& GiftAccount, int32 InventoryType, int32 PackageMain, const FCashReconItem& Item, const FString& GiftName, const FString& GiftText);
	void SendDataCashDeleteItem(const FString& Account, int32 BaseItem);
	void SendDataCashDeleteItemFull(const FString& Account, const FString& GiftAccount, int32 BaseItemCode, int32 MainItemCode);
	// UE-CP-114: Cash Shop original - cliente D2 02..0B, DataServer 18:01..06/34 e catalogos cashshop.json (CashShopProduct/Package.txt)
	struct FCashProductCfg
	{
		int32 BaseIndex = 0; int32 MainIndex = 0; int32 CoinValue = 0; int32 ItemIndex = 0; int32 ItemLevel = 0;
		int32 Option1 = 0; int32 Option2 = 0; int32 Option3 = 0; int32 NewOption = 0; int32 SetOption = 0;
		int32 HarmonyOption = 0; int32 OptionEx = 0; int32 SocketOption[5] = { 255, 255, 255, 255, 255 };
		int32 ItemQuantity = 0; int32 ItemDuration = 0;
	};
	struct FCashPackageCfg
	{
		int32 Category = 0; int32 BaseIndex = 0; int32 MainIndex = 0; int32 ItemIndex = 0; int32 CoinIndex = 0; int32 CoinValue = 0; int32 BonusGP = 0;
		int32 ComponentBase[10] = { 0,0,0,0,0,0,0,0,0,0 }; int32 ComponentMain[10] = { 0,0,0,0,0,0,0,0,0,0 };
	};
	void LoadCashCatalog();
	const FCashProductCfg* FindCashProductByMain(int32 MainIndex) const;
	const FCashProductCfg* FindCashProductByBase(int32 BaseIndex) const;
	const FCashPackageCfg* FindCashPackageByMain(int32 MainIndex) const;
	void HandleCashShopClient(FClientSession& Session, const uint8* P, int32 Size);
	void SendDataCashItemBuy(const FString& Account, int32 Index, const uint8* P);
	void SendDataCashItemGif(const FString& Account, int32 Index, const uint8* P);
	void SendDataCashItemNum(const FString& Account, int32 Index, int32 InventoryPage, int32 InventoryType);
	void SendDataCashItemUse(const FString& Account, int32 Index, const uint8* P);
	void SendDataCashPeriodicItemGet(const FString& Account, int32 Index);
	void SendDataCashPeriodicItemSave(const FString& Account, int32 Index);
	FString FindSessionAccountByIndex(int32 Index) const;
	FClientSession* FindCashSessionByAccount(const FString& Account);
	void HandleDataCashBuy(const uint8* P, int32 Size);
	void HandleDataCashGift(const uint8* P, int32 Size);
	void HandleDataCashNum(const uint8* P, int32 Size);
	void HandleDataCashUse(const uint8* P, int32 Size);
	void HandleDataCashPeriodic(const uint8* P, int32 Size);
	void HandleDataCashReceivePoint(const uint8* P, int32 Size);
	void SendCashOpenResult(FClientSession& Session, uint8 Result);
	void SendCashBuyResult(FClientSession& Session, uint8 Result);
	void SendCashGiftResult(FClientSession& Session, uint8 Result);
	void SendCashUseResult(FClientSession& Session, uint8 Result);
	void SendCashInit(FClientSession& Session);
	void SendCashItemNum(FClientSession& Session, int32 ItemCount, int32 PageCount, int32 CurPage, int32 MaxPage);
	void SendCashInventoryItem(FClientSession& Session, int32 Sub, const uint8* Info, bool bGift);
	// UE-CP-115: loja de NPC (original ItemManager CGItemBuyRecv/CGItemSellRecv + Shop.cpp GetItem/GCShopItemListSend)
	struct FItemValueRow
	{
		int32 Index = 0; int32 Level = -1; int32 Grade = -1;
		int64 BuyValue = 0; int32 Coin1 = 0; int32 Coin2 = 0; int32 Coin3 = 0;
		int64 SellValue = 0; int32 SellCoin1 = 0; int32 SellCoin2 = 0; int32 SellCoin3 = 0;
	};
	void LoadItemValueConfig();
	void ComputeShopPrice(int32 ItemId, int32 ItemLevel, int32 UpgradeLevel, int32 Skill, int32 Luck, int32 AddOption, int32 Excellent, int32 SocketCount, bool b380, int32 DefLevel, int32 DefSlot, int32 DefDurability, int32 DefValue, int64& OutBuy, int64& OutSell) const;
	void EncodeShopItemInfo12(const FAoaGameShopItemRecord& It, uint8* Out12) const;
	void HandleShopBuy(FClientSession& Session, const uint8* P, int32 Size);
	void HandleShopSell(FClientSession& Session, const uint8* P, int32 Size);
	void SendShopBuyResult(FClientSession& Session, uint8 Result, const uint8* ItemInfo12);
	void SendShopSellResult(FClientSession& Session, uint8 Result, int64 Money);
	// UE-CP-117: Castle Siege (estado/registro/taxa/saque/marca do dono)
	struct FCastleUpgradeStep
	{
		int32 Value = 0;
		int32 Gems = 0;
		int32 Zen = 0;
	};
	struct FCastleNpcCache
	{
		int32 Number = 0; int32 Index = 0; int32 DfLevel = 0; int32 RgLevel = 0; int32 MaxHp = 0; int32 Hp = 0;
		uint8 X = 0; uint8 Y = 0; uint8 Dir = 0;
	};
	struct FCastleRegRow
	{
		FString Name; int32 Marks = 0; bool bGiveUp = false; int32 Rank = 0;
	};
	struct FCastleTotalRow
	{
		FString Name; int32 CsGuildID = 0; int32 Involved = 0; int32 Score = 0;
	};
	struct FCastleSiegeState
	{
		bool bEnabled = true;
		int32 State = -1;
		int32 StateLeftSec = 3600;
		int32 CycleDays = 7;
		int32 StartYear = 0, StartMonth = 0, StartDay = 0, StartHour = 0, StartMinute = 0;
		int32 EndYear = 0, EndMonth = 0, EndDay = 0, EndHour = 0, EndMinute = 0;
		int32 SiegeStartYear = 0, SiegeStartMonth = 0, SiegeStartDay = 0, SiegeStartHour = 0, SiegeStartMinute = 0;
		FString OwnerGuild;
		FString OwnerGuildMaster;
		int64 Money = 0;
		int32 TaxRateChaos = 0, TaxRateStore = 0, TaxHuntZone = 0;
		int32 MaxTaxRateChaos = 3, MaxTaxRateStore = 3, MaxHuntZone = 300000;
		int32 RegisterMarkItem = 7189; // GET_ITEM(14,21) Jewel of Guardian
		int32 RegisterMarkLevel = 3;
		int32 RefundPerMark = 3000;
		int32 DataServerGroup = 0;
		bool bLoaded = false;
		TMap<FString, int32> GuildMarks;
		TMap<FString, bool> GuildGiveUp;
		TArray<FString> GuildOrder;
		// UE-CP-118: NPCs do castelo (custos/limites/tabelas editaveis; originais CGReqNpcBuy/Repair/Upgrade + MuCastleData.dat)
		int32 NpcBuyCostGate = 0;      // >0 sobrescreve; 0 = BaseMaxHp * 5 (CheckAddDbNPC original)
		int32 NpcBuyCostStatue = 0;    // >0 sobrescreve; 0 = BaseMaxHp * 3
		int32 NpcBuyCostDefault = 0;   // >0 sobrescreve; 0 = BaseMaxHp * 2
		double NpcRepairGateHpRate = 0.5;      // (MaxHp-Hp) * taxa + DfLevel * custoNivel
		int32 NpcRepairGateLevelCost = 1000000;
		double NpcRepairStatueHpRate = 0.3;    // (MaxHp-Hp) * taxa + (DfLevel+RgLevel) * custoNivel
		int32 NpcRepairStatueLevelCost = 1000000;
		int32 GemItem = 7199; // GET_ITEM(14,31) Gem of Defend
		int32 MaxNpcUpgrade = 3;
		TArray<FCastleUpgradeStep> GateDfSteps;
		TArray<FCastleUpgradeStep> StatueDfSteps;
		TArray<FCastleUpgradeStep> StatueRgSteps;
		TArray<FCastleUpgradeStep> GateHpSteps;
		TArray<FCastleUpgradeStep> StatueHpSteps;
	};
	FCastleSiegeState Castle;
	double CastleLeftRemaining = 3600.0;
	bool bCastleNpcLoaded = false;
	bool bCastleRegLoaded = false;
	bool bCastleTotalLoaded = false;
	TArray<FCastleNpcCache> CastleNpcDefs;
	TArray<FCastleNpcCache> CastleNpcCache;
	TArray<FCastleRegRow> CastleRegCache;
	TArray<FCastleTotalRow> CastleTotalCache;
	TMap<int32, int32> CastleGateStates; // gateIndex (NPC Index de Number 277) -> operate state
	void LoadCastleSiegeConfig();
	void SendDataCastleGet(int32 Index);
	void SendDataCastleExtra(uint8 Head, int32 Index);
	void HandleDataCastle(const uint8* P, int32 Size);
	void HandleDataCastleExtra(const uint8* P, int32 Size);
	void SendDataCastleStateSync();
	void HandleCastleSiegeClient(FClientSession& Session, const uint8* P, int32 Size);
	void HandleCastleSiegeMark(FClientSession& Session, const uint8* P, int32 Size);
	void HandleCastleSiegeList(FClientSession& Session, const uint8* P, int32 Size);
	void HandleCastleNpcBuy(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName, bool bIsLeader, bool bIsSubLeader);
	void HandleCastleNpcRepair(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName, bool bIsLeader, bool bIsSubLeader);
	void HandleCastleNpcUpgrade(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName, bool bIsLeader);
	void HandleCastleGateOperate(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName);
	void SendCastleStateAnswer(FClientSession& Session);
	int32 CastleGuildRank(const FString& GuildName) const;
	const FCastleNpcCache* CastleFindNpc(const TArray<FCastleNpcCache>& List, int32 Number, int32 Index) const;
	FCastleNpcCache* CastleFindNpcMutable(TArray<FCastleNpcCache>& List, int32 Number, int32 Index);
	int32 CastleNpcBuyCost(const FCastleNpcCache& Def) const;
	int64 CastleNpcRepairCost(const FCastleNpcCache& Npc) const;
	bool CastleResolveUpgrade(int32 Number, int32 UpType, int32 UpValue, const FCastleNpcCache& Npc, FCastleUpgradeStep& OutStep, int32& OutNextLevel, int32& OutSendValue, int32& OutUpIndex) const;
	int32 CastleCountGems(FCharRecord& Rec) const;
	int32 CastleConsumeGems(FCharRecord& Rec, int32 Count);
	void SendDataCastleNpcBuy(int32 Index, const FCastleNpcCache& Npc, int32 Cost);
	void SendDataCastleNpcRepair(int32 Index, int32 Number, int32 NpcIndex, int32 Cost);
	void SendDataCastleNpcUpgrade(int32 Index, int32 Number, int32 NpcIndex, int32 UpType, int32 UpValue, int32 UpIndex);
	void SendDataCastleRegAttackGuild(int32 Index, const FString& GuildName);
	void SendDataCastleRegMark(int32 Index, const FString& GuildName, int32 ItemPos, int32 Marks);
	void SendDataCastleGiveUp(int32 Index, const FString& GuildName, bool bGiveUp, int32 Marks);
	void SendDataCastleOwnerChange(bool bOccupied, const FString& GuildName);
	// ---- UE-CP-101: PK / duelo / area segura
	struct FPkZone
	{
		int32 Map = 0;
		int32 StartX = 0;
		int32 StartY = 0;
		int32 EndX = 0;
		int32 EndY = 0;
		int32 Type = 1; // 1 = area segura (bloqueia PvP); 2 = sem outlaw (nao aplica PK)
	};
	void PkTick(float DeltaTime);
	void PkApplyTimeToChar(FCharRecord& C, int32 Delta, FClientSession* Sess);
	bool PkInZone(int32 ZoneType, int32 Map, int32 X, int32 Y) const;
	void SendPkLevel(FClientSession& Session, int32 Level);
	void HandleDuel(FClientSession& Session, const uint8* P, int32 Size, uint8 Sub);
	void ResetDuelState(FClientSession& Session);
	void SendDuelStart(FClientSession& Session, int32 Result, const FClientSession* Other);
	void SendDuelOk(FClientSession& Session, const FClientSession* Requester);
	void SendDuelEnd(FClientSession& Session, int32 Result);
	void SendDuelScore(FClientSession& Session, const FClientSession& Other);
	void SendDuelWin(FClientSession& Session, const FString& WinnerName, const FString& LoserName);
	void SendRankingDuelSave(const FAccountRecord& Acc, const FCharRecord& C, int32 WinScore, int32 LoseScore);
	bool DuelActiveBetween(const FString& A, const FString& B) const;
	// UE-CP-090: relacao/alianca/rival (0xE5/0xE6), lista de uniao (0xE9), expulsar da uniao (0xEB), marca e placar
	void HandleGuildRelationRequest(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildRelationAnswer(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildUnionList(FClientSession& Session, const uint8* P, int32 Size);
	void HandleGuildKickUnion(FClientSession& Session, const uint8* P, int32 Size);
	void SendWarScoreToGuild(const FAoaGuildRecordWire& Guild, int32 SelfScore, int32 OppScore);
	FAoaGuildRecordWire* FindGuildByName(const FString& GuildName);
	const FAoaGuildRecordWire* FindGuildByNameConst(const FString& GuildName) const;
	void StoreGuildInCache(const FAoaGuildRecordWire& Guild);
	int32 AllocGuildNumber();
	FString SessionCharName(const FClientSession& Session) const;
	FClientSession* FindSessionByGuildIndex(int32 Index);
	TArray<uint8> BuildGuildListPacket(const FAoaGuildRecordWire* Rec);
	void SendGuildListToSession(FClientSession& Session, const FAoaGuildRecordWire* Rec);
	void BroadcastGuildList(const FAoaGuildRecordWire& Rec);
	bool SendPlainOrC4(FClientSession& Session, const TArray<uint8>& PlainC2);
	bool SendToSessionEncoded(FClientSession& Session, const TArray<uint8>& PlainC1OrC2);
	int32 FindAccount(const FString& Account) const;
	FAccountRecord* CurrentAccount(FClientSession& Session);

	bool EnsureLiveSocket();
	void CloseLiveSocket();
	bool SendLivePackets();

	// JoinServer dedicado (TCP 55970, protocolo JS do SOURCE/MuServer/JoinServer)
	bool EnsureJoinLink();
	void CloseJoinLink();
	void PollJoinLink();
	bool SendToJoinServer(const TArray<uint8>& Data);
	bool SendJoinServerInfo();
	bool SendJoinUserInfo();
	bool SendJoinDisconnect(const FClientSession& Session);
	void CompleteJoinLogin(FClientSession& Session, bool bOk, int32 JoinResult);

	// DataServer dedicado (TCP 55960, protocolo DS do SOURCE/MuServer/DataServer)
	bool EnsureDataLink();
	void CloseDataLink();
	void PollDataLink();
	bool SendToDataServer(const TArray<uint8>& Data);
	bool SendDataSourceInfo();
	friend class FAoaCharacterMirrorTest;
	static TArray<uint8> BuildCharacterMirror(const FAccountRecord& Acc, const FCharRecord& C);
	void PushCharactersToDataServer();
	void SendDataCharListRequest(const FString& Account);
	void SendDataCharInfoRequest(const FString& Account, const FString& DsName);
	void SendDataCharCreate(const FString& Account, const FString& Name, int32 Class, int32 Slot = -1);
	void SendDataCharDelete(const FString& Account, const FString& Name);
	void HandleDataCharList(const uint8* P, int32 Size);
	void HandleDataCharInfo(const uint8* P, int32 Size);
	FCharRecord* FindOrCreateCharForData(FAccountRecord& Acc, const FString& DsName, int32 Slot);

	FSocket* Listener = nullptr;
	FSocket* LiveSocket = nullptr;
	FSocket* JoinLink = nullptr;
	TArray<uint8> JoinLinkBuffer;
	bool bJoinRegistered = false;
	int32 JoinInfoResult = -1;
	double NextJoinAttempt = 0.0;
	int32 JoinPendingCounter = 1;
	int32 CounterJoinAuthOk = 0;
	int32 CounterJoinAuthFail = 0;
	int32 CounterJoinDisconnects = 0;
	int32 CounterJoinLinkFails = 0;

	FSocket* DataLink = nullptr;
	TArray<uint8> DataLinkBuffer;
	bool bDataRegistered = false;
	int32 DataInfoResult = -1;
	double NextDataAttempt = 0.0;
	int32 CounterDataPushes = 0;

	TArray<FClientSession> Sessions;

	TArray<FAccountRecord> Accounts;
	FString AccountsFile;
	FString Status = TEXT("parado");

	int32 Port = 55901;
	int32 ServerCode = 0;
	int32 MaxUsers = 100;
	FString ServerName = TEXT("GameServer");
	FString ConnectHost = TEXT("127.0.0.1");
	int32 ConnectTcpPort = 44405;
	double LiveInterval = 5.0;
	bool bSimulateJoinServer = true;
	bool bUseJoinServer = true;
	bool bUseDataServer = true;
	FString JoinHost = TEXT("127.0.0.1");
	int32 JoinPort = 55970;
	FString DataHost = TEXT("127.0.0.1");
	int32 DataPort = 55960;
	bool bConfigEnabled = true;
	bool bRunning = false;
	bool bDataPullRequested = false;
	int32 DataReqCounter = 1;
	int32 CounterDataPulls = 0;
	int32 CounterDataPullChars = 0;
	int32 CounterDataCreates = 0;
	int32 CounterDataCreateOk = 0;
	int32 CounterDataDeletes = 0;
	int32 CounterDataDeleteOk = 0;
	int32 CounterDataGuildSaves = 0;
	int32 CounterDataGuildGets = 0;
	int32 CounterDataGuildResults = 0;
	bool bHasLastGuildRecord = false;
	uint8 LastGuildResult = 0;
	FAoaGuildRecordWire LastGuildRecord;
	FString LastGuildAccount;
	FString LastGuildCharacter;
	TMap<FString, FAoaGuildRecordWire> GuildByChar;
	struct FGuildJoinRequest
	{
		FString RequesterAccount;
		FString RequesterChar;
		int32 RequesterIndex = 0;
		FString TargetAccount;
		FString TargetChar;
	};
	TArray<FGuildJoinRequest> GuildJoinRequests;
	TMap<FString, FString> GuildWarPending; // guild alvo (lower) -> guild atacante (nome)
	struct FGuildRelationRequest
	{
		int32 RelationType = 0; // 1 uniao/alianca, 2 rival
		int32 RequestType = 0;  // 1 entrar, 2 desfazer
		int32 RequesterIndex = 0;
		FString RequesterChar;
		FString TargetChar;
	};
	TArray<FGuildRelationRequest> GuildRelationRequests;
	// config runtime.json -> game_server.guild_*
	int32 GuildAllianceMinUser = 1;
	int32 GuildAllianceMaxCount = 10;
	int32 GuildWarKillScore = 1;
	int32 GuildWarWinScore = 0;
	int32 NextGuildNumber = 1;
	int32 CounterGuildLists = 0;
	int32 CounterGuildCreates = 0;
	int32 CounterGuildDeletes = 0;
	int32 CounterGuildInvites = 0;
	int32 CounterGuildAccepts = 0;
	int32 CounterGuildRankOps = 0;
	int32 CounterGuildBroadcasts = 0;
	int32 CounterGuildWarOps = 0;
	int32 CounterGuildTypes = 0;
	int32 CounterGuildViewports = 0;
	int32 CounterGuildRelations = 0;
	int32 CounterGuildRelationAccepts = 0;
	int32 CounterGuildUnionLists = 0;
	int32 CounterGuildUnionKicks = 0;
	int32 CounterGuildWarKills = 0;
	int32 CounterGuildMarks = 0;
	// UE-CP-097: Gens
	TMap<FString, FGensCharState> GensByChar;
	int32 GensReqSeq = 1;
	FString LastGensResult;
	int32 CounterGensInserts = 0;
	int32 CounterGensDeletes = 0;
	int32 CounterGensMemberRequests = 0;
	int32 CounterGensRewardRequests = 0;
	int32 CounterGensRewardsGranted = 0;
	int32 CounterGensRewardItems = 0; // UE-CP-098: itens entregues no inventario via recompensa Gens
	int32 CounterGensRewardFull = 0;  // UE-CP-098: pedidos recusados por inventario cheio (result=3)
	int32 CounterGensUpdates = 0;
	int32 CounterGensKills = 0;
	int32 CounterGensDataGets = 0;
	int32 CounterGensDataResponses = 0;
	int32 CounterGensBroadcasts = 0;
	int32 CounterGensViewportSends = 0;
	int32 CounterGensDisableMove = 0;
	int32 CounterGensPartyLocked = 0;
	int32 CounterGensFloodBlocked = 0;
	TMap<FString, double> GensFloodKillTimes;
	bool bGensEnabled = true;
	int32 GensInsertMinLevel = 0;
	bool bGensGuildLock = false;
	bool bGensPartyLock = false;
	int32 GensKillerIncrease = 10;
	int32 GensVictimDecrease = 5;
	int32 GensKillerMin = 0;
	int32 GensKillerMax = 100;
	int32 GensVictimMin = 0;
	int32 GensVictimMax = 100;
	int32 GensRewardStartDay = 1;
	int32 GensRewardEndDay = 31;
	bool bGensRewardDeliverItems = true; // UE-CP-098: entrega real dos itens (GDCreateItemSend) no inventario do personagem
	bool bGensRequireBattleMap = false;
	int32 GensContributionFloodTime = 0; // UE-CP-111: segundos (ServerInfo GensSystemContributionFloodTime)
	int32 GensViewportRange = 15;        // UE-CP-111: alcance em tiles MU para 0xF8:05
	TArray<int32> GensBattleMaps;
	// UE-CP-099: NpcTalk (EventLeoTheHelper / EventSantaClaus / mordomos Gens)
	TMap<FString, FNpcTalkCharState> NpcTalkByChar;
	FString LastNpcTalkResult;
	int32 CounterNpcTalkTalks = 0;
	int32 CounterNpcTalkLeoGets = 0;
	int32 CounterNpcTalkSantaGets = 0;
	int32 CounterNpcTalkRewards = 0;
	int32 CounterNpcTalkRewardItems = 0;
	int32 CounterNpcTalkAlready = 0;
	int32 CounterNpcTalkFull = 0;
	int32 CounterNpcTalkDataGets = 0;
	int32 CounterNpcTalkDataResponses = 0;
	int32 CounterNpcTalkSaves = 0;
	int32 CounterNpcTalkStewards = 0;
	bool bNpcTalkEnabled = true;
	bool bNpcTalkDeliverItems = true;
	int32 NpcTalkLeoBagId = 55;
	int32 NpcTalkSantaBagId = 69;
	int32 NpcTalkLeoClass = 371;
	int32 NpcTalkSantaClass = 465;
	int32 NpcTalkDuprianClass = 543;
	int32 NpcTalkVanertClass = 544;
	int32 NpcTalkRewardSeed = -1;
	int32 NpcTalkRewardRolls = 0;
	int32 NpcTalkSnowmanClass = 467;
	int32 NpcTalkSnowmanGate = 22;
	TMap<int32, int32> ShopIdByNpcClass;
	TMap<FIntPoint, int32> ShopUnitsSold;
	int32 LastNpcTalkShopId = -1;
	int32 CounterNpcTalkSnowman = 0;
	int32 CounterNpcTalkShops = 0;
	// UE-CP-100: Master Skill Tree + Cash Shop (espelho do DataServer)
	TMap<FString, FMasterCharState> MasterByChar;
	TMap<FString, FCashAccountState> CashByAccount;
	FString LastMasterResult;
	FString LastCashResult;
	int32 CounterMasterGets = 0;
	int32 CounterMasterSaves = 0;
	int32 CounterMasterClientPushes = 0;
	int32 CounterMasterDataResponses = 0;
	int32 CounterMasterLearns = 0;
	int32 CounterMasterLearnFails = 0;
	int32 CounterMasterLevelUps = 0;
	TMap<int32, FMasterNodeCfg> MasterTreeNodes;
	int32 CounterCashPointGets = 0;
	int32 CounterCashPointResponses = 0;
	int32 CounterCashSynces = 0;
	int32 CounterCashAddSaves = 0;
	int32 CounterCashSubSaves = 0;
	int32 CounterCashItemInserts = 0;
	int32 CounterCashItemDeletes = 0;
	// UE-CP-114: Cash Shop original (D2 02..0B / 18:01..06 / 34)
	bool bCashShopEnabled = true;
	int32 CashShopScriptVersion[3] = { 0, 0, 0 };
	int32 CashShopBannerVersion[3] = { 0, 0, 0 };
	TMap<int32, FCashProductCfg> CashProductsByMain;
	TMap<int32, FCashProductCfg> CashProductsByBase;
	TMap<int32, FCashPackageCfg> CashPackagesByMain;
	TMap<uint32, uint32> CashPeriodicItems; // serial -> time (CashShopPeriodicItem)
	int32 CounterCashOpen = 0;
	int32 CounterCashBuys = 0;
	int32 CounterCashGifts = 0;
	int32 CounterCashItemNums = 0;
	int32 CounterCashItemUses = 0;
	int32 CounterCashPeriodic = 0;
	int32 CounterCashClientPoints = 0;
	// UE-CP-115: loja de NPC (0x32/0x33) e ItemValue.txt
	bool bShopEnabled = true;
	int32 ShopTaxPercent = 0;
	TArray<FItemValueRow> ItemValues;
	FString LastShopResult;
	int32 CounterShopOpens = 0;
	int32 CounterShopBuys = 0;
	int32 CounterShopBuyFails = 0;
	int32 CounterShopSells = 0;
	int32 CounterShopSellFails = 0;
	// UE-CP-117: Castle Siege
	FString LastCastleResult;
	int32 CounterCastleStateReqs = 0;
	int32 CounterCastleDataGets = 0;
	int32 CounterCastleDataResponses = 0;
	int32 CounterCastleRegs = 0;
	int32 CounterCastleGiveUps = 0;
	int32 CounterCastleRegMarks = 0;
	int32 CounterCastleTaxOps = 0;
	int32 CounterCastleDrawOuts = 0;
	int32 CounterCastleOwnerMarks = 0;
	// UE-CP-118
	int32 CounterCastleExtraGets = 0;
	int32 CounterCastleExtraResps = 0;
	int32 CounterCastleNpcBuyReqs = 0;
	int32 CounterCastleNpcRepairReqs = 0;
	int32 CounterCastleNpcUpgradeReqs = 0;
	int32 CounterCastleNpcOps = 0;
	int32 CounterCastleNpcLists = 0;
	int32 CounterCastleRegLists = 0;
	int32 CounterCastleAttackLists = 0;
	int32 CounterCastleGateOps = 0;
	// UE-CP-101: PK / duelo / area segura
	bool bPkEnabled = true;
	int32 PkMinLevel = 5;
	bool bPkLimitFree = false;
	int32 PkDownTime1 = 3600;
	int32 PkDownTime2 = 3600;
	float PkTickSeconds = 1.0f;
	double PkTickAccum = 0.0;
	TArray<int32> PkNonPkMaps;
	TArray<int32> PkNonOutlawMaps;
	TArray<FPkZone> PkSafeZones;
	bool bDuelEnabled = true;
	int32 DuelFightCount = 5;
	float DuelRequestTimeout = 30.0f;
	float DuelTimeout = 60.0f;
	FString LastPvpRuleResult;
	FString LastDuelResult;
	int32 CounterPvpKillsProcessed = 0;
	int32 CounterPvPExempt = 0;
	int32 CounterPkLevelUps = 0;
	int32 CounterPkTimeTicks = 0;
	int32 CounterDuelStarts = 0;
	int32 CounterDuelAccepts = 0;
	int32 CounterDuelRejects = 0;
	int32 CounterDuelEnds = 0;
	int32 CounterDuelWins = 0;
	int32 CounterDuelRankSaves = 0;
	int32 CounterItemStreams = 0;
	TMap<FString, int32> DataCharSlots;
	// protocolo C3/C4 (SimpleModulus + Xor32 do GameServer original)
	FAoaPacketCrypt Crypt;
	bool bC3C4ConfigEnabled = true;
	bool bC3C4CheckSerial = true;
	int32 CounterC3 = 0;
	int32 CounterC4 = 0;
	int32 CounterCryptFail = 0;
	int32 CounterEncryptedSent = 0;
	double NextLiveTime = 0.0;
	double NextConnectAttempt = 0.0;
	bool bLiveConnectionTried = false;

	// contadores
	int32 CounterFrames = 0;
	int32 CounterLogins = 0;
	int32 CounterCharsCreated = 0;
	int32 CounterCharsDeleted = 0;
	int32 CounterEnters = 0;
	int32 CounterChats = 0;
	int32 CounterMoves = 0;
	int32 CounterLiveSent = 0;
	int32 CounterLiveFailed = 0;
	int32 CounterInvalid = 0;
};
