#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Network/AoaGuildProtocol.h"
#include "AoaSocialComponent.generated.h"

/** U10 - Social local (sem SQL/rede legado): chat por canais, moderacao (mute/ignore),
 *  grupo, guilda com cargos/permissões, amigos e ranking local. Estado autoritativo no proprio
 *  componente; widgets apenas apresentam e solicitam operacoes. Dados sinteticos locais. */

UENUM(BlueprintType)
enum class EAoaChatChannel : uint8
{
	General,
	System,
	Combat,
	Loot,
	Merchant,
	Party,
	Guild,
	Whisper,
	Count
};

UENUM(BlueprintType)
enum class EAoaGuildRank : uint8
{
	Member,
	Officer,
	Leader
};

UENUM(BlueprintType)
enum class EAoaSocialPermission : uint8
{
	Chat,
	Invite,
	Kick,
	Promote,
	Disband
};

UENUM(BlueprintType)
enum class EAoaSocialCode : uint8
{
	Ok,
	InvalidName,
	InvalidText,
	TextTooLong,
	RateLimited,
	Muted,
	Ignored,
	NotInChannel,
	NotInParty,
	AlreadyInParty,
	PartyFull,
	NotLeader,
	NotInvited,
	InviteExists,
	NotFound,
	AlreadyFriend,
	FriendLimit,
	AlreadyInGuild,
	NotInGuild,
	GuildNameTaken,
	GuildFull,
	PermissionDenied,
	InvalidRank,
	InvalidRequest
};

USTRUCT(BlueprintType)
struct FAoaSocialResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	EAoaSocialCode Code = EAoaSocialCode::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Detail;

	static FAoaSocialResult MakeOk(const FString& InDetail) { FAoaSocialResult R; R.bSuccess = true; R.Code = EAoaSocialCode::Ok; R.Detail = InDetail; return R; }
	static FAoaSocialResult MakeError(EAoaSocialCode InCode, const FString& InDetail) { FAoaSocialResult R; R.bSuccess = false; R.Code = InCode; R.Detail = InDetail; return R; }
};

USTRUCT(BlueprintType)
struct FAoaChatMessage
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int64 Seq = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	EAoaChatChannel Channel = EAoaChatChannel::General;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Sender;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Target;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Text;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	double TimeSeconds = 0.0;
};

USTRUCT(BlueprintType)
struct FAoaSocialMember
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	bool bOnline = true;
};

USTRUCT(BlueprintType)
struct FAoaGuildMember
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	bool bOnline = true;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	EAoaGuildRank Rank = EAoaGuildRank::Member;
};

/** UE-CP-102: relacao de guilda local (aliada/uniao ou rival), espelhando 0xE5/0xE6/0xE9 do GameServer. */
USTRUCT(BlueprintType)
struct FAoaGuildRelation
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int32 Members = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	bool bPending = false;
};

USTRUCT(BlueprintType)
struct FAoaRankingEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int32 Level = 1;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int32 XP = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int32 Score = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Social")
	int32 Rank = 0;
};

DECLARE_MULTICAST_DELEGATE(FOnAoaSocialChanged);

/** U12 ciclo 2: backup serializavel do estado social local (persistencia em save JSON). */
struct FAoaSocialBackup
{
	FString PlayerName;
	TArray<FAoaChatMessage> ChatLog;
	int64 NextSeq = 1;
	TArray<int32> Unread;
	TArray<FString> IgnoredPlayers;
	TArray<FAoaSocialMember> Friends;
	FString PartyLeader;
	TArray<FAoaSocialMember> PartyMembers;
	TArray<FAoaSocialMember> PartyInvites;
	FString GuildName;
	TArray<FAoaGuildMember> GuildMembers;
	TArray<FAoaSocialMember> GuildInvites;
	TArray<FAoaRankingEntry> Ranking;
	// UE-CP-102: relacoes de guilda (aliancas/rivais/pendentes) e marca 8x8 (Mark[32])
	TArray<FAoaGuildRelation> GuildAllies;
	TArray<FAoaGuildRelation> GuildRivals;
	TArray<FAoaGuildRelation> GuildRelationsPending;
	TArray<uint8> GuildMark;
};

UCLASS(ClassGroup = (Social), meta = (BlueprintSpawnableComponent))
class UAoaSocialComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaSocialComponent();

	static constexpr int32 MaxChatEntries = 100;
	static constexpr int32 MaxChatTextLength = 240;
	static constexpr int32 MaxPartyMembers = 5;
	static constexpr int32 MaxFriends = 50;
	static constexpr int32 MaxGuildMembers = 20;
	static constexpr int32 MaxGuildAllies = 10;
	static constexpr int32 MaxGuildRivals = 10;
	static constexpr int32 MaxRankingEntries = 100;

	// ---------------------------------------------------------------- Identidade / constantes
	const FString& GetPlayerName() const { return PlayerName; }
	void SetPlayerName(const FString& Name);
	static const TCHAR* ChannelName(EAoaChatChannel Channel);
	static const TCHAR* GuildRankName(EAoaGuildRank Rank);
	double GetWorldNow() const;
	void SetDebugClockOverride(double Seconds) { DebugClockOverride = Seconds; }
	void ClearDebugClockOverride() { DebugClockOverride = -1.0; }

	// ---------------------------------------------------------------- Chat
	FAoaSocialResult SendChat(EAoaChatChannel Channel, const FString& Text, const FString& Target = FString(), double NowSeconds = -1.0);
	FAoaSocialResult ReceiveChat(EAoaChatChannel Channel, const FString& Sender, const FString& Text, const FString& Target = FString(), double NowSeconds = -1.0);
	FAoaSocialResult SystemMessage(const FString& Text, double NowSeconds = -1.0);
	const TArray<FAoaChatMessage>& GetChatLog() const { return ChatLog; }
	TArray<FAoaChatMessage> GetChatLogFor(EAoaChatChannel Channel, int32 MaxLines = 0) const;
	FString FormatRecentChat(int32 MaxLines = 5) const;
	FString FormatChatForChannel(EAoaChatChannel Channel, int32 MaxLines = 6) const;
	int32 GetUnread(EAoaChatChannel Channel) const;
	int32 GetUnreadTotal() const;
	void MarkChannelRead(EAoaChatChannel Channel);
	FAoaSocialResult MutePlayer(const FString& Name, double DurationSeconds, double NowSeconds = -1.0);
	void UnmutePlayer(const FString& Name);
	bool IsMuted(const FString& Name, double NowSeconds = -1.0) const;
	FAoaSocialResult IgnorePlayer(const FString& Name);
	FAoaSocialResult UnignorePlayer(const FString& Name);
	bool IsIgnored(const FString& Name) const;

	// ---------------------------------------------------------------- Grupo (party local)
	FAoaSocialResult CreateParty(const FString& LeaderName, int32 LeaderLevel);
	FAoaSocialResult InviteToParty(const FString& Requester, const FString& TargetName, int32 TargetLevel);
	FAoaSocialResult AcceptPartyInvite(const FString& TargetName);
	FAoaSocialResult LeaveParty(const FString& Name);
	FAoaSocialResult KickFromParty(const FString& Requester, const FString& TargetName);
	FAoaSocialResult TransferPartyLeader(const FString& Requester, const FString& NewLeader);
	FAoaSocialResult DisbandParty(const FString& Requester);
	bool IsInParty(const FString& Name) const;
	FString GetPartyLeader() const { return PartyLeader; }
	const TArray<FAoaSocialMember>& GetPartyMembers() const { return PartyMembers; }
	const TArray<FAoaSocialMember>& GetPartyInvites() const { return PartyInvites; }
	FString FormatParty() const;

	// ---------------------------------------------------------------- Amigos
	FAoaSocialResult AddFriend(const FString& Name, int32 Level);
	FAoaSocialResult RemoveFriend(const FString& Name);
	FAoaSocialResult SetFriendOnline(const FString& Name, bool bOnline);
	bool IsFriend(const FString& Name) const;
	const TArray<FAoaSocialMember>& GetFriends() const { return Friends; }
	FString FormatFriends() const;

	// ---------------------------------------------------------------- Guilda (cargos e permissoes)
	FAoaSocialResult CreateGuild(const FString& InGuildName, const FString& LeaderName, int32 LeaderLevel);
	FAoaSocialResult InviteToGuild(const FString& Requester, const FString& TargetName, int32 TargetLevel);
	FAoaSocialResult AcceptGuildInvite(const FString& Name);
	FAoaSocialResult KickFromGuild(const FString& Requester, const FString& TargetName);
	FAoaSocialResult SetGuildRank(const FString& Requester, const FString& TargetName, EAoaGuildRank NewRank);
	FAoaSocialResult TransferGuildLeadership(const FString& Requester, const FString& NewLeader);
	FAoaSocialResult LeaveGuild(const FString& Name);
	FAoaSocialResult DisbandGuild(const FString& Requester);
	bool IsInGuild(const FString& Name) const;
	bool HasPermission(const FString& Name, EAoaSocialPermission Permission) const;
	bool GetGuildRank(const FString& Name, EAoaGuildRank& OutRank) const;
	const FString& GetGuildName() const { return GuildName; }
	const TArray<FAoaGuildMember>& GetGuildMembers() const { return GuildMembers; }
	const TArray<FAoaSocialMember>& GetGuildInvites() const { return GuildInvites; }
	FString FormatGuild() const;

	// ---- UE-CP-102: relacoes de guilda (alianca/uniao e rival) + marca 8x8 no Social local
	FAoaSocialResult ProposeGuildAlliance(const FString& Requester, const FString& TargetGuild, int32 TargetMembers = 0);
	FAoaSocialResult AnswerGuildAlliance(const FString& Responder, bool bAccept);
	FAoaSocialResult DeclareGuildRival(const FString& Requester, const FString& TargetGuild, int32 TargetMembers = 0);
	FAoaSocialResult RemoveGuildRelation(const FString& Requester, const FString& TargetGuild);
	bool IsGuildAlly(const FString& GuildName2) const;
	bool IsGuildRival(const FString& GuildName2) const;
	const TArray<FAoaGuildRelation>& GetGuildAllies() const { return GuildAllies; }
	const TArray<FAoaGuildRelation>& GetGuildRivals() const { return GuildRivals; }
	const TArray<FAoaGuildRelation>& GetGuildRelationsPending() const { return GuildRelationsPending; }
	FString FormatGuildRelations() const;
	void SetGuildMark(const TArray<uint8>& InMark);
	const TArray<uint8>& GetGuildMark() const { return GuildMark; }
	FString GetGuildMarkHex() const;

	// ---- Sincronizacao com o DataServer (UE-CP-086): exporta/importa o registro de guilda do wire protocol
	FAoaGuildRecordWire BuildGuildSyncRecord() const;
	bool ApplyGuildSyncRecord(const FAoaGuildRecordWire& Rec);

	// ---------------------------------------------------------------- Ranking local
	FAoaSocialResult UpdateRankingEntry(const FString& Name, int32 Level, int32 XP, int32 Score);
	/** Atualiza nivel/XP preservando o Score acumulado (eventos) ou cria entrada com Score 0. */
	FAoaSocialResult RefreshPlayerRanking(const FString& Name, int32 Level, int32 XP);
	FAoaSocialResult AddRankingScore(const FString& Name, int32 DeltaScore);
	const TArray<FAoaRankingEntry>& GetRanking() const { return Ranking; }
	int32 GetRankingPosition(const FString& Name) const;
	FString FormatRanking(int32 MaxEntries = 5) const;

	FOnAoaSocialChanged OnSocialChanged;

	/** U12 ciclo 2: backup/restauracao validada do estado social local. */
	FAoaSocialBackup BackupState() const;
	bool RestoreState(const FAoaSocialBackup& In, FString& OutWhy);

protected:
	FString PlayerName = TEXT("Aventureiro");
	double DebugClockOverride = -1.0;
	TArray<FAoaChatMessage> ChatLog;
	int64 NextSeq = 1;
	int32 Unread[static_cast<int32>(EAoaChatChannel::Count)] = { 0 };
	TMap<FString, double> MutedUntil;
	TSet<FString> IgnoredPlayers;
	double LastPlayerChatTime = -1000.0;

	FString PartyLeader;
	TArray<FAoaSocialMember> PartyMembers;
	TArray<FAoaSocialMember> PartyInvites;

	TArray<FAoaSocialMember> Friends;

	FString GuildName;
	TArray<FAoaGuildMember> GuildMembers;
	TArray<FAoaSocialMember> GuildInvites;

	// UE-CP-102: relacoes/marca da guilda local + nomes sincronizados do servidor (para remover ao desfazer)
	TArray<FAoaGuildRelation> GuildAllies;
	TArray<FAoaGuildRelation> GuildRivals;
	TArray<FAoaGuildRelation> GuildRelationsPending;
	TArray<uint8> GuildMark;
	FString SyncedUnionGuild;
	FString SyncedRivalGuild;
	void ClearGuildRelations();

	TArray<FAoaRankingEntry> Ranking;

	static bool NormalizeName(const FString& In, FString& Out);
	static bool NormalizeText(const FString& In, FString& Out);
	void AppendMessage(EAoaChatChannel Channel, const FString& Sender, const FString& Text, const FString& Target, double Now, bool bCountUnread);
	void SortRanking();
	FAoaGuildMember* FindGuildMember(const FString& Name);
	const FAoaGuildMember* FindGuildMember(const FString& Name) const;
	FAoaSocialMember* FindPartyMember(const FString& Name);
	void BroadcastChanged();
};
