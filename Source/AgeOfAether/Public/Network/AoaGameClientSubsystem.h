#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "SelectChar/AoaSelectCharTypes.h"
#include "Network/AoaPacketCrypt.h"
#include "AoaGameClientSubsystem.generated.h"

class FSocket;

UENUM(BlueprintType)
enum class EAoaGameClientEvent : uint8
{
	None,
	Login,
	CharList,
	CreateChar,
	DeleteChar,
	SelectChar,
	Logout,
	Disconnected,
	CharacterItems,
	CharacterPreviews,
	Guild,
	Gens,
	NpcTalk,
	Master,
	CashShop,
	Pk,
	Duel
};

/** UE-CP-100: item do Cash Shop enviado no sync UE -> GameServer -> DataServer (0x18:32). */
USTRUCT(BlueprintType)
struct FAoaCashSyncItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Base = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Main = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Package = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") double Coin = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 ProductType = 80;
};

/** UE-CP-113: item da lista de loja (server -> client C2 31). */
USTRUCT(BlueprintType)
struct FAoaShopListItem
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Level = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Skill = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Luck = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Option = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Excellent = 0;
};

/** UE-CP-111: entrada do viewport Gens (server -> client 0xF8:05). */
USTRUCT(BlueprintType)
struct FAoaGensViewportEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Family = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Index = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Rank = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Symbol = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Contribution = 0;
};

USTRUCT(BlueprintType)
struct FAoaClientGuildMember
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Client") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Number = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") bool bConnected = false;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Status = 0; // status original MU: 0 membro, 32 battle, 64 office, 128 master
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Rank = 0;   // 0 member, 1 officer, 2 leader (derivado de Status)
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Level = 1;
};

struct FAoaClientUnionEntry
{
	FString Guild;
	int32 MemberNum = 0;
	TArray<uint8> Mark;
};

USTRUCT(BlueprintType)
struct FAoaClientItemInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") FString DefinitionId;
	UPROPERTY(BlueprintReadOnly, Category = "Client") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Quantity = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Client") FAoaItemEnhancement Enhancement;
	UPROPERTY(BlueprintReadOnly, Category = "Client") FString EnhancementText;
};

USTRUCT(BlueprintType)
struct FAoaClientCharacterInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Class = 0;
	/** SC-01G: raw server-confirmed class evolution state (F3 00 tail extension). */
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 ClassTier = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Level = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Map = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 X = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Y = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int64 Zen = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") FString Name;
};

USTRUCT(BlueprintType)
struct FAoaClientEnterInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Result = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Slot = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Map = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 X = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Y = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Level = 1;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int64 Zen = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 Class = 0;
	/** SC-01G: raw server-confirmed class evolution state (F3 03 byte 34; 0 when absent). */
	UPROPERTY(BlueprintReadOnly, Category = "Client") int32 ClassTier = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Client") FString Name;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAoaGameClientEvent, EAoaGameClientEvent, int32);

/**
 * Cliente TCP do GameServer reconstruido (protocolo F1/F3 sobre framing MU C1/C2).
 * Assincrono: as requisicoes enviam o pacote e o Tick() le a resposta e dispara OnEvent.
 * Usado pelo lobby (login/lista/criar/excluir/selecionar) com fallback offline se o servidor nao responder.
 */
UCLASS()
class UAoaGameClientSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bSocketActive || bWantsTick; }

	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestLogin(const FString& Account, const FString& Password);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCharList();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCreateChar(int32 Slot, int32 Class, const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestDeleteChar(int32 Slot, const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestSelectChar(int32 Slot);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestLogout();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") void Disconnect();

	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsConnected() const { return Socket != nullptr; }
	/** 0 = sem conexao, 1 = conectado, 2 = logado, 3 = no jogo. */
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetSessionState() const { return SessionState; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetLoginResult() const { return LoginResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetLastResult() const { return LastResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetLastError() const { return LastError; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") TArray<FAoaClientCharacterInfo> GetCharacters() const { return Characters; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FAoaClientEnterInfo GetEnterInfo() const { return EnterInfo; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetStatus() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetCurrentAccount() const { return CurrentAccount; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetRecentChat() const { return FString::Join(RecentChat, TEXT(" | ")); }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasCharacterList() const { return bHasCharList; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetCryptoStatus() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") void ReloadCryptoConfig();
	/** Pede ao GameServer o stream de inventario/equipamento do personagem selecionado (F3 0x31). */
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCharacterItems();
	/** Astrario: projecao visual enxuta (equipamento ativo) de todos os personagens da conta (F3 0x32). */
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCharacterPreviews();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") TArray<FAoaSelectCharPreviewData> GetCharacterPreviews() const { return CharacterPreviews; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasCharacterPreviews() const { return bHasCharacterPreviews; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetCharacterPreviewsResult() const { return CharacterPreviewsResult; }
	/** UE-CP-122: envia ao GameServer as 12 linhas de equipamento ativas (192 B, codec AoaItemRow) para sincronizar o loadout local. */
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestSyncEquipment(const TArray<uint8>& Rows192);
	/** SC-01: sincroniza a tile MU atual do personagem em jogo (C1 08 F3 13); o GameServer valida a sessao e responde o ack. */
	/** SC-01 (dev/teste): fecha o socket TCP mantendo o objeto para que PollSocket detecte a queda e emita Disconnected. */
	void DevDropSocketKeepObject();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestMove(int32 X, int32 Y);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetMoveAckCount() const { return MoveAckCount; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetLastMoveAck() const { return LastMoveAck; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") TArray<FAoaClientItemInfo> GetCharacterItems() const { return CharacterItems; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetServerExtInventory() const { return ServerExtInventory; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetServerExtWarehouse() const { return ServerExtWarehouse; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasCharacterItems() const { return bHasCharacterItems; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetCharacterItemsSummary() const;

	// ---- Guild protocol (C1 52 lista / C1 55 GuildMasterInfoSave / C1 53 delete; respostas C2 52 / C1 56 / C1 53)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildList();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildCreate(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildDelete();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildInvite(int32 TargetIndex);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildInviteAnswer(int32 RequesterIndex, bool bAccept);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildMasterAnswer(bool bAccept);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildAssignStatus(const FString& Name, int32 Status);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildKick(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildTransferLeader(const FString& Name);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildAssignType(int32 Type);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildWar(const FString& TargetGuild, int32 Action);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildViewport(int32 GuildNumber);
	bool SendGuildAssignRaw(const TArray<uint8>& P);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGuildType() const { return GuildType; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGuildNumber() const { return GuildNumber; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetRivalGuild() const { return RivalGuild; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetUnionGuild() const { return UnionGuild; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetWarState() const { return WarState; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetWarType() const { return WarType; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildWarSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildViewportSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGuildTypeResult() const { return GuildTypeResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") void SetGuildAutoSync(bool bEnable) { bGuildAutoSyncEnabled = bEnable; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsGuildAutoSyncEnabled() const { return bGuildAutoSyncEnabled; }
	// UE-CP-090: marca, placar de guerra por kills e relacao/uniao de guilda (0xE5/0xE6/0xE9/0xEB)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildRelation(int32 RelationType, int32 RequestType, int32 TargetGuildIndex);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildRelationAnswer(int32 RelationType, int32 RequestType, bool bAccept, int32 TargetGuildIndex);
	// UE-CP-116: C1 07 E5 por NOME de guilda (TargetIndex=0 + extensao guildName[16]); liga a janela Guild ao handshake E5/E6
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildRelationByName(int32 RelationType, int32 RequestType, const FString& TargetGuildName);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildNameText() const { return GuildName; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasGuildRelationRequest() const { return bHasRelationRequest; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetRelationType() const { return RelationType; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetRelationRequestType() const { return RelationRequestType; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetRelationTargetIndex() const { return RelationTargetIndex; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetRelationRequesterGuild() const { return RelationRequesterGuild; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildUnionList();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildKickUnion(const FString& InGuildName);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGuildMarkUpdate(const TArray<uint8>& Mark);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") void SetGuildCreateMark(const TArray<uint8>& Mark);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildMarkHex() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") TArray<uint8> GetGuildMarkBytes() const { return GuildMark; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildViewportMarkHex() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGuildWarScore() const { return GuildWarScore; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildRelationSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetUnionListSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGuildInviteRequesterIndex() const { return GuildInviteRequesterIndex; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasGuildInviteRequest() const { return bHasGuildInviteRequest; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsGuildManagerReady() const { return bGuildManagerReady; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGuildAssignResult() const { return GuildAssignResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") TArray<FAoaClientGuildMember> GetGuildMembers() const { return GuildMembers; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasGuild() const { return bHasGuildList && GuildResult == 1 && GuildMembers.Num() > 0; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildName() const { return GuildName; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGuildTotalScore() const { return GuildTotalScore; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGuildSummary() const;
	// ---- UE-CP-097: Gens (C1 F8 01/03/09/0B -> respostas 0xF8 02/04/07/0A)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGensInsert(int32 InFamily);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGensDelete();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGensReward();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestGensMember();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGensSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensFamily() const { return GensFamily; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensContribution() const { return GensContribution; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensRank() const { return GensRank; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensSymbol() const { return GensSymbol; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensNextContribution() const { return GensNextContribution; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensInsertResult() const { return GensInsertResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensDeleteResult() const { return GensDeleteResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensRewardResult() const { return GensRewardResult; }
	// UE-CP-111: viewport 0xF8:05 e disable move 0xF8:08
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensViewportCount() const { return GensViewport.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetGensViewportSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsGensMoveDisabled() const { return bGensMoveDisabled; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetGensDisableMoveCount() const { return GensDisableMoveCount; }
	// ---- UE-CP-099: NpcTalk (C1 30 talk / 31 close / D0 09 Leo / D0 10 Santa; respostas F3 40 server command, F9 01 quest world, F3 31 itens)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestNpcTalk(int32 NpcClass);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestNpcTalkClose();
	// UE-CP-113: Snowman (D0 0A), lista de loja (C2 31), teleporte (F3 56) e Zen (F3 57)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestNpcSnowman();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetShopListCount() const { return ShopList.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetShopListSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool ConsumeServerTeleport(int32& OutMap, int32& OutX, int32& OutY);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool ConsumeServerZen(int64& OutZen);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetServerEventSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestLeoHelper();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestSantaClaus();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetNpcTalkSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetNpcTalkKind() const { return NpcTalkKind; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetNpcTalkRewardResult() const { return NpcTalkRewardResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetNpcTalkShopResult() const { return NpcTalkShopResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsNpcTalkDialogOpen() const { return bNpcTalkOpen; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsNpcTalkPending() const { return bNpcTalkPending; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetQuestWorldNpcClass() const { return QuestWorldNpcClass; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetQuestWorldContribution() const { return QuestWorldContribution; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetServerCommandType() const { return ServerCmdType; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetServerCommand1() const { return ServerCmd1; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetServerCommand2() const { return ServerCmd2; }
	// ---- UE-CP-100: Master Skill Tree (F3 50/53 do GameServer; push C2 F3 54) e Cash Shop (D2 01; sync C2 F3 55)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestMasterStatePush(int32 InMasterLevel, int32 InMasterPoint, int64 InMasterExperience, const TArray<int32>& NodeIds, const TArray<int32>& Levels);
	// UE-CP-112: F3 52 original (aprender skill) e F3 51 (level up)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestMasterLearn(int32 NodeId);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetMasterSkillResultType() const { return MasterSkillResultType; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetMasterSkillResultFlag() const { return MasterSkillResultFlag; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetMasterMaxLevel() const { return MasterMaxLevel; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetMasterLevelUpCount() const { return MasterLevelUpCount; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCashShopSync(int64 WCoinC, int64 WCoinP, int64 GoblinPoint, const TArray<FAoaCashSyncItem>& Items);
	// UE-CP-115: loja de NPC original (C1 04 32 slot compra; C1 04 33 slot venda)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestShopBuy(int32 Slot);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestShopSell(int32 Slot);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetShopTradeSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetShopBuyResult() const { return ShopBuyResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetShopSellResult() const { return ShopSellResult; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetShopBoughtItemId() const { return ShopBoughtItemId; }
	// UE-CP-117: Castle Siege original (C1 B2 00..04/08/09/10 e C1 B9 02)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeState();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeRegister();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeGiveUp(bool bGiveUp);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeGuildRegInfo();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeRegMark(int32 ItemPos);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeTaxInfo();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeTaxChange(int32 TaxType, int32 Rate);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeMoneyDraw(int64 Amount);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeOwnerMark();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetCastleSiegeSummary() const;
	// UE-CP-118: Castle Siege NPCs/listas/portao (C1 B2 05/06/07/12, B3, B4, B5)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeNpcBuy(int32 NpcNumber, int32 NpcIndex);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeNpcRepair(int32 NpcNumber, int32 NpcIndex);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeNpcUpgrade(int32 NpcNumber, int32 NpcIndex, int32 UpType, int32 UpValue);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeNpcDbList(int32 MonsterCode);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeRegGuildList();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeAttackGuildList();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCastleSiegeGateOperate(int32 Operate, int32 Index1, int32 Index2);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetShopLastMoney() const { return ShopLastMoney; }
	// UE-CP-114: Cash Shop original (C1 D2 00 points / 02 open / 03 buy / 04 gift / 05 item num / 0B item use)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCashPoint();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCashOpen(bool bClose);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCashBuy(int32 PackageMainIndex, int32 Category, int32 ProductMainIndex, int32 ItemIndex, int32 CoinIndex, int32 MileageFlag);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCashGift(int32 PackageMainIndex, int32 Category, int32 ProductMainIndex, int32 SaleZone, int32 ItemIndex, int32 CoinIndex, int32 MileageFlag, const FString& GiftName, const FString& GiftText);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCashItemList(int32 InventoryPage, int32 InventoryType);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestCashItemUse(int32 BaseItemCode, int32 MainItemCode, int32 ItemIndex, int32 ProductType);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetCashShopSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetMasterStateSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetCashWalletSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasMasterState() const { return bHasMasterState; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetMasterLevel() const { return MasterLevel; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetMasterPoints() const { return MasterPoints; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int64 GetMasterExperience() const { return MasterExperience; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") TArray<int32> GetMasterSkillNodeIds() const { return MasterSkillNodeIds; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") TArray<int32> GetMasterSkillLevels() const { return MasterSkillLevels; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int64 GetCashWCoinC() const { return CashWCoinC; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int64 GetCashWCoinP() const { return CashWCoinP; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int64 GetCashGoblinPoint() const { return CashGoblinPoint; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool HasCashWallet() const { return bHasCashWallet; }
	// ---- UE-CP-101: PK (F3 08) e duelo original (C1 AA 01/02/03/04/0C)
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestDuelStart(int32 TargetIndex, const FString& TargetName);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestDuelAnswer(bool bAccept, int32 TargetIndex, const FString& TargetName);
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool RequestDuelEnd();
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") FString GetPkDuelSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") int32 GetPkLevel() const { return PkLevel; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsDuelInvited() const { return bDuelInvited; }
	UFUNCTION(BlueprintCallable, Category = "Network|GameClient") bool IsDuelActive() const { return bDuelActive; }

	FOnAoaGameClientEvent OnEvent;

private:
	FSocket* Socket = nullptr;
	TArray<uint8> RecvBuffer;
	TArray<FAoaClientCharacterInfo> Characters;
	FAoaClientEnterInfo EnterInfo;
	TArray<FString> RecentChat;
	bool bHasCharList = false;
	bool bWantsTick = false;
	bool bSocketActive = false;
	int32 SessionState = 0;
	int32 LoginResult = -1;
	int32 LastResult = -1;
	int32 PendingKind = 0;
	int32 RequestsSent = 0;
	int32 ResponsesReceived = 0;
	FString LastError;
	FString CurrentAccount;
	double LastActivityTime = 0.0;
	TArray<FAoaClientItemInfo> CharacterItems;
	TArray<FAoaSelectCharPreviewData> CharacterPreviews;
	bool bHasCharacterPreviews = false;
	int32 CharacterPreviewsResult = -1;
	int32 ServerExtInventory = 0;
	int32 ServerExtWarehouse = 0;
	int32 LastItemsSlot = -1;
	int32 LastItemsApplied = 0;
	int32 LastItemsEquipped = 0;
	int32 LastItemsFailed = 0;
	bool bHasCharacterItems = false;
	void ApplyStreamedCharacterItemsToPlayer();
	TArray<FAoaClientGuildMember> GuildMembers;
	FString GuildName;
	int32 GuildTotalScore = 0;
	int32 GuildResult = -1;
	int32 GuildOpResult = -1;
	bool bHasGuildList = false;
	int32 GuildInviteRequesterIndex = -1;
	bool bHasGuildInviteRequest = false;
	bool bGuildManagerReady = false;
	int32 GuildAssignResult = -1;
	int32 GuildAssignType = 0;
	FString GuildAssignTarget;
	// UE-CP-089: tipo/guerra/uniao/rival + viewport + auto-sync Social
	int32 GuildType = 0;
	int32 GuildTypeResult = -1;
	int32 GuildNumber = 0;
	int32 UnionId = 0;
	int32 RivalId = 0;
	int32 WarState = 0;
	int32 WarType = 0;
	FString UnionGuild;
	FString RivalGuild;
	int32 WarResult = -1;
	FString WarDeclareGuild;
	int32 WarDeclareType = 0;
	FString WarEndGuild;
	int32 WarEndResult = -1;
	int32 WarScoreSelf = 0;
	int32 WarScoreOpp = 0;
	int32 WarScoreType = 0;
	int32 GuildViewportNumber = 0;
	int32 GuildViewportType = 0;
	FString GuildViewportGuild;
	FString GuildViewportUnion;
	double NextGuildAutoSyncTime = 0.0;
	FString LastAutoSyncSentGuild;
	bool bGuildAutoSyncEnabled = true;
	// UE-CP-090
	TArray<uint8> GuildMark;
	TArray<uint8> GuildCreateMark;
	TArray<uint8> GuildViewportMark;
	int32 GuildWarScore = 0;
	int32 RelationType = 0;
	int32 RelationRequestType = 0;
	int32 RelationResult = -1;
	int32 RelationTargetIndex = 0;
	bool bHasRelationRequest = false;
	FString RelationRequesterGuild; // UE-CP-116: nome da guilda requisitante (extensao E5 size 23)
	FString PendingRelationTargetGuild; // UE-CP-116: guilda contraparte do pedido E5/E6 em andamento (para sincronizar o Social local)
	TArray<FAoaClientUnionEntry> UnionEntries;
	int32 UnionListResult = -1;
	int32 UnionListCount = 0;
	int32 UnionRivalMemberNum = 0;
	int32 UnionMemberNum = 0;
	int32 UnionKickResult = -1;
	// UE-CP-097: estado Gens
	int32 GensFamily = 0;
	int32 GensRank = 0;
	int32 GensSymbol = 0;
	int32 GensContribution = 0;
	int32 GensNextContribution = 0;
	int32 GensInsertResult = -1;
	int32 GensDeleteResult = -1;
	int32 GensRewardResult = -1;
// UE-CP-111: viewport Gens (0xF8:05) e disable move (0xF8:08)
TArray<FAoaGensViewportEntry> GensViewport;
bool bGensMoveDisabled = false;
int32 GensDisableMoveCount = 0;
	// SC-01: acks de movimento (F3 13) devolvidos pelo GameServer.
	int32 MoveAckCount = 0;
	int32 LastMoveAckX = -1;
	int32 LastMoveAckY = -1;
	FString LastMoveAck;
	// UE-CP-099: estado NpcTalk
	int32 NpcTalkKind = 0;          // 0 nenhum, 1 Leo (371), 2 Santa (465), 3 mordomo Gens (543/544)
	bool bNpcTalkOpen = false;
	bool bNpcTalkPending = false;
	int32 NpcTalkRewardResult = -1; // -1 nenhum, 0 recebido (itens entregues), 1 ja recebido, 3 inventario cheio
	int32 NpcTalkShopResult = -1;   // C1 0B 30 (PMSG_NPC_TALK_SEND) result
	int32 NpcTalkRequestedClass = 0;
	int32 QuestWorldNpcClass = 0;
	int32 QuestWorldContribution = 0;
	int32 ServerCmdType = 0;
	int32 ServerCmd1 = 0;
	int32 ServerCmd2 = 0;
	// UE-CP-100: Master Skill Tree + Cash Shop
	bool bHasMasterState = false;
	int32 MasterLevel = 0;
	int32 MasterPoints = 0;
	int32 MasterMaxLevel = 0;
	int32 MasterLevelUpCount = 0;
	int32 MasterSkillResultType = -1;
	int32 MasterSkillResultFlag = -1;
// UE-CP-113: loja, teleporte e Zen do servidor
TArray<FAoaShopListItem> ShopList;
bool bHasServerTeleport = false;
int32 ServerTeleportMap = -1;
int32 ServerTeleportX = 0;
int32 ServerTeleportY = 0;
int32 ServerTeleportCount = 0;
bool bHasServerZen = false;
int64 ServerZenValue = 0;
	int64 MasterExperience = 0;
	TArray<int32> MasterSkillNodeIds;
	TArray<int32> MasterSkillLevels;
	bool bHasCashWallet = false;
	int64 CashWCoinC = 0;
	int64 CashWCoinP = 0;
	int64 CashGoblinPoint = 0;
	int32 CashPointResult = -1;
	// UE-CP-114: respostas D2 00/02/03/04/06/0B/0C/0D/0E/11/12/15
	int32 CashInitCount = 0;
	int32 CashOpenResult = -1;
	int32 CashBuyResult = -1;
	int32 CashGiftResult = -1;
	int32 CashUseResult = -1;
	int32 CashItemCount = 0;
	int32 CashPageCount = 0;
	int32 CashCurPage = 0;
	int32 CashMaxPage = 0;
	int32 CashScriptVersion[3] = { 0, 0, 0 };
	int32 CashBannerVersion[3] = { 0, 0, 0 };
	int32 CashPeriodicCount = 0;
	TArray<FString> CashItems;
	TArray<FString> CashPeriodicList;
	// UE-CP-115: loja de NPC (respostas C1 32 / C1 33)
	int32 ShopBuyResult = -1;
	int32 ShopSellResult = -1;
	int32 ShopBoughtItemId = 0;
	int32 ShopBoughtLevel = 0;
	int32 ShopBoughtOption = 0;
	int32 ShopBoughtExcellent = 0;
	int32 ShopLastMoney = 0;
	int32 ShopTradeCount = 0;
	// UE-CP-117: Castle Siege
	int32 CastleSiegeResult = -1;
	int32 CastleSiegeState = -1;
	int32 CastleSiegeLeftSec = 0;
	FString CastleOwnerGuild;
	FString CastleOwnerGuildMaster;
	int32 CastleStartDate[5] = { 0, 0, 0, 0, 0 };
	int32 CastleEndDate[5] = { 0, 0, 0, 0, 0 };
	int32 CastleSiegeStartDate[5] = { 0, 0, 0, 0, 0 };
	int32 CastleRegResult = -1;
	int32 CastleGiveUpResult = -1;
	FString CastleRegGuild;
	int32 CastleRegInfoResult = -1;
	int32 CastleRegMarks = 0;
	int32 CastleGiveUp = 0;
	int32 CastleRegRank = 0;
	int32 CastleRegMarkResult = -1;
	int32 CastleTaxResult = -1;
	int32 CastleTaxChaos = 0;
	int32 CastleTaxStore = 0;
	int64 CastleMoney = 0;
	int32 CastleTaxChangeResult = -1;
	int32 CastleTaxType = 0;
	int32 CastleTaxRate = 0;
	int32 CastleDrawResult = -1;
	int64 CastleDrawMoney = 0;
	TArray<uint8> CastleOwnerMark;
	int32 CastleMsgCount = 0;
	// UE-CP-118: Castle Siege NPCs/listas/portao
	int32 CastleNpcBuyResult = -1;
	int32 CastleNpcBuyNumber = 0;
	int32 CastleNpcBuyIndex = 0;
	int32 CastleNpcRepairResult = -1;
	int32 CastleNpcRepairNumber = 0;
	int32 CastleNpcRepairIndex = 0;
	int32 CastleNpcRepairHp = 0;
	int32 CastleNpcRepairMaxHp = 0;
	int32 CastleNpcUpgradeResult = -1;
	int32 CastleNpcUpgradeNumber = 0;
	int32 CastleNpcUpgradeIndex = 0;
	int32 CastleNpcUpgradeType = 0;
	int32 CastleNpcUpgradeValue = 0;
	int32 CastleNpcListResult = -1;
	TArray<FString> CastleNpcList;
	int32 CastleGateResult = -1;
	int32 CastleGateOperate = 0;
	int32 CastleGateIndex = 0;
	int32 CastleRegListResult = -1;
	TArray<FString> CastleRegList;
	int32 CastleAttackListResult = -1;
	TArray<FString> CastleAttackList;
	// UE-CP-101: PK / duelo
	int32 PkIndex = 0;
	int32 PkLevel = 0;
	bool bDuelInvited = false;
	int32 DuelInviteIndex = 0;
	FString DuelInviteName;
	bool bDuelActive = false;
	int32 DuelOtherIndex = 0;
	FString DuelOtherName;
	int32 DuelStartResult = -1;
	int32 DuelEndResult = -1;
	int32 DuelScoreIdx1 = 0;
	int32 DuelScoreIdx2 = 0;
	int32 DuelScore1 = 0;
	int32 DuelScore2 = 0;
	FString DuelWinner;
	FString DuelLoser;
	int32 DuelRoundFlag = -1;
	void UpdateGuildAutoSync();

	// protocolo C3/C4 do cliente (SimpleModulus + Xor32; chaves enc1.dat/dec2.dat do cliente original)
	FAoaPacketCrypt ClientCrypt;
	bool bClientEncryptRequested = true;
	bool bClientCheckSerial = true;
	bool bClientCryptoReady = false;
	uint8 ClientSendSerial = 0xFF;
	uint8 ClientRecvSerial = 0xFF;
	int32 CounterEncSent = 0;
	int32 CounterEncRecv = 0;
	int32 CounterCryptFail = 0;
	FString CryptMode = TEXT("plain");
	void LoadCryptoConfig();

	bool EnsureConnected();
	bool SendPacket(const TArray<uint8>& Data);
	void PollSocket();
	void ProcessBuffer();
	void HandleFrame(const uint8* P, int32 Size);
	void Emit(EAoaGameClientEvent Ev, int32 Result);
};
