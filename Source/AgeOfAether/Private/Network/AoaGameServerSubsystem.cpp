#include "Network/AoaGameServerSubsystem.h"
#include "Network/AoaCharacterMirror.h"
#include "Network/AoaDataServerSubsystem.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaItemRowCodec.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformProcess.h"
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
	bool ReadJsonFile(const FString& Path, TSharedPtr<FJsonObject>& Out)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return false; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Out) && Out.IsValid();
	}

	bool JBool(const TSharedPtr<FJsonObject>& O, const FString& Key, bool Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Default;
	}

	double JNum(const TSharedPtr<FJsonObject>& O, const FString& Key, double Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Default;
	}

	FString JStr(const TSharedPtr<FJsonObject>& O, const FString& Key, const FString& Default = FString())
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::String) { return V->AsString(); }
		if (V->Type == EJson::Number) { return FString::SanitizeFloat(V->AsNumber()); }
		return Default;
	}

	int32 JInt(const TSharedPtr<FJsonObject>& O, const FString& Key, int32 Default = 0)
	{
		return FMath::RoundToInt(JNum(O, Key, static_cast<double>(Default)));
	}

	void PutLE16(TArray<uint8>& A, int32 Off, uint16 V)
	{
		A[Off] = static_cast<uint8>(V & 0xFF);
		A[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF);
	}

	void PutLE32(TArray<uint8>& A, int32 Off, uint32 V)
	{
		A[Off] = static_cast<uint8>(V & 0xFF);
		A[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF);
		A[Off + 2] = static_cast<uint8>((V >> 16) & 0xFF);
		A[Off + 3] = static_cast<uint8>((V >> 24) & 0xFF);
	}

	uint16 GetLE16(const uint8* P) { return static_cast<uint16>(P[0] | (P[1] << 8)); }
	uint32 GetLE32(const uint8* P) { return static_cast<uint32>(P[0] | (P[1] << 8) | (P[2] << 16) | (P[3] << 24)); }

	void GsToHex(const TArray<uint8>& B, FString& Out)
	{
		static const TCHAR* Digits = TEXT("0123456789abcdef");
		Out.Reset();
		Out.Reserve(B.Num() * 2);
		for (const uint8 V : B) { Out.AppendChar(Digits[V >> 4]); Out.AppendChar(Digits[V & 0xF]); }
	}

	void GsFromHex(const FString& H, TArray<uint8>& Out, int32 Expected)
	{
		Out.SetNumZeroed(Expected);
		auto Val = [](TCHAR C) -> int32
		{
			if (C >= '0' && C <= '9') { return C - '0'; }
			if (C >= 'a' && C <= 'f') { return C - 'a' + 10; }
			if (C >= 'A' && C <= 'F') { return C - 'A' + 10; }
			return 0;
		};
		const int32 N = FMath::Min(Expected, H.Len() / 2);
		for (int32 i = 0; i < N; ++i) { Out[i] = static_cast<uint8>((Val(H[i * 2]) << 4) | Val(H[i * 2 + 1])); }
	}

	bool GsHasAnyItemRow(const TArray<uint8>& Inv)
	{
		if (Inv.Num() != 249 * 16) { return false; }
		for (int32 S = 0; S < 249; ++S) { if (!AoaItemRow::IsEmpty(Inv.GetData() + S * 16)) { return true; } }
		return false;
	}

	void PutFixedString(TArray<uint8>& A, int32 Off, int32 Len, const FString& S)
	{
		FTCHARToUTF8 Utf8(*S);
		const int32 CopyLen = FMath::Min<int32>(Utf8.Length(), Len - 1);
		if (CopyLen > 0) { FMemory::Memcpy(A.GetData() + Off, Utf8.Get(), CopyLen); }
	}

	FString ReadFixedString(const uint8* P, int32 Len)
	{
		char Buf[64];
		const int32 N = FMath::Min(Len, 63);
		int32 Real = 0;
		while (Real < N && P[Real] != 0) { Buf[Real] = static_cast<char>(P[Real]); ++Real; }
		Buf[Real] = 0;
		return FString(ANSI_TO_TCHAR(Buf));
	}

	bool IsValidCharName(const FString& Name)
	{
		if (Name.Len() < 2 || Name.Len() > 14) { return false; }
		for (const TCHAR C : Name)
		{
			if (!FChar::IsAlnum(C)) { return false; }
		}
		return true;
	}
}

TStatId UAoaGameServerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaGameServerSubsystem, STATGROUP_Tickables);
}

void UAoaGameServerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	AccountsFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("gameserver_accounts.json")));
}

void UAoaGameServerSubsystem::Deinitialize()
{
	StopServer();
	Super::Deinitialize();
}

void UAoaGameServerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	LoadRuntimeConfig();
	SeedAccountsIfMissing();
	ReloadAccounts();
	if (bConfigEnabled)
	{
		StartServer();
	}
}

void UAoaGameServerSubsystem::LoadRuntimeConfig()
{
	bConfigEnabled = true;
	LiveInterval = 5.0;
	ConnectHost = TEXT("127.0.0.1");
	bSimulateJoinServer = true;
	bUseJoinServer = true;
	bUseDataServer = true;
	JoinHost = TEXT("127.0.0.1");
	JoinPort = 55970;
	DataHost = TEXT("127.0.0.1");
	DataPort = 55960;
	GuildAllianceMinUser = 1;
	GuildAllianceMaxCount = 10;
	GuildWarKillScore = 1;
	GuildWarWinScore = 0;
	// UE-CP-097: defaults Gens (configuraveis em runtime.json -> game_server.gens_*)
	bGensEnabled = true;
	GensInsertMinLevel = 0;
	bGensGuildLock = false;
	bGensPartyLock = false;
	GensKillerIncrease = 10;
	GensVictimDecrease = 5;
	GensKillerMin = 0;
	GensKillerMax = 100;
	GensVictimMin = 0;
	GensVictimMax = 100;
	GensRewardStartDay = 1;
	GensRewardEndDay = 31;
	bGensRewardDeliverItems = true;
	bGensRequireBattleMap = false;
	GensContributionFloodTime = 0;
	GensViewportRange = 15;
	GensFloodKillTimes.Reset();
	GensBattleMaps.Reset();
	// UE-CP-099: defaults NpcTalk (configuraveis em runtime.json -> game_server.npc_talk_*)
	bNpcTalkEnabled = true;
	bNpcTalkDeliverItems = true;
	NpcTalkLeoBagId = 55;
	NpcTalkSantaBagId = 69;
	NpcTalkLeoClass = 371;
	NpcTalkSantaClass = 465;
	NpcTalkDuprianClass = 543;
	NpcTalkVanertClass = 544;
	NpcTalkRewardSeed = -1;
	NpcTalkSnowmanClass = 467;
	NpcTalkSnowmanGate = 22;
	ShopIdByNpcClass.Reset();
	LastNpcTalkShopId = -1;
	// UE-CP-114: defaults Cash Shop (ServerInfo CashShopSwitch/CashShopScriptVersion/CashShopBannerVersion)
	bCashShopEnabled = true;
	CashShopScriptVersion[0] = 0; CashShopScriptVersion[1] = 0; CashShopScriptVersion[2] = 0;
	CashShopBannerVersion[0] = 0; CashShopBannerVersion[1] = 0; CashShopBannerVersion[2] = 0;
	CashProductsByMain.Reset(); CashProductsByBase.Reset(); CashPackagesByMain.Reset();
	// UE-CP-115: loja de NPC original (0x30/0x31 + 0x32/0x33) e ItemValue.txt
	bShopEnabled = true;
	ShopTaxPercent = 0;
	ItemValues.Reset();
	LastShopResult = TEXT("nenhuma transacao de loja");
	// UE-CP-101: defaults PK / duelo / area segura (configuraveis em runtime.json -> game_server.pk_* / duel_*)
	bPkEnabled = true;
	PkMinLevel = 5;
	bPkLimitFree = false;
	PkDownTime1 = 3600;
	PkDownTime2 = 3600;
	PkTickSeconds = 1.0f;
	PkNonPkMaps.Reset();
	PkNonOutlawMaps.Reset();
	PkSafeZones.Reset();
	// area segura padrao: cidade de Lorencia cobrindo o PlayerStart do UE (tile MU ~132,118) - original usa atributo safe zone do terreno
	{ FPkZone Z; Z.Map = 0; Z.StartX = 120; Z.StartY = 108; Z.EndX = 150; Z.EndY = 142; Z.Type = 1; PkSafeZones.Add(Z); }
	bDuelEnabled = true;
	DuelFightCount = 5;
	DuelRequestTimeout = 30.0f;
	DuelTimeout = 60.0f;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	TSharedPtr<FJsonObject> Root;
	if (ReadJsonFile(Path, Root))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("game_server"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> GS = V->AsObject();
			bConfigEnabled = JBool(GS, TEXT("enabled"), true);
			LiveInterval = FMath::Clamp(JNum(GS, TEXT("live_interval_seconds"), 5.0), 0.5, 60.0);
			const FString Host = JStr(GS, TEXT("connect_server_host"), TEXT("127.0.0.1"));
			if (!Host.IsEmpty()) { ConnectHost = Host; }
			bSimulateJoinServer = JBool(GS, TEXT("simulate_join_server"), true);
			bUseJoinServer = JBool(GS, TEXT("use_join_server"), true);
			bUseDataServer = JBool(GS, TEXT("use_data_server"), true);
			// UE-CP-090: configuracao de alianca/rival e pontuacao de guerra de guilda
			GuildAllianceMinUser = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("guild_alliance_min_user"), 1.0)), 1, 20);
			GuildAllianceMaxCount = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("guild_alliance_max_count"), 10.0)), 2, 50);
			GuildWarKillScore = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("guild_war_kill_score"), 1.0)), 0, 1000);
			GuildWarWinScore = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("guild_war_win_score"), 0.0)), 0, 100000);
			// UE-CP-097: configuracao do sistema Gens (original ServerInfo: GensSystem*)
			bGensEnabled = JBool(GS, TEXT("gens_enabled"), true);
			GensInsertMinLevel = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_insert_min_level"), 0.0)), 0, 1000);
			bGensGuildLock = JBool(GS, TEXT("gens_guild_lock"), false);
			bGensPartyLock = JBool(GS, TEXT("gens_party_lock"), false);
			GensKillerIncrease = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_killer_contribution_increase"), 10.0)), 0, 100000);
			GensVictimDecrease = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_victim_contribution_decrease"), 5.0)), 0, 100000);
			GensKillerMin = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_killer_min_contribution_increase"), 0.0)), 0, 100000);
			GensKillerMax = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_killer_max_contribution_increase"), 100.0)), 0, 100000);
			GensVictimMin = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_victim_min_contribution_decrease"), 0.0)), 0, 100000);
			GensVictimMax = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_victim_max_contribution_decrease"), 100.0)), 0, 100000);
			GensRewardStartDay = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_reward_start_day"), 1.0)), 1, 31);
			GensRewardEndDay = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_reward_end_day"), 31.0)), 1, 31);
			bGensRewardDeliverItems = JBool(GS, TEXT("gens_reward_deliver_items"), true);
			bGensRequireBattleMap = JBool(GS, TEXT("gens_require_battle_map"), false);
			GensContributionFloodTime = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_contribution_flood_time"), 0.0)), 0, 86400);
			GensViewportRange = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("gens_viewport_range"), 15.0)), 1, 255);
			// UE-CP-099: NpcTalk (Leo/Santa/stewards Gens; original EventItemBagManager 55/69 e NpcTalk.cpp)
			bNpcTalkEnabled = JBool(GS, TEXT("npc_talk_enabled"), true);
			bNpcTalkDeliverItems = JBool(GS, TEXT("npc_talk_deliver_items"), true);
			NpcTalkLeoBagId = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_leo_bag_id"), 55.0)), 0, 1000);
			NpcTalkSantaBagId = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_santa_bag_id"), 69.0)), 0, 1000);
			NpcTalkLeoClass = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_leo_class"), 371.0)), 0, 65535);
			NpcTalkSantaClass = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_santa_class"), 465.0)), 0, 65535);
			NpcTalkDuprianClass = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_duprian_class"), 543.0)), 0, 65535);
			NpcTalkVanertClass = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_vanert_class"), 544.0)), 0, 65535);
			NpcTalkRewardSeed = static_cast<int32>(JNum(GS, TEXT("npc_talk_reward_seed"), -1.0));
			NpcTalkSnowmanClass = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_snowman_class"), 467.0)), 0, 65535);
			NpcTalkSnowmanGate = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("npc_talk_snowman_gate"), 22.0)), 1, 100000);
			// UE-CP-114: Cash Shop (ServerInfo CashShopSwitch / versoes de script e banner)
			bCashShopEnabled = JBool(GS, TEXT("cash_shop_enabled"), true);
			CashShopScriptVersion[0] = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("cash_shop_script_version1"), 0.0)), 0, 65535);
			CashShopScriptVersion[1] = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("cash_shop_script_version2"), 0.0)), 0, 65535);
			CashShopScriptVersion[2] = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("cash_shop_script_version3"), 0.0)), 0, 65535);
			CashShopBannerVersion[0] = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("cash_shop_banner_version1"), 0.0)), 0, 65535);
			CashShopBannerVersion[1] = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("cash_shop_banner_version2"), 0.0)), 0, 65535);
			CashShopBannerVersion[2] = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("cash_shop_banner_version3"), 0.0)), 0, 65535);
			// UE-CP-115: loja de NPC (compra/venda 0x32/0x33 e taxa estilo Castle Siege)
			bShopEnabled = JBool(GS, TEXT("shop_enabled"), true);
			ShopTaxPercent = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("shop_tax_percent"), 0.0)), 0, 100);
			// UE-CP-101: PK / duelo / area segura (original ServerInfo NonPK/PKLimitFree/PKDownTime1/2, PkZone.txt, Duel)
			bPkEnabled = JBool(GS, TEXT("pk_enabled"), true);
			PkMinLevel = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("pk_min_level"), 5.0)), 0, 1000);
			bPkLimitFree = JBool(GS, TEXT("pk_limit_free"), false);
			PkDownTime1 = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("pk_down_time1"), 3600.0)), 1, 1000000);
			PkDownTime2 = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("pk_down_time2"), 3600.0)), 1, 1000000);
			PkTickSeconds = FMath::Clamp(static_cast<float>(JNum(GS, TEXT("pk_tick_seconds"), 1.0)), 0.1f, 3600.f);
			const TArray<TSharedPtr<FJsonValue>>* PkArr = nullptr;
			PkNonPkMaps.Reset();
			if (GS->TryGetArrayField(TEXT("pk_non_pk_maps"), PkArr) && PkArr)
			{
				for (const TSharedPtr<FJsonValue>& MV : *PkArr) { double D = 0.0; if (MV.IsValid() && MV->TryGetNumber(D)) { PkNonPkMaps.AddUnique(static_cast<int32>(D)); } }
			}
			PkNonOutlawMaps.Reset();
			if (GS->TryGetArrayField(TEXT("pk_non_outlaw_maps"), PkArr) && PkArr)
			{
				for (const TSharedPtr<FJsonValue>& MV : *PkArr) { double D = 0.0; if (MV.IsValid() && MV->TryGetNumber(D)) { PkNonOutlawMaps.AddUnique(static_cast<int32>(D)); } }
			}
			PkSafeZones.Reset();
			if (GS->TryGetArrayField(TEXT("pk_safe_zones"), PkArr) && PkArr)
			{
				for (const TSharedPtr<FJsonValue>& ZV : *PkArr)
				{
					const TSharedPtr<FJsonObject> ZO = (ZV.IsValid() && ZV->Type == EJson::Object) ? ZV->AsObject() : nullptr;
					if (!ZO.IsValid()) { continue; }
					FPkZone Z;
					Z.Map = static_cast<int32>(JNum(ZO, TEXT("map"), 0.0));
					Z.StartX = static_cast<int32>(JNum(ZO, TEXT("startX"), 0.0));
					Z.StartY = static_cast<int32>(JNum(ZO, TEXT("startY"), 0.0));
					Z.EndX = static_cast<int32>(JNum(ZO, TEXT("endX"), 0.0));
					Z.EndY = static_cast<int32>(JNum(ZO, TEXT("endY"), 0.0));
					Z.Type = static_cast<int32>(JNum(ZO, TEXT("type"), 1.0));
					PkSafeZones.Add(Z);
				}
			}
			bDuelEnabled = JBool(GS, TEXT("duel_enabled"), true);
			DuelFightCount = FMath::Clamp(static_cast<int32>(JNum(GS, TEXT("duel_fight_count"), 5.0)), 1, 100);
			DuelRequestTimeout = FMath::Clamp(static_cast<float>(JNum(GS, TEXT("duel_request_timeout_seconds"), 30.0)), 1.f, 3600.f);
			DuelTimeout = FMath::Clamp(static_cast<float>(JNum(GS, TEXT("duel_timeout_seconds"), 60.0)), 1.f, 3600.f);
			GensBattleMaps.Reset();
			const TArray<TSharedPtr<FJsonValue>>* MapArr = nullptr;
			if (GS->TryGetArrayField(TEXT("gens_battle_maps"), MapArr) && MapArr)
			{
				for (const TSharedPtr<FJsonValue>& MV : *MapArr)
				{
					double D = 0.0;
					if (MV.IsValid() && MV->TryGetNumber(D)) { GensBattleMaps.AddUnique(static_cast<int32>(D)); }
				}
			}
		}
		const TSharedPtr<FJsonValue> PV = Root->TryGetField(TEXT("protocol_c3c4"));
		if (PV.IsValid() && PV->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> PO = PV->AsObject();
			bC3C4ConfigEnabled = JBool(PO, TEXT("enabled"), true);
			bC3C4CheckSerial = JBool(PO, TEXT("check_serial"), true);
		}
		const TSharedPtr<FJsonValue> JV = Root->TryGetField(TEXT("join_server"));
		if (JV.IsValid() && JV->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> JS = JV->AsObject();
			const FString H = JStr(JS, TEXT("host"), FString());
			if (!H.IsEmpty()) { JoinHost = H; }
			const int32 P = JStr(JS, TEXT("port"), FString()).IsEmpty() ? 0 : FCString::Atoi(*JStr(JS, TEXT("port"), TEXT("0")));
			if (P > 0 && P <= 65535) { JoinPort = P; }
		}
		const TSharedPtr<FJsonValue> DV = Root->TryGetField(TEXT("data_server"));
		if (DV.IsValid() && DV->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> DS = DV->AsObject();
			const FString H = JStr(DS, TEXT("host"), FString());
			if (!H.IsEmpty()) { DataHost = H; }
			const int32 P = JStr(DS, TEXT("port"), FString()).IsEmpty() ? 0 : FCString::Atoi(*JStr(DS, TEXT("port"), TEXT("0")));
			if (P > 0 && P <= 65535) { DataPort = P; }
		}
	}
	// porta/codigo/max usuarios da configuracao original (server.json)
	Port = 55901;
	ServerCode = 0;
	MaxUsers = 100;
	ConnectTcpPort = 44405;
	if (const UWorld* W = GetWorld())
	{
		if (UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>())
		{
			if (!GD->IsLoaded()) { GD->ReloadAll(); }
			Port = FCString::Atoi(*GD->GetServerConfigValue(TEXT("game_server.common"), TEXT("GameServerInfo"), TEXT("ServerPort"), TEXT("55901")));
			ServerCode = FCString::Atoi(*GD->GetServerConfigValue(TEXT("game_server.common"), TEXT("GameServerInfo"), TEXT("ServerCode"), TEXT("0")));
			MaxUsers = FCString::Atoi(*GD->GetServerConfigValue(TEXT("game_server.common"), TEXT("GameServerInfo"), TEXT("ServerMaxUserNumber"), TEXT("100")));
			ServerName = GD->GetServerConfigValue(TEXT("game_server.common"), TEXT("GameServerInfo"), TEXT("ServerName"), TEXT("GameServer"));
			ConnectTcpPort = FCString::Atoi(*GD->GetServerConfigValue(TEXT("connect_server"), TEXT("ConnectServerInfo"), TEXT("ConnectServerPortTCP"), TEXT("44405")));
			const int32 CfgJoinPort = FCString::Atoi(*GD->GetServerConfigValue(TEXT("join_server"), TEXT("JoinServerInfo"), TEXT("JoinServerPort"), TEXT("55970")));
			if (JoinPort == 55970 && CfgJoinPort > 0 && CfgJoinPort <= 65535) { JoinPort = CfgJoinPort; }
			const int32 CfgDataPort = FCString::Atoi(*GD->GetServerConfigValue(TEXT("data_server"), TEXT("DataServerInfo"), TEXT("DataServerPort"), TEXT("55960")));
			if (DataPort == 55960 && CfgDataPort > 0 && CfgDataPort <= 65535) { DataPort = CfgDataPort; }
			if (Port <= 0 || Port > 65535) { Port = 55901; }
			if (ConnectTcpPort <= 0 || ConnectTcpPort > 65535) { ConnectTcpPort = 44405; }
			if (MaxUsers <= 0) { MaxUsers = 100; }
		}
	}
	const FString CryptoDir = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("crypto"));
	const bool bKeysOk = Crypt.LoadKeys(FPaths::Combine(CryptoDir, TEXT("enc2.dat")), FPaths::Combine(CryptoDir, TEXT("dec1.dat")));
	bC3C4ConfigEnabled = bC3C4ConfigEnabled && bKeysOk;
	if (!bKeysOk)
	{
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[GameServer]: chaves C3/C4 nao carregadas (%s/enc2.dat, dec1.dat) - C3/C4 desabilitado"), *CryptoDir);
	}
	LoadMasterTreeConfig();
	LoadShopNpcConfig();
	LoadCashCatalog();
	LoadItemValueConfig();
	LoadCastleSiegeConfig();
}

void UAoaGameServerSubsystem::SeedAccountsIfMissing()
{
	if (FPaths::FileExists(AccountsFile)) { return; }
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> AccArr;
	TSharedRef<FJsonObject> Acc = MakeShared<FJsonObject>();
	Acc->SetStringField(TEXT("account"), TEXT("teste"));
	Acc->SetStringField(TEXT("password"), TEXT("teste"));
	TArray<TSharedPtr<FJsonValue>> Chars;
	TSharedRef<FJsonObject> Ch = MakeShared<FJsonObject>();
	Ch->SetNumberField(TEXT("slot"), 0);
	Ch->SetStringField(TEXT("name"), TEXT("Aventureiro"));
	Ch->SetNumberField(TEXT("class"), 1);
	Ch->SetNumberField(TEXT("level"), 1);
	Ch->SetNumberField(TEXT("map"), 0);
	Ch->SetNumberField(TEXT("x"), 125);
	Ch->SetNumberField(TEXT("y"), 120);
	Ch->SetNumberField(TEXT("zen"), 1000);
	Chars.Add(MakeShared<FJsonValueObject>(Ch));
	Acc->SetArrayField(TEXT("characters"), Chars);
	AccArr.Add(MakeShared<FJsonValueObject>(Acc));
	Root->SetArrayField(TEXT("accounts"), AccArr);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (FJsonSerializer::Serialize(Root, Writer))
	{
		FFileHelper::SaveStringToFile(Out, *AccountsFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}
}

bool UAoaGameServerSubsystem::ReloadAccounts()
{
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(AccountsFile, Root))
	{
		SeedAccountsIfMissing();
		if (!ReadJsonFile(AccountsFile, Root)) { return false; }
	}
	Accounts.Reset();
	const TSharedPtr<FJsonValue> ArrV = Root->TryGetField(TEXT("accounts"));
	if (!ArrV.IsValid() || ArrV->Type != EJson::Array) { return false; }
	for (const TSharedPtr<FJsonValue>& AV : ArrV->AsArray())
	{
		const TSharedPtr<FJsonObject> AO = AV.IsValid() ? AV->AsObject() : nullptr;
		if (!AO.IsValid()) { continue; }
		FAccountRecord Acc;
		Acc.Account = JStr(AO, TEXT("account"));
		Acc.Password = JStr(AO, TEXT("password"));
		Acc.ExtWarehouse = JInt(AO, TEXT("ext_warehouse"), 0);
		const TSharedPtr<FJsonValue> CV = AO->TryGetField(TEXT("characters"));
		if (CV.IsValid() && CV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& ChV : CV->AsArray())
			{
				const TSharedPtr<FJsonObject> CO = ChV.IsValid() ? ChV->AsObject() : nullptr;
				if (!CO.IsValid()) { continue; }
				FCharRecord C;
				C.Slot = JInt(CO, TEXT("slot"));
				C.Name = JStr(CO, TEXT("name"));
				C.Class = JInt(CO, TEXT("class"), 1);
				C.Level = FMath::Max(1, JInt(CO, TEXT("level"), 1));
				C.Map = JInt(CO, TEXT("map"), 0);
				C.X = JInt(CO, TEXT("x"), 125);
				C.Y = JInt(CO, TEXT("y"), 120);
				C.Zen = static_cast<int64>(JNum(CO, TEXT("zen"), 0.0));
				C.PKCount = JInt(CO, TEXT("pk_count"), 0);
				C.PKLevel = FMath::Clamp(JInt(CO, TEXT("pk_level"), 0), 0, 255);
				C.PKTime = FMath::Max(0, JInt(CO, TEXT("pk_time"), 0));
				C.ExtInventory = JInt(CO, TEXT("ext_inventory"), 0);
				const FString InvHex = JStr(CO, TEXT("inventory_hex"));
				if (!InvHex.IsEmpty()) { GsFromHex(InvHex, C.Inventory, 249 * 16); }
				else { C.EnsureInventory(); }
				// SC-01G: server-confirmed evolution tier projection (never inferred from level/items).
				C.EnsureQuest();
				const FString QuestHex = JStr(CO, TEXT("quest_hex"));
				if (!QuestHex.IsEmpty()) { GsFromHex(QuestHex, C.Quest, 50); C.ClassTier = static_cast<int32>(C.Quest[7]); }
				else { C.ClassTier = FMath::Clamp(JInt(CO, TEXT("class_tier"), 0), 0, 255); C.Quest[7] = static_cast<uint8>(C.ClassTier); }
				Acc.Characters.Add(MoveTemp(C));
			}
		}
		Accounts.Add(MoveTemp(Acc));
	}
	return Accounts.Num() > 0;
}

bool UAoaGameServerSubsystem::SaveAccounts()
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> AccArr;
	for (const FAccountRecord& Acc : Accounts)
	{
		TSharedRef<FJsonObject> AO = MakeShared<FJsonObject>();
		AO->SetStringField(TEXT("account"), Acc.Account);
		AO->SetStringField(TEXT("password"), Acc.Password);
		AO->SetNumberField(TEXT("ext_warehouse"), Acc.ExtWarehouse);
		TArray<TSharedPtr<FJsonValue>> ChArr;
		for (const FCharRecord& C : Acc.Characters)
		{
			TSharedRef<FJsonObject> CO = MakeShared<FJsonObject>();
			CO->SetNumberField(TEXT("slot"), C.Slot);
			CO->SetStringField(TEXT("name"), C.Name);
			CO->SetNumberField(TEXT("class"), C.Class);
			CO->SetNumberField(TEXT("level"), C.Level);
			CO->SetNumberField(TEXT("map"), C.Map);
			CO->SetNumberField(TEXT("x"), C.X);
			CO->SetNumberField(TEXT("y"), C.Y);
			CO->SetNumberField(TEXT("zen"), static_cast<double>(C.Zen));
			CO->SetNumberField(TEXT("pk_count"), C.PKCount);
			CO->SetNumberField(TEXT("pk_level"), C.PKLevel);
			CO->SetNumberField(TEXT("pk_time"), C.PKTime);
			if (C.ExtInventory != 0) { CO->SetNumberField(TEXT("ext_inventory"), C.ExtInventory); }
			if (GsHasAnyItemRow(C.Inventory)) { FString Hex; GsToHex(C.Inventory, Hex); CO->SetStringField(TEXT("inventory_hex"), Hex); }
			// SC-01G: evolution tier projection (DataServer Quest[7] mirrored when present).
			CO->SetNumberField(TEXT("class_tier"), C.ClassTier);
			if (C.Quest.Num() == 50 && C.Quest.ContainsByPredicate([](uint8 B) { return B != 0; })) { FString QHex; GsToHex(C.Quest, QHex); CO->SetStringField(TEXT("quest_hex"), QHex); }
			ChArr.Add(MakeShared<FJsonValueObject>(CO));
		}
		AO->SetArrayField(TEXT("characters"), ChArr);
		AccArr.Add(MakeShared<FJsonValueObject>(AO));
	}
	Root->SetArrayField(TEXT("accounts"), AccArr);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(Root, Writer)) { return false; }
	const FString Dir = FPaths::GetPath(AccountsFile);
	IFileManager::Get().MakeDirectory(*Dir, true);
	if (!FFileHelper::SaveStringToFile(Out, *AccountsFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)) { return false; }
	PushCharactersToDataServer();
	return true;
}

bool UAoaGameServerSubsystem::StartServer()
{
	RemoveAllClients();
	CloseSockets();
	LoadRuntimeConfig();
	if (Accounts.Num() == 0) { ReloadAccounts(); }
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { Status = TEXT("sem socket subsystem"); bRunning = false; return false; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	Addr->SetAnyAddress();
	Addr->SetPort(Port);
	Listener = SockSub->CreateSocket(NAME_Stream, TEXT("AoaGameServerTcp"), false);
	if (!Listener || !Listener->Bind(*Addr) || !Listener->Listen(32))
	{
		Status = FString::Printf(TEXT("falha ao abrir TCP %d (porta em uso?)"), Port);
		CloseSockets();
		bRunning = false;
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[GameServer]: %s"), *Status);
		return false;
	}
	Listener->SetNonBlocking(true);
	bRunning = true;
	NextLiveTime = 0.0;
	NextConnectAttempt = 0.0;
	Status = FString::Printf(TEXT("online: TCP %d | server=%s code=%d maxUsers=%d accounts=%d | live->%s:%d cada %.1fs (joinSim=%d) | join=%s:%d (%d) data=%s:%d (%d)"),
		Port, *ServerName, ServerCode, MaxUsers, Accounts.Num(), *ConnectHost, ConnectTcpPort, LiveInterval, bSimulateJoinServer ? 1 : 0,
		*JoinHost, JoinPort, bUseJoinServer ? 1 : 0, *DataHost, DataPort, bUseDataServer ? 1 : 0);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameServer]: iniciado (%s)"), *Status);
	return true;
}

void UAoaGameServerSubsystem::StopServer()
{
	const bool bWasRunning = bRunning;
	RemoveAllClients();
	CloseSockets();
	bRunning = false;
	if (bWasRunning) { Status = TEXT("parado"); UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameServer]: parado")); }
}

bool UAoaGameServerSubsystem::RestartServer()
{
	StopServer();
	return StartServer();
}

void UAoaGameServerSubsystem::ReloadConfig()
{
	const int32 OldPort = Port;
	LoadRuntimeConfig();
	ReloadAccounts();
	if (bRunning && OldPort != Port)
	{
		RestartServer();
		return;
	}
	if (bRunning)
	{
		CloseJoinLink();
		CloseDataLink();
		NextJoinAttempt = 0.0;
		NextDataAttempt = 0.0;
		Status = FString::Printf(TEXT("online: TCP %d | server=%s code=%d maxUsers=%d accounts=%d | live->%s:%d cada %.1fs (joinSim=%d useJoin=%d useData=%d) (config recarregada)"),
			Port, *ServerName, ServerCode, MaxUsers, Accounts.Num(), *ConnectHost, ConnectTcpPort, LiveInterval, bSimulateJoinServer ? 1 : 0, bUseJoinServer ? 1 : 0, bUseDataServer ? 1 : 0);
		NextLiveTime = 0.0;
	}
	else if (bConfigEnabled)
	{
		StartServer();
	}
}

void UAoaGameServerSubsystem::CloseLiveSocket()
{
	if (LiveSocket)
	{
		LiveSocket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(LiveSocket);
		LiveSocket = nullptr;
	}
	bLiveConnectionTried = false;
}

void UAoaGameServerSubsystem::CloseSockets()
{
	CloseLiveSocket();
	CloseJoinLink();
	CloseDataLink();
	if (Listener)
	{
		Listener->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Listener);
		Listener = nullptr;
	}
}

void UAoaGameServerSubsystem::RemoveAllClients()
{
	for (FClientSession& S : Sessions)
	{
		if (S.Socket)
		{
			S.Socket->Close();
			ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(S.Socket);
			S.Socket = nullptr;
		}
	}
	Sessions.Reset();
}

void UAoaGameServerSubsystem::CloseSession(FClientSession& Session)
{
	if (Session.Socket)
	{
		Session.Socket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Session.Socket);
		Session.Socket = nullptr;
	}
}

int32 UAoaGameServerSubsystem::FindAccount(const FString& Account) const
{
	for (int32 i = 0; i < Accounts.Num(); ++i)
	{
		if (Accounts[i].Account.Equals(Account, ESearchCase::IgnoreCase)) { return i; }
	}
	return -1;
}

UAoaGameServerSubsystem::FAccountRecord* UAoaGameServerSubsystem::CurrentAccount(FClientSession& Session)
{
	if (Session.AccountIdx < 0 || Session.AccountIdx >= Accounts.Num()) { return nullptr; }
	return &Accounts[Session.AccountIdx];
}

int32 UAoaGameServerSubsystem::GetOnlineSessions() const
{
	int32 N = 0;
	for (const FClientSession& S : Sessions) { if (S.State == 2) { ++N; } }
	return N;
}

int32 UAoaGameServerSubsystem::GetAccountsInGame() const
{
	int32 N = 0;
	for (const FClientSession& S : Sessions) { if (S.State >= 1) { ++N; } }
	return N;
}

FString UAoaGameServerSubsystem::GetSessionSummary() const
{
	FString Out = FString::Printf(TEXT("running=%d port=%d sessions=%d inGame=%d | "), bRunning ? 1 : 0, Port, Sessions.Num(), GetOnlineSessions());
	for (const FClientSession& S : Sessions)
	{
		FString AccName = TEXT("-");
		if (S.AccountIdx >= 0 && S.AccountIdx < Accounts.Num()) { AccName = Accounts[S.AccountIdx].Account; }
		Out += FString::Printf(TEXT("[state=%d acc=%s slot=%d] "), S.State, *AccName, S.SelectedSlot);
	}
	return Out;
}

FString UAoaGameServerSubsystem::GetCounters() const
{
	return FString::Printf(TEXT("frames=%d logins=%d created=%d deleted=%d enters=%d chats=%d moves=%d liveSent=%d liveFailed=%d invalid=%d liveSocket=%d guildLists=%d guildCreates=%d guildDeletes=%d guildInvites=%d guildAccepts=%d guildRankOps=%d guildBroadcasts=%d guildWarOps=%d guildTypes=%d guildViewports=%d guildRelations=%d guildRelationAccepts=%d guildUnionLists=%d guildUnionKicks=%d guildWarKills=%d guildMarks=%d gensInserts=%d gensDeletes=%d gensMemberReqs=%d gensRewardReqs=%d gensRewardsGranted=%d gensRewardItems=%d gensRewardFull=%d gensUpdates=%d gensKills=%d gensDataGets=%d gensDataResponses=%d gensBroadcasts=%d gensViewports=%d gensDisableMove=%d gensPartyLocked=%d gensFloodBlocked=%d npcTalkTalks=%d npcTalkLeoGets=%d npcTalkSantaGets=%d npcTalkRewards=%d npcTalkRewardItems=%d npcTalkAlready=%d npcTalkFull=%d npcTalkDataGets=%d npcTalkDataResponses=%d npcTalkSaves=%d npcTalkStewards=%d npcTalkSnowman=%d npcTalkShops=%d masterGets=%d masterSaves=%d masterClientPushes=%d masterDataResponses=%d masterLearns=%d masterLearnFails=%d masterLevelUps=%d cashPointGets=%d cashPointResponses=%d cashSynces=%d cashAddSaves=%d cashSubSaves=%d cashItemInserts=%d cashItemDeletes=%d pvpKills=%d pvpExempt=%d pkLevelUps=%d pkTimeTicks=%d duelStarts=%d duelAccepts=%d duelRejects=%d duelEnds=%d duelWins=%d duelRankSaves=%d | joinLink=%d joinReg=%d joinAuthOk=%d joinAuthFail=%d joinDisc=%d joinLinkFails=%d | dataLink=%d dataReg=%d dataPush=%d dataPull=%d dataPullChars=%d dataCreates=%d dataCreateOk=%d dataDeletes=%d dataDeleteOk=%d dataGuildSaves=%d dataGuildGets=%d dataGuildResults=%d itemStreams=%d | c3=%d c4=%d cryptFail=%d encSent=%d crypt=%d"),
		CounterFrames, CounterLogins, CounterCharsCreated, CounterCharsDeleted, CounterEnters, CounterChats, CounterMoves, CounterLiveSent, CounterLiveFailed, CounterInvalid, LiveSocket ? 1 : 0,
		CounterGuildLists, CounterGuildCreates, CounterGuildDeletes, CounterGuildInvites, CounterGuildAccepts, CounterGuildRankOps, CounterGuildBroadcasts, CounterGuildWarOps, CounterGuildTypes, CounterGuildViewports,
		CounterGuildRelations, CounterGuildRelationAccepts, CounterGuildUnionLists, CounterGuildUnionKicks, CounterGuildWarKills, CounterGuildMarks,
		CounterGensInserts, CounterGensDeletes, CounterGensMemberRequests, CounterGensRewardRequests, CounterGensRewardsGranted, CounterGensRewardItems, CounterGensRewardFull, CounterGensUpdates, CounterGensKills, CounterGensDataGets, CounterGensDataResponses, CounterGensBroadcasts,
		CounterGensViewportSends, CounterGensDisableMove, CounterGensPartyLocked, CounterGensFloodBlocked,
		CounterNpcTalkTalks, CounterNpcTalkLeoGets, CounterNpcTalkSantaGets, CounterNpcTalkRewards, CounterNpcTalkRewardItems, CounterNpcTalkAlready, CounterNpcTalkFull, CounterNpcTalkDataGets, CounterNpcTalkDataResponses, CounterNpcTalkSaves, CounterNpcTalkStewards,
		CounterNpcTalkSnowman, CounterNpcTalkShops,
		CounterMasterGets, CounterMasterSaves, CounterMasterClientPushes, CounterMasterDataResponses, CounterMasterLearns, CounterMasterLearnFails, CounterMasterLevelUps, CounterCashPointGets, CounterCashPointResponses, CounterCashSynces, CounterCashAddSaves, CounterCashSubSaves, CounterCashItemInserts, CounterCashItemDeletes,
		CounterPvpKillsProcessed, CounterPvPExempt, CounterPkLevelUps, CounterPkTimeTicks, CounterDuelStarts, CounterDuelAccepts, CounterDuelRejects, CounterDuelEnds, CounterDuelWins, CounterDuelRankSaves,
		JoinLink ? 1 : 0, bJoinRegistered ? 1 : 0, CounterJoinAuthOk, CounterJoinAuthFail, CounterJoinDisconnects, CounterJoinLinkFails,
		DataLink ? 1 : 0, bDataRegistered ? 1 : 0, CounterDataPushes, CounterDataPulls, CounterDataPullChars,
		CounterDataCreates, CounterDataCreateOk, CounterDataDeletes, CounterDataDeleteOk,
		CounterDataGuildSaves, CounterDataGuildGets, CounterDataGuildResults, CounterItemStreams,
		CounterC3, CounterC4, CounterCryptFail, CounterEncryptedSent, bC3C4ConfigEnabled ? 1 : 0);
}

bool UAoaGameServerSubsystem::EnsureLiveSocket()
{
	if (LiveSocket)
	{
		if (LiveSocket->GetConnectionState() == SCS_Connected) { return true; }
		CloseLiveSocket();
	}
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { return false; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(*ConnectHost, bValid);
	if (!bValid) { Addr->SetIp(TEXT("127.0.0.1"), bValid); }
	Addr->SetPort(ConnectTcpPort);
	LiveSocket = SockSub->CreateSocket(NAME_Stream, TEXT("AoaGameServerLive"), false);
	if (!LiveSocket) { return false; }
	LiveSocket->SetNonBlocking(false);
	if (!LiveSocket->Connect(*Addr))
	{
		CloseLiveSocket();
		return false;
	}
	LiveSocket->SetNonBlocking(true);
	return true;
}

bool UAoaGameServerSubsystem::SendLivePackets()
{
	if (!EnsureLiveSocket())
	{
		++CounterLiveFailed;
		return false;
	}
	const uint8 Users = static_cast<uint8>(FMath::Clamp(GetOnlineSessions(), 0, 255));
	const uint16 UserCount = static_cast<uint16>(FMath::Clamp(GetOnlineSessions(), 0, 65535));
	const uint16 AccountCount = static_cast<uint16>(FMath::Clamp(GetAccountsInGame(), 0, 65535));
	bool bOk = true;
	const bool bDedicatedJoin = bUseJoinServer && JoinLink != nullptr && bJoinRegistered;
	if (bSimulateJoinServer && !bDedicatedJoin)
	{
		// JoinServer live simulado: C1 07 02 <QueueSize DWORD>
		TArray<uint8> P;
		P.SetNumZeroed(7);
		P[0] = 0xC1; P[1] = 0x07; P[2] = 0x02;
		PutLE32(P, 3, 0);
		int32 Sent = 0;
		LiveSocket->Send(P.GetData(), P.Num(), Sent);
		bOk = bOk && Sent == P.Num();
	}
	if (bDedicatedJoin)
	{
		SendJoinUserInfo(); // C1 20 ServerUserInfo para o JoinServer dedicado
	}
	// GameServer live: C1 0E 01 <code WORD><users B><userCount W><accountCount W><pcPoint W><maxUser W>
	TArray<uint8> P;
	P.SetNumZeroed(14);
	P[0] = 0xC1; P[1] = 0x0E; P[2] = 0x01;
	PutLE16(P, 3, static_cast<uint16>(ServerCode));
	P[5] = Users;
	PutLE16(P, 6, UserCount);
	PutLE16(P, 8, AccountCount);
	PutLE16(P, 10, 0);
	PutLE16(P, 12, static_cast<uint16>(FMath::Clamp(MaxUsers, 0, 65535)));
	int32 Sent = 0;
	LiveSocket->Send(P.GetData(), P.Num(), Sent);
	bOk = bOk && Sent == P.Num();
	if (bOk) { ++CounterLiveSent; }
	else { ++CounterLiveFailed; CloseLiveSocket(); }
	return bOk;
}

bool UAoaGameServerSubsystem::SendLiveNow()
{
	return SendLivePackets();
}

void UAoaGameServerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning) { return; }
	PollClients();
	const double Now = FPlatformTime::Seconds();
	// UE-CP-117: contagem regressiva do estado do Castle Siege (segundos restantes enviados em B2:00)
	if (Castle.bEnabled && Castle.State >= 0 && CastleLeftRemaining > 0.0)
	{
		CastleLeftRemaining = FMath::Max(0.0, CastleLeftRemaining - DeltaTime);
	}
	// links dedicados (JoinServer 55970 / DataServer 55960)
	if (bUseJoinServer)
	{
		PollJoinLink();
		if (!JoinLink && Now >= NextJoinAttempt)
		{
			NextJoinAttempt = Now + 2.0;
			EnsureJoinLink();
		}
	}
	if (bUseDataServer)
	{
		PollDataLink();
		if (!DataLink && Now >= NextDataAttempt)
		{
			NextDataAttempt = Now + 2.0;
			EnsureDataLink();
		}
	}
	// timeout de logins pendentes aguardando o JoinServer
	for (FClientSession& S : Sessions)
	{
		if (S.bPendingLogin && (Now - S.PendingSince) > 6.0)
		{
			CompleteJoinLogin(S, false, 2);
		}
	}
	if (Now >= NextLiveTime)
	{
		NextLiveTime = Now + LiveInterval;
		SendLivePackets();
	}
	PkTick(DeltaTime);
}

void UAoaGameServerSubsystem::PollClients()
{
	if (!Listener) { return; }
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	for (int32 i = 0; i < 8; ++i)
	{
		bool bHasPending = false;
		Listener->HasPendingConnection(bHasPending);
		if (!bHasPending) { break; }
		TSharedRef<FInternetAddr> Peer = SockSub->CreateInternetAddr();
		FSocket* Client = Listener->Accept(*Peer, TEXT("AoaGameClient"));
		if (!Client) { break; }
		Client->SetNonBlocking(true);
		if (Sessions.Num() >= MaxUsers)
		{
			Client->Close();
			SockSub->DestroySocket(Client);
			continue;
		}
		FClientSession S;
		S.Socket = Client;
		S.ConnectedAt = FPlatformTime::Seconds();
		Sessions.Add(MoveTemp(S));
	}
	const double Now = FPlatformTime::Seconds();
	for (int32 i = Sessions.Num() - 1; i >= 0; --i)
	{
		FClientSession& S = Sessions[i];
		if (!S.Socket) { Sessions.RemoveAt(i); continue; }
		uint8 Buf[2048];
		bool bClosed = false;
		for (int32 k = 0; k < 16; ++k)
		{
			int32 BytesRead = 0;
			if (!S.Socket->Recv(Buf, sizeof(Buf), BytesRead))
			{
				if (S.Socket->GetConnectionState() != SCS_Connected) { bClosed = true; }
				break;
			}
			if (BytesRead <= 0) { break; }
			S.Buffer.Append(Buf, BytesRead);
			ProcessBuffer(S.Buffer, S);
			if (!S.Socket) { bClosed = true; break; }
		}
		if (bClosed || (Now - S.ConnectedAt) > 3600.0)
		{
			if (S.Socket)
			{
				if (S.bJoinAuthenticated && JoinLink && bJoinRegistered) { SendJoinDisconnect(S); }
				SaveAccounts();
				CloseSession(S);
			}
			Sessions.RemoveAt(i);
		}
	}
}

void UAoaGameServerSubsystem::ProcessBuffer(TArray<uint8>& Buffer, FClientSession& Session)
{
	int32 Offset = 0;
	while (true)
	{
		const int32 Remaining = Buffer.Num() - Offset;
		if (Remaining < 3) { break; }
		const uint8* P = Buffer.GetData() + Offset;
		const uint8 Type = P[0];
		int32 Size = 0;
		if (Type == 0xC1 || Type == 0xC3)
		{
			Size = P[1];
		}
		else if (Type == 0xC2 || Type == 0xC4)
		{
			if (Remaining < 4) { break; }
			Size = (static_cast<int32>(P[1]) << 8) | P[2];
		}
		else
		{
			++CounterInvalid;
			Buffer.RemoveAt(0, Buffer.Num());
			return;
		}
		if (Size < 3 || Size > 4096)
		{
			++CounterInvalid;
			Buffer.RemoveAt(0, Buffer.Num());
			return;
		}
		if (Remaining < Size) { break; }
		if (Type == 0xC3 || Type == 0xC4)
		{
			// pacotes C3/C4 do cliente original: SimpleModulus + Xor32 (CPacketManager do GameServer)
			if (!bC3C4ConfigEnabled)
			{
				++CounterCryptFail;
				++CounterInvalid;
				Buffer.RemoveAt(0, Buffer.Num());
				return;
			}
			TArray<uint8> Plain;
			uint8 Serial = 0;
			if (!Crypt.DecodePacket(P, Size, Plain, Serial))
			{
				++CounterCryptFail;
				++CounterInvalid;
				Buffer.RemoveAt(0, Buffer.Num());
				return;
			}
			if (bC3C4CheckSerial && static_cast<uint8>(Session.RecvSerial + 1) != Serial)
			{
				++CounterCryptFail;
				++CounterInvalid;
				Buffer.RemoveAt(0, Buffer.Num());
				return;
			}
			Session.RecvSerial = Serial;
			Session.bLastEncrypted = true;
			Session.bUseC4 = true;
			if (Type == 0xC3) { ++CounterC3; } else { ++CounterC4; }
			HandlePacket(Plain.GetData(), Plain.Num(), Session);
			Offset += Size;
			continue;
		}
		Session.bLastEncrypted = false;
		HandlePacket(P, Size, Session);
		Offset += Size;
	}
	if (Offset > 0) { Buffer.RemoveAt(0, Offset); }
}

void UAoaGameServerSubsystem::SendToSession(FClientSession& Session, const TArray<uint8>& Data)
{
	if (!Session.Socket) { return; }
	int32 Total = 0;
	int32 IdleTries = 0;
	while (Total < Data.Num())
	{
		int32 Sent = 0;
		const bool bOk = Session.Socket->Send(Data.GetData() + Total, Data.Num() - Total, Sent);
		if (Sent > 0) { Total += Sent; IdleTries = 0; continue; }
		if (!bOk || ++IdleTries > 200) { break; }
		FPlatformProcess::Sleep(0.001f);
	}
	if (Total < Data.Num())
	{
		++CounterInvalid;
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[GameServer]: envio parcial ao cliente (%d/%d bytes)"), Total, Data.Num());
	}
}

void UAoaGameServerSubsystem::SendReply(FClientSession& Session, uint8 Head, uint8 Sub, uint8 Result)
{
	TArray<uint8> R;
	R.SetNumZeroed(5);
	R[0] = 0xC1; R[1] = 0x05; R[2] = Head; R[3] = Sub; R[4] = Result;
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::HandlePacket(const uint8* P, int32 Size, FClientSession& Session)
{
	++CounterFrames;
	if (Size < 3) { return; }
	const bool bWide = (P[0] == 0xC2 || P[0] == 0xC4);
	const uint8 Head = bWide ? (Size > 3 ? P[3] : 0) : P[2];
	const uint8 Sub = bWide ? (Size > 4 ? P[4] : 0) : (Size > 3 ? P[3] : 0);
	if (Head == 0xF1)
	{
		if (Sub == 0x01) { HandleLogin(Session, P, Size); }
		return;
	}
	// UE-CP-099: NpcTalk (C1 30 talk, C1 31 close, C1 D0 09/10 Leo/Santa)
	if (Head == 0x30) { HandleNpcTalkClient(Session, P, Size); return; }
	if (Head == 0x31) { HandleNpcTalkClose(Session); return; }
	// UE-CP-115: loja de NPC original (C1 04 32 slot compra / C1 04 33 slot venda)
	if (Head == 0x32) { HandleShopBuy(Session, P, Size); return; }
	if (Head == 0x33) { HandleShopSell(Session, P, Size); return; }
	// UE-CP-117: Castle Siege (B2:00..04/08/09/10 e B9:02)
	if (Head == 0xB2) { HandleCastleSiegeClient(Session, P, Size); return; }
	if (Head == 0xB9) { HandleCastleSiegeMark(Session, P, Size); return; }
	// UE-CP-118: Castle Siege listas (B3 NPC DB list / B4 guildas registradas / B5 guildas atacantes)
	if (Head == 0xB3 || Head == 0xB4 || Head == 0xB5) { HandleCastleSiegeList(Session, P, Size); return; }
	if (Head == 0xD0) { HandleNpcTalkExtra(Session, P, Size); return; }
	// UE-CP-101: Duel (C1 AA 01 start / 02 ok / 03 end / 07 watch / 09 button)
	if (Head == 0xAA) { HandleDuel(Session, P, Size, Sub); return; }
	// protocolo de guilda original do MU S6 (PBMSG C1 0x50..0x56, 0x61/0x66, 0xE1/0xE2)
	if (Head == 0x50) { HandleGuildRequest(Session, P, Size); return; }
	if (Head == 0x51) { HandleGuildResult(Session, P, Size); return; }
	if (Head == 0x52) { HandleGuildList(Session); return; }
	if (Head == 0x53) { HandleGuildDelete(Session, P, Size); return; }
	if (Head == 0x54) { HandleGuildMasterAnswer(Session, P, Size); return; }
	if (Head == 0x55) { HandleGuildCreate(Session, P, Size); return; }
	if (Head == 0x61) { HandleGuildWar(Session, P, Size); return; }
	if (Head == 0x66) { HandleGuildViewport(Session, P, Size); return; }
	if (Head == 0xE1) { HandleGuildAssignStatus(Session, P, Size); return; }
	if (Head == 0xE2) { HandleGuildAssignType(Session, P, Size); return; }
	if (Head == 0xE5) { HandleGuildRelationRequest(Session, P, Size); return; }
	if (Head == 0xE6) { HandleGuildRelationAnswer(Session, P, Size); return; }
	if (Head == 0xE9) { HandleGuildUnionList(Session, P, Size); return; }
	if (Head == 0xEB) { HandleGuildKickUnion(Session, P, Size); return; }
	// UE-CP-097: Gens (C1 PSBMSG 0xF8: 01 insert / 03 delete / 09 reward / 0B member)
	if (Head == 0xF8) { HandleGensClient(Session, P, Size); return; }
	// UE-CP-114: Cash Shop original (C1 PSBMSG 0xD2: 00 pontos / 02 open / 03 buy / 04 gift / 05 item num / 0B item use)
	if (Head == 0xD2) { HandleCashShopClient(Session, P, Size); return; }
	if (Head == 0xF3)
	{
		switch (Sub)
		{
		case 0x00: HandleCharList(Session); break;
		case 0x01: HandleCreateChar(Session, P, Size); break;
		case 0x02: HandleDeleteChar(Session, P, Size); break;
		case 0x03: HandleSelectChar(Session, P, Size); break;
		case 0x10: // ping
		{
			TArray<uint8> R;
			R.SetNumZeroed(4);
			R[0] = 0xC1; R[1] = 0x04; R[2] = 0xF3; R[3] = 0x10;
			SendPlainOrC4(Session, R);
			break;
		}
		case 0x11: HandleChat(Session, P, Size); break;
		case 0x13: HandleMove(Session, P, Size); break;
		case 0x20: HandleLogout(Session); break;
		case 0x30: HandleCharacterSheet(Session); break;
		case 0x31: HandleCharacterItems(Session); break;
		case 0x32: HandleCharacterPreviews(Session); break; // Astrario CP-122: projecao visual dos personagens da conta
		case 0x33: HandleSyncEquipment(Session, P, Size); break; // Astrario CP-122: sync do loadout local (12 linhas)
		case 0x52: HandleMasterSkillLearn(Session, P, Size); break;  // UE-CP-112: C1 08 F3 52 MasterSkill LE16 + MasterEmpty LE16
		case 0x54: HandleMasterClient(Session, P, Size); break;     // UE-CP-100: push do estado Master Skill Tree (extensao UE, C2 F3 54)
		case 0x55: HandleCashSyncClient(Session, P, Size); break;   // UE-CP-100: sync Cash Shop (extensao UE, C2 F3 55)
		default: break;
		}
		return;
	}
}

void UAoaGameServerSubsystem::HandleLogin(FClientSession& Session, const uint8* P, int32 Size)
{
	if (Size < 44) { SendReply(Session, 0xF1, 0x01, 1); return; }
	const FString Account = ReadFixedString(P + 4, 20);
	const FString Password = ReadFixedString(P + 24, 20);
	if (Account.IsEmpty() || Password.IsEmpty()) { SendReply(Session, 0xF1, 0x01, 2); return; }
	// autenticacao delegada ao JoinServer dedicado (C1 01 ConnectAccount, resposta assincrona C1 01)
	if (bUseJoinServer && JoinLink && bJoinRegistered)
	{
		if (Session.bPendingLogin || Session.State >= 1) { return; }
		Session.bPendingLogin = true;
		Session.PendingIndex = JoinPendingCounter++;
		if (JoinPendingCounter > 60000) { JoinPendingCounter = 1; }
		Session.PendingAccount = Account;
		Session.PendingSince = FPlatformTime::Seconds();
		TArray<uint8> Req;
		Req.SetNumZeroed(44);
		Req[0] = 0xC1; Req[1] = 44; Req[2] = 0x01;
		PutLE16(Req, 4, static_cast<uint16>(Session.PendingIndex));
		PutFixedString(Req, 6, 11, Account);
		PutFixedString(Req, 17, 11, Password);
		PutFixedString(Req, 28, 16, TEXT("127.0.0.1"));
		SendToJoinServer(Req);
		return;
	}
	const int32 Idx = FindAccount(Account);
	if (Idx < 0 || !Accounts[Idx].Password.Equals(Password, ESearchCase::CaseSensitive))
	{
		SendReply(Session, 0xF1, 0x01, 1);
		return;
	}
	// expulsa sessao anterior da mesma conta (login duplicado)
	for (FClientSession& Other : Sessions)
	{
		if (&Other != &Session && Other.AccountIdx == Idx && Other.State >= 1)
		{
			Other.State = 0; Other.AccountIdx = -1; Other.SelectedSlot = -1;
		}
	}
	Session.AccountIdx = Idx;
	Session.State = 1;
	Session.SelectedSlot = -1;
	++CounterLogins;
	SendReply(Session, 0xF1, 0x01, 0);
	NextLiveTime = 0.0; // atualiza usuarios no ConnectServer
}

void UAoaGameServerSubsystem::HandleCharList(FClientSession& Session)
{
	if (Session.State < 1 || Session.AccountIdx < 0) { SendReply(Session, 0xF3, 0x00, 4); return; }
	const FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { SendReply(Session, 0xF3, 0x00, 4); return; }
	const TArray<FCharRecord>& Chars = Acc->Characters;
	const int32 EntrySize = 29;
	// SC-01G: fixed entries keep offsets 0..; optional tail extension carries confirmed class tier:
	// [0x54 'T'][version=1][count] + count * [slot(1) classTier(1)]. Old readers stop after the entries.
	const int32 TailSize = 3 + Chars.Num() * 2;
	const int32 TotalSize = 6 + EntrySize * Chars.Num() + TailSize;
	TArray<uint8> R;
	R.SetNumZeroed(TotalSize);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((TotalSize >> 8) & 0xFF);
	R[2] = static_cast<uint8>(TotalSize & 0xFF);
	R[3] = 0xF3;
	R[4] = 0x00;
	R[5] = static_cast<uint8>(FMath::Clamp(Chars.Num(), 0, 255));
	for (int32 i = 0; i < Chars.Num(); ++i)
	{
		const FCharRecord& C = Chars[i];
		const int32 O = 6 + i * EntrySize;
		R[O + 0] = static_cast<uint8>(C.Slot & 0xFF);
		R[O + 1] = static_cast<uint8>(C.Class & 0xFF);
		PutLE16(R, O + 2, static_cast<uint16>(C.Level));
		R[O + 4] = static_cast<uint8>(C.Map & 0xFF);
		PutLE16(R, O + 5, static_cast<uint16>(FMath::Clamp(C.X, 0, 255)));
		PutLE16(R, O + 7, static_cast<uint16>(FMath::Clamp(C.Y, 0, 255)));
		PutLE32(R, O + 9, static_cast<uint32>(C.Zen));
		PutFixedString(R, O + 13, 16, C.Name);
	}
	{
		const int32 T = 6 + EntrySize * Chars.Num();
		R[T] = 0x54; R[T + 1] = 1; R[T + 2] = static_cast<uint8>(FMath::Clamp(Chars.Num(), 0, 255));
		for (int32 i = 0; i < Chars.Num(); ++i)
		{
			const int32 O = T + 3 + i * 2;
			R[O] = static_cast<uint8>(Chars[i].Slot & 0xFF);
			R[O + 1] = static_cast<uint8>(FMath::Clamp(GetProjectedClassTier(*Acc, Chars[i]), 0, 255));
		}
	}
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::HandleCreateChar(FClientSession& Session, const uint8* P, int32 Size)
{
	if (Session.State < 1) { SendReply(Session, 0xF3, 0x01, 4); return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { SendReply(Session, 0xF3, 0x01, 4); return; }
	if (Size < 22) { SendReply(Session, 0xF3, 0x01, 1); return; }
	const int32 Slot = P[4];
	const int32 Class = P[5];
	const FString Name = ReadFixedString(P + 6, 16);
	if (Slot < 0 || Slot > 7) { SendReply(Session, 0xF3, 0x01, 5); return; }
	if (Class < 0 || Class > 6) { SendReply(Session, 0xF3, 0x01, 3); return; }
	if (!IsValidCharName(Name)) { SendReply(Session, 0xF3, 0x01, 1); return; }
	for (const FCharRecord& C : Acc->Characters)
	{
		if (C.Slot == Slot) { SendReply(Session, 0xF3, 0x01, 2); return; }
		if (C.Name.Equals(Name, ESearchCase::IgnoreCase)) { SendReply(Session, 0xF3, 0x01, 6); return; }
	}
	FCharRecord NewC;
	NewC.Slot = Slot; NewC.Name = Name; NewC.Class = Class; NewC.Level = 1; NewC.Map = 0; NewC.X = 125; NewC.Y = 120; NewC.Zen = 1000;
	Acc->Characters.Add(NewC);
	Acc->Characters.Sort([](const FCharRecord& A, const FCharRecord& B) { return A.Slot < B.Slot; });
	// propaga a criacao ao DataServer (C1 02 CharacterCreate) antes do espelho C2 30 (slot preservado na extensao)
	SendDataCharCreate(Acc->Account, NewC.Name, NewC.Class, NewC.Slot);
	SaveAccounts();
	++CounterCharsCreated;
	SendReply(Session, 0xF3, 0x01, 0);
}

void UAoaGameServerSubsystem::HandleDeleteChar(FClientSession& Session, const uint8* P, int32 Size)
{
	if (Session.State < 1) { SendReply(Session, 0xF3, 0x02, 4); return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { SendReply(Session, 0xF3, 0x02, 4); return; }
	if (Size < 21) { SendReply(Session, 0xF3, 0x02, 1); return; }
	const int32 Slot = P[4];
	const FString Name = ReadFixedString(P + 5, 16);
	for (int32 i = 0; i < Acc->Characters.Num(); ++i)
	{
		if (Acc->Characters[i].Slot == Slot && Acc->Characters[i].Name.Equals(Name, ESearchCase::IgnoreCase))
		{
			// propaga a exclusao ao DataServer (C1 03 CharacterDelete) antes do espelho C2 30
			SendDataCharDelete(Acc->Account, Acc->Characters[i].Name);
			Acc->Characters.RemoveAt(i);
			SaveAccounts();
			++CounterCharsDeleted;
			SendReply(Session, 0xF3, 0x02, 0);
			return;
		}
	}
	SendReply(Session, 0xF3, 0x02, 1);
}

void UAoaGameServerSubsystem::HandleSelectChar(FClientSession& Session, const uint8* P, int32 Size)
{
	if (Session.State < 1) { SendReply(Session, 0xF3, 0x03, 4); return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { SendReply(Session, 0xF3, 0x03, 4); return; }
	if (Size < 5) { SendReply(Session, 0xF3, 0x03, 1); return; }
	const int32 Slot = P[4];
	const FCharRecord* Found = nullptr;
	for (const FCharRecord& C : Acc->Characters)
	{
		if (C.Slot == Slot) { Found = &C; break; }
	}
	if (!Found) { SendReply(Session, 0xF3, 0x03, 1); return; }
	// resposta de entrada no mundo: C1 22 F3 03 result slot map x y level zen class name[16]
	// SC-01G: byte 34 (after the 16-byte name) carries the confirmed evolution tier; offsets 0..33 unchanged.
	TArray<uint8> R;
	R.SetNumZeroed(35);
	R[0] = 0xC1; R[1] = 0x23; R[2] = 0xF3; R[3] = 0x03;
	R[4] = 0; // result ok
	R[5] = static_cast<uint8>(Found->Slot & 0xFF);
	R[6] = static_cast<uint8>(Found->Map & 0xFF);
	PutLE16(R, 7, static_cast<uint16>(FMath::Clamp(Found->X, 0, 255)));
	PutLE16(R, 9, static_cast<uint16>(FMath::Clamp(Found->Y, 0, 255)));
	PutLE16(R, 11, static_cast<uint16>(Found->Level));
	PutLE32(R, 13, static_cast<uint32>(Found->Zen));
	R[17] = static_cast<uint8>(Found->Class & 0xFF);
	PutFixedString(R, 18, 16, Found->Name);
	R[34] = static_cast<uint8>(FMath::Clamp(GetProjectedClassTier(*Acc, *Found), 0, 255));
	SendPlainOrC4(Session, R);
	Session.SelectedSlot = Slot;
	Session.State = 2;
	Session.InterfaceType = 0;
	Session.TargetShopId = -1;
	Session.bCashShopOpen = false;
	++CounterEnters;
	NextLiveTime = 0.0;
	// stream de inventario/equipamento do personagem (F3 0x31) logo apos a resposta de entrada
	HandleCharacterItems(Session);
	// indice do jogador no mundo para o protocolo de guilda (0x50/0x51/0x54): AccountIdx*8 + slot + 1
	Session.GuildIndex = (FMath::Max(0, Session.AccountIdx) * 8) + (Slot & 7) + 1;
	// carrega a guilda do personagem do DataServer (C1 0x36) para o cache do protocolo 0x52
	SendDataGuildGet(Acc->Account, Found->Name);
	// UE-CP-097: carrega o estado Gens do personagem do DataServer (0x11:02)
	Session.bGensMemberPending = false;
	SendDataGensPacket(0x02, Acc->Account, Found->Name);
	++CounterGensDataGets;
	// UE-CP-100: carrega Master Skill Tree (0x0D:00) e Cash Shop (0x18:00) do DataServer
	SendDataMasterGet(Session.GuildIndex, Acc->Account, Found->Name);
	++CounterMasterGets;
	SendCashInit(Session);
	SendDataCashPoint(Session.GuildIndex, Acc->Account);
	++CounterCashPointGets;
	// UE-CP-117: carrega dados do Castle Siege (0x80:00 CASTLEDATA e 0x80:01 OwnerGuildMaster) do DataServer
	SendDataCastleGet(Session.GuildIndex);
	++CounterCastleDataGets;
	// UE-CP-101: informa o PKLevel atual ao cliente (GCPKLevelSend original: C1 07 F3 08 index[2] PKLevel)
	SendPkLevel(Session, Found->PKLevel);
}

FString UAoaGameServerSubsystem::SessionCharName(const FClientSession& Session) const
{
	if (Session.AccountIdx < 0 || !Accounts.IsValidIndex(Session.AccountIdx)) { return FString(); }
	const FAccountRecord& Acc = Accounts[Session.AccountIdx];
	for (const FCharRecord& C : Acc.Characters) { if (C.Slot == Session.SelectedSlot) { return C.Name; } }
	return FString();
}

UAoaGameServerSubsystem::FClientSession* UAoaGameServerSubsystem::FindSessionByGuildIndex(int32 Index)
{
	if (Index <= 0) { return nullptr; }
	for (FClientSession& S : Sessions)
	{
		if (S.State == 2 && S.GuildIndex == Index && S.Socket) { return &S; }
	}
	return nullptr;
}

static uint8 AoaGuildStatusWireFromRank(int32 Rank)
{
	// status original do MU: 0 membro, 32 battle master, 64 office master, 128 master
	if (Rank >= 2) { return 128; }
	if (Rank == 1) { return 64; }
	return 0;
}

TArray<uint8> UAoaGameServerSubsystem::BuildGuildListPacket(const FAoaGuildRecordWire* Rec)
{
	// C2 0x52: header 56 B (PMSG_GUILD_LIST_SEND) + N x 24 B (name[16], number@16, connected@17, status@18, pad@19, level@20)
	// + extensao guildName[9] + 78 B (guildType, guildNumber, unionId, rivalId, warState, warType, unionGuild[9], rivalGuild[9],
	//   warScore LE32, Mark[32]) -- UE-CP-090
	// header original: result@4, count@5, TotalScore@8, score@12, RivalGuild[9]@13, RivalCount@22, RivalMark[32]@23..54
	const int32 N = Rec ? FMath::Min(Rec->Members.Num(), AoaGuildWire::MaxMembers) : 0;
	const int32 MemberSize = 24;
	const int32 ExtOff = 56 + N * MemberSize;
	const int32 Total = ExtOff + 9 + 78;
	TArray<uint8> R; R.SetNumZeroed(Total);
	R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0x52;
	R[4] = (Rec && N > 0 && !Rec->GuildName.IsEmpty()) ? 1 : 0;
	R[5] = static_cast<uint8>(N & 0xFF);
	if (Rec)
	{
		PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Rec->Score)));
		R[12] = static_cast<uint8>(FMath::Clamp(Rec->WarScore, 0, 255));
		AoaGuildWire::WriteFixed(R, 13, 9, Rec->RivalGuild);
		if (const FAoaGuildRecordWire* Rival = FindGuildByNameConst(Rec->RivalGuild))
		{
			R[22] = static_cast<uint8>(FMath::Min(Rival->Members.Num(), 255));
			for (int32 i = 0; i < 32; ++i) { R[23 + i] = (i < Rival->Mark.Num()) ? Rival->Mark[i] : 0; }
		}
		AoaGuildWire::WriteFixed(R, ExtOff, 9, Rec->GuildName);
		const int32 E = ExtOff + 9;
		PutLE32(R, E + 0, static_cast<uint32>(Rec->GuildType));
		PutLE32(R, E + 4, static_cast<uint32>(Rec->GuildNumber));
		PutLE32(R, E + 8, static_cast<uint32>(Rec->UnionId));
		PutLE32(R, E + 12, static_cast<uint32>(Rec->RivalId));
		PutLE32(R, E + 16, static_cast<uint32>(Rec->WarState));
		PutLE32(R, E + 20, static_cast<uint32>(Rec->WarType));
		AoaGuildWire::WriteFixed(R, E + 24, 9, Rec->UnionGuild);
		AoaGuildWire::WriteFixed(R, E + 33, 9, Rec->RivalGuild);
		PutLE32(R, E + 42, static_cast<uint32>(FMath::Max(0, Rec->WarScore)));
		for (int32 i = 0; i < 32; ++i) { R[E + 46 + i] = (i < Rec->Mark.Num()) ? Rec->Mark[i] : 0; }
		for (int32 i = 0; i < N; ++i)
		{
			const FAoaGuildMemberWire& M = Rec->Members[i];
			const int32 O = 56 + i * MemberSize;
			AoaGuildWire::WriteFixed(R, O, 16, M.Name);
			R[O + 16] = static_cast<uint8>(i & 0xFF);
			R[O + 17] = M.bOnline ? 1 : 0;
			R[O + 18] = AoaGuildStatusWireFromRank(M.Rank);
			R[O + 19] = 0;
			PutLE32(R, O + 20, static_cast<uint32>(FMath::Max(1, M.Level)));
		}
	}
	return R;
}

FAoaGuildRecordWire* UAoaGameServerSubsystem::FindGuildByName(const FString& GuildName)
{
	if (GuildName.IsEmpty()) { return nullptr; }
	// GuildByChar guarda copias por membro; retorna a primeira chave que casa e mantemos o cache sincronizado via StoreGuildInCache
	for (TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
	{
		if (Pair.Value.GuildName.Equals(GuildName, ESearchCase::IgnoreCase)) { return &Pair.Value; }
	}
	return nullptr;
}

const FAoaGuildRecordWire* UAoaGameServerSubsystem::FindGuildByNameConst(const FString& GuildName) const
{
	if (GuildName.IsEmpty()) { return nullptr; }
	for (const TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
	{
		if (Pair.Value.GuildName.Equals(GuildName, ESearchCase::IgnoreCase)) { return &Pair.Value; }
	}
	return nullptr;
}

void UAoaGameServerSubsystem::SendWarScoreToGuild(const FAoaGuildRecordWire& Guild, int32 SelfScore, int32 OppScore)
{
	const uint8 S = static_cast<uint8>(FMath::Clamp(SelfScore, 0, 255));
	const uint8 O = static_cast<uint8>(FMath::Clamp(OppScore, 0, 255));
	for (FClientSession& Sess : Sessions)
	{
		if (Sess.State != 2 || !Sess.Socket) { continue; }
		const FString CharName = SessionCharName(Sess);
		if (CharName.IsEmpty()) { continue; }
		for (const FAoaGuildMemberWire& M : Guild.Members)
		{
			if (M.Name.Equals(CharName, ESearchCase::IgnoreCase))
			{
				TArray<uint8> R; R.SetNumZeroed(6);
				R[0] = 0xC1; R[1] = 6; R[2] = 0x64; R[3] = S; R[4] = O; R[5] = 0;
				SendPlainOrC4(Sess, R);
				break;
			}
		}
	}
}

void UAoaGameServerSubsystem::StoreGuildInCache(const FAoaGuildRecordWire& Guild)
{
	if (Guild.GuildName.IsEmpty() || Guild.Members.Num() == 0) { return; }
	for (const FAoaGuildMemberWire& M : Guild.Members) { GuildByChar.Add(M.Name.ToLower(), Guild); }
}

int32 UAoaGameServerSubsystem::AllocGuildNumber()
{
	int32 MaxN = 0;
	for (const TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
	{
		if (Pair.Value.GuildNumber > MaxN) { MaxN = Pair.Value.GuildNumber; }
	}
	NextGuildNumber = FMath::Max(NextGuildNumber, MaxN + 1);
	return NextGuildNumber++;
}

void UAoaGameServerSubsystem::SendGuildListToSession(FClientSession& Session, const FAoaGuildRecordWire* Rec)
{
	const TArray<uint8> R = BuildGuildListPacket(Rec);
	SendPlainOrC4(Session, R);
	++CounterGuildLists;
}

void UAoaGameServerSubsystem::BroadcastGuildList(const FAoaGuildRecordWire& Rec)
{
	if (Rec.GuildName.IsEmpty() || Rec.Members.Num() == 0) { return; }
	for (FClientSession& S : Sessions)
	{
		if (S.State != 2 || !S.Socket) { continue; }
		const FString CharName = SessionCharName(S);
		if (CharName.IsEmpty()) { continue; }
		for (const FAoaGuildMemberWire& M : Rec.Members)
		{
			if (M.Name.Equals(CharName, ESearchCase::IgnoreCase))
			{
				SendGuildListToSession(S, &Rec);
				++CounterGuildBroadcasts;
				break;
			}
		}
	}
}

void UAoaGameServerSubsystem::HandleGuildList(FClientSession& Session)
{
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc)
	{
		for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } }
	}
	if (Session.State < 2 || !Acc || !Char)
	{
		SendGuildListToSession(Session, nullptr);
		return;
	}
	const FAoaGuildRecordWire* Guild = GuildByChar.Find(Char->Name.ToLower());
	if (!Guild)
	{
		// cache vazio: dispara refresh assincrono no DataServer e responde "sem guilda"
		SendDataGuildGet(Acc->Account, Char->Name);
	}
	SendGuildListToSession(Session, Guild);
}

void UAoaGameServerSubsystem::HandleGuildCreate(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 44 55: btGuildType@3 | GuildName[8]@4 (aceita ate 8 chars) | Mark[32]@12 -> resposta C1 05 56: result@3 | guildType@4
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc)
	{
		for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } }
	}
	auto SendCreateResult = [this, &Session](uint8 Result, uint8 GuildType)
	{
		TArray<uint8> R; R.SetNumZeroed(5);
		R[0] = 0xC1; R[1] = 5; R[2] = 0x56; R[3] = Result; R[4] = GuildType;
		SendPlainOrC4(Session, R);
	};
	if (Session.State < 2 || !Acc || !Char) { SendCreateResult(4, 0); return; }
	if (Size < 12) { SendCreateResult(1, 0); return; }
	const uint8 GuildType = P[3];
	const FString GuildName = AoaGuildWire::ReadFixed(P + 4, 8).TrimStartAndEnd();
	if (GuildName.Len() < 3 || GuildName.Len() > 8) { SendCreateResult(2, GuildType); return; }
	const FString Key = Char->Name.ToLower();
	FAoaGuildRecordWire Rec;
	if (const FAoaGuildRecordWire* Existing = GuildByChar.Find(Key)) { Rec = *Existing; }
	Rec.GuildName = GuildName.Left(8);
	if (Rec.GuildNumber <= 0) { Rec.GuildNumber = AllocGuildNumber(); }
	if (Rec.Master.IsEmpty()) { Rec.Master = Char->Name.Left(16); }
	// UE-CP-090: marca da guilda (Mark[32] em P+12..43 do 0x55)
	Rec.EnsureMark();
	if (Size >= 44)
	{
		FMemory::Memcpy(Rec.Mark.GetData(), P + 12, 32);
		++CounterGuildMarks;
	}
	// garante o personagem atual como Leader na lista de membros
	bool bFoundSelf = false;
	for (FAoaGuildMemberWire& M : Rec.Members)
	{
		if (M.Name.Equals(Char->Name, ESearchCase::IgnoreCase)) { M.Name = Char->Name.Left(16); M.Level = FMath::Max(1, Char->Level); M.Rank = 2; M.bOnline = true; bFoundSelf = true; break; }
	}
	if (!bFoundSelf)
	{
		FAoaGuildMemberWire Self; Self.Name = Char->Name.Left(16); Self.Level = FMath::Max(1, Char->Level); Self.Rank = 2; Self.bOnline = true;
		Rec.Members.Add(Self);
	}
	if (Rec.Members.Num() > AoaGuildWire::MaxMembers) { Rec.Members.SetNum(AoaGuildWire::MaxMembers); }
	GuildByChar.Add(Key, Rec);
	for (const FAoaGuildMemberWire& M : Rec.Members) { GuildByChar.Add(M.Name.ToLower(), Rec); }
	SendDataGuildSave(Acc->Account, Char->Name, Rec);
	++CounterGuildCreates;
	SendCreateResult(0, GuildType);
	BroadcastGuildList(Rec);
}

void UAoaGameServerSubsystem::HandleGuildDelete(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 53: GuildDelete -> resposta C1 04 53: result@3 (0 ok)
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc)
	{
		for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } }
	}
	auto SendDeleteResult = [this, &Session](uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(4);
		R[0] = 0xC1; R[1] = 4; R[2] = 0x53; R[3] = Result;
		SendPlainOrC4(Session, R);
	};
	if (Session.State < 2 || !Acc || !Char) { SendDeleteResult(4); return; }
	const FString Key = Char->Name.ToLower();
	const FAoaGuildRecordWire* Existing = GuildByChar.Find(Key);
	if (!Existing) { SendDeleteResult(1); return; }
	const FAoaGuildRecordWire Old = *Existing;
	FAoaGuildRecordWire Empty;
	Empty.GuildName = Old.GuildName;
	Empty.Members.Empty();
	for (const FAoaGuildMemberWire& M : Old.Members) { GuildByChar.Remove(M.Name.ToLower()); }
	GuildByChar.Remove(Key);
	// remove pendencias de guerra envolvendo a guilda dissolvida
	for (auto It = GuildWarPending.CreateIterator(); It; ++It)
	{
		if (It.Key().Equals(Old.GuildName, ESearchCase::IgnoreCase) || It.Value().Equals(Old.GuildName, ESearchCase::IgnoreCase)) { It.RemoveCurrent(); }
	}
	// remove pendencias de relacao que envolvem membros da guilda dissolvida
	for (int32 i = GuildRelationRequests.Num() - 1; i >= 0; --i)
	{
		bool bRemove = false;
		for (const FAoaGuildMemberWire& M : Old.Members)
		{
			if (GuildRelationRequests[i].RequesterChar.Equals(M.Name, ESearchCase::IgnoreCase) || GuildRelationRequests[i].TargetChar.Equals(M.Name, ESearchCase::IgnoreCase)) { bRemove = true; break; }
		}
		if (bRemove) { GuildRelationRequests.RemoveAt(i); }
	}
	// remove convites pendentes que apontam para membros da guilda dissolvida
	for (int32 i = GuildJoinRequests.Num() - 1; i >= 0; --i)
	{
		bool bRemove = false;
		for (const FAoaGuildMemberWire& M : Old.Members)
		{
			if (GuildJoinRequests[i].TargetChar.Equals(M.Name, ESearchCase::IgnoreCase) || GuildJoinRequests[i].RequesterChar.Equals(M.Name, ESearchCase::IgnoreCase)) { bRemove = true; break; }
		}
		if (bRemove) { GuildJoinRequests.RemoveAt(i); }
	}
	SendDataGuildSave(Acc->Account, Char->Name, Empty);
	++CounterGuildDeletes;
	SendDeleteResult(0);
	// notifica membros online com lista vazia (Social limpa automaticamente)
	for (FClientSession& S : Sessions)
	{
		if (S.State != 2 || !S.Socket) { continue; }
		const FString CharName = SessionCharName(S);
		for (const FAoaGuildMemberWire& M : Old.Members)
		{
			if (M.Name.Equals(CharName, ESearchCase::IgnoreCase)) { SendGuildListToSession(S, nullptr); break; }
		}
	}
}

void UAoaGameServerSubsystem::HandleGuildRequest(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 05 50: index[2]@3..4 = GuildIndex do mestre alvo (pedido de entrada na guilda)
	auto SendResult = [this, &Session](uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(4);
		R[0] = 0xC1; R[1] = 4; R[2] = 0x51; R[3] = Result;
		SendPlainOrC4(Session, R);
	};
	if (Session.State < 2 || Size < 5) { return; }
	FAccountRecord* ReqAcc = CurrentAccount(Session);
	const FCharRecord* ReqChar = nullptr;
	if (ReqAcc) { for (const FCharRecord& C : ReqAcc->Characters) { if (C.Slot == Session.SelectedSlot) { ReqChar = &C; break; } } }
	if (!ReqAcc || !ReqChar) { return; }
	if (GuildByChar.Contains(ReqChar->Name.ToLower())) { SendResult(5); return; }
	const int32 TargetIndex = static_cast<int32>(P[3] | (P[4] << 8));
	FClientSession* Target = FindSessionByGuildIndex(TargetIndex);
	if (!Target || Target == &Session) { SendResult(0); return; }
	FAccountRecord* TgtAcc = CurrentAccount(*Target);
	const FCharRecord* TgtChar = nullptr;
	if (TgtAcc) { for (const FCharRecord& C : TgtAcc->Characters) { if (C.Slot == Target->SelectedSlot) { TgtChar = &C; break; } } }
	if (!TgtAcc || !TgtChar) { SendResult(0); return; }
	const FAoaGuildRecordWire* Guild = GuildByChar.Find(TgtChar->Name.ToLower());
	if (!Guild || Guild->GuildName.IsEmpty()) { SendResult(4); return; }
	if (!Guild->Master.Equals(TgtChar->Name, ESearchCase::IgnoreCase) && Guild->Master.Len() > 0)
	{
		// permite ao lider atual (rank 2) aceitar mesmo se o campo Master divergir por truncamento
		bool bLeader = false;
		for (const FAoaGuildMemberWire& M : Guild->Members) { if (M.Name.Equals(TgtChar->Name, ESearchCase::IgnoreCase) && M.Rank >= 2) { bLeader = true; break; } }
		if (!bLeader) { SendResult(4); return; }
	}
	if (Guild->Members.Num() >= AoaGuildWire::MaxMembers) { SendResult(2); return; }
	// remove pedidos antigos do mesmo requisitante e registra o novo
	GuildJoinRequests.RemoveAll([&ReqChar](const FGuildJoinRequest& R) { return R.RequesterChar.Equals(ReqChar->Name, ESearchCase::IgnoreCase); });
	FGuildJoinRequest NewReq;
	NewReq.RequesterAccount = ReqAcc->Account; NewReq.RequesterChar = ReqChar->Name.Left(16); NewReq.RequesterIndex = Session.GuildIndex;
	NewReq.TargetAccount = TgtAcc->Account; NewReq.TargetChar = TgtChar->Name.Left(16);
	GuildJoinRequests.Add(MoveTemp(NewReq));
	// notifica o mestre alvo: C1 05 50 index[2] = GuildIndex do requisitante
	TArray<uint8> N; N.SetNumZeroed(5);
	N[0] = 0xC1; N[1] = 5; N[2] = 0x50;
	N[3] = static_cast<uint8>(Session.GuildIndex & 0xFF);
	N[4] = static_cast<uint8>((Session.GuildIndex >> 8) & 0xFF);
	SendPlainOrC4(*Target, N);
	++CounterGuildInvites;
}

void UAoaGameServerSubsystem::HandleGuildResult(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 06 51: result@3 (1 aceitar / 0 recusar) | index[2]@4..5 = GuildIndex do requisitante
	auto SendResultTo = [this](FClientSession& Target, uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(4);
		R[0] = 0xC1; R[1] = 4; R[2] = 0x51; R[3] = Result;
		SendPlainOrC4(Target, R);
	};
	if (Session.State < 2 || Size < 6) { return; }
	const uint8 Result = P[3];
	const int32 ReqIndex = static_cast<int32>(P[4] | (P[5] << 8));
	FAccountRecord* MasterAcc = CurrentAccount(Session);
	const FCharRecord* MasterChar = nullptr;
	if (MasterAcc) { for (const FCharRecord& C : MasterAcc->Characters) { if (C.Slot == Session.SelectedSlot) { MasterChar = &C; break; } } }
	if (!MasterAcc || !MasterChar) { return; }
	const FString MasterKey = MasterChar->Name.ToLower();
	const FAoaGuildRecordWire* GuildPtr = GuildByChar.Find(MasterKey);
	if (!GuildPtr || GuildPtr->GuildName.IsEmpty()) { return; }
	FAoaGuildRecordWire Guild = *GuildPtr;
	FClientSession* ReqSession = FindSessionByGuildIndex(ReqIndex);
	if (Result == 0)
	{
		GuildJoinRequests.RemoveAll([&MasterChar, ReqIndex](const FGuildJoinRequest& R) { return R.TargetChar.Equals(MasterChar->Name, ESearchCase::IgnoreCase) && R.RequesterIndex == ReqIndex; });
		if (ReqSession) { SendResultTo(*ReqSession, 0); }
		return;
	}
	if (!ReqSession) { return; }
	FAccountRecord* ReqAcc = CurrentAccount(*ReqSession);
	const FCharRecord* ReqChar = nullptr;
	if (ReqAcc) { for (const FCharRecord& C : ReqAcc->Characters) { if (C.Slot == ReqSession->SelectedSlot) { ReqChar = &C; break; } } }
	if (!ReqAcc || !ReqChar) { return; }
	if (GuildByChar.Contains(ReqChar->Name.ToLower())) { SendResultTo(*ReqSession, 5); return; }
	if (Guild.Members.Num() >= AoaGuildWire::MaxMembers) { SendResultTo(*ReqSession, 2); return; }
	bool bAlready = false;
	for (const FAoaGuildMemberWire& M : Guild.Members) { if (M.Name.Equals(ReqChar->Name, ESearchCase::IgnoreCase)) { bAlready = true; break; } }
	if (!bAlready)
	{
		FAoaGuildMemberWire Member; Member.Name = ReqChar->Name.Left(16); Member.Level = FMath::Max(1, ReqChar->Level); Member.Rank = 0; Member.bOnline = true;
		Guild.Members.Add(Member);
	}
	GuildJoinRequests.RemoveAll([&MasterChar, ReqIndex](const FGuildJoinRequest& R) { return R.TargetChar.Equals(MasterChar->Name, ESearchCase::IgnoreCase) && R.RequesterIndex == ReqIndex; });
	for (const FAoaGuildMemberWire& M : Guild.Members) { GuildByChar.Add(M.Name.ToLower(), Guild); }
	SendDataGuildSave(MasterAcc->Account, MasterChar->Name, Guild);
	++CounterGuildAccepts;
	SendResultTo(*ReqSession, 1);
	BroadcastGuildList(Guild);
}

void UAoaGameServerSubsystem::HandleGuildMasterAnswer(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 04 54: Result@3 (1 = aceito); resposta C1 04 55 (GuildMasterManagerRun: cliente pode enviar 0x55 GuildMasterInfoSave)
	if (Size < 4 || Session.State < 2) { return; }
	if (P[3] == 1)
	{
		TArray<uint8> R; R.SetNumZeroed(4);
		R[0] = 0xC1; R[1] = 4; R[2] = 0x55; R[3] = 0;
		SendPlainOrC4(Session, R);
	}
}

void UAoaGameServerSubsystem::HandleGuildAssignStatus(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 21 E1: type@3 (1 cargo, 2 expulsar, 3 transferir lideranca) | status@4 | name[16]@5..20
	// resposta C1 21 E1: type@4? -> type@3 | result@4 | name[16]@5..20 (0 ok, 16 sem guilda, 17 alvo invalido/sem permissao, 18 status invalido)
	if (Size < 21 || Session.State != 2) { return; }
	const uint8 Type = P[3];
	const uint8 AssignStatus = P[4];
	const FString TargetName = AoaGuildWire::ReadFixed(P + 5, 16).TrimStartAndEnd();
	auto SendResp = [this, &Session, Type, &TargetName](uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(21);
		R[0] = 0xC1; R[1] = 21; R[2] = 0xE1; R[3] = Type; R[4] = Result;
		AoaGuildWire::WriteFixed(R, 5, 16, TargetName);
		SendPlainOrC4(Session, R);
	};
	if (Type < 1 || Type > 3) { return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* SenderChar = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { SenderChar = &C; break; } } }
	if (!Acc || !SenderChar) { return; }
	const FString SenderKey = SenderChar->Name.ToLower();
	const FAoaGuildRecordWire* GuildPtr = GuildByChar.Find(SenderKey);
	if (!GuildPtr || GuildPtr->GuildName.IsEmpty()) { SendResp(16); return; }
	FAoaGuildRecordWire Guild = *GuildPtr;
	bool bSenderLeader = false;
	for (const FAoaGuildMemberWire& M : Guild.Members) { if (M.Name.Equals(SenderChar->Name, ESearchCase::IgnoreCase) && M.Rank >= 2) { bSenderLeader = true; break; } }
	if (!bSenderLeader || TargetName.IsEmpty() || TargetName.Equals(SenderChar->Name, ESearchCase::IgnoreCase)) { SendResp(17); return; }
	int32 TargetIdx = INDEX_NONE;
	for (int32 i = 0; i < Guild.Members.Num(); ++i)
	{
		if (Guild.Members[i].Name.Equals(TargetName, ESearchCase::IgnoreCase)) { TargetIdx = i; break; }
	}
	if (TargetIdx == INDEX_NONE) { SendResp(17); return; }
	FAoaGuildMemberWire& Target = Guild.Members[TargetIdx];
	if (Target.Rank >= 2) { SendResp(17); return; }
	const FString TargetKey = Target.Name.ToLower();
	if (Type == 1)
	{
		int32 NewRank = -1;
		if (AssignStatus == 0) { NewRank = 0; }
		else if (AssignStatus == 32 || AssignStatus == 64) { NewRank = 1; }
		else { SendResp(18); return; }
		Target.Rank = NewRank;
	}
	else if (Type == 2)
	{
		// expulsar membro
		Guild.Members.RemoveAt(TargetIdx);
		GuildByChar.Remove(TargetKey);
	}
	else if (Type == 3)
	{
		// transferir lideranca
		Target.Rank = 2;
		for (FAoaGuildMemberWire& M : Guild.Members) { if (M.Name.Equals(SenderChar->Name, ESearchCase::IgnoreCase)) { M.Rank = 0; break; } }
		Guild.Master = Target.Name.Left(16);
	}
	for (const FAoaGuildMemberWire& M : Guild.Members) { GuildByChar.Add(M.Name.ToLower(), Guild); }
	SendDataGuildSave(Acc->Account, SenderChar->Name, Guild);
	++CounterGuildRankOps;
	SendResp(0);
	BroadcastGuildList(Guild);
}

void UAoaGameServerSubsystem::HandleGuildAssignType(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 04 E2: btGuildType@3 -> C1 05 E2: btGuildType@3 | btResult@4 (0 ok, 16 sem guilda, 17 nao lider, 18 tipo invalido)
	if (Size < 4 || Session.State != 2) { return; }
	const uint8 NewType = P[3];
	auto SendResp = [this, &Session, NewType](uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(5);
		R[0] = 0xC1; R[1] = 5; R[2] = 0xE2; R[3] = NewType; R[4] = Result;
		SendPlainOrC4(Session, R);
	};
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* SenderChar = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { SenderChar = &C; break; } } }
	if (!Acc || !SenderChar) { SendResp(16); return; }
	const FAoaGuildRecordWire* GuildPtr = GuildByChar.Find(SenderChar->Name.ToLower());
	if (!GuildPtr || GuildPtr->GuildName.IsEmpty()) { SendResp(16); return; }
	FAoaGuildRecordWire Guild = *GuildPtr;
	bool bLeader = false;
	for (const FAoaGuildMemberWire& M : Guild.Members) { if (M.Name.Equals(SenderChar->Name, ESearchCase::IgnoreCase) && M.Rank >= 2) { bLeader = true; break; } }
	if (!bLeader) { SendResp(17); return; }
	if (NewType > 2) { SendResp(18); return; }
	Guild.GuildType = NewType;
	StoreGuildInCache(Guild);
	SendDataGuildSave(Acc->Account, SenderChar->Name, Guild);
	++CounterGuildTypes;
	SendResp(0);
	BroadcastGuildList(Guild);
}

void UAoaGameServerSubsystem::HandleGuildWar(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 0C 61 (PMSG_GUILDWARSEND): GuildName[8]@3 | Type@11 (0 declarar, 1 aceitar, 2 recusar, 3 encerrar)
	if (Size < 12 || Session.State != 2) { return; }
	const FString TargetGuildName = AoaGuildWire::ReadFixed(P + 3, 8).TrimStartAndEnd();
	const uint8 Action = P[11];
	auto SendReqResult = [this](FClientSession& Target, uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(4);
		R[0] = 0xC1; R[1] = 4; R[2] = 0x60; R[3] = Result;
		SendPlainOrC4(Target, R);
	};
	auto SendWarEnd = [this](FClientSession& Target, uint8 Result, const FString& GuildName)
	{
		TArray<uint8> R; R.SetNumZeroed(12);
		R[0] = 0xC1; R[1] = 12; R[2] = 0x63; R[3] = Result;
		AoaGuildWire::WriteFixed(R, 4, 8, GuildName);
		SendPlainOrC4(Target, R);
	};
	auto SendWarScore = [this](FClientSession& Target, uint8 SelfScore, uint8 OppScore, uint8 Type)
	{
		TArray<uint8> R; R.SetNumZeroed(6);
		R[0] = 0xC1; R[1] = 6; R[2] = 0x64; R[3] = SelfScore; R[4] = OppScore; R[5] = Type;
		SendPlainOrC4(Target, R);
	};
	auto SendWarDeclare = [this](FClientSession& Target, const FString& GuildName, uint8 Type, uint8 TeamCode)
	{
		TArray<uint8> R; R.SetNumZeroed(13);
		R[0] = 0xC1; R[1] = 13; R[2] = 0x62; R[11] = Type; R[12] = TeamCode;
		AoaGuildWire::WriteFixed(R, 3, 8, GuildName);
		SendPlainOrC4(Target, R);
	};
	auto ForEachMemberSession = [this](const FAoaGuildRecordWire& Guild, TFunctionRef<void(FClientSession&)> Fn)
	{
		for (FClientSession& S : Sessions)
		{
			if (S.State != 2 || !S.Socket) { continue; }
			const FString CharName = SessionCharName(S);
			if (CharName.IsEmpty()) { continue; }
			for (const FAoaGuildMemberWire& M : Guild.Members)
			{
				if (M.Name.Equals(CharName, ESearchCase::IgnoreCase)) { Fn(S); break; }
			}
		}
	};
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* SenderChar = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { SenderChar = &C; break; } } }
	if (!Acc || !SenderChar) { SendReqResult(Session, 0); return; }
	const FAoaGuildRecordWire* GuildPtr = GuildByChar.Find(SenderChar->Name.ToLower());
	if (!GuildPtr || GuildPtr->GuildName.IsEmpty()) { SendReqResult(Session, 0); return; }
	FAoaGuildRecordWire SenderGuild = *GuildPtr;
	bool bSenderLeader = false;
	for (const FAoaGuildMemberWire& M : SenderGuild.Members) { if (M.Name.Equals(SenderChar->Name, ESearchCase::IgnoreCase) && M.Rank >= 2) { bSenderLeader = true; break; } }
	if (!bSenderLeader || TargetGuildName.IsEmpty()) { SendReqResult(Session, 0); return; }

	if (Action == 0)
	{
		// declarar guerra
		FAoaGuildRecordWire* TargetPtr = FindGuildByName(TargetGuildName);
		const bool bSenderRivalOther = !SenderGuild.RivalGuild.IsEmpty() && !SenderGuild.RivalGuild.Equals(TargetGuildName, ESearchCase::IgnoreCase);
		const bool bTargetRivalOther = TargetPtr && !TargetPtr->RivalGuild.IsEmpty() && !TargetPtr->RivalGuild.Equals(SenderGuild.GuildName, ESearchCase::IgnoreCase);
		if (!TargetPtr || TargetPtr->GuildName.Equals(SenderGuild.GuildName, ESearchCase::IgnoreCase) || SenderGuild.WarState != 0 || TargetPtr->WarState != 0 || bSenderRivalOther || bTargetRivalOther)
		{
			SendReqResult(Session, 0);
			return;
		}
		const FAoaGuildRecordWire TargetGuild = *TargetPtr;
		GuildWarPending.Add(TargetGuild.GuildName.ToLower(), SenderGuild.GuildName);
		ForEachMemberSession(TargetGuild, [&](FClientSession& S)
		{
			const FString CharName = SessionCharName(S);
			for (const FAoaGuildMemberWire& M : TargetGuild.Members)
			{
				if (M.Name.Equals(CharName, ESearchCase::IgnoreCase) && M.Rank >= 2) { SendWarDeclare(S, SenderGuild.GuildName, 0, 0); break; }
			}
		});
		++CounterGuildWarOps;
		SendReqResult(Session, 1);
		return;
	}
	if (Action == 1)
	{
		// aceitar declaracao pendente
		const FString Key = SenderGuild.GuildName.ToLower();
		const FString* AttackerName = GuildWarPending.Find(Key);
		if (!AttackerName || !AttackerName->Equals(TargetGuildName, ESearchCase::IgnoreCase)) { SendReqResult(Session, 0); return; }
		FAoaGuildRecordWire* AttackerPtr = FindGuildByName(TargetGuildName);
		if (!AttackerPtr) { SendReqResult(Session, 0); return; }
		FAoaGuildRecordWire Attacker = *AttackerPtr;
		FAoaGuildRecordWire Acceptor = SenderGuild;
		if (Attacker.GuildNumber <= 0) { Attacker.GuildNumber = AllocGuildNumber(); }
		if (Acceptor.GuildNumber <= 0) { Acceptor.GuildNumber = AllocGuildNumber(); }
		Attacker.WarScore = 0; Acceptor.WarScore = 0; // PlayScore zerado ao iniciar guerra (original)
		Attacker.WarState = 2; Attacker.WarType = 0; Attacker.RivalGuild = Acceptor.GuildName; Attacker.RivalId = Acceptor.GuildNumber;
		Acceptor.WarState = 2; Acceptor.WarType = 0; Acceptor.RivalGuild = Attacker.GuildName; Acceptor.RivalId = Attacker.GuildNumber;
		StoreGuildInCache(Attacker);
		StoreGuildInCache(Acceptor);
		GuildWarPending.Remove(Key);
		SendDataGuildSave(Acc->Account, Acceptor.Master, Acceptor);
		SendDataGuildSave(Acc->Account, Attacker.Master, Attacker);
		BroadcastGuildList(Attacker);
		BroadcastGuildList(Acceptor);
		SendReqResult(Session, 1);
		ForEachMemberSession(Attacker, [&](FClientSession& S) { SendReqResult(S, 1); });
		SendWarScoreToGuild(Attacker, Attacker.WarScore, Acceptor.WarScore);
		SendWarScoreToGuild(Acceptor, Acceptor.WarScore, Attacker.WarScore);
		++CounterGuildWarOps;
		return;
	}
	if (Action == 2)
	{
		// recusar
		const FString Key = SenderGuild.GuildName.ToLower();
		const FString* AttackerName = GuildWarPending.Find(Key);
		if (!AttackerName || !AttackerName->Equals(TargetGuildName, ESearchCase::IgnoreCase)) { SendReqResult(Session, 0); return; }
		const FString AttackerGuildName = *AttackerName;
		GuildWarPending.Remove(Key);
		if (FAoaGuildRecordWire* AttackerPtr = FindGuildByName(AttackerGuildName))
		{
			const FAoaGuildRecordWire Attacker = *AttackerPtr;
			ForEachMemberSession(Attacker, [&](FClientSession& S) { SendWarEnd(S, 0, SenderGuild.GuildName); });
		}
		++CounterGuildWarOps;
		SendReqResult(Session, 0);
		return;
	}
	if (Action == 3)
	{
		// encerrar guerra ativa (break off)
		FAoaGuildRecordWire* OtherPtr = FindGuildByName(TargetGuildName);
		if (!OtherPtr || SenderGuild.RivalGuild.IsEmpty() || !SenderGuild.RivalGuild.Equals(OtherPtr->GuildName, ESearchCase::IgnoreCase))
		{
			SendReqResult(Session, 0);
			return;
		}
		FAoaGuildRecordWire Other = *OtherPtr;
		FAoaGuildRecordWire Sender = SenderGuild;
		Other.WarState = 0; Other.WarType = 0; Other.RivalGuild.Empty(); Other.RivalId = 0;
		Sender.WarState = 0; Sender.WarType = 0; Sender.RivalGuild.Empty(); Sender.RivalId = 0;
		StoreGuildInCache(Other);
		StoreGuildInCache(Sender);
		SendDataGuildSave(Acc->Account, Sender.Master, Sender);
		SendDataGuildSave(Acc->Account, Other.Master, Other);
		BroadcastGuildList(Other);
		BroadcastGuildList(Sender);
		ForEachMemberSession(Other, [&](FClientSession& S) { SendWarEnd(S, 0, Sender.GuildName); });
		ForEachMemberSession(Sender, [&](FClientSession& S) { SendWarEnd(S, 0, Other.GuildName); });
		++CounterGuildWarOps;
		SendReqResult(Session, 1);
		return;
	}
	SendReqResult(Session, 0);
}

void UAoaGameServerSubsystem::HandleGuildViewport(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 08 66: GuildNumber@4 (int32) -> C1 60 66 (PMSG_ANS_GUILDVIEWPORT 60 B): GuildNumber@4, type@8, UnionName[8]@9, GuildName[8]@17, Mark[32]@25
	if (Size < 8) { return; }
	const int32 ReqNumber = static_cast<int32>(P[4] | (P[5] << 8) | (P[6] << 16) | (P[7] << 24));
	const FAoaGuildRecordWire* Found = nullptr;
	for (const TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
	{
		if (Pair.Value.GuildNumber == ReqNumber && ReqNumber > 0) { Found = &Pair.Value; break; }
	}
	TArray<uint8> R; R.SetNumZeroed(60);
	R[0] = 0xC1; R[1] = 60; R[2] = 0x66;
	if (Found)
	{
		PutLE32(R, 4, static_cast<uint32>(Found->GuildNumber));
		R[8] = static_cast<uint8>(FMath::Clamp(Found->GuildType, 0, 255));
		AoaGuildWire::WriteFixed(R, 9, 8, Found->UnionGuild);
		AoaGuildWire::WriteFixed(R, 17, 8, Found->GuildName);
		for (int32 i = 0; i < 32; ++i) { R[25 + i] = (i < Found->Mark.Num()) ? Found->Mark[i] : 0; }
	}
	else
	{
		PutLE32(R, 4, static_cast<uint32>(ReqNumber));
	}
	SendPlainOrC4(Session, R);
	++CounterGuildViewports;
}

void UAoaGameServerSubsystem::HandleGuildRelationRequest(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 07 E5 (PMSG_RELATIONSHIP_JOIN_BREAKOFF_REQ): RelationType@3 (1 uniao, 2 rival) | RequestType@4 (1 entrar, 2 desfazer)
	// | TargetIndexH@5 | TargetIndexL@6 (GuildIndex do lider alvo)
	if (Size < 7 || Session.State != 2) { return; }
	const uint8 RelType = P[3];
	const uint8 ReqType = P[4];
	int32 TargetIndex = (P[5] << 8) | P[6];
	// UE-CP-116: extensao opcional - TargetIndex==0 + guildName[16]@7 resolve o mestre online da guilda alvo
	const bool bNameRequest = (TargetIndex == 0 && Size >= 23);
	const FString TargetGuildName = bNameRequest ? ReadFixedString(P + 7, 16) : FString();
	auto SendAnsTo = [this](FClientSession& Target, uint8 Rel, uint8 Req, uint8 Result, int32 TargetIdx)
	{
		TArray<uint8> R; R.SetNumZeroed(8);
		R[0] = 0xC1; R[1] = 8; R[2] = 0xE6; R[3] = Rel; R[4] = Req; R[5] = Result;
		R[6] = static_cast<uint8>((TargetIdx >> 8) & 0xFF); R[7] = static_cast<uint8>(TargetIdx & 0xFF);
		SendPlainOrC4(Target, R);
	};
	auto SendAns = [&](uint8 Result) { SendAnsTo(Session, RelType, ReqType, Result, TargetIndex); };
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } } }
	if (!Acc || !Char) { return; }
	FClientSession* Target = nullptr;
	if (bNameRequest && !TargetGuildName.IsEmpty())
	{
		const FAoaGuildRecordWire* TG = FindGuildByNameConst(TargetGuildName);
		if (TG && !TG->Master.IsEmpty())
		{
			Target = FindSessionByCharName(TG->Master);
			if (Target) { TargetIndex = Target->GuildIndex; }
		}
	}
	else
	{
		Target = FindSessionByGuildIndex(TargetIndex);
	}
	if (!Target || Target == &Session) { SendAns(3); return; }
	FAccountRecord* TAcc = CurrentAccount(*Target);
	const FCharRecord* TChar = nullptr;
	if (TAcc) { for (const FCharRecord& C : TAcc->Characters) { if (C.Slot == Target->SelectedSlot) { TChar = &C; break; } } }
	if (!TAcc || !TChar) { SendAns(3); return; }
	const FAoaGuildRecordWire* SenderPtr = GuildByChar.Find(Char->Name.ToLower());
	const FAoaGuildRecordWire* TargetPtr = GuildByChar.Find(TChar->Name.ToLower());
	if (!SenderPtr || SenderPtr->GuildName.IsEmpty() || !TargetPtr || TargetPtr->GuildName.IsEmpty()) { SendAns(5); return; }
	FAoaGuildRecordWire Sender = *SenderPtr;
	FAoaGuildRecordWire TargetG = *TargetPtr;
	if (Sender.GuildName.Equals(TargetG.GuildName, ESearchCase::IgnoreCase)) { SendAns(17); return; }
	auto IsLeaderOf = [](const FAoaGuildRecordWire& G, const FString& Name)
	{
		for (const FAoaGuildMemberWire& M : G.Members) { if (M.Name.Equals(Name, ESearchCase::IgnoreCase)) { return M.Rank >= 2; } }
		return false;
	};
	const bool bSenderLeader = IsLeaderOf(Sender, Char->Name);
	const bool bTargetLeader = IsLeaderOf(TargetG, TChar->Name);
	if (!bSenderLeader && !bTargetLeader) { SendAns(4); return; }
	if (!bSenderLeader || !bTargetLeader) { SendAns(17); return; }
	if (RelType != 1 && RelType != 2) { SendAns(0); return; }

	if (ReqType == 1)
	{
		if (RelType == 1)
		{
			// alianca/uniao
			if (TargetG.Members.Num() < GuildAllianceMinUser) { SendAns(29); return; }
			if (Sender.UnionId != 0) { SendAns(23); return; }
			if (TargetG.UnionId != 0 && TargetG.UnionId == TargetG.GuildNumber)
			{
				int32 UnionCount = 0;
				TSet<FString> Seen;
				for (const TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
				{
					const FString GL = Pair.Value.GuildName.ToLower();
					if (Pair.Value.UnionId == TargetG.UnionId && !Seen.Contains(GL)) { Seen.Add(GL); ++UnionCount; }
				}
				if (UnionCount >= GuildAllianceMaxCount) { SendAns(20); return; }
			}
			else if (TargetG.UnionId != 0) { SendAns(27); return; }
		}
		else
		{
			// rival
			if (!Sender.RivalGuild.IsEmpty() || !TargetG.RivalGuild.IsEmpty() || Sender.WarState != 0 || TargetG.WarState != 0) { SendAns(24); return; }
			if (Sender.UnionId != 0 && Sender.UnionId == TargetG.UnionId) { SendAns(21); return; }
		}
	}
	else if (ReqType == 2)
	{
		if (RelType == 1)
		{
			// desfazer uniao direto (original: GDUnionBreakOff); mestre dissolve toda a uniao, membro apenas sai
			if (Sender.UnionId == 0) { SendAns(25); return; }
			const int32 UnionId = Sender.UnionId;
			const bool bMaster = Sender.UnionId == Sender.GuildNumber;
			TArray<FString> Names; TSet<FString> Seen;
			for (const TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
			{
				const FString GL = Pair.Value.GuildName.ToLower();
				if (Pair.Value.UnionId == UnionId && !Seen.Contains(GL)) { Seen.Add(GL); Names.Add(Pair.Value.GuildName); }
			}
			for (const FString& GName : Names)
			{
				FAoaGuildRecordWire* GP = FindGuildByName(GName);
				if (!GP) { continue; }
				FAoaGuildRecordWire G = *GP;
				if (bMaster || G.GuildName.Equals(Sender.GuildName, ESearchCase::IgnoreCase))
				{
					G.UnionId = 0; G.UnionGuild.Empty();
					StoreGuildInCache(G);
					SendDataGuildSave(TEXT("union"), G.Master, G);
					BroadcastGuildList(G);
				}
			}
			++CounterGuildRelations;
			SendAns(0);
			return;
		}
		else
		{
			if (Sender.RivalGuild.IsEmpty() || TargetG.RivalGuild.IsEmpty()) { SendAns(25); return; }
			if (Sender.RivalId != TargetG.GuildNumber || Sender.GuildNumber != TargetG.RivalId) { SendAns(28); return; }
		}
	}
	else { SendAns(0); return; }

	// registra pendencia e encaminha C1 07 E5 ao lider alvo com o GuildIndex do requisitante
	GuildRelationRequests.RemoveAll([&](const FGuildRelationRequest& R)
	{
		return R.RequesterChar.Equals(Char->Name, ESearchCase::IgnoreCase) || R.TargetChar.Equals(TChar->Name, ESearchCase::IgnoreCase);
	});
	FGuildRelationRequest NewReq;
	NewReq.RelationType = RelType; NewReq.RequestType = ReqType; NewReq.RequesterIndex = Session.GuildIndex;
	NewReq.RequesterChar = Char->Name.Left(16); NewReq.TargetChar = TChar->Name.Left(16);
	GuildRelationRequests.Add(MoveTemp(NewReq));
	// pacote original 7 B; quando resolvido por nome, anexa guildName[16] do requisitante (Size 23) para o cliente mostrar a pendencia
	const int32 FwdSize = bNameRequest ? 23 : 7;
	TArray<uint8> Fwd; Fwd.SetNumZeroed(FwdSize);
	Fwd[0] = 0xC1; Fwd[1] = static_cast<uint8>(FwdSize); Fwd[2] = 0xE5; Fwd[3] = RelType; Fwd[4] = ReqType;
	Fwd[5] = static_cast<uint8>((Session.GuildIndex >> 8) & 0xFF); Fwd[6] = static_cast<uint8>(Session.GuildIndex & 0xFF);
	if (bNameRequest) { AoaGuildWire::WriteFixed(Fwd, 7, 16, Sender.GuildName); }
	SendPlainOrC4(*Target, Fwd);
	++CounterGuildRelations;
}

void UAoaGameServerSubsystem::HandleGuildRelationAnswer(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 08 E6 (PMSG_RELATIONSHIP_JOIN_BREAKOFF_ANS): RelationType@3 | RequestType@4 | Result@5 (1 aceitar / 0 recusar)
	// | TargetIndexH@6 | TargetIndexL@7 (GuildIndex do requisitante)
	if (Size < 8 || Session.State != 2) { return; }
	const uint8 RelType = P[3];
	const uint8 ReqType = P[4];
	const uint8 Result = P[5];
	const int32 ReqIndex = (P[6] << 8) | P[7];
	auto SendAnsTo = [this](FClientSession& Target, uint8 Rel, uint8 Req, uint8 Res, int32 TargetIdx)
	{
		TArray<uint8> R; R.SetNumZeroed(8);
		R[0] = 0xC1; R[1] = 8; R[2] = 0xE6; R[3] = Rel; R[4] = Req; R[5] = Res;
		R[6] = static_cast<uint8>((TargetIdx >> 8) & 0xFF); R[7] = static_cast<uint8>(TargetIdx & 0xFF);
		SendPlainOrC4(Target, R);
	};
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } } }
	if (!Acc || !Char) { return; }
	FClientSession* ReqSession = FindSessionByGuildIndex(ReqIndex);
	const int32 Index = GuildRelationRequests.IndexOfByPredicate([&](const FGuildRelationRequest& R)
	{
		return R.RequesterIndex == ReqIndex && R.TargetChar.Equals(Char->Name, ESearchCase::IgnoreCase) && R.RelationType == RelType && R.RequestType == ReqType;
	});
	if (Index == INDEX_NONE)
	{
		if (ReqSession) { SendAnsTo(*ReqSession, RelType, ReqType, 32, Session.GuildIndex); }
		return;
	}
	GuildRelationRequests.RemoveAt(Index);
	if (Result != 1)
	{
		if (ReqSession) { SendAnsTo(*ReqSession, RelType, ReqType, 32, Session.GuildIndex); }
		return;
	}
	if (!ReqSession) { return; }
	FAccountRecord* RAcc = CurrentAccount(*ReqSession);
	const FCharRecord* RChar = nullptr;
	if (RAcc) { for (const FCharRecord& C : RAcc->Characters) { if (C.Slot == ReqSession->SelectedSlot) { RChar = &C; break; } } }
	if (!RAcc || !RChar) { return; }
	const FAoaGuildRecordWire* ReqPtr = GuildByChar.Find(RChar->Name.ToLower());
	const FAoaGuildRecordWire* TgtPtr = GuildByChar.Find(Char->Name.ToLower());
	if (!ReqPtr || !TgtPtr) { SendAnsTo(*ReqSession, RelType, ReqType, 5, Session.GuildIndex); return; }
	FAoaGuildRecordWire ReqG = *ReqPtr;
	FAoaGuildRecordWire TgtG = *TgtPtr;
	auto SendBoth = [&](uint8 Res)
	{
		SendAnsTo(*ReqSession, RelType, ReqType, Res, Session.GuildIndex);
		SendAnsTo(Session, RelType, ReqType, Res, ReqIndex);
	};
	uint8 FinalResult = 0;
	if (RelType == 1 && ReqType == 1)
	{
		if (TgtG.UnionId != 0 && TgtG.UnionId == TgtG.GuildNumber)
		{
			// alvo ja e mestre de uniao: requisitante entra na uniao existente
			ReqG.UnionId = TgtG.UnionId; ReqG.UnionGuild = TgtG.UnionGuild.IsEmpty() ? TgtG.GuildName : TgtG.UnionGuild;
		}
		else if (TgtG.UnionId != 0)
		{
			FinalResult = 27;
		}
		else
		{
			// ninguem em uniao: requisitante vira mestre e alvo e o primeiro membro
			if (ReqG.GuildNumber <= 0) { ReqG.GuildNumber = AllocGuildNumber(); }
			if (TgtG.GuildNumber <= 0) { TgtG.GuildNumber = AllocGuildNumber(); }
			ReqG.UnionId = ReqG.GuildNumber; ReqG.UnionGuild = ReqG.GuildName;
			TgtG.UnionId = ReqG.UnionId; TgtG.UnionGuild = ReqG.UnionGuild;
		}
	}
	else if (RelType == 1 && ReqType == 2)
	{
		if (ReqG.UnionId == 0) { FinalResult = 25; }
		else { ReqG.UnionId = 0; ReqG.UnionGuild.Empty(); TgtG.UnionId = 0; TgtG.UnionGuild.Empty(); }
	}
	else if (RelType == 2 && ReqType == 1)
	{
		if (!ReqG.RivalGuild.IsEmpty() || !TgtG.RivalGuild.IsEmpty()) { FinalResult = 24; }
		else if (ReqG.UnionId != 0 && ReqG.UnionId == TgtG.UnionId) { FinalResult = 21; }
		else
		{
			if (ReqG.GuildNumber <= 0) { ReqG.GuildNumber = AllocGuildNumber(); }
			if (TgtG.GuildNumber <= 0) { TgtG.GuildNumber = AllocGuildNumber(); }
			ReqG.RivalId = TgtG.GuildNumber; ReqG.RivalGuild = TgtG.GuildName;
			TgtG.RivalId = ReqG.GuildNumber; TgtG.RivalGuild = ReqG.GuildName;
		}
	}
	else if (RelType == 2 && ReqType == 2)
	{
		if (ReqG.RivalId != TgtG.GuildNumber || ReqG.GuildNumber != TgtG.RivalId) { FinalResult = 28; }
		else { ReqG.RivalId = 0; ReqG.RivalGuild.Empty(); TgtG.RivalId = 0; TgtG.RivalGuild.Empty(); }
	}
	if (FinalResult != 0) { SendBoth(FinalResult); return; }
	StoreGuildInCache(ReqG);
	StoreGuildInCache(TgtG);
	SendDataGuildSave(RAcc->Account, ReqG.Master, ReqG);
	SendDataGuildSave(Acc->Account, TgtG.Master, TgtG);
	BroadcastGuildList(ReqG);
	BroadcastGuildList(TgtG);
	++CounterGuildRelationAccepts;
	SendBoth(0);
}

void UAoaGameServerSubsystem::HandleGuildUnionList(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 04 E9 -> C2 0xE9 (PMSG_UNIONLIST_COUNT 8 B + N x PMSG_UNIONLIST 41 B + 8 B padding):
	// count@4, result@5, rivalMemberNum@6, unionMemberNum@7; entrada: memberCount@0, Mark[32]@1..32, guildName[8]@33..40
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } } }
	auto SendGuildOp = [this, &Session](uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(4);
		R[0] = 0xC1; R[1] = 4; R[2] = 0x51; R[3] = Result;
		SendPlainOrC4(Session, R);
	};
	if (Session.State < 2 || !Acc || !Char) { SendGuildOp(3); return; }
	const FAoaGuildRecordWire* Self = GuildByChar.Find(Char->Name.ToLower());
	if (!Self || Self->GuildName.IsEmpty() || Self->UnionId == 0) { SendGuildOp(3); return; }
	TMap<FString, FAoaGuildRecordWire> Unique;
	for (const TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
	{
		if (Pair.Value.UnionId == Self->UnionId && !Unique.Contains(Pair.Value.GuildName.ToLower())) { Unique.Add(Pair.Value.GuildName.ToLower(), Pair.Value); }
	}
	TArray<FAoaGuildRecordWire> List;
	Unique.GenerateValueArray(List);
	List.Sort([](const FAoaGuildRecordWire& A, const FAoaGuildRecordWire& B)
	{
		const bool AM = A.UnionId == A.GuildNumber;
		const bool BM = B.UnionId == B.GuildNumber;
		if (AM != BM) { return AM; }
		return A.GuildName < B.GuildName;
	});
	uint8 RivalMemberNum = 0;
	if (const FAoaGuildRecordWire* Rival = FindGuildByNameConst(Self->RivalGuild)) { RivalMemberNum = static_cast<uint8>(FMath::Min(Rival->Members.Num(), 255)); }
	const int32 Count = FMath::Min(List.Num(), 100);
	const int32 Total = 16 + Count * 41;
	TArray<uint8> R; R.SetNumZeroed(Total);
	R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0xE9;
	R[4] = static_cast<uint8>(Count); R[5] = 0; R[6] = RivalMemberNum; R[7] = static_cast<uint8>(FMath::Min(Count, 255));
	for (int32 i = 0; i < Count; ++i)
	{
		const FAoaGuildRecordWire& G = List[i];
		const int32 O = 8 + i * 41;
		R[O] = static_cast<uint8>(FMath::Min(G.Members.Num(), 255));
		for (int32 k = 0; k < 32; ++k) { R[O + 1 + k] = (k < G.Mark.Num()) ? G.Mark[k] : 0; }
		AoaGuildWire::WriteFixed(R, O + 33, 8, G.GuildName);
	}
	SendPlainOrC4(Session, R);
	++CounterGuildUnionLists;
}

void UAoaGameServerSubsystem::HandleGuildKickUnion(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 0C EB 01 (PMSG_KICKOUT_UNIONMEMBER_REQ: sub 0x01@3, szTargetGuildName[8]@4..11)
	// sucesso -> C1 08 EB 01 (result@4, requestType@5=2, relationType@6=1) e C1 08 E6 (relation=1, request=2, result=0) aos membros da guilda expulsa
	if (Size < 12 || Session.State != 2 || P[3] != 0x01) { return; }
	auto SendE6To = [this](FClientSession& Target, uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(8);
		R[0] = 0xC1; R[1] = 8; R[2] = 0xE6; R[3] = 1; R[4] = 2; R[5] = Result;
		SendPlainOrC4(Target, R);
	};
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } } }
	if (!Acc || !Char) { return; }
	const FAoaGuildRecordWire* SelfPtr = GuildByChar.Find(Char->Name.ToLower());
	if (!SelfPtr || SelfPtr->GuildName.IsEmpty() || SelfPtr->UnionId == 0) { SendE6To(Session, 25); return; }
	const FAoaGuildRecordWire Self = *SelfPtr;
	bool bLeader = false;
	for (const FAoaGuildMemberWire& M : Self.Members) { if (M.Name.Equals(Char->Name, ESearchCase::IgnoreCase) && M.Rank >= 2) { bLeader = true; break; } }
	if (!bLeader || Self.UnionId != Self.GuildNumber) { SendE6To(Session, 17); return; }
	const FString TargetName = AoaGuildWire::ReadFixed(P + 4, 8).TrimStartAndEnd();
	if (TargetName.IsEmpty() || TargetName.Equals(Self.GuildName, ESearchCase::IgnoreCase)) { SendE6To(Session, 17); return; }
	FAoaGuildRecordWire* TargetPtr = FindGuildByName(TargetName);
	if (!TargetPtr || TargetPtr->UnionId != Self.UnionId) { SendE6To(Session, 27); return; }
	FAoaGuildRecordWire Target = *TargetPtr;
	Target.UnionId = 0; Target.UnionGuild.Empty();
	StoreGuildInCache(Target);
	SendDataGuildSave(Acc->Account, Target.Master, Target);
	BroadcastGuildList(Target);
	for (FClientSession& S : Sessions)
	{
		if (S.State != 2 || !S.Socket || &S == &Session) { continue; }
		const FString CN = SessionCharName(S);
		if (CN.IsEmpty()) { continue; }
		for (const FAoaGuildMemberWire& M : Target.Members)
		{
			if (M.Name.Equals(CN, ESearchCase::IgnoreCase)) { SendE6To(S, 0); break; }
		}
	}
	TArray<uint8> R; R.SetNumZeroed(8);
	R[0] = 0xC1; R[1] = 8; R[2] = 0xEB; R[3] = 0x01; R[4] = 0; R[5] = 2; R[6] = 1;
	SendPlainOrC4(Session, R);
	++CounterGuildUnionKicks;
}

FString UAoaGameServerSubsystem::AwardGuildWarKill(const FString& KillerName, const FString& VictimName)
{
	if (KillerName.IsEmpty() || VictimName.IsEmpty() || KillerName.Equals(VictimName, ESearchCase::IgnoreCase))
	{
		return TEXT("guildwarkill=0 reason=params");
	}
	FAoaGuildRecordWire* KillerPtr = GuildByChar.Find(KillerName.ToLower());
	FAoaGuildRecordWire* VictimPtr = GuildByChar.Find(VictimName.ToLower());
	if (!KillerPtr || !VictimPtr) { return TEXT("guildwarkill=0 reason=sem_guilda"); }
	FAoaGuildRecordWire KillerGuild = *KillerPtr;
	FAoaGuildRecordWire VictimGuild = *VictimPtr;
	if (KillerGuild.GuildName.Equals(VictimGuild.GuildName, ESearchCase::IgnoreCase))
	{
		return TEXT("guildwarkill=0 reason=mesma_guilda");
	}
	if (KillerGuild.WarState != 2 || VictimGuild.WarState != 2
		|| !KillerGuild.RivalGuild.Equals(VictimGuild.GuildName, ESearchCase::IgnoreCase)
		|| !VictimGuild.RivalGuild.Equals(KillerGuild.GuildName, ESearchCase::IgnoreCase))
	{
		return TEXT("guildwarkill=0 reason=sem_guerra");
	}
	if (KillerGuild.WarScore < 0) { KillerGuild.WarScore = 0; }
	KillerGuild.WarScore = FMath::Min(KillerGuild.WarScore + GuildWarKillScore, 100000);
	StoreGuildInCache(KillerGuild);
	if (const FAoaGuildRecordWire* FreshVictim = FindGuildByNameConst(VictimGuild.GuildName)) { VictimGuild = *FreshVictim; }
	SendDataGuildSave(TEXT("war"), KillerGuild.Master, KillerGuild);
	SendWarScoreToGuild(KillerGuild, KillerGuild.WarScore, VictimGuild.WarScore);
	SendWarScoreToGuild(VictimGuild, VictimGuild.WarScore, KillerGuild.WarScore);
	BroadcastGuildList(KillerGuild);
	BroadcastGuildList(VictimGuild);
	++CounterGuildWarKills;
	FString Out = FString::Printf(TEXT("guildwarkill=1 killer=%s guild=%s score=%d | victim=%s guild=%s score=%d | killScore=%d winScore=%d"),
		*KillerName, *KillerGuild.GuildName, KillerGuild.WarScore, *VictimName, *VictimGuild.GuildName, VictimGuild.WarScore, GuildWarKillScore, GuildWarWinScore);
	if (GuildWarWinScore > 0 && KillerGuild.WarScore >= GuildWarWinScore)
	{
		KillerGuild.WarState = 0; KillerGuild.WarType = 0; KillerGuild.RivalGuild.Empty(); KillerGuild.RivalId = 0;
		VictimGuild.WarState = 0; VictimGuild.WarType = 0; VictimGuild.RivalGuild.Empty(); VictimGuild.RivalId = 0;
		StoreGuildInCache(KillerGuild);
		StoreGuildInCache(VictimGuild);
		SendDataGuildSave(TEXT("war"), KillerGuild.Master, KillerGuild);
		SendDataGuildSave(TEXT("war"), VictimGuild.Master, VictimGuild);
		BroadcastGuildList(KillerGuild);
		BroadcastGuildList(VictimGuild);
		auto SendWarEndToGuild = [this](const FAoaGuildRecordWire& G, const FString& Opp)
		{
			for (FClientSession& S : Sessions)
			{
				if (S.State != 2 || !S.Socket) { continue; }
				const FString CN = SessionCharName(S);
				if (CN.IsEmpty()) { continue; }
				for (const FAoaGuildMemberWire& M : G.Members)
				{
					if (M.Name.Equals(CN, ESearchCase::IgnoreCase))
					{
						TArray<uint8> R; R.SetNumZeroed(12);
						R[0] = 0xC1; R[1] = 12; R[2] = 0x63; R[3] = 0;
						AoaGuildWire::WriteFixed(R, 4, 8, Opp);
						SendPlainOrC4(S, R);
						break;
					}
				}
			}
		};
		SendWarEndToGuild(KillerGuild, VictimGuild.GuildName);
		SendWarEndToGuild(VictimGuild, KillerGuild.GuildName);
		++CounterGuildWarOps;
		Out += TEXT(" | war=ended");
	}
	return Out;
}

FString UAoaGameServerSubsystem::GetGuildUnionSummary(const FString& GuildName) const
{
	const FAoaGuildRecordWire* G = FindGuildByNameConst(GuildName);
	if (!G || G->GuildName.IsEmpty()) { return FString::Printf(TEXT("union=%s nao_encontrada"), *GuildName); }
	if (G->UnionId == 0)
	{
		return FString::Printf(TEXT("guild=%s unionId=0 unionGuild= | rival=%s rivalId=%d war=%d/%d warScore=%d mark=%s"),
			*G->GuildName, *G->RivalGuild, G->RivalId, G->WarState, G->WarType, G->WarScore, *AoaGuildWire::BytesHex(G->Mark));
	}
	TMap<FString, int32> Seen;
	for (const TPair<FString, FAoaGuildRecordWire>& Pair : GuildByChar)
	{
		if (Pair.Value.UnionId == G->UnionId) { Seen.Add(Pair.Value.GuildName.ToLower(), Pair.Value.Members.Num()); }
	}
	FString Members;
	for (const TPair<FString, int32>& P : Seen) { Members += (Members.IsEmpty() ? FString() : TEXT(",")) + FString::Printf(TEXT("%s:%d"), *P.Key, P.Value); }
	return FString::Printf(TEXT("guild=%s unionId=%d unionGuild=%s guilds=%d [%s] | rival=%s rivalId=%d war=%d/%d warScore=%d mark=%s"),
		*G->GuildName, G->UnionId, *G->UnionGuild, Seen.Num(), *Members, *G->RivalGuild, G->RivalId, G->WarState, G->WarType, G->WarScore, *AoaGuildWire::BytesHex(G->Mark));
}

UAoaGameServerSubsystem::FClientSession* UAoaGameServerSubsystem::FindSessionByCharName(const FString& Name)
{
	for (FClientSession& S : Sessions)
	{
		if (S.State == 2 && S.Socket && SessionCharName(S).Equals(Name, ESearchCase::IgnoreCase)) { return &S; }
	}
	return nullptr;
}

const UAoaGameServerSubsystem::FCharRecord* UAoaGameServerSubsystem::FindCharRecordByName(const FString& Name, FString* OutAccount) const
{
	for (const FAccountRecord& A : Accounts)
	{
		for (const FCharRecord& C : A.Characters)
		{
			if (C.Name.Equals(Name, ESearchCase::IgnoreCase))
			{
				if (OutAccount) { *OutAccount = A.Account; }
				return &C;
			}
		}
	}
	return nullptr;
}

int32 UAoaGameServerSubsystem::CountFreeInventorySlots(const FCharRecord& C) const
{
	// linhas 0..11 = slots de equipamento; linhas 12..248 = bolsa (237 celulas)
	if (C.Inventory.Num() != 249 * 16) { return 249 - 12; }
	int32 Free = 0;
	for (int32 S = 12; S < 249; ++S)
	{
		if (AoaItemRow::IsEmpty(C.Inventory.GetData() + S * 16)) { ++Free; }
	}
	return Free;
}

FString UAoaGameServerSubsystem::FillInventoryBag(const FString& AccountName, int32 Slot, int32 Count, int32 ItemId)
{
	FAccountRecord* Acc = nullptr;
	for (FAccountRecord& A : Accounts) { if (A.Account.Equals(AccountName, ESearchCase::IgnoreCase)) { Acc = &A; break; } }
	if (!Acc) { return FString::Printf(TEXT("fillinv=0 reason=conta_nao_encontrada account=%s"), *AccountName); }
	FCharRecord* C = nullptr;
	for (FCharRecord& Ch : Acc->Characters) { if (Ch.Slot == Slot) { C = &Ch; break; } }
	if (!C) { return FString::Printf(TEXT("fillinv=0 reason=personagem_nao_encontrado account=%s slot=%d"), *AccountName, Slot); }
	C->EnsureInventory();
	FMemory::Memset(C->Inventory.GetData() + 12 * 16, 0xFF, (249 - 12) * 16);
	const int32 Want = FMath::Clamp(Count, 0, 249 - 12);
	if (Want > 0)
	{
		const int32 UseItem = ItemId > 0 ? ItemId : 7309;
		FAoaItemEnhancement Enh;
		for (int32 i = 0; i < Want; ++i)
		{
			AoaItemRow::Encode(C->Inventory.GetData() + (12 + i) * 16, UseItem, 1, Enh);
		}
	}
	return FString::Printf(TEXT("fillinv=1 account=%s slot=%d name=%s filled=%d free=%d itemId=%d"), *Acc->Account, Slot, *C->Name, Want, CountFreeInventorySlots(*C), Want > 0 ? ItemId : 0);
}

void UAoaGameServerSubsystem::GensCalcMember(FGensCharState& State) const
{
	State.Symbol = 0;
	State.NextContribution = 0;
	if (State.Family == 0) { return; }
	// tabela original gGensSystemContributionTable[15] indexada por (GensSymbol-1)
	static const int32 ContributionTable[15] = {0, 0, 0, 0, 0, 0, 0, 0, 0, 10000, 6000, 3000, 1500, 500, 0};
	if (State.Contribution >= 10000)
	{
		if (State.Rank == 1) { State.Symbol = 1; }
		else if (State.Rank >= 2 && State.Rank <= 5) { State.Symbol = 2; }
		else if (State.Rank >= 6 && State.Rank <= 10) { State.Symbol = 3; }
		else if (State.Rank >= 11 && State.Rank <= 30) { State.Symbol = 4; }
		else if (State.Rank >= 31 && State.Rank <= 50) { State.Symbol = 5; }
		else if (State.Rank >= 51 && State.Rank <= 100) { State.Symbol = 6; }
		else if (State.Rank >= 101 && State.Rank <= 200) { State.Symbol = 7; }
		else if (State.Rank >= 201 && State.Rank <= 300) { State.Symbol = 8; }
		else { State.Symbol = 9; }
	}
	else
	{
		if (State.Contribution >= 0 && State.Contribution <= 499) { State.Symbol = 14; }
		else if (State.Contribution >= 500 && State.Contribution <= 1499) { State.Symbol = 13; }
		else if (State.Contribution >= 1500 && State.Contribution <= 2999) { State.Symbol = 12; }
		else if (State.Contribution >= 3000 && State.Contribution <= 5999) { State.Symbol = 11; }
		else if (State.Contribution >= 6000 && State.Contribution <= 9999) { State.Symbol = 10; }
		else { State.Symbol = 9; }
	}
	State.NextContribution = ContributionTable[FMath::Clamp(State.Symbol - 1, 0, 14)];
}

int32 UAoaGameServerSubsystem::GensRewardSymbol(int32 InRank) const
{
	if (InRank == 1) { return 1; }
	if (InRank >= 2 && InRank <= 5) { return 2; }
	if (InRank >= 6 && InRank <= 10) { return 3; }
	if (InRank >= 11 && InRank <= 30) { return 4; }
	if (InRank >= 31 && InRank <= 50) { return 5; }
	if (InRank >= 51 && InRank <= 100) { return 6; }
	if (InRank >= 101 && InRank <= 200) { return 7; }
	if (InRank >= 201 && InRank <= 300) { return 8; }
	return 0;
}

int32 UAoaGameServerSubsystem::GensRewardAmount(int32 Symbol) const
{
	// tabela original gGensSystemRewardAmountTable[15] indexada por simbolo
	static const int32 RewardAmountTable[15] = {0, 30, 20, 20, 10, 10, 5, 5, 3, 0, 0, 0, 0, 0, 0};
	return (Symbol >= 0 && Symbol < 15) ? RewardAmountTable[Symbol] : 0;
}

int32 UAoaGameServerSubsystem::GensRewardItemId(int32 Symbol) const
{
	if (Symbol <= 0) { return 0; }
	// original: GET_ITEM(14,141) + ((GetGensRewardSymbol(rank)-1)/2)
	return 14 * 512 + 141 + ((Symbol - 1) / 2);
}

void UAoaGameServerSubsystem::SendDataGensPacket(uint8 Sub, const FString& Account, const FString& Name, int32 Family, int32 Rank, int32 Contribution, int32 RewardStatus)
{
	// UE-CP-097: C1 0x11 <Sub> (PSBMSG) para o DataServer: 00 insert, 01 delete, 02 member, 03 update, 04 reward, 30 reward save
	int32 Payload = 24; // index(2) + account(11) + name(11)
	if (Sub == 0x00 || Sub == 0x04) { Payload += 1; }
	else if (Sub == 0x01) { Payload += 5; }
	else if (Sub == 0x03 || Sub == 0x30) { Payload += 9; }
	const int32 Size = 4 + Payload;
	TArray<uint8> R; R.SetNumZeroed(Size);
	R[0] = 0xC1; R[1] = static_cast<uint8>(Size & 0xFF); R[2] = 0x11; R[3] = Sub;
	PutLE16(R, 4, static_cast<uint16>(GensReqSeq & 0xFFFF));
	++GensReqSeq; if (GensReqSeq > 65000) { GensReqSeq = 1; }
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	AoaGuildWire::WriteFixed(R, 17, 11, Name);
	if (Sub == 0x00 || Sub == 0x04) { R[28] = static_cast<uint8>(FMath::Clamp(Family, 0, 255)); }
	else if (Sub == 0x01) { R[28] = static_cast<uint8>(FMath::Clamp(Family, 0, 255)); PutLE32(R, 29, static_cast<uint32>(FMath::Max(0, Rank))); }
	else if (Sub == 0x03) { R[28] = static_cast<uint8>(FMath::Clamp(Family, 0, 255)); PutLE32(R, 29, static_cast<uint32>(FMath::Max(0, Rank))); PutLE32(R, 33, static_cast<uint32>(FMath::Max(0, Contribution))); }
	else if (Sub == 0x30) { R[28] = static_cast<uint8>(FMath::Clamp(Family, 0, 255)); PutLE32(R, 29, static_cast<uint32>(FMath::Max(0, Rank))); PutLE32(R, 33, static_cast<uint32>(FMath::Max(0, RewardStatus))); }
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendGensMemberPacket(FClientSession& Session, const FGensCharState& State)
{
	// C1 18 F8 07 (PMSG_GENS_SYSTEM_MEMBER_SEND): family@4, rank@8 (0 se contrib<10000), symbol@12, contribution@16, next@20
	TArray<uint8> R; R.SetNumZeroed(24);
	R[0] = 0xC1; R[1] = 24; R[2] = 0xF8; R[3] = 0x07;
	PutLE32(R, 4, static_cast<uint32>(FMath::Max(0, State.Family)));
	PutLE32(R, 8, static_cast<uint32>(State.Contribution >= 10000 ? FMath::Max(0, State.Rank) : 0));
	PutLE32(R, 12, static_cast<uint32>(FMath::Max(0, State.Symbol)));
	PutLE32(R, 16, static_cast<uint32>(FMath::Max(0, State.Contribution)));
	PutLE32(R, 20, static_cast<uint32>(FMath::Max(0, State.NextContribution)));
	SendPlainOrC4(Session, R);
}

// UE-CP-111: viewport Gens 0xF8:05, disable move 0xF8:08, party lock e flood time
void UAoaGameServerSubsystem::SendGensViewportPacket(FClientSession& Session, int32 Index, const FGensCharState& State)
{
	// C2 22 F8 05 count=1 + PMSG_GENS_SYSTEM_VIEWPORT (16 B: family@0, index[2]@1, pad, rank@4, symbol@8, contribution@12)
	TArray<uint8> R; R.SetNumZeroed(22);
	R[0] = 0xC2; R[1] = 0x00; R[2] = 22; R[3] = 0xF8; R[4] = 0x05; R[5] = 1;
	R[6] = static_cast<uint8>(FMath::Clamp(State.Family, 0, 255));
	const int32 Idx = FMath::Clamp(Index, 0, 65535);
	R[7] = static_cast<uint8>((Idx >> 8) & 0xFF);
	R[8] = static_cast<uint8>(Idx & 0xFF);
	// R[9] padding (alinhamento natural do struct original)
	PutLE32(R, 10, static_cast<uint32>(FMath::Max(0, State.Rank)));
	PutLE32(R, 14, static_cast<uint32>(FMath::Max(0, State.Symbol)));
	PutLE32(R, 18, static_cast<uint32>(FMath::Max(0, State.Contribution)));
	SendPlainOrC4(Session, R);
	++CounterGensViewportSends;
}

void UAoaGameServerSubsystem::BroadcastGensViewport(const FString& Name, const FGensCharState& State)
{
	if (!bGensEnabled || Name.IsEmpty()) { return; }
	FClientSession* Source = FindSessionByCharName(Name);
	if (!Source) { return; }
	const FCharRecord* SrcRec = FindCharRecordByName(Name);
	const int32 SrcMap = SrcRec ? SrcRec->Map : 0;
	const int32 SrcX = SrcRec ? SrcRec->X : 0;
	const int32 SrcY = SrcRec ? SrcRec->Y : 0;
	const int32 Idx = Source->GuildIndex;
	SendGensViewportPacket(*Source, Idx, State);
	for (FClientSession& S : Sessions)
	{
		if (&S == Source || S.State != 2) { continue; }
		const FString RN = SessionCharName(S);
		if (RN.IsEmpty()) { continue; }
		const FCharRecord* RRec = FindCharRecordByName(RN);
		if (!RRec) { continue; }
		if (RRec->Map != SrcMap) { continue; }
		const int32 DX = RRec->X - SrcX;
		const int32 DY = RRec->Y - SrcY;
		if ((DX * DX + DY * DY) > (GensViewportRange * GensViewportRange)) { continue; }
		SendGensViewportPacket(S, Idx, State);
	}
}

void UAoaGameServerSubsystem::SendGensDisableMovePacket(FClientSession& Session)
{
	// C1 04 F8 08 (PMSG_GENS_SYSTEM_DISABLE_MOVE_SEND)
	TArray<uint8> R; R.SetNumZeroed(4);
	R[0] = 0xC1; R[1] = 4; R[2] = 0xF8; R[3] = 0x08;
	SendPlainOrC4(Session, R);
	Session.bGensMoveDisabled = true;
	++CounterGensDisableMove;
}

FString UAoaGameServerSubsystem::SetGensPartyState(const FString& Name, bool bInParty)
{
	FClientSession* Sess = FindSessionByCharName(Name);
	if (!Sess) { return FString::Printf(TEXT("gensparty=0 reason=session_nao_encontrada name=%s"), *Name); }
	Sess->bGensInParty = bInParty;
	LastGensResult = FString::Printf(TEXT("gensparty name=%s inParty=%d partyLock=%d"), *Name, bInParty ? 1 : 0, bGensPartyLock ? 1 : 0);
	return LastGensResult;
}

FString UAoaGameServerSubsystem::SendGensDisableMoveTo(const FString& Name)
{
	FClientSession* Sess = FindSessionByCharName(Name);
	if (!Sess) { return FString::Printf(TEXT("gensdisablemove=0 reason=session_nao_encontrada name=%s"), *Name); }
	SendGensDisableMovePacket(*Sess);
	LastGensResult = FString::Printf(TEXT("gensdisablemove=1 name=%s count=%d"), *Name, CounterGensDisableMove);
	return LastGensResult;
}

FString UAoaGameServerSubsystem::GetGensViewportSummary() const
{
	FString Out = FString::Printf(TEXT("viewportSends=%d range=%d flood=%ds floodBlocked=%d | "), CounterGensViewportSends, GensViewportRange, GensContributionFloodTime, CounterGensFloodBlocked);
	for (const FClientSession& S : Sessions)
	{
		if (S.State != 2) { continue; }
		const FString N = SessionCharName(S);
		const FGensCharState* St = GensByChar.Find(N.ToLower());
		if (!St || St->Family == 0) { continue; }
		const FCharRecord* C = FindCharRecordByName(N);
		Out += FString::Printf(TEXT("[%s idx=%d fam=%d rank=%d sym=%d contrib=%d pos=%d:%d,%d%s] "), *N, S.GuildIndex, St->Family, St->Rank, St->Symbol, St->Contribution,
			C ? C->Map : -1, C ? C->X : -1, C ? C->Y : -1, S.bGensInParty ? TEXT(" party") : TEXT(""));
	}
	return Out;
}

void UAoaGameServerSubsystem::HandleGensClient(FClientSession& Session, const uint8* P, int32 Size)
{
	// UE-CP-097: protocolo cliente original (PSBMSG 0xF8): 01 insert family@4 -> 02 result@4 family@5
	// 03 delete -> 04 result@4 ; 09 reward family@4 -> 0A result@4 ; 0B member -> 07 (24 B)
	if (Size < 4 || Session.State != 2) { return; }
	const uint8 Sub = P[3];
	FAccountRecord* Acc = CurrentAccount(Session);
	const FCharRecord* Char = nullptr;
	if (Acc) { for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } } }
	if (!Acc || !Char) { return; }
	const FString Key = Char->Name.ToLower();
	auto SendInsert = [this, &Session](uint8 Result, uint8 Family)
	{
		TArray<uint8> R; R.SetNumZeroed(6);
		R[0] = 0xC1; R[1] = 6; R[2] = 0xF8; R[3] = 0x02; R[4] = Result; R[5] = Family;
		SendPlainOrC4(Session, R);
	};
	auto SendDelete = [this, &Session](uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(5);
		R[0] = 0xC1; R[1] = 5; R[2] = 0xF8; R[3] = 0x04; R[4] = Result;
		SendPlainOrC4(Session, R);
	};
	auto SendReward = [this, &Session](uint8 Result)
	{
		TArray<uint8> R; R.SetNumZeroed(5);
		R[0] = 0xC1; R[1] = 5; R[2] = 0xF8; R[3] = 0x0A; R[4] = Result;
		SendPlainOrC4(Session, R);
	};
	if (Sub == 0x01)
	{
		if (Size < 5) { return; }
		if (!bGensEnabled) { return; }
		const uint8 Family = P[4];
		FGensCharState& St = GensByChar.FindOrAdd(Key);
		if (St.Family != 0) { SendInsert(1, 0); return; }
		if (Char->Level < GensInsertMinLevel) { SendInsert(3, 0); return; }
		if (bGensGuildLock && GuildByChar.Contains(Key)) { SendInsert(5, 0); return; }
		if (bGensPartyLock && Session.bGensInParty) { ++CounterGensPartyLocked; SendInsert(6, 0); return; }
		if (Family != 1 && Family != 2) { SendInsert(2, 0); return; }
		SendDataGensPacket(0x00, Acc->Account, Char->Name, Family);
		++CounterGensInserts;
		return;
	}
	if (Sub == 0x03)
	{
		if (!bGensEnabled) { return; }
		FGensCharState& St = GensByChar.FindOrAdd(Key);
		if (St.Family == 0) { SendDelete(1); return; }
		if (bGensGuildLock && GuildByChar.Contains(Key)) { SendDelete(2); return; }
		if (bGensPartyLock && Session.bGensInParty) { ++CounterGensPartyLocked; SendDelete(2); return; }
		SendDataGensPacket(0x01, Acc->Account, Char->Name, St.Family, St.Rank);
		++CounterGensDeletes;
		return;
	}
	if (Sub == 0x09)
	{
		if (Size < 5) { return; }
		if (!bGensEnabled) { return; }
		FGensCharState& St = GensByChar.FindOrAdd(Key);
		if (St.Family == 0 || St.Rank > 8) { SendReward(2); return; }
		const int32 Day = FDateTime::UtcNow().GetDay();
		if (Day < GensRewardStartDay || Day > GensRewardEndDay) { SendReward(1); return; }
		SendDataGensPacket(0x04, Acc->Account, Char->Name, P[4]);
		++CounterGensRewardRequests;
		return;
	}
	if (Sub == 0x0B)
	{
		if (!bGensEnabled) { return; }
		++CounterGensMemberRequests;
		FGensCharState& St = GensByChar.FindOrAdd(Key);
		if (St.bLoaded) { SendGensMemberPacket(Session, St); }
		else
		{
			Session.bGensMemberPending = true;
			SendDataGensPacket(0x02, Acc->Account, Char->Name);
			++CounterGensDataGets;
		}
		return;
	}
}

void UAoaGameServerSubsystem::HandleDataGens(const uint8* P, int32 Size)
{
	if (Size < 4) { return; }
	const uint8 Sub = P[3];
	if (Sub == 0x70)
	{
		if (Size < 16) { return; }
		const int32 Fam = static_cast<int32>(GetLE32(P + 4));
		const uint32 Start = GetLE32(P + 8);
		const uint32 Final = GetLE32(P + 12);
		for (FClientSession& S : Sessions)
		{
			if (S.State != 2) { continue; }
			const FString CN = SessionCharName(S);
			if (CN.IsEmpty()) { continue; }
			const FGensCharState* CS = GensByChar.Find(CN.ToLower());
			if (!CS || CS->Family != Fam) { continue; }
			const uint32 Rk = static_cast<uint32>(FMath::Max(0, CS->Rank));
			if ((Start == 0xFFFFFFFFu || Rk >= Start) && (Final == 0xFFFFFFFFu || Rk <= Final))
			{
				if (FAccountRecord* A = CurrentAccount(S)) { SendDataGensPacket(0x02, A->Account, CN); ++CounterGensDataGets; }
			}
		}
		++CounterGensBroadcasts;
		return;
	}
	const FString Account = AoaGuildWire::ReadFixed(P + 6, 11);
	const FString Name = AoaGuildWire::ReadFixed(P + 17, 11);
	if (Name.IsEmpty()) { return; }
	const FString Key = Name.ToLower();
	++CounterGensDataResponses;
	FGensCharState& St = GensByChar.FindOrAdd(Key);
	FClientSession* Sess = FindSessionByCharName(Name);
	if (Sub == 0x00 && Size >= 38)
	{
		const uint8 Result = P[28];
		if (Result == 0)
		{
			St.Family = P[29]; St.Rank = static_cast<int32>(GetLE32(P + 30)); St.Contribution = static_cast<int32>(GetLE32(P + 34)); St.bLoaded = true;
			GensCalcMember(St);
			LastGensResult = FString::Printf(TEXT("gens insert ok name=%s family=%d rank=%d contribution=%d symbol=%d next=%d"), *Name, St.Family, St.Rank, St.Contribution, St.Symbol, St.NextContribution);
			if (Sess)
			{
				TArray<uint8> R; R.SetNumZeroed(6); R[0] = 0xC1; R[1] = 6; R[2] = 0xF8; R[3] = 0x02; R[4] = 0; R[5] = static_cast<uint8>(St.Family);
				SendPlainOrC4(*Sess, R);
			}
			BroadcastGensViewport(Name, St);
		}
		else
		{
			LastGensResult = FString::Printf(TEXT("gens insert fail name=%s result=%d"), *Name, static_cast<int32>(Result));
			if (Sess) { TArray<uint8> R; R.SetNumZeroed(6); R[0] = 0xC1; R[1] = 6; R[2] = 0xF8; R[3] = 0x02; R[4] = 1; R[5] = 0; SendPlainOrC4(*Sess, R); }
		}
		return;
	}
	if (Sub == 0x01 && Size >= 29)
	{
		const uint8 Result = P[28];
		if (Result == 0)
		{
			St.Family = 0; St.Rank = 0; St.Contribution = 0; St.Symbol = 0; St.NextContribution = 0; St.RewardStatus = 0; St.RewardRank = 0; St.bLoaded = true;
			LastGensResult = FString::Printf(TEXT("gens delete ok name=%s"), *Name);
		}
		else { LastGensResult = FString::Printf(TEXT("gens delete fail name=%s result=%d"), *Name, static_cast<int32>(Result)); }
		if (Sess) { TArray<uint8> R; R.SetNumZeroed(5); R[0] = 0xC1; R[1] = 5; R[2] = 0xF8; R[3] = 0x04; R[4] = Result == 0 ? 0 : 1; SendPlainOrC4(*Sess, R); }
		if (Result == 0) { BroadcastGensViewport(Name, St); }
		return;
	}
	if ((Sub == 0x02 || Sub == 0x03) && Size >= 38)
	{
		const uint8 Result = P[28];
		if (Result == 0)
		{
			St.Family = P[29]; St.Rank = static_cast<int32>(GetLE32(P + 30)); St.Contribution = static_cast<int32>(GetLE32(P + 34)); St.bLoaded = true;
			GensCalcMember(St);
			if (Sub == 0x02)
			{
				LastGensResult = FString::Printf(TEXT("gens member ok name=%s family=%d rank=%d contribution=%d symbol=%d next=%d"), *Name, St.Family, St.Rank, St.Contribution, St.Symbol, St.NextContribution);
				if (Sess && Sess->bGensMemberPending) { Sess->bGensMemberPending = false; SendGensMemberPacket(*Sess, St); }
				if (Sess && Sess->PendingStewardClass != 0)
				{
					const int32 PendingClass = Sess->PendingStewardClass;
					Sess->PendingStewardClass = 0;
					SendQuestWorldNpcTalk(*Sess, PendingClass, GensStewardContribution(PendingClass, St));
				}
			}
			else
			{
				++CounterGensUpdates;
				LastGensResult = FString::Printf(TEXT("gens update ok name=%s family=%d rank=%d contribution=%d symbol=%d next=%d"), *Name, St.Family, St.Rank, St.Contribution, St.Symbol, St.NextContribution);
			}
			if (St.Family > 0) { BroadcastGensViewport(Name, St); }
		}
		else
		{
			LastGensResult = FString::Printf(TEXT("gens %s fail name=%s result=%d"), Sub == 0x02 ? TEXT("member") : TEXT("update"), *Name, static_cast<int32>(Result));
			if (Sub == 0x02)
			{
				// personagem ainda sem registro Gens no DataServer: estado zerado valido (evita pendencia infinita no 0x0B)
				St.Family = 0; St.Rank = 0; St.Contribution = 0; St.Symbol = 0; St.NextContribution = 0; St.bLoaded = true;
				if (Sess && Sess->bGensMemberPending) { Sess->bGensMemberPending = false; SendGensMemberPacket(*Sess, St); }
				if (Sess && Sess->PendingStewardClass != 0)
				{
					const int32 PendingClass = Sess->PendingStewardClass;
					Sess->PendingStewardClass = 0;
					SendQuestWorldNpcTalk(*Sess, PendingClass, GensStewardContribution(PendingClass, St));
				}
			}
		}
		return;
	}
	if (Sub == 0x04 && Size >= 38)
	{
		const uint8 Result = P[28];
		if (!Sess) { return; }
		auto SendReward = [this, Sess](uint8 Res) { TArray<uint8> R; R.SetNumZeroed(5); R[0] = 0xC1; R[1] = 5; R[2] = 0xF8; R[3] = 0x0A; R[4] = Res; SendPlainOrC4(*Sess, R); };
		int32 Rank = static_cast<int32>(GetLE32(P + 30));
		int32 RewardStatus = static_cast<int32>(GetLE32(P + 34));
		if (Result != 0)
		{
			// UE-CP-097: sem linha em Gens_Reward ainda = elegivel com o rank atual (status 0); original retornava result=2 aguardando settlement externo
			if (St.Family == 0 || St.Rank <= 0) { SendReward(2); LastGensResult = FString::Printf(TEXT("gens reward fail name=%s reason=ds_result_sem_registro_sem_rank"), *Name); return; }
			Rank = St.Rank; RewardStatus = 0;
		}
		if (RewardStatus != 0) { SendReward(4); LastGensResult = FString::Printf(TEXT("gens reward already name=%s rank=%d status=%d"), *Name, Rank, RewardStatus); return; }
		const int32 Symbol = GensRewardSymbol(Rank);
		const int32 Amount = GensRewardAmount(Symbol);
		const int32 ItemId = GensRewardItemId(Symbol);
		if (Symbol <= 0 || Amount <= 0) { SendReward(2); LastGensResult = FString::Printf(TEXT("gens reward fail name=%s rank=%d reason=rank_sem_reward"), *Name, Rank); return; }
		// UE-CP-098: entrega real dos itens (original DGGensSystemRewardRecv -> GetInventoryEmptySlotCount + GDCreateItemSend)
		int32 Delivered = 0;
		int32 FreeSlots = -1;
		if (bGensRewardDeliverItems)
		{
			FAccountRecord* Acc = CurrentAccount(*Sess);
			FCharRecord* CharRec = nullptr;
			if (Acc)
			{
				for (FCharRecord& C : Acc->Characters) { if (C.Name.Equals(Name, ESearchCase::IgnoreCase)) { CharRec = &C; break; } }
			}
			if (!CharRec)
			{
				SendReward(2);
				LastGensResult = FString::Printf(TEXT("gens reward fail name=%s rank=%d symbol=%d itemId=%d reason=personagem_nao_encontrado"), *Name, Rank, Symbol, ItemId);
				return;
			}
			CharRec->EnsureInventory();
			FreeSlots = CountFreeInventorySlots(*CharRec);
			if (FreeSlots < Amount)
			{
				// original: GetInventoryEmptySlotCount < RewardAmountTable[symbol] -> result=3 (inventario cheio)
				SendReward(3);
				++CounterGensRewardFull;
				LastGensResult = FString::Printf(TEXT("gens reward fail name=%s family=%d rank=%d symbol=%d amount=%d itemId=%d reason=inventario_cheio free=%d need=%d"), *Name, St.Family, Rank, Symbol, Amount, ItemId, FreeSlots, Amount);
				return;
			}
			FAoaItemEnhancement Enh;
			for (int32 S = 12; S < 249 && Delivered < Amount; ++S)
			{
				uint8* Rec = CharRec->Inventory.GetData() + S * 16;
				if (!AoaItemRow::IsEmpty(Rec)) { continue; }
				AoaItemRow::Encode(Rec, ItemId, 1, Enh);
				++Delivered;
			}
		}
		St.RewardStatus = 1; St.RewardRank = Rank;
		// ordem original: itens chegam ao cliente primeiro (aqui F3 0x31 reenvia o inventario), depois o resultado 0
		if (Sess && Delivered > 0) { HandleCharacterItems(*Sess); }
		SendReward(0);
		SendDataGensPacket(0x30, Account, Name, St.Family, Rank, -1, 1);
		++CounterGensRewardsGranted;
		if (Delivered > 0)
		{
			CounterGensRewardItems += Delivered;
			SaveAccounts(); // grava inventory_hex em gameserver_accounts.json + espelha no DataServer (C2 30)
		}
		LastGensResult = FString::Printf(TEXT("gens reward ok name=%s family=%d rank=%d symbol=%d amount=%d itemId=%d delivered=%d free=%d deliver_enabled=%d status=1"), *Name, St.Family, Rank, Symbol, Amount, ItemId, Delivered, FreeSlots, bGensRewardDeliverItems ? 1 : 0);
		return;
	}
}

FString UAoaGameServerSubsystem::GetGensSummary() const
{
	FString Out = FString::Printf(TEXT("gens enabled=%d members=%d | "), bGensEnabled ? 1 : 0, GensByChar.Num());
	for (const TPair<FString, FGensCharState>& Pair : GensByChar)
	{
		const FGensCharState& S = Pair.Value;
		if (!S.bLoaded && S.Family == 0 && S.Contribution == 0) { continue; }
		Out += FString::Printf(TEXT("[%s fam=%d rank=%d contrib=%d symbol=%d next=%d reward=%d/%d] "), *Pair.Key, S.Family, S.Rank, S.Contribution, S.Symbol, S.NextContribution, S.RewardStatus, S.RewardRank);
	}
	return Out;
}

FString UAoaGameServerSubsystem::GetGensMemberSummary(const FString& Name) const
{
	const FGensCharState* S = GensByChar.Find(Name.ToLower());
	if (!S) { return FString::Printf(TEXT("gens name=%s nao_encontrado"), *Name); }
	return FString::Printf(TEXT("gens name=%s loaded=%d family=%d rank=%d contribution=%d symbol=%d next=%d rewardRank=%d rewardStatus=%d"), *Name, S->bLoaded ? 1 : 0, S->Family, S->Rank, S->Contribution, S->Symbol, S->NextContribution, S->RewardRank, S->RewardStatus);
}

FString UAoaGameServerSubsystem::AwardGensKill(const FString& KillerName, const FString& VictimName)
{
	if (!bGensEnabled) { return TEXT("genskill=0 reason=gens_disabled"); }
	if (KillerName.IsEmpty() || VictimName.IsEmpty() || KillerName.Equals(VictimName, ESearchCase::IgnoreCase)) { return TEXT("genskill=0 reason=params"); }
	FGensCharState* KillerState = GensByChar.Find(KillerName.ToLower());
	FGensCharState* VictimState = GensByChar.Find(VictimName.ToLower());
	if (!KillerState || !VictimState) { return TEXT("genskill=0 reason=sem_estado"); }
	if (KillerState->Family == 0 || VictimState->Family == 0) { return TEXT("genskill=0 reason=sem_familia"); }
	if (KillerState->Family == VictimState->Family) { return TEXT("genskill=0 reason=mesma_familia"); }
	FString KillerAcc, VictimAcc;
	const FCharRecord* KC = FindCharRecordByName(KillerName, &KillerAcc);
	const FCharRecord* VC = FindCharRecordByName(VictimName, &VictimAcc);
	if (!KC || !VC) { return TEXT("genskill=0 reason=char_nao_encontrado"); }
	if (bGensRequireBattleMap && GensBattleMaps.Num() > 0)
	{
		if (!GensBattleMaps.Contains(KC->Map) || !GensBattleMaps.Contains(VC->Map)) { return TEXT("genskill=0 reason=fora_do_mapa_de_batalha"); }
	}
	// UE-CP-111: flood time original (GensSystem.cpp VerifyGensVictimList) - mesmo par killer/vitima dentro do intervalo nao pontua
	if (GensContributionFloodTime > 0)
	{
		const FString FloodKey = KillerName.ToLower() + TEXT("|") + VictimName.ToLower();
		const double Now = FPlatformTime::Seconds();
		if (const double* Last = GensFloodKillTimes.Find(FloodKey))
		{
			if ((Now - *Last) < static_cast<double>(GensContributionFloodTime))
			{
				++CounterGensFloodBlocked;
				LastGensResult = FString::Printf(TEXT("genskill=0 reason=flood_time killer=%s victim=%s elapsed=%.2fs flood=%ds"), *KillerName, *VictimName, Now - *Last, GensContributionFloodTime);
				return LastGensResult;
			}
		}
		GensFloodKillTimes.Add(FloodKey, Now);
	}
	const int32 KillerLevel = FMath::Max(1, KC->Level);
	const int32 VictimLevel = FMath::Max(1, VC->Level);
	int32 ContributionIncrease = GensKillerIncrease;
	int32 ContributionDecrease = GensVictimDecrease;
	// original UserDieProc: lpTarget = killer (recebe +Increase), lpObj = vitima (perde -Decrease)
	if (KillerLevel >= VictimLevel)
	{
		const int32 Bucket = ((KillerLevel - VictimLevel) - 1) / 10;
		if (Bucket <= 0) {}
		else if (Bucket == 1 || Bucket == 2) { ContributionIncrease -= 2; }
		else if (Bucket == 3 || Bucket == 4) { ContributionIncrease -= 3; ContributionDecrease -= 1; }
		else { ContributionIncrease -= 4; ContributionDecrease -= 2; }
	}
	else
	{
		const int32 Bucket = ((VictimLevel - KillerLevel) - 1) / 10;
		if (Bucket <= 0) {}
		else if (Bucket >= 1 && Bucket <= 4) { ContributionIncrease += 1; }
		else { ContributionIncrease += 2; }
	}
	if (KillerState->Symbol >= VictimState->Symbol)
	{
		const int32 Diff = KillerState->Symbol - VictimState->Symbol;
		const bool bHigh = KillerState->Symbol >= 9;
		if (Diff == 1) { ContributionIncrease += bHigh ? 1 : 3; }
		else if (Diff == 2) { ContributionIncrease += bHigh ? 2 : 4; }
		else if (Diff >= 3) { ContributionIncrease += bHigh ? 3 : 5; }
	}
	ContributionDecrease = FMath::Clamp(ContributionDecrease, GensVictimMin, GensVictimMax);
	ContributionDecrease = FMath::Min(ContributionDecrease, FMath::Max(0, VictimState->Contribution));
	VictimState->Contribution = FMath::Max(0, VictimState->Contribution - ContributionDecrease);
	ContributionIncrease = FMath::Clamp(ContributionIncrease, GensKillerMin, GensKillerMax);
	KillerState->Contribution += FMath::Max(0, ContributionIncrease);
	GensCalcMember(*KillerState);
	GensCalcMember(*VictimState);
	SendDataGensPacket(0x03, KillerAcc, KC->Name, KillerState->Family, KillerState->Rank, KillerState->Contribution);
	SendDataGensPacket(0x03, VictimAcc, VC->Name, VictimState->Family, VictimState->Rank, VictimState->Contribution);
	BroadcastGensViewport(KC->Name, *KillerState);
	BroadcastGensViewport(VC->Name, *VictimState);
	++CounterGensKills;
	LastGensResult = FString::Printf(TEXT("genskill=1 killer=%s family=%d contrib=%d(+%d) symbol=%d | victim=%s family=%d contrib=%d(-%d) symbol=%d"),
		*KillerName, KillerState->Family, KillerState->Contribution, ContributionIncrease, KillerState->Symbol,
		*VictimName, VictimState->Family, VictimState->Contribution, ContributionDecrease, VictimState->Symbol);
	return LastGensResult;
}

// ================================================================ UE-CP-101: PK / duelo / area segura (original User.cpp gObjPlayerKiller/gObjPKDownCheckTime, PKZone.cpp, Duel.cpp)

bool UAoaGameServerSubsystem::PkInZone(int32 ZoneType, int32 Map, int32 X, int32 Y) const
{
	for (const FPkZone& Z : PkSafeZones)
	{
		if (Z.Type != ZoneType || Z.Map != Map) { continue; }
		if (X >= Z.StartX && Y >= Z.StartY && X <= Z.EndX && Y <= Z.EndY) { return true; }
	}
	return false;
}

void UAoaGameServerSubsystem::SendPkLevel(FClientSession& Session, int32 Level)
{
	// GCPKLevelSend original (PMSG_PK_LEVEL_SEND): C1 07 F3 08 | index[2]@4 | PKLevel@6
	TArray<uint8> R; R.SetNumZeroed(7);
	R[0] = 0xC1; R[1] = 7; R[2] = 0xF3; R[3] = 0x08;
	PutLE16(R, 4, static_cast<uint16>(Session.GuildIndex & 0xFFFF));
	R[6] = static_cast<uint8>(FMath::Clamp(Level, 0, 255));
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::PkApplyTimeToChar(FCharRecord& C, int32 Delta, FClientSession* Sess)
{
	// replica de gObjPKDownCheckTime(LPOBJ lpObj, int TargetLevel) - User.cpp:2401
	if (!bPkEnabled || Delta <= 0) { return; }
	if (C.PKLevel == 3) { return; }
	++CounterPkTimeTicks;
	C.PKTime += Delta;
	if (C.PKLevel < 3)
	{
		if (C.PKTime > PkDownTime1)
		{
			if (C.PKCount < 100) { ++C.PKCount; }
			++C.PKLevel;
			C.PKTime = 0;
			++CounterPkLevelUps;
			if (Sess) { SendPkLevel(*Sess, C.PKLevel); }
			SaveAccounts();
		}
	}
	else
	{
		if (C.PKTime > PkDownTime2)
		{
			if (C.PKCount > 0) { --C.PKCount; }
			if (C.PKCount == 0) { C.PKLevel = 3; }
			else if (C.PKCount == 1) { C.PKLevel = 4; }
			else if (C.PKCount == 2) { C.PKLevel = 5; }
			C.PKTime = 0;
			++CounterPkLevelUps;
			if (Sess) { SendPkLevel(*Sess, C.PKLevel); }
			SaveAccounts();
		}
	}
}

void UAoaGameServerSubsystem::PkTick(float DeltaTime)
{
	PkTickAccum += DeltaTime;
	const double Now = FPlatformTime::Seconds();
	// timeouts de duelo (CheckDuelUser original: 30 s convite / 60 s duelo ativo)
	if (bDuelEnabled)
	{
		for (FClientSession& S : Sessions)
		{
			if (S.State != 2) { continue; }
			if (S.DuelUserReserved >= 0 && (Now - S.DuelTickCount) > DuelRequestTimeout)
			{
				FClientSession* Other = FindSessionByGuildIndex(S.DuelUserReserved);
				if (Other) { ResetDuelState(*Other); SendDuelStart(*Other, 0, &S); }
				ResetDuelState(S);
				++CounterDuelEnds;
				LastDuelResult = TEXT("duel timeout (convite)");
			}
			if (S.DuelUserRequested >= 0 && (Now - S.DuelTickCount) > DuelRequestTimeout)
			{
				FClientSession* Other = FindSessionByGuildIndex(S.DuelUserRequested);
				if (Other) { ResetDuelState(*Other); SendDuelStart(*Other, 0, &S); }
				ResetDuelState(S);
				++CounterDuelEnds;
				LastDuelResult = TEXT("duel timeout (convite pendente)");
			}
			if (S.DuelUser >= 0 && (Now - S.DuelTickCount) > DuelTimeout)
			{
				FClientSession* Other = FindSessionByGuildIndex(S.DuelUser);
				if (Other) { ResetDuelState(*Other); SendDuelEnd(*Other, 0); }
				ResetDuelState(S);
				SendDuelEnd(S, 0);
				++CounterDuelEnds;
				LastDuelResult = TEXT("duel timeout (duelo ativo)");
			}
		}
	}
	if (!bPkEnabled) { return; }
	if (PkTickAccum < PkTickSeconds) { return; }
	PkTickAccum = 0.0;
	// gObjPKDownCheckTime(lpObj,1) para cada usuario online (User.cpp:3670)
	for (FClientSession& S : Sessions)
	{
		if (S.State != 2) { continue; }
		FAccountRecord* Acc = CurrentAccount(S);
		if (!Acc) { continue; }
		for (FCharRecord& C : Acc->Characters)
		{
			if (C.Slot == S.SelectedSlot) { PkApplyTimeToChar(C, 1, &S); break; }
		}
	}
}

FString UAoaGameServerSubsystem::PkAddTime(const FString& Name, int32 DeltaSeconds)
{
	FCharRecord* C = FindMutableCharRecord(Name);
	if (!C) { return FString::Printf(TEXT("pktick=0 reason=char_nao_encontrado name=%s"), *Name); }
	if (!bPkEnabled) { return TEXT("pktick=0 reason=pk_desabilitado"); }
	FClientSession* Sess = FindSessionByCharName(C->Name);
	PkApplyTimeToChar(*C, DeltaSeconds, Sess);
	LastPvpRuleResult = FString::Printf(TEXT("pktick name=%s delta=%d -> pkCount=%d pkLevel=%d pkTime=%d"), *C->Name, DeltaSeconds, C->PKCount, C->PKLevel, C->PKTime);
	return LastPvpRuleResult;
}

FString UAoaGameServerSubsystem::SetCharLevel(const FString& AccountName, int32 Slot, int32 NewLevel)
{
	FAccountRecord* Acc = nullptr;
	for (FAccountRecord& A : Accounts) { if (A.Account.Equals(AccountName, ESearchCase::IgnoreCase)) { Acc = &A; break; } }
	if (!Acc) { return FString::Printf(TEXT("setlevel=0 reason=conta_nao_encontrada account=%s"), *AccountName); }
	for (FCharRecord& C : Acc->Characters)
	{
		if (C.Slot == Slot)
		{
			C.Level = FMath::Clamp(NewLevel, 1, 1000);
			SaveAccounts();
			return FString::Printf(TEXT("setlevel=1 account=%s slot=%d name=%s level=%d"), *Acc->Account, Slot, *C.Name, C.Level);
		}
	}
	return FString::Printf(TEXT("setlevel=0 reason=char_nao_encontrado account=%s slot=%d"), *AccountName, Slot);
}

FString UAoaGameServerSubsystem::ApplyPvpKill(const FString& KillerName, const FString& VictimName, int32 Map, int32 X, int32 Y)
{
	// replica de gObjPlayerKiller (User.cpp:2512) + regras de ataque PvP (Attack.cpp CheckValidTarget / PKZone.cpp)
	if (KillerName.IsEmpty() || VictimName.IsEmpty() || KillerName.Equals(VictimName, ESearchCase::IgnoreCase))
	{ LastPvpRuleResult = TEXT("pvp pk=0 reason=params"); return LastPvpRuleResult; }
	FCharRecord* K = FindMutableCharRecord(KillerName);
	FCharRecord* V = FindMutableCharRecord(VictimName);
	if (!K || !V) { LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=char_nao_encontrado killer=%s victim=%s"), *KillerName, *VictimName); return LastPvpRuleResult; }
	FClientSession* KS = FindSessionByCharName(K->Name);
	FClientSession* VS = FindSessionByCharName(V->Name);
	const int32 UseMap = Map >= 0 ? Map : K->Map;
	const int32 UseX = X >= 0 ? X : K->X;
	const int32 UseY = Y >= 0 ? Y : K->Y;

	// 1) duelo ativo: CheckDuel -> UserDieProc (killer pontua) e CheckDuelScore (vitoria) - nao altera PK
	if (bDuelEnabled && KS && VS && KS->DuelUser >= 0 && KS->DuelUser == VS->GuildIndex && VS->DuelUser == KS->GuildIndex)
	{
		++KS->DuelScore;
		SendDuelScore(*KS, *VS);
		LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=duelo killer=%s victim=%s duelScore=%d/%d"), *K->Name, *V->Name, KS->DuelScore, VS->DuelScore);
		if (KS->DuelScore >= DuelFightCount)
		{
			ResetDuelState(*KS);
			SendDuelEnd(*KS, 0);
			SendDuelWin(*KS, K->Name, V->Name);
			ResetDuelState(*VS);
			SendDuelEnd(*VS, 0);
			SendDuelWin(*VS, K->Name, V->Name);
			FAccountRecord* KAcc = nullptr; FCharRecord* KRec = FindMutableCharRecord(K->Name, &KAcc);
			FAccountRecord* VAcc = nullptr; FCharRecord* VRec = FindMutableCharRecord(V->Name, &VAcc);
			if (KAcc && KRec) { SendRankingDuelSave(*KAcc, *KRec, 1, 0); }
			if (VAcc && VRec) { SendRankingDuelSave(*VAcc, *VRec, 0, 1); }
			++CounterDuelWins;
			LastDuelResult = FString::Printf(TEXT("duel win winner=%s loser=%s fightCount=%d"), *K->Name, *V->Name, DuelFightCount);
			LastPvpRuleResult += TEXT(" | duel=win");
		}
		return LastPvpRuleResult;
	}
	if (!bPkEnabled) { ++CounterPvPExempt; LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=pk_desabilitado killer=%s victim=%s"), *K->Name, *V->Name); return LastPvpRuleResult; }
	// 2) regras de ataque PvP originais (Attack.cpp CheckValidTarget / PKZone.cpp)
	if (K->Level <= PkMinLevel || V->Level <= PkMinLevel)
	{ ++CounterPvPExempt; LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=nivel_minimo killer=%d victim=%d min=%d"), K->Level, V->Level, PkMinLevel); return LastPvpRuleResult; }
	if (PkNonPkMaps.Contains(UseMap))
	{ ++CounterPvPExempt; LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=mapa_non_pk map=%d"), UseMap); return LastPvpRuleResult; }
	if (PkInZone(1, UseMap, UseX, UseY))
	{ ++CounterPvPExempt; LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=area_segura map=%d x=%d y=%d"), UseMap, UseX, UseY); return LastPvpRuleResult; }
	if (PkNonOutlawMaps.Contains(UseMap) || PkInZone(2, UseMap, UseX, UseY))
	{ ++CounterPvPExempt; LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=zona_sem_outlaw map=%d x=%d y=%d"), UseMap, UseX, UseY); return LastPvpRuleResult; }
	// guerra de guilda ativa entre as guildas (gObjTargetGuildWarCheck) e Gens (CheckGens em mapa de batalha): isentos de PK
	{
		const FAoaGuildRecordWire* KG = GuildByChar.Find(K->Name.ToLower());
		const FAoaGuildRecordWire* VG = GuildByChar.Find(V->Name.ToLower());
		if (KG && VG && KG->WarState == 2 && VG->WarState == 2 && KG->RivalGuild.Equals(VG->GuildName, ESearchCase::IgnoreCase) && VG->RivalGuild.Equals(KG->GuildName, ESearchCase::IgnoreCase))
		{ ++CounterPvPExempt; LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=guerra_guilda killer=%s victim=%s"), *K->Name, *V->Name); return LastPvpRuleResult; }
		if (GensBattleMaps.Num() > 0 && GensBattleMaps.Contains(UseMap))
		{
			const FGensCharState* GK = GensByChar.Find(K->Name.ToLower());
			const FGensCharState* GV = GensByChar.Find(V->Name.ToLower());
			if (GK && GV && GK->Family != 0 && GV->Family != 0 && GK->Family != GV->Family)
			{ ++CounterPvPExempt; LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=gens_batalha killer=%s victim=%s"), *K->Name, *V->Name); return LastPvpRuleResult; }
		}
	}
	// 3) gObjPlayerKiller (User.cpp:2512): PKCount -> PKLevel (literal)
	if (K->PKLevel > 3)
	{
		if (V->PKLevel > 4) { LastPvpRuleResult = FString::Printf(TEXT("pvp pk=0 reason=vitima_outlaw killer=%s pkCount=%d pkLevel=%d"), *K->Name, K->PKCount, K->PKLevel); return LastPvpRuleResult; }
		if (K->PKCount < 100) { ++K->PKCount; }
	}
	else
	{
		if (V->PKLevel < 5) { K->PKCount = 1; }
		else if (K->PKCount > -3) { --K->PKCount; }
	}
	if (K->PKCount <= -3) { K->PKLevel = 1; }
	else if (K->PKCount == 0) { K->PKLevel = 3; }
	else if (K->PKCount == 1) { K->PKLevel = 4; }
	else if (K->PKCount == 2) { K->PKLevel = 5; }
	else if (K->PKCount >= 3) { K->PKLevel = 6; }
	K->PKTime = 0;
	++CounterPvpKillsProcessed;
	if (KS) { SendPkLevel(*KS, K->PKLevel); }
	SaveAccounts();
	LastPvpRuleResult = FString::Printf(TEXT("pvp pk=1 killer=%s pkCount=%d pkLevel=%d pkTime=0 | victim=%s pkCount=%d pkLevel=%d map=%d x=%d y=%d"), *K->Name, K->PKCount, K->PKLevel, *V->Name, V->PKCount, V->PKLevel, UseMap, UseX, UseY);
	return LastPvpRuleResult;
}

bool UAoaGameServerSubsystem::DuelActiveBetween(const FString& A, const FString& B) const
{
	const FClientSession* SA = nullptr;
	const FClientSession* SB = nullptr;
	for (const FClientSession& S : Sessions)
	{
		if (S.State != 2) { continue; }
		const FString N = SessionCharName(S);
		if (N.Equals(A, ESearchCase::IgnoreCase)) { SA = &S; }
		else if (N.Equals(B, ESearchCase::IgnoreCase)) { SB = &S; }
	}
	return SA && SB && SA->DuelUser >= 0 && SA->DuelUser == SB->GuildIndex && SB->DuelUser == SA->GuildIndex;
}

void UAoaGameServerSubsystem::ResetDuelState(FClientSession& Session)
{
	Session.DuelUserReserved = -1;
	Session.DuelUserRequested = -1;
	Session.DuelUser = -1;
	Session.DuelScore = 0;
	Session.DuelTickCount = 0.0;
}

void UAoaGameServerSubsystem::SendDuelStart(FClientSession& Session, int32 Result, const FClientSession* Other)
{
	// PMSG_DUEL_START_SEND original (C1 AA 01, 17 B): result@4 (original: result==0 -> 0x0F, senao 0), index[2]@5, name[10]@7
	TArray<uint8> R; R.SetNumZeroed(17);
	R[0] = 0xC1; R[1] = 17; R[2] = 0xAA; R[3] = 0x01;
	R[4] = (Result == 0) ? 0x0F : 0x00;
	if (Other)
	{
		PutLE16(R, 5, static_cast<uint16>(Other->GuildIndex & 0xFFFF));
		AoaGuildWire::WriteFixed(R, 7, 10, SessionCharName(*Other));
	}
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendDuelOk(FClientSession& Session, const FClientSession* Requester)
{
	// PMSG_DUEL_OK_SEND original (C1 AA 02, 16 B): index[2]@4 (requisitante), name[10]@6
	TArray<uint8> R; R.SetNumZeroed(16);
	R[0] = 0xC1; R[1] = 16; R[2] = 0xAA; R[3] = 0x02;
	if (Requester)
	{
		PutLE16(R, 4, static_cast<uint16>(Requester->GuildIndex & 0xFFFF));
		AoaGuildWire::WriteFixed(R, 6, 10, SessionCharName(*Requester));
	}
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendDuelEnd(FClientSession& Session, int32 Result)
{
	// PMSG_DUEL_END_SEND original (C1 AA 03, 5 B): result@4
	TArray<uint8> R; R.SetNumZeroed(5);
	R[0] = 0xC1; R[1] = 5; R[2] = 0xAA; R[3] = 0x03;
	R[4] = static_cast<uint8>(FMath::Clamp(Result, 0, 255));
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendDuelScore(FClientSession& Session, const FClientSession& Other)
{
	// PMSG_DUEL_SCORE_SEND original (C1 AA 04, 10 B): index1[2]@4, index2[2]@6, score[0]@8, score[1]@9 (enviado aos dois)
	TArray<uint8> R; R.SetNumZeroed(10);
	R[0] = 0xC1; R[1] = 10; R[2] = 0xAA; R[3] = 0x04;
	PutLE16(R, 4, static_cast<uint16>(Session.GuildIndex & 0xFFFF));
	PutLE16(R, 6, static_cast<uint16>(Other.GuildIndex & 0xFFFF));
	R[8] = static_cast<uint8>(FMath::Clamp(Session.DuelScore, 0, 255));
	R[9] = static_cast<uint8>(FMath::Clamp(Other.DuelScore, 0, 255));
	SendPlainOrC4(Session, R);
	if (FClientSession* O = FindSessionByGuildIndex(Other.GuildIndex)) { SendPlainOrC4(*O, R); }
}

void UAoaGameServerSubsystem::SendDuelWin(FClientSession& Session, const FString& WinnerName, const FString& LoserName)
{
	// PMSG_DUEL_WIN_SEND original (C1 AA 0C, 24 B): WinnerName[10]@4, LoserName[10]@14
	TArray<uint8> R; R.SetNumZeroed(24);
	R[0] = 0xC1; R[1] = 24; R[2] = 0xAA; R[3] = 0x0C;
	AoaGuildWire::WriteFixed(R, 4, 10, WinnerName);
	AoaGuildWire::WriteFixed(R, 14, 10, LoserName);
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendRankingDuelSave(const FAccountRecord& Acc, const FCharRecord& C, int32 WinScore, int32 LoseScore)
{
	// SDHP_RANKING_DUEL_SAVE_SEND original (C1 24 3C): index@4, account[11]@6, name[11]@17, WinScore@28, LoseScore@32
	TArray<uint8> R; R.SetNumZeroed(36);
	R[0] = 0xC1; R[1] = 36; R[2] = 0x3C; R[3] = 0x00;
	PutLE16(R, 4, 1);
	AoaGuildWire::WriteFixed(R, 6, 11, Acc.Account);
	AoaGuildWire::WriteFixed(R, 17, 11, C.Name);
	PutLE32(R, 28, static_cast<uint32>(FMath::Max(0, WinScore)));
	PutLE32(R, 32, static_cast<uint32>(FMath::Max(0, LoseScore)));
	if (SendToDataServer(R)) { ++CounterDuelRankSaves; }
}

void UAoaGameServerSubsystem::HandleDuel(FClientSession& Session, const uint8* P, int32 Size, uint8 Sub)
{
	// cliente original C1 AA: 01 start (index[2]@4, name[10]@6), 02 ok (flag@4, index[2]@5, name[10]@7), 03 end, 07 watch, 09 button
	if (Session.State != 2 || !bDuelEnabled) { return; }
	const double Now = FPlatformTime::Seconds();
	if (Sub == 0x01 && Size >= 16)
	{
		const int32 TargetIdx = static_cast<int32>(GetLE16(P + 4));
		const FString Name = ReadFixedString(P + 6, 10);
		FClientSession* Target = FindSessionByGuildIndex(TargetIdx);
		const FString MyName = SessionCharName(Session);
		if (!Target || Target == &Session) { LastDuelResult = TEXT("duel start fail reason=alvo_invalido"); return; }
		const FString TargetName = SessionCharName(*Target);
		if (Session.DuelUserReserved >= 0 || Session.DuelUserRequested >= 0 || Session.DuelUser >= 0) { LastDuelResult = TEXT("duel start fail reason=ja_em_duelo"); return; }
		if (Target->DuelUserReserved >= 0 || Target->DuelUserRequested >= 0 || Target->DuelUser >= 0) { LastDuelResult = TEXT("duel start fail reason=alvo_ocupado"); return; }
		if (!TargetName.Equals(Name, ESearchCase::IgnoreCase) && !TargetName.StartsWith(Name, ESearchCase::IgnoreCase)) { LastDuelResult = FString::Printf(TEXT("duel start fail reason=nome (esperado=%s recebido=%s)"), *TargetName, *Name); return; }
		Session.DuelUserReserved = Target->GuildIndex; Session.DuelUserRequested = -1; Session.DuelScore = 0; Session.DuelUser = -1; Session.DuelTickCount = Now;
		Target->DuelUserReserved = -1; Target->DuelUserRequested = Session.GuildIndex; Target->DuelScore = 0; Target->DuelUser = -1; Target->DuelTickCount = Now;
		SendDuelOk(*Target, &Session);
		++CounterDuelStarts;
		LastDuelResult = FString::Printf(TEXT("duel start ok %s -> %s"), *MyName, *TargetName);
		return;
	}
	if (Sub == 0x02 && Size >= 17)
	{
		const int32 Flag = P[4];
		const int32 TargetIdx = static_cast<int32>(GetLE16(P + 5));
		const FString Name = ReadFixedString(P + 7, 10);
		FClientSession* Target = FindSessionByGuildIndex(TargetIdx);
		if (!Target) { LastDuelResult = TEXT("duel ok fail reason=alvo_invalido"); return; }
		auto Fail = [this, &Session, Target]()
		{
			ResetDuelState(Session);
			ResetDuelState(*Target);
			SendDuelStart(*Target, 0, &Session);
		};
		if (Flag == 0) { Fail(); ++CounterDuelRejects; LastDuelResult = FString::Printf(TEXT("duel rejected by %s"), *SessionCharName(Session)); return; }
		if (Session.DuelUserReserved >= 0 || Session.DuelUser >= 0) { Fail(); return; }
		if (Target->DuelUserRequested >= 0 || Target->DuelUser >= 0) { Fail(); return; }
		if (Target->DuelUserReserved != Session.GuildIndex) { Fail(); return; }
		const FString TargetName = SessionCharName(*Target);
		if (!TargetName.Equals(Name, ESearchCase::IgnoreCase) && !TargetName.StartsWith(Name, ESearchCase::IgnoreCase)) { Fail(); return; }
		Session.DuelUserReserved = -1; Session.DuelUserRequested = -1; Session.DuelScore = 0; Session.DuelUser = Target->GuildIndex; Session.DuelTickCount = Now;
		Target->DuelUserReserved = -1; Target->DuelUserRequested = -1; Target->DuelScore = 0; Target->DuelUser = Session.GuildIndex; Target->DuelTickCount = Now;
		SendDuelStart(Session, 1, Target);
		SendDuelStart(*Target, 1, &Session);
		SendDuelScore(Session, *Target);
		++CounterDuelAccepts;
		LastDuelResult = FString::Printf(TEXT("duel accepted %s <-> %s fightCount=%d"), *TargetName, *SessionCharName(Session), DuelFightCount);
		return;
	}
	if (Sub == 0x03)
	{
		if (Session.DuelUserReserved >= 0)
		{
			FClientSession* Other = FindSessionByGuildIndex(Session.DuelUserReserved);
			if (Other) { ResetDuelState(*Other); SendDuelStart(*Other, 0, &Session); }
			ResetDuelState(Session);
			++CounterDuelEnds;
			LastDuelResult = TEXT("duel end (convite cancelado)");
			return;
		}
		if (Session.DuelUserRequested >= 0)
		{
			FClientSession* Other = FindSessionByGuildIndex(Session.DuelUserRequested);
			if (Other) { ResetDuelState(*Other); SendDuelStart(*Other, 0, &Session); }
			ResetDuelState(Session);
			++CounterDuelEnds;
			LastDuelResult = TEXT("duel end (convite recusado/cancelado)");
			return;
		}
		if (Session.DuelUser >= 0)
		{
			FClientSession* Other = FindSessionByGuildIndex(Session.DuelUser);
			if (Other) { ResetDuelState(*Other); SendDuelEnd(*Other, 0); }
			ResetDuelState(Session);
			SendDuelEnd(Session, 0);
			++CounterDuelEnds;
			LastDuelResult = TEXT("duel end (encerrado)");
			return;
		}
		LastDuelResult = TEXT("duel end ignorado (sem duelo)");
		return;
	}
	LastDuelResult = FString::Printf(TEXT("duel sub=0x%02x nao implementado (watch/button de arena)"), static_cast<int32>(Sub));
}

FString UAoaGameServerSubsystem::GetPkSummary(const FString& Name) const
{
	if (!Name.IsEmpty())
	{
		const FCharRecord* C = FindCharRecordByName(Name);
		if (!C) { return FString::Printf(TEXT("pk name=%s nao_encontrado"), *Name); }
		const bool bWarpBlocked = !bPkLimitFree && C->PKLevel >= 5;
		return FString::Printf(TEXT("pk name=%s pkCount=%d pkLevel=%d pkTime=%d warpBlocked=%d enabled=%d limitFree=%d minLevel=%d down1=%d down2=%d"), *C->Name, C->PKCount, C->PKLevel, C->PKTime, bWarpBlocked ? 1 : 0, bPkEnabled ? 1 : 0, bPkLimitFree ? 1 : 0, PkMinLevel, PkDownTime1, PkDownTime2);
	}
	FString Out = FString::Printf(TEXT("pk enabled=%d minLevel=%d limitFree=%d down1=%d down2=%d tick=%.1fs nonPkMaps=%d nonOutlawMaps=%d safeZones=%d | "), bPkEnabled ? 1 : 0, PkMinLevel, bPkLimitFree ? 1 : 0, PkDownTime1, PkDownTime2, PkTickSeconds, PkNonPkMaps.Num(), PkNonOutlawMaps.Num(), PkSafeZones.Num());
	for (const FAccountRecord& A : Accounts)
	{
		for (const FCharRecord& C : A.Characters) { Out += FString::Printf(TEXT("[%s pkCount=%d pkLevel=%d pkTime=%d] "), *C.Name, C.PKCount, C.PKLevel, C.PKTime); }
	}
	return Out;
}

FString UAoaGameServerSubsystem::GetDuelSummary() const
{
	FString Out = FString::Printf(TEXT("duel enabled=%d fightCount=%d reqTimeout=%.0fs timeout=%.0fs | "), bDuelEnabled ? 1 : 0, DuelFightCount, DuelRequestTimeout, DuelTimeout);
	for (const FClientSession& S : Sessions)
	{
		if (S.State != 2) { continue; }
		Out += FString::Printf(TEXT("[%s reserved=%d requested=%d duel=%d score=%d] "), *SessionCharName(S), S.DuelUserReserved, S.DuelUserRequested, S.DuelUser, S.DuelScore);
	}
	return Out;
}

// ================================================================ UE-CP-109: bloqueio de dano PvP + warpBlocked por PK

bool UAoaGameServerSubsystem::CanPvpAttack(const FString& AttackerName, const FString& VictimName, int32 Map, int32 X, int32 Y, FString& OutReason) const
{
	// Replica das regras de ataque de Attack.cpp CheckValidTarget / PKZone.cpp usadas por ApplyPvpKill,
	// sem mutar estado: duelo ativo permite; area segura / mapa NonPK / nivel minimo bloqueiam o dano.
	OutReason = TEXT("ok");
	if (AttackerName.IsEmpty() || VictimName.IsEmpty() || AttackerName.Equals(VictimName, ESearchCase::IgnoreCase))
	{
		OutReason = TEXT("params");
		return false;
	}
	if (bDuelEnabled && DuelActiveBetween(AttackerName, VictimName))
	{
		OutReason = TEXT("duelo_ativo");
		return true;
	}
	if (!bPkEnabled)
	{
		OutReason = TEXT("pk_desabilitado");
		return true;
	}
	const FCharRecord* K = FindCharRecordByName(AttackerName);
	const FCharRecord* V = FindCharRecordByName(VictimName);
	const int32 UseMap = Map >= 0 ? Map : (K ? K->Map : -1);
	const int32 UseX = X >= 0 ? X : (K ? K->X : -1);
	const int32 UseY = Y >= 0 ? Y : (K ? K->Y : -1);
	if (UseMap >= 0)
	{
		if (PkNonPkMaps.Contains(UseMap))
		{
			OutReason = TEXT("mapa_non_pk");
			return false;
		}
		if (UseX >= 0 && UseY >= 0 && PkInZone(1, UseMap, UseX, UseY))
		{
			OutReason = TEXT("area_segura");
			return false;
		}
	}
	if (K && V && (K->Level <= PkMinLevel || V->Level <= PkMinLevel))
	{
		OutReason = FString::Printf(TEXT("nivel_minimo killer=%d victim=%d min=%d"), K->Level, V->Level, PkMinLevel);
		return false;
	}
	// Zona NonOutlaw (type 2) / PkNonOutlawMaps nao bloqueiam dano: apenas isentam a penalidade de PK (ApplyPvpKill).
	OutReason = (K && V) ? TEXT("ok") : TEXT("ok_sem_char_record");
	return true;
}

FString UAoaGameServerSubsystem::CheckPvpAttack(const FString& AttackerName, const FString& VictimName, int32 Map, int32 X, int32 Y) const
{
	FString Reason;
	const bool bAllow = CanPvpAttack(AttackerName, VictimName, Map, X, Y, Reason);
	const FCharRecord* K = FindCharRecordByName(AttackerName);
	const FCharRecord* V = FindCharRecordByName(VictimName);
	return FString::Printf(TEXT("pvpcheck allow=%d attacker=%s(lv=%d) victim=%s(lv=%d) map=%d x=%d y=%d limitFree=%d minLevel=%d reason=%s"),
		bAllow ? 1 : 0, *AttackerName, K ? K->Level : -1, *VictimName, V ? V->Level : -1, Map, X, Y, bPkLimitFree ? 1 : 0, PkMinLevel, *Reason);
}

bool UAoaGameServerSubsystem::IsWarpBlockedByPk(const FString& Name, FString& OutReason, int32* OutPkLevel) const
{
	// Move.cpp:181 (m_PKLimitFree == false && PKLevel >= 5 bloqueia warp)
	if (OutPkLevel) { *OutPkLevel = -1; }
	if (Name.IsEmpty()) { OutReason = TEXT("name_vazio"); return false; }
	const FCharRecord* C = FindCharRecordByName(Name);
	if (!C) { OutReason = TEXT("char_nao_encontrado"); return false; }
	if (OutPkLevel) { *OutPkLevel = C->PKLevel; }
	if (!bPkEnabled) { OutReason = TEXT("pk_desabilitado"); return false; }
	if (bPkLimitFree) { OutReason = TEXT("pk_limit_free"); return false; }
	if (C->PKLevel >= 5)
	{
		OutReason = FString::Printf(TEXT("bloqueado_por_pk pkLevel=%d pkCount=%d pkTime=%d"), C->PKLevel, C->PKCount, C->PKTime);
		return true;
	}
	OutReason = TEXT("ok");
	return false;
}

FString UAoaGameServerSubsystem::CheckWarpBlocked(const FString& Name) const
{
	FString Reason;
	int32 PkLevel = -1;
	const bool bBlocked = IsWarpBlockedByPk(Name, Reason, &PkLevel);
	return FString::Printf(TEXT("warpcheck name=%s blocked=%d pkLevel=%d limitFree=%d enabled=%d reason=%s"),
		*Name, bBlocked ? 1 : 0, PkLevel, bPkLimitFree ? 1 : 0, bPkEnabled ? 1 : 0, *Reason);
}

// ================================================================ UE-CP-100: Master Skill Tree (DataServer 0x0D) e Cash Shop (DataServer 0x18)

namespace
{
	uint64 AoaGetLE64(const uint8* P)
	{
		uint64 V = 0;
		for (int32 i = 7; i >= 0; --i) { V = (V << 8) | static_cast<uint64>(P[i]); }
		return V;
	}
	void AoaPutLE64(TArray<uint8>& D, int32 Off, uint64 V)
	{
		for (int32 i = 0; i < 8; ++i) { D[Off + i] = static_cast<uint8>((V >> (i * 8)) & 0xFF); }
	}
}

void UAoaGameServerSubsystem::SendDataMasterGet(int32 Index, const FString& Account, const FString& Name)
{
	// SDHP_MASTER_SKILL_TREE_RECV original: C1 1C 0D 00 | index@4 | account[11]@6 | name[11]@17 (28 B)
	TArray<uint8> R; R.SetNumZeroed(28);
	R[0] = 0xC1; R[1] = 28; R[2] = 0x0D; R[3] = 0x00;
	PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	AoaGuildWire::WriteFixed(R, 17, 11, Name);
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataMasterSave(const FString& Account, const FString& Name, const FMasterCharState& State)
{
	// SDHP_MASTER_SKILL_TREE_SAVE_RECV original: C2 01 95 0D 30 (405 B) | index@5 | account[11]@7 | name[11]@18 | MasterLevel@29 | MasterPoint@33 | MasterExperience@37 | MasterSkill[120][3]@45
	TArray<uint8> R; R.SetNumZeroed(405);
	R[0] = 0xC2; R[1] = 0x01; R[2] = 0x95; R[3] = 0x0D; R[4] = 0x30;
	PutLE16(R, 5, 1);
	AoaGuildWire::WriteFixed(R, 7, 11, Account);
	AoaGuildWire::WriteFixed(R, 18, 11, Name);
	PutLE32(R, 29, static_cast<uint32>(FMath::Max(0, State.MasterLevel)));
	PutLE32(R, 33, static_cast<uint32>(FMath::Max(0, State.MasterPoint)));
	AoaPutLE64(R, 37, static_cast<uint64>(FMath::Max<int64>(0, State.MasterExperience)));
	if (State.Skills.Num() == 120 * 3) { FMemory::Memcpy(R.GetData() + 45, State.Skills.GetData(), 120 * 3); }
	else { FMemory::Memset(R.GetData() + 45, 0xFF, 120 * 3); }
	if (SendToDataServer(R)) { ++CounterMasterSaves; }
}

void UAoaGameServerSubsystem::HandleDataMaster(const uint8* P, int32 Size)
{
	// resposta C2 01 95 0D 00 do DataServer (405 B): index@5, account@7, name@18, MasterLevel@29, MasterPoint@33, MasterExperience@37, MasterSkill[120][3]@45
	if (Size < 405) { return; }
	const FString Name = AoaGuildWire::ReadFixed(P + 18, 11);
	if (Name.IsEmpty()) { return; }
	FMasterCharState& St = MasterByChar.FindOrAdd(Name.ToLower());
	St.MasterLevel = static_cast<int32>(GetLE32(P + 29));
	St.MasterPoint = static_cast<int32>(GetLE32(P + 33));
	St.MasterExperience = static_cast<int64>(AoaGetLE64(P + 37));
	St.Skills.SetNumUninitialized(120 * 3);
	FMemory::Memcpy(St.Skills.GetData(), P + 45, 120 * 3);
	St.bLoaded = true;
	++CounterMasterDataResponses;
	int32 Count = 0;
	for (int32 n = 0; n < 120; ++n) { if ((St.Skills[n * 3] | (St.Skills[n * 3 + 2] << 8)) != 0xFFFF) { ++Count; } }
	LastMasterResult = FString::Printf(TEXT("master load name=%s level=%d point=%d experience=%lld skills=%d"), *Name, St.MasterLevel, St.MasterPoint, St.MasterExperience, Count);
	FClientSession* Sess = FindSessionByCharName(Name);
	if (Sess)
	{
		SendMasterInfoToClient(*Sess, St);
		SendMasterSkillListToClient(*Sess, St);
	}
}

void UAoaGameServerSubsystem::SendMasterInfoToClient(FClientSession& Session, const FMasterCharState& State)
{
	// PMSG_MASTER_INFO_SEND original (GAMESERVER_EXTRA=1, 48 B): C1 30 F3 50 | MasterLevel@4 | Experience[8]@6 (big-endian) | NextExperience[8]@14 | MasterPoint@22 | MaxLife@24 | MaxMana@26 | MaxShield@28 | MaxBP@30 | ViewMaxHP@32 | ViewMaxMP@36 | ViewMaxBP@40 | ViewMaxSD@44
	TArray<uint8> R; R.SetNumZeroed(48);
	R[0] = 0xC1; R[1] = 48; R[2] = 0xF3; R[3] = 0x50;
	PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(State.MasterLevel, 0, 65535)));
	const uint64 Exp = static_cast<uint64>(FMath::Max<int64>(0, State.MasterExperience));
	for (int32 i = 0; i < 8; ++i) { R[6 + i] = static_cast<uint8>((Exp >> ((7 - i) * 8)) & 0xFF); }
	PutLE16(R, 22, static_cast<uint16>(FMath::Clamp(State.MasterPoint, 0, 65535)));
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendMasterSkillListToClient(FClientSession& Session, const FMasterCharState& State)
{
	// PMSG_MASTER_SKILL_LIST_SEND original (C2 F3 53): count LE32 + entradas.
	// UE-CP-100: ids de no do master_skill_tree.json (300..617) nao cabem no BYTE 'skill' original -> entrada UE com 12 B: nodeId(LE16), level+1(BYTE), pad, MainValue(float=0), NextValue(float=0)
	TArray<uint8> Entries;
	int32 Count = 0;
	if (State.Skills.Num() == 120 * 3)
	{
		for (int32 n = 0; n < 120; ++n)
		{
			const int32 NodeId = State.Skills[n * 3] | (State.Skills[n * 3 + 2] << 8);
			if (NodeId == 0xFFFF) { continue; }
			TArray<uint8> E; E.SetNumZeroed(12);
			PutLE16(E, 0, static_cast<uint16>(NodeId & 0xFFFF));
			E[2] = static_cast<uint8>(FMath::Clamp(static_cast<int32>(State.Skills[n * 3 + 1]) + 1, 0, 255));
			Entries.Append(E);
			++Count;
		}
	}
	const int32 Total = 5 + 4 + Entries.Num();
	TArray<uint8> R; R.SetNumZeroed(Total);
	R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0xF3; R[4] = 0x53;
	PutLE32(R, 5, static_cast<uint32>(Count));
	if (Entries.Num() > 0) { FMemory::Memcpy(R.GetData() + 9, Entries.GetData(), Entries.Num()); }
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::HandleMasterClient(FClientSession& Session, const uint8* P, int32 Size)
{
	// C2 F3 54 (extensao UE): MasterLevel@5(4), MasterPoint@9(4), MasterExperience@13(8 LE), count@21(2), entries@23: nodeId(2 LE) + level(1)
	if (Session.State != 2 || Size < 23) { return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { return; }
	const FString Name = SessionCharName(Session);
	if (Name.IsEmpty()) { return; }
	FMasterCharState St;
	St.MasterLevel = static_cast<int32>(GetLE32(P + 5));
	St.MasterPoint = static_cast<int32>(GetLE32(P + 9));
	St.MasterExperience = static_cast<int64>(AoaGetLE64(P + 13));
	const int32 Count = static_cast<int32>(P[21] | (P[22] << 8));
	const int32 UseCount = FMath::Min(Count, FMath::Clamp((Size - 23) / 3, 0, 120));
	int32 Written = 0;
	for (int32 i = 0; i < UseCount; ++i)
	{
		const uint8* E = P + 23 + i * 3;
		const int32 NodeId = static_cast<int32>(E[0] | (E[1] << 8));
		const uint8 Level = E[2];
		if (NodeId <= 0 || NodeId >= 0xFFFF || Level == 0) { continue; }
		St.Skills[Written * 3 + 0] = static_cast<uint8>(NodeId & 0xFF);
		St.Skills[Written * 3 + 1] = Level;
		St.Skills[Written * 3 + 2] = static_cast<uint8>((NodeId >> 8) & 0xFF);
		++Written;
	}
	St.bLoaded = true;
	const FMasterCharState* OldSt = MasterByChar.Find(Name.ToLower());
	const int32 OldLevel = OldSt ? OldSt->MasterLevel : -1;
	const bool bLevelUp = OldLevel >= 0 && St.MasterLevel > OldLevel;
	MasterByChar.Add(Name.ToLower(), St);
	++CounterMasterClientPushes;
	SendDataMasterSave(Acc->Account, Name, St);
	LastMasterResult = FString::Printf(TEXT("master push name=%s level=%d point=%d experience=%lld skills=%d -> ds save"), *Name, St.MasterLevel, St.MasterPoint, St.MasterExperience, Written);
	SendMasterInfoToClient(Session, St);
	SendMasterSkillListToClient(Session, St);
	if (bLevelUp) { SendMasterLevelUpToClient(Session, St); }
}

// ================================================================ UE-CP-112: Arvore Master original F3 51 (level up) e F3 52 (aprender skill)

void UAoaGameServerSubsystem::LoadMasterTreeConfig()
{
	MasterTreeNodes.Reset();
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("master_skill_tree.json"));
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(Path, Root)) { return; }
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (!Root->TryGetArrayField(TEXT("nodes"), Arr) || !Arr) { return; }
	for (const TSharedPtr<FJsonValue>& NV : *Arr)
	{
		const TSharedPtr<FJsonObject> NO = NV.IsValid() ? NV->AsObject() : nullptr;
		if (!NO.IsValid()) { continue; }
		FMasterNodeCfg C;
		C.Id = JInt(NO, TEXT("id"));
		if (C.Id <= 0) { continue; }
		C.Group = JInt(NO, TEXT("group"));
		C.Rank = JInt(NO, TEXT("rank"));
		C.MinLevel = FMath::Max(1, JInt(NO, TEXT("minLevel"), 1));
		C.MaxLevel = FMath::Max(1, JInt(NO, TEXT("maxLevel"), 20));
		C.ReqSkill1 = JInt(NO, TEXT("reqSkill1"));
		C.ReqSkill2 = JInt(NO, TEXT("reqSkill2"));
		const TSharedPtr<FJsonObject>* ClsObj = nullptr;
		if (NO->TryGetObjectField(TEXT("classes"), ClsObj) && ClsObj && ClsObj->IsValid())
		{
			for (const auto& Pair : (*ClsObj)->Values)
			{
				const int32 Allowed = Pair.Value.IsValid() ? FMath::RoundToInt(Pair.Value->AsNumber()) : 0;
				if (Allowed != 0) { C.Classes.Add(FString(Pair.Key).ToUpper(), Allowed); }
			}
		}
		MasterTreeNodes.Add(C.Id, MoveTemp(C));
	}
	LastMasterResult = FString::Printf(TEXT("master tree config nodes=%d (F3 51/52 server-side)"), MasterTreeNodes.Num());
}

int32 UAoaGameServerSubsystem::FindMasterSkillSlot(const FMasterCharState& State, int32 NodeId) const
{
	if (State.Skills.Num() != 120 * 3) { return INDEX_NONE; }
	for (int32 n = 0; n < 120; ++n)
	{
		const int32 Id = State.Skills[n * 3] | (State.Skills[n * 3 + 2] << 8);
		if (Id == NodeId) { return n; }
	}
	return INDEX_NONE;
}

int32 UAoaGameServerSubsystem::GetMasterSkillLevel(const FMasterCharState& State, int32 NodeId) const
{
	const int32 Slot = FindMasterSkillSlot(State, NodeId);
	return Slot >= 0 ? static_cast<int32>(State.Skills[Slot * 3 + 1]) : 0;
}

FString UAoaGameServerSubsystem::MasterClassCodeForRecord(const FCharRecord& Rec) const
{
	static const TCHAR* Codes[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	return Codes[FMath::Clamp(Rec.Class, 0, 6)];
}

int32 UAoaGameServerSubsystem::GetProjectedClassTier(const FAccountRecord& Acc, const FCharRecord& C) const
{
	// The local architecture embeds DataServer in the same process; read the stored Quest[7] directly so the
	// lobby projection never depends on asynchronous DataCharInfo timing. Falls back to the cached record.
	if (UWorld* W = GetWorld())
	{
		if (const UAoaDataServerSubsystem* DS = W->GetSubsystem<UAoaDataServerSubsystem>())
		{
			const int32 Tier = DS->GetConfirmedClassTier(Acc.Account, C.Name);
			if (Tier >= 0) { return Tier; }
		}
	}
	return C.ClassTier;
}

void UAoaGameServerSubsystem::SendMasterSkillResultToClient(FClientSession& Session, uint8 Type, uint8 Flag, int32 MasterPoint)
{
	// PMSG_MASTER_SKILL_SEND original (C1 08 F3 52): type@4, flag@5, MasterPoint LE16@6 (GAMESERVER_UPDATE>=602)
	TArray<uint8> R; R.SetNumZeroed(8);
	R[0] = 0xC1; R[1] = 8; R[2] = 0xF3; R[3] = 0x52;
	R[4] = Type; R[5] = Flag;
	PutLE16(R, 6, static_cast<uint16>(FMath::Clamp(MasterPoint, 0, 65535)));
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendMasterLevelUpToClient(FClientSession& Session, const FMasterCharState& State)
{
	// PMSG_MASTER_LEVEL_UP_SEND original (GAMESERVER_EXTRA=1, C1 52 F3 51, 52 B)
	TArray<uint8> R; R.SetNumZeroed(52);
	R[0] = 0xC1; R[1] = 52; R[2] = 0xF3; R[3] = 0x51;
	PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(State.MasterLevel, 0, 65535)));
	PutLE16(R, 6, 1); // MinMasterLevel
	PutLE16(R, 8, static_cast<uint16>(FMath::Clamp(State.MasterPoint, 0, 65535)));
	PutLE16(R, 10, 1000); // MaxMasterLevel (MAX_CHARACTER_MASTER_LEVEL original)
	// MaxLife/MaxMana/MaxShield/MaxBP @12/14/16/18 e ViewMaxHP/MP/BP/SD @20/24/28/32 nao existem no GS UE (0)
	const uint64 Exp = static_cast<uint64>(FMath::Max<int64>(0, State.MasterExperience));
	for (int32 i = 0; i < 8; ++i) { R[36 + i] = static_cast<uint8>((Exp >> (i * 8)) & 0xFF); }
	// ViewMasterNextExperience @44 = 0 (sem curva de exp Master no UE)
	SendPlainOrC4(Session, R);
	++CounterMasterLevelUps;
}

FString UAoaGameServerSubsystem::SendMasterLevelUpTo(const FString& Name)
{
	FClientSession* Sess = FindSessionByCharName(Name);
	if (!Sess) { return FString::Printf(TEXT("masterlevelup=0 reason=session_nao_encontrada name=%s"), *Name); }
	FMasterCharState& St = MasterByChar.FindOrAdd(Name.ToLower());
	if (!St.bLoaded)
	{
		if (const FCharRecord* Rec = FindCharRecordByName(Name))
		{
			if (FAccountRecord* Acc = CurrentAccount(*Sess)) { SendDataMasterGet(Sess->GuildIndex, Acc->Account, Rec->Name); }
		}
	}
	SendMasterLevelUpToClient(*Sess, St);
	LastMasterResult = FString::Printf(TEXT("masterlevelup=1 name=%s level=%d point=%d max=1000 experience=%lld"), *Name, St.MasterLevel, St.MasterPoint, St.MasterExperience);
	return LastMasterResult;
}

void UAoaGameServerSubsystem::HandleMasterSkillLearn(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 08 F3 52: MasterSkill LE16@4, MasterEmpty LE16@6 (PMSG_MASTER_SKILL_RECV)
	if (Session.State != 2 || Size < 8) { return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { return; }
	const FString Name = SessionCharName(Session);
	if (Name.IsEmpty()) { return; }
	const FCharRecord* Rec = FindCharRecordByName(Name);
	if (!Rec) { return; }
	const int32 NodeId = static_cast<int32>(P[4] | (P[5] << 8));
	const FMasterNodeCfg* Node = MasterTreeNodes.Find(NodeId);
	auto Fail = [&](const FString& Why, int32 Points)
	{
		++CounterMasterLearnFails;
		LastMasterResult = FString::Printf(TEXT("master learn fail name=%s id=%d reason=%s point=%d"), *Name, NodeId, *Why, Points);
		SendMasterSkillResultToClient(Session, 0, 1, Points);
	};
	FMasterCharState& St = MasterByChar.FindOrAdd(Name.ToLower());
	if (!Node) { Fail(TEXT("node_inexistente"), St.MasterPoint); return; }
	if (!St.bLoaded) { Fail(TEXT("estado_master_nao_carregado"), St.MasterPoint); return; }
	const FString Cls = MasterClassCodeForRecord(*Rec);
	if (!Node->Classes.Contains(Cls)) { Fail(FString::Printf(TEXT("classe_%s_nao_permitida"), *Cls), St.MasterPoint); return; }
	if (St.MasterPoint < Node->MinLevel) { Fail(FString::Printf(TEXT("pontos_insuficientes_%d_%d"), St.MasterPoint, Node->MinLevel), St.MasterPoint); return; }
	const int32 Slot = FindMasterSkillSlot(St, NodeId);
	if (Slot < 0)
	{
		// primeira vez: precisa reqSkill1/2 e um no do rank anterior no mesmo grupo
		if (Node->ReqSkill1 > 0 && GetMasterSkillLevel(St, Node->ReqSkill1) <= 0) { Fail(FString::Printf(TEXT("requer_skill_%d"), Node->ReqSkill1), St.MasterPoint); return; }
		if (Node->ReqSkill2 > 0 && GetMasterSkillLevel(St, Node->ReqSkill2) <= 0) { Fail(FString::Printf(TEXT("requer_skill_%d"), Node->ReqSkill2), St.MasterPoint); return; }
		if (Node->Rank > 1)
		{
			bool bRankOk = false;
			for (const TPair<int32, FMasterNodeCfg>& Pair : MasterTreeNodes)
			{
				if (Pair.Value.Group != Node->Group || Pair.Value.Rank != Node->Rank - 1) { continue; }
				if (GetMasterSkillLevel(St, Pair.Key) > 0) { bRankOk = true; break; }
			}
			if (!bRankOk) { Fail(FString::Printf(TEXT("requer_rank_%d_grupo_%d"), Node->Rank - 1, Node->Group), St.MasterPoint); return; }
		}
		int32 FreeSlot = -1;
		for (int32 n = 0; n < 120; ++n)
		{
			const int32 Id = St.Skills[n * 3] | (St.Skills[n * 3 + 2] << 8);
			if (Id == 0xFFFF) { FreeSlot = n; break; }
		}
		if (FreeSlot < 0) { Fail(TEXT("lista_master_cheia"), St.MasterPoint); return; }
		St.Skills[FreeSlot * 3 + 0] = static_cast<uint8>(NodeId & 0xFF);
		St.Skills[FreeSlot * 3 + 1] = 1;
		St.Skills[FreeSlot * 3 + 2] = static_cast<uint8>((NodeId >> 8) & 0xFF);
	}
	else
	{
		const int32 Cur = static_cast<int32>(St.Skills[Slot * 3 + 1]);
		if (Cur >= Node->MaxLevel) { Fail(FString::Printf(TEXT("nivel_maximo_%d"), Node->MaxLevel), St.MasterPoint); return; }
		St.Skills[Slot * 3 + 1] = static_cast<uint8>(FMath::Clamp(Cur + 1, 0, 255));
	}
	St.MasterPoint -= Node->MinLevel;
	const int32 NewLevel = GetMasterSkillLevel(St, NodeId);
	++CounterMasterLearns;
	SendDataMasterSave(Acc->Account, Name, St);
	LastMasterResult = FString::Printf(TEXT("master learn ok name=%s id=%d level=%d/%d cost=%d point=%d class=%s"), *Name, NodeId, NewLevel, Node->MaxLevel, Node->MinLevel, St.MasterPoint, *Cls);
	SendMasterSkillListToClient(Session, St);
	SendMasterInfoToClient(Session, St);
	SendMasterSkillResultToClient(Session, 0, 0, St.MasterPoint);
}

void UAoaGameServerSubsystem::SendDataCashPoint(int32 Index, const FString& Account)
{
	// SDHP_CASH_SHOP_POINT_SEND original: C1 11 18 00 | index@4 | account[11]@6 (17 B)
	TArray<uint8> R; R.SetNumZeroed(17);
	R[0] = 0xC1; R[1] = 17; R[2] = 0x18; R[3] = 0x00;
	PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::HandleDataCash(const uint8* P, int32 Size)
{
	// UE-CP-100/114: respostas do DataServer 0x18 (CashShop.cpp): 00 pontos / 01 buy / 02 gif / 03 num / 04 use / 05 periodic / 06 receive point
	if (Size < 19) { return; }
	const bool bWide = (P[0] == 0xC2 || P[0] == 0xC4);
	const uint8 Sub = bWide ? (Size > 4 ? P[4] : 0xFF) : (Size > 3 ? P[3] : 0xFF);
	if (Sub == 0x00)
	{
		if (Size < 30) { return; }
		const FString Account = AoaGuildWire::ReadFixed(P + 6, 11);
		if (Account.IsEmpty()) { return; }
		FCashAccountState& St = CashByAccount.FindOrAdd(Account.ToLower());
		St.WCoinC = static_cast<int64>(GetLE32(P + 18));
		St.WCoinP = static_cast<int64>(GetLE32(P + 22));
		St.GoblinPoint = static_cast<int64>(GetLE32(P + 26));
		St.bLoaded = true;
		++CounterCashPointResponses;
		LastCashResult = FString::Printf(TEXT("cash point load account=%s result=%d wcoin_c=%lld wcoin_p=%lld goblin=%lld"), *Account, static_cast<int32>(P[17]), St.WCoinC, St.WCoinP, St.GoblinPoint);
		for (FClientSession& S : Sessions)
		{
			if (S.State != 2) { continue; }
			FAccountRecord* A = CurrentAccount(S);
			if (!A || !A->Account.Equals(Account, ESearchCase::IgnoreCase)) { continue; }
			SendCashWalletToClient(S, St.WCoinC, St.WCoinP, St.GoblinPoint);
		}
		return;
	}
	if (Sub == 0x01) { HandleDataCashBuy(P, Size); return; }
	if (Sub == 0x02) { HandleDataCashGift(P, Size); return; }
	if (Sub == 0x03) { HandleDataCashNum(P, Size); return; }
	if (Sub == 0x04) { HandleDataCashUse(P, Size); return; }
	if (Sub == 0x05) { HandleDataCashPeriodic(P, Size); return; }
	if (Sub == 0x06) { HandleDataCashReceivePoint(P, Size); return; }
}

void UAoaGameServerSubsystem::SendCashWalletToClient(FClientSession& Session, int64 WCoinC, int64 WCoinP, int64 GoblinPoint)
{
	// PMSG_CASH_SHOP_POINT_SEND original (45 B): C1 2D D2 01 | result@4 | double WCoinC[2]@5 | double WCoinP[2]@21 | double GoblinPoint@37
	TArray<uint8> R; R.SetNumZeroed(45);
	R[0] = 0xC1; R[1] = 45; R[2] = 0xD2; R[3] = 0x01; R[4] = 0;
	const double WC = static_cast<double>(WCoinC), WP = static_cast<double>(WCoinP), GP = static_cast<double>(GoblinPoint);
	FMemory::Memcpy(R.GetData() + 5, &WC, 8); FMemory::Memcpy(R.GetData() + 13, &WC, 8);
	FMemory::Memcpy(R.GetData() + 21, &WP, 8); FMemory::Memcpy(R.GetData() + 29, &WP, 8);
	FMemory::Memcpy(R.GetData() + 37, &GP, 8);
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendDataCashSavePoint(bool bAdd, int32 Index, const FString& Account, int64 WCoinC, int64 WCoinP, int64 GoblinPoint)
{
	SendDataCashSavePointTo(bAdd, Index, Account, FString(), WCoinC, WCoinP, GoblinPoint);
}

void UAoaGameServerSubsystem::SendDataCashSavePointTo(bool bAdd, int32 Index, const FString& Account, const FString& GiftAccount, int64 WCoinC, int64 WCoinP, int64 GoblinPoint)
{
	// SDHP_CASH_SHOP_ADD_POINT_SAVE_SEND (C1 28 18 30) / SUB (C1 28 18 31): index@4, account@6, GiftAccount[11]@17, WCoinC@28, WCoinP@32, GoblinPoint@36 (40 B)
	TArray<uint8> R; R.SetNumZeroed(40);
	R[0] = 0xC1; R[1] = 40; R[2] = 0x18; R[3] = bAdd ? 0x30 : 0x31;
	PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	if (!GiftAccount.IsEmpty()) { AoaGuildWire::WriteFixed(R, 17, 11, GiftAccount); }
	PutLE32(R, 28, static_cast<uint32>(FMath::Clamp<int64>(WCoinC, 0, 0x7FFFFFFFLL)));
	PutLE32(R, 32, static_cast<uint32>(FMath::Clamp<int64>(WCoinP, 0, 0x7FFFFFFFLL)));
	PutLE32(R, 36, static_cast<uint32>(FMath::Clamp<int64>(GoblinPoint, 0, 0x7FFFFFFFLL)));
	if (SendToDataServer(R)) { if (bAdd) { ++CounterCashAddSaves; } else { ++CounterCashSubSaves; } }
}

void UAoaGameServerSubsystem::SendDataCashInsertItem(const FString& Account, const FCashReconItem& Item)
{
	SendDataCashInsertItemFull(Account, FString(), 83, Item.Package, Item, FString(), FString());
}

void UAoaGameServerSubsystem::SendDataCashInsertItemFull(const FString& Account, const FString& GiftAccount, int32 InventoryType, int32 PackageMain, const FCashReconItem& Item, const FString& GiftName, const FString& GiftText)
{
	// SDHP_CASH_SHOP_INSERT_ITEM_SAVE_SEND original: C2 01 06 18 32 (262 B): index@5, account@7, GiftAccount[11]@18, InventoryType@29, PackageMainIndex@30, ProductBaseIndex@34, ProductMainIndex@38, CoinValue(double)@42, ProductType@50, GiftName[11]@51, GiftText[200]@62
	TArray<uint8> R; R.SetNumZeroed(262);
	R[0] = 0xC2; R[1] = 0x01; R[2] = 0x06; R[3] = 0x18; R[4] = 0x32;
	PutLE16(R, 5, 1);
	AoaGuildWire::WriteFixed(R, 7, 11, Account);
	if (!GiftAccount.IsEmpty()) { AoaGuildWire::WriteFixed(R, 18, 11, GiftAccount); }
	R[29] = static_cast<uint8>(FMath::Clamp(InventoryType, 0, 255));
	PutLE32(R, 30, static_cast<uint32>(FMath::Max(0, PackageMain)));
	PutLE32(R, 34, static_cast<uint32>(FMath::Max(0, Item.Base)));
	PutLE32(R, 38, static_cast<uint32>(FMath::Max(0, Item.Main)));
	const double Coin = Item.Coin;
	FMemory::Memcpy(R.GetData() + 42, &Coin, 8);
	R[50] = static_cast<uint8>(FMath::Clamp(Item.ProductType, 0, 255));
	if (!GiftName.IsEmpty()) { AoaGuildWire::WriteFixed(R, 51, 11, GiftName); }
	if (!GiftText.IsEmpty()) { AoaGuildWire::WriteFixed(R, 62, 200, GiftText); }
	if (SendToDataServer(R)) { ++CounterCashItemInserts; }
}

void UAoaGameServerSubsystem::SendDataCashDeleteItem(const FString& Account, int32 BaseItem)
{
	SendDataCashDeleteItemFull(Account, FString(), BaseItem, 0);
}

void UAoaGameServerSubsystem::SendDataCashDeleteItemFull(const FString& Account, const FString& GiftAccount, int32 BaseItemCode, int32 MainItemCode)
{
	// SDHP_CASH_SHOP_DELETE_ITEM_SAVE_SEND original: C1 24 18 33 (36 B): index@4, account@6, GiftAccount[11]@17, BaseItemCode@28, MainItemCode@32
	TArray<uint8> R; R.SetNumZeroed(36);
	R[0] = 0xC1; R[1] = 36; R[2] = 0x18; R[3] = 0x33;
	PutLE16(R, 4, 1);
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	if (!GiftAccount.IsEmpty()) { AoaGuildWire::WriteFixed(R, 17, 11, GiftAccount); }
	PutLE32(R, 28, static_cast<uint32>(FMath::Max(0, BaseItemCode)));
	PutLE32(R, 32, static_cast<uint32>(FMath::Max(0, MainItemCode)));
	if (SendToDataServer(R)) { ++CounterCashItemDeletes; }
}

void UAoaGameServerSubsystem::HandleCashSyncClient(FClientSession& Session, const uint8* P, int32 Size)
{
	// C2 F3 55 (extensao UE): WCoinC@5(8 LE), WCoinP@13(8 LE), GoblinPoint@21(8 LE), count@29(2), entries@31 (21 B: Base(4), Main(4), Package(4), Coin(double), ProductType(1))
	if (Session.State != 2 || Size < 31) { return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { return; }
	const FString Account = Acc->Account;
	const FString Key = Account.ToLower();
	FCashAccountState NewSt;
	NewSt.WCoinC = static_cast<int64>(AoaGetLE64(P + 5));
	NewSt.WCoinP = static_cast<int64>(AoaGetLE64(P + 13));
	NewSt.GoblinPoint = static_cast<int64>(AoaGetLE64(P + 21));
	const int32 Count = static_cast<int32>(P[29] | (P[30] << 8));
	const int32 MaxItems = FMath::Min(Count, FMath::Clamp((Size - 31) / 21, 0, 512));
	for (int32 i = 0; i < MaxItems; ++i)
	{
		const uint8* E = P + 31 + i * 21;
		FCashReconItem It;
		It.Base = static_cast<int32>(GetLE32(E + 0));
		It.Main = static_cast<int32>(GetLE32(E + 4));
		It.Package = static_cast<int32>(GetLE32(E + 8));
		FMemory::Memcpy(&It.Coin, E + 12, 8);
		It.ProductType = E[20];
		NewSt.Items.Add(It);
	}
	NewSt.bLoaded = true;
	const FCashAccountState* PrevPtr = CashByAccount.Find(Key);
	FCashAccountState Prev;
	if (PrevPtr && PrevPtr->bLoaded) { Prev = *PrevPtr; }
	const int32 Idx = Session.GuildIndex;
	const int64 DC = NewSt.WCoinC - Prev.WCoinC;
	const int64 DP = NewSt.WCoinP - Prev.WCoinP;
	const int64 DG = NewSt.GoblinPoint - Prev.GoblinPoint;
	bool bAny = false;
	if (DC > 0 || DP > 0 || DG > 0)
	{
		SendDataCashSavePoint(true, Idx, Account, FMath::Max<int64>(0, DC), FMath::Max<int64>(0, DP), FMath::Max<int64>(0, DG));
		bAny = true;
	}
	if (DC < 0 || DP < 0 || DG < 0)
	{
		SendDataCashSavePoint(false, Idx, Account, FMath::Max<int64>(0, -DC), FMath::Max<int64>(0, -DP), FMath::Max<int64>(0, -DG));
		bAny = true;
	}
	TArray<FCashReconItem> PrevItems = Prev.Items;
	TArray<bool> PrevUsed; PrevUsed.Init(false, PrevItems.Num());
	for (const FCashReconItem& It : NewSt.Items)
	{
		int32 Found = -1;
		for (int32 i = 0; i < PrevItems.Num(); ++i)
		{
			if (!PrevUsed[i] && PrevItems[i].Base == It.Base && PrevItems[i].Main == It.Main) { Found = i; break; }
		}
		if (Found >= 0) { PrevUsed[Found] = true; }
		else { SendDataCashInsertItem(Account, It); bAny = true; }
	}
	for (int32 i = 0; i < PrevItems.Num(); ++i)
	{
		if (!PrevUsed[i]) { SendDataCashDeleteItem(Account, PrevItems[i].Base); bAny = true; }
	}
	CashByAccount.Add(Key, NewSt);
	++CounterCashSynces;
	LastCashResult = FString::Printf(TEXT("cash sync account=%s wcoin_c=%lld wcoin_p=%lld goblin=%lld items=%d prev_items=%d changed=%d"), *Account, NewSt.WCoinC, NewSt.WCoinP, NewSt.GoblinPoint, NewSt.Items.Num(), PrevItems.Num(), bAny ? 1 : 0);
	// devolve a carteira atualizada ao cliente (mantem o espelho do GameClient igual ao GameServer/DataServer)
	SendCashWalletToClient(Session, NewSt.WCoinC, NewSt.WCoinP, NewSt.GoblinPoint);
}

// ================================================================ UE-CP-114: Cash Shop original (cliente D2 02..0B; DataServer 18:01..06/34)
namespace
{
	void CashCostFor(int32 CoinIndex, int32 Value, int64& OutC, int64& OutP, int64& OutG)
	{
		OutC = 0; OutP = 0; OutG = 0;
		const int64 V = FMath::Max(0, Value);
		if (CoinIndex == 508) { OutC = V; }
		else if (CoinIndex == 509) { OutP = V; }
		else { OutG = V; }
	}

	bool CashPutFixed(uint8* Dest, int32 Len, const FString& S)
	{
		if (Len <= 0) { return false; }
		FMemory::Memzero(Dest, Len);
		FTCHARToUTF8 Utf8(*S);
		const int32 Copy = FMath::Min<int32>(Utf8.Length(), Len - 1);
		if (Copy > 0) { FMemory::Memcpy(Dest, Utf8.Get(), Copy); }
		return true;
	}
}

void UAoaGameServerSubsystem::LoadCashCatalog()
{
	CashProductsByMain.Reset();
	CashProductsByBase.Reset();
	CashPackagesByMain.Reset();
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("cashshop.json"));
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(Path, Root)) { return; }
	const TSharedPtr<FJsonValue> PV = Root->TryGetField(TEXT("product"));
	const TSharedPtr<FJsonObject> PO = (PV.IsValid() && PV->Type == EJson::Object) ? PV->AsObject() : nullptr;
	const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
	if (PO.IsValid() && PO->TryGetArrayField(TEXT("rows"), Rows) && Rows)
	{
		for (const TSharedPtr<FJsonValue>& RV : *Rows)
		{
			const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
			if (!RO.IsValid()) { continue; }
			FCashProductCfg P;
			P.BaseIndex = JInt(RO, TEXT("BaseIndex"), 0);
			P.MainIndex = JInt(RO, TEXT("MainIndex"), 0);
			P.CoinValue = JInt(RO, TEXT("CoinValue"), 0);
			P.ItemIndex = JInt(RO, TEXT("ItemIndex"), 0);
			P.ItemLevel = JInt(RO, TEXT("ItemLevel"), 0);
			P.Option1 = JInt(RO, TEXT("ItemOption1"), 0);
			P.Option2 = JInt(RO, TEXT("ItemOption2"), 0);
			P.Option3 = JInt(RO, TEXT("ItemOption3"), 0);
			P.NewOption = JInt(RO, TEXT("ItemNewOption"), 0);
			P.SetOption = JInt(RO, TEXT("ItemSetOption"), 0);
			P.HarmonyOption = JInt(RO, TEXT("ItemHarmonyOption"), 0);
			P.OptionEx = JInt(RO, TEXT("ItemOptionEx"), 0);
			P.SocketOption[0] = JInt(RO, TEXT("ItemSocketOption1"), 255);
			P.SocketOption[1] = JInt(RO, TEXT("ItemSocketOption2"), 255);
			P.SocketOption[2] = JInt(RO, TEXT("ItemSocketOption3"), 255);
			P.SocketOption[3] = JInt(RO, TEXT("ItemSocketOption4"), 255);
			P.SocketOption[4] = JInt(RO, TEXT("ItemSocketOption5"), 255);
			P.ItemQuantity = JInt(RO, TEXT("ItemQuantity"), 0);
			P.ItemDuration = JInt(RO, TEXT("ItemDuration"), 0);
			if (P.MainIndex > 0) { CashProductsByMain.Add(P.MainIndex, P); }
			if (P.BaseIndex > 0) { CashProductsByBase.Add(P.BaseIndex, P); }
		}
	}
	const TSharedPtr<FJsonValue> Kv = Root->TryGetField(TEXT("package"));
	const TSharedPtr<FJsonObject> KO = (Kv.IsValid() && Kv->Type == EJson::Object) ? Kv->AsObject() : nullptr;
	Rows = nullptr;
	if (KO.IsValid() && KO->TryGetArrayField(TEXT("rows"), Rows) && Rows)
	{
		for (const TSharedPtr<FJsonValue>& RV : *Rows)
		{
			const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
			if (!RO.IsValid()) { continue; }
			FCashPackageCfg P;
			P.Category = JInt(RO, TEXT("Category"), 0);
			P.BaseIndex = JInt(RO, TEXT("BaseIndex"), 0);
			P.MainIndex = JInt(RO, TEXT("MainIndex"), 0);
			P.ItemIndex = JInt(RO, TEXT("ItemIndex"), 0);
			P.CoinIndex = JInt(RO, TEXT("CoinIndex"), 0);
			P.CoinValue = JInt(RO, TEXT("CoinValue"), 0);
			P.BonusGP = JInt(RO, TEXT("BonusGP"), 0);
			for (int32 n = 0; n < 10; ++n)
			{
				P.ComponentBase[n] = JInt(RO, FString::Printf(TEXT("ProductBaseIndex%d"), n + 1), 0);
				P.ComponentMain[n] = JInt(RO, FString::Printf(TEXT("ProductMainIndex%d"), n + 1), 0);
			}
			if (P.MainIndex > 0) { CashPackagesByMain.Add(P.MainIndex, P); }
		}
	}
}

const UAoaGameServerSubsystem::FCashProductCfg* UAoaGameServerSubsystem::FindCashProductByMain(int32 MainIndex) const
{
	return CashProductsByMain.Find(MainIndex);
}

const UAoaGameServerSubsystem::FCashProductCfg* UAoaGameServerSubsystem::FindCashProductByBase(int32 BaseIndex) const
{
	return CashProductsByBase.Find(BaseIndex);
}

const UAoaGameServerSubsystem::FCashPackageCfg* UAoaGameServerSubsystem::FindCashPackageByMain(int32 MainIndex) const
{
	return CashPackagesByMain.Find(MainIndex);
}

FString UAoaGameServerSubsystem::FindSessionAccountByIndex(int32 Index) const
{
	for (const FClientSession& S : Sessions)
	{
		if (S.State == 2 && S.GuildIndex == Index)
		{
			if (S.AccountIdx >= 0 && Accounts.IsValidIndex(S.AccountIdx)) { return Accounts[S.AccountIdx].Account; }
		}
	}
	return FString();
}

UAoaGameServerSubsystem::FClientSession* UAoaGameServerSubsystem::FindCashSessionByAccount(const FString& Account)
{
	for (FClientSession& S : Sessions)
	{
		if (S.State != 2 || !S.Socket) { continue; }
		FAccountRecord* A = CurrentAccount(S);
		if (A && A->Account.Equals(Account, ESearchCase::IgnoreCase)) { return &S; }
	}
	return nullptr;
}

void UAoaGameServerSubsystem::SendCashOpenResult(FClientSession& Session, uint8 Result)
{
	// PMSG_CASH_SHOP_OPEN_SEND: C1 05 D2 02 result
	TArray<uint8> R; R.SetNumZeroed(5);
	R[0] = 0xC1; R[1] = 5; R[2] = 0xD2; R[3] = 0x02; R[4] = Result;
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendCashBuyResult(FClientSession& Session, uint8 Result)
{
	// PMSG_CASH_SHOP_ITEM_BUY_SEND: C1 05 D2 03 result
	TArray<uint8> R; R.SetNumZeroed(5);
	R[0] = 0xC1; R[1] = 5; R[2] = 0xD2; R[3] = 0x03; R[4] = Result;
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendCashGiftResult(FClientSession& Session, uint8 Result)
{
	// PMSG_CASH_SHOP_ITEM_GIF_SEND: C1 05 D2 04 result
	TArray<uint8> R; R.SetNumZeroed(5);
	R[0] = 0xC1; R[1] = 5; R[2] = 0xD2; R[3] = 0x04; R[4] = Result;
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendCashUseResult(FClientSession& Session, uint8 Result)
{
	// PMSG_CASH_SHOP_ITEM_USE_SEND: C1 05 D2 0B result
	TArray<uint8> R; R.SetNumZeroed(5);
	R[0] = 0xC1; R[1] = 5; R[2] = 0xD2; R[3] = 0x0B; R[4] = Result;
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendCashInit(FClientSession& Session)
{
	// GCCashShopInitSend: C1 04 D2 00 + GCCashShopScriptVersionSend (D2 0C version[3]) + GCCashShopBannerVersionSend (D2 15 version[3])
	{
		TArray<uint8> R; R.SetNumZeroed(4);
		R[0] = 0xC1; R[1] = 4; R[2] = 0xD2; R[3] = 0x00;
		SendPlainOrC4(Session, R);
	}
	auto SendVersion = [this, &Session](uint8 Sub, const int32* V)
	{
		TArray<uint8> R; R.SetNumZeroed(10);
		R[0] = 0xC1; R[1] = 10; R[2] = 0xD2; R[3] = Sub;
		PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(V[0], 0, 65535)));
		PutLE16(R, 6, static_cast<uint16>(FMath::Clamp(V[1], 0, 65535)));
		PutLE16(R, 8, static_cast<uint16>(FMath::Clamp(V[2], 0, 65535)));
		SendPlainOrC4(Session, R);
	};
	SendVersion(0x0C, CashShopScriptVersion);
	SendVersion(0x15, CashShopBannerVersion);
}

void UAoaGameServerSubsystem::SendCashItemNum(FClientSession& Session, int32 ItemCount, int32 PageCount, int32 CurPage, int32 MaxPage)
{
	// PMSG_CASH_SHOP_ITEM_NUM_SEND: C1 0C D2 06 | ItemCount@4(2) PageCount@6(2) CurPage@8(2) MaxPage@10(2)
	TArray<uint8> R; R.SetNumZeroed(12);
	R[0] = 0xC1; R[1] = 12; R[2] = 0xD2; R[3] = 0x06;
	PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(ItemCount, 0, 65535)));
	PutLE16(R, 6, static_cast<uint16>(FMath::Clamp(PageCount, 0, 65535)));
	PutLE16(R, 8, static_cast<uint16>(FMath::Clamp(CurPage, 0, 65535)));
	PutLE16(R, 10, static_cast<uint16>(FMath::Clamp(MaxPage, 0, 65535)));
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendCashInventoryItem(FClientSession& Session, int32 Sub, const uint8* Info, bool bGift)
{
	// Info (240 B): BaseItemCode@0, MainItemCode@4, PackageMainIndex@8, ProductBaseIndex@12, ProductMainIndex@16, CoinValue(double)@20, ProductType@28, GiftName@29, GiftText@40
	// D2 0D (33 B): BaseItemCode@4, MainItemCode@8, PackageMainIndex@12, ProductBaseIndex@16, ProductMainIndex@20, CoinValue(double)@24, ProductType@32
	// D2 0E (244 B): idem + GiftName[11]@33 + GiftText[200]@44 (PMSG_CASH_SHOP_GIFT_SEND)
	if (!bGift)
	{
		TArray<uint8> R; R.SetNumZeroed(33);
		R[0] = 0xC1; R[1] = 33; R[2] = 0xD2; R[3] = 0x0D;
		R[4] = Info[0]; R[5] = Info[1]; R[6] = Info[2]; R[7] = Info[3];
		R[8] = Info[4]; R[9] = Info[5]; R[10] = Info[6]; R[11] = Info[7];
		R[12] = Info[8]; R[13] = Info[9]; R[14] = Info[10]; R[15] = Info[11];
		R[16] = Info[12]; R[17] = Info[13]; R[18] = Info[14]; R[19] = Info[15];
		R[20] = Info[16]; R[21] = Info[17]; R[22] = Info[18]; R[23] = Info[19];
		for (int32 i = 0; i < 8; ++i) { R[24 + i] = Info[20 + i]; }
		R[32] = Info[28];
		SendPlainOrC4(Session, R);
		return;
	}
	TArray<uint8> R; R.SetNumZeroed(244);
	R[0] = 0xC1; R[1] = 244; R[2] = 0xD2; R[3] = 0x0E;
	for (int32 i = 0; i < 29; ++i) { R[4 + i] = Info[i]; }
	for (int32 i = 0; i < 11; ++i) { R[33 + i] = Info[29 + i]; }
	for (int32 i = 0; i < 200; ++i) { R[44 + i] = Info[40 + i]; }
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::HandleCashShopClient(FClientSession& Session, const uint8* P, int32 Size)
{
	if (!bCashShopEnabled || Session.State != 2 || Size < 4) { return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { return; }
	const FString Account = Acc->Account;
	const uint8 Sub = P[3];
	if (Sub == 0x00)
	{
		// CGCashShopPointRecv
		++CounterCashClientPoints;
		SendDataCashPoint(Session.GuildIndex, Account);
		++CounterCashPointGets;
		LastCashResult = FString::Printf(TEXT("cash client point account=%s index=%d"), *Account, Session.GuildIndex);
		return;
	}
	if (Sub == 0x02 && Size >= 5)
	{
		// CGCashShopOpenRecv: OpenType 0 = abrir, !=0 = fechar
		const uint8 OpenType = P[4];
		if (OpenType == 0)
		{
			// original CGCashShopOpenRecv: Interface.use != 0 && type != INTERFACE_CASH_SHOP -> result=0
			if (Session.InterfaceType != 0 && Session.InterfaceType != 2)
			{
				SendCashOpenResult(Session, 0);
				LastCashResult = FString::Printf(TEXT("cash open account=%s result=0 reason=interface_ocupada_tipo_%d"), *Account, Session.InterfaceType);
			}
			else if (Session.InterfaceType != 2)
			{
				Session.InterfaceType = 2;
				Session.bCashShopOpen = true;
				SendCashOpenResult(Session, 1);
				++CounterCashOpen;
				LastCashResult = FString::Printf(TEXT("cash open account=%s result=1 interface=2"), *Account);
			}
			else
			{
				SendCashOpenResult(Session, 8);
				LastCashResult = FString::Printf(TEXT("cash open account=%s result=8 already_open"), *Account);
			}
		}
		else
		{
			if (Session.InterfaceType == 2 || Session.bCashShopOpen)
			{
				Session.InterfaceType = 0;
				Session.bCashShopOpen = false;
			}
			SendCashOpenResult(Session, 0);
			LastCashResult = FString::Printf(TEXT("cash close account=%s result=0"), *Account);
		}
		return;
	}
	if (Sub == 0x03 && Size >= 23)
	{
		// CGCashShopItemBuyRecv -> DataServer 0x18:01
		if (!Session.bCashShopOpen) { LastCashResult = FString::Printf(TEXT("cash buy account=%s reason=interface_fechada"), *Account); return; }
		SendDataCashItemBuy(Account, Session.GuildIndex, P);
		++CounterCashBuys;
		return;
	}
	if (Sub == 0x04 && Size >= 238)
	{
		// CGCashShopItemGifRecv -> DataServer 0x18:02
		if (!Session.bCashShopOpen) { LastCashResult = FString::Printf(TEXT("cash gift account=%s reason=interface_fechada"), *Account); return; }
		SendDataCashItemGif(Account, Session.GuildIndex, P);
		++CounterCashGifts;
		return;
	}
	if (Sub == 0x05 && Size >= 9)
	{
		// CGCashShopItemNumRecv -> DataServer 0x18:03
		if (!Session.bCashShopOpen) { LastCashResult = FString::Printf(TEXT("cash num account=%s reason=interface_fechada"), *Account); return; }
		const int32 Page = static_cast<int32>(GetLE32(P + 4));
		const int32 Type = P[8];
		SendDataCashItemNum(Account, Session.GuildIndex, Page, Type);
		++CounterCashItemNums;
		return;
	}
	if (Sub == 0x0B && Size >= 15)
	{
		// CGCashShopItemUseRecv -> DataServer 0x18:04
		if (!Session.bCashShopOpen) { LastCashResult = FString::Printf(TEXT("cash use account=%s reason=interface_fechada"), *Account); return; }
		SendDataCashItemUse(Account, Session.GuildIndex, P);
		++CounterCashItemUses;
		return;
	}
}

void UAoaGameServerSubsystem::SendDataCashItemBuy(const FString& Account, int32 Index, const uint8* P)
{
	// SDHP_CASH_SHOP_ITEM_BUY_SEND (C1 24 18 01, 36 B): index@4, account@6, PackageMainIndex@17, Category@21, ProductMainIndex@25, ItemIndex@29, CoinIndex@31, MileageFlag@35
	TArray<uint8> R; R.SetNumZeroed(36);
	R[0] = 0xC1; R[1] = 36; R[2] = 0x18; R[3] = 0x01;
	PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	R[17] = P[4]; R[18] = P[5]; R[19] = P[6]; R[20] = P[7]; // PackageMainIndex
	R[21] = P[8]; R[22] = P[9]; R[23] = P[10]; R[24] = P[11]; // Category
	R[25] = P[12]; R[26] = P[13]; R[27] = P[14]; R[28] = P[15]; // ProductMainIndex
	PutLE16(R, 29, static_cast<uint16>(P[16] | (P[17] << 8))); // ItemIndex
	R[31] = P[18]; R[32] = P[19]; R[33] = P[20]; R[34] = P[21]; // CoinIndex
	R[35] = P[22]; // MileageFlag
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCashItemGif(const FString& Account, int32 Index, const uint8* P)
{
	// SDHP_CASH_SHOP_ITEM_GIF_SEND (C2 18 02, 252 B): index@5, account@7, PackageMainIndex@18, Category@22, ProductMainIndex@26, SaleZone@30, ItemIndex@34, CoinIndex@36, MileageFlag@40, GiftName@41[11], GiftText@52[200]
	TArray<uint8> R; R.SetNumZeroed(252);
	R[0] = 0xC2; R[1] = 0x00; R[2] = 0xFC; R[3] = 0x18; R[4] = 0x02;
	PutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 7, 11, Account);
	for (int32 i = 0; i < 4; ++i) { R[18 + i] = P[4 + i]; }   // PackageMainIndex
	for (int32 i = 0; i < 4; ++i) { R[22 + i] = P[8 + i]; }   // Category
	for (int32 i = 0; i < 4; ++i) { R[26 + i] = P[12 + i]; }  // ProductMainIndex
	for (int32 i = 0; i < 4; ++i) { R[30 + i] = P[16 + i]; }  // SaleZone
	PutLE16(R, 34, static_cast<uint16>(P[20] | (P[21] << 8))); // ItemIndex
	for (int32 i = 0; i < 4; ++i) { R[36 + i] = P[22 + i]; }  // CoinIndex
	R[40] = P[26]; // MileageFlag
	for (int32 i = 0; i < 11; ++i) { R[41 + i] = P[27 + i]; } // GiftName
	for (int32 i = 0; i < 200; ++i) { R[52 + i] = P[38 + i]; } // GiftText
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCashItemNum(const FString& Account, int32 Index, int32 InventoryPage, int32 InventoryType)
{
	// SDHP_CASH_SHOP_ITEM_NUM_SEND (C1 16 18 03, 22 B): index@4, account@6, InventoryPage@17, InventoryType@21
	TArray<uint8> R; R.SetNumZeroed(22);
	R[0] = 0xC1; R[1] = 22; R[2] = 0x18; R[3] = 0x03;
	PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	PutLE32(R, 17, static_cast<uint32>(FMath::Max(0, InventoryPage)));
	R[21] = static_cast<uint8>(FMath::Clamp(InventoryType, 0, 255));
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCashItemUse(const FString& Account, int32 Index, const uint8* P)
{
	// SDHP_CASH_SHOP_ITEM_USE_SEND (C1 1C 18 04, 28 B): index@4, account@6, BaseItemCode@17, MainItemCode@21, ItemIndex@25, ProductType@27
	TArray<uint8> R; R.SetNumZeroed(28);
	R[0] = 0xC1; R[1] = 28; R[2] = 0x18; R[3] = 0x04;
	PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	for (int32 i = 0; i < 4; ++i) { R[17 + i] = P[4 + i]; }
	for (int32 i = 0; i < 4; ++i) { R[21 + i] = P[8 + i]; }
	PutLE16(R, 25, static_cast<uint16>(P[12] | (P[13] << 8)));
	R[27] = P[14];
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCashPeriodicItemGet(const FString& Account, int32 Index)
{
	// GDCashShopPeriodicItemSend: C2 18 05 (19 + N*5): index@5, account@7, count@18, {slot u8, serial u32}@19
	const int32 Count = FMath::Min(CashPeriodicItems.Num(), 255);
	TArray<uint8> R; R.SetNumZeroed(19 + Count * 5);
	const int32 Total = R.Num();
	R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0x18; R[4] = 0x05;
	PutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 7, 11, Account);
	R[18] = static_cast<uint8>(Count & 0xFF);
	int32 n = 0;
	for (const TPair<uint32, uint32>& Pair : CashPeriodicItems)
	{
		if (n >= Count) { break; }
		uint8* E = R.GetData() + 19 + n * 5;
		E[0] = static_cast<uint8>(n & 0xFF);
		PutLE32(R, 19 + n * 5 + 1, Pair.Key);
		++n;
	}
	SendToDataServer(R);
	if (Count > 0) { ++CounterCashPeriodic; }
}

void UAoaGameServerSubsystem::SendDataCashPeriodicItemSave(const FString& Account, int32 Index)
{
	// GDCashShopPeriodicItemSaveSend: C2 18 34 (19 + N*8): index@5, account@7, count@18, {serial u32, time u32}@19
	const int32 Count = FMath::Min(CashPeriodicItems.Num(), 255);
	if (Count <= 0) { return; }
	TArray<uint8> R; R.SetNumZeroed(19 + Count * 8);
	const int32 Total = R.Num();
	R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0x18; R[4] = 0x34;
	PutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 7, 11, Account);
	R[18] = static_cast<uint8>(Count & 0xFF);
	int32 n = 0;
	for (const TPair<uint32, uint32>& Pair : CashPeriodicItems)
	{
		if (n >= Count) { break; }
		PutLE32(R, 19 + n * 8 + 0, Pair.Key);
		PutLE32(R, 19 + n * 8 + 4, Pair.Value);
		++n;
	}
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::HandleDataCashBuy(const uint8* P, int32 Size)
{
	if (Size < 53) { return; }
	const int32 Index = GetLE16(P + 4);
	const FString Account = AoaGuildWire::ReadFixed(P + 6, 11);
	const uint8 DsResult = P[17];
	const int32 PackageMain = static_cast<int32>(GetLE32(P + 18));
	const int32 Category = static_cast<int32>(GetLE32(P + 22));
	const int32 ProductMain = static_cast<int32>(GetLE32(P + 26));
	const int32 ItemIndex = static_cast<int32>(GetLE16(P + 30));
	const int32 CoinIndex = static_cast<int32>(GetLE32(P + 32));
	const int32 WCoinC = static_cast<int32>(GetLE32(P + 37));
	const int32 WCoinP = static_cast<int32>(GetLE32(P + 41));
	const int32 GoblinPoint = static_cast<int32>(GetLE32(P + 45));
	const int32 ItemCount = static_cast<int32>(GetLE32(P + 49));
	if (Account.IsEmpty()) { return; }
	const FString Key = Account.ToLower();
	FCashAccountState& St = CashByAccount.FindOrAdd(Key);
	St.WCoinC = WCoinC; St.WCoinP = WCoinP; St.GoblinPoint = GoblinPoint; St.bLoaded = true;
	FClientSession* Sess = FindCashSessionByAccount(Account);
	if (!Sess || !Sess->bCashShopOpen)
	{
		if (Sess) { SendCashBuyResult(*Sess, 3); }
		LastCashResult = FString::Printf(TEXT("cash buy account=%s result=3 reason=interface_fechada"), *Account);
		return;
	}
	const FCashPackageCfg* Pkg = FindCashPackageByMain(PackageMain);
	if (!Pkg) { SendCashBuyResult(*Sess, 3); LastCashResult = FString::Printf(TEXT("cash buy account=%s pkg=%d result=3 reason=pacote_inexistente"), *Account, PackageMain); return; }
	if (DsResult != 0) { SendCashBuyResult(*Sess, 3); LastCashResult = FString::Printf(TEXT("cash buy account=%s pkg=%d result=3 reason=ds_result_%d"), *Account, PackageMain, static_cast<int32>(DsResult)); return; }
	if (Pkg->CoinIndex != CoinIndex) { SendCashBuyResult(*Sess, 3); LastCashResult = FString::Printf(TEXT("cash buy account=%s pkg=%d result=3 reason=coin_index_%d_esperado_%d"), *Account, PackageMain, CoinIndex, Pkg->CoinIndex); return; }
	int64 CostC = 0, CostP = 0, CostG = 0;
	int32 CompCount = 0;
	for (int32 n = 0; n < 10; ++n) { if (Pkg->ComponentBase[n] != 0) { ++CompCount; } }
	const bool bPackage = (ProductMain == 0);
	const FCashProductCfg* Single = nullptr;
	if (bPackage) { CashCostFor(Pkg->CoinIndex, Pkg->CoinValue, CostC, CostP, CostG); }
	else
	{
		Single = FindCashProductByMain(ProductMain);
		if (!Single) { SendCashBuyResult(*Sess, 3); LastCashResult = FString::Printf(TEXT("cash buy account=%s pkg=%d prod=%d result=3 reason=produto_inexistente"), *Account, PackageMain, ProductMain); return; }
		CashCostFor(Pkg->CoinIndex, Single->CoinValue, CostC, CostP, CostG);
	}
	if (CostC > WCoinC || CostP > WCoinP || CostG > GoblinPoint) { SendCashBuyResult(*Sess, 1); LastCashResult = FString::Printf(TEXT("cash buy account=%s pkg=%d prod=%d result=1 reason=saldo_insuficiente cost=%lld/%lld/%lld have=%d/%d/%d"), *Account, PackageMain, ProductMain, CostC, CostP, CostG, WCoinC, WCoinP, GoblinPoint); return; }
	const int32 Need = bPackage ? CompCount : 1;
	if (ItemCount + Need > 45) { SendCashBuyResult(*Sess, 2); LastCashResult = FString::Printf(TEXT("cash buy account=%s pkg=%d prod=%d result=2 reason=cash_inventory_cheio count=%d need=%d"), *Account, PackageMain, ProductMain, ItemCount, Need); return; }
	int32 Inserted = 0;
	if (bPackage)
	{
		for (int32 n = 0; n < 10; ++n)
		{
			if (Pkg->ComponentBase[n] == 0) { continue; }
			const FCashProductCfg* Prod = (Pkg->ComponentMain[n] == 0) ? FindCashProductByBase(Pkg->ComponentBase[n]) : FindCashProductByMain(Pkg->ComponentMain[n]);
			if (!Prod) { continue; }
			FCashReconItem It; It.Base = Prod->BaseIndex; It.Main = Prod->MainIndex; It.Package = Pkg->MainIndex; It.Coin = static_cast<double>(Prod->CoinValue); It.ProductType = 80;
			SendDataCashInsertItemFull(Account, FString(), 83, Pkg->MainIndex, It, FString(), FString());
			St.Items.Add(It);
			++Inserted;
		}
	}
	else
	{
		FCashReconItem It; It.Base = Single->BaseIndex; It.Main = Single->MainIndex; It.Package = Pkg->MainIndex; It.Coin = static_cast<double>(Single->CoinValue); It.ProductType = 80;
		SendDataCashInsertItemFull(Account, FString(), 83, Pkg->MainIndex, It, FString(), FString());
		St.Items.Add(It);
		++Inserted;
	}
	SendCashBuyResult(*Sess, 0);
	if (CostC > 0 || CostP > 0 || CostG > 0) { SendDataCashSavePointTo(false, Index, Account, FString(), CostC, CostP, CostG); }
	if (Pkg->BonusGP > 0) { SendDataCashSavePointTo(true, Index, Account, FString(), 0, 0, Pkg->BonusGP); }
	St.WCoinC = FMath::Max<int64>(0, static_cast<int64>(WCoinC) - CostC);
	St.WCoinP = FMath::Max<int64>(0, static_cast<int64>(WCoinP) - CostP);
	St.GoblinPoint = FMath::Max<int64>(0, static_cast<int64>(GoblinPoint) - CostG) + Pkg->BonusGP;
	SendCashWalletToClient(*Sess, St.WCoinC, St.WCoinP, St.GoblinPoint);
	LastCashResult = FString::Printf(TEXT("cash buy ok account=%s pkg=%d cat=%d prod=%d item=%d coin=%d resultado=0 inserted=%d cost=%lld/%lld/%lld bonusGP=%d saldo=%lld/%lld/%lld"), *Account, PackageMain, Category, ProductMain, ItemIndex, CoinIndex, Inserted, CostC, CostP, CostG, Pkg->BonusGP, St.WCoinC, St.WCoinP, St.GoblinPoint);
}

void UAoaGameServerSubsystem::HandleDataCashGift(const uint8* P, int32 Size)
{
	if (Size < 280) { return; }
	const int32 Index = GetLE16(P + 5);
	const FString Account = AoaGuildWire::ReadFixed(P + 7, 11);
	const uint8 DsResult = P[18];
	const int32 PackageMain = static_cast<int32>(GetLE32(P + 19));
	const int32 Category = static_cast<int32>(GetLE32(P + 23));
	const int32 ProductMain = static_cast<int32>(GetLE32(P + 27));
	const int32 SaleZone = static_cast<int32>(GetLE32(P + 31));
	const int32 ItemIndex = static_cast<int32>(GetLE16(P + 35));
	const int32 CoinIndex = static_cast<int32>(GetLE32(P + 37));
	const FString GiftName = AoaGuildWire::ReadFixed(P + 42, 11);
	const FString GiftText = AoaGuildWire::ReadFixed(P + 53, 200);
	const FString GiftAccount = AoaGuildWire::ReadFixed(P + 253, 11);
	const int32 WCoinC = static_cast<int32>(GetLE32(P + 264));
	const int32 WCoinP = static_cast<int32>(GetLE32(P + 268));
	const int32 GoblinPoint = static_cast<int32>(GetLE32(P + 272));
	const int32 ItemCount = static_cast<int32>(GetLE32(P + 276));
	if (Account.IsEmpty()) { return; }
	const FString Key = Account.ToLower();
	FCashAccountState& St = CashByAccount.FindOrAdd(Key);
	St.WCoinC = WCoinC; St.WCoinP = WCoinP; St.GoblinPoint = GoblinPoint; St.bLoaded = true;
	FClientSession* Sess = FindCashSessionByAccount(Account);
	if (!Sess || !Sess->bCashShopOpen) { if (Sess) { SendCashGiftResult(*Sess, 3); } LastCashResult = FString::Printf(TEXT("cash gift account=%s result=3 reason=interface_fechada"), *Account); return; }
	const FCashPackageCfg* Pkg = FindCashPackageByMain(PackageMain);
	if (!Pkg || DsResult != 0 || GiftAccount.IsEmpty()) { SendCashGiftResult(*Sess, 3); LastCashResult = FString::Printf(TEXT("cash gift account=%s pkg=%d giftName=%s result=3 reason=pacote_ou_destino_invalido dsResult=%d"), *Account, PackageMain, *GiftName, static_cast<int32>(DsResult)); return; }
	if (Pkg->CoinIndex != CoinIndex) { SendCashGiftResult(*Sess, 3); LastCashResult = FString::Printf(TEXT("cash gift account=%s pkg=%d result=3 reason=coin_index"), *Account, PackageMain); return; }
	int64 CostC = 0, CostP = 0, CostG = 0;
	int32 CompCount = 0;
	for (int32 n = 0; n < 10; ++n) { if (Pkg->ComponentBase[n] != 0) { ++CompCount; } }
	const bool bPackage = (ProductMain == 0);
	const FCashProductCfg* Single = nullptr;
	if (bPackage) { CashCostFor(Pkg->CoinIndex, Pkg->CoinValue, CostC, CostP, CostG); }
	else
	{
		Single = FindCashProductByMain(ProductMain);
		if (!Single) { SendCashGiftResult(*Sess, 3); LastCashResult = FString::Printf(TEXT("cash gift account=%s pkg=%d prod=%d result=3 reason=produto_inexistente"), *Account, PackageMain, ProductMain); return; }
		CashCostFor(Pkg->CoinIndex, Single->CoinValue, CostC, CostP, CostG);
	}
	if (CostC > WCoinC || CostP > WCoinP || CostG > GoblinPoint) { SendCashGiftResult(*Sess, 1); LastCashResult = FString::Printf(TEXT("cash gift account=%s pkg=%d prod=%d result=1 reason=saldo_insuficiente"), *Account, PackageMain, ProductMain); return; }
	const int32 Need = bPackage ? CompCount : 1;
	if (ItemCount + Need > 45) { SendCashGiftResult(*Sess, 2); LastCashResult = FString::Printf(TEXT("cash gift account=%s pkg=%d prod=%d gift=%s result=2 reason=cash_gift_inventario_cheio count=%d need=%d"), *Account, PackageMain, ProductMain, *GiftAccount, ItemCount, Need); return; }
	const FString SenderName = SessionCharName(*Sess);
	int32 Inserted = 0;
	if (bPackage)
	{
		for (int32 n = 0; n < 10; ++n)
		{
			if (Pkg->ComponentBase[n] == 0) { continue; }
			const FCashProductCfg* Prod = (Pkg->ComponentMain[n] == 0) ? FindCashProductByBase(Pkg->ComponentBase[n]) : FindCashProductByMain(Pkg->ComponentMain[n]);
			if (!Prod) { continue; }
			FCashReconItem It; It.Base = Prod->BaseIndex; It.Main = Prod->MainIndex; It.Package = Pkg->MainIndex; It.Coin = static_cast<double>(Prod->CoinValue); It.ProductType = 80;
			SendDataCashInsertItemFull(Account, GiftAccount, 71, Pkg->MainIndex, It, SenderName, GiftText);
			++Inserted;
		}
	}
	else
	{
		FCashReconItem It; It.Base = Single->BaseIndex; It.Main = Single->MainIndex; It.Package = Pkg->MainIndex; It.Coin = static_cast<double>(Single->CoinValue); It.ProductType = 80;
		SendDataCashInsertItemFull(Account, GiftAccount, 71, Pkg->MainIndex, It, SenderName, GiftText);
		++Inserted;
	}
	SendCashGiftResult(*Sess, 0);
	if (CostC > 0 || CostP > 0 || CostG > 0) { SendDataCashSavePointTo(false, Index, Account, FString(), CostC, CostP, CostG); }
	if (Pkg->BonusGP > 0) { SendDataCashSavePointTo(true, Index, Account, FString(), 0, 0, Pkg->BonusGP); }
	St.WCoinC = FMath::Max<int64>(0, static_cast<int64>(WCoinC) - CostC);
	St.WCoinP = FMath::Max<int64>(0, static_cast<int64>(WCoinP) - CostP);
	St.GoblinPoint = FMath::Max<int64>(0, static_cast<int64>(GoblinPoint) - CostG) + Pkg->BonusGP;
	SendCashWalletToClient(*Sess, St.WCoinC, St.WCoinP, St.GoblinPoint);
	LastCashResult = FString::Printf(TEXT("cash gift ok account=%s pkg=%d cat=%d prod=%d item=%d coin=%d saleZone=%d giftName=%s gift=%s text=%s inserted=%d cost=%lld/%lld/%lld saldo=%lld/%lld/%lld"), *Account, PackageMain, Category, ProductMain, ItemIndex, CoinIndex, SaleZone, *GiftName, *GiftAccount, *GiftText.Left(40), Inserted, CostC, CostP, CostG, St.WCoinC, St.WCoinP, St.GoblinPoint);
}

void UAoaGameServerSubsystem::HandleDataCashNum(const uint8* P, int32 Size)
{
	if (Size < 32) { return; }
	const FString Account = AoaGuildWire::ReadFixed(P + 7, 11);
	const uint8 DsResult = P[18];
	const int32 InventoryPage = static_cast<int32>(GetLE32(P + 19));
	const int32 InventoryType = P[23];
	const int32 ItemCount = static_cast<int32>(GetLE32(P + 24));
	const int32 PageCount = static_cast<int32>(GetLE32(P + 28));
	if (Account.IsEmpty()) { return; }
	FClientSession* Sess = FindCashSessionByAccount(Account);
	if (DsResult == 0 && (InventoryType == 71 || InventoryType == 83))
	{
		int32 CurPage = InventoryPage;
		const int32 MaxPage = (ItemCount == 0) ? 0 : ((ItemCount - 1) / 9) + 1;
		if (CurPage == 0 && MaxPage > 0) { CurPage = 1; }
		if (CurPage > MaxPage) { CurPage = MaxPage; }
		if (Sess)
		{
			SendCashItemNum(*Sess, ItemCount, PageCount, CurPage, MaxPage);
			const int32 N = FMath::Clamp(PageCount, 0, FMath::Min(9, (Size - 32) / 240));
			for (int32 i = 0; i < N; ++i) { SendCashInventoryItem(*Sess, InventoryType == 71 ? 0x0E : 0x0D, P + 32 + i * 240, InventoryType == 71); }
		}
		LastCashResult = FString::Printf(TEXT("cash item num account=%s type=%d page=%d/%d count=%d pageCount=%d"), *Account, InventoryType, CurPage, MaxPage, ItemCount, PageCount);
	}
	else
	{
		LastCashResult = FString::Printf(TEXT("cash item num account=%s type=%d result=%d"), *Account, InventoryType, static_cast<int32>(DsResult));
	}
}

void UAoaGameServerSubsystem::HandleDataCashUse(const uint8* P, int32 Size)
{
	if (Size < 270) { return; }
	const FString Account = AoaGuildWire::ReadFixed(P + 7, 11);
	const uint8 DsResult = P[18];
	const int32 BaseCode = static_cast<int32>(GetLE32(P + 19));
	const int32 MainCode = static_cast<int32>(GetLE32(P + 23));
	const int32 ProductMain = static_cast<int32>(GetLE32(P + 46));
	if (Account.IsEmpty()) { return; }
	FClientSession* Sess = FindCashSessionByAccount(Account);
	if (!Sess) { return; }
	if (DsResult != 0 || !Sess->bCashShopOpen) { SendCashUseResult(*Sess, 1); LastCashResult = FString::Printf(TEXT("cash use account=%s base=%d main=%d result=1 reason=ds_result_%d_ou_interface_fechada"), *Account, BaseCode, MainCode, static_cast<int32>(DsResult)); return; }
	const FCashProductCfg* Prod = FindCashProductByMain(ProductMain);
	if (!Prod) { SendCashUseResult(*Sess, 1); LastCashResult = FString::Printf(TEXT("cash use account=%s base=%d main=%d prod=%d result=1 reason=produto_inexistente"), *Account, BaseCode, MainCode, ProductMain); return; }
	const int32 Idx = Prod->ItemIndex;
	// original: itens especiais de efeito (cartas de criacao 14,91/97/98/169, rebuild master 14,114, expansao inventario 14,162, armazem 14,163, nivel de conta 13,124)
	const bool bSpecial = (Idx == 7259 || Idx == 7265 || Idx == 7266 || Idx == 7282 || Idx == 7330 || Idx == 7331 || Idx == 7337 || Idx == 6780);
	if (bSpecial)
	{
		SendCashUseResult(*Sess, 1);
		LastCashResult = FString::Printf(TEXT("cash use account=%s base=%d main=%d prod=%d item=%d result=1 reason=efeito_especial_nao_suportado"), *Account, BaseCode, MainCode, ProductMain, Idx);
		return;
	}
	const FString Name = SessionCharName(*Sess);
	FCharRecord* CharRec = FindMutableCharRecord(Name);
	if (!CharRec) { SendCashUseResult(*Sess, 1); LastCashResult = FString::Printf(TEXT("cash use account=%s name=%s result=1 reason=personagem_nao_encontrado"), *Account, *Name); return; }
	CharRec->EnsureInventory();
	int32 FreeSlot = -1;
	for (int32 S = 12; S < 249; ++S) { if (AoaItemRow::IsEmpty(CharRec->Inventory.GetData() + S * 16)) { FreeSlot = S; break; } }
	if (FreeSlot < 0) { SendCashUseResult(*Sess, 1); LastCashResult = FString::Printf(TEXT("cash use account=%s name=%s prod=%d result=1 reason=inventario_cheio"), *Account, *Name, ProductMain); return; }
	FAoaItemEnhancement Enh;
	Enh.UpgradeLevel = FMath::Clamp(Prod->ItemLevel, 0, 15);
	Enh.Skill = Prod->Option1 != 0 ? 1 : 0;
	Enh.Luck = Prod->Option2 != 0 ? 1 : 0;
	Enh.AddOption = FMath::Clamp(Prod->Option3, 0, 7);
	Enh.Excellent = FMath::Clamp(Prod->NewOption, 0, 63);
	Enh.SetOption = FMath::Max(0, Prod->SetOption);
	Enh.HarmonyOption = FMath::Max(0, Prod->HarmonyOption);
	Enh.ItemOptionEx = FMath::Max(0, Prod->OptionEx);
	Enh.SocketOptions.SetNum(5);
	for (int32 s = 0; s < 5; ++s) { Enh.SocketOptions[s] = static_cast<uint8>(FMath::Clamp(Prod->SocketOption[s], 0, 255)); }
	Enh.SocketBonus = 255;
	const int32 Qty = Prod->ItemQuantity > 0 ? Prod->ItemQuantity : 1;
	AoaItemRow::Encode(CharRec->Inventory.GetData() + FreeSlot * 16, Idx, Qty, Enh);
	SendCashUseResult(*Sess, 0);
	SendDataCashDeleteItemFull(Account, FString(), BaseCode, MainCode);
	if (FCashAccountState* St = CashByAccount.Find(Account.ToLower()))
	{
		const int32 BaseIdx = static_cast<int32>(GetLE32(P + 42));
		St->Items.RemoveAll([BaseIdx, ProductMain](const FCashReconItem& X) { return X.Base == BaseIdx && X.Main == ProductMain; });
	}
	HandleCharacterItems(*Sess);
	SaveAccounts();
	++CounterCashItemUses;
	LastCashResult = FString::Printf(TEXT("cash use ok account=%s name=%s base=%d main=%d prod=%d item=%d qty=%d slot=%d lv=%d skill=%d luck=%d opt=%d exc=0x%02X set=%d harm=%d ex=0x%02X result=0"), *Account, *Name, BaseCode, MainCode, ProductMain, Idx, Qty, FreeSlot, Enh.UpgradeLevel, Enh.Skill, Enh.Luck, Enh.AddOption, Enh.Excellent, Enh.SetOption, Enh.HarmonyOption, Enh.ItemOptionEx);
}

void UAoaGameServerSubsystem::HandleDataCashPeriodic(const uint8* P, int32 Size)
{
	if (Size < 19) { return; }
	const int32 Index = GetLE16(P + 5);
	const FString Account = AoaGuildWire::ReadFixed(P + 7, 11);
	const int32 Count = FMath::Clamp(static_cast<int32>(P[18]), 0, FMath::Max(0, (Size - 19) / 9));
	for (int32 n = 0; n < Count; ++n)
	{
		const uint8* E = P + 19 + n * 9;
		const uint32 Serial = GetLE32(E + 1);
		const uint32 Time = GetLE32(E + 5);
		CashPeriodicItems.Add(Serial, Time);
	}
	FClientSession* Sess = FindCashSessionByAccount(Account);
	if (Sess)
	{
		// PMSG_CASH_SHOP_PERIODIC_ITEM_COUNT_SEND (C1 05 D2 11 count) + PMSG_CASH_SHOP_PERIODIC_ITEM_SEND (C1 0C D2 12 index u16, slot u16, time u32)
		{
			TArray<uint8> R; R.SetNumZeroed(5);
			R[0] = 0xC1; R[1] = 5; R[2] = 0xD2; R[3] = 0x11; R[4] = static_cast<uint8>(FMath::Clamp(CashPeriodicItems.Num(), 0, 255));
			SendPlainOrC4(*Sess, R);
		}
		for (int32 n = 0; n < Count; ++n)
		{
			const uint8* E = P + 19 + n * 9;
			TArray<uint8> R; R.SetNumZeroed(12);
			R[0] = 0xC1; R[1] = 12; R[2] = 0xD2; R[3] = 0x12;
			PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
			PutLE16(R, 6, static_cast<uint16>(E[0]));
			PutLE32(R, 8, GetLE32(E + 5));
			SendPlainOrC4(*Sess, R);
		}
	}
	LastCashResult = FString::Printf(TEXT("cash periodic account=%s entries=%d total=%d"), *Account, Count, CashPeriodicItems.Num());
}

void UAoaGameServerSubsystem::HandleDataCashReceivePoint(const uint8* P, int32 Size)
{
	if (Size < 41) { return; }
	const FString Account = AoaGuildWire::ReadFixed(P + 6, 11);
	const uint32 CallbackFunc = GetLE32(P + 17), CallbackArg1 = GetLE32(P + 21), CallbackArg2 = GetLE32(P + 25);
	const int32 WCoinC = static_cast<int32>(GetLE32(P + 29));
	const int32 WCoinP = static_cast<int32>(GetLE32(P + 33));
	const int32 GoblinPoint = static_cast<int32>(GetLE32(P + 37));
	if (Account.IsEmpty()) { return; }
	FCashAccountState& St = CashByAccount.FindOrAdd(Account.ToLower());
	St.WCoinC = WCoinC; St.WCoinP = WCoinP; St.GoblinPoint = GoblinPoint; St.bLoaded = true;
	FClientSession* Sess = FindCashSessionByAccount(Account);
	if (Sess && CallbackFunc == 0) { SendCashWalletToClient(*Sess, St.WCoinC, St.WCoinP, St.GoblinPoint); }
	LastCashResult = FString::Printf(TEXT("cash receive point account=%s callback=%u arg1=%u arg2=%u wcoin_c=%d wcoin_p=%d goblin=%d"), *Account, CallbackFunc, CallbackArg1, CallbackArg2, WCoinC, WCoinP, GoblinPoint);
}

FString UAoaGameServerSubsystem::GiveCashTo(const FString& Account, int64 WCoinC, int64 WCoinP, int64 GoblinPoint)
{
	FAccountRecord* Acc = nullptr;
	for (FAccountRecord& A : Accounts) { if (A.Account.Equals(Account, ESearchCase::IgnoreCase)) { Acc = &A; break; } }
	if (!Acc) { return FString::Printf(TEXT("cashgive=0 reason=conta_nao_encontrada account=%s"), *Account); }
	int32 Index = 1;
	if (FClientSession* Sess = FindCashSessionByAccount(Acc->Account)) { Index = Sess->GuildIndex > 0 ? Sess->GuildIndex : 1; }
	SendDataCashSavePointTo(true, Index, Acc->Account, FString(), WCoinC, WCoinP, GoblinPoint);
	// 18:06 receive point com CallbackFunc=0 atualiza o espelho e devolve D2:01 ao cliente
	{
		TArray<uint8> R; R.SetNumZeroed(29);
		R[0] = 0xC1; R[1] = 29; R[2] = 0x18; R[3] = 0x06;
		PutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
		AoaGuildWire::WriteFixed(R, 6, 11, Acc->Account);
		PutLE32(R, 17, 0); PutLE32(R, 21, static_cast<uint32>(FMath::Max<int64>(0, WCoinC))); PutLE32(R, 25, static_cast<uint32>(FMath::Max<int64>(0, WCoinP)));
		SendToDataServer(R);
	}
	return FString::Printf(TEXT("cashgive=1 account=%s add=%lld/%lld/%lld index=%d"), *Acc->Account, WCoinC, WCoinP, GoblinPoint, Index);
}

FString UAoaGameServerSubsystem::CashPeriodicDev(const FString& Account, const FString& Action, int32 Serial, int32 Time)
{
	const uint32 USerial = static_cast<uint32>(FMath::Max(0, Serial));
	const uint32 UTime = static_cast<uint32>(FMath::Max(0, Time));
	const FString Act = Action.ToLower();
	FString TargetAccount = Account;
	int32 Index = 1;
	FClientSession* Sess = FindCashSessionByAccount(Account);
	if (Sess)
	{
		if (TargetAccount.IsEmpty()) { if (FAccountRecord* A = CurrentAccount(*Sess)) { TargetAccount = A->Account; } }
		Index = Sess->GuildIndex > 0 ? Sess->GuildIndex : 1;
	}
	if (Act == TEXT("add"))
	{
		CashPeriodicItems.Add(USerial, UTime);
		return FString::Printf(TEXT("cashperiodic add serial=%u time=%u total=%d"), USerial, UTime, CashPeriodicItems.Num());
	}
	if (Act == TEXT("get"))
	{
		if (TargetAccount.IsEmpty()) { return TEXT("cashperiodic get=0 reason=conta_ausente"); }
		SendDataCashPeriodicItemGet(TargetAccount, Index);
		return FString::Printf(TEXT("cashperiodic get account=%s index=%d run=%d"), *TargetAccount, Index, CashPeriodicItems.Num());
	}
	if (Act == TEXT("save"))
	{
		if (TargetAccount.IsEmpty()) { return TEXT("cashperiodic save=0 reason=conta_ausente"); }
		SendDataCashPeriodicItemSave(TargetAccount, Index);
		return FString::Printf(TEXT("cashperiodic save account=%s index=%d run=%d"), *TargetAccount, Index, CashPeriodicItems.Num());
	}
	return FString::Printf(TEXT("cashperiodic total=%d"), CashPeriodicItems.Num());
}

FString UAoaGameServerSubsystem::GetCashClientSummary(const FString& Account) const
{
	if (!Account.IsEmpty())
	{
		const FCashAccountState* S = CashByAccount.Find(Account.ToLower());
		if (!S) { return FString::Printf(TEXT("cashclient account=%s sem_estado"), *Account); }
		int32 Open = 0;
		for (const FClientSession& Sess : Sessions) { if (Sess.State == 2 && Sess.bCashShopOpen) { ++Open; } }
		return FString::Printf(TEXT("cashclient account=%s loaded=%d wcoin_c=%lld wcoin_p=%lld goblin=%lld items=%d openSessions=%d periodic=%d products=%d packages=%d counters open=%d buys=%d gifts=%d nums=%d uses=%d periodicCalls=%d clientPoints=%d"),
			*Account, S->bLoaded ? 1 : 0, S->WCoinC, S->WCoinP, S->GoblinPoint, S->Items.Num(), Open, CashPeriodicItems.Num(), CashProductsByMain.Num(), CashPackagesByMain.Num(),
			CounterCashOpen, CounterCashBuys, CounterCashGifts, CounterCashItemNums, CounterCashItemUses, CounterCashPeriodic, CounterCashClientPoints);
	}
	return FString::Printf(TEXT("cashclient accounts=%d products=%d packages=%d periodic=%d enabled=%d script=%d.%d.%d banner=%d.%d.%d"), CashByAccount.Num(), CashProductsByMain.Num(), CashPackagesByMain.Num(), CashPeriodicItems.Num(), bCashShopEnabled ? 1 : 0,
		CashShopScriptVersion[0], CashShopScriptVersion[1], CashShopScriptVersion[2], CashShopBannerVersion[0], CashShopBannerVersion[1], CashShopBannerVersion[2]);
}


// ================================================================ UE-CP-115: loja de NPC original (0x30/0x31 lista; 0x32 compra; 0x33 venda)
void UAoaGameServerSubsystem::LoadItemValueConfig()
{
	ItemValues.Reset();
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("item_value.json"));
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(Path, Root)) { return; }
	const TArray<TSharedPtr<FJsonValue>>* Rows = nullptr;
	if (!Root->TryGetArrayField(TEXT("rows"), Rows) || !Rows) { return; }
	for (const TSharedPtr<FJsonValue>& RV : *Rows)
	{
		const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
		if (!RO.IsValid()) { continue; }
		FItemValueRow R;
		R.Index = JInt(RO, TEXT("index"), 0);
		R.Level = JInt(RO, TEXT("level"), -1);
		R.Grade = JInt(RO, TEXT("grade"), -1);
		R.BuyValue = static_cast<int64>(JNum(RO, TEXT("buyValue"), 0.0));
		R.Coin1 = JInt(RO, TEXT("coin1"), 0);
		R.Coin2 = JInt(RO, TEXT("coin2"), 0);
		R.Coin3 = JInt(RO, TEXT("coin3"), 0);
		R.SellValue = static_cast<int64>(JNum(RO, TEXT("sellValue"), 0.0));
		R.SellCoin1 = JInt(RO, TEXT("sellCoin1"), 0);
		R.SellCoin2 = JInt(RO, TEXT("sellCoin2"), 0);
		R.SellCoin3 = JInt(RO, TEXT("sellCoin3"), 0);
		if (R.Index > 0) { ItemValues.Add(R); }
	}
}

void UAoaGameServerSubsystem::ComputeShopPrice(int32 ItemId, int32 ItemLevel, int32 UpgradeLevel, int32 Skill, int32 Luck, int32 AddOption, int32 Excellent, int32 SocketCount, bool b380, int32 DefLevel, int32 DefSlot, int32 DefDurability, int32 DefValue, int64& OutBuy, int64& OutSell) const
{
	// original CItem::Value (Item.cpp) + CItemValue::GetItemValueComplete/GetItemValue (ItemValue.txt)
	OutBuy = 0; OutSell = 0;
	auto RoundMoney = [](int64 V) -> int64
	{
		if (V >= 1000) { return (V / 100) * 100; }
		if (V >= 100) { return (V / 10) * 10; }
		if (V >= 10) { return (V / 10) * 10; }
		return V;
	};
	const FItemValueRow* Found = nullptr;
	for (const FItemValueRow& R : ItemValues)
	{
		if (R.Index == ItemId && R.Level == ItemLevel && R.Grade == Excellent) { Found = &R; break; }
	}
	if (!Found)
	{
		for (const FItemValueRow& R : ItemValues)
		{
			if (R.Index == ItemId && (R.Level == -1 || R.Level == ItemLevel) && (R.Grade == -1 || R.Grade == Excellent)) { Found = &R; break; }
		}
	}
	if (Found)
	{
		OutBuy = RoundMoney(FMath::Max<int64>(0, Found->BuyValue));
		OutSell = RoundMoney(Found->SellValue > 0 ? Found->SellValue : (FMath::Max<int64>(0, Found->BuyValue) / 3));
		return;
	}
	const int32 Section = ItemId / 512;
	int64 Price = 0;
	if (Section == 14)
	{
		// ItemInfo.Value da secao 14 (extraido em damageMin no items.json); jewels 14,0..8 usam Value^2 * 10 / 12
		const int64 Value = FMath::Max<int32>(1, DefValue);
		Price = (Value * Value * 10) / 12;
		if (ItemId >= 14 * 512 && ItemId <= 14 * 512 + 8)
		{
			if (ItemId == 14 * 512 + 3 || ItemId == 14 * 512 + 6) { Price *= 2; }
			Price *= static_cast<int64>(1ULL << FMath::Clamp(ItemLevel, 0, 15));
			Price *= FMath::Max<int32>(1, DefDurability);
		}
		if (Price <= 0) { Price = FMath::Max<int64>(1, Value * 10); }
	}
	else
	{
		int64 Lv = static_cast<int64>(DefLevel) + static_cast<int64>(UpgradeLevel) * 3;
		if (Excellent != 0 && ItemId < 12 * 512) { Lv += 25; }
		if (Section == 12)
		{
			Price = (Lv * Lv * Lv) + 100;
		}
		else
		{
			switch (FMath::Clamp(UpgradeLevel, 0, 15))
			{
			case 5: Lv += 4; break;
			case 6: Lv += 10; break;
			case 7: Lv += 25; break;
			case 8: Lv += 45; break;
			case 9: Lv += 65; break;
			case 10: Lv += 95; break;
			case 11: Lv += 135; break;
			case 12: Lv += 185; break;
			case 13: Lv += 245; break;
			case 14: Lv += 305; break;
			case 15: Lv += 365; break;
			default: break;
			}
			Price = (((Lv + 40) * Lv * Lv) / 8) + 100;
		}
		if (Skill != 0) { Price += (Price * 150) / 100; }
		if (Luck != 0) { Price += (Price * 25) / 100; }
		const int32 AddPct[5] = { 0, 60, 140, 280, 560 };
		const int32 AddIdx = FMath::Clamp(AddOption, 0, 4);
		if (AddIdx > 0) { Price += (Price * AddPct[AddIdx]) / 100; }
		if (Excellent != 0)
		{
			int32 Bits = 0;
			for (int32 b = 0; b < 6; ++b) { if ((Excellent & (1 << b)) != 0) { ++Bits; } }
			for (int32 b = 0; b < Bits; ++b) { Price += (ItemId < 12 * 512) ? Price : ((Price * 25) / 100); }
		}
		if (b380) { Price += (Price * 16) / 100; }
		if (SocketCount > 0) { Price += (Price * SocketCount * 80) / 100; }
	}
	OutBuy = RoundMoney(Price);
	OutSell = RoundMoney(Price / 3);
}

void UAoaGameServerSubsystem::EncodeShopItemInfo12(const FAoaGameShopItemRecord& It, uint8* Out12) const
{
	FMemory::Memzero(Out12, 12);
	const int32 Idx = It.ItemId;
	const int32 Level = FMath::Clamp(It.Level, 0, 15);
	const int32 Skill = It.Skill != 0 ? 1 : 0;
	const int32 Luck = It.Luck != 0 ? 1 : 0;
	const int32 Option = FMath::Clamp(It.Option, 0, 7);
	Out12[0] = static_cast<uint8>(Idx & 0xFF);
	Out12[1] = static_cast<uint8>(((Level & 0x0F) << 3) | (Skill << 7) | (Luck << 2) | (Option & 3));
	Out12[2] = static_cast<uint8>(It.Dur > 0 ? FMath::Clamp(It.Dur, 0, 255) : 0xFF);
	Out12[3] = static_cast<uint8>((((Idx & 0x100) >> 1) & 0x80) | ((Option > 3 ? 1 : 0) << 6) | (FMath::Clamp(It.Excellent, 0, 63) & 0x3F));
	Out12[4] = 0; // SetOption
	Out12[5] = static_cast<uint8>((Idx & 0x1E00) >> 5);
	Out12[6] = 0; // Harmony / SocketBonus
	FMemory::Memset(Out12 + 7, 0xFF, 5);
}

void UAoaGameServerSubsystem::SendShopBuyResult(FClientSession& Session, uint8 Result, const uint8* ItemInfo12)
{
	// PMSG_ITEM_BUY_SEND: C1 10 32 result ItemInfo[12]
	TArray<uint8> R; R.SetNumZeroed(16);
	R[0] = 0xC1; R[1] = 16; R[2] = 0x32; R[3] = Result;
	if (ItemInfo12) { FMemory::Memcpy(R.GetData() + 4, ItemInfo12, 12); }
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendShopSellResult(FClientSession& Session, uint8 Result, int64 Money)
{
	// PMSG_ITEM_SELL_SEND: C1 08 33 result money LE32
	TArray<uint8> R; R.SetNumZeroed(8);
	R[0] = 0xC1; R[1] = 8; R[2] = 0x33; R[3] = Result;
	PutLE32(R, 4, static_cast<uint32>(FMath::Clamp<int64>(Money, 0, 0xFFFFFFFFLL)));
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::HandleShopBuy(FClientSession& Session, const uint8* P, int32 Size)
{
	// original CItemManager::CGItemBuyRecv (0x32): Interface.type == INTERFACE_SHOP, TargetShopNumber, item no slot da loja, Zen + taxa, entrega no inventario
	if (Size < 4 || Session.State != 2) { return; }
	const uint8 ShopSlot = P[3];
	uint8 ZeroInfo[12]; FMemory::Memset(ZeroInfo, 0xFF, 12);
	FAccountRecord* Acc = CurrentAccount(Session);
	const FString CharName = SessionCharName(Session);
	FCharRecord* CharRec = FindMutableCharRecord(CharName);
	if (!Acc || !CharRec) { SendShopBuyResult(Session, 0xFF, ZeroInfo); return; }
	auto Fail = [this, &Session, &CharName, &ZeroInfo](const TCHAR* Reason)
	{
		SendShopBuyResult(Session, 0xFF, ZeroInfo);
		++CounterShopBuyFails;
		LastShopResult = FString::Printf(TEXT("shop buy fail name=%s slot_shop interface=%d reason=%s"), *CharName, Session.InterfaceType, Reason);
	};
	if (!bShopEnabled) { Fail(TEXT("loja_desabilitada")); return; }
	if (Session.InterfaceType != 1 || Session.TargetShopId < 0) { Fail(TEXT("interface_nao_e_loja")); return; }
	UWorld* W = GetWorld();
	UAoaGameDataSubsystem* GD = W ? W->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	FAoaGameShopRecord Shop;
	if (!GD || !GD->FindShop(Session.TargetShopId, Shop)) { Fail(TEXT("loja_inexistente")); return; }
	const int32 Idx = static_cast<int32>(ShopSlot);
	if (Idx < 0 || Idx >= Shop.Items.Num()) { Fail(TEXT("slot_fora_da_loja")); return; }
	const FAoaGameShopItemRecord& It = Shop.Items[Idx];
	FAoaGameItemRecord Def;
	const bool bDef = GD->FindItem(It.ItemId, Def);
	const int32 DefLevel = bDef ? Def.Level : 0;
	const int32 DefSlot = bDef ? Def.Slot : 0;
	const int32 DefDur = bDef ? Def.Durability : 0;
	const int32 DefValue = bDef ? Def.DamageMin : 0; // secao 14: items.json guarda ItemInfo.Value em damageMin
	int64 Buy = 0, Sell = 0;
	ComputeShopPrice(It.ItemId, It.Level, It.Level, It.Skill, It.Luck, It.Option, It.Excellent, 0, false, DefLevel, DefSlot, DefDur, DefValue, Buy, Sell);
	const FIntPoint StockKey(Session.TargetShopId, Idx);
	if (!bDef || (It.Stock >= 0 && ShopUnitsSold.FindRef(StockKey) >= It.Stock)) { Fail(TEXT("item_indisponivel")); return; }
	if (It.Price > 0) { Buy = It.Price; }
	const int64 Tax = (Buy * ShopTaxPercent) / 100;
	const int64 Total = Buy + Tax;
	if (Total <= 0) { Fail(TEXT("preco_invalido")); return; }
	if (CharRec->Zen < Total) { Fail(TEXT("zen_insuficiente")); return; }
	CharRec->EnsureInventory();
	int32 FreeSlot = -1;
	for (int32 S = 12; S < 249; ++S) { if (AoaItemRow::IsEmpty(CharRec->Inventory.GetData() + S * 16)) { FreeSlot = S; break; } }
	if (FreeSlot < 0) { Fail(TEXT("inventario_cheio")); return; }
	FAoaItemEnhancement Enh;
	Enh.UpgradeLevel = FMath::Clamp(It.Level, 0, 15);
	Enh.Skill = It.Skill != 0 ? 1 : 0;
	Enh.Luck = It.Luck != 0 ? 1 : 0;
	Enh.AddOption = FMath::Clamp(It.Option, 0, 7);
	Enh.Excellent = FMath::Clamp(It.Excellent, 0, 63);
	Enh.SetOption = 0;
	Enh.HarmonyOption = 0;
	Enh.ItemOptionEx = 0;
	Enh.SocketOptions.SetNum(5);
	for (int32 s = 0; s < 5; ++s) { Enh.SocketOptions[s] = 0xFF; }
	Enh.SocketBonus = 255;
	AoaItemRow::Encode(CharRec->Inventory.GetData() + FreeSlot * 16, It.ItemId, 1, Enh);
	CharRec->Zen -= Total;
	if (It.Stock >= 0) { ++ShopUnitsSold.FindOrAdd(StockKey); }
	++CounterShopBuys;
	SaveAccounts();
	SendServerZenToClient(Session, CharRec->Zen);
	uint8 Info[12];
	EncodeShopItemInfo12(It, Info);
	SendShopBuyResult(Session, static_cast<uint8>(FreeSlot & 0xFF), Info);
	HandleCharacterItems(Session);
	LastShopResult = FString::Printf(TEXT("shop buy ok name=%s shop=%d slot_shop=%d item=%d level=%d skill=%d luck=%d opt=%d exc=0x%02X price=%lld tax=%lld total=%lld zen=%lld inventory_slot=%d result=%d"),
		*CharName, Session.TargetShopId, Idx, It.ItemId, It.Level, Enh.Skill, Enh.Luck, Enh.AddOption, Enh.Excellent, Buy, Tax, Total, CharRec->Zen, FreeSlot, FreeSlot);
}

void UAoaGameServerSubsystem::HandleShopSell(FClientSession& Session, const uint8* P, int32 Size)
{
	// original CItemManager::CGItemSellRecv (0x33): valida interface loja, item no inventario, calcula venda (CItem::Value/3), remove e credita Zen
	if (Size < 4 || Session.State != 2) { return; }
	const uint8 InvSlot = P[3];
	FAccountRecord* Acc = CurrentAccount(Session);
	const FString CharName = SessionCharName(Session);
	FCharRecord* CharRec = FindMutableCharRecord(CharName);
	if (!Acc || !CharRec) { SendShopSellResult(Session, 0, 0); return; }
	auto Fail = [this, &Session, &CharName, &CharRec](const TCHAR* Reason)
	{
		SendShopSellResult(Session, 0, 0);
		++CounterShopSellFails;
		LastShopResult = FString::Printf(TEXT("shop sell fail name=%s interface=%d reason=%s"), *CharName, Session.InterfaceType, Reason);
	};
	if (!bShopEnabled) { Fail(TEXT("loja_desabilitada")); return; }
	if (Session.InterfaceType != 1 || Session.TargetShopId < 0) { Fail(TEXT("interface_nao_e_loja")); return; }
	const int32 Slot = static_cast<int32>(InvSlot);
	if (Slot < 12 || Slot >= 249) { Fail(TEXT("slot_invalido")); return; }
	CharRec->EnsureInventory();
	uint8* Rec = CharRec->Inventory.GetData() + Slot * 16;
	if (AoaItemRow::IsEmpty(Rec)) { Fail(TEXT("slot_vazio")); return; }
	const int32 ItemId = static_cast<int32>(Rec[0]) | (static_cast<int32>(Rec[1]) << 8);
	FAoaItemEnhancement Enh;
	AoaItemRow::Decode(Rec, Enh);
	UWorld* W = GetWorld();
	UAoaGameDataSubsystem* GD = W ? W->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	FAoaGameItemRecord Def;
	const bool bDef = GD && GD->FindItem(ItemId, Def);
	int32 Sockets = 0;
	for (int32 s = 0; s < 5; ++s) { const uint8 Sv = Enh.GetSocket(s); if (Sv != 0xFF && Sv != 0xFE) { ++Sockets; } }
	int64 Buy = 0, Sell = 0;
	ComputeShopPrice(ItemId, Enh.UpgradeLevel, Enh.UpgradeLevel, Enh.Skill, Enh.Luck, Enh.AddOption, Enh.Excellent, Sockets, Enh.Is380(),
		bDef ? Def.Level : 0, bDef ? Def.Slot : 0, bDef ? Def.Durability : 0, bDef ? Def.DamageMin : 0, Buy, Sell);
	FAoaGameShopRecord ActiveShop;
	if (!bDef) { Fail(TEXT("item_desconhecido")); return; }
	if (GD->FindShop(Session.TargetShopId, ActiveShop))
	{
		for (const auto& Entry : ActiveShop.Items)
		{
			if (Entry.ItemId == ItemId && Entry.SellPrice >= 0 && Entry.Level == Enh.UpgradeLevel &&
				Entry.Luck == Enh.Luck && Entry.Skill == Enh.Skill && Entry.Option == Enh.AddOption &&
				Entry.Excellent == Enh.Excellent)
			{
				Sell = Entry.SellPrice;
				break;
			}
		}
	}
	if (Sell <= 0) { Fail(TEXT("item_sem_valor_de_venda")); return; }
	const int64 MaxZen = 2000000000LL;
	if (CharRec->Zen > MaxZen - Sell) { Fail(TEXT("limite_zen")); return; }
	AoaItemRow::Clear(Rec);
	CharRec->Zen = FMath::Min<int64>(MaxZen, CharRec->Zen + Sell);
	++CounterShopSells;
	SaveAccounts();
	SendServerZenToClient(Session, CharRec->Zen);
	SendShopSellResult(Session, 1, CharRec->Zen);
	HandleCharacterItems(Session);
	LastShopResult = FString::Printf(TEXT("shop sell ok name=%s shop=%d slot=%d item=%d up=%d skill=%d luck=%d add=%d exc=0x%02X buy=%lld sell=%lld zen=%lld result=1"),
		*CharName, Session.TargetShopId, Slot, ItemId, Enh.UpgradeLevel, Enh.Skill, Enh.Luck, Enh.AddOption, Enh.Excellent, Buy, Sell, CharRec->Zen);
}

FString UAoaGameServerSubsystem::GetShopTradeSummary() const
{
	FString SessionsText;
	for (const FClientSession& S : Sessions)
	{
		if (S.State != 2) { continue; }
		SessionsText += FString::Printf(TEXT("[%s interface=%d shop=%d cashOpen=%d] "), *SessionCharName(S), S.InterfaceType, S.TargetShopId, S.bCashShopOpen ? 1 : 0);
	}
	return FString::Printf(TEXT("shop enabled=%d tax=%d itemValues=%d opens=%d buys=%d buyFails=%d sells=%d sellFails=%d | %s| last=%s"),
		bShopEnabled ? 1 : 0, ShopTaxPercent, ItemValues.Num(), CounterShopOpens, CounterShopBuys, CounterShopBuyFails, CounterShopSells, CounterShopSellFails, *SessionsText, *LastShopResult);
}

// ================================================================ UE-CP-117: Castle Siege (estado/registro/taxa/saque; protocolo B2/B9 + carga 0x80)
void UAoaGameServerSubsystem::LoadCastleSiegeConfig()
{
	Castle = FCastleSiegeState();
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	TSharedPtr<FJsonObject> Root;
	if (ReadJsonFile(Path, Root))
	{
		const TSharedPtr<FJsonValue> CV = Root->TryGetField(TEXT("castle_siege"));
		const TSharedPtr<FJsonObject> CS = (CV.IsValid() && CV->Type == EJson::Object) ? CV->AsObject() : nullptr;
		if (CS.IsValid())
		{
			Castle.bEnabled = JBool(CS, TEXT("enabled"), true);
			Castle.State = FMath::Clamp(JInt(CS, TEXT("state"), 1), -1, 9);
			Castle.StateLeftSec = FMath::Clamp(JInt(CS, TEXT("state_left_seconds"), 3600), 0, 604800);
			Castle.CycleDays = FMath::Clamp(JInt(CS, TEXT("cycle_days"), 7), 1, 60);
			Castle.StartYear = JInt(CS, TEXT("start_year"), 0);
			Castle.StartMonth = JInt(CS, TEXT("start_month"), 0);
			Castle.StartDay = JInt(CS, TEXT("start_day"), 0);
			Castle.StartHour = JInt(CS, TEXT("start_hour"), 0);
			Castle.StartMinute = JInt(CS, TEXT("start_minute"), 0);
			Castle.EndYear = JInt(CS, TEXT("end_year"), 0);
			Castle.EndMonth = JInt(CS, TEXT("end_month"), 0);
			Castle.EndDay = JInt(CS, TEXT("end_day"), 0);
			Castle.EndHour = JInt(CS, TEXT("end_hour"), 0);
			Castle.EndMinute = JInt(CS, TEXT("end_minute"), 0);
			Castle.SiegeStartYear = JInt(CS, TEXT("siege_start_year"), 0);
			Castle.SiegeStartMonth = JInt(CS, TEXT("siege_start_month"), 0);
			Castle.SiegeStartDay = JInt(CS, TEXT("siege_start_day"), 0);
			Castle.SiegeStartHour = JInt(CS, TEXT("siege_start_hour"), 0);
			Castle.SiegeStartMinute = JInt(CS, TEXT("siege_start_minute"), 0);
			Castle.OwnerGuild = JStr(CS, TEXT("owner_guild")).Left(8);
			Castle.OwnerGuildMaster = JStr(CS, TEXT("owner_guild_master")).Left(10);
			Castle.Money = static_cast<int64>(JNum(CS, TEXT("money"), 0.0));
			Castle.TaxRateChaos = FMath::Max(0, JInt(CS, TEXT("tax_rate_chaos"), 0));
			Castle.TaxRateStore = FMath::Max(0, JInt(CS, TEXT("tax_rate_store"), 0));
			Castle.TaxHuntZone = FMath::Max(0, JInt(CS, TEXT("hunt_zone_tax"), 0));
			Castle.MaxTaxRateChaos = FMath::Max(0, JInt(CS, TEXT("max_tax_rate_chaos"), 3));
			Castle.MaxTaxRateStore = FMath::Max(0, JInt(CS, TEXT("max_tax_rate_store"), 3));
			Castle.MaxHuntZone = FMath::Max(0, JInt(CS, TEXT("max_hunt_zone_tax"), 300000));
			Castle.RegisterMarkItem = FMath::Max(0, JInt(CS, TEXT("register_mark_item"), 7189));
			Castle.RegisterMarkLevel = FMath::Clamp(JInt(CS, TEXT("register_mark_level"), 3), 0, 15);
			Castle.RefundPerMark = FMath::Max(0, JInt(CS, TEXT("register_mark_refund_zen"), 3000));
			Castle.DataServerGroup = FMath::Clamp(JInt(CS, TEXT("data_server_group"), 0), 0, 65535);
			// UE-CP-118: NPCs do castelo, custos de compra/reparo e tabelas de upgrade (editaveis)
			Castle.NpcBuyCostGate = FMath::Max(0, JInt(CS, TEXT("npc_buy_cost_gate"), 0));
			Castle.NpcBuyCostStatue = FMath::Max(0, JInt(CS, TEXT("npc_buy_cost_statue"), 0));
			Castle.NpcBuyCostDefault = FMath::Max(0, JInt(CS, TEXT("npc_buy_cost_default"), 0));
			Castle.NpcRepairGateHpRate = FMath::Max(0.0, JNum(CS, TEXT("npc_repair_gate_hp_rate"), 0.5));
			Castle.NpcRepairGateLevelCost = FMath::Max(0, JInt(CS, TEXT("npc_repair_gate_level_cost"), 1000000));
			Castle.NpcRepairStatueHpRate = FMath::Max(0.0, JNum(CS, TEXT("npc_repair_statue_hp_rate"), 0.3));
			Castle.NpcRepairStatueLevelCost = FMath::Max(0, JInt(CS, TEXT("npc_repair_statue_level_cost"), 1000000));
			Castle.MaxNpcUpgrade = FMath::Clamp(JInt(CS, TEXT("max_npc_upgrade"), 3), 1, 3);
			CastleNpcDefs.Reset();
			const TSharedPtr<FJsonValue> NpcsV = CS->TryGetField(TEXT("npcs"));
			if (NpcsV.IsValid() && NpcsV->Type == EJson::Array)
			{
				for (const TSharedPtr<FJsonValue>& NV : NpcsV->AsArray())
				{
					const TSharedPtr<FJsonObject> NO = NV.IsValid() ? NV->AsObject() : nullptr;
					if (!NO.IsValid()) { continue; }
					FCastleNpcCache D;
					D.Number = JInt(NO, TEXT("number"), 0);
					D.Index = JInt(NO, TEXT("index"), 0);
					D.DfLevel = FMath::Clamp(JInt(NO, TEXT("df"), 0), 0, 3);
					D.RgLevel = FMath::Clamp(JInt(NO, TEXT("rg"), 0), 0, 3);
					D.MaxHp = FMath::Max(0, JInt(NO, TEXT("maxhp"), 0));
					D.Hp = JInt(NO, TEXT("hp"), D.MaxHp);
					if (D.Hp <= 0) { D.Hp = D.MaxHp; }
					D.X = static_cast<uint8>(FMath::Clamp(JInt(NO, TEXT("x"), 0), 0, 255));
					D.Y = static_cast<uint8>(FMath::Clamp(JInt(NO, TEXT("y"), 0), 0, 255));
					D.Dir = static_cast<uint8>(FMath::Clamp(JInt(NO, TEXT("dir"), 0), 0, 255));
					if (D.Number > 0) { CastleNpcDefs.Add(D); }
				}
			}
			const TSharedPtr<FJsonValue> UpV = CS->TryGetField(TEXT("npc_upgrade"));
			const TSharedPtr<FJsonObject> Up = (UpV.IsValid() && UpV->Type == EJson::Object) ? UpV->AsObject() : nullptr;
			Castle.GemItem = FMath::Max(0, Up.IsValid() ? JInt(Up, TEXT("gem_item"), 7199) : 7199);
			auto ParseSteps = [&Up](const TCHAR* Key, TArray<FCastleUpgradeStep>& Out)
			{
				Out.Reset();
				if (!Up.IsValid()) { return; }
				const TSharedPtr<FJsonValue> SV = Up->TryGetField(Key);
				if (!SV.IsValid() || SV->Type != EJson::Array) { return; }
				for (const TSharedPtr<FJsonValue>& EV : SV->AsArray())
				{
					const TSharedPtr<FJsonObject> EO = EV.IsValid() ? EV->AsObject() : nullptr;
					if (!EO.IsValid()) { continue; }
					FCastleUpgradeStep St;
					St.Value = JInt(EO, TEXT("value"), 0);
					St.Gems = FMath::Max(0, JInt(EO, TEXT("gems"), 0));
					St.Zen = FMath::Max(0, JInt(EO, TEXT("zen"), 0));
					Out.Add(St);
				}
			};
			ParseSteps(TEXT("gate_df"), Castle.GateDfSteps);
			ParseSteps(TEXT("statue_df"), Castle.StatueDfSteps);
			ParseSteps(TEXT("statue_rg"), Castle.StatueRgSteps);
			ParseSteps(TEXT("gate_hp"), Castle.GateHpSteps);
			ParseSteps(TEXT("statue_hp"), Castle.StatueHpSteps);
			auto FillDefaultSteps = [](TArray<FCastleUpgradeStep>& Arr, bool bLevels, int32 BaseValue)
			{
				if (Arr.Num() > 0) { return; }
				for (int32 i = 0; i < 3; ++i)
				{
					FCastleUpgradeStep St;
					St.Value = bLevels ? (i + 1) : (BaseValue + (i + 1) * 100000);
					St.Gems = (i + 1) * 10;
					St.Zen = (i + 1) * 1000000;
					Arr.Add(St);
				}
			};
			FillDefaultSteps(Castle.GateDfSteps, true, 0);
			FillDefaultSteps(Castle.StatueDfSteps, true, 0);
			FillDefaultSteps(Castle.StatueRgSteps, true, 0);
			FillDefaultSteps(Castle.GateHpSteps, false, 500000);
			FillDefaultSteps(Castle.StatueHpSteps, false, 400000);
		}
	}
	CastleLeftRemaining = static_cast<double>(Castle.StateLeftSec);
}

void UAoaGameServerSubsystem::SendDataCastleGet(int32 Index)
{
	// CSP_REQ_CASTLEDATA (C1 80:00) e OwnerGuildMaster (C1 80:01): wMapSvrNum@4, index@8 (DS CastleSiege 0x80)
	for (int32 Sub = 0; Sub <= 1; ++Sub)
	{
		TArray<uint8> R; R.SetNumZeroed(12);
		R[0] = 0xC1; R[1] = 12; R[2] = 0x80; R[3] = static_cast<uint8>(Sub);
		PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
		PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Index)));
		SendToDataServer(R);
	}
	// UE-CP-118: carga dos NPCs (0x82), dados iniciais (0x81) e guildas do cerco (0x88)
	SendDataCastleExtra(0x81, Index);
	SendDataCastleExtra(0x82, Index);
	SendDataCastleExtra(0x88, 0);
	++CounterCastleExtraGets;
}

void UAoaGameServerSubsystem::SendDataCastleStateSync()
{
	// CSP_REQ_CASTLESTATESYNC (C1 20 80 17): group@4, index@8, taxChaos@12, taxStore@16, taxHunt@20, ownerGuild[8]@24
	TArray<uint8> R; R.SetNumZeroed(32);
	R[0] = 0xC1; R[1] = 32; R[2] = 0x80; R[3] = 0x17;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, 0);
	PutLE32(R, 12, static_cast<uint32>(FMath::Max(0, Castle.TaxRateChaos)));
	PutLE32(R, 16, static_cast<uint32>(FMath::Max(0, Castle.TaxRateStore)));
	PutLE32(R, 20, static_cast<uint32>(FMath::Max(0, Castle.TaxHuntZone)));
	AoaGuildWire::WriteFixed(R, 24, 8, Castle.OwnerGuild);
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCastleExtra(uint8 Head, int32 Index)
{
	// UE-CP-118: requisicoes Castle Siege extras ao DataServer (layout comprovado em test_ds_castle_guild.py)
	const uint16 Group = static_cast<uint16>(Castle.DataServerGroup & 0xFFFF);
	if (Head == 0x81 || Head == 0x82 || Head == 0x83)
	{
		TArray<uint8> R; R.SetNumZeroed(12);
		R[0] = 0xC1; R[1] = 12; R[2] = Head; R[3] = 0;
		PutLE16(R, 4, Group);
		PutLE32(R, 8, static_cast<uint32>(Head == 0x81 ? FMath::Max(1, Castle.CycleDays) : FMath::Max(0, Index)));
		SendToDataServer(R);
	}
	else if (Head == 0x88)
	{
		TArray<uint8> R; R.SetNumZeroed(8);
		R[0] = 0xC1; R[1] = 8; R[2] = 0x88; R[3] = 0;
		PutLE16(R, 4, Group);
		SendToDataServer(R);
	}
	else if (Head == 0x87)
	{
		// CSP_REQ_CSSAVETOTALGUILDINFO (C2 0x87): group@4, count@8, N * 20 (name[8], csGuildID, involved, score)
		const int32 N = FMath::Min(CastleTotalCache.Num(), 100);
		const int32 Total = 12 + N * 20;
		TArray<uint8> R; R.SetNumZeroed(Total);
		R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0x87;
		PutLE16(R, 4, Group);
		PutLE32(R, 8, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const int32 O = 12 + i * 20;
			AoaGuildWire::WriteFixed(R, O, 8, CastleTotalCache[i].Name);
			PutLE32(R, O + 8, static_cast<uint32>(CastleTotalCache[i].CsGuildID));
			PutLE32(R, O + 12, static_cast<uint32>(CastleTotalCache[i].Involved));
			PutLE32(R, O + 16, static_cast<uint32>(CastleTotalCache[i].Score));
		}
		SendToDataServer(R);
	}
}

void UAoaGameServerSubsystem::SendDataCastleNpcBuy(int32 Index, const FCastleNpcCache& Npc, int32 Cost)
{
	// CSP_REQ_NPCBUY (C1 44 80 03): group@4, iIndex@8, number@12, index@16, df@20, rg@24, maxhp@28, hp@32, x@36, y@37, dir@38, cost@40
	TArray<uint8> R; R.SetNumZeroed(44);
	R[0] = 0xC1; R[1] = 44; R[2] = 0x80; R[3] = 0x03;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Index)));
	PutLE32(R, 12, static_cast<uint32>(Npc.Number));
	PutLE32(R, 16, static_cast<uint32>(Npc.Index));
	PutLE32(R, 20, static_cast<uint32>(Npc.DfLevel));
	PutLE32(R, 24, static_cast<uint32>(Npc.RgLevel));
	PutLE32(R, 28, static_cast<uint32>(Npc.MaxHp));
	PutLE32(R, 32, static_cast<uint32>(Npc.Hp));
	R[36] = Npc.X; R[37] = Npc.Y; R[38] = Npc.Dir;
	PutLE32(R, 40, static_cast<uint32>(FMath::Max(0, Cost)));
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCastleNpcRepair(int32 Index, int32 Number, int32 NpcIndex, int32 Cost)
{
	// CSP_REQ_NPCREPAIR (C1 24 80 04): group@4, iIndex@8, number@12, index@16, cost@20
	TArray<uint8> R; R.SetNumZeroed(24);
	R[0] = 0xC1; R[1] = 24; R[2] = 0x80; R[3] = 0x04;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Index)));
	PutLE32(R, 12, static_cast<uint32>(Number));
	PutLE32(R, 16, static_cast<uint32>(NpcIndex));
	PutLE32(R, 20, static_cast<uint32>(FMath::Max(0, Cost)));
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCastleNpcUpgrade(int32 Index, int32 Number, int32 NpcIndex, int32 UpType, int32 UpValue, int32 UpIndex)
{
	// CSP_REQ_NPCUPGRADE (C1 32 80 05): group@4, iIndex@8, number@12, index@16, upType@20, upValue@24, upIndex@28
	TArray<uint8> R; R.SetNumZeroed(32);
	R[0] = 0xC1; R[1] = 32; R[2] = 0x80; R[3] = 0x05;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Index)));
	PutLE32(R, 12, static_cast<uint32>(Number));
	PutLE32(R, 16, static_cast<uint32>(NpcIndex));
	PutLE32(R, 20, static_cast<uint32>(UpType));
	PutLE32(R, 24, static_cast<uint32>(UpValue));
	PutLE32(R, 28, static_cast<uint32>(UpIndex));
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCastleRegAttackGuild(int32 Index, const FString& GuildName)
{
	// CSP_REQ_REGATTACKGUILD (C1 20 80 0D): group@4, iIndex@8, guild[8]@12
	TArray<uint8> R; R.SetNumZeroed(20);
	R[0] = 0xC1; R[1] = 20; R[2] = 0x80; R[3] = 0x0D;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Index)));
	AoaGuildWire::WriteFixed(R, 12, 8, GuildName);
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCastleRegMark(int32 Index, const FString& GuildName, int32 ItemPos, int32 Marks)
{
	// CSP_REQ_GUILDREGMARK (C1 28 80 10): group@4, iIndex@8, guild[8]@12, iItemPos@20, iRegMarkCount@24
	TArray<uint8> R; R.SetNumZeroed(28);
	R[0] = 0xC1; R[1] = 28; R[2] = 0x80; R[3] = 0x10;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Index)));
	AoaGuildWire::WriteFixed(R, 12, 8, GuildName);
	PutLE32(R, 20, static_cast<uint32>(ItemPos));
	PutLE32(R, 24, static_cast<uint32>(FMath::Max(0, Marks)));
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCastleGiveUp(int32 Index, const FString& GuildName, bool bGiveUp, int32 Marks)
{
	// CSP_REQ_GUILDSETGIVEUP (C1 28 80 12): group@4, iIndex@8, guild[8]@12, bIsGiveUp@20, iRegMarkCount@24
	TArray<uint8> R; R.SetNumZeroed(28);
	R[0] = 0xC1; R[1] = 28; R[2] = 0x80; R[3] = 0x12;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, static_cast<uint32>(FMath::Max(0, Index)));
	AoaGuildWire::WriteFixed(R, 12, 8, GuildName);
	PutLE32(R, 20, bGiveUp ? 1u : 0u);
	PutLE32(R, 24, static_cast<uint32>(FMath::Max(0, Marks)));
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCastleOwnerChange(bool bOccupied, const FString& GuildName)
{
	// CSP_REQ_CASTLEOWNERCHANGE (C1 20 80 0C): group@4, iOccupied@8, guild[8]@12
	TArray<uint8> R; R.SetNumZeroed(20);
	R[0] = 0xC1; R[1] = 20; R[2] = 0x80; R[3] = 0x0C;
	PutLE16(R, 4, static_cast<uint16>(Castle.DataServerGroup & 0xFFFF));
	PutLE32(R, 8, bOccupied ? 1u : 0u);
	AoaGuildWire::WriteFixed(R, 12, 8, GuildName);
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::HandleDataCastleExtra(const uint8* P, int32 Size)
{
	// UE-CP-118: respostas do DataServer 0x81..0x89 (C2: Head=P[3]; C1 12: Head=P[2]; result@4; group@8)
	const bool bWide = (P[0] == 0xC2 || P[0] == 0xC4);
	const uint8 Head = bWide ? (Size > 3 ? P[3] : 0xFF) : (Size > 2 ? P[2] : 0xFF);
	const int32 Res = Size >= 8 ? static_cast<int32>(GetLE32(P + 4)) : 0;
	++CounterCastleExtraResps;
	if (Head == 0x81 && bWide && Size >= 64)
	{
		const int32 StartY = static_cast<int32>(GetLE16(P + 10));
		const int32 EndY = static_cast<int32>(GetLE16(P + 14));
		if (Castle.StartYear == 0 && StartY > 0) { Castle.StartYear = StartY; Castle.StartMonth = P[12]; Castle.StartDay = P[13]; }
		if (Castle.EndYear == 0 && EndY > 0) { Castle.EndYear = EndY; Castle.EndMonth = P[16]; Castle.EndDay = P[17]; }
		const FString DsOwner = ReadFixedString(P + 21, 8).Left(8);
		if (!DsOwner.IsEmpty() && Castle.OwnerGuild.IsEmpty()) { Castle.OwnerGuild = DsOwner; }
		const int64 DsMoney = AoaGetLE64(P + 32);
		if (DsMoney > 0 && Castle.Money == 0) { Castle.Money = DsMoney; }
		const int32 DsChaos = static_cast<int32>(GetLE32(P + 40));
		const int32 DsStore = static_cast<int32>(GetLE32(P + 44));
		const int32 DsHunt = static_cast<int32>(GetLE32(P + 48));
		if (Castle.TaxRateChaos == 0 && DsChaos > 0) { Castle.TaxRateChaos = FMath::Min(DsChaos, Castle.MaxTaxRateChaos); }
		if (Castle.TaxRateStore == 0 && DsStore > 0) { Castle.TaxRateStore = FMath::Min(DsStore, Castle.MaxTaxRateStore); }
		if (Castle.TaxHuntZone == 0 && DsHunt > 0) { Castle.TaxHuntZone = FMath::Min(DsHunt, Castle.MaxHuntZone); }
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 56)), 0, 200);
		if (Size >= 64 + N * 28)
		{
			CastleNpcCache.Reset();
			for (int32 i = 0; i < N; ++i)
			{
				const int32 O = 64 + i * 28;
				FCastleNpcCache Npc;
				Npc.Number = static_cast<int32>(GetLE32(P + O + 0));
				Npc.Index = static_cast<int32>(GetLE32(P + O + 4));
				Npc.DfLevel = static_cast<int32>(GetLE32(P + O + 8));
				Npc.RgLevel = static_cast<int32>(GetLE32(P + O + 12));
				Npc.MaxHp = static_cast<int32>(GetLE32(P + O + 16));
				Npc.Hp = static_cast<int32>(GetLE32(P + O + 20));
				Npc.X = P[O + 24]; Npc.Y = P[O + 25]; Npc.Dir = P[O + 26];
				CastleNpcCache.Add(Npc);
			}
			bCastleNpcLoaded = true;
		}
		Castle.bLoaded = true;
		LastCastleResult = FString::Printf(TEXT("castle ds init result=%d owner=%s money=%lld tax=%d/%d/%d npcs=%d"), Res, *Castle.OwnerGuild, Castle.Money, Castle.TaxRateChaos, Castle.TaxRateStore, Castle.TaxHuntZone, CastleNpcCache.Num());
		return;
	}
	if (Head == 0x82 && bWide && Size >= 20)
	{
		const int32 Index = static_cast<int32>(GetLE32(P + 12));
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 16)), 0, 200);
		if (Size >= 20 + N * 28)
		{
			CastleNpcCache.Reset();
			for (int32 i = 0; i < N; ++i)
			{
				const int32 O = 20 + i * 28;
				FCastleNpcCache Npc;
				Npc.Number = static_cast<int32>(GetLE32(P + O + 0));
				Npc.Index = static_cast<int32>(GetLE32(P + O + 4));
				Npc.DfLevel = static_cast<int32>(GetLE32(P + O + 8));
				Npc.RgLevel = static_cast<int32>(GetLE32(P + O + 12));
				Npc.MaxHp = static_cast<int32>(GetLE32(P + O + 16));
				Npc.Hp = static_cast<int32>(GetLE32(P + O + 20));
				Npc.X = P[O + 24]; Npc.Y = P[O + 25]; Npc.Dir = P[O + 26];
				CastleNpcCache.Add(Npc);
			}
			bCastleNpcLoaded = true;
		}
		LastCastleResult = FString::Printf(TEXT("castle ds npc info result=%d index=%d npcs=%d"), Res, Index, CastleNpcCache.Num());
		return;
	}
	if (Head == 0x83 && bWide && Size >= 20)
	{
		const int32 Index = static_cast<int32>(GetLE32(P + 12));
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 16)), 0, 100);
		if (Size < 20 + N * 16) { return; }
		CastleRegCache.Reset();
		for (int32 i = 0; i < N; ++i)
		{
			const int32 O = 20 + i * 16;
			FCastleRegRow Row;
			Row.Name = ReadFixedString(P + O, 8).Left(8);
			Row.Marks = static_cast<int32>(GetLE32(P + O + 8));
			Row.bGiveUp = P[O + 12] != 0;
			Row.Rank = P[O + 13];
			CastleRegCache.Add(Row);
			if (!Row.Name.IsEmpty())
			{
				Castle.GuildMarks.FindOrAdd(Row.Name) = Row.Marks;
				Castle.GuildGiveUp.FindOrAdd(Row.Name) = Row.bGiveUp;
				Castle.GuildOrder.AddUnique(Row.Name);
			}
		}
		bCastleRegLoaded = true;
		// B4: PMSG_ANS_CSREGGUILDLIST (PWMSG 12 B + N * 14 B): btResult@4, iCount@8, name[8] marks(BE32) giveUp seq
		FClientSession* Sess = FindSessionByGuildIndex(Index);
		if (Sess && Sess->State == 2)
		{
			const int32 Total = 12 + N * 14;
			TArray<uint8> R; R.SetNumZeroed(Total);
			R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0xB4;
			R[4] = static_cast<uint8>(Res ? 1 : 0);
			PutLE32(R, 8, static_cast<uint32>(N));
			for (int32 i = 0; i < N; ++i)
			{
				const int32 O = 12 + i * 14;
				const FCastleRegRow& Row = CastleRegCache[i];
				AoaGuildWire::WriteFixed(R, O, 8, Row.Name);
				const uint32 M = static_cast<uint32>(FMath::Max(0, Row.Marks));
				R[O + 8] = static_cast<uint8>((M >> 24) & 0xFF); R[O + 9] = static_cast<uint8>((M >> 16) & 0xFF);
				R[O + 10] = static_cast<uint8>((M >> 8) & 0xFF); R[O + 11] = static_cast<uint8>(M & 0xFF);
				R[O + 12] = Row.bGiveUp ? 1 : 0; R[O + 13] = static_cast<uint8>(Row.Rank & 0xFF);
			}
			SendPlainOrC4(*Sess, R);
		}
		LastCastleResult = FString::Printf(TEXT("castle ds reglist result=%d index=%d count=%d"), Res, Index, N);
		return;
	}
	if (Head == 0x85 && bWide && Size >= 16)
	{
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 12)), 0, 100);
		LastCastleResult = FString::Printf(TEXT("castle ds calcreg result=%d count=%d"), Res, N);
		return;
	}
	if (Head == 0x87 && !bWide && Size >= 12)
	{
		LastCastleResult = FString::Printf(TEXT("castle ds totalguild save result=%d group=%d"), Res, static_cast<int32>(GetLE16(P + 8)));
		return;
	}
	if (Head == 0x88 && bWide && Size >= 16)
	{
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 12)), 0, 100);
		if (Size >= 16 + N * 20)
		{
			CastleTotalCache.Reset();
			for (int32 i = 0; i < N; ++i)
			{
				const int32 O = 16 + i * 20;
				FCastleTotalRow Row;
				Row.Name = ReadFixedString(P + O, 8).Left(8);
				Row.CsGuildID = static_cast<int32>(GetLE32(P + O + 8));
				Row.Involved = static_cast<int32>(GetLE32(P + O + 12));
				Row.Score = static_cast<int32>(GetLE32(P + O + 16));
				CastleTotalCache.Add(Row);
			}
			bCastleTotalLoaded = true;
		}
		LastCastleResult = FString::Printf(TEXT("castle ds totalguild load result=%d count=%d"), Res, CastleTotalCache.Num());
		return;
	}
	if (Head == 0x86 && bWide && Size >= 16)
	{
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 12)), 0, 100);
		LastCastleResult = FString::Printf(TEXT("castle ds unioninfo result=%d count=%d"), Res, N);
		return;
	}
	if (Head == 0x89 && !bWide && Size >= 12)
	{
		LastCastleResult = FString::Printf(TEXT("castle ds npcupdate result=%d"), Res);
		return;
	}
}

void UAoaGameServerSubsystem::HandleDataCastle(const uint8* P, int32 Size)
{
	// respostas do DataServer Head 0x80: 00 CASTLEDATA (56 B) e 01 OwnerGuildMaster (36 B)
	const bool bWide = (P[0] == 0xC2 || P[0] == 0xC4);
	const uint8 Sub = bWide ? (Size > 4 ? P[4] : 0xFF) : (Size > 3 ? P[3] : 0xFF);
	if (Sub == 0x00 && Size >= 56)
	{
		const int32 Res = static_cast<int32>(GetLE32(P + 4));
		const int32 StartY = GetLE16(P + 10);
		const int32 EndY = GetLE16(P + 14);
		if (Castle.StartYear == 0 && StartY > 0) { Castle.StartYear = StartY; Castle.StartMonth = P[12]; Castle.StartDay = P[13]; }
		if (Castle.EndYear == 0 && EndY > 0) { Castle.EndYear = EndY; Castle.EndMonth = P[16]; Castle.EndDay = P[17]; }
		const FString DsOwner = ReadFixedString(P + 21, 8).Left(8);
		if (!DsOwner.IsEmpty() && Castle.OwnerGuild.IsEmpty()) { Castle.OwnerGuild = DsOwner; }
		const int64 DsMoney = AoaGetLE64(P + 32);
		if (DsMoney > 0 && Castle.Money == 0) { Castle.Money = DsMoney; }
		const int32 DsChaos = static_cast<int32>(GetLE32(P + 40));
		const int32 DsStore = static_cast<int32>(GetLE32(P + 44));
		const int32 DsHunt = static_cast<int32>(GetLE32(P + 48));
		if (Castle.TaxRateChaos == 0 && DsChaos > 0) { Castle.TaxRateChaos = DsChaos; }
		if (Castle.TaxRateStore == 0 && DsStore > 0) { Castle.TaxRateStore = DsStore; }
		if (Castle.TaxHuntZone == 0 && DsHunt > 0) { Castle.TaxHuntZone = DsHunt; }
		++CounterCastleDataResponses;
		LastCastleResult = FString::Printf(TEXT("castle data load result=%d owner=%s money=%lld tax=%d/%d/%d"), Res, *Castle.OwnerGuild, Castle.Money, Castle.TaxRateChaos, Castle.TaxRateStore, Castle.TaxHuntZone);
		return;
	}
	if (Sub == 0x01 && Size >= 36)
	{
		const int32 Res = static_cast<int32>(GetLE32(P + 4));
		const FString DsOwner = ReadFixedString(P + 16, 8).Left(8);
		const FString DsMaster = ReadFixedString(P + 24, 10).Left(10);
		if (!DsOwner.IsEmpty() && Castle.OwnerGuild.IsEmpty()) { Castle.OwnerGuild = DsOwner; }
		if (!DsMaster.IsEmpty() && Castle.OwnerGuildMaster.IsEmpty()) { Castle.OwnerGuildMaster = DsMaster; }
		Castle.bLoaded = true;
		++CounterCastleDataResponses;
		LastCastleResult = FString::Printf(TEXT("castle owner load result=%d owner=%s master=%s"), Res, *Castle.OwnerGuild, *Castle.OwnerGuildMaster);
		return;
	}
	if (Sub == 0x03 && Size >= 28)
	{
		// CSP_ANS_NPCBUY (C1 28): result@4, group@8, index@12, number@16, npcIndex@20, cost@24
		const int32 DSRes = static_cast<int32>(GetLE32(P + 4));
		const int32 Index = static_cast<int32>(GetLE32(P + 12));
		const int32 Number = static_cast<int32>(GetLE32(P + 16));
		const int32 NpcIdx = static_cast<int32>(GetLE32(P + 20));
		const int32 Cost = static_cast<int32>(GetLE32(P + 24));
		FClientSession* Sess = FindSessionByGuildIndex(Index);
		const FString CharName = Sess ? SessionCharName(*Sess) : FString();
		FCharRecord* CharRec = CharName.IsEmpty() ? nullptr : FindMutableCharRecord(CharName);
		if (DSRes == 1)
		{
			if (!CastleFindNpc(CastleNpcCache, Number, NpcIdx))
			{
				if (const FCastleNpcCache* Def = CastleFindNpc(CastleNpcDefs, Number, NpcIdx)) { CastleNpcCache.Add(*Def); }
				else { FCastleNpcCache NewN; NewN.Number = Number; NewN.Index = NpcIdx; CastleNpcCache.Add(NewN); }
			}
			if (CharRec && Cost > 0)
			{
				CharRec->Zen = FMath::Max<int64>(0, CharRec->Zen - static_cast<int64>(Cost));
				SaveAccounts();
				if (Sess) { SendServerZenToClient(*Sess, CharRec->Zen); }
			}
		}
		if (Sess && Sess->State == 2)
		{
			TArray<uint8> R; R.SetNumZeroed(16);
			R[0] = 0xC1; R[1] = 16; R[2] = 0xB2; R[3] = 0x05; R[4] = static_cast<uint8>(DSRes);
			PutLE32(R, 8, static_cast<uint32>(Number));
			PutLE32(R, 12, static_cast<uint32>(NpcIdx));
			SendPlainOrC4(*Sess, R);
		}
		++CounterCastleNpcOps;
		LastCastleResult = FString::Printf(TEXT("castle npcbuy ds result=%d number=%d index=%d cost=%d zen=%lld"), DSRes, Number, NpcIdx, Cost, CharRec ? CharRec->Zen : -1LL);
		return;
	}
	if (Sub == 0x04 && Size >= 36)
	{
		// CSP_ANS_NPCREPAIR (C1 36): result@4, group@8, index@12, number@16, npcIndex@20, maxHp@24, hp@28, cost@32
		const int32 DSRes = static_cast<int32>(GetLE32(P + 4));
		const int32 Index = static_cast<int32>(GetLE32(P + 12));
		const int32 Number = static_cast<int32>(GetLE32(P + 16));
		const int32 NpcIdx = static_cast<int32>(GetLE32(P + 20));
		const int32 MaxHp = static_cast<int32>(GetLE32(P + 24));
		const int32 Hp = static_cast<int32>(GetLE32(P + 28));
		const int32 Cost = static_cast<int32>(GetLE32(P + 32));
		FClientSession* Sess = FindSessionByGuildIndex(Index);
		const FString CharName = Sess ? SessionCharName(*Sess) : FString();
		FCharRecord* CharRec = CharName.IsEmpty() ? nullptr : FindMutableCharRecord(CharName);
		if (DSRes == 1)
		{
			if (FCastleNpcCache* Npc = CastleFindNpcMutable(CastleNpcCache, Number, NpcIdx)) { Npc->MaxHp = MaxHp; Npc->Hp = Hp; }
			if (CharRec && Cost > 0)
			{
				CharRec->Zen = FMath::Max<int64>(0, CharRec->Zen - static_cast<int64>(Cost));
				SaveAccounts();
				if (Sess) { SendServerZenToClient(*Sess, CharRec->Zen); }
			}
		}
		if (Sess && Sess->State == 2)
		{
			TArray<uint8> R; R.SetNumZeroed(24);
			R[0] = 0xC1; R[1] = 24; R[2] = 0xB2; R[3] = 0x06; R[4] = static_cast<uint8>(DSRes);
			PutLE32(R, 8, static_cast<uint32>(Number));
			PutLE32(R, 12, static_cast<uint32>(NpcIdx));
			PutLE32(R, 16, static_cast<uint32>(DSRes == 1 ? Hp : 0));
			PutLE32(R, 20, static_cast<uint32>(DSRes == 1 ? MaxHp : 0));
			SendPlainOrC4(*Sess, R);
		}
		++CounterCastleNpcOps;
		LastCastleResult = FString::Printf(TEXT("castle npcrepair ds result=%d number=%d index=%d hp=%d maxhp=%d cost=%d zen=%lld"), DSRes, Number, NpcIdx, Hp, MaxHp, Cost, CharRec ? CharRec->Zen : -1LL);
		return;
	}
	if (Sub == 0x05 && Size >= 36)
	{
		// CSP_ANS_NPCUPGRADE (C1 36): result@4, group@8, index@12, number@16, npcIndex@20, upType@24, upValue@28, upIndex@32
		const int32 DSRes = static_cast<int32>(GetLE32(P + 4));
		const int32 Index = static_cast<int32>(GetLE32(P + 12));
		const int32 Number = static_cast<int32>(GetLE32(P + 16));
		const int32 NpcIdx = static_cast<int32>(GetLE32(P + 20));
		const int32 UpType = static_cast<int32>(GetLE32(P + 24));
		const int32 UpValue = static_cast<int32>(GetLE32(P + 28));
		FClientSession* Sess = FindSessionByGuildIndex(Index);
		if (DSRes == 1)
		{
			if (FCastleNpcCache* Npc = CastleFindNpcMutable(CastleNpcCache, Number, NpcIdx))
			{
				if (UpType == 1) { Npc->DfLevel = UpValue; }
				else if (UpType == 2) { Npc->RgLevel = UpValue; }
				else if (UpType == 3) { Npc->MaxHp = FMath::Max(1, UpValue); Npc->Hp = Npc->MaxHp; }
			}
		}
		if (Sess && Sess->State == 2)
		{
			TArray<uint8> R; R.SetNumZeroed(24);
			R[0] = 0xC1; R[1] = 24; R[2] = 0xB2; R[3] = 0x07; R[4] = static_cast<uint8>(DSRes);
			PutLE32(R, 8, static_cast<uint32>(Number));
			PutLE32(R, 12, static_cast<uint32>(NpcIdx));
			PutLE32(R, 16, static_cast<uint32>(UpType));
			PutLE32(R, 20, static_cast<uint32>(UpValue));
			SendPlainOrC4(*Sess, R);
		}
		++CounterCastleNpcOps;
		LastCastleResult = FString::Printf(TEXT("castle npcupgrade ds result=%d number=%d index=%d type=%d value=%d"), DSRes, Number, NpcIdx, UpType, UpValue);
		return;
	}
}

int32 UAoaGameServerSubsystem::CastleGuildRank(const FString& GuildName) const
{
	const int32* Mine = Castle.GuildMarks.Find(GuildName);
	const int32 My = Mine ? *Mine : 0;
	if (My <= 0) { return 0; }
	int32 Rank = 1;
	for (const TPair<FString, int32>& Pair : Castle.GuildMarks)
	{
		if (!Pair.Key.Equals(GuildName, ESearchCase::IgnoreCase) && Pair.Value > My) { ++Rank; }
	}
	return Rank;
}

void UAoaGameServerSubsystem::SendCastleStateAnswer(FClientSession& Session)
{
	// PMSG_ANS_CASTLESIEGESTATE: C1 2E B2 00 (46 B): result@4, state@5, start@6..11, end@12..17, siegeStart@18..23, ownerGuild[8]@24, ownerMaster[10]@32, leftSec BE32@42
	TArray<uint8> R; R.SetNumZeroed(46);
	R[0] = 0xC1; R[1] = 46; R[2] = 0xB2; R[3] = 0x00;
	const int32 Res = (Castle.bEnabled && Castle.State >= 0) ? 1 : 0;
	R[4] = static_cast<uint8>(Res);
	R[5] = static_cast<uint8>(Castle.State & 0xFF);
	const FDateTime Now = FDateTime::Now();
	const int32 CurY = Now.GetYear(), CurM = Now.GetMonth(), CurD = Now.GetDay(), CurH = Now.GetHour(), CurMi = Now.GetMinute();
	const int32 Sy = Castle.StartYear > 0 ? Castle.StartYear : CurY;
	const int32 Sm = Castle.StartMonth > 0 ? Castle.StartMonth : CurM;
	const int32 Sd = Castle.StartDay > 0 ? Castle.StartDay : CurD;
	const int32 Sh = Castle.StartYear > 0 ? Castle.StartHour : CurH;
	const int32 Smi = Castle.StartYear > 0 ? Castle.StartMinute : CurMi;
	const int32 Ey = Castle.EndYear > 0 ? Castle.EndYear : Sy;
	const int32 Em = Castle.EndMonth > 0 ? Castle.EndMonth : Sm;
	const int32 Ed = Castle.EndDay > 0 ? Castle.EndDay : Sd;
	const int32 Eh = Castle.EndYear > 0 ? Castle.EndHour : Sh;
	const int32 Emi = Castle.EndYear > 0 ? Castle.EndMinute : Smi;
	const int32 Gy = Castle.SiegeStartYear > 0 ? Castle.SiegeStartYear : CurY;
	const int32 Gm = Castle.SiegeStartMonth > 0 ? Castle.SiegeStartMonth : CurM;
	const int32 Gd = Castle.SiegeStartDay > 0 ? Castle.SiegeStartDay : CurD;
	const int32 Gh = Castle.SiegeStartYear > 0 ? Castle.SiegeStartHour : CurH;
	const int32 Gmi = Castle.SiegeStartYear > 0 ? Castle.SiegeStartMinute : CurMi;
	auto PutDate = [&R](int32 Off, int32 Y, int32 Mo, int32 Da, int32 H, int32 Mi)
	{
		R[Off + 0] = static_cast<uint8>((Y >> 8) & 0xFF); R[Off + 1] = static_cast<uint8>(Y & 0xFF);
		R[Off + 2] = static_cast<uint8>(FMath::Clamp(Mo, 0, 12)); R[Off + 3] = static_cast<uint8>(FMath::Clamp(Da, 1, 31));
		R[Off + 4] = static_cast<uint8>(FMath::Clamp(H, 0, 23)); R[Off + 5] = static_cast<uint8>(FMath::Clamp(Mi, 0, 59));
	};
	PutDate(6, Sy, Sm, Sd, Sh, Smi);
	PutDate(12, Ey, Em, Ed, Eh, Emi);
	PutDate(18, Gy, Gm, Gd, Gh, Gmi);
	AoaGuildWire::WriteFixed(R, 24, 8, Castle.OwnerGuild);
	AoaGuildWire::WriteFixed(R, 32, 10, Castle.OwnerGuildMaster);
	const int32 Left = (Castle.State >= 0) ? FMath::Max(0, FMath::RoundToInt(CastleLeftRemaining)) : 0;
	R[42] = static_cast<uint8>((Left >> 24) & 0xFF); R[43] = static_cast<uint8>((Left >> 16) & 0xFF);
	R[44] = static_cast<uint8>((Left >> 8) & 0xFF); R[45] = static_cast<uint8>(Left & 0xFF);
	SendPlainOrC4(Session, R);
	LastCastleResult = FString::Printf(TEXT("castle state name=%s result=%d state=%d left=%d owner=%s master=%s"), *SessionCharName(Session), Res, Castle.State, Left, *Castle.OwnerGuild, *Castle.OwnerGuildMaster);
}

void UAoaGameServerSubsystem::HandleCastleSiegeClient(FClientSession& Session, const uint8* P, int32 Size)
{
	// B2: 00 state / 01 register / 02 giveup / 03 guild reg info / 04 reg mark / 08 tax info / 09 tax rate change / 10 money draw out
	if (Session.State != 2 || Size < 4 || !Castle.bEnabled) { return; }
	const uint8 Sub = P[3];
	if (Sub == 0x00)
	{
		SendCastleStateAnswer(Session);
		++CounterCastleStateReqs;
		return;
	}
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { return; }
	const FString CharName = SessionCharName(Session);
	FCharRecord* CharRec = FindMutableCharRecord(CharName);
	const FAoaGuildRecordWire* GuildPtr = GuildByChar.Find(CharName.ToLower());
	const FString GuildName = (GuildPtr && !GuildPtr->GuildName.IsEmpty()) ? GuildPtr->GuildName : FString();
	auto IsLeader = [&]() -> bool
	{
		if (!GuildPtr || GuildName.IsEmpty()) { return false; }
		for (const FAoaGuildMemberWire& M : GuildPtr->Members) { if (M.Name.Equals(CharName, ESearchCase::IgnoreCase)) { return M.Rank >= 2; } }
		return false;
	};
	auto IsOwnerLeader = [&]() -> bool
	{
		return CharRec != nullptr && !Castle.OwnerGuild.IsEmpty() && GuildName.Equals(Castle.OwnerGuild, ESearchCase::IgnoreCase) && IsLeader();
	};
	auto IsSubLeader = [&]() -> bool
	{
		if (!GuildPtr || GuildName.IsEmpty()) { return false; }
		for (const FAoaGuildMemberWire& M : GuildPtr->Members) { if (M.Name.Equals(CharName, ESearchCase::IgnoreCase)) { return M.Rank >= 1; } }
		return false;
	};
	// UE-CP-118: NPCs do castelo (05 compra / 06 reparo / 07 upgrade) e portao (12 operar)
	if (Sub == 0x05 && Size >= 12) { HandleCastleNpcBuy(Session, P, Size, CharName, GuildName, IsLeader(), IsSubLeader()); return; }
	if (Sub == 0x06 && Size >= 12) { HandleCastleNpcRepair(Session, P, Size, CharName, GuildName, IsLeader(), IsSubLeader()); return; }
	if (Sub == 0x07 && Size >= 20) { HandleCastleNpcUpgrade(Session, P, Size, CharName, GuildName, IsLeader()); return; }
	if (Sub == 0x12 && Size >= 7) { HandleCastleGateOperate(Session, P, Size, CharName, GuildName); return; }
	if (Sub == 0x01)
	{
		uint8 Res = 0;
		if (Castle.State != 1) { Res = 7; }
		else if (GuildName.IsEmpty()) { Res = 6; }
		else if (!IsLeader()) { Res = 0; }
		else if (!Castle.OwnerGuild.IsEmpty() && GuildName.Equals(Castle.OwnerGuild, ESearchCase::IgnoreCase)) { Res = 3; }
		else
		{
			Res = 1;
			Castle.GuildMarks.FindOrAdd(GuildName);
			Castle.GuildOrder.AddUnique(GuildName);
			SendDataCastleRegAttackGuild(Session.GuildIndex, GuildName);
		}
		TArray<uint8> R; R.SetNumZeroed(13);
		R[0] = 0xC1; R[1] = 13; R[2] = 0xB2; R[3] = 0x01; R[4] = Res;
		if (Res == 1) { AoaGuildWire::WriteFixed(R, 5, 8, GuildName); }
		SendPlainOrC4(Session, R);
		++CounterCastleRegs;
		LastCastleResult = FString::Printf(TEXT("castle register name=%s guild=%s result=%d state=%d"), *CharName, *GuildName, static_cast<int32>(Res), Castle.State);
		return;
	}
	if (Sub == 0x02 && Size >= 5)
	{
		const bool bGiveUpReq = P[4] != 0;
		if (Castle.State < 1 || Castle.State > 3)
		{
			TArray<uint8> R; R.SetNumZeroed(14);
			R[0] = 0xC1; R[1] = 14; R[2] = 0xB2; R[3] = 0x02; R[4] = 3; R[5] = 0;
			SendPlainOrC4(Session, R);
			++CounterCastleGiveUps;
			LastCastleResult = FString::Printf(TEXT("castle giveup fail name=%s result=3 reason=estado_%d_fora_de_registro"), *CharName, Castle.State);
			return;
		}
		if (GuildName.IsEmpty() || !IsLeader()) { LastCastleResult = FString::Printf(TEXT("castle giveup ignorado name=%s guild=%s (sem guilda ou nao lider)"), *CharName, *GuildName); return; }
		int32 Marks = 0;
		if (const int32* M = Castle.GuildMarks.Find(GuildName)) { Marks = *M; }
		Castle.GuildGiveUp.Add(GuildName, bGiveUpReq);
		SendDataCastleGiveUp(Session.GuildIndex, GuildName, bGiveUpReq, Marks);
		int64 Refund = 0;
		if (bGiveUpReq && Marks > 0 && CharRec)
		{
			Refund = static_cast<int64>(Marks) * static_cast<int64>(Castle.RefundPerMark);
			CharRec->Zen = FMath::Min<int64>(2000000000LL, CharRec->Zen + Refund);
			SaveAccounts();
			SendServerZenToClient(Session, CharRec->Zen);
		}
		TArray<uint8> R; R.SetNumZeroed(14);
		R[0] = 0xC1; R[1] = 14; R[2] = 0xB2; R[3] = 0x02; R[4] = 1; R[5] = bGiveUpReq ? 1 : 0;
		AoaGuildWire::WriteFixed(R, 6, 8, GuildName);
		SendPlainOrC4(Session, R);
		++CounterCastleGiveUps;
		LastCastleResult = FString::Printf(TEXT("castle giveup name=%s guild=%s giveUp=%d marks=%d refund=%lld zen=%lld result=1"), *CharName, *GuildName, bGiveUpReq ? 1 : 0, Marks, Refund, CharRec ? CharRec->Zen : -1);
		return;
	}
	if (Sub == 0x03)
	{
		if (GuildName.IsEmpty()) { LastCastleResult = FString::Printf(TEXT("castle reginfo ignorado name=%s sem_guilda"), *CharName); return; }
		int32 Marks = 0;
		if (const int32* M = Castle.GuildMarks.Find(GuildName)) { Marks = *M; }
		bool bGiveUp = false;
		if (const bool* G = Castle.GuildGiveUp.Find(GuildName)) { bGiveUp = *G; }
		const int32 Rank = CastleGuildRank(GuildName);
		TArray<uint8> R; R.SetNumZeroed(19);
		R[0] = 0xC1; R[1] = 19; R[2] = 0xB2; R[3] = 0x03; R[4] = 1;
		AoaGuildWire::WriteFixed(R, 5, 8, GuildName);
		PutLE32(R, 13, static_cast<uint32>(FMath::Max(0, Marks)));
		R[17] = bGiveUp ? 1 : 0; R[18] = static_cast<uint8>(Rank & 0xFF);
		SendPlainOrC4(Session, R);
		LastCastleResult = FString::Printf(TEXT("castle reginfo name=%s guild=%s marks=%d giveUp=%d rank=%d"), *CharName, *GuildName, Marks, bGiveUp ? 1 : 0, Rank);
		return;
	}
	if (Sub == 0x04 && Size >= 5)
	{
		const int32 Pos = P[4];
		if (Castle.State != 3)
		{
			LastCastleResult = FString::Printf(TEXT("castle regmark ignorado name=%s state=%d (exige REGMARK=3)"), *CharName, Castle.State);
			return;
		}
		if (GuildName.IsEmpty() || !CharRec) { return; }
		auto SendMark = [&](uint8 Res, int32 Marks)
		{
			TArray<uint8> R; R.SetNumZeroed(17);
			R[0] = 0xC1; R[1] = 17; R[2] = 0xB2; R[3] = 0x04; R[4] = Res;
			AoaGuildWire::WriteFixed(R, 5, 8, GuildName);
			PutLE32(R, 13, static_cast<uint32>(FMath::Max(0, Marks)));
			SendPlainOrC4(Session, R);
		};
		if (Pos < 0 || Pos >= 64)
		{
			SendMark(3, 0);
			++CounterCastleRegMarks;
			LastCastleResult = FString::Printf(TEXT("castle regmark fail name=%s guild=%s pos=%d result=3 reason=pos_invalido"), *CharName, *GuildName, Pos);
			return;
		}
		CharRec->EnsureInventory();
		const int32 Slot = 12 + Pos;
		uint8* Rec = CharRec->Inventory.GetData() + Slot * 16;
		FAoaItemEnhancement Enh;
		const bool bItem = AoaItemRow::Decode(Rec, Enh);
		const int32 ItemId = bItem ? (static_cast<int32>(Rec[0]) | (static_cast<int32>(Rec[1]) << 8)) : 0;
		const int32 Qty = bItem ? static_cast<int32>(Rec[2]) : 0;
		if (!bItem || ItemId != Castle.RegisterMarkItem || Enh.UpgradeLevel != Castle.RegisterMarkLevel || Qty <= 0)
		{
			SendMark(3, 0);
			++CounterCastleRegMarks;
			LastCastleResult = FString::Printf(TEXT("castle regmark fail name=%s guild=%s pos=%d slot=%d item=%d level=%d qty=%d result=3 reason=item_invalido"), *CharName, *GuildName, Pos, Slot, ItemId, Enh.UpgradeLevel, Qty);
			return;
		}
		if (Qty > 1) { Rec[2] = static_cast<uint8>(Qty - 1); } else { AoaItemRow::Clear(Rec); }
		const int32 NewMarks = ++Castle.GuildMarks.FindOrAdd(GuildName);
		Castle.GuildOrder.AddUnique(GuildName);
		SaveAccounts();
		SendMark(1, NewMarks);
		SendDataCastleRegMark(Session.GuildIndex, GuildName, Pos, NewMarks);
		HandleCharacterItems(Session);
		++CounterCastleRegMarks;
		LastCastleResult = FString::Printf(TEXT("castle regmark ok name=%s guild=%s pos=%d slot=%d item=%d level=%d marks=%d result=1"), *CharName, *GuildName, Pos, Slot, ItemId, Enh.UpgradeLevel, NewMarks);
		return;
	}
	if (Sub == 0x08)
	{
		if (!IsOwnerLeader())
		{
			LastCastleResult = FString::Printf(TEXT("castle taxinfo negado name=%s guild=%s owner=%s"), *CharName, *GuildName, *Castle.OwnerGuild);
			return;
		}
		TArray<uint8> R; R.SetNumZeroed(15);
		R[0] = 0xC1; R[1] = 15; R[2] = 0xB2; R[3] = 0x08; R[4] = 1;
		R[5] = static_cast<uint8>(FMath::Clamp(Castle.TaxRateChaos, 0, 255));
		R[6] = static_cast<uint8>(FMath::Clamp(Castle.TaxRateStore, 0, 255));
		const uint64 M = static_cast<uint64>(FMath::Max<int64>(0, Castle.Money));
		for (int32 i = 0; i < 8; ++i) { R[7 + i] = static_cast<uint8>((M >> (i * 8)) & 0xFF); }
		SendPlainOrC4(Session, R);
		++CounterCastleTaxOps;
		LastCastleResult = FString::Printf(TEXT("castle taxinfo name=%s guild=%s chaos=%d store=%d money=%lld result=1"), *CharName, *GuildName, Castle.TaxRateChaos, Castle.TaxRateStore, Castle.Money);
		return;
	}
	if (Sub == 0x09 && Size >= 9)
	{
		if (!IsOwnerLeader())
		{
			LastCastleResult = FString::Printf(TEXT("castle taxchange negado name=%s guild=%s owner=%s"), *CharName, *GuildName, *Castle.OwnerGuild);
			return;
		}
		const int32 TaxType = P[4];
		const int32 Rate = (static_cast<int32>(P[5]) << 24) | (static_cast<int32>(P[6]) << 16) | (static_cast<int32>(P[7]) << 8) | static_cast<int32>(P[8]);
		int32 MaxRate = -1;
		if (TaxType == 1) { MaxRate = Castle.MaxTaxRateChaos; }
		else if (TaxType == 2) { MaxRate = Castle.MaxTaxRateStore; }
		else if (TaxType == 3) { MaxRate = Castle.MaxHuntZone; }
		uint8 Res = 0;
		if (MaxRate >= 0 && Rate >= 0 && Rate <= MaxRate)
		{
			if (TaxType == 1) { Castle.TaxRateChaos = Rate; }
			else if (TaxType == 2) { Castle.TaxRateStore = Rate; }
			else { Castle.TaxHuntZone = Rate; }
			Res = 1;
			SendDataCastleStateSync();
		}
		TArray<uint8> R; R.SetNumZeroed(10);
		R[0] = 0xC1; R[1] = 10; R[2] = 0xB2; R[3] = 0x09; R[4] = Res; R[5] = static_cast<uint8>(TaxType);
		R[6] = static_cast<uint8>((Rate >> 24) & 0xFF); R[7] = static_cast<uint8>((Rate >> 16) & 0xFF);
		R[8] = static_cast<uint8>((Rate >> 8) & 0xFF); R[9] = static_cast<uint8>(Rate & 0xFF);
		SendPlainOrC4(Session, R);
		++CounterCastleTaxOps;
		LastCastleResult = FString::Printf(TEXT("castle taxchange name=%s guild=%s type=%d rate=%d max=%d result=%d"), *CharName, *GuildName, TaxType, Rate, MaxRate, static_cast<int32>(Res));
		return;
	}
	if (Sub == 0x10 && Size >= 8)
	{
		if (!IsOwnerLeader())
		{
			LastCastleResult = FString::Printf(TEXT("castle drawout negado name=%s guild=%s owner=%s"), *CharName, *GuildName, *Castle.OwnerGuild);
			return;
		}
		const int32 Amount = static_cast<int32>(P[4] | (P[5] << 8) | (P[6] << 16) | (P[7] << 24));
		uint8 Res = 0;
		if (Amount > 0 && CharRec && Castle.Money >= static_cast<int64>(Amount) && (CharRec->Zen + static_cast<int64>(Amount)) <= 2000000000LL)
		{
			Castle.Money -= Amount;
			CharRec->Zen += Amount;
			Res = 1;
			SaveAccounts();
			SendServerZenToClient(Session, CharRec->Zen);
		}
		TArray<uint8> R; R.SetNumZeroed(13);
		R[0] = 0xC1; R[1] = 13; R[2] = 0xB2; R[3] = 0x10; R[4] = Res;
		const uint64 M = static_cast<uint64>(Res ? FMath::Max<int64>(0, Castle.Money) : 0);
		for (int32 i = 0; i < 8; ++i) { R[5 + i] = static_cast<uint8>((M >> (i * 8)) & 0xFF); }
		SendPlainOrC4(Session, R);
		++CounterCastleDrawOuts;
		LastCastleResult = FString::Printf(TEXT("castle drawout name=%s guild=%s amount=%d result=%d money=%lld zen=%lld"), *CharName, *GuildName, Amount, static_cast<int32>(Res), Castle.Money, CharRec ? CharRec->Zen : -1);
		return;
	}
}

const UAoaGameServerSubsystem::FCastleNpcCache* UAoaGameServerSubsystem::CastleFindNpc(const TArray<FCastleNpcCache>& List, int32 Number, int32 Index) const
{
	for (const FCastleNpcCache& N : List) { if (N.Number == Number && N.Index == Index) { return &N; } }
	return nullptr;
}

UAoaGameServerSubsystem::FCastleNpcCache* UAoaGameServerSubsystem::CastleFindNpcMutable(TArray<FCastleNpcCache>& List, int32 Number, int32 Index)
{
	for (FCastleNpcCache& N : List) { if (N.Number == Number && N.Index == Index) { return &N; } }
	return nullptr;
}

int32 UAoaGameServerSubsystem::CastleNpcBuyCost(const FCastleNpcCache& Def) const
{
	// original CheckAddDbNPC: 277 (gate) = BaseMaxHP * 5; 283 (statue) = BaseMaxHP * 3; config fixa sobrescreve quando > 0
	if (Def.Number == 277) { return Castle.NpcBuyCostGate > 0 ? Castle.NpcBuyCostGate : FMath::Max(0, Def.MaxHp) * 5; }
	if (Def.Number == 283) { return Castle.NpcBuyCostStatue > 0 ? Castle.NpcBuyCostStatue : FMath::Max(0, Def.MaxHp) * 3; }
	return Castle.NpcBuyCostDefault > 0 ? Castle.NpcBuyCostDefault : FMath::Max(0, Def.MaxHp) * 2;
}

int64 UAoaGameServerSubsystem::CastleNpcRepairCost(const FCastleNpcCache& Npc) const
{
	// original CGReqNpcRepair: 277 = (MaxLife-Life)*0.5 + DfLevel*1000000; 283 = (MaxLife-Life)*0.3 + (Df+Rg)*1000000
	const int64 Missing = FMath::Max<int64>(0, static_cast<int64>(Npc.MaxHp) - static_cast<int64>(Npc.Hp));
	if (Npc.Number == 277) { return static_cast<int64>(static_cast<double>(Missing) * Castle.NpcRepairGateHpRate) + static_cast<int64>(Npc.DfLevel) * Castle.NpcRepairGateLevelCost; }
	if (Npc.Number == 283) { return static_cast<int64>(static_cast<double>(Missing) * Castle.NpcRepairStatueHpRate) + static_cast<int64>(Npc.DfLevel + Npc.RgLevel) * Castle.NpcRepairStatueLevelCost; }
	return -1;
}

bool UAoaGameServerSubsystem::CastleResolveUpgrade(int32 Number, int32 UpType, int32 UpValue, const FCastleNpcCache& Npc, FCastleUpgradeStep& OutStep, int32& OutNextLevel, int32& OutSendValue, int32& OutUpIndex) const
{
	// original CGReqNpcUpgrade: tabelas por tipo de NPC/upgrade; DF/RG sobem 1 nivel (1..max); HP compara limiares de MaxHp
	const TArray<FCastleUpgradeStep>* Steps = nullptr;
	if (Number == 277) { if (UpType == 1) { Steps = &Castle.GateDfSteps; } else if (UpType == 3) { Steps = &Castle.GateHpSteps; } else { return false; } }
	else if (Number == 283) { if (UpType == 1) { Steps = &Castle.StatueDfSteps; } else if (UpType == 2) { Steps = &Castle.StatueRgSteps; } else if (UpType == 3) { Steps = &Castle.StatueHpSteps; } else { return false; } }
	else { return false; }
	const int32 MaxUp = FMath::Min(Castle.MaxNpcUpgrade, Steps->Num());
	if (MaxUp <= 0) { return false; }
	int32 CurLevel = 0; int32 NxtLevel = 0;
	if (UpType == 3)
	{
		for (int32 i = 0; i < MaxUp; ++i) { if (Npc.MaxHp >= (*Steps)[i].Value) { CurLevel = i + 1; } }
		for (int32 i = 0; i < MaxUp; ++i) { if (UpValue >= (*Steps)[i].Value) { NxtLevel = i + 1; } }
	}
	else
	{
		CurLevel = (UpType == 1) ? Npc.DfLevel : Npc.RgLevel;
		NxtLevel = UpValue;
	}
	if (NxtLevel < 1 || NxtLevel > MaxUp || NxtLevel != CurLevel + 1) { return false; }
	OutNextLevel = NxtLevel;
	OutStep = (*Steps)[NxtLevel - 1];
	OutSendValue = (UpType == 3) ? OutStep.Value : NxtLevel;
	OutUpIndex = NxtLevel - 1;
	return true;
}

int32 UAoaGameServerSubsystem::CastleCountGems(FCharRecord& Rec) const
{
	Rec.EnsureInventory();
	const int32 GemId = Castle.GemItem;
	if (GemId <= 0 || Rec.Inventory.Num() != 249 * 16) { return 0; }
	int32 Count = 0;
	for (int32 Slot = 12; Slot < 249; ++Slot)
	{
		const uint8* Row = Rec.Inventory.GetData() + Slot * 16;
		FAoaItemEnhancement Enh;
		if (!AoaItemRow::Decode(Row, Enh)) { continue; }
		const int32 ItemId = static_cast<int32>(Row[0]) | (static_cast<int32>(Row[1]) << 8);
		if (ItemId == GemId) { Count += static_cast<int32>(Row[2]); }
	}
	return Count;
}

int32 UAoaGameServerSubsystem::CastleConsumeGems(FCharRecord& Rec, int32 Count)
{
	if (Count <= 0) { return 0; }
	Rec.EnsureInventory();
	const int32 GemId = Castle.GemItem;
	if (GemId <= 0 || Rec.Inventory.Num() != 249 * 16) { return 0; }
	int32 Remaining = Count; int32 Consumed = 0;
	for (int32 Slot = 12; Slot < 249 && Remaining > 0; ++Slot)
	{
		uint8* Row = Rec.Inventory.GetData() + Slot * 16;
		FAoaItemEnhancement Enh;
		if (!AoaItemRow::Decode(Row, Enh)) { continue; }
		const int32 ItemId = static_cast<int32>(Row[0]) | (static_cast<int32>(Row[1]) << 8);
		if (ItemId != GemId) { continue; }
		const int32 Qty = static_cast<int32>(Row[2]);
		if (Qty <= 0) { continue; }
		const int32 Take = FMath::Min(Qty, Remaining);
		if (Take >= Qty) { AoaItemRow::Clear(Row); } else { Row[2] = static_cast<uint8>(Qty - Take); }
		Remaining -= Take; Consumed += Take;
	}
	return Consumed;
}

void UAoaGameServerSubsystem::HandleCastleNpcBuy(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName, bool bIsLeader, bool bIsSubLeader)
{
	if (Size < 12) { return; }
	const int32 Number = static_cast<int32>(GetLE32(P + 4));
	const int32 NpcIdx = static_cast<int32>(GetLE32(P + 8));
	++CounterCastleNpcBuyReqs;
	auto SendBuyAns = [&](uint8 Res)
	{
		// PMSG_ANS_NPCBUY (16 B): result@4, pad, iNpcNumber@8, iNpcIndex@12 (layout MSVC com padding do struct original)
		TArray<uint8> R; R.SetNumZeroed(16);
		R[0] = 0xC1; R[1] = 16; R[2] = 0xB2; R[3] = 0x05; R[4] = Res;
		PutLE32(R, 8, static_cast<uint32>(Number));
		PutLE32(R, 12, static_cast<uint32>(NpcIdx));
		SendPlainOrC4(Session, R);
	};
	if (GuildName.IsEmpty()) { LastCastleResult = FString::Printf(TEXT("castle npcbuy ignorado name=%s number=%d index=%d reason=sem_guilda"), *CharName, Number, NpcIdx); return; }
	const bool bAuth = !Castle.OwnerGuild.IsEmpty() && Castle.OwnerGuild.Equals(GuildName, ESearchCase::IgnoreCase) && (bIsLeader || bIsSubLeader);
	if (!bAuth) { LastCastleResult = FString::Printf(TEXT("castle npcbuy negado name=%s guild=%s owner=%s rank_ok=%d"), *CharName, *GuildName, *Castle.OwnerGuild, (bIsLeader || bIsSubLeader) ? 1 : 0); return; }
	const FCastleNpcCache* Def = CastleFindNpc(CastleNpcDefs, Number, NpcIdx);
	if (!Def) { Def = CastleFindNpc(CastleNpcCache, Number, NpcIdx); }
	if (!Def) { SendBuyAns(0); LastCastleResult = FString::Printf(TEXT("castle npcbuy fail name=%s guild=%s number=%d index=%d result=0 reason=npc_desconhecido"), *CharName, *GuildName, Number, NpcIdx); return; }
	if (CastleFindNpc(CastleNpcCache, Number, NpcIdx)) { SendBuyAns(0); LastCastleResult = FString::Printf(TEXT("castle npcbuy fail name=%s guild=%s number=%d index=%d result=0 reason=npc_ja_existe"), *CharName, *GuildName, Number, NpcIdx); return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	FCharRecord* CharRec = FindMutableCharRecord(CharName);
	if (!Acc || !CharRec) { SendBuyAns(0); return; }
	const int32 Cost = CastleNpcBuyCost(*Def);
	if (CharRec->Zen < static_cast<int64>(Cost)) { SendBuyAns(3); LastCastleResult = FString::Printf(TEXT("castle npcbuy fail name=%s guild=%s number=%d index=%d result=3 reason=zen_insuficiente cost=%d zen=%lld"), *CharName, *GuildName, Number, NpcIdx, Cost, CharRec->Zen); return; }
	SendDataCastleNpcBuy(Session.GuildIndex, *Def, Cost);
	LastCastleResult = FString::Printf(TEXT("castle npcbuy req name=%s guild=%s number=%d index=%d cost=%d zen=%lld"), *CharName, *GuildName, Number, NpcIdx, Cost, CharRec->Zen);
}

void UAoaGameServerSubsystem::HandleCastleNpcRepair(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName, bool bIsLeader, bool bIsSubLeader)
{
	if (Size < 12) { return; }
	const int32 Number = static_cast<int32>(GetLE32(P + 4));
	const int32 NpcIdx = static_cast<int32>(GetLE32(P + 8));
	++CounterCastleNpcRepairReqs;
	auto SendRepairAns = [&](uint8 Res, int32 Hp, int32 MaxHp)
	{
		// PMSG_ANS_NPCREPAIR (24 B): result@4, iNpcNumber@8, iNpcIndex@12, iNpcHP@16, iNpcMaxHP@20
		TArray<uint8> R; R.SetNumZeroed(24);
		R[0] = 0xC1; R[1] = 24; R[2] = 0xB2; R[3] = 0x06; R[4] = Res;
		PutLE32(R, 8, static_cast<uint32>(Number));
		PutLE32(R, 12, static_cast<uint32>(NpcIdx));
		PutLE32(R, 16, static_cast<uint32>(Hp));
		PutLE32(R, 20, static_cast<uint32>(MaxHp));
		SendPlainOrC4(Session, R);
	};
	if (GuildName.IsEmpty()) { LastCastleResult = FString::Printf(TEXT("castle npcrepair ignorado name=%s number=%d index=%d reason=sem_guilda"), *CharName, Number, NpcIdx); return; }
	const bool bAuth = !Castle.OwnerGuild.IsEmpty() && Castle.OwnerGuild.Equals(GuildName, ESearchCase::IgnoreCase) && (bIsLeader || bIsSubLeader);
	if (!bAuth) { LastCastleResult = FString::Printf(TEXT("castle npcrepair negado name=%s guild=%s owner=%s rank_ok=%d"), *CharName, *GuildName, *Castle.OwnerGuild, (bIsLeader || bIsSubLeader) ? 1 : 0); return; }
	FCastleNpcCache* Npc = CastleFindNpcMutable(CastleNpcCache, Number, NpcIdx);
	if (!Npc || Npc->Hp <= 0) { SendRepairAns(0, 0, 0); LastCastleResult = FString::Printf(TEXT("castle npcrepair fail name=%s guild=%s number=%d index=%d result=0 reason=npc_inexistente_ou_morto"), *CharName, *GuildName, Number, NpcIdx); return; }
	if (Npc->Hp >= Npc->MaxHp) { SendRepairAns(0, 0, 0); LastCastleResult = FString::Printf(TEXT("castle npcrepair fail name=%s guild=%s number=%d index=%d result=0 reason=npc_ja_cheio hp=%d/%d"), *CharName, *GuildName, Number, NpcIdx, Npc->Hp, Npc->MaxHp); return; }
	const int64 Cost64 = CastleNpcRepairCost(*Npc);
	if (Cost64 < 0) { SendRepairAns(0, 0, 0); LastCastleResult = FString::Printf(TEXT("castle npcrepair fail name=%s guild=%s number=%d index=%d result=0 reason=numero_nao_reparavel"), *CharName, *GuildName, Number, NpcIdx); return; }
	FCharRecord* CharRec = FindMutableCharRecord(CharName);
	if (!CharRec) { SendRepairAns(0, 0, 0); return; }
	if (CharRec->Zen < Cost64) { SendRepairAns(3, 0, 0); LastCastleResult = FString::Printf(TEXT("castle npcrepair fail name=%s guild=%s number=%d index=%d result=3 reason=zen_insuficiente cost=%lld zen=%lld"), *CharName, *GuildName, Number, NpcIdx, Cost64, CharRec->Zen); return; }
	SendDataCastleNpcRepair(Session.GuildIndex, Number, NpcIdx, static_cast<int32>(Cost64));
	LastCastleResult = FString::Printf(TEXT("castle npcrepair req name=%s guild=%s number=%d index=%d cost=%lld zen=%lld hp=%d/%d"), *CharName, *GuildName, Number, NpcIdx, Cost64, CharRec->Zen, Npc->Hp, Npc->MaxHp);
}

void UAoaGameServerSubsystem::HandleCastleNpcUpgrade(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName, bool bIsLeader)
{
	if (Size < 20) { return; }
	const int32 Number = static_cast<int32>(GetLE32(P + 4));
	const int32 NpcIdx = static_cast<int32>(GetLE32(P + 8));
	const int32 UpType = static_cast<int32>(GetLE32(P + 12));
	const int32 UpValue = static_cast<int32>(GetLE32(P + 16));
	++CounterCastleNpcUpgradeReqs;
	auto SendUpgradeAns = [&](uint8 Res, int32 EchoType, int32 EchoValue)
	{
		// PMSG_ANS_NPCUPGRADE (24 B): result@4, iNpcNumber@8, iNpcIndex@12, iNpcUpType@16, iNpcUpValue@20
		TArray<uint8> R; R.SetNumZeroed(24);
		R[0] = 0xC1; R[1] = 24; R[2] = 0xB2; R[3] = 0x07; R[4] = Res;
		PutLE32(R, 8, static_cast<uint32>(Number));
		PutLE32(R, 12, static_cast<uint32>(NpcIdx));
		PutLE32(R, 16, static_cast<uint32>(EchoType));
		PutLE32(R, 20, static_cast<uint32>(EchoValue));
		SendPlainOrC4(Session, R);
	};
	if (GuildName.IsEmpty()) { LastCastleResult = FString::Printf(TEXT("castle npcupgrade ignorado name=%s number=%d index=%d reason=sem_guilda"), *CharName, Number, NpcIdx); return; }
	const bool bAuth = !Castle.OwnerGuild.IsEmpty() && Castle.OwnerGuild.Equals(GuildName, ESearchCase::IgnoreCase) && bIsLeader;
	if (!bAuth) { LastCastleResult = FString::Printf(TEXT("castle npcupgrade negado name=%s guild=%s owner=%s (exige mestre da guilda dona)"), *CharName, *GuildName, *Castle.OwnerGuild); return; }
	if (Number != 277 && Number != 283) { SendUpgradeAns(6, UpType, UpValue); LastCastleResult = FString::Printf(TEXT("castle npcupgrade fail name=%s number=%d index=%d type=%d value=%d result=6 reason=npc_sem_upgrade"), *CharName, Number, NpcIdx, UpType, UpValue); return; }
	FCastleNpcCache* Npc = CastleFindNpcMutable(CastleNpcCache, Number, NpcIdx);
	if (!Npc) { SendUpgradeAns(7, UpType, UpValue); LastCastleResult = FString::Printf(TEXT("castle npcupgrade fail name=%s number=%d index=%d type=%d value=%d result=7 reason=npc_inexistente"), *CharName, Number, NpcIdx, UpType, UpValue); return; }
	const bool bTypeOk = (Number == 277) ? (UpType == 1 || UpType == 3) : (UpType == 1 || UpType == 2 || UpType == 3);
	if (!bTypeOk) { SendUpgradeAns(5, UpType, UpValue); LastCastleResult = FString::Printf(TEXT("castle npcupgrade fail name=%s number=%d index=%d type=%d value=%d result=5 reason=uptype_invalido"), *CharName, Number, NpcIdx, UpType, UpValue); return; }
	FCastleUpgradeStep Step; int32 NextLevel = 0; int32 SendValue = 0; int32 UpIndex = 0;
	if (!CastleResolveUpgrade(Number, UpType, UpValue, *Npc, Step, NextLevel, SendValue, UpIndex))
	{
		SendUpgradeAns(6, UpType, UpValue);
		LastCastleResult = FString::Printf(TEXT("castle npcupgrade fail name=%s number=%d index=%d type=%d value=%d result=6 reason=nivel_invalido curDf=%d curRg=%d curHp=%d"), *CharName, Number, NpcIdx, UpType, UpValue, Npc->DfLevel, Npc->RgLevel, Npc->MaxHp);
		return;
	}
	FCharRecord* CharRec = FindMutableCharRecord(CharName);
	if (!CharRec) { SendUpgradeAns(0, UpType, UpValue); return; }
	if (CharRec->Zen < static_cast<int64>(Step.Zen)) { SendUpgradeAns(3, UpType, UpValue); LastCastleResult = FString::Printf(TEXT("castle npcupgrade fail name=%s number=%d index=%d type=%d value=%d result=3 reason=zen_insuficiente need=%d zen=%lld"), *CharName, Number, NpcIdx, UpType, UpValue, Step.Zen, CharRec->Zen); return; }
	const int32 Gems = CastleCountGems(*CharRec);
	if (Gems < Step.Gems) { SendUpgradeAns(4, UpType, UpValue); LastCastleResult = FString::Printf(TEXT("castle npcupgrade fail name=%s number=%d index=%d type=%d value=%d result=4 reason=gem_insuficiente need=%d gems=%d"), *CharName, Number, NpcIdx, UpType, UpValue, Step.Gems, Gems); return; }
	const int32 Consumed = CastleConsumeGems(*CharRec, Step.Gems);
	if (Consumed < Step.Gems) { SendUpgradeAns(4, UpType, UpValue); LastCastleResult = FString::Printf(TEXT("castle npcupgrade fail name=%s number=%d index=%d type=%d value=%d result=4 reason=gem_consume_falhou"), *CharName, Number, NpcIdx, UpType, UpValue); return; }
	// original PayForUpgradeDbNpc: debita ZEN e consome Gem of Defend antes de enviar GS_GDReqCastleNpcUpgrade
	CharRec->Zen = FMath::Max<int64>(0, CharRec->Zen - static_cast<int64>(Step.Zen));
	SaveAccounts();
	SendServerZenToClient(Session, CharRec->Zen);
	HandleCharacterItems(Session);
	SendDataCastleNpcUpgrade(Session.GuildIndex, Number, NpcIdx, UpType, SendValue, UpIndex);
	LastCastleResult = FString::Printf(TEXT("castle npcupgrade req name=%s guild=%s number=%d index=%d type=%d value=%d next=%d gems=%d zen=%d upto=DS"), *CharName, *GuildName, Number, NpcIdx, UpType, UpValue, NextLevel, Step.Gems, Step.Zen);
}

void UAoaGameServerSubsystem::HandleCastleGateOperate(FClientSession& Session, const uint8* P, int32 Size, const FString& CharName, const FString& GuildName)
{
	if (Size < 7) { return; }
	const int32 Operate = P[4];
	const int32 GateIndex = (static_cast<int32>(P[5]) << 8) | static_cast<int32>(P[6]);
	++CounterCastleGateOps;
	auto SendGateAns = [&](uint8 Res, int32 Op, int32 GateIdx)
	{
		// PMSG_ANS_CSGATEOPERATE (8 B): result@4, operate@5, index1@6, index2@7
		TArray<uint8> R; R.SetNumZeroed(8);
		R[0] = 0xC1; R[1] = 8; R[2] = 0xB2; R[3] = 0x12; R[4] = Res; R[5] = static_cast<uint8>(Op & 0xFF);
		R[6] = static_cast<uint8>((GateIdx >> 8) & 0xFF); R[7] = static_cast<uint8>(GateIdx & 0xFF);
		SendPlainOrC4(Session, R);
	};
	if (GuildName.IsEmpty()) { LastCastleResult = FString::Printf(TEXT("castle gateop ignorado name=%s gate=%d reason=sem_guilda"), *CharName, GateIndex); return; }
	bool bAllowed = false;
	if (Castle.State == 7) { bAllowed = true; } // STARTSIEGE: original exige CsJoinSide==1 (atacante); sem CsJoinSide por sessao, qualquer membro de guilda
	else if (!Castle.OwnerGuild.IsEmpty() && Castle.OwnerGuild.Equals(GuildName, ESearchCase::IgnoreCase)) { bAllowed = true; }
	else if (!Castle.OwnerGuild.IsEmpty())
	{
		const FAoaGuildRecordWire* Own = FindGuildByNameConst(Castle.OwnerGuild);
		const FAoaGuildRecordWire* Mine = FindGuildByNameConst(GuildName);
		if (Own && Mine && Own->UnionId != 0 && Own->UnionId == Mine->UnionId) { bAllowed = true; }
	}
	if (!bAllowed) { LastCastleResult = FString::Printf(TEXT("castle gateop negado name=%s guild=%s owner=%s state=%d gate=%d"), *CharName, *GuildName, *Castle.OwnerGuild, Castle.State, GateIndex); return; }
	FCastleNpcCache* Gate = CastleFindNpcMutable(CastleNpcCache, 277, GateIndex);
	if (!Gate) { SendGateAns(2, 0, 0xFFFF); LastCastleResult = FString::Printf(TEXT("castle gateop fail name=%s guild=%s gate=%d operate=%d result=2 reason=gate_inexistente"), *CharName, *GuildName, GateIndex, Operate); return; }
	if (Gate->Hp <= 0) { SendGateAns(2, 0, 0xFFFF); LastCastleResult = FString::Printf(TEXT("castle gateop fail name=%s guild=%s gate=%d operate=%d result=2 reason=gate_morto"), *CharName, *GuildName, GateIndex, Operate); return; }
	CastleGateStates.Add(GateIndex, Operate);
	SendGateAns(1, Operate, GateIndex);
	LastCastleResult = FString::Printf(TEXT("castle gateop name=%s guild=%s gate=%d operate=%d result=1 state=%d"), *CharName, *GuildName, GateIndex, Operate, Castle.State);
}

void UAoaGameServerSubsystem::HandleCastleSiegeList(FClientSession& Session, const uint8* P, int32 Size)
{
	// UE-CP-118: listas do Castle Siege (B3 NPC DB list, B4 guildas registradas, B5 guildas atacantes)
	if (Size < 3 || Session.State != 2 || !Castle.bEnabled) { return; }
	const bool bWide = (P[0] == 0xC2 || P[0] == 0xC4);
	const uint8 Head = bWide ? P[3] : P[2];
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { return; }
	const FString CharName = SessionCharName(Session);
	const FAoaGuildRecordWire* GuildPtr = GuildByChar.Find(CharName.ToLower());
	const FString GuildName = (GuildPtr && !GuildPtr->GuildName.IsEmpty()) ? GuildPtr->GuildName : FString();
	auto RankOf = [&]() -> int32
	{
		if (!GuildPtr) { return 0; }
		for (const FAoaGuildMemberWire& M : GuildPtr->Members) { if (M.Name.Equals(CharName, ESearchCase::IgnoreCase)) { return M.Rank; } }
		return 0;
	};
	const bool bOwner = !GuildName.IsEmpty() && Castle.OwnerGuild.Equals(GuildName, ESearchCase::IgnoreCase);
	if (Head == 0xB3)
	{
		// PMSG_REQ_NPCDBLIST (C1 04 B3 code@3): 1 = gate (277), 2 = statue (283); original exige dono + G_MASTER/G_SUB_MASTER
		const int32 Code = P[3];
		++CounterCastleNpcLists;
		if (GuildName.IsEmpty()) { LastCastleResult = FString::Printf(TEXT("castle npclist ignorado name=%s code=%d reason=sem_guilda"), *CharName, Code); return; }
		const bool bAuth = bOwner && RankOf() >= 1;
		const int32 Target = Code == 1 ? 277 : (Code == 2 ? 283 : 0);
		if (Target == 0) { LastCastleResult = FString::Printf(TEXT("castle npclist ignorado name=%s code=%d reason=code_invalido"), *CharName, Code); return; }
		TArray<const FCastleNpcCache*> Rows;
		if (bAuth) { for (const FCastleNpcCache& N : CastleNpcCache) { if (N.Number == Target) { Rows.Add(&N); if (Rows.Num() >= 50) { break; } } } }
		const int32 N = Rows.Num();
		// PMSG_ANS_NPCDBLIST (PWMSG 12 B + N * 28 B): btResult@4 (1 ok / 2 sem autoridade), iCount@8, entry: number, index, df, rg, maxhp, hp, x, y, live
		const int32 Total = 12 + N * 28;
		TArray<uint8> R; R.SetNumZeroed(Total);
		R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0xB3;
		R[4] = bAuth ? 1 : 2;
		PutLE32(R, 8, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const int32 O = 12 + i * 28;
			const FCastleNpcCache& Npc = *Rows[i];
			PutLE32(R, O + 0, static_cast<uint32>(Npc.Number));
			PutLE32(R, O + 4, static_cast<uint32>(Npc.Index));
			PutLE32(R, O + 8, static_cast<uint32>(Npc.DfLevel));
			PutLE32(R, O + 12, static_cast<uint32>(Npc.RgLevel));
			PutLE32(R, O + 16, static_cast<uint32>(Npc.MaxHp));
			PutLE32(R, O + 20, static_cast<uint32>(Npc.Hp));
			R[O + 24] = Npc.X; R[O + 25] = Npc.Y; R[O + 26] = Npc.Hp > 0 ? 1 : 0;
		}
		SendPlainOrC4(Session, R);
		LastCastleResult = FString::Printf(TEXT("castle npclist name=%s guild=%s code=%d result=%d count=%d"), *CharName, *GuildName, Code, bAuth ? 1 : 2, N);
		return;
	}
	if (Head == 0xB4)
	{
		// CGReqCsRegGuildList: pede 0x83 (ALLGUILDREGINFO) ao DataServer; a resposta vira C2 B4 para esta sessao
		++CounterCastleRegLists;
		SendDataCastleExtra(0x83, Session.GuildIndex);
		LastCastleResult = FString::Printf(TEXT("castle regguilds req name=%s guild=%s index=%d"), *CharName, *GuildName, Session.GuildIndex);
		return;
	}
	if (Head == 0xB5)
	{
		// original GetCsAttkGuildList: exige NOTIFY(5) ou READYSIEGE(6); sem total guild info -> 3
		++CounterCastleAttackLists;
		uint8 Res = 1;
		if (Castle.State != 5 && Castle.State != 6) { Res = 2; }
		else if (!bCastleTotalLoaded) { Res = 3; }
		const int32 N = (Res == 1) ? FMath::Min(CastleTotalCache.Num(), 100) : 0;
		// PMSG_ANS_CSATTKGUILDLIST (PWMSG 12 B + N * 16 B): btResult@4, iCount@8, entry: joinSide@0, involved@1, name[8]@2, pad, score LE32@12
		const int32 Total = 12 + N * 16;
		TArray<uint8> R; R.SetNumZeroed(Total);
		R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0xB5;
		R[4] = Res;
		PutLE32(R, 8, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const int32 O = 12 + i * 16;
			const FCastleTotalRow& Row = CastleTotalCache[i];
			R[O + 0] = static_cast<uint8>(Row.CsGuildID & 0xFF);
			R[O + 1] = Row.Involved != 0 ? 1 : 0;
			AoaGuildWire::WriteFixed(R, O + 2, 8, Row.Name);
			PutLE32(R, O + 12, static_cast<uint32>(Row.Score));
		}
		SendPlainOrC4(Session, R);
		LastCastleResult = FString::Printf(TEXT("castle attackguilds name=%s guild=%s state=%d result=%d count=%d"), *CharName, *GuildName, Castle.State, static_cast<int32>(Res), N);
		return;
	}
}

void UAoaGameServerSubsystem::HandleCastleSiegeMark(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 04 B9 02 (CGReqGuildMarkOfCastleOwner) -> C1 24 B9 02 + GuildMarkOfCastleOwner[32]@4
	if (Session.State != 2 || Size < 4 || !Castle.bEnabled) { return; }
	if (P[3] != 0x02) { return; }
	++CounterCastleOwnerMarks;
	if (Castle.OwnerGuild.IsEmpty()) { LastCastleResult = TEXT("castle ownermark sem guilda dona"); return; }
	const FAoaGuildRecordWire* G = FindGuildByNameConst(Castle.OwnerGuild);
	TArray<uint8> R; R.SetNumZeroed(36);
	R[0] = 0xC1; R[1] = 36; R[2] = 0xB9; R[3] = 0x02;
	if (G)
	{
		for (int32 i = 0; i < 32; ++i) { R[4 + i] = (i < G->Mark.Num()) ? G->Mark[i] : 0; }
	}
	SendPlainOrC4(Session, R);
	LastCastleResult = FString::Printf(TEXT("castle ownermark name=%s owner=%s guildFound=%d"), *SessionCharName(Session), *Castle.OwnerGuild, G ? 1 : 0);
}

FString UAoaGameServerSubsystem::CastleSiegeDev(const FString& Action, const FString& Arg1, const FString& Arg2, const FString& Arg3, const FString& Arg4)
{
	const FString Act = Action.ToLower();
	if (Act == TEXT("setstate")) { Castle.State = FMath::Clamp(FCString::Atoi(*Arg1), -1, 9); CastleLeftRemaining = static_cast<double>(Castle.StateLeftSec); }
	else if (Act == TEXT("setleft")) { Castle.StateLeftSec = FMath::Clamp(FCString::Atoi(*Arg1), 0, 604800); CastleLeftRemaining = static_cast<double>(Castle.StateLeftSec); }
	else if (Act == TEXT("setowner")) { Castle.OwnerGuild = Arg1.Left(8); Castle.OwnerGuildMaster = Arg2.Left(10); SendDataCastleOwnerChange(!Castle.OwnerGuild.IsEmpty(), Castle.OwnerGuild); }
	else if (Act == TEXT("addmoney")) { Castle.Money = FMath::Max<int64>(0, Castle.Money + FCString::Atoi64(*Arg1)); }
	else if (Act == TEXT("reset")) { Castle.GuildMarks.Reset(); Castle.GuildGiveUp.Reset(); Castle.GuildOrder.Reset(); CastleRegCache.Reset(); }
	else if (Act == TEXT("npchp") && !Arg1.IsEmpty())
	{
		if (FCastleNpcCache* Npc = CastleFindNpcMutable(CastleNpcCache, FCString::Atoi(*Arg1), FCString::Atoi(*Arg2)))
		{
			Npc->Hp = FMath::Clamp(FCString::Atoi(*Arg3), 0, FMath::Max(0, Npc->MaxHp));
			return FString::Printf(TEXT("npchp=1 number=%d index=%d hp=%d maxhp=%d | %s"), Npc->Number, Npc->Index, Npc->Hp, Npc->MaxHp, *GetCastleSiegeSummary());
		}
		return FString::Printf(TEXT("npchp=0 number=%s index=%s | %s"), *Arg1, *Arg2, *GetCastleSiegeSummary());
	}
	else if (Act == TEXT("addtotal") && !Arg1.IsEmpty())
	{
		FCastleTotalRow Row;
		Row.Name = Arg1.Left(8);
		Row.CsGuildID = FCString::Atoi(*Arg2);
		Row.Involved = FCString::Atoi(*Arg3);
		Row.Score = FCString::Atoi(*Arg4);
		bool bFound = false;
		for (FCastleTotalRow& T : CastleTotalCache) { if (T.Name.Equals(Row.Name, ESearchCase::IgnoreCase)) { T = Row; bFound = true; break; } }
		if (!bFound) { CastleTotalCache.Add(Row); }
		bCastleTotalLoaded = true;
		SendDataCastleExtra(0x87, 0);
		return FString::Printf(TEXT("addtotal=1 guild=%s id=%d involved=%d score=%d total=%d | %s"), *Row.Name, Row.CsGuildID, Row.Involved, Row.Score, CastleTotalCache.Num(), *GetCastleSiegeSummary());
	}
	else if (Act == TEXT("refresh")) { SendDataCastleGet(0); }
	else if (Act == TEXT("last")) { return LastCastleResult; }
	else if (Act == TEXT("npclist"))
	{
		FString Out = FString::Printf(TEXT("castle npcs=%d defs=%d |"), CastleNpcCache.Num(), CastleNpcDefs.Num());
		for (const FCastleNpcCache& N : CastleNpcCache) { Out += FString::Printf(TEXT(" [%d:%d df=%d rg=%d hp=%d/%d x=%d y=%d dir=%d]"), N.Number, N.Index, N.DfLevel, N.RgLevel, N.Hp, N.MaxHp, N.X, N.Y, N.Dir); }
		Out += TEXT(" | totalguilds=");
		for (const FCastleTotalRow& T : CastleTotalCache) { Out += FString::Printf(TEXT(" [%s id=%d inv=%d score=%d]"), *T.Name, T.CsGuildID, T.Involved, T.Score); }
		Out += TEXT(" | gates=");
		for (const TPair<int32, int32>& G : CastleGateStates) { Out += FString::Printf(TEXT(" [%d=%d]"), G.Key, G.Value); }
		return Out;
	}
	return GetCastleSiegeSummary();
}

FString UAoaGameServerSubsystem::GetCastleSiegeSummary() const
{
	int32 GiveUpCount = 0;
	for (const TPair<FString, bool>& Pair : Castle.GuildGiveUp) { if (Pair.Value) { ++GiveUpCount; } }
	return FString::Printf(TEXT("castle enabled=%d state=%d left=%d loaded=%d owner=%s master=%s money=%lld tax=%d/%d/%d max=%d/%d/%d markItem=%d lv=%d refund=%d marks=%d giveup=%d guilds=%d npcs=%d/%d totalguilds=%d | stateReqs=%d dataGets=%d dataResps=%d regs=%d giveUps=%d regMarks=%d taxOps=%d draws=%d ownerMarks=%d | extraResps=%d npcBuyReqs=%d npcRepairReqs=%d npcUpgradeReqs=%d npcOps=%d npcLists=%d regLists=%d attackLists=%d gateOps=%d last=%s"),
		Castle.bEnabled ? 1 : 0, Castle.State, FMath::Max(0, static_cast<int32>(FMath::RoundToInt(CastleLeftRemaining))), Castle.bLoaded ? 1 : 0, *Castle.OwnerGuild, *Castle.OwnerGuildMaster, Castle.Money,
		Castle.TaxRateChaos, Castle.TaxRateStore, Castle.TaxHuntZone, Castle.MaxTaxRateChaos, Castle.MaxTaxRateStore, Castle.MaxHuntZone, Castle.RegisterMarkItem, Castle.RegisterMarkLevel, Castle.RefundPerMark,
		Castle.GuildMarks.Num(), GiveUpCount, Castle.GuildOrder.Num(), CastleNpcCache.Num(), CastleNpcDefs.Num(), CastleTotalCache.Num(),
		CounterCastleStateReqs, CounterCastleDataGets, CounterCastleDataResponses, CounterCastleRegs, CounterCastleGiveUps, CounterCastleRegMarks, CounterCastleTaxOps, CounterCastleDrawOuts, CounterCastleOwnerMarks,
		CounterCastleExtraResps, CounterCastleNpcBuyReqs, CounterCastleNpcRepairReqs, CounterCastleNpcUpgradeReqs, CounterCastleNpcOps, CounterCastleNpcLists, CounterCastleRegLists, CounterCastleAttackLists, CounterCastleGateOps, *LastCastleResult);
}

FString UAoaGameServerSubsystem::SetEquipmentItemDev(const FString& Name, int32 Row, int32 ItemId, int32 Level)
{
	FCharRecord* Rec = FindMutableCharRecord(Name);
	if (!Rec) { return FString::Printf(TEXT("setequip=0 reason=char_nao_encontrado name=%s"), *Name); }
	if (Row < 0 || Row > 11 || ItemId < 0 || ItemId > 65535) { return TEXT("setequip=0 reason=linha_ou_item_invalido"); }
	Rec->EnsureInventory();
	uint8* Dst = Rec->Inventory.GetData() + Row * 16;
	if (ItemId == 0) { AoaItemRow::Clear(Dst); }
	else
	{
		FAoaItemEnhancement Enh;
		Enh.UpgradeLevel = FMath::Clamp(Level, 0, 15);
		Enh.EnsureSockets();
		AoaItemRow::Encode(Dst, ItemId, 1, Enh);
	}
	SaveAccounts();
	FClientSession* Sess = FindSessionByCharName(Name);
	if (Sess) { HandleCharacterItems(*Sess); }
	return FString::Printf(TEXT("setequip=1 name=%s row=%d item=%d level=%d"), *Name, Row, ItemId, FMath::Clamp(Level, 0, 15));
}

FString UAoaGameServerSubsystem::AddInventoryItemDev(const FString& Name, int32 Slot, int32 ItemId, int32 Level, int32 Qty)
{
	FCharRecord* Rec = FindMutableCharRecord(Name);
	if (!Rec) { return FString::Printf(TEXT("addinv=0 reason=char_nao_encontrado name=%s"), *Name); }
	if (Slot < 12 || Slot >= 249 || ItemId <= 0) { return TEXT("addinv=0 reason=slot_ou_item_invalido"); }
	Rec->EnsureInventory();
	FAoaItemEnhancement Enh;
	Enh.UpgradeLevel = FMath::Clamp(Level, 0, 15);
	Enh.EnsureSockets();
	const int32 Q = FMath::Clamp(Qty, 1, 255);
	AoaItemRow::Encode(Rec->Inventory.GetData() + Slot * 16, ItemId, Q, Enh);
	SaveAccounts();
	FClientSession* Sess = FindSessionByCharName(Name);
	if (Sess) { HandleCharacterItems(*Sess); }
	return FString::Printf(TEXT("addinv=1 name=%s slot=%d item=%d level=%d qty=%d"), *Name, Slot, ItemId, Enh.UpgradeLevel, Q);
}

FString UAoaGameServerSubsystem::GetMasterSummary(const FString& Name) const
{
	if (!Name.IsEmpty())
	{
		const FMasterCharState* S = MasterByChar.Find(Name.ToLower());
		if (!S) { return FString::Printf(TEXT("master name=%s sem_estado"), *Name); }
		FString List; int32 Count = 0;
		for (int32 n = 0; n < 120; ++n)
		{
			const int32 NodeId = S->Skills[n * 3] | (S->Skills[n * 3 + 2] << 8);
			if (NodeId == 0xFFFF) { continue; }
			++Count;
			List += FString::Printf(TEXT("%d:%d "), NodeId, static_cast<int32>(S->Skills[n * 3 + 1]));
		}
		return FString::Printf(TEXT("master name=%s loaded=%d level=%d point=%d experience=%lld skills=%d | %s"), *Name, S->bLoaded ? 1 : 0, S->MasterLevel, S->MasterPoint, S->MasterExperience, Count, *List);
	}
	FString Out = FString::Printf(TEXT("master chars=%d | "), MasterByChar.Num());
	for (const TPair<FString, FMasterCharState>& Pair : MasterByChar)
	{
		Out += FString::Printf(TEXT("[%s loaded=%d level=%d point=%d exp=%lld] "), *Pair.Key, Pair.Value.bLoaded ? 1 : 0, Pair.Value.MasterLevel, Pair.Value.MasterPoint, Pair.Value.MasterExperience);
	}
	return Out;
}

FString UAoaGameServerSubsystem::GetCashSummary(const FString& Account) const
{
	if (!Account.IsEmpty())
	{
		const FCashAccountState* S = CashByAccount.Find(Account.ToLower());
		if (!S) { return FString::Printf(TEXT("cash account=%s sem_estado"), *Account); }
		FString It;
		for (const FCashReconItem& I : S->Items) { It += FString::Printf(TEXT("[base=%d main=%d pkg=%d coin=%.2f type=%d] "), I.Base, I.Main, I.Package, I.Coin, I.ProductType); }
		return FString::Printf(TEXT("cash account=%s loaded=%d wcoin_c=%lld wcoin_p=%lld goblin=%lld items=%d | %s"), *Account, S->bLoaded ? 1 : 0, S->WCoinC, S->WCoinP, S->GoblinPoint, S->Items.Num(), *It);
	}
	FString Out = FString::Printf(TEXT("cash accounts=%d | "), CashByAccount.Num());
	for (const TPair<FString, FCashAccountState>& Pair : CashByAccount)
	{
		Out += FString::Printf(TEXT("[%s loaded=%d wcoin_c=%lld wcoin_p=%lld goblin=%lld items=%d] "), *Pair.Key, Pair.Value.bLoaded ? 1 : 0, Pair.Value.WCoinC, Pair.Value.WCoinP, Pair.Value.GoblinPoint, Pair.Value.Items.Num());
	}
	return Out;
}

// ================================================================ UE-CP-099: NpcTalk (Leo 371 / Santa 465 / mordomos Gens 543-544)

UAoaGameServerSubsystem::FCharRecord* UAoaGameServerSubsystem::FindMutableCharRecord(const FString& Name, FAccountRecord** OutAcc)
{
	for (FAccountRecord& A : Accounts)
	{
		for (FCharRecord& C : A.Characters)
		{
			if (C.Name.Equals(Name, ESearchCase::IgnoreCase))
			{
				if (OutAcc) { *OutAcc = &A; }
				return &C;
			}
		}
	}
	return nullptr;
}

int32 UAoaGameServerSubsystem::GensStewardContribution(int32 StewardClass, const FGensCharState& State) const
{
	// replica literal do original (GensSystem.cpp NpcGensDuprianSteward / NpcGensVarnertSteward):
	// mordomo Duprian (543) mostra contribuicao se a familia for VARNERT (1); mordomo Vanert (544) se for DUPRIAN (2).
	if (StewardClass == NpcTalkDuprianClass) { return State.Family == 1 ? State.Contribution : 0; }
	if (StewardClass == NpcTalkVanertClass) { return State.Family == 2 ? State.Contribution : 0; }
	return 0;
}

bool UAoaGameServerSubsystem::SendServerCommand(FClientSession& Session, uint8 Type, uint8 Cmd1, uint8 Cmd2)
{
	// GCServerCommandSend original: C1 07 F3 40 type cmd1 cmd2
	TArray<uint8> R; R.SetNumZeroed(7);
	R[0] = 0xC1; R[1] = 7; R[2] = 0xF3; R[3] = 0x40; R[4] = Type; R[5] = Cmd1; R[6] = Cmd2;
	return SendPlainOrC4(Session, R);
}

bool UAoaGameServerSubsystem::SendQuestWorldNpcTalk(FClientSession& Session, int32 MonsterClass, int32 Contribution)
{
	// PMSG_QUEST_WORLD_NPC_TALK_SEND original: C1 0A F9 01 MonsterClass(2) contribution(4)
	TArray<uint8> R; R.SetNumZeroed(10);
	R[0] = 0xC1; R[1] = 10; R[2] = 0xF9; R[3] = 0x01;
	PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(MonsterClass, 0, 65535)));
	PutLE32(R, 6, static_cast<uint32>(FMath::Max(0, Contribution)));
	return SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::LoadShopNpcConfig()
{
	ShopIdByNpcClass.Reset();
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("shop_npcs.json"));
	TSharedPtr<FJsonObject> Root;
	if (!ReadJsonFile(Path, Root)) { return; }
	const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
	if (!Root->TryGetArrayField(TEXT("npcs"), Arr) || !Arr) { return; }
	for (const TSharedPtr<FJsonValue>& NV : *Arr)
	{
		const TSharedPtr<FJsonObject> NO = NV.IsValid() ? NV->AsObject() : nullptr;
		if (!NO.IsValid()) { continue; }
		const int32 ShopId = JInt(NO, TEXT("shopId"), -1);
		const int32 MonsterClass = JInt(NO, TEXT("monsterClass"), -1);
		if (ShopId >= 0 && MonsterClass > 0) { ShopIdByNpcClass.Add(MonsterClass, ShopId); }
	}
}

void UAoaGameServerSubsystem::SendNpcTalkShopOpen(FClientSession& Session, int32 ShopId, int32 NpcClass)
{
	// original CNpcTalk::CGNpcTalkRecv -> PMSG_NPC_TALK_SEND result=0 (C3 30, 11 B) + GCShopItemListSend (C2 31)
	LastNpcTalkShopId = ShopId;
	TArray<uint8> Open; Open.SetNumZeroed(11);
	Open[0] = 0xC1; Open[1] = 11; Open[2] = 0x30; Open[3] = 0; // result=0 @3 + level[7]
	SendPlainOrC4(Session, Open);
	UWorld* W = GetWorld();
	UAoaGameDataSubsystem* GD = W ? W->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	FAoaGameShopRecord Shop;
	if (!GD || !GD->FindShop(ShopId, Shop)) { return; }
	const int32 Count = FMath::Clamp(Shop.Items.Num(), 0, 255);
	const int32 Total = 6 + Count * 13;
	TArray<uint8> R; R.SetNumZeroed(Total);
	R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF);
	R[3] = 0x31; R[4] = 0; R[5] = static_cast<uint8>(Count);
	for (int32 i = 0; i < Count; ++i)
	{
		const FAoaGameShopItemRecord& It = Shop.Items[i];
		uint8* E = R.GetData() + 6 + i * 13;
		E[0] = static_cast<uint8>(i & 0xFF);
		uint8* Info = E + 1;
		const int32 Idx = It.ItemId;
		const int32 Level = FMath::Clamp(It.Level, 0, 15);
		const int32 Skill = It.Skill != 0 ? 1 : 0;
		const int32 Luck = It.Luck != 0 ? 1 : 0;
		const int32 Option = FMath::Clamp(It.Option, 0, 7);
		Info[0] = static_cast<uint8>(Idx & 0xFF);
		Info[1] = static_cast<uint8>(((Level & 0x0F) << 3) | (Skill << 7) | (Luck << 2) | (Option & 3));
		Info[2] = static_cast<uint8>(It.Dur > 0 ? FMath::Clamp(It.Dur, 0, 255) : 0xFF);
		Info[3] = static_cast<uint8>((((Idx & 0x100) >> 1) & 0x80) | ((Option > 3 ? 1 : 0) << 6) | (FMath::Clamp(It.Excellent, 0, 63) & 0x3F));
		Info[4] = 0; // SetOption
		Info[5] = static_cast<uint8>((Idx & 0x1E00) >> 5);
		Info[6] = 0; // Harmony / SocketBonus
		FMemory::Memset(Info + 7, 0xFF, 5);
	}
	SendPlainOrC4(Session, R);
	LastNpcTalkResult = FString::Printf(TEXT("npctalk shop open name=%s class=%d shop=%d items=%d"), *SessionCharName(Session), NpcClass, ShopId, Count);
}

void UAoaGameServerSubsystem::SendServerTeleportToClient(FClientSession& Session, int32 Map, int32 X, int32 Y)
{
	// UE-CP-113: extensao C2 00 0A F3 56 | map@5(u8) | x LE16@6 | y LE16@8 (Snowman gate 22 / gObjMoveGate)
	TArray<uint8> R; R.SetNumZeroed(10);
	R[0] = 0xC2; R[1] = 0x00; R[2] = 10; R[3] = 0xF3; R[4] = 0x56;
	R[5] = static_cast<uint8>(FMath::Clamp(Map, 0, 255));
	PutLE16(R, 6, static_cast<uint16>(FMath::Clamp(X, 0, 65535)));
	PutLE16(R, 8, static_cast<uint16>(FMath::Clamp(Y, 0, 65535)));
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::SendServerZenToClient(FClientSession& Session, int64 Zen)
{
	// UE-CP-113: extensao C2 00 0D F3 57 | Zen LE64@5
	TArray<uint8> R; R.SetNumZeroed(13);
	R[0] = 0xC2; R[1] = 0x00; R[2] = 13; R[3] = 0xF3; R[4] = 0x57;
	AoaPutLE64(R, 5, static_cast<uint64>(FMath::Max<int64>(0, Zen)));
	SendPlainOrC4(Session, R);
}

FString UAoaGameServerSubsystem::GiveZenTo(const FString& Name, int64 Amount)
{
	FCharRecord* C = FindMutableCharRecord(Name);
	if (!C) { return FString::Printf(TEXT("givezen=0 reason=char_nao_encontrado name=%s"), *Name); }
	C->Zen = FMath::Max<int64>(0, C->Zen + Amount);
	SaveAccounts();
	FClientSession* Sess = FindSessionByCharName(Name);
	if (Sess) { SendServerZenToClient(*Sess, C->Zen); }
	return FString::Printf(TEXT("givezen=1 name=%s amount=%lld zen=%lld session=%d"), *Name, Amount, C->Zen, Sess ? 1 : 0);
}

void UAoaGameServerSubsystem::HandleNpcTalkClient(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 05 30 index[2] (PMSG_NPC_TALK_RECV): no UE o campo index[2] carrega a CLASSE do NPC (371 Leo / 465 Santa / 543-544 mordomos)
	if (Size < 5 || Session.State != 2) { return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	if (!Acc) { return; }
	const FCharRecord* Char = nullptr;
	for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Char = &C; break; } }
	if (!Char) { return; }
	++CounterNpcTalkTalks;
	const int32 NpcClass = static_cast<int32>(P[3] | (P[4] << 8));
	if (!bNpcTalkEnabled) { LastNpcTalkResult = FString::Printf(TEXT("npctalk disabled class=%d name=%s"), NpcClass, *Char->Name); return; }
	if (Session.InterfaceType != 0)
	{
		// original CNpcTalk::CGNpcTalkRecv: Interface.use != 0 / type != INTERFACE_NONE -> ignora
		LastNpcTalkResult = FString::Printf(TEXT("npctalk busy interface=%d class=%d name=%s"), Session.InterfaceType, NpcClass, *Char->Name);
		return;
	}
	if (NpcClass == NpcTalkLeoClass)
	{
		// original CNpcTalk::NpcLeoTheHelper -> GCServerCommandSend(idx,15,1,0)
		SendServerCommand(Session, 15, 1, 0);
		LastNpcTalkResult = FString::Printf(TEXT("npctalk leo open name=%s class=%d cmd=15/1/0"), *Char->Name, NpcClass);
		return;
	}
	if (NpcClass == NpcTalkSantaClass)
	{
		// original CNpcTalk::NpcSantaClaus -> GCServerCommandSend(idx,16,0,0)
		SendServerCommand(Session, 16, 0, 0);
		LastNpcTalkResult = FString::Printf(TEXT("npctalk santa open name=%s class=%d cmd=16/0/0"), *Char->Name, NpcClass);
		return;
	}
	if (NpcClass == NpcTalkDuprianClass || NpcClass == NpcTalkVanertClass)
	{
		// original CGensSystem::NpcGensDuprianSteward/VarnertSteward -> PMSG_QUEST_WORLD_NPC_TALK_SEND (0xF9:01)
		++CounterNpcTalkStewards;
		const FString Key = Char->Name.ToLower();
		FGensCharState& St = GensByChar.FindOrAdd(Key);
		if (!St.bLoaded)
		{
			// estado Gens ainda nao carregado: pede ao DataServer (0x11:02) e responde quando chegar
			Session.PendingStewardClass = NpcClass;
			SendDataGensPacket(0x02, Acc->Account, Char->Name);
			++CounterGensDataGets;
			LastNpcTalkResult = FString::Printf(TEXT("npctalk steward pending class=%d name=%s"), NpcClass, *Char->Name);
			return;
		}
		const int32 Contribution = GensStewardContribution(NpcClass, St);
		SendQuestWorldNpcTalk(Session, NpcClass, Contribution);
		LastNpcTalkResult = FString::Printf(TEXT("npctalk steward ok name=%s class=%d family=%d contribution=%d"), *Char->Name, NpcClass, St.Family, Contribution);
		return;
	}
	if (NpcClass == NpcTalkSnowmanClass)
	{
		// original CNpcTalk::NpcSnowman -> GCServerCommandSend(idx,17,0,0)
		SendServerCommand(Session, 17, 0, 0);
		++CounterNpcTalkSnowman;
		LastNpcTalkResult = FString::Printf(TEXT("npctalk snowman open name=%s class=%d cmd=17/0/0"), *Char->Name, NpcClass);
		return;
	}
	if (const int32* FoundShop = ShopIdByNpcClass.Find(NpcClass))
	{
		if (!bShopEnabled) { LastNpcTalkResult = FString::Printf(TEXT("npctalk shop disabled class=%d name=%s"), NpcClass, *Char->Name); return; }
		// original: Interface.use=1, Interface.type=INTERFACE_SHOP, TargetShopNumber = loja do NPC
		Session.InterfaceType = 1;
		Session.TargetShopId = *FoundShop;
		Session.bShopOpen = true;
		SendNpcTalkShopOpen(Session, *FoundShop, NpcClass);
		++CounterNpcTalkShops;
		++CounterShopOpens;
		LastShopResult = FString::Printf(TEXT("shop open name=%s class=%d shop=%d interface=1"), *Char->Name, NpcClass, *FoundShop);
		return;
	}
	LastNpcTalkResult = FString::Printf(TEXT("npctalk class=%d sem_acao name=%s"), NpcClass, *Char->Name);
}

void UAoaGameServerSubsystem::HandleNpcTalkExtra(FClientSession& Session, const uint8* P, int32 Size)
{
	// C1 04 D0 09 (Leo helper get) / C1 04 D0 10 (Santa get) -- original CGNpcLeoTheHelperRecv / CGNpcSantaClausRecv
	if (Size < 4 || Session.State != 2) { return; }
	const uint8 Sub = P[3];
	const FString CharName = SessionCharName(Session);
	if (Sub == 0x09)
	{
		if (!bNpcTalkEnabled) { return; }
		++CounterNpcTalkLeoGets;
		SendDataNpcTalkGet(0x00, Session);
		LastNpcTalkResult = FString::Printf(TEXT("npctalk leo request name=%s"), *CharName);
		return;
	}
	if (Sub == 0x10)
	{
		if (!bNpcTalkEnabled) { return; }
		++CounterNpcTalkSantaGets;
		SendDataNpcTalkGet(0x01, Session);
		LastNpcTalkResult = FString::Printf(TEXT("npctalk santa request name=%s"), *CharName);
		return;
	}
	if (Sub == 0x0A)
	{
		// original CGNpcSnowmanRecv -> gObjMoveGate(22): move para o gate configurado (default 22 -> Devias 218,50)
		if (!bNpcTalkEnabled) { return; }
		FCharRecord* CharRec = FindMutableCharRecord(CharName);
		UWorld* W = GetWorld();
		UAoaGameDataSubsystem* GD = W ? W->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
		FAoaGameGateInfo Gate;
		if (!CharRec || !GD || !GD->FindGate(NpcTalkSnowmanGate, Gate))
		{
			LastNpcTalkResult = FString::Printf(TEXT("npctalk snowman fail name=%s gate=%d reason=gate_ou_char_ausente"), *CharName, NpcTalkSnowmanGate);
			return;
		}
		CharRec->Map = Gate.Map; CharRec->X = Gate.Tx; CharRec->Y = Gate.Ty;
		SendServerTeleportToClient(Session, Gate.Map, Gate.Tx, Gate.Ty);
		++CounterNpcTalkSnowman;
		LastNpcTalkResult = FString::Printf(TEXT("npctalk snowman move ok name=%s gate=%d map=%d x=%d y=%d"), *CharName, NpcTalkSnowmanGate, Gate.Map, Gate.Tx, Gate.Ty);
	}
}

void UAoaGameServerSubsystem::HandleNpcTalkClose(FClientSession& Session)
{
	// C1 03 31 (CGNpcTalkCloseRecv): encerra a interface do jogador; INTERFACE_CASH_SHOP ignora o close (original)
	if (Session.State != 2) { return; }
	if (Session.InterfaceType == 2 || Session.bCashShopOpen)
	{
		LastNpcTalkResult = FString::Printf(TEXT("npctalk close ignored interface=2 name=%s"), *SessionCharName(Session));
		return;
	}
	const int32 OldType = Session.InterfaceType;
	Session.InterfaceType = 0;
	Session.TargetShopId = -1;
	Session.bShopOpen = false;
	Session.PendingStewardClass = 0;
	LastNpcTalkResult = FString::Printf(TEXT("npctalk close name=%s interface=%d"), *SessionCharName(Session), OldType);
}

void UAoaGameServerSubsystem::SendDataNpcTalkGet(uint8 Sub, FClientSession& Session)
{
	// SDHP_NPC_LEO_THE_HELPER_SEND / SDHP_NPC_SANTA_CLAUS_SEND: C1 1C 0E sub | index@4 | account[11]@6 | name[11]@17
	FAccountRecord* Acc = CurrentAccount(Session);
	const FString Account = Acc ? Acc->Account : FString();
	const FString Name = SessionCharName(Session);
	TArray<uint8> R; R.SetNumZeroed(28);
	R[0] = 0xC1; R[1] = 28; R[2] = 0x0E; R[3] = Sub;
	PutLE16(R, 4, static_cast<uint16>(Session.GuildIndex & 0xFFFF));
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	AoaGuildWire::WriteFixed(R, 17, 11, Name);
	if (SendToDataServer(R)) { ++CounterNpcTalkDataGets; }
}

void UAoaGameServerSubsystem::SendDataNpcTalkSave(uint8 Sub, const FString& Account, const FString& Name, uint8 InStatus)
{
	// SDHP_NPC_LEO_THE_HELPER_SAVE_SEND (0x30) / SANTA (0x31): C1 1D 0E sub | index@4 | account@6 | name@17 | status@28
	TArray<uint8> R; R.SetNumZeroed(29);
	R[0] = 0xC1; R[1] = 29; R[2] = 0x0E; R[3] = Sub;
	PutLE16(R, 4, 1);
	AoaGuildWire::WriteFixed(R, 6, 11, Account);
	AoaGuildWire::WriteFixed(R, 17, 11, Name);
	R[28] = InStatus;
	if (SendToDataServer(R)) { ++CounterNpcTalkSaves; }
}

int32 UAoaGameServerSubsystem::RollBagExcellentOption(FRandomStream& Rng, int32 Count) const
{
	// original CItemBag::GetItemNewOption: escolhe Count bits distintos entre MAX_EXC_OPTION (6)
	int32 NewOption = 0;
	int32 Added = 0;
	while (Added < Count && Added < 6)
	{
		const int32 Value = 1 << Rng.RandRange(0, 5);
		if ((NewOption & Value) == 0) { NewOption |= Value; ++Added; }
	}
	return NewOption;
}

bool UAoaGameServerSubsystem::DeliverNpcBagReward(FClientSession* Sess, int32 BagId, const FString& Account, const FString& Name, FString& OutDetail)
{
	UWorld* W = GetWorld();
	UAoaGameDataSubsystem* GD = W ? W->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { OutDetail = TEXT("gamedata=null"); return false; }
	FAoaGameEventBag Bag;
	if (!GD->FindEventBag(BagId, Bag)) { OutDetail = FString::Printf(TEXT("bag=%d nao_encontrado"), BagId); return false; }
	FCharRecord* CharRec = FindMutableCharRecord(Name);
	if (!CharRec) { OutDetail = FString::Printf(TEXT("personagem=%s nao_encontrado"), *Name); return false; }
	CharRec->EnsureInventory();
	const uint32 Seed = (NpcTalkRewardSeed >= 0)
		? static_cast<uint32>(NpcTalkRewardSeed + NpcTalkRewardRolls * 7919)
		: static_cast<uint32>(FPlatformTime::Cycles()) ^ static_cast<uint32>(NpcTalkRewardRolls * 2654435761u);
	++NpcTalkRewardRolls;
	FRandomStream Rng(static_cast<int32>(Seed));
	int32 Delivered = 0;
	int64 ZenGiven = 0;
	FString ItemText = TEXT("item=none");
	const int32 DropCount = FMath::Clamp(Bag.ItemDropCount, 0, 16);
	for (int32 n = 0; n < DropCount; ++n)
	{
		// original CItemBag::DropItem: rand%100 >= ItemDropRate -> cai Zen; rand%10000 < SetItemDropRate -> set item
		if (Rng.RandRange(0, 99) >= Bag.ItemDropRate)
		{
			ZenGiven += FMath::Max(0, Bag.DropZen);
			continue;
		}
		if (Rng.RandRange(0, 9999) < Bag.SetItemDropRate) { continue; }
		if (Bag.Items.Num() == 0) { continue; }
		const FAoaGameEventBagItem& Picked = Bag.Items[Rng.RandRange(0, Bag.Items.Num() - 1)];
		const int32 Level = (Picked.MinLevel >= Picked.MaxLevel) ? Picked.MinLevel : (Picked.MinLevel + Rng.RandRange(0, Picked.MaxLevel - Picked.MinLevel));
		const int32 NewOption = RollBagExcellentOption(Rng, FMath::Clamp(Picked.Excellent, 0, 6));
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(Picked.ItemId));
		if (!Def) { ItemText = FString::Printf(TEXT("mu.%d nao registrado"), Picked.ItemId); continue; }
		FAoaItemEnhancement Enh;
		Enh.UpgradeLevel = FMath::Clamp(Level, 0, 15);
		Enh.Skill = Picked.Skill != 0 ? 1 : 0;
		Enh.Luck = Picked.Luck != 0;
		Enh.AddOption = FMath::Clamp(Picked.Option, 0, 7);
		Enh.Excellent = static_cast<uint8>(NewOption & 0x3F);
		Enh.SetOption = 0;
		if (!bNpcTalkDeliverItems)
		{
			ItemText = FString::Printf(TEXT("mu.%d (%s) level=%d entrega_desabilitada"), Picked.ItemId, *Def->DisplayName.ToString(), Level);
			continue;
		}
		int32 FreeRow = -1;
		for (int32 S = 12; S < 249; ++S) { if (AoaItemRow::IsEmpty(CharRec->Inventory.GetData() + S * 16)) { FreeRow = S; break; } }
		if (FreeRow < 0)
		{
			OutDetail = FString::Printf(TEXT("inventario_cheio free=0 need=%d"), FMath::Max(1, DropCount));
			return false;
		}
		AoaItemRow::Encode(CharRec->Inventory.GetData() + FreeRow * 16, Picked.ItemId, 1, Enh);
		++Delivered;
		ItemText = FString::Printf(TEXT("mu.%d (%s) level=%d skill=%d luck=%d opt=%d exc=0x%02X slot=%d"), Picked.ItemId, *Def->DisplayName.ToString(), Level, Enh.Skill, Enh.Luck ? 1 : 0, Enh.AddOption, Enh.Excellent, FreeRow);
	}
	if (ZenGiven > 0)
	{
		CharRec->Zen += ZenGiven;
		if (Sess) { SendServerZenToClient(*Sess, CharRec->Zen); }
	}
	if (Sess && Delivered > 0) { HandleCharacterItems(*Sess); }
	if (Delivered > 0 || ZenGiven > 0) { SaveAccounts(); }
	OutDetail = FString::Printf(TEXT("bag=%d (%s) delivered=%d zen=%lld %s"), Bag.Id, *Bag.Name, Delivered, ZenGiven, *ItemText);
	return Delivered > 0 || ZenGiven > 0 || !bNpcTalkDeliverItems;
}

void UAoaGameServerSubsystem::HandleDataNpcTalk(const uint8* P, int32 Size)
{
	if (Size < 29) { return; }
	const uint8 Sub = P[3];
	const FString Account = AoaGuildWire::ReadFixed(P + 6, 11);
	const FString Name = AoaGuildWire::ReadFixed(P + 17, 11);
	const int32 NpcStatus = static_cast<int32>(P[28]);
	if (Name.IsEmpty()) { return; }
	++CounterNpcTalkDataResponses;
	FClientSession* Sess = FindSessionByCharName(Name);
	FNpcTalkCharState& St = NpcTalkByChar.FindOrAdd(Name.ToLower());
	if (Sub == 0x00)
	{
		// Leo the Helper (DataServer 0x0E:00) -- original DGNpcLeoTheHelperRecv
		St.LeoStatus = NpcStatus; St.bLeoLoaded = true;
		if (NpcStatus != 0)
		{
			++CounterNpcTalkAlready;
			LastNpcTalkResult = FString::Printf(TEXT("npctalk leo already name=%s status=%d"), *Name, NpcStatus);
			if (Sess) { SendServerCommand(*Sess, 15, 0, 0); }
			return;
		}
		FString Detail;
		if (!DeliverNpcBagReward(Sess, NpcTalkLeoBagId, Account, Name, Detail))
		{
			++CounterNpcTalkFull;
			LastNpcTalkResult = FString::Printf(TEXT("npctalk leo fail name=%s reason=%s"), *Name, *Detail);
			if (Sess) { SendServerCommand(*Sess, 15, 4, 0); } // UE: 4 = falha (inventario cheio)
			return;
		}
		St.LeoStatus = 1;
		++CounterNpcTalkRewards;
		++CounterNpcTalkRewardItems;
		SendDataNpcTalkSave(0x30, Account, Name, 1);
		LastNpcTalkResult = FString::Printf(TEXT("npctalk leo reward ok name=%s status=1 %s"), *Name, *Detail);
		return;
	}
	if (Sub == 0x01)
	{
		// Santa Claus (DataServer 0x0E:01) -- original DGNpcSantaClausRecv
		St.SantaStatus = NpcStatus; St.bSantaLoaded = true;
		if (NpcStatus != 0)
		{
			++CounterNpcTalkAlready;
			LastNpcTalkResult = FString::Printf(TEXT("npctalk santa already name=%s status=%d"), *Name, NpcStatus);
			if (Sess) { SendServerCommand(*Sess, 16, 2, 0); }
			return;
		}
		FString Detail;
		if (!DeliverNpcBagReward(Sess, NpcTalkSantaBagId, Account, Name, Detail))
		{
			++CounterNpcTalkFull;
			LastNpcTalkResult = FString::Printf(TEXT("npctalk santa fail name=%s reason=%s"), *Name, *Detail);
			if (Sess) { SendServerCommand(*Sess, 16, 4, 0); }
			return;
		}
		St.SantaStatus = 1;
		++CounterNpcTalkRewards;
		++CounterNpcTalkRewardItems;
		SendDataNpcTalkSave(0x31, Account, Name, 1);
		LastNpcTalkResult = FString::Printf(TEXT("npctalk santa reward ok name=%s status=1 %s"), *Name, *Detail);
		return;
	}
}

FString UAoaGameServerSubsystem::GetNpcTalkSummary() const
{
	FString Out = FString::Printf(TEXT("npctalk enabled=%d leoBag=%d santaBag=%d deliver=%d | "), bNpcTalkEnabled ? 1 : 0, NpcTalkLeoBagId, NpcTalkSantaBagId, bNpcTalkDeliverItems ? 1 : 0);
	for (const TPair<FString, FNpcTalkCharState>& Pair : NpcTalkByChar)
	{
		Out += FString::Printf(TEXT("[%s leo=%d/%d santa=%d/%d] "), *Pair.Key, Pair.Value.LeoStatus, Pair.Value.bLeoLoaded ? 1 : 0, Pair.Value.SantaStatus, Pair.Value.bSantaLoaded ? 1 : 0);
	}
	return Out;
}

FString UAoaGameServerSubsystem::GetNpcTalkMemberSummary(const FString& Name) const
{
	const FNpcTalkCharState* S = NpcTalkByChar.Find(Name.ToLower());
	if (!S) { return FString::Printf(TEXT("npctalk name=%s sem_estado"), *Name); }
	return FString::Printf(TEXT("npctalk name=%s leo=%d leoLoaded=%d santa=%d santaLoaded=%d"), *Name, S->LeoStatus, S->bLeoLoaded ? 1 : 0, S->SantaStatus, S->bSantaLoaded ? 1 : 0);
}

void UAoaGameServerSubsystem::HandleChat(FClientSession& Session, const uint8* P, int32 Size)
{
	if (Session.State < 2 || Size <= 4) { return; }
	const int32 TextLen = FMath::Min(Size - 4, 100);
	FString Text = ReadFixedString(P + 4, TextLen);
	FAccountRecord* Acc = CurrentAccount(Session);
	FString Sender = TEXT("?");
	if (Acc)
	{
		for (const FCharRecord& C : Acc->Characters) { if (C.Slot == Session.SelectedSlot) { Sender = C.Name; break; } }
	}
	// broadcast F3 12: sender[16] + text
	const int32 Total = 4 + 16 + TextLen;
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC1; R[1] = static_cast<uint8>(Total & 0xFF); R[2] = 0xF3; R[3] = 0x12;
	PutFixedString(R, 4, 16, Sender);
	FTCHARToUTF8 Utf8(*Text);
	const int32 CopyLen = FMath::Min<int32>(Utf8.Length(), TextLen);
	if (CopyLen > 0) { FMemory::Memcpy(R.GetData() + 20, Utf8.Get(), CopyLen); }
	for (FClientSession& Other : Sessions)
	{
		if (Other.State == 2 && Other.Socket) { SendToSessionEncoded(Other, R); }
	}
	++CounterChats;
}

void UAoaGameServerSubsystem::HandleMove(FClientSession& Session, const uint8* P, int32 Size)
{
	if (Session.State < 2 || Size < 8) { return; }
	FAccountRecord* Acc = CurrentAccount(Session);
	const int32 X = FMath::Clamp(static_cast<int32>(GetLE16(P + 4)), 0, 255);
	const int32 Y = FMath::Clamp(static_cast<int32>(GetLE16(P + 6)), 0, 255);
	if (Acc)
	{
		for (FCharRecord& C : Acc->Characters)
		{
			if (C.Slot == Session.SelectedSlot) { C.X = X; C.Y = Y; break; }
		}
	}
	TArray<uint8> R;
	R.SetNumZeroed(8);
	R[0] = 0xC1; R[1] = 0x08; R[2] = 0xF3; R[3] = 0x13;
	PutLE16(R, 4, static_cast<uint16>(X));
	PutLE16(R, 6, static_cast<uint16>(Y));
	SendPlainOrC4(Session, R);
	++CounterMoves;
}

void UAoaGameServerSubsystem::HandleLogout(FClientSession& Session)
{
	SaveAccounts();
	SendReply(Session, 0xF3, 0x20, 0);
	Session.State = 1;
	Session.SelectedSlot = -1;
	NextLiveTime = 0.0;
}

void UAoaGameServerSubsystem::HandleCharacterSheet(FClientSession& Session)
{
	// F3 0x30 Ficha estendida do personagem (C2 plaintext ou C4 criptografado SimpleModulus, 46 bytes):
	// [0..4] header+sub | [5] result | [6] slot | [7] class | [8..9] level | [10..13] xp | [14..17] nextXp
	// [18..21] zen | [22] map | [23] x | [24] y | [25..28] extInventory | [29] extWarehouse | [30..45] name[16]
	TArray<uint8> R;
	R.SetNumZeroed(46);
	R[0] = 0xC2; R[1] = 0x00; R[2] = 46; R[3] = 0xF3; R[4] = 0x30;
	uint8 Result = 4;
	int32 Slot = 0, Class = 0, Level = 0, Map = 0, X = 0, Y = 0;
	int64 Zen = 0;
	FString Name;
	const FAccountRecord* Acc = CurrentAccount(Session);
	if (Session.State >= 1 && Acc)
	{
		const FCharRecord* Found = nullptr;
		for (const FCharRecord& Ch : Acc->Characters) { if (Ch.Slot == Session.SelectedSlot) { Found = &Ch; break; } }
		if (!Found && Acc->Characters.Num() > 0) { Found = &Acc->Characters[0]; }
		if (Found)
		{
			Result = 0; Slot = Found->Slot; Class = Found->Class; Level = Found->Level; Zen = Found->Zen;
			Map = Found->Map; X = Found->X; Y = Found->Y; Name = Found->Name;
		}
	}
	R[5] = Result;
	R[6] = static_cast<uint8>(Slot & 0xFF);
	R[7] = static_cast<uint8>(Class & 0xFF);
	PutLE16(R, 8, static_cast<uint16>(FMath::Clamp(Level, 0, 65535)));
	PutLE32(R, 10, 0);
	PutLE32(R, 14, 0);
	PutLE32(R, 18, static_cast<uint32>(FMath::Max<int64>(0, Zen)));
	R[22] = static_cast<uint8>(Map & 0xFF);
	R[23] = static_cast<uint8>(FMath::Clamp(X, 0, 255));
	R[24] = static_cast<uint8>(FMath::Clamp(Y, 0, 255));
	PutLE32(R, 25, 0);
	R[29] = 0;
	PutFixedString(R, 30, 16, Name);
	SendPlainOrC4(Session, R);
}

void UAoaGameServerSubsystem::HandleCharacterItems(FClientSession& Session)
{
	// F3 0x31 CharacterItems (C2): [5] result | [6] slot | [7..8] extInventory LE16 | [9..10] extWarehouse LE16 |
	// [11..3994] inventario bruto 249 x 16 (codec AoaItemRow: itemId/qtd/upgrade/luck/addopt/380/harmony/sockets/bonus)
	const int32 Total = 11 + 249 * 16;
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((Total >> 8) & 0xFF);
	R[2] = static_cast<uint8>(Total & 0xFF);
	R[3] = 0xF3; R[4] = 0x31;
	uint8 Result = 4;
	int32 Slot = 0, ExtInv = 0, ExtWh = 0;
	FMemory::Memset(R.GetData() + 11, 0xFF, 249 * 16);
	const FAccountRecord* Acc = CurrentAccount(Session);
	if (Session.State >= 1 && Acc)
	{
		const FCharRecord* Found = nullptr;
		for (const FCharRecord& Ch : Acc->Characters) { if (Ch.Slot == Session.SelectedSlot) { Found = &Ch; break; } }
		if (!Found && Acc->Characters.Num() > 0) { Found = &Acc->Characters[0]; }
		if (Found)
		{
			Result = 0;
			Slot = Found->Slot;
			ExtInv = FMath::Clamp(Found->ExtInventory, 0, 255);
			ExtWh = FMath::Clamp(Acc->ExtWarehouse, 0, 255);
			if (Found->Inventory.Num() == 249 * 16)
			{
				FMemory::Memcpy(R.GetData() + 11, Found->Inventory.GetData(), 249 * 16);
			}
		}
	}
	R[5] = Result;
	R[6] = static_cast<uint8>(Slot & 0xFF);
	PutLE16(R, 7, static_cast<uint16>(ExtInv));
	PutLE16(R, 9, static_cast<uint16>(ExtWh));
	SendPlainOrC4(Session, R);
	++CounterItemStreams;
}

void UAoaGameServerSubsystem::HandleCharacterPreviews(FClientSession& Session)
{
	// Astrario CP-122: C2 F3 32 | [5] result | [6] charCount | entradas:
	// slot(1) class(1) level(2 LE) map(1) x(1) y(1) name[16] itemCount(1) + itemCount * [row(1) + rawRow(16)]
	// Only occupied equipment rows 0..11 are projected; every occupied character has an entry even with
	// zero items, so the client can distinguish "confirmed unarmed" from "preview not loaded yet".
	TArray<uint8> Body;
	TArray<uint8> ExtSlots;
	TArray<uint8> ExtTiers;
	uint8 Result = 4;
	int32 Count = 0;
	const FAccountRecord* Acc = (Session.State >= 1) ? CurrentAccount(Session) : nullptr;
	if (Acc)
	{
		Result = 0;
		TArray<const FCharRecord*> Sorted;
		for (const FCharRecord& C : Acc->Characters) { Sorted.Add(&C); }
		Sorted.Sort([](const FCharRecord& A, const FCharRecord& B) { return A.Slot < B.Slot; });
		for (const FCharRecord* C : Sorted)
		{
			if (!C || Count >= 8) { continue; }
			if (C->Slot < 0 || C->Slot > 7) { continue; }
			uint8 Items[12][16];
			int32 Rows = 0;
			int32 RowIdx[12];
			if (C->Inventory.Num() == 249 * 16)
			{
				for (int32 Row = 0; Row < 12 && Rows < 12; ++Row)
				{
					const uint8* Rec = C->Inventory.GetData() + Row * 16;
					if (AoaItemRow::IsEmpty(Rec)) { continue; }
					FMemory::Memcpy(Items[Rows], Rec, 16);
					RowIdx[Rows] = Row;
					++Rows;
				}
			}
			const int32 Start = Body.Num();
			Body.AddZeroed(24 + Rows * 17);
			uint8* O = Body.GetData() + Start;
			O[0] = static_cast<uint8>(C->Slot & 0xFF);
			O[1] = static_cast<uint8>(C->Class & 0xFF);
			PutLE16(Body, Start + 2, static_cast<uint16>(FMath::Max(1, C->Level)));
			O[4] = static_cast<uint8>(C->Map & 0xFF);
			O[5] = static_cast<uint8>(FMath::Clamp(C->X, 0, 255));
			O[6] = static_cast<uint8>(FMath::Clamp(C->Y, 0, 255));
			PutFixedString(Body, Start + 7, 16, C->Name);
			O[23] = static_cast<uint8>(Rows & 0xFF);
			for (int32 I = 0; I < Rows; ++I)
			{
				const int32 IO = Start + 24 + I * 17;
				Body[IO] = static_cast<uint8>(RowIdx[I] & 0xFF);
				FMemory::Memcpy(Body.GetData() + IO + 1, Items[I], 16);
			}
			ExtSlots.Add(static_cast<uint8>(C->Slot & 0xFF));
			ExtTiers.Add(static_cast<uint8>(FMath::Clamp(GetProjectedClassTier(*Acc, *C), 0, 255)));
			++Count;
		}
		// SC-01G: optional tail extension after all entries; old readers stop at the last item.
		if (Count > 0)
		{
			const int32 T = Body.Num();
			Body.AddZeroed(3 + Count * 2);
			Body[T] = 0x54; Body[T + 1] = 1; Body[T + 2] = static_cast<uint8>(Count);
			for (int32 I = 0; I < Count; ++I) { Body[T + 3 + I * 2] = ExtSlots[I]; Body[T + 4 + I * 2] = ExtTiers[I]; }
		}
	}
	const int32 Total = 7 + Body.Num();
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((Total >> 8) & 0xFF);
	R[2] = static_cast<uint8>(Total & 0xFF);
	R[3] = 0xF3; R[4] = 0x32;
	R[5] = Result;
	R[6] = static_cast<uint8>(FMath::Clamp(Count, 0, 255));
	if (Body.Num() > 0) { FMemory::Memcpy(R.GetData() + 7, Body.GetData(), Body.Num()); }
	SendPlainOrC4(Session, R);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameServer]: previews F3 32 env keys result=%d chars=%d bytes=%d"), Result, Count, Total);
}

void UAoaGameServerSubsystem::HandleSyncEquipment(FClientSession& Session, const uint8* P, int32 Size)
{
	// Astrario CP-122: F3 33 (C1 196) [4..195] = 12 linhas de equipamento (16 B cada, codec AoaItemRow).
	// Atualiza somente as linhas 0..11 do personagem selecionado; a mochila (12..248) do servidor e preservada.
	if (Session.State < 1 || Session.AccountIdx < 0 || Session.AccountIdx >= Accounts.Num() || Size < 196) { return; }
	FAccountRecord& Acc = Accounts[Session.AccountIdx];
	FCharRecord* C = nullptr;
	for (FCharRecord& Ch : Acc.Characters) { if (Ch.Slot == Session.SelectedSlot) { C = &Ch; break; } }
	if (!C) { return; }
	C->EnsureInventory();
	FMemory::Memcpy(C->Inventory.GetData(), P + 4, 192);
	SaveAccounts();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameServer]: loadout sincronizado pelo cliente conta=%s slot=%d char=%s (linhas 0..11)."), *Acc.Account, C->Slot, *C->Name);
}

bool UAoaGameServerSubsystem::SendPlainOrC4(FClientSession& Session, const TArray<uint8>& PlainC2)
{
	if (Session.bLastEncrypted && bC3C4ConfigEnabled && Crypt.IsLoaded())
	{
		TArray<uint8> Wire;
		// UE-CP-114: so consome SendSerial quando o pacote realmente foi cifrado (pacotes grandes caem para plaintext sem abrir buraco na sequencia C3/C4 do cliente)
		const uint8 Serial = Session.SendSerial;
		if (Crypt.EncodePacket(PlainC2, Serial, Wire))
		{
			Session.SendSerial = static_cast<uint8>(Serial + 1);
			SendToSession(Session, Wire);
			++CounterEncryptedSent;
			return true;
		}
		++CounterCryptFail;
	}
	SendToSession(Session, PlainC2);
	return false;
}

bool UAoaGameServerSubsystem::SendToSessionEncoded(FClientSession& Session, const TArray<uint8>& PlainC1OrC2)
{
	if (Session.bUseC4 && bC3C4ConfigEnabled && Crypt.IsLoaded())
	{
		TArray<uint8> Wire;
		const uint8 Serial = Session.SendSerial;
		if (Crypt.EncodePacket(PlainC1OrC2, Serial, Wire))
		{
			Session.SendSerial = static_cast<uint8>(Serial + 1);
			SendToSession(Session, Wire);
			++CounterEncryptedSent;
			return true;
		}
		++CounterCryptFail;
	}
	SendToSession(Session, PlainC1OrC2);
	return false;
}

// ===================== JoinServer dedicado (cliente TCP 55970) =====================

bool UAoaGameServerSubsystem::EnsureJoinLink()
{
	if (JoinLink)
	{
		if (JoinLink->GetConnectionState() == SCS_Connected) { return true; }
		CloseJoinLink();
	}
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { return false; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(*JoinHost, bValid);
	if (!bValid) { Addr->SetIp(TEXT("127.0.0.1"), bValid); }
	Addr->SetPort(JoinPort);
	FSocket* S = SockSub->CreateSocket(NAME_Stream, TEXT("AoaGameServerJoinLink"), false);
	if (!S) { ++CounterJoinLinkFails; return false; }
	S->SetNonBlocking(false);
	if (!S->Connect(*Addr))
	{
		S->Close();
		SockSub->DestroySocket(S);
		++CounterJoinLinkFails;
		return false;
	}
	S->SetNonBlocking(true);
	JoinLink = S;
	JoinLinkBuffer.Reset();
	bJoinRegistered = false;
	JoinInfoResult = -1;
	if (SendJoinServerInfo()) { return true; }
	CloseJoinLink();
	return false;
}

void UAoaGameServerSubsystem::CloseJoinLink()
{
	if (JoinLink)
	{
		JoinLink->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(JoinLink); }
		JoinLink = nullptr;
	}
	JoinLinkBuffer.Reset();
	bJoinRegistered = false;
}

bool UAoaGameServerSubsystem::SendToJoinServer(const TArray<uint8>& Data)
{
	if (!JoinLink || Data.Num() <= 0) { return false; }
	int32 Sent = 0;
	return JoinLink->Send(Data.GetData(), Data.Num(), Sent) && Sent == Data.Num();
}

bool UAoaGameServerSubsystem::SendJoinServerInfo()
{
	// SDHP_SERVER_INFO_RECV (JoinServer): C1 3A 00 | type@3 | ServerPort@4 | ServerName@6(50) | ServerCode@56
	TArray<uint8> R;
	R.SetNumZeroed(58);
	R[0] = 0xC1; R[1] = 0x3A; R[2] = 0x00; R[3] = 0;
	PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(Port, 0, 65535)));
	PutFixedString(R, 6, 50, ServerName);
	PutLE16(R, 56, static_cast<uint16>(FMath::Clamp(ServerCode, 0, 65535)));
	return SendToJoinServer(R);
}

bool UAoaGameServerSubsystem::SendJoinUserInfo()
{
	// SDHP_SERVER_USER_INFO_RECV: C1 08 20 | pad@3 | CurUserCount@4 | MaxUserCount@6
	TArray<uint8> R;
	R.SetNumZeroed(8);
	R[0] = 0xC1; R[1] = 0x08; R[2] = 0x20; R[3] = 0;
	PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(GetOnlineSessions(), 0, 65535)));
	PutLE16(R, 6, static_cast<uint16>(FMath::Clamp(MaxUsers, 0, 65535)));
	return SendToJoinServer(R);
}

bool UAoaGameServerSubsystem::SendJoinDisconnect(const FClientSession& Session)
{
	// SDHP_DISCONNECT_ACCOUNT_RECV: size 34 | index@4 | account@6(11) | IpAddress@17(16)
	TArray<uint8> R;
	R.SetNumZeroed(34);
	R[0] = 0xC1; R[1] = 0x22; R[2] = 0x02;
	PutLE16(R, 4, static_cast<uint16>(Session.JoinUserIndex));
	PutFixedString(R, 6, 11, Session.JoinAccount);
	PutFixedString(R, 17, 16, TEXT("127.0.0.1"));
	const bool bOk = SendToJoinServer(R);
	if (bOk) { ++CounterJoinDisconnects; }
	return bOk;
}

void UAoaGameServerSubsystem::CompleteJoinLogin(FClientSession& Session, bool bOk, int32 JoinResult)
{
	if (!Session.bPendingLogin) { return; }
	Session.bPendingLogin = false;
	if (!Session.Socket) { return; }
	if (bOk)
	{
		int32 Idx = FindAccount(Session.PendingAccount);
		if (Idx < 0)
		{
			FAccountRecord NewAcc;
			NewAcc.Account = Session.PendingAccount;
			Idx = Accounts.Add(MoveTemp(NewAcc));
			SaveAccounts();
		}
		for (FClientSession& Other : Sessions)
		{
			if (&Other != &Session && Other.AccountIdx == Idx && Other.State >= 1)
			{
				Other.State = 0; Other.AccountIdx = -1; Other.SelectedSlot = -1; Other.bJoinAuthenticated = false;
			}
		}
		Session.AccountIdx = Idx;
		Session.State = 1;
		Session.SelectedSlot = -1;
		Session.bJoinAuthenticated = true;
		Session.JoinAccount = Accounts[Idx].Account;
		Session.JoinUserIndex = Session.PendingIndex;
		++CounterLogins;
		++CounterJoinAuthOk;
		SendReply(Session, 0xF1, 0x01, 0);
		NextLiveTime = 0.0;
	}
	else
	{
		++CounterJoinAuthFail;
		const uint8 Code = (JoinResult == 2) ? 2 : 1;
		SendReply(Session, 0xF1, 0x01, Code);
	}
}

void UAoaGameServerSubsystem::PollJoinLink()
{
	if (!JoinLink) { return; }
	uint8 Buf[2048];
	bool bClosed = false;
	for (int32 k = 0; k < 16; ++k)
	{
		int32 BytesRead = 0;
		if (!JoinLink->Recv(Buf, sizeof(Buf), BytesRead))
		{
			if (JoinLink->GetConnectionState() != SCS_Connected) { bClosed = true; }
			break;
		}
		if (BytesRead <= 0) { break; }
		JoinLinkBuffer.Append(Buf, BytesRead);
		int32 Offset = 0;
		while (true)
		{
			const int32 Remaining = JoinLinkBuffer.Num() - Offset;
			if (Remaining < 3) { break; }
			const uint8* P = JoinLinkBuffer.GetData() + Offset;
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
			else { JoinLinkBuffer.RemoveAt(0, JoinLinkBuffer.Num()); break; }
			if (Size < 4 || Size > 8192) { JoinLinkBuffer.RemoveAt(0, JoinLinkBuffer.Num()); break; }
			if (Remaining < Size) { break; }
			if (Head == 0x00 && Size >= 8)
			{
				JoinInfoResult = P[3];
				bJoinRegistered = (JoinInfoResult == 1);
			}
			else if (Head == 0x01 && Size >= 36)
			{
				const int32 IdxW = GetLE16(P + 4);
				const uint8 Res = P[31];
				for (FClientSession& S : Sessions)
				{
					if (S.bPendingLogin && S.PendingIndex == IdxW)
					{
						CompleteJoinLogin(S, Res == 1, static_cast<int32>(Res));
						break;
					}
				}
			}
			else if (Head == 0x30 && Size >= 18)
			{
				const FString Acc = ReadFixedString(P + 6, 11);
				for (FClientSession& S : Sessions)
				{
					if (S.State >= 1 && S.AccountIdx >= 0 && S.AccountIdx < Accounts.Num() && Accounts[S.AccountIdx].Account.Equals(Acc, ESearchCase::IgnoreCase))
					{
						S.State = 0; S.AccountIdx = -1; S.SelectedSlot = -1; S.bJoinAuthenticated = false;
						SendReply(S, 0xF1, 0x01, 5);
					}
				}
			}
			Offset += Size;
		}
		if (Offset > 0) { JoinLinkBuffer.RemoveAt(0, Offset); }
	}
	if (bClosed) { CloseJoinLink(); }
}

// ===================== DataServer dedicado (cliente TCP 55960) =====================

bool UAoaGameServerSubsystem::EnsureDataLink()
{
	if (DataLink)
	{
		if (DataLink->GetConnectionState() == SCS_Connected) { return true; }
		CloseDataLink();
	}
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { return false; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(*DataHost, bValid);
	if (!bValid) { Addr->SetIp(TEXT("127.0.0.1"), bValid); }
	Addr->SetPort(DataPort);
	FSocket* S = SockSub->CreateSocket(NAME_Stream, TEXT("AoaGameServerDataLink"), false);
	if (!S) { return false; }
	S->SetNonBlocking(false);
	if (!S->Connect(*Addr))
	{
		S->Close();
		SockSub->DestroySocket(S);
		return false;
	}
	S->SetNonBlocking(true);
	DataLink = S;
	DataLinkBuffer.Reset();
	bDataRegistered = false;
	bDataPullRequested = false;
	DataInfoResult = -1;
	if (SendDataSourceInfo()) { return true; }
	CloseDataLink();
	return false;
}

void UAoaGameServerSubsystem::CloseDataLink()
{
	if (DataLink)
	{
		DataLink->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(DataLink); }
		DataLink = nullptr;
	}
	DataLinkBuffer.Reset();
	bDataRegistered = false;
	bDataPullRequested = false;
}

bool UAoaGameServerSubsystem::SendToDataServer(const TArray<uint8>& Data)
{
	if (!DataLink || Data.Num() <= 0) { return false; }
	int32 Sent = 0;
	return DataLink->Send(Data.GetData(), Data.Num(), Sent) && Sent == Data.Num();
}

bool UAoaGameServerSubsystem::SendDataSourceInfo()
{
	// SDHP_SERVER_INFO_RECV (DataServer): C1 3A 00 | type@3 | ServerPort@4 | ServerName@6(50) | ServerCode@56
	TArray<uint8> R;
	R.SetNumZeroed(58);
	R[0] = 0xC1; R[1] = 0x3A; R[2] = 0x00; R[3] = 0;
	PutLE16(R, 4, static_cast<uint16>(FMath::Clamp(Port, 0, 65535)));
	PutFixedString(R, 6, 50, ServerName);
	PutLE16(R, 56, static_cast<uint16>(FMath::Clamp(ServerCode, 0, 65535)));
	return SendToDataServer(R);
}

void UAoaGameServerSubsystem::PollDataLink()
{
	if (!DataLink) { return; }
	uint8 Buf[2048];
	bool bClosed = false;
	for (int32 k = 0; k < 16; ++k)
	{
		int32 BytesRead = 0;
		if (!DataLink->Recv(Buf, sizeof(Buf), BytesRead))
		{
			if (DataLink->GetConnectionState() != SCS_Connected) { bClosed = true; }
			break;
		}
		if (BytesRead <= 0) { break; }
		DataLinkBuffer.Append(Buf, BytesRead);
		int32 Offset = 0;
		while (true)
		{
			const int32 Remaining = DataLinkBuffer.Num() - Offset;
			if (Remaining < 3) { break; }
			const uint8* P = DataLinkBuffer.GetData() + Offset;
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
			else { DataLinkBuffer.RemoveAt(0, DataLinkBuffer.Num()); break; }
			if (Size < 4 || Size > 16384) { DataLinkBuffer.RemoveAt(0, DataLinkBuffer.Num()); break; }
			if (Remaining < Size) { break; }
			if (Head == 0x00 && Size >= 8)
			{
				DataInfoResult = P[3];
				bDataRegistered = (DataInfoResult == 1);
			}
			else if (Head == 0x01 && Size >= 22)
			{
				HandleDataCharList(P, Size);
			}
			else if (Head == 0x04 && Size >= 4756)
			{
				HandleDataCharInfo(P, Size);
			}
			else if (Head == 0x02 && Size >= 58)
			{
				if (P[28] == 1) { ++CounterDataCreateOk; }
			}
			else if (Head == 0x03 && Size >= 18)
			{
				if (P[17] == 1) { ++CounterDataDeleteOk; }
			}
			else if (Head == 0x11 && Size >= 4)
			{
				// UE-CP-097: respostas/broadcast Gens do DataServer (0x11:00/01/02/03/04/70)
				HandleDataGens(P, Size);
			}
			else if (Head == 0x0E && Size >= 29)
			{
				// UE-CP-099: respostas NpcTalk do DataServer (0x0E:00 Leo / 0x0E:01 Santa, status@28)
				HandleDataNpcTalk(P, Size);
			}
			else if (Head == 0x0D && Size >= 405)
			{
				// UE-CP-100: resposta MasterSkillTree do DataServer (C2 405 B, 0x0D:00)
				if (Size > 4 && P[4] == 0x00) { HandleDataMaster(P, Size); }
			}
			else if (Head == 0x18 && Size >= 19)
			{
				// UE-CP-100/114: respostas CashShop do DataServer (0x18:00..06/34)
				HandleDataCash(P, Size);
			}
			else if (Head == 0x80 && Size >= 12)
			{
				// UE-CP-117: respostas Castle Siege do DataServer (0x80:00 CASTLEDATA / 0x80:01 OwnerGuildMaster)
				HandleDataCastle(P, Size);
			}
			else if (Head >= 0x81 && Head <= 0x89 && Size >= 12)
			{
				// UE-CP-118: respostas Castle Siege extras do DataServer (0x81..0x89)
				HandleDataCastleExtra(P, Size);
			}
			else if (Head == 0x36 && Size >= AoaGuildWire::RecordTotal)
			{
				// resposta do DataServer (C2 574 0x36): registro de guilda
				FAoaGuildRecordWire Rec;
				int32 GIndex = 0; uint8 GResult = 0;
				if (AoaGuildWire::DecodeRecord(P, Size, AoaGuildWire::RecordOffset, Rec, &GIndex, &LastGuildAccount, &LastGuildCharacter, &GResult))
				{
					LastGuildRecord = Rec;
					LastGuildResult = GResult;
					bHasLastGuildRecord = GResult != 0;
					++CounterDataGuildResults;
					// cache por personagem para o protocolo cliente (C1 52 lista de guilda)
					const FString Key = LastGuildCharacter.ToLower();
					if (GResult != 0 && !Rec.GuildName.IsEmpty())
					{
						for (const FAoaGuildMemberWire& M : Rec.Members) { GuildByChar.Add(M.Name.ToLower(), Rec); }
						GuildByChar.Add(Key, Rec);
					}
					else { GuildByChar.Remove(Key); }
					// sincronizacao automatica: envia a lista atualizada para a sessao online do personagem
					for (FClientSession& S : Sessions)
					{
						if (S.State != 2 || !S.Socket) { continue; }
						if (SessionCharName(S).Equals(LastGuildCharacter, ESearchCase::IgnoreCase))
						{
							SendGuildListToSession(S, (GResult != 0 && !Rec.GuildName.IsEmpty()) ? &Rec : nullptr);
							break;
						}
					}
				}
			}
			Offset += Size;
		}
		if (Offset > 0) { DataLinkBuffer.RemoveAt(0, Offset); }
	}
	if (bClosed) { CloseDataLink(); }
	if (DataLink && bDataRegistered && !bDataPullRequested)
	{
		bDataPullRequested = true;
		RequestDataPull();
	}
}

TArray<uint8> UAoaGameServerSubsystem::BuildCharacterMirror(const FAccountRecord& Acc, const FCharRecord& C)
{
	// O GameServer tem um espelho parcial. Nunca enviar um save completo preenchido com zeros.
	TArray<uint8> P;
	P.SetNumZeroed(AoaCharacterMirror::PacketSize);
	P[0] = 0xC2;
	P[1] = static_cast<uint8>((P.Num() >> 8) & 0xFF);
	P[2] = static_cast<uint8>(P.Num() & 0xFF);
	P[3] = AoaCharacterMirror::Head;
	PutLE16(P, 4, static_cast<uint16>(C.Slot & 0xFFFF));
	PutFixedString(P, 6, 11, Acc.Account);
	PutFixedString(P, 17, 11, C.Name);
	PutLE16(P, 28, static_cast<uint16>(FMath::Clamp(C.Level, 0, 65535)));
	P[30] = static_cast<uint8>(C.Class & 0xFF);
	PutLE32(P, 40, static_cast<uint32>(FMath::Max<int64>(0, C.Zen)));
	// inventario 249 x 16 (vazio = 0xFF; linhas com codec AoaItemRow incluindo aprimoramento/sockets)
	if (C.Inventory.Num() == AoaCharacterMirror::InventoryBytes)
	{
		P[AoaCharacterMirror::FlagsOffset] = AoaCharacterMirror::HasInventory;
		FMemory::Memcpy(P.GetData() + 96, C.Inventory.GetData(), AoaCharacterMirror::InventoryBytes);
	}
	// UE-CP-101: PKCount/PKLevel/PKTime (SDHP_CHARACTER_INFO_SAVE, offsets 4264/4268/4272)
	PutLE32(P, 4264, static_cast<uint32>(C.PKCount));
	PutLE32(P, 4268, static_cast<uint32>(FMath::Clamp(C.PKLevel, 0, 255)));
	PutLE32(P, 4272, static_cast<uint32>(FMath::Max(0, C.PKTime)));
	P[4260] = static_cast<uint8>(C.Map & 0xFF);
	P[4261] = static_cast<uint8>(FMath::Clamp(C.X, 0, 255));
	P[4262] = static_cast<uint8>(FMath::Clamp(C.Y, 0, 255));
	P[4746] = static_cast<uint8>(FMath::Clamp(C.ExtInventory, 0, 255));
	P[4747] = static_cast<uint8>(FMath::Clamp(Acc.ExtWarehouse, 0, 255));
	return P;
}

void UAoaGameServerSubsystem::PushCharactersToDataServer()
{
	if (!DataLink || !bDataRegistered) { return; }
	for (const FAccountRecord& Acc : Accounts)
	{
		for (const FCharRecord& C : Acc.Characters)
		{
			const TArray<uint8> P = BuildCharacterMirror(Acc, C);
			if (SendToDataServer(P)) { ++CounterDataPushes; }
		}
	}
}

void UAoaGameServerSubsystem::SendDataCharListRequest(const FString& Account)
{
	// SDHP_CHARACTER_LIST_RECV: C1 12 01 | index@4 | account@6(11)
	TArray<uint8> R;
	R.SetNumZeroed(18);
	R[0] = 0xC1; R[1] = 18; R[2] = 0x01;
	PutLE16(R, 4, static_cast<uint16>(DataReqCounter & 0xFFFF));
	PutFixedString(R, 6, 11, Account);
	++DataReqCounter;
	if (DataReqCounter > 60000) { DataReqCounter = 1; }
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataCharInfoRequest(const FString& Account, const FString& DsName)
{
	// SDHP_CHARACTER_INFO_RECV: C1 1C 04 | index@4 | account@6(11) | char[11]@17
	TArray<uint8> R;
	R.SetNumZeroed(28);
	R[0] = 0xC1; R[1] = 28; R[2] = 0x04;
	PutLE16(R, 4, static_cast<uint16>(DataReqCounter & 0xFFFF));
	PutFixedString(R, 6, 11, Account);
	PutFixedString(R, 17, 11, DsName);
	++DataReqCounter;
	if (DataReqCounter > 60000) { DataReqCounter = 1; }
	SendToDataServer(R);
}

void UAoaGameServerSubsystem::SendDataGuildGet(const FString& Account, const FString& Name)
{
	TArray<uint8> R;
	AoaGuildWire::EncodeGetRequest(R, DataReqCounter & 0xFFFF, Account, Name);
	++DataReqCounter;
	if (DataReqCounter > 60000) { DataReqCounter = 1; }
	if (SendToDataServer(R)) { ++CounterDataGuildGets; }
}

void UAoaGameServerSubsystem::SendDataGuildSave(const FString& Account, const FString& Name, const FAoaGuildRecordWire& Rec)
{
	TArray<uint8> R;
	AoaGuildWire::EncodeSaveRequest(R, DataReqCounter & 0xFFFF, Account, Name, Rec);
	++DataReqCounter;
	if (DataReqCounter > 60000) { DataReqCounter = 1; }
	if (SendToDataServer(R)) { ++CounterDataGuildSaves; }
}

FString UAoaGameServerSubsystem::GetLastGuildSyncSummary() const
{
	if (!bHasLastGuildRecord)
	{
		return FString::Printf(TEXT("guildsync result=%d account=%s char=%s (nenhum registro) | saves=%d gets=%d results=%d"),
			static_cast<int32>(LastGuildResult), *LastGuildAccount, *LastGuildCharacter, CounterDataGuildSaves, CounterDataGuildGets, CounterDataGuildResults);
	}
	FString Names;
	for (const FAoaGuildMemberWire& M : LastGuildRecord.Members)
	{
		Names += (Names.IsEmpty() ? FString() : TEXT(",")) + FString::Printf(TEXT("%s:%d:r%d"), *M.Name, M.Level, M.Rank);
	}
	return FString::Printf(TEXT("guildsync result=%d account=%s char=%s | guild=%s master=%s members=%d score=%d notice=%s list=%s | saves=%d gets=%d results=%d"),
		static_cast<int32>(LastGuildResult), *LastGuildAccount, *LastGuildCharacter, *LastGuildRecord.GuildName, *LastGuildRecord.Master,
		LastGuildRecord.Members.Num(), LastGuildRecord.Score, *LastGuildRecord.Notice, *Names, CounterDataGuildSaves, CounterDataGuildGets, CounterDataGuildResults);
}

FString UAoaGameServerSubsystem::GetGuildSessionsSummary() const
{
	FString Out = FString::Printf(TEXT("guildSessions=%d | "), Sessions.Num());
	for (const FClientSession& S : Sessions)
	{
		const FString CharName = SessionCharName(S);
		const FAoaGuildRecordWire* G = CharName.IsEmpty() ? nullptr : GuildByChar.Find(CharName.ToLower());
		Out += FString::Printf(TEXT("[idx=%d state=%d account=%s char=%s guild=%s] "), S.GuildIndex, S.State, S.AccountIdx >= 0 && Accounts.IsValidIndex(S.AccountIdx) ? *Accounts[S.AccountIdx].Account : TEXT(""), *CharName, G ? *G->GuildName : TEXT(""));
	}
	return Out;
}

bool UAoaGameServerSubsystem::GetLastGuildRecord(FAoaGuildRecordWire& Out) const
{
	if (!bHasLastGuildRecord) { return false; }
	Out = LastGuildRecord;
	return true;
}

void UAoaGameServerSubsystem::SendDataCharCreate(const FString& Account, const FString& Name, int32 Class, int32 Slot)
{
	// SDHP_CHARACTER_CREATE_RECV: C1 1F 02 | index@4 | account@6(11) | char[11]@17 | class@28 | slot@29 (extensao UE)
	TArray<uint8> R;
	R.SetNumZeroed(31);
	R[0] = 0xC1; R[1] = 31; R[2] = 0x02;
	PutLE16(R, 4, static_cast<uint16>(DataReqCounter & 0xFFFF));
	PutFixedString(R, 6, 11, Account);
	PutFixedString(R, 17, 11, Name);
	R[28] = static_cast<uint8>(Class & 0xFF);
	R[29] = static_cast<uint8>(FMath::Clamp(Slot, 0, 7) & 0xFF);
	++DataReqCounter;
	if (DataReqCounter > 60000) { DataReqCounter = 1; }
	if (SendToDataServer(R)) { ++CounterDataCreates; }
}

void UAoaGameServerSubsystem::SendDataCharDelete(const FString& Account, const FString& Name)
{
	// SDHP_CHARACTER_DELETE_RECV: C1 26 03 | index@4 | account@6(11) | char[11]@17
	TArray<uint8> R;
	R.SetNumZeroed(38);
	R[0] = 0xC1; R[1] = 38; R[2] = 0x03;
	PutLE16(R, 4, static_cast<uint16>(DataReqCounter & 0xFFFF));
	PutFixedString(R, 6, 11, Account);
	PutFixedString(R, 17, 11, Name);
	++DataReqCounter;
	if (DataReqCounter > 60000) { DataReqCounter = 1; }
	if (SendToDataServer(R)) { ++CounterDataDeletes; }
}

UAoaGameServerSubsystem::FCharRecord* UAoaGameServerSubsystem::FindOrCreateCharForData(FAccountRecord& Acc, const FString& DsName, int32 Slot)
{
	for (FCharRecord& C : Acc.Characters)
	{
		if (C.Name.Left(10).Equals(DsName, ESearchCase::IgnoreCase)) { C.EnsureInventory(); return &C; }
		if (Slot >= 0 && C.Slot == Slot) { C.EnsureInventory(); return &C; }
	}
	int32 UseSlot = Slot;
	if (UseSlot < 0)
	{
		bool bUsed[8] = { false, false, false, false, false, false, false, false };
		for (const FCharRecord& C : Acc.Characters) { if (C.Slot >= 0 && C.Slot < 8) { bUsed[C.Slot] = true; } }
		UseSlot = 0;
		for (int32 s = 0; s < 8; ++s) { if (!bUsed[s]) { UseSlot = s; break; } }
	}
	FCharRecord NewC;
	NewC.Slot = UseSlot;
	NewC.Name = DsName;
	NewC.Class = 0;
	NewC.Level = 1;
	NewC.Zen = 1000;
	NewC.EnsureInventory();
	++CounterDataPullChars;
	FCharRecord& Added = Acc.Characters.Add_GetRef(NewC);
	return &Added;
}

void UAoaGameServerSubsystem::HandleDataCharList(const uint8* P, int32 Size)
{
	const FString AccountName = ReadFixedString(P + 6, 11);
	FAccountRecord* Acc = nullptr;
	for (FAccountRecord& A : Accounts) { if (A.Account.Equals(AccountName, ESearchCase::IgnoreCase)) { Acc = &A; break; } }
	if (!Acc) { return; }
	const int32 Count = P[21];
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 O = 22 + i * 138;
		if (O + 138 > Size) { break; }
		const int32 Slot = P[O];
		const FString DsName = ReadFixedString(P + O + 1, 11);
		if (DsName.IsEmpty()) { continue; }
		FCharRecord* C = FindOrCreateCharForData(*Acc, DsName, Slot);
		C->Slot = Slot;
		C->Level = FMath::Max(1, static_cast<int32>(GetLE16(P + O + 12)));
		C->Class = P[O + 14];
		DataCharSlots.Add(FString::Printf(TEXT("%s|%s"), *Acc->Account.ToLower(), *DsName.ToLower()), Slot);
		++CounterDataPulls;
		SendDataCharInfoRequest(Acc->Account, DsName);
	}
}

void UAoaGameServerSubsystem::HandleDataCharInfo(const uint8* P, int32 Size)
{
	if (Size < 4756 || P[28] != 1) { return; }
	const FString AccountName = ReadFixedString(P + 6, 11);
	const FString DsName = ReadFixedString(P + 17, 11);
	if (AccountName.IsEmpty() || DsName.IsEmpty()) { return; }
	FAccountRecord* Acc = nullptr;
	for (FAccountRecord& A : Accounts) { if (A.Account.Equals(AccountName, ESearchCase::IgnoreCase)) { Acc = &A; break; } }
	if (!Acc)
	{
		FAccountRecord NewAcc;
		NewAcc.Account = AccountName;
		Acc = &Accounts.Add_GetRef(NewAcc);
	}
	int32 Slot = -1;
	if (const int32* FoundSlot = DataCharSlots.Find(FString::Printf(TEXT("%s|%s"), *Acc->Account.ToLower(), *DsName.ToLower()))) { Slot = *FoundSlot; }
	FCharRecord* C = FindOrCreateCharForData(*Acc, DsName, Slot);
	if (!C) { return; }
	C->Class = P[29];
	C->Level = FMath::Max(1, static_cast<int32>(GetLE16(P + 30)));
	C->Zen = static_cast<int64>(GetLE32(P + 40));
	C->Map = P[4260];
	C->X = P[4261];
	C->Y = P[4262];
	// UE-CP-101: PKCount/PKLevel/PKTime do DataServer (SDHP_CHARACTER_INFO, offsets 4264/4268/4272)
	C->PKCount = static_cast<int32>(GetLE32(P + 4264));
	C->PKLevel = FMath::Clamp(static_cast<int32>(GetLE32(P + 4268)) & 0xFF, 0, 255);
	C->PKTime = static_cast<int32>(GetLE32(P + 4272));
	if (C->PKLevel == 3) { C->PKCount = 0; C->PKTime = 0; } // ObjectManager.cpp: normalizacao ao carregar
	C->EnsureInventory();
	FMemory::Memcpy(C->Inventory.GetData(), P + 96, 249 * 16);
	C->ExtInventory = P[4748];
	Acc->ExtWarehouse = P[4749];
	// SC-01G: DataServer Quest[50] at offset 4277 (CtlCode at 4276); Quest[7] is the server-confirmed class tier.
	if (Size >= 4277 + 50) { C->SetQuestBytes(P + 4277, 50); }
	++CounterDataPullChars;
}

bool UAoaGameServerSubsystem::DevSetCharacterClassTier(const FString& CharName, int32 Tier)
{
	for (FAccountRecord& Acc : Accounts)
	{
		for (FCharRecord& C : Acc.Characters)
		{
			if (C.Name.Equals(CharName, ESearchCase::IgnoreCase))
			{
				C.EnsureQuest();
				C.Quest[7] = static_cast<uint8>(FMath::Clamp(Tier, 0, 255));
				C.ClassTier = static_cast<int32>(C.Quest[7]);
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameServer]: class_tier confirmado (dev) char=%s conta=%s tier=%d"), *C.Name, *Acc.Account, C.ClassTier);
				return true;
			}
		}
	}
	return false;
}

void UAoaGameServerSubsystem::RequestDataPull()
{
	if (!DataLink || !bDataRegistered) { return; }
	for (const FAccountRecord& Acc : Accounts)
	{
		SendDataCharListRequest(Acc.Account);
	}
}

FString UAoaGameServerSubsystem::GetAccountCharsSummary(const FString& Account) const
{
	const FAccountRecord* Acc = nullptr;
	for (const FAccountRecord& A : Accounts) { if (A.Account.Equals(Account, ESearchCase::IgnoreCase)) { Acc = &A; break; } }
	if (!Acc) { return FString::Printf(TEXT("account=%s result=0 (conta inexistente no GameServer)"), *Account); }
	FString Out = FString::Printf(TEXT("account=%s extWarehouse=%d chars=%d | "), *Acc->Account, Acc->ExtWarehouse, Acc->Characters.Num());
	for (const FCharRecord& C : Acc->Characters)
	{
		int32 Items = 0;
		if (C.Inventory.Num() == 249 * 16)
		{
			for (int32 S = 0; S < 249; ++S) { if (!AoaItemRow::IsEmpty(C.Inventory.GetData() + S * 16)) { ++Items; } }
		}
		Out += FString::Printf(TEXT("[slot=%d name=%s class=%d level=%d map=%d x=%d y=%d zen=%lld extInv=%d items=%d] "),
			C.Slot, *C.Name, C.Class, C.Level, C.Map, C.X, C.Y, C.Zen, C.ExtInventory, Items);
	}
	return Out;
}

FString UAoaGameServerSubsystem::GetAccountInventorySummary(const FString& Account, int32 Slot) const
{
	const FAccountRecord* Acc = nullptr;
	for (const FAccountRecord& A : Accounts) { if (A.Account.Equals(Account, ESearchCase::IgnoreCase)) { Acc = &A; break; } }
	if (!Acc) { return FString::Printf(TEXT("account=%s result=0"), *Account); }
	const FCharRecord* C = nullptr;
	for (const FCharRecord& Ch : Acc->Characters) { if (Ch.Slot == Slot) { C = &Ch; break; } }
	if (!C) { return FString::Printf(TEXT("account=%s slot=%d result=0 (personagem inexistente)"), *Account, Slot); }
	int32 Items = 0;
	FString List;
	if (C->Inventory.Num() == 249 * 16)
	{
		for (int32 S = 0; S < 249; ++S)
		{
			const uint8* Rec = C->Inventory.GetData() + S * 16;
			if (AoaItemRow::IsEmpty(Rec)) { continue; }
			++Items;
			const int32 ItemId = static_cast<int32>(Rec[0] | (Rec[1] << 8));
			const int32 Qty = Rec[2] == 0 ? 1 : Rec[2];
			FAoaItemEnhancement Enh;
			AoaItemRow::Decode(Rec, Enh);
			const FAoaItemDefinition* Def = FAoaItemRegistry::FindByMuId(ItemId);
			const FString EnhText = AoaItemRow::EnhancementText(Enh);
			List += FString::Printf(TEXT("[slot=%d mu.%d %s x%d%s format=%d] "), S, ItemId, Def ? *Def->DisplayName.ToString() : TEXT("?"), Qty,
				EnhText.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *EnhText), static_cast<int32>(Rec[15]));
		}
	}
	return FString::Printf(TEXT("inventory account=%s slot=%d extInventory=%d extWarehouse=%d items=%d | %s"), *Acc->Account, Slot, C->ExtInventory, Acc->ExtWarehouse, Items, *List);
}
