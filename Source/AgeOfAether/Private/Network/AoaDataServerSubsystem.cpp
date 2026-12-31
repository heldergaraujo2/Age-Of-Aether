#include "Network/AoaDataServerSubsystem.h"
#include "Network/AoaCharacterMirror.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaItemRowCodec.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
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
	const int32 DsInvSize = 249 * 16;
	const int32 DsSkillSize = 60 * 3;
	const int32 DsEffectSize = 32 * 13;
	const int32 DsQuestSize = 50;

	TSharedPtr<FJsonObject> DsReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	bool DsBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, bool Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Default;
	}

	FString DsStr(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, const FString& Default = FString())
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::String) { return V->AsString(); }
		return Default;
	}

	double DsNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Default;
	}

	uint16 DsReadLE16(const uint8* P) { return static_cast<uint16>(P[0] | (P[1] << 8)); }
	uint32 DsReadLE32(const uint8* P) { return static_cast<uint32>(P[0] | (P[1] << 8) | (P[2] << 16) | (P[3] << 24)); }
	uint64 DsReadLE64(const uint8* P)
	{
		// UE-CP-100: QWORD little-endian (MasterExperience do MasterSkillTree 0x0D)
		uint64 V = 0;
		for (int32 i = 7; i >= 0; --i) { V = (V << 8) | static_cast<uint64>(P[i]); }
		return V;
	}
	void DsPutLE64(TArray<uint8>& D, int32 Off, uint64 V)
	{
		for (int32 i = 0; i < 8; ++i) { D[Off + i] = static_cast<uint8>((V >> (i * 8)) & 0xFF); }
	}
	void DsPutLE16(TArray<uint8>& D, int32 Off, uint16 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); }
	void DsPutLE32(TArray<uint8>& D, int32 Off, uint32 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); D[Off + 2] = static_cast<uint8>((V >> 16) & 0xFF); D[Off + 3] = static_cast<uint8>((V >> 24) & 0xFF); }
	void DsPutU32(uint8* D, uint32 V) { D[0] = static_cast<uint8>(V & 0xFF); D[1] = static_cast<uint8>((V >> 8) & 0xFF); D[2] = static_cast<uint8>((V >> 16) & 0xFF); D[3] = static_cast<uint8>((V >> 24) & 0xFF); }

	FString DsReadFixed(const uint8* P, int32 MaxLen)
	{
		int32 Len = 0;
		while (Len < MaxLen && P[Len] != 0) { ++Len; }
		FString Out;
		Out.Reserve(Len);
		for (int32 i = 0; i < Len; ++i) { Out.AppendChar(static_cast<TCHAR>(P[i])); }
		return Out;
	}

	void DsWriteFixed(TArray<uint8>& D, int32 Off, int32 MaxLen, const FString& S)
	{
		FTCHARToUTF8 Utf8(*S);
		const int32 Copy = FMath::Min<int32>(Utf8.Length(), MaxLen - 1);
		if (Copy > 0) { FMemory::Memcpy(D.GetData() + Off, Utf8.Get(), Copy); }
	}

	/** Copia ate MaxLen chars sem forcar terminador (campos char[8] de nome de guilda com 8 chars exatos). */
	void DsWriteFixedN(TArray<uint8>& D, int32 Off, int32 MaxLen, const FString& S)
	{
		if (MaxLen <= 0) { return; }
		FTCHARToUTF8 Utf8(*S);
		const int32 Copy = FMath::Min<int32>(Utf8.Length(), MaxLen);
		if (Copy > 0) { FMemory::Memcpy(D.GetData() + Off, Utf8.Get(), Copy); }
	}

	FString DsToHex(const TArray<uint8>& B)
	{
		static const TCHAR* Digits = TEXT("0123456789abcdef");
		FString Out;
		Out.Reserve(B.Num() * 2);
		for (const uint8 V : B)
		{
			Out.AppendChar(Digits[V >> 4]);
			Out.AppendChar(Digits[V & 0xF]);
		}
		return Out;
	}

	void DsFromHex(const FString& H, TArray<uint8>& Out, int32 Expected)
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
		for (int32 i = 0; i < N; ++i)
		{
			Out[i] = static_cast<uint8>((Val(H[i * 2]) << 4) | Val(H[i * 2 + 1]));
		}
	}

	void DsCopyBytes(TArray<uint8>& Dst, const uint8* Src, int32 Off, int32 Len)
	{
		if (Dst.Num() < Len) { Dst.SetNumZeroed(Len); }
		FMemory::Memcpy(Dst.GetData(), Src + Off, Len);
	}
}

TStatId UAoaDataServerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaDataServerSubsystem, STATGROUP_Tickables);
}

void UAoaDataServerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	StoreFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("dataserver_characters.json")));
}

void UAoaDataServerSubsystem::Deinitialize()
{
	StopServer();
	Super::Deinitialize();
}

void UAoaDataServerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	LoadRuntimeConfig();
	SeedStoreIfMissing();
	ReloadStore();
	if (bConfigEnabled)
	{
		StartServer();
	}
}

void UAoaDataServerSubsystem::LoadRuntimeConfig()
{
	bConfigEnabled = true;
	bDisableCheckName = false;
	MaxCharacters = 5;
	Port = 55960;
	CastleUpgradeDfCost = 500;
	CastleUpgradeRgCost = 300;
	CastleUpgradeHpCost = 5;
	bool bMaxFromRuntime = false;
	bool bPortFromRuntime = false;
	StartSerial = 1000000;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	if (const TSharedPtr<FJsonObject> Root = DsReadJson(Path))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("data_server"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> DS = V->AsObject();
			bConfigEnabled = DsBool(DS, TEXT("enabled"), true);
			bDisableCheckName = DsBool(DS, TEXT("disable_check_name"), false);
			StartSerial = static_cast<int32>(DsNum(DS, TEXT("start_serial"), 1000000.0));
			const int32 MC = static_cast<int32>(DsNum(DS, TEXT("max_characters"), 0.0));
			if (MC > 0) { MaxCharacters = FMath::Clamp(MC, 1, 10); bMaxFromRuntime = true; }
			const int32 P = static_cast<int32>(DsNum(DS, TEXT("port"), 0.0));
			if (P > 0 && P <= 65535) { Port = P; bPortFromRuntime = true; }
			CastleUpgradeDfCost = FMath::Clamp(static_cast<int32>(DsNum(DS, TEXT("castle_upgrade_df_cost"), 500.0)), 0, 100000000);
			CastleUpgradeRgCost = FMath::Clamp(static_cast<int32>(DsNum(DS, TEXT("castle_upgrade_rg_cost"), 300.0)), 0, 100000000);
			CastleUpgradeHpCost = FMath::Clamp(static_cast<int32>(DsNum(DS, TEXT("castle_upgrade_hp_cost"), 5.0)), 0, 100000000);
		}
	}
	if (const UWorld* W = GetWorld())
	{
		if (const UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>())
		{
			if (!GD->IsLoaded()) { const_cast<UAoaGameDataSubsystem*>(GD)->ReloadAll(); }
			const int32 CfgPort = FCString::Atoi(*GD->GetServerConfigValue(TEXT("data_server"), TEXT("DataServerInfo"), TEXT("DataServerPort"), TEXT("55960")));
			if (!bPortFromRuntime && CfgPort > 0 && CfgPort <= 65535) { Port = CfgPort; }
			const int32 CfgMax = FCString::Atoi(*GD->GetServerConfigValue(TEXT("data_server"), TEXT("DataServerInfo"), TEXT("MaxCharacters"), TEXT("5")));
			if (!bMaxFromRuntime && CfgMax > 0) { MaxCharacters = FMath::Clamp(CfgMax, 1, 10); }
			const FString Disable = GD->GetServerConfigValue(TEXT("data_server"), TEXT("DataServerInfo"), TEXT("DisableCheckName"), TEXT("0"));
			if (Disable.Equals(TEXT("1")) || Disable.Equals(TEXT("true"), ESearchCase::IgnoreCase)) { bDisableCheckName = true; }
		}
	}
}

void UAoaDataServerSubsystem::SeedStoreIfMissing()
{
	if (FPaths::FileExists(StoreFile)) { return; }
	Accounts.Reset();
	Pets.Reset();
	NextSerial = StartSerial;
	const FString GsFile = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("gameserver_accounts.json"));
	if (const TSharedPtr<FJsonObject> Root = DsReadJson(GsFile))
	{
		const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("accounts"));
		if (Arr.IsValid() && Arr->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& AV : Arr->AsArray())
			{
				const TSharedPtr<FJsonObject> AO = AV.IsValid() ? AV->AsObject() : nullptr;
				if (!AO.IsValid()) { continue; }
				FDataAccount Acc;
				Acc.Account = DsStr(AO, TEXT("account"));
				Acc.MaxCharacter = MaxCharacters;
				const TSharedPtr<FJsonValue> ChV = AO->TryGetField(TEXT("characters"));
				if (ChV.IsValid() && ChV->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& CV : ChV->AsArray())
					{
						const TSharedPtr<FJsonObject> CO = CV.IsValid() ? CV->AsObject() : nullptr;
						if (!CO.IsValid()) { continue; }
						FDataCharacter C;
						C.Slot = static_cast<int32>(DsNum(CO, TEXT("slot"), 0.0));
						C.Name = DsStr(CO, TEXT("name"));
						// o protocolo DataServer original carrega o nome em char[11] (max 10 caracteres)
						if (C.Name.Len() > 10) { C.Name = C.Name.Left(10); }
						C.Class = static_cast<int32>(DsNum(CO, TEXT("class"), 1.0));
						C.Level = FMath::Max(1, static_cast<int32>(DsNum(CO, TEXT("level"), 1.0)));
						C.Map = static_cast<int32>(DsNum(CO, TEXT("map"), 0.0));
						C.X = static_cast<int32>(DsNum(CO, TEXT("x"), 125.0));
						C.Y = static_cast<int32>(DsNum(CO, TEXT("y"), 120.0));
						C.Money = static_cast<int64>(DsNum(CO, TEXT("zen"), 0.0));
						Acc.Characters.Add(MoveTemp(C));
					}
				}
				if (!Acc.Account.IsEmpty()) { Accounts.Add(MoveTemp(Acc)); }
			}
		}
	}
	SaveStore();
}

bool UAoaDataServerSubsystem::ReloadStore()
{
	TSharedPtr<FJsonObject> Root = DsReadJson(StoreFile);
	if (!Root.IsValid())
	{
		SeedStoreIfMissing();
		Root = DsReadJson(StoreFile);
		if (!Root.IsValid()) { return false; }
	}
	Accounts.Reset();
	Pets.Reset();
	Warehouses.Reset();
	TradeX.Reset();
	CrywolfStates.Reset();
	Rankings.Reset();
	Castles.Reset();
	Guilds.Reset();
	NpcLeoStates.Reset();
	NpcSantaStates.Reset();
	GensMembers.Reset();
	GensRewards.Reset();
	MasterTrees.Reset();
	CashAccounts.Reset();
	NextCashItemCode = 1;
	CashPeriodicItems.Reset();
	NextSerial = FMath::Max<int64>(StartSerial, static_cast<int64>(DsNum(Root, TEXT("next_serial"), static_cast<double>(StartSerial))));
	const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("accounts"));
	if (Arr.IsValid() && Arr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& AV : Arr->AsArray())
		{
			const TSharedPtr<FJsonObject> AO = AV.IsValid() ? AV->AsObject() : nullptr;
			if (!AO.IsValid()) { continue; }
			FDataAccount Acc;
			Acc.Account = DsStr(AO, TEXT("account"));
			Acc.MoveCnt = static_cast<int32>(DsNum(AO, TEXT("move_cnt"), 0.0));
			Acc.ExtClass = static_cast<int32>(DsNum(AO, TEXT("ext_class"), 0.0));
			Acc.ExtWarehouse = static_cast<int32>(DsNum(AO, TEXT("ext_warehouse"), 0.0));
			Acc.MaxCharacter = static_cast<int32>(DsNum(AO, TEXT("max_character"), static_cast<double>(MaxCharacters)));
			const TSharedPtr<FJsonValue> ChV = AO->TryGetField(TEXT("characters"));
			if (ChV.IsValid() && ChV->Type == EJson::Array)
			{
				for (const TSharedPtr<FJsonValue>& CV : ChV->AsArray())
				{
					const TSharedPtr<FJsonObject> CO = CV.IsValid() ? CV->AsObject() : nullptr;
					if (!CO.IsValid()) { continue; }
					FDataCharacter C;
					C.Slot = static_cast<int32>(DsNum(CO, TEXT("slot"), 0.0));
					C.Name = DsStr(CO, TEXT("name"));
					C.Class = static_cast<int32>(DsNum(CO, TEXT("class"), 0.0));
					C.Level = static_cast<int32>(DsNum(CO, TEXT("level"), 1.0));
					C.CtlCode = static_cast<int32>(DsNum(CO, TEXT("ctl_code"), 0.0));
					C.LevelUpPoint = static_cast<int64>(DsNum(CO, TEXT("level_up_point"), 0.0));
					C.Experience = static_cast<int64>(DsNum(CO, TEXT("experience"), 0.0));
					C.Money = static_cast<int64>(DsNum(CO, TEXT("money"), 0.0));
					C.Strength = static_cast<int32>(DsNum(CO, TEXT("strength"), 0.0));
					C.Dexterity = static_cast<int32>(DsNum(CO, TEXT("dexterity"), 0.0));
					C.Vitality = static_cast<int32>(DsNum(CO, TEXT("vitality"), 0.0));
					C.Energy = static_cast<int32>(DsNum(CO, TEXT("energy"), 0.0));
					C.Leadership = static_cast<int32>(DsNum(CO, TEXT("leadership"), 0.0));
					C.Life = static_cast<int64>(DsNum(CO, TEXT("life"), 0.0));
					C.MaxLife = static_cast<int64>(DsNum(CO, TEXT("max_life"), 0.0));
					C.Mana = static_cast<int64>(DsNum(CO, TEXT("mana"), 0.0));
					C.MaxMana = static_cast<int64>(DsNum(CO, TEXT("max_mana"), 0.0));
					C.BP = static_cast<int64>(DsNum(CO, TEXT("bp"), 0.0));
					C.MaxBP = static_cast<int64>(DsNum(CO, TEXT("max_bp"), 0.0));
					C.Shield = static_cast<int64>(DsNum(CO, TEXT("shield"), 0.0));
					C.MaxShield = static_cast<int64>(DsNum(CO, TEXT("max_shield"), 0.0));
					C.Map = static_cast<int32>(DsNum(CO, TEXT("map"), 0.0));
					C.X = static_cast<int32>(DsNum(CO, TEXT("x"), 125.0));
					C.Y = static_cast<int32>(DsNum(CO, TEXT("y"), 120.0));
					C.Dir = static_cast<int32>(DsNum(CO, TEXT("dir"), 0.0));
					C.PKCount = static_cast<int64>(DsNum(CO, TEXT("pk_count"), 0.0));
					C.PKLevel = static_cast<int64>(DsNum(CO, TEXT("pk_level"), 0.0));
					C.PKTime = static_cast<int64>(DsNum(CO, TEXT("pk_time"), 0.0));
					C.FruitAdd = static_cast<int32>(DsNum(CO, TEXT("fruit_add"), 0.0));
					C.FruitSub = static_cast<int32>(DsNum(CO, TEXT("fruit_sub"), 0.0));
					C.ExtInventory = static_cast<int32>(DsNum(CO, TEXT("ext_inventory"), 0.0));
					C.GuildStatus = static_cast<int32>(DsNum(CO, TEXT("guild_status"), 255.0));
					C.Reset = static_cast<int64>(DsNum(CO, TEXT("reset"), 0.0));
					DsFromHex(DsStr(CO, TEXT("inventory_hex")), C.Inventory, DsInvSize);
					DsFromHex(DsStr(CO, TEXT("skill_hex")), C.Skill, DsSkillSize);
					DsFromHex(DsStr(CO, TEXT("quest_hex")), C.Quest, DsQuestSize);
					DsFromHex(DsStr(CO, TEXT("effect_hex")), C.Effect, DsEffectSize);
					Acc.Characters.Add(MoveTemp(C));
				}
			}
			const TSharedPtr<FJsonValue> OptArr = AO->TryGetField(TEXT("options"));
			if (OptArr.IsValid() && OptArr->Type == EJson::Array)
			{
				for (const TSharedPtr<FJsonValue>& OV : OptArr->AsArray())
				{
					const TSharedPtr<FJsonObject> OO = OV.IsValid() ? OV->AsObject() : nullptr;
					if (!OO.IsValid()) { continue; }
					FDataOption Opt;
					DsFromHex(DsStr(OO, TEXT("skill_key_hex")), Opt.SkillKey, 20);
					Opt.GameOption = static_cast<int32>(DsNum(OO, TEXT("game_option"), 0x15));
					Opt.QKey = static_cast<int32>(DsNum(OO, TEXT("q_key"), 0xFF));
					Opt.WKey = static_cast<int32>(DsNum(OO, TEXT("w_key"), 0xFF));
					Opt.EKey = static_cast<int32>(DsNum(OO, TEXT("e_key"), 0xFF));
					Opt.ChatWindow = static_cast<int32>(DsNum(OO, TEXT("chat_window"), 0x0F));
					Opt.RKey = static_cast<int32>(DsNum(OO, TEXT("r_key"), 0xFF));
					Opt.QWERLevel = static_cast<int64>(DsNum(OO, TEXT("qwer_level"), 4294967295.0));
					Acc.Options.Add(DsStr(OO, TEXT("name")), Opt);
				}
			}
			if (!Acc.Account.IsEmpty()) { Accounts.Add(MoveTemp(Acc)); }
		}
	}
	const TSharedPtr<FJsonValue> PetArr = Root->TryGetField(TEXT("pets"));
	if (PetArr.IsValid() && PetArr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& PV : PetArr->AsArray())
		{
			const TSharedPtr<FJsonObject> PO = PV.IsValid() ? PV->AsObject() : nullptr;
			if (!PO.IsValid()) { continue; }
			FPetInfo Info;
			Info.Level = static_cast<int32>(DsNum(PO, TEXT("level"), 1.0));
			Info.Experience = static_cast<int32>(DsNum(PO, TEXT("experience"), 0.0));
			Pets.Add(static_cast<uint32>(DsNum(PO, TEXT("serial"), 0.0)), Info);
		}
	}
	const TSharedPtr<FJsonValue> WhArr = Root->TryGetField(TEXT("warehouses"));
	if (WhArr.IsValid() && WhArr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& WV : WhArr->AsArray())
		{
			const TSharedPtr<FJsonObject> WO = WV.IsValid() ? WV->AsObject() : nullptr;
			if (!WO.IsValid()) { continue; }
			FWarehouseData W;
			W.Account = DsStr(WO, TEXT("account"));
			W.Number = static_cast<int32>(DsNum(WO, TEXT("number"), 0.0));
			W.Money = static_cast<int64>(DsNum(WO, TEXT("money"), 0.0));
			W.Password = static_cast<int32>(DsNum(WO, TEXT("password"), 0.0));
			DsFromHex(DsStr(WO, TEXT("items_hex")), W.Items, 240 * 16);
			if (!W.Account.IsEmpty()) { Warehouses.Add(MoveTemp(W)); }
		}
	}
	// ---- UE-CP-085: TradeX / Crywolf / Rankings / Castle Siege
	const TSharedPtr<FJsonValue> TxArr = Root->TryGetField(TEXT("tradex"));
	if (TxArr.IsValid() && TxArr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& TV : TxArr->AsArray())
		{
			const TSharedPtr<FJsonObject> TO = TV.IsValid() ? TV->AsObject() : nullptr;
			if (!TO.IsValid()) { continue; }
			FTradeXRecord T;
			T.Account = DsStr(TO, TEXT("account"));
			T.Name = DsStr(TO, TEXT("name"));
			T.Target = DsStr(TO, TEXT("target"));
			T.State = static_cast<int32>(DsNum(TO, TEXT("state"), 0.0));
			DsFromHex(DsStr(TO, TEXT("items_hex")), T.Items, 120 * 16);
			if (!T.Account.IsEmpty()) { TradeX.Add(MoveTemp(T)); }
		}
	}
	const TSharedPtr<FJsonValue> CwArr = Root->TryGetField(TEXT("crywolf"));
	if (CwArr.IsValid() && CwArr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& CV : CwArr->AsArray())
		{
			const TSharedPtr<FJsonObject> CO = CV.IsValid() ? CV->AsObject() : nullptr;
			if (!CO.IsValid()) { continue; }
			FCrywolfState S;
			S.MapServerGroup = static_cast<int32>(DsNum(CO, TEXT("group"), 0.0));
			S.CrywolfState = static_cast<uint32>(DsNum(CO, TEXT("crywolf_state"), 0.0));
			S.OccupationState = static_cast<uint32>(DsNum(CO, TEXT("occupation_state"), 0.0));
			CrywolfStates.Add(S);
		}
	}
	const TSharedPtr<FJsonValue> RkRoot = Root->TryGetField(TEXT("rankings"));
	if (RkRoot.IsValid() && RkRoot->Type == EJson::Object)
	{
		for (const auto& Pair : RkRoot->AsObject()->Values)
		{
			if (!Pair.Value.IsValid() || Pair.Value->Type != EJson::Array) { continue; }
			TArray<FRankingEntry>& List = Rankings.FindOrAdd(FString(Pair.Key).ToLower());
			for (const TSharedPtr<FJsonValue>& RV : Pair.Value->AsArray())
			{
				const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
				if (!RO.IsValid()) { continue; }
				FRankingEntry E;
				E.Name = DsStr(RO, TEXT("name"));
				E.Score = static_cast<uint32>(DsNum(RO, TEXT("score"), 0.0));
				E.WinScore = static_cast<uint32>(DsNum(RO, TEXT("win"), 0.0));
				E.LoseScore = static_cast<uint32>(DsNum(RO, TEXT("lose"), 0.0));
				E.Number = static_cast<uint32>(DsNum(RO, TEXT("number"), 0.0));
				E.Rank = static_cast<uint32>(DsNum(RO, TEXT("rank"), 0.0));
				List.Add(MoveTemp(E));
			}
		}
	}
	const TSharedPtr<FJsonValue> CsArr = Root->TryGetField(TEXT("castle_siege"));
	if (CsArr.IsValid() && CsArr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& CV : CsArr->AsArray())
		{
			const TSharedPtr<FJsonObject> CO = CV.IsValid() ? CV->AsObject() : nullptr;
			if (!CO.IsValid()) { continue; }
			FCastleSiege C;
			C.MapServerGroup = static_cast<int32>(DsNum(CO, TEXT("group"), 0.0));
			C.StartYear = static_cast<uint16>(DsNum(CO, TEXT("start_year"), 0.0));
			C.StartMonth = static_cast<uint8>(DsNum(CO, TEXT("start_month"), 0.0));
			C.StartDay = static_cast<uint8>(DsNum(CO, TEXT("start_day"), 0.0));
			C.EndYear = static_cast<uint16>(DsNum(CO, TEXT("end_year"), 0.0));
			C.EndMonth = static_cast<uint8>(DsNum(CO, TEXT("end_month"), 0.0));
			C.EndDay = static_cast<uint8>(DsNum(CO, TEXT("end_day"), 0.0));
			C.bIsSiegeGuildList = DsNum(CO, TEXT("siege_guild_list"), 0.0) != 0.0;
			C.bIsSiegeEnded = DsNum(CO, TEXT("siege_ended"), 0.0) != 0.0;
			C.bIsCastleOccupied = DsNum(CO, TEXT("castle_occupied"), 0.0) != 0.0;
			C.OwnerGuild = DsStr(CO, TEXT("owner_guild"));
			C.OwnerGuildMaster = DsStr(CO, TEXT("owner_guild_master"));
			C.Money = static_cast<int64>(DsNum(CO, TEXT("money"), 0.0));
			C.TaxRateChaos = static_cast<int32>(DsNum(CO, TEXT("tax_chaos"), 0.0));
			C.TaxRateStore = static_cast<int32>(DsNum(CO, TEXT("tax_store"), 0.0));
			C.TaxHuntZone = static_cast<int32>(DsNum(CO, TEXT("tax_hunt_zone"), 0.0));
			C.FirstCreate = static_cast<int32>(DsNum(CO, TEXT("first_create"), 0.0));
			const TSharedPtr<FJsonValue> GmV = CO->TryGetField(TEXT("guild_marks"));
			if (GmV.IsValid() && GmV->Type == EJson::Object)
			{
				for (const auto& P2 : GmV->AsObject()->Values) { C.GuildMarks.Add(FString(P2.Key), static_cast<int32>(DsNum(GmV->AsObject(), *FString(P2.Key), 0.0))); }
			}
			const TSharedPtr<FJsonValue> GuV = CO->TryGetField(TEXT("guild_giveup"));
			if (GuV.IsValid() && GuV->Type == EJson::Object)
			{
				for (const auto& P2 : GuV->AsObject()->Values) { C.GuildGiveUp.Add(FString(P2.Key), P2.Value.IsValid() && P2.Value->AsBool()); }
			}
			const TSharedPtr<FJsonValue> NpcV = CO->TryGetField(TEXT("npcs"));
			if (NpcV.IsValid() && NpcV->Type == EJson::Array)
			{
				for (const TSharedPtr<FJsonValue>& NV : NpcV->AsArray())
				{
					const TSharedPtr<FJsonObject> NO = NV.IsValid() ? NV->AsObject() : nullptr;
					if (!NO.IsValid()) { continue; }
					FCastleNpc N;
					N.Number = static_cast<int32>(DsNum(NO, TEXT("number"), 0.0));
					N.Index = static_cast<int32>(DsNum(NO, TEXT("index"), 0.0));
					N.DfLevel = static_cast<int32>(DsNum(NO, TEXT("df"), 0.0));
					N.RgLevel = static_cast<int32>(DsNum(NO, TEXT("rg"), 0.0));
					N.MaxHp = static_cast<int32>(DsNum(NO, TEXT("maxhp"), 0.0));
					N.Hp = static_cast<int32>(DsNum(NO, TEXT("hp"), 0.0));
					N.X = static_cast<uint8>(DsNum(NO, TEXT("x"), 0.0));
					N.Y = static_cast<uint8>(DsNum(NO, TEXT("y"), 0.0));
					N.Dir = static_cast<uint8>(DsNum(NO, TEXT("dir"), 0.0));
					C.Npcs.Add(N);
				}
			}
			const TSharedPtr<FJsonValue> TgV = CO->TryGetField(TEXT("total_guilds"));
			if (TgV.IsValid() && TgV->Type == EJson::Array)
			{
				for (const TSharedPtr<FJsonValue>& GV : TgV->AsArray())
				{
					const TSharedPtr<FJsonObject> GO = GV.IsValid() ? GV->AsObject() : nullptr;
					if (!GO.IsValid()) { continue; }
					FCastleTotalGuild G;
					G.Name = DsStr(GO, TEXT("name"));
					G.CsGuildID = static_cast<int32>(DsNum(GO, TEXT("cs_guild_id"), 0.0));
					G.Involved = static_cast<int32>(DsNum(GO, TEXT("involved"), 0.0));
					G.Score = static_cast<int32>(DsNum(GO, TEXT("score"), 0.0));
					C.TotalGuilds.Add(MoveTemp(G));
				}
			}
			Castles.Add(MoveTemp(C));
		}
	}
	const TSharedPtr<FJsonValue> GArr = Root->TryGetField(TEXT("guilds"));
	if (GArr.IsValid() && GArr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& GV : GArr->AsArray())
		{
			const TSharedPtr<FJsonObject> GO = GV.IsValid() ? GV->AsObject() : nullptr;
			if (!GO.IsValid()) { continue; }
			FAoaGuildRecordWire G;
			G.GuildName = DsStr(GO, TEXT("guild"));
			G.Master = DsStr(GO, TEXT("master"));
			G.Score = static_cast<int32>(DsNum(GO, TEXT("score"), 0.0));
			G.Notice = DsStr(GO, TEXT("notice"));
			G.GuildType = static_cast<int32>(DsNum(GO, TEXT("guild_type"), 0.0));
			G.GuildNumber = static_cast<int32>(DsNum(GO, TEXT("guild_number"), 0.0));
			G.UnionId = static_cast<int32>(DsNum(GO, TEXT("union_id"), 0.0));
			G.RivalId = static_cast<int32>(DsNum(GO, TEXT("rival_id"), 0.0));
			G.WarState = static_cast<int32>(DsNum(GO, TEXT("war_state"), 0.0));
			G.WarType = static_cast<int32>(DsNum(GO, TEXT("war_type"), 0.0));
			G.UnionGuild = DsStr(GO, TEXT("union_guild"));
			G.RivalGuild = DsStr(GO, TEXT("rival_guild"));
			G.WarScore = static_cast<int32>(DsNum(GO, TEXT("war_score"), 0.0));
			G.EnsureMark();
			{
				const FString MarkHex = DsStr(GO, TEXT("mark_hex"));
				for (int32 i = 0; i < 32 && (i * 2 + 1) < MarkHex.Len(); ++i)
				{
					const FString ByteStr = MarkHex.Mid(i * 2, 2);
					G.Mark[i] = static_cast<uint8>(FCString::Strtoi(*ByteStr, nullptr, 16) & 0xFF);
				}
			}
			const TSharedPtr<FJsonValue> MV = GO->TryGetField(TEXT("members"));
			if (MV.IsValid() && MV->Type == EJson::Array)
			{
				for (const TSharedPtr<FJsonValue>& EV : MV->AsArray())
				{
					const TSharedPtr<FJsonObject> EO = EV.IsValid() ? EV->AsObject() : nullptr;
					if (!EO.IsValid()) { continue; }
					FAoaGuildMemberWire M;
					M.Name = DsStr(EO, TEXT("name"));
					M.Level = static_cast<int32>(DsNum(EO, TEXT("level"), 1.0));
					M.Rank = static_cast<int32>(DsNum(EO, TEXT("rank"), 0.0));
					M.bOnline = DsNum(EO, TEXT("online"), 0.0) != 0.0;
					if (!M.Name.IsEmpty()) { G.Members.Add(MoveTemp(M)); }
				}
			}
			if (!G.GuildName.IsEmpty()) { Guilds.Add(MoveTemp(G)); }
		}
	}
	// UE-CP-096: NpcTalk (EventLeoTheHelper / EventSantaClaus) e Gens (Gens_Rank / Gens_Reward)
	const TSharedPtr<FJsonValue> NpcV = Root->TryGetField(TEXT("npc_talk"));
	const TSharedPtr<FJsonObject> NpcO = (NpcV.IsValid() && NpcV->Type == EJson::Object) ? NpcV->AsObject() : nullptr;
	if (NpcO.IsValid())
	{
		auto LoadStates = [](const TSharedPtr<FJsonObject>& Parent, const TCHAR* Key, TArray<FNpcEventState>& Out)
		{
			const TSharedPtr<FJsonValue> SV = Parent->TryGetField(Key);
			const TSharedPtr<FJsonObject> SO = (SV.IsValid() && SV->Type == EJson::Object) ? SV->AsObject() : nullptr;
			if (!SO.IsValid()) { return; }
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : SO->Values)
			{
				double D = 0.0;
				if (Pair.Value.IsValid() && Pair.Value->TryGetNumber(D))
				{
					FNpcEventState S; S.Name = Pair.Key; S.Status = static_cast<uint8>(FMath::Clamp(static_cast<int32>(D), 0, 255));
					Out.Add(MoveTemp(S));
				}
			}
		};
		LoadStates(NpcO, TEXT("leo"), NpcLeoStates);
		LoadStates(NpcO, TEXT("santa"), NpcSantaStates);
	}
	const TSharedPtr<FJsonValue> GensV = Root->TryGetField(TEXT("gens"));
	const TSharedPtr<FJsonObject> GensO = (GensV.IsValid() && GensV->Type == EJson::Object) ? GensV->AsObject() : nullptr;
	if (GensO.IsValid())
	{
		const TSharedPtr<FJsonValue> GMV = GensO->TryGetField(TEXT("members"));
		if (GMV.IsValid() && GMV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& MV : GMV->AsArray())
			{
				const TSharedPtr<FJsonObject> MO = MV.IsValid() ? MV->AsObject() : nullptr;
				if (!MO.IsValid()) { continue; }
				FGensMember M;
				M.Name = DsStr(MO, TEXT("name"));
				M.Family = static_cast<int32>(DsNum(MO, TEXT("family"), 0.0));
				M.Contribution = static_cast<int32>(DsNum(MO, TEXT("contribution"), 0.0));
				if (!M.Name.IsEmpty()) { GensMembers.Add(MoveTemp(M)); }
			}
		}
		const TSharedPtr<FJsonValue> GRV = GensO->TryGetField(TEXT("rewards"));
		if (GRV.IsValid() && GRV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& RV : GRV->AsArray())
			{
				const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
				if (!RO.IsValid()) { continue; }
				FGensReward R;
				R.Name = DsStr(RO, TEXT("name"));
				R.Family = static_cast<int32>(DsNum(RO, TEXT("family"), 0.0));
				R.Rank = static_cast<int32>(DsNum(RO, TEXT("rank"), 0.0));
				R.Status = static_cast<int32>(DsNum(RO, TEXT("status"), 0.0));
				if (!R.Name.IsEmpty()) { GensRewards.Add(MoveTemp(R)); }
			}
		}
	}
	// UE-CP-100: Master Skill Tree (tabua MasterSkillTree) e Cash Shop (CashShopData / CashShopInventory)
	{
		const TSharedPtr<FJsonValue> MtV = Root->TryGetField(TEXT("master_skill_tree"));
		const TSharedPtr<FJsonObject> MtO = (MtV.IsValid() && MtV->Type == EJson::Object) ? MtV->AsObject() : nullptr;
		if (MtO.IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : MtO->Values)
			{
				const TSharedPtr<FJsonObject> MO = (Pair.Value.IsValid() && Pair.Value->Type == EJson::Object) ? Pair.Value->AsObject() : nullptr;
				if (!MO.IsValid()) { continue; }
				FMasterSkillTreeData Rec;
				Rec.Name = Pair.Key;
				Rec.MasterLevel = static_cast<int32>(DsNum(MO, TEXT("master_level"), 0.0));
				Rec.MasterPoint = static_cast<int32>(DsNum(MO, TEXT("master_point"), 0.0));
				Rec.MasterExperience = static_cast<int64>(DsNum(MO, TEXT("master_experience"), 0.0));
				DsFromHex(DsStr(MO, TEXT("skills_hex")), Rec.Skills, 120 * 3);
				if (!Rec.Name.IsEmpty()) { MasterTrees.Add(MoveTemp(Rec)); }
			}
		}
		const TSharedPtr<FJsonValue> CsV = Root->TryGetField(TEXT("cash_shop"));
		const TSharedPtr<FJsonObject> CsO = (CsV.IsValid() && CsV->Type == EJson::Object) ? CsV->AsObject() : nullptr;
		if (CsO.IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : CsO->Values)
			{
				const TSharedPtr<FJsonObject> AO = (Pair.Value.IsValid() && Pair.Value->Type == EJson::Object) ? Pair.Value->AsObject() : nullptr;
				if (!AO.IsValid()) { continue; }
				FCashShopAccountData Acc;
				Acc.Account = Pair.Key;
				Acc.WCoinC = static_cast<int64>(DsNum(AO, TEXT("wcoin_c"), 0.0));
				Acc.WCoinP = static_cast<int64>(DsNum(AO, TEXT("wcoin_p"), 0.0));
				Acc.GoblinPoint = static_cast<int64>(DsNum(AO, TEXT("goblin_point"), 0.0));
				const TSharedPtr<FJsonValue> ItV = AO->TryGetField(TEXT("items"));
				if (ItV.IsValid() && ItV->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& IV : ItV->AsArray())
					{
						const TSharedPtr<FJsonObject> IO = IV.IsValid() ? IV->AsObject() : nullptr;
						if (!IO.IsValid()) { continue; }
						FCashShopItemData It;
						It.BaseItemCode = static_cast<int32>(DsNum(IO, TEXT("base_item_code"), 0.0));
						It.MainItemCode = static_cast<int32>(DsNum(IO, TEXT("main_item_code"), 0.0));
						It.InventoryType = static_cast<int32>(DsNum(IO, TEXT("inventory_type"), 83.0));
						It.PackageMainIndex = static_cast<int32>(DsNum(IO, TEXT("package"), 0.0));
						It.ProductBaseIndex = static_cast<int32>(DsNum(IO, TEXT("base"), 0.0));
						It.ProductMainIndex = static_cast<int32>(DsNum(IO, TEXT("main"), 0.0));
						It.CoinValue = DsNum(IO, TEXT("coin"), 0.0);
						It.ProductType = static_cast<int32>(DsNum(IO, TEXT("product_type"), 80.0));
						It.GiftName = DsStr(IO, TEXT("gift_name"));
						It.GiftText = DsStr(IO, TEXT("gift_text"));
						Acc.Items.Add(MoveTemp(It));
					}
				}
				if (!Acc.Account.IsEmpty()) { CashAccounts.Add(MoveTemp(Acc)); }
			}
		}
		// UE-CP-114: NextCashItemCode e CashShopPeriodicItem
		NextCashItemCode = FMath::Max(1, static_cast<int32>(DsNum(Root, TEXT("next_cash_item_code"), 1.0)));
		for (FCashShopAccountData& Acc : CashAccounts)
		{
			for (FCashShopItemData& It : Acc.Items)
			{
				if (It.BaseItemCode <= 0)
				{
					It.BaseItemCode = NextCashItemCode++;
					if (It.MainItemCode <= 0) { It.MainItemCode = It.BaseItemCode; }
				}
				NextCashItemCode = FMath::Max(NextCashItemCode, It.BaseItemCode + 1);
				NextCashItemCode = FMath::Max(NextCashItemCode, It.MainItemCode + 1);
			}
		}
		const TSharedPtr<FJsonValue> PrV = Root->TryGetField(TEXT("cash_periodic_items"));
		const TSharedPtr<FJsonObject> PrO = (PrV.IsValid() && PrV->Type == EJson::Object) ? PrV->AsObject() : nullptr;
		if (PrO.IsValid())
		{
			for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : PrO->Values)
			{
				if (!Pair.Value.IsValid() || Pair.Value->Type != EJson::Number) { continue; }
				CashPeriodicItems.Add(static_cast<uint32>(FCString::Strtoui64(*Pair.Key, nullptr, 10)), static_cast<uint32>(FMath::Max(0.0, Pair.Value->AsNumber())));
			}
		}
	}
	return true;
}

bool UAoaDataServerSubsystem::SaveStore() const
{
	if (StoreFile.IsEmpty()) { return false; }
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("next_serial"), static_cast<double>(NextSerial));
	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FDataAccount& Acc : Accounts)
	{
		TSharedRef<FJsonObject> AO = MakeShared<FJsonObject>();
		AO->SetStringField(TEXT("account"), Acc.Account);
		AO->SetNumberField(TEXT("move_cnt"), Acc.MoveCnt);
		AO->SetNumberField(TEXT("ext_class"), Acc.ExtClass);
		AO->SetNumberField(TEXT("ext_warehouse"), Acc.ExtWarehouse);
		AO->SetNumberField(TEXT("max_character"), Acc.MaxCharacter);
		TArray<TSharedPtr<FJsonValue>> ChArr;
		for (const FDataCharacter& C : Acc.Characters)
		{
			TSharedRef<FJsonObject> CO = MakeShared<FJsonObject>();
			CO->SetNumberField(TEXT("slot"), C.Slot);
			CO->SetStringField(TEXT("name"), C.Name);
			CO->SetNumberField(TEXT("class"), C.Class);
			CO->SetNumberField(TEXT("level"), C.Level);
			CO->SetNumberField(TEXT("ctl_code"), C.CtlCode);
			CO->SetNumberField(TEXT("level_up_point"), static_cast<double>(C.LevelUpPoint));
			CO->SetNumberField(TEXT("experience"), static_cast<double>(C.Experience));
			CO->SetNumberField(TEXT("money"), static_cast<double>(C.Money));
			CO->SetNumberField(TEXT("strength"), C.Strength);
			CO->SetNumberField(TEXT("dexterity"), C.Dexterity);
			CO->SetNumberField(TEXT("vitality"), C.Vitality);
			CO->SetNumberField(TEXT("energy"), C.Energy);
			CO->SetNumberField(TEXT("leadership"), C.Leadership);
			CO->SetNumberField(TEXT("life"), static_cast<double>(C.Life));
			CO->SetNumberField(TEXT("max_life"), static_cast<double>(C.MaxLife));
			CO->SetNumberField(TEXT("mana"), static_cast<double>(C.Mana));
			CO->SetNumberField(TEXT("max_mana"), static_cast<double>(C.MaxMana));
			CO->SetNumberField(TEXT("bp"), static_cast<double>(C.BP));
			CO->SetNumberField(TEXT("max_bp"), static_cast<double>(C.MaxBP));
			CO->SetNumberField(TEXT("shield"), static_cast<double>(C.Shield));
			CO->SetNumberField(TEXT("max_shield"), static_cast<double>(C.MaxShield));
			CO->SetNumberField(TEXT("map"), C.Map);
			CO->SetNumberField(TEXT("x"), C.X);
			CO->SetNumberField(TEXT("y"), C.Y);
			CO->SetNumberField(TEXT("dir"), C.Dir);
			CO->SetNumberField(TEXT("pk_count"), static_cast<double>(C.PKCount));
			CO->SetNumberField(TEXT("pk_level"), static_cast<double>(C.PKLevel));
			CO->SetNumberField(TEXT("pk_time"), static_cast<double>(C.PKTime));
			CO->SetNumberField(TEXT("fruit_add"), C.FruitAdd);
			CO->SetNumberField(TEXT("fruit_sub"), C.FruitSub);
			CO->SetNumberField(TEXT("ext_inventory"), C.ExtInventory);
			CO->SetNumberField(TEXT("guild_status"), C.GuildStatus);
			CO->SetNumberField(TEXT("reset"), static_cast<double>(C.Reset));
			CO->SetStringField(TEXT("inventory_hex"), DsToHex(C.Inventory));
			CO->SetStringField(TEXT("skill_hex"), DsToHex(C.Skill));
			CO->SetStringField(TEXT("quest_hex"), DsToHex(C.Quest));
			CO->SetStringField(TEXT("effect_hex"), DsToHex(C.Effect));
			ChArr.Add(MakeShared<FJsonValueObject>(CO));
		}
		AO->SetArrayField(TEXT("characters"), ChArr);
		TArray<TSharedPtr<FJsonValue>> OptArr;
		for (const TPair<FString, FDataOption>& Pair : Acc.Options)
		{
			const FDataOption& Opt = Pair.Value;
			TSharedRef<FJsonObject> OO = MakeShared<FJsonObject>();
			OO->SetStringField(TEXT("name"), Pair.Key);
			OO->SetStringField(TEXT("skill_key_hex"), DsToHex(Opt.SkillKey));
			OO->SetNumberField(TEXT("game_option"), Opt.GameOption);
			OO->SetNumberField(TEXT("q_key"), Opt.QKey);
			OO->SetNumberField(TEXT("w_key"), Opt.WKey);
			OO->SetNumberField(TEXT("e_key"), Opt.EKey);
			OO->SetNumberField(TEXT("chat_window"), Opt.ChatWindow);
			OO->SetNumberField(TEXT("r_key"), Opt.RKey);
			OO->SetNumberField(TEXT("qwer_level"), static_cast<double>(Opt.QWERLevel));
			OptArr.Add(MakeShared<FJsonValueObject>(OO));
		}
		AO->SetArrayField(TEXT("options"), OptArr);
		Arr.Add(MakeShared<FJsonValueObject>(AO));
	}
	Root->SetArrayField(TEXT("accounts"), Arr);
	TArray<TSharedPtr<FJsonValue>> PetArr;
	for (const TPair<uint32, FPetInfo>& Pair : Pets)
	{
		TSharedRef<FJsonObject> PO = MakeShared<FJsonObject>();
		PO->SetNumberField(TEXT("serial"), static_cast<double>(Pair.Key));
		PO->SetNumberField(TEXT("level"), Pair.Value.Level);
		PO->SetNumberField(TEXT("experience"), Pair.Value.Experience);
		PetArr.Add(MakeShared<FJsonValueObject>(PO));
	}
	Root->SetArrayField(TEXT("pets"), PetArr);
	TArray<TSharedPtr<FJsonValue>> WhArr;
	for (const FWarehouseData& W : Warehouses)
	{
		TSharedRef<FJsonObject> WO = MakeShared<FJsonObject>();
		WO->SetStringField(TEXT("account"), W.Account);
		WO->SetNumberField(TEXT("number"), W.Number);
		WO->SetNumberField(TEXT("money"), static_cast<double>(W.Money));
		WO->SetNumberField(TEXT("password"), W.Password);
		WO->SetStringField(TEXT("items_hex"), DsToHex(W.Items));
		WhArr.Add(MakeShared<FJsonValueObject>(WO));
	}
	Root->SetArrayField(TEXT("warehouses"), WhArr);
	// ---- UE-CP-085: TradeX / Crywolf / Rankings / Castle Siege
	TArray<TSharedPtr<FJsonValue>> TxArr;
	for (const FTradeXRecord& T : TradeX)
	{
		TSharedRef<FJsonObject> TO = MakeShared<FJsonObject>();
		TO->SetStringField(TEXT("account"), T.Account);
		TO->SetStringField(TEXT("name"), T.Name);
		TO->SetStringField(TEXT("target"), T.Target);
		TO->SetNumberField(TEXT("state"), T.State);
		TO->SetStringField(TEXT("items_hex"), DsToHex(T.Items));
		TxArr.Add(MakeShared<FJsonValueObject>(TO));
	}
	Root->SetArrayField(TEXT("tradex"), TxArr);
	TArray<TSharedPtr<FJsonValue>> CwArr;
	for (const FCrywolfState& S : CrywolfStates)
	{
		TSharedRef<FJsonObject> CO = MakeShared<FJsonObject>();
		CO->SetNumberField(TEXT("group"), S.MapServerGroup);
		CO->SetNumberField(TEXT("crywolf_state"), static_cast<double>(S.CrywolfState));
		CO->SetNumberField(TEXT("occupation_state"), static_cast<double>(S.OccupationState));
		CwArr.Add(MakeShared<FJsonValueObject>(CO));
	}
	Root->SetArrayField(TEXT("crywolf"), CwArr);
	TSharedRef<FJsonObject> RkRoot = MakeShared<FJsonObject>();
	for (const TPair<FString, TArray<FRankingEntry>>& Pair : Rankings)
	{
		TArray<TSharedPtr<FJsonValue>> ListArr;
		for (const FRankingEntry& E : Pair.Value)
		{
			TSharedRef<FJsonObject> EO = MakeShared<FJsonObject>();
			EO->SetStringField(TEXT("name"), E.Name);
			EO->SetNumberField(TEXT("score"), static_cast<double>(E.Score));
			EO->SetNumberField(TEXT("win"), static_cast<double>(E.WinScore));
			EO->SetNumberField(TEXT("lose"), static_cast<double>(E.LoseScore));
			EO->SetNumberField(TEXT("number"), static_cast<double>(E.Number));
			EO->SetNumberField(TEXT("rank"), static_cast<double>(E.Rank));
			ListArr.Add(MakeShared<FJsonValueObject>(EO));
		}
		RkRoot->SetArrayField(Pair.Key, ListArr);
	}
	Root->SetObjectField(TEXT("rankings"), RkRoot);
	TArray<TSharedPtr<FJsonValue>> CsArr;
	for (const FCastleSiege& C : Castles)
	{
		TSharedRef<FJsonObject> CO = MakeShared<FJsonObject>();
		CO->SetNumberField(TEXT("group"), C.MapServerGroup);
		CO->SetNumberField(TEXT("start_year"), C.StartYear);
		CO->SetNumberField(TEXT("start_month"), C.StartMonth);
		CO->SetNumberField(TEXT("start_day"), C.StartDay);
		CO->SetNumberField(TEXT("end_year"), C.EndYear);
		CO->SetNumberField(TEXT("end_month"), C.EndMonth);
		CO->SetNumberField(TEXT("end_day"), C.EndDay);
		CO->SetNumberField(TEXT("siege_guild_list"), C.bIsSiegeGuildList ? 1 : 0);
		CO->SetNumberField(TEXT("siege_ended"), C.bIsSiegeEnded ? 1 : 0);
		CO->SetNumberField(TEXT("castle_occupied"), C.bIsCastleOccupied ? 1 : 0);
		CO->SetStringField(TEXT("owner_guild"), C.OwnerGuild);
		CO->SetStringField(TEXT("owner_guild_master"), C.OwnerGuildMaster);
		CO->SetNumberField(TEXT("money"), static_cast<double>(C.Money));
		CO->SetNumberField(TEXT("tax_chaos"), C.TaxRateChaos);
		CO->SetNumberField(TEXT("tax_store"), C.TaxRateStore);
		CO->SetNumberField(TEXT("tax_hunt_zone"), C.TaxHuntZone);
		CO->SetNumberField(TEXT("first_create"), C.FirstCreate);
		TSharedRef<FJsonObject> GmO = MakeShared<FJsonObject>();
		for (const TPair<FString, int32>& P2 : C.GuildMarks) { GmO->SetNumberField(P2.Key, P2.Value); }
		CO->SetObjectField(TEXT("guild_marks"), GmO);
		TSharedRef<FJsonObject> GuO = MakeShared<FJsonObject>();
		for (const TPair<FString, bool>& P2 : C.GuildGiveUp) { GuO->SetBoolField(P2.Key, P2.Value); }
		CO->SetObjectField(TEXT("guild_giveup"), GuO);
		TArray<TSharedPtr<FJsonValue>> NpcArr;
		for (const FCastleNpc& N : C.Npcs)
		{
			TSharedRef<FJsonObject> NO = MakeShared<FJsonObject>();
			NO->SetNumberField(TEXT("number"), N.Number); NO->SetNumberField(TEXT("index"), N.Index);
			NO->SetNumberField(TEXT("df"), N.DfLevel); NO->SetNumberField(TEXT("rg"), N.RgLevel);
			NO->SetNumberField(TEXT("maxhp"), N.MaxHp); NO->SetNumberField(TEXT("hp"), N.Hp);
			NO->SetNumberField(TEXT("x"), N.X); NO->SetNumberField(TEXT("y"), N.Y); NO->SetNumberField(TEXT("dir"), N.Dir);
			NpcArr.Add(MakeShared<FJsonValueObject>(NO));
		}
		CO->SetArrayField(TEXT("npcs"), NpcArr);
		TArray<TSharedPtr<FJsonValue>> TgArr;
		for (const FCastleTotalGuild& G : C.TotalGuilds)
		{
			TSharedRef<FJsonObject> GO = MakeShared<FJsonObject>();
			GO->SetStringField(TEXT("name"), G.Name);
			GO->SetNumberField(TEXT("cs_guild_id"), G.CsGuildID);
			GO->SetNumberField(TEXT("involved"), G.Involved);
			GO->SetNumberField(TEXT("score"), G.Score);
			TgArr.Add(MakeShared<FJsonValueObject>(GO));
		}
		CO->SetArrayField(TEXT("total_guilds"), TgArr);
		CsArr.Add(MakeShared<FJsonValueObject>(CO));
	}
	Root->SetArrayField(TEXT("castle_siege"), CsArr);
	TArray<TSharedPtr<FJsonValue>> GArr;
	for (const FAoaGuildRecordWire& G : Guilds)
	{
		TSharedRef<FJsonObject> GO = MakeShared<FJsonObject>();
		GO->SetStringField(TEXT("guild"), G.GuildName);
		GO->SetStringField(TEXT("master"), G.Master);
		GO->SetNumberField(TEXT("score"), G.Score);
		GO->SetStringField(TEXT("notice"), G.Notice);
		GO->SetNumberField(TEXT("guild_type"), G.GuildType);
		GO->SetNumberField(TEXT("guild_number"), G.GuildNumber);
		GO->SetNumberField(TEXT("union_id"), G.UnionId);
		GO->SetNumberField(TEXT("rival_id"), G.RivalId);
		GO->SetNumberField(TEXT("war_state"), G.WarState);
		GO->SetNumberField(TEXT("war_type"), G.WarType);
		GO->SetStringField(TEXT("union_guild"), G.UnionGuild);
		GO->SetStringField(TEXT("rival_guild"), G.RivalGuild);
		GO->SetNumberField(TEXT("war_score"), G.WarScore);
		{
			FString MarkHex;
			MarkHex.Reserve(64);
			for (int32 i = 0; i < 32; ++i)
			{
				const uint8 B = (i < G.Mark.Num()) ? G.Mark[i] : 0;
				MarkHex += FString::Printf(TEXT("%02x"), static_cast<int32>(B));
			}
			GO->SetStringField(TEXT("mark_hex"), MarkHex);
		}
		TArray<TSharedPtr<FJsonValue>> MV;
		for (const FAoaGuildMemberWire& M : G.Members)
		{
			TSharedRef<FJsonObject> MO = MakeShared<FJsonObject>();
			MO->SetStringField(TEXT("name"), M.Name);
			MO->SetNumberField(TEXT("level"), M.Level);
			MO->SetNumberField(TEXT("rank"), M.Rank);
			MO->SetNumberField(TEXT("online"), M.bOnline ? 1 : 0);
			MV.Add(MakeShared<FJsonValueObject>(MO));
		}
		GO->SetArrayField(TEXT("members"), MV);
		GArr.Add(MakeShared<FJsonValueObject>(GO));
	}
	Root->SetArrayField(TEXT("guilds"), GArr);
	// UE-CP-096: NpcTalk + Gens
	{
		TSharedRef<FJsonObject> NpcO = MakeShared<FJsonObject>();
		TSharedRef<FJsonObject> LeoO = MakeShared<FJsonObject>();
		for (const FNpcEventState& S : NpcLeoStates) { LeoO->SetNumberField(S.Name, static_cast<double>(S.Status)); }
		TSharedRef<FJsonObject> SantaO = MakeShared<FJsonObject>();
		for (const FNpcEventState& S : NpcSantaStates) { SantaO->SetNumberField(S.Name, static_cast<double>(S.Status)); }
		NpcO->SetObjectField(TEXT("leo"), LeoO);
		NpcO->SetObjectField(TEXT("santa"), SantaO);
		Root->SetObjectField(TEXT("npc_talk"), NpcO);
		TSharedRef<FJsonObject> GensO = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> GMArr;
		for (const FGensMember& M : GensMembers)
		{
			TSharedRef<FJsonObject> MO = MakeShared<FJsonObject>();
			MO->SetStringField(TEXT("name"), M.Name);
			MO->SetNumberField(TEXT("family"), M.Family);
			MO->SetNumberField(TEXT("contribution"), M.Contribution);
			GMArr.Add(MakeShared<FJsonValueObject>(MO));
		}
		GensO->SetArrayField(TEXT("members"), GMArr);
		TArray<TSharedPtr<FJsonValue>> GRArr;
		for (const FGensReward& R : GensRewards)
		{
			TSharedRef<FJsonObject> RO = MakeShared<FJsonObject>();
			RO->SetStringField(TEXT("name"), R.Name);
			RO->SetNumberField(TEXT("family"), R.Family);
			RO->SetNumberField(TEXT("rank"), R.Rank);
			RO->SetNumberField(TEXT("status"), R.Status);
			GRArr.Add(MakeShared<FJsonValueObject>(RO));
		}
		GensO->SetArrayField(TEXT("rewards"), GRArr);
		Root->SetObjectField(TEXT("gens"), GensO);
	}
	// UE-CP-100: Master Skill Tree + Cash Shop
	{
		TSharedRef<FJsonObject> MtO = MakeShared<FJsonObject>();
		for (const FMasterSkillTreeData& Rec : MasterTrees)
		{
			TSharedRef<FJsonObject> MO = MakeShared<FJsonObject>();
			MO->SetNumberField(TEXT("master_level"), Rec.MasterLevel);
			MO->SetNumberField(TEXT("master_point"), Rec.MasterPoint);
			MO->SetNumberField(TEXT("master_experience"), static_cast<double>(Rec.MasterExperience));
			MO->SetStringField(TEXT("skills_hex"), DsToHex(Rec.Skills));
			MtO->SetObjectField(Rec.Name, MO);
		}
		Root->SetObjectField(TEXT("master_skill_tree"), MtO);
		TSharedRef<FJsonObject> CsO = MakeShared<FJsonObject>();
		for (const FCashShopAccountData& Acc : CashAccounts)
		{
			TSharedRef<FJsonObject> AO = MakeShared<FJsonObject>();
			AO->SetNumberField(TEXT("wcoin_c"), static_cast<double>(Acc.WCoinC));
			AO->SetNumberField(TEXT("wcoin_p"), static_cast<double>(Acc.WCoinP));
			AO->SetNumberField(TEXT("goblin_point"), static_cast<double>(Acc.GoblinPoint));
			TArray<TSharedPtr<FJsonValue>> ItArr;
			for (const FCashShopItemData& It : Acc.Items)
			{
				TSharedRef<FJsonObject> IO = MakeShared<FJsonObject>();
				IO->SetNumberField(TEXT("base_item_code"), It.BaseItemCode);
				IO->SetNumberField(TEXT("main_item_code"), It.MainItemCode);
				IO->SetNumberField(TEXT("inventory_type"), It.InventoryType);
				IO->SetNumberField(TEXT("package"), It.PackageMainIndex);
				IO->SetNumberField(TEXT("base"), It.ProductBaseIndex);
				IO->SetNumberField(TEXT("main"), It.ProductMainIndex);
				IO->SetNumberField(TEXT("coin"), It.CoinValue);
				IO->SetNumberField(TEXT("product_type"), It.ProductType);
				IO->SetStringField(TEXT("gift_name"), It.GiftName);
				IO->SetStringField(TEXT("gift_text"), It.GiftText);
				ItArr.Add(MakeShared<FJsonValueObject>(IO));
			}
			AO->SetArrayField(TEXT("items"), ItArr);
			CsO->SetObjectField(Acc.Account, AO);
		}
		Root->SetObjectField(TEXT("cash_shop"), CsO);
		Root->SetNumberField(TEXT("next_cash_item_code"), NextCashItemCode);
		TSharedRef<FJsonObject> PrO = MakeShared<FJsonObject>();
		for (const TPair<uint32, uint32>& Pair : CashPeriodicItems)
		{
			PrO->SetNumberField(FString::Printf(TEXT("%u"), Pair.Key), static_cast<double>(Pair.Value));
		}
		Root->SetObjectField(TEXT("cash_periodic_items"), PrO);
	}
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(Root, Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(StoreFile), true);
	return FFileHelper::SaveStringToFile(Out, *StoreFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

UAoaDataServerSubsystem::FDataAccount* UAoaDataServerSubsystem::FindAccount(const FString& Account)
{
	for (FDataAccount& A : Accounts) { if (A.Account.Equals(Account, ESearchCase::IgnoreCase)) { return &A; } }
	return nullptr;
}

const UAoaDataServerSubsystem::FDataAccount* UAoaDataServerSubsystem::FindAccount(const FString& Account) const
{
	for (const FDataAccount& A : Accounts) { if (A.Account.Equals(Account, ESearchCase::IgnoreCase)) { return &A; } }
	return nullptr;
}

UAoaDataServerSubsystem::FDataAccount& UAoaDataServerSubsystem::FindOrCreateAccount(const FString& Account)
{
	if (FDataAccount* A = FindAccount(Account)) { return *A; }
	FDataAccount NewAcc;
	NewAcc.Account = Account;
	NewAcc.MaxCharacter = MaxCharacters;
	return Accounts[Accounts.Add(MoveTemp(NewAcc))];
}

UAoaDataServerSubsystem::FDataCharacter* UAoaDataServerSubsystem::FindCharacter(FDataAccount& Acc, const FString& Name)
{
	for (FDataCharacter& C : Acc.Characters) { if (C.Name.Equals(Name, ESearchCase::IgnoreCase)) { return &C; } }
	return nullptr;
}

const UAoaDataServerSubsystem::FDataCharacter* UAoaDataServerSubsystem::FindCharacter(const FDataAccount& Acc, const FString& Name) const
{
	for (const FDataCharacter& C : Acc.Characters) { if (C.Name.Equals(Name, ESearchCase::IgnoreCase)) { return &C; } }
	return nullptr;
}

bool UAoaDataServerSubsystem::IsNameTaken(const FString& Name) const
{
	for (const FDataAccount& A : Accounts)
	{
		for (const FDataCharacter& C : A.Characters)
		{
			if (C.Name.Equals(Name, ESearchCase::IgnoreCase)) { return true; }
		}
	}
	return false;
}

int32 UAoaDataServerSubsystem::FindFreeSlot(const FDataAccount& Acc) const
{
	const int32 Limit = FMath::Clamp(Acc.MaxCharacter > 0 ? FMath::Min(Acc.MaxCharacter, MaxCharacters) : MaxCharacters, 1, 10);
	for (int32 Slot = 0; Slot < Limit; ++Slot)
	{
		bool bUsed = false;
		for (const FDataCharacter& C : Acc.Characters) { if (C.Slot == Slot) { bUsed = true; break; } }
		if (!bUsed) { return Slot; }
	}
	return -1;
}

bool UAoaDataServerSubsystem::IsValidName(const FString& Name) const
{
	if (Name.IsEmpty() || Name.Len() > 10) { return false; }
	for (int32 i = 0; i < Name.Len(); ++i)
	{
		const TCHAR C = Name[i];
		if (C == 0x20 || C == '"' || C == '\'') { return false; }
		if (!bDisableCheckName)
		{
			const bool bOk = (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_' || C == '-';
			if (!bOk) { return false; }
		}
	}
	return true;
}

bool UAoaDataServerSubsystem::StartServer()
{
	CloseSockets();
	LoadRuntimeConfig();
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub)
	{
		Status = TEXT("sem socket subsystem");
		bRunning = false;
		return false;
	}
	TSharedRef<FInternetAddr> TcpAddr = SockSub->CreateInternetAddr();
	TcpAddr->SetAnyAddress();
	TcpAddr->SetPort(Port);
	Listener = SockSub->CreateSocket(NAME_Stream, TEXT("AoaDataServerTcp"), false);
	if (!Listener || !Listener->Bind(*TcpAddr) || !Listener->Listen(16))
	{
		Status = FString::Printf(TEXT("falha ao abrir TCP %d (porta em uso?)"), Port);
		CloseSockets();
		bRunning = false;
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[DataServer]: %s"), *Status);
		return false;
	}
	Listener->SetNonBlocking(true);
	bRunning = true;
	Status = FString::Printf(TEXT("online: TCP %d | accounts=%d maxCharacters=%d disableCheckName=%d nextSerial=%lld"),
		Port, Accounts.Num(), MaxCharacters, bDisableCheckName ? 1 : 0, NextSerial);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[DataServer]: iniciado (%s)"), *Status);
	return true;
}

void UAoaDataServerSubsystem::StopServer()
{
	CloseSockets();
	bRunning = false;
	Status = TEXT("parado");
}

bool UAoaDataServerSubsystem::RestartServer()
{
	StopServer();
	return StartServer();
}

void UAoaDataServerSubsystem::ReloadConfig()
{
	LoadRuntimeConfig();
	ReloadStore();
	Status = FString::Printf(TEXT("config recarregada: TCP %d | accounts=%d maxCharacters=%d nextSerial=%lld"),
		Port, Accounts.Num(), MaxCharacters, NextSerial);
}

void UAoaDataServerSubsystem::CloseSockets()
{
	for (FTcpClient& C : Clients)
	{
		if (C.Socket)
		{
			C.Socket->Close();
			if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(C.Socket); }
			C.Socket = nullptr;
		}
	}
	Clients.Reset();
	if (Listener)
	{
		Listener->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(Listener); }
		Listener = nullptr;
	}
}

void UAoaDataServerSubsystem::SendTo(FSocket* Socket, const TArray<uint8>& Data)
{
	if (!Socket || Data.Num() <= 0) { return; }
	int32 Sent = 0;
	Socket->Send(Data.GetData(), Data.Num(), Sent);
}

void UAoaDataServerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning) { return; }
	PollClients();
}

void UAoaDataServerSubsystem::PollClients()
{
	if (!Listener) { return; }
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	for (int32 i = 0; i < 8; ++i)
	{
		bool bHasPending = false;
		Listener->HasPendingConnection(bHasPending);
		if (!bHasPending) { break; }
		TSharedRef<FInternetAddr> Peer = SockSub->CreateInternetAddr();
		FSocket* Client = Listener->Accept(*Peer, TEXT("AoaDataServerClient"));
		if (!Client) { break; }
		Client->SetNonBlocking(true);
		FTcpClient C;
		C.Socket = Client;
		C.ConnectedAt = FPlatformTime::Seconds();
		Clients.Add(MoveTemp(C));
	}
	const double Now = FPlatformTime::Seconds();
	for (int32 ci = Clients.Num() - 1; ci >= 0; --ci)
	{
		FTcpClient& C = Clients[ci];
		if (!C.Socket) { Clients.RemoveAt(ci); continue; }
		uint8 Buf[8192];
		bool bClosed = false;
		for (int32 k = 0; k < 32; ++k)
		{
			int32 BytesRead = 0;
			if (!C.Socket->Recv(Buf, sizeof(Buf), BytesRead))
			{
				if (C.Socket->GetConnectionState() != SCS_Connected) { bClosed = true; }
				break;
			}
			if (BytesRead <= 0) { break; }
			C.Buffer.Append(Buf, BytesRead);
			ProcessBuffer(C);
		}
		if (bClosed || (Now - C.ConnectedAt) > 86400.0)
		{
			if (C.Socket)
			{
				C.Socket->Close();
				SockSub->DestroySocket(C.Socket);
				C.Socket = nullptr;
			}
			Clients.RemoveAt(ci);
		}
	}
}

void UAoaDataServerSubsystem::ProcessBuffer(FTcpClient& Client)
{
	int32 Offset = 0;
	while (true)
	{
		const int32 Remaining = Client.Buffer.Num() - Offset;
		if (Remaining < 3) { break; }
		const uint8* P = Client.Buffer.GetData() + Offset;
		const uint8 Type = P[0];
		int32 Size = 0;
		uint8 Head = 0;
		if (Type == 0xC1 || Type == 0xC3)
		{
			Size = P[1];
			Head = P[2];
		}
		else if (Type == 0xC2 || Type == 0xC4)
		{
			if (Remaining < 4) { break; }
			Size = (static_cast<int32>(P[1]) << 8) | P[2];
			Head = P[3];
		}
		else
		{
			++CounterInvalid;
			Client.Buffer.RemoveAt(0, Client.Buffer.Num());
			return;
		}
		if (Size < 4 || Size > 16384)
		{
			++CounterInvalid;
			Client.Buffer.RemoveAt(0, Client.Buffer.Num());
			return;
		}
		if (Remaining < Size) { break; }
		HandlePacket(Client, P, Size, Head);
		Offset += Size;
	}
	if (Offset > 0) { Client.Buffer.RemoveAt(0, Offset); }
}

void UAoaDataServerSubsystem::HandlePacket(FTcpClient& Client, const uint8* P, int32 Size, uint8 Head)
{
	++CounterFrames;
	switch (Head)
	{
	case 0x00:
	{
		if (Size < 58) { ++CounterInvalid; return; }
		Client.ServerName = DsReadFixed(P + 6, 50);
		Client.ServerPort = DsReadLE16(P + 4);
		Client.ServerCode = DsReadLE16(P + 56);
		Client.bServerRegistered = true;
		++CounterServerInfo;
		TArray<uint8> R;
		R.SetNumZeroed(8);
		R[0] = 0xC1; R[1] = 0x08; R[2] = 0x00; R[3] = 1;
		DsPutLE32(R, 4, 0);
		SendTo(Client.Socket, R);
		break;
	}
	case 0x01: HandleCharList(Client, P, Size); break;
	case 0x05:
	{
		const uint8 Sub = (P[0] == 0xC2 || P[0] == 0xC4) ? (Size > 4 ? P[4] : 0xFF) : (Size > 3 ? P[3] : 0xFF);
		if (Sub == 0x00) { HandleWarehouseGet(Client, P, Size); }
		else if (Sub == 0x30) { HandleWarehouseSave(P, Size); }
		else if (Sub == 0x40) { HandleTradeXSave(P, Size); }
		else if (Sub == 0x41) { HandleTradeXGet(Client, P, Size); }
		else { ++CounterInvalid; }
		break;
	}
	case 0x02: HandleCharCreate(Client, P, Size); break;
	case 0x03: HandleCharDelete(Client, P, Size); break;
	case 0x04: HandleCharInfo(Client, P, Size); break;
	case 0x07: HandleCreateItem(Client, P, Size); break;
	case 0x08: HandleOptionData(Client, P, Size); break;
	case 0x09: HandlePetItemInfo(Client, P, Size); break;
	case 0x0A: HandleNameCheck(Client, P, Size); break;
	case 0x0B: HandleNameChange(Client, P, Size); break;
	case 0x1E: HandleCrywolfSync(Client, P, Size); break;
	case 0x1F: HandleCrywolfInfo(Client, P, Size); break;
	case 0x30: HandleCharInfoSave(P, Size, false); break;
	case AoaCharacterMirror::Head:
		if (!Client.bServerRegistered || !AoaCharacterMirror::IsValidPacket(P, Size)) { ++CounterInvalid; break; }
		HandleCharInfoSave(P, Size, true);
		break;
	case 0x31: HandleInventorySave(P, Size); break;
	case 0x33: HandleOptionSave(P, Size); break;
	case 0x34: HandleQuestGet(Client, P, Size); break;
	case 0x35: HandleQuestSave(P, Size); break;
	case 0x36: HandleGuildGet(Client, P, Size); break;
	case 0x37: HandleGuildSave(Client, P, Size); break;
	case 0x3C: case 0x3D: case 0x3E: case 0x3F: case 0x40: case 0x55: HandleRankingSave(Head, P, Size); break;
	case 0x49: HandleCrywolfSave(P, Size); break;
	case 0x80: HandleCastleSiege(Client, P, Size); break;
	case 0x81: case 0x82: case 0x83: case 0x84: case 0x85: case 0x86: case 0x87: case 0x88: case 0x89: HandleCastleExtra(Client, P, Size, Head); break;
	case 0x0E: HandleNpcTalk(Client, P, Size, Size > 3 ? P[3] : 0xFF); break;
	case 0x11: HandleGens(Client, P, Size, Size > 3 ? P[3] : 0xFF); break;
	case 0x0D: HandleMasterSkillTree(Client, P, Size, (P[0] == 0xC2 || P[0] == 0xC4) ? (Size > 4 ? P[4] : 0xFF) : (Size > 3 ? P[3] : 0xFF)); break;
	case 0x18: HandleCashShop(Client, P, Size, (P[0] == 0xC2 || P[0] == 0xC4) ? (Size > 4 ? P[4] : 0xFF) : (Size > 3 ? P[3] : 0xFF)); break;
	default: ++CounterInvalid; break;
	}
}

void UAoaDataServerSubsystem::HandleCharList(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 18) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FDataAccount* Acc = FindAccount(AccountName);
	TArray<const FDataCharacter*> Chars;
	if (Acc)
	{
		for (const FDataCharacter& C : Acc->Characters) { Chars.Add(&C); }
		Chars.Sort([](const FDataCharacter& A, const FDataCharacter& B) { return A.Slot < B.Slot; });
	}
	const int32 Count = Chars.Num();
	const int32 Total = 22 + 138 * Count;
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((Total >> 8) & 0xFF);
	R[2] = static_cast<uint8>(Total & 0xFF);
	R[3] = 0x01;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	R[17] = static_cast<uint8>(Acc ? (Acc->MoveCnt & 0xFF) : 0);
	R[18] = static_cast<uint8>(Acc ? (Acc->ExtClass & 0xFF) : 0);
	R[19] = static_cast<uint8>(Acc ? (Acc->ExtWarehouse & 0xFF) : 0);
	R[20] = static_cast<uint8>(FMath::Clamp(Acc ? Acc->MaxCharacter : MaxCharacters, 0, 255));
	R[21] = static_cast<uint8>(FMath::Clamp(Count, 0, 255));
	for (int32 i = 0; i < Count; ++i)
	{
		const FDataCharacter& C = *Chars[i];
		const int32 O = 22 + i * 138;
		R[O + 0] = static_cast<uint8>(C.Slot & 0xFF);
		DsWriteFixed(R, O + 1, 11, C.Name);
		DsPutLE16(R, O + 12, static_cast<uint16>(FMath::Clamp(C.Level, 0, 65535)));
		R[O + 14] = static_cast<uint8>(C.Class & 0xFF);
		R[O + 15] = static_cast<uint8>(C.CtlCode & 0xFF);
		// icone de inventario (12 slots -> 120 bytes, DATASERVER_UPDATE==603)
		FMemory::Memset(R.GetData() + O + 16, 0xFF, 120);
		for (int32 k = 0; k < 12; ++k)
		{
			const int32 RowBase = k * 16;
			if (RowBase + 9 >= C.Inventory.Num()) { break; }
			const uint8* Row = C.Inventory.GetData() + RowBase;
			uint8* Dst = R.GetData() + O + 16 + k * 10;
			const bool bEmpty = (Row[0] == 0xFF && (Row[7] & 0x80) == 0x80 && (Row[9] & 0xF0) == 0xF0);
			if (bEmpty)
			{
				FMemory::Memset(Dst, 0xFF, 5);
			}
			else
			{
				Dst[0] = Row[0]; Dst[1] = Row[1]; Dst[2] = Row[7]; Dst[3] = Row[8]; Dst[4] = Row[9];
			}
		}
		R[O + 136] = static_cast<uint8>(C.GuildStatus & 0xFF);
	}
	SendTo(Client.Socket, R);
	++CounterCharLists;
}

void UAoaDataServerSubsystem::HandleCharCreate(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 30) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	const int32 Class = P[28];
	TArray<uint8> R;
	R.SetNumZeroed(58);
	R[0] = 0xC1; R[1] = 0x3A; R[2] = 0x02;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	DsWriteFixed(R, 17, 11, Name);
	uint8 Result = 0;
	int32 Slot = 0;
	if (IsValidName(Name) && Class >= 0 && Class <= 6)
	{
		FDataAccount& Acc = FindOrCreateAccount(AccountName);
		// Extensao UE: GameServer envia a vaga solicitada em P[29] (size 31); se livre, preserva lacunas.
		int32 RequestedSlot = -1;
		if (Size >= 31 && P[29] <= 7)
		{
			bool bUsed = false;
			for (const FDataCharacter& Existing : Acc.Characters) { if (Existing.Slot == P[29]) { bUsed = true; break; } }
			if (!bUsed) { RequestedSlot = P[29]; }
		}
		const int32 FreeSlot = RequestedSlot >= 0 ? RequestedSlot : FindFreeSlot(Acc);
		if (FreeSlot < 0)
		{
			Result = 2;
		}
		else if (IsNameTaken(Name))
		{
			Result = 0;
		}
		else
		{
			FDataCharacter C;
			C.Slot = FreeSlot;
			C.Name = Name;
			C.Class = Class;
			C.Level = 1;
			C.Map = 0; C.X = 125; C.Y = 120;
			Acc.Characters.Add(MoveTemp(C));
			Result = 1;
			Slot = FreeSlot;
			SaveStore();
		}
	}
	R[28] = Result;
	R[29] = static_cast<uint8>(Slot & 0xFF);
	R[30] = static_cast<uint8>(Class & 0xFF);
	FMemory::Memset(R.GetData() + 31, 0xFF, 24);
	DsPutLE16(R, 56, 1);
	SendTo(Client.Socket, R);
	++CounterCreates;
}

void UAoaDataServerSubsystem::HandleCharDelete(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 38) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	TArray<uint8> R;
	R.SetNumZeroed(18);
	R[0] = 0xC1; R[1] = 0x12; R[2] = 0x03;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	uint8 Result = 0;
	FDataAccount* Acc = FindAccount(AccountName);
	if (Acc && IsValidName(Name))
	{
		for (int32 i = 0; i < Acc->Characters.Num(); ++i)
		{
			if (Acc->Characters[i].Name.Equals(Name, ESearchCase::IgnoreCase))
			{
				Acc->Characters.RemoveAt(i);
				for (auto It = Acc->Options.CreateIterator(); It; ++It)
				{
					if (It.Key().Equals(Name, ESearchCase::IgnoreCase)) { It.RemoveCurrent(); }
				}
				Result = 1;
				SaveStore();
				break;
			}
		}
	}
	R[17] = Result;
	SendTo(Client.Socket, R);
	++CounterDeletes;
}

void UAoaDataServerSubsystem::HandleCharInfo(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 28) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	const int32 Total = 4756;
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((Total >> 8) & 0xFF);
	R[2] = static_cast<uint8>(Total & 0xFF);
	R[3] = 0x04;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	DsWriteFixed(R, 17, 11, Name);
	uint8 Result = 0;
	const FDataAccount* Acc = FindAccount(AccountName);
	const FDataCharacter* C = (Acc && IsValidName(Name)) ? FindCharacter(*Acc, Name) : nullptr;
	if (C)
	{
		Result = 1;
		R[28] = 1;
		R[29] = static_cast<uint8>(C->Class & 0xFF);
		DsPutLE16(R, 30, static_cast<uint16>(FMath::Clamp(C->Level, 0, 65535)));
		DsPutLE32(R, 32, static_cast<uint32>(C->LevelUpPoint));
		DsPutLE32(R, 36, static_cast<uint32>(C->Experience));
		DsPutLE32(R, 40, static_cast<uint32>(C->Money));
		DsPutLE32(R, 44, static_cast<uint32>(C->Strength));
		DsPutLE32(R, 48, static_cast<uint32>(C->Dexterity));
		DsPutLE32(R, 52, static_cast<uint32>(C->Vitality));
		DsPutLE32(R, 56, static_cast<uint32>(C->Energy));
		DsPutLE32(R, 60, static_cast<uint32>(C->Leadership));
		DsPutLE32(R, 64, static_cast<uint32>(C->Life));
		DsPutLE32(R, 68, static_cast<uint32>(C->MaxLife));
		DsPutLE32(R, 72, static_cast<uint32>(C->Mana));
		DsPutLE32(R, 76, static_cast<uint32>(C->MaxMana));
		DsPutLE32(R, 80, static_cast<uint32>(C->BP));
		DsPutLE32(R, 84, static_cast<uint32>(C->MaxBP));
		DsPutLE32(R, 88, static_cast<uint32>(C->Shield));
		DsPutLE32(R, 92, static_cast<uint32>(C->MaxShield));
		const int32 InvCopy = FMath::Min(C->Inventory.Num(), DsInvSize);
		if (InvCopy > 0) { FMemory::Memcpy(R.GetData() + 96, C->Inventory.GetData(), InvCopy); }
		const int32 SkillCopy = FMath::Min(C->Skill.Num(), DsSkillSize);
		if (SkillCopy > 0) { FMemory::Memcpy(R.GetData() + 4080, C->Skill.GetData(), SkillCopy); }
		R[4260] = static_cast<uint8>(C->Map & 0xFF);
		R[4261] = static_cast<uint8>(C->X & 0xFF);
		R[4262] = static_cast<uint8>(C->Y & 0xFF);
		R[4263] = static_cast<uint8>(C->Dir & 0xFF);
		DsPutLE32(R, 4264, static_cast<uint32>(C->PKCount));
		DsPutLE32(R, 4268, static_cast<uint32>(C->PKLevel));
		DsPutLE32(R, 4272, static_cast<uint32>(C->PKTime));
		R[4276] = static_cast<uint8>(C->CtlCode & 0xFF);
		const int32 QuestCopy = FMath::Min(C->Quest.Num(), DsQuestSize);
		if (QuestCopy > 0) { FMemory::Memcpy(R.GetData() + 4277, C->Quest.GetData(), QuestCopy); }
		DsPutLE16(R, 4328, static_cast<uint16>(FMath::Clamp(C->FruitAdd, 0, 65535)));
		DsPutLE16(R, 4330, static_cast<uint16>(FMath::Clamp(C->FruitSub, 0, 65535)));
		const int32 EffectCopy = FMath::Min(C->Effect.Num(), DsEffectSize);
		if (EffectCopy > 0) { FMemory::Memcpy(R.GetData() + 4332, C->Effect.GetData(), EffectCopy); }
		R[4748] = static_cast<uint8>(C->ExtInventory & 0xFF);
		R[4749] = static_cast<uint8>(Acc ? (Acc->ExtWarehouse & 0xFF) : 0);
		DsPutLE32(R, 4752, static_cast<uint32>(C->Reset));
	}
	R[28] = Result;
	SendTo(Client.Socket, R);
	++CounterInfos;
}

void UAoaDataServerSubsystem::HandleCreateItem(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 44) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	TArray<uint8> R;
	R.SetNumZeroed(48);
	R[0] = 0xC1; R[1] = 0x30; R[2] = 0x07;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	R[17] = P[17]; R[18] = P[18]; R[19] = P[19];
	++NextSerial;
	DsPutLE32(R, 20, static_cast<uint32>(NextSerial & 0xFFFFFFFF));
	FMemory::Memcpy(R.GetData() + 24, P + 20, 24); // ItemIndex..Duration (offsets 24..47 no SEND; 20..43 no RECV)
	SendTo(Client.Socket, R);
	SaveStore();
	++CounterItems;
}

void UAoaDataServerSubsystem::HandleOptionData(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 28) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	const FDataOption* Opt = nullptr;
	const FDataAccount* Acc = FindAccount(AccountName);
	if (Acc)
	{
		for (const TPair<FString, FDataOption>& Pair : Acc->Options)
		{
			if (Pair.Key.Equals(Name, ESearchCase::IgnoreCase)) { Opt = &Pair.Value; break; }
		}
	}
	TArray<uint8> R;
	R.SetNumZeroed(60);
	R[0] = 0xC1; R[1] = 0x3C; R[2] = 0x08;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	DsWriteFixed(R, 17, 11, Name);
	if (Opt)
	{
		FMemory::Memcpy(R.GetData() + 28, Opt->SkillKey.GetData(), FMath::Min(Opt->SkillKey.Num(), 20));
		R[48] = static_cast<uint8>(Opt->GameOption & 0xFF);
		R[49] = static_cast<uint8>(Opt->QKey & 0xFF);
		R[50] = static_cast<uint8>(Opt->WKey & 0xFF);
		R[51] = static_cast<uint8>(Opt->EKey & 0xFF);
		R[52] = static_cast<uint8>(Opt->ChatWindow & 0xFF);
		R[53] = static_cast<uint8>(Opt->RKey & 0xFF);
		DsPutLE32(R, 56, static_cast<uint32>(Opt->QWERLevel));
	}
	else
	{
		FMemory::Memset(R.GetData() + 28, 0xFF, 20);
		R[48] = 0x15; R[49] = 0xFF; R[50] = 0xFF; R[51] = 0xFF; R[52] = 0x0F; R[53] = 0xFF;
		DsPutLE32(R, 56, 0xFFFFFFFF);
	}
	SendTo(Client.Socket, R);
	++CounterOptionGets;
}

void UAoaDataServerSubsystem::HandlePetItemInfo(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 20) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const int32 PetType = P[17];
	const int32 Count = P[18];
	const int32 SafeCount = FMath::Clamp(Count, 0, 64);
	const int32 Total = 20 + 16 * SafeCount;
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((Total >> 8) & 0xFF);
	R[2] = static_cast<uint8>(Total & 0xFF);
	R[3] = 0x09;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	R[17] = static_cast<uint8>(PetType & 0xFF);
	R[18] = static_cast<uint8>(SafeCount & 0xFF);
	bool bDirty = false;
	for (int32 n = 0; n < SafeCount; ++n)
	{
		const int32 Src = 20 + n * 8;
		if (Src + 8 > Size) { break; }
		const int32 Slot = P[Src];
		const uint32 Serial = DsReadLE32(P + Src + 4);
		if (!Pets.Contains(Serial)) { FPetInfo Info; Pets.Add(Serial, Info); bDirty = true; }
		const FPetInfo& Info = Pets[Serial];
		const int32 O = 20 + n * 16;
		R[O + 0] = static_cast<uint8>(Slot & 0xFF);
		DsPutLE32(R, O + 4, Serial);
		R[O + 8] = static_cast<uint8>(Info.Level & 0xFF);
		DsPutLE32(R, O + 12, static_cast<uint32>(Info.Experience));
	}
	if (bDirty) { SaveStore(); }
	SendTo(Client.Socket, R);
	++CounterPets;
}

void UAoaDataServerSubsystem::HandleNameCheck(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 28) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	TArray<uint8> R;
	R.SetNumZeroed(30);
	R[0] = 0xC1; R[1] = 0x1E; R[2] = 0x0A;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	DsWriteFixed(R, 17, 11, Name);
	R[28] = IsValidName(Name) ? 0 : 1;
	SendTo(Client.Socket, R);
	++CounterNameChecks;
}

void UAoaDataServerSubsystem::HandleNameChange(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 40) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString OldName = DsReadFixed(P + 17, 11);
	const FString NewName = DsReadFixed(P + 28, 11);
	TArray<uint8> R;
	R.SetNumZeroed(40);
	R[0] = 0xC1; R[1] = 0x28; R[2] = 0x0B;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	DsWriteFixed(R, 17, 11, OldName);
	DsWriteFixed(R, 28, 11, NewName);
	uint8 Result = 1;
	FDataAccount* Acc = FindAccount(AccountName);
	if (Acc && IsValidName(NewName))
	{
		FDataCharacter* C = FindCharacter(*Acc, OldName);
		const bool bNewTaken = IsNameTaken(NewName) && !NewName.Equals(OldName, ESearchCase::IgnoreCase);
		if (C && !bNewTaken)
		{
			FDataOption Moved;
			bool bHasOpt = false;
			for (auto It = Acc->Options.CreateIterator(); It; ++It)
			{
				if (It.Key().Equals(OldName, ESearchCase::IgnoreCase))
				{
					Moved = It.Value();
					bHasOpt = true;
					It.RemoveCurrent();
				}
			}
			C->Name = NewName;
			if (bHasOpt) { Acc->Options.Add(NewName, Moved); }
			Result = 0;
			SaveStore();
		}
	}
	R[39] = Result;
	SendTo(Client.Socket, R);
	++CounterNameChanges;
}

void UAoaDataServerSubsystem::HandleCharInfoSave(const uint8* P, int32 Size, bool bMirror)
{
	if (Size < AoaCharacterMirror::PacketSize) { ++CounterInvalid; return; }
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	if (AccountName.IsEmpty() || Name.IsEmpty()) { ++CounterInvalid; return; }
	FDataAccount& Acc = FindOrCreateAccount(AccountName);
	FDataCharacter* C = FindCharacter(Acc, Name);
	const bool bHadChar = (C != nullptr);
	if (!C)
	{
		const int32 FreeSlot = FindFreeSlot(Acc);
		if (FreeSlot < 0) { ++CounterInvalid; return; }
		FDataCharacter NewC;
		NewC.Slot = FreeSlot;
		NewC.Name = Name;
		C = &Acc.Characters[Acc.Characters.Add(MoveTemp(NewC))];
	}
	ApplyCharacterFields(Acc, *C, P, bHadChar, bMirror);
	SaveStore();
	++CounterInfoSaves;
}

void UAoaDataServerSubsystem::ApplyCharacterFields(FDataAccount& Acc, FDataCharacter& C, const uint8* P, bool bHadChar, bool bMirror)
{
	C.Level = static_cast<int32>(DsReadLE16(P + 28));
	C.Class = P[30];
	C.Money = DsReadLE32(P + 40);
	C.Map = P[4260]; C.X = P[4261]; C.Y = P[4262];
	C.PKCount = DsReadLE32(P + 4264);
	C.PKLevel = DsReadLE32(P + 4268);
	C.PKTime = DsReadLE32(P + 4272);
	if (!bMirror || (P[AoaCharacterMirror::FlagsOffset] & AoaCharacterMirror::HasInventory) != 0)
	{
		DsCopyBytes(C.Inventory, P, 96, DsInvSize);
	}
	else if (!bHadChar)
	{
		C.Inventory.Init(0xFF, DsInvSize);
	}
	if (!bMirror)
	{
		C.LevelUpPoint = DsReadLE32(P + 32);
		C.Experience = DsReadLE32(P + 36);
		C.Strength = static_cast<int32>(DsReadLE32(P + 44));
		C.Dexterity = static_cast<int32>(DsReadLE32(P + 48));
		C.Vitality = static_cast<int32>(DsReadLE32(P + 52));
		C.Energy = static_cast<int32>(DsReadLE32(P + 56));
		C.Leadership = static_cast<int32>(DsReadLE32(P + 60));
		C.Life = DsReadLE32(P + 64);
		C.MaxLife = DsReadLE32(P + 68);
		C.Mana = DsReadLE32(P + 72);
		C.MaxMana = DsReadLE32(P + 76);
		C.BP = DsReadLE32(P + 80);
		C.MaxBP = DsReadLE32(P + 84);
		C.Shield = DsReadLE32(P + 88);
		C.MaxShield = DsReadLE32(P + 92);
		DsCopyBytes(C.Skill, P, 4080, DsSkillSize);
		C.Dir = P[4263];
		// Compatibilidade com o tratamento das quests nos saves completos anteriores.
		bool bIncomingQuestAny = false;
		for (int32 i = 0; i < DsQuestSize; ++i) { if (P[4276 + i] != 0) { bIncomingQuestAny = true; break; } }
		if (bIncomingQuestAny || !bHadChar)
		{
			DsCopyBytes(C.Quest, P, 4276, DsQuestSize);
		}
		C.FruitAdd = DsReadLE16(P + 4326);
		C.FruitSub = DsReadLE16(P + 4328);
		DsCopyBytes(C.Effect, P, 4330, DsEffectSize);
	}
	C.ExtInventory = P[4746];
	Acc.ExtWarehouse = P[4747];
}

void UAoaDataServerSubsystem::HandleInventorySave(const uint8* P, int32 Size)
{
	if (Size < 4012) { ++CounterInvalid; return; }
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	FDataAccount* Acc = FindAccount(AccountName);
	FDataCharacter* C = Acc ? FindCharacter(*Acc, Name) : nullptr;
	if (!C) { ++CounterInvalid; return; }
	DsCopyBytes(C->Inventory, P, 28, DsInvSize);
	SaveStore();
	++CounterInvSaves;
}

void UAoaDataServerSubsystem::HandleOptionSave(const uint8* P, int32 Size)
{
	if (Size < 60) { ++CounterInvalid; return; }
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	if (AccountName.IsEmpty() || Name.IsEmpty()) { ++CounterInvalid; return; }
	FDataAccount& Acc = FindOrCreateAccount(AccountName);
	FString Key = Name;
	for (const TPair<FString, FDataOption>& Pair : Acc.Options)
	{
		if (Pair.Key.Equals(Name, ESearchCase::IgnoreCase)) { Key = Pair.Key; break; }
	}
	FDataOption& Opt = Acc.Options.FindOrAdd(Key);
	Opt.SkillKey.SetNumZeroed(20);
	FMemory::Memcpy(Opt.SkillKey.GetData(), P + 28, 20);
	Opt.GameOption = P[48];
	Opt.QKey = P[49];
	Opt.WKey = P[50];
	Opt.EKey = P[51];
	Opt.ChatWindow = P[52];
	Opt.RKey = P[53];
	Opt.QWERLevel = DsReadLE32(P + 56);
	SaveStore();
	++CounterOptionSaves;
}

UAoaDataServerSubsystem::FWarehouseData* UAoaDataServerSubsystem::FindWarehouse(const FString& Account, int32 Number)
{
	for (FWarehouseData& W : Warehouses)
	{
		if (W.Number == Number && W.Account.Equals(Account, ESearchCase::IgnoreCase)) { return &W; }
	}
	return nullptr;
}

const UAoaDataServerSubsystem::FWarehouseData* UAoaDataServerSubsystem::FindWarehouse(const FString& Account, int32 Number) const
{
	for (const FWarehouseData& W : Warehouses)
	{
		if (W.Number == Number && W.Account.Equals(Account, ESearchCase::IgnoreCase)) { return &W; }
	}
	return nullptr;
}

void UAoaDataServerSubsystem::HandleWarehouseGet(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < 24) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const int32 Number = static_cast<int32>(DsReadLE32(P + 20));
	FWarehouseData* W = FindWarehouse(AccountName, Number);
	if (!W)
	{
		// igual ao DataServer original: conta sem armazem -> cria vazio (itens 0xFF) e responde C1 05 01 (FREE)
		FWarehouseData NewW;
		NewW.Account = AccountName;
		NewW.Number = Number;
		Warehouses.Add(MoveTemp(NewW));
		SaveStore();
		++CounterWarehouseFree;
		TArray<uint8> R;
		R.SetNumZeroed(18);
		R[0] = 0xC1; R[1] = 0x12; R[2] = 0x05; R[3] = 0x01;
		DsPutLE16(R, 4, static_cast<uint16>(Index));
		DsWriteFixed(R, 6, 11, AccountName);
		SendTo(Client.Socket, R);
		return;
	}
	// SDHP_WAREHOUSE_ITEM_SEND (MSVC): size 3868 | C2 0F 1C 05 00 | index@6 | account@8 | items@19(3840) | money@3860 | password@3864(WORD)
	const int32 Total = 3868;
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC2;
	R[1] = static_cast<uint8>((Total >> 8) & 0xFF);
	R[2] = static_cast<uint8>(Total & 0xFF);
	R[3] = 0x05; R[4] = 0x00;
	DsPutLE16(R, 6, static_cast<uint16>(Index));
	DsWriteFixed(R, 8, 11, AccountName);
	FMemory::Memcpy(R.GetData() + 19, W->Items.GetData(), FMath::Min(W->Items.Num(), 240 * 16));
	DsPutLE32(R, 3860, static_cast<uint32>(W->Money & 0xFFFFFFFF));
	DsPutLE16(R, 3864, static_cast<uint16>(FMath::Clamp(W->Password, 0, 65535)));
	SendTo(Client.Socket, R);
	++CounterWarehouseGets;
}

void UAoaDataServerSubsystem::HandleWarehouseSave(const uint8* P, int32 Size)
{
	if (Size < 3872) { ++CounterInvalid; return; }
	const FString AccountName = DsReadFixed(P + 8, 11);
	const int32 Number = static_cast<int32>(DsReadLE32(P + 3868));
	if (AccountName.IsEmpty()) { ++CounterInvalid; return; }
	const int64 Money = DsReadLE32(P + 3860);
	const int32 Password = static_cast<int32>(DsReadLE32(P + 3864));
	FWarehouseData* W = FindWarehouse(AccountName, Number);
	if (!W)
	{
		FWarehouseData NewW;
		NewW.Account = AccountName;
		NewW.Number = Number;
		W = &Warehouses[Warehouses.Add(MoveTemp(NewW))];
	}
	W->Items.SetNumZeroed(240 * 16);
	FMemory::Memcpy(W->Items.GetData(), P + 19, 240 * 16);
	W->Money = Money;
	W->Password = Password;
	// original: o password e gravado sempre no armazem principal (warehouse.pw)
	if (Number == 0)
	{
		W->Password = Password;
	}
	else if (FWarehouseData* Main = FindWarehouse(AccountName, 0))
	{
		Main->Password = Password;
	}
	SaveStore();
	++CounterWarehouseSaves;
}

FString UAoaDataServerSubsystem::GetWarehouseSummary(const FString& Account) const
{
	FString Out = FString::Printf(TEXT("warehouses=%d | "), Warehouses.Num());
	bool bAny = false;
	for (const FWarehouseData& W : Warehouses)
	{
		if (!W.Account.Equals(Account, ESearchCase::IgnoreCase)) { continue; }
		bAny = true;
		int32 Items = 0;
		FString First;
		for (int32 S = 0; S < 240; ++S)
		{
			const uint8* Rec = W.Items.GetData() + S * 16;
			if (Rec[0] == 0xFF && Rec[1] == 0xFF) { continue; }
			++Items;
			if (First.IsEmpty()) { First = FString::Printf(TEXT("first=slot%d item=%d qty=%d"), S, static_cast<int32>(Rec[0] | (Rec[1] << 8)), static_cast<int32>(Rec[2])); }
		}
		Out += FString::Printf(TEXT("[account=%s number=%d items=%d money=%lld password=%d %s] "), *W.Account, W.Number, Items, W.Money, W.Password, *First);
	}
	if (!bAny) { Out += FString::Printf(TEXT("[account=%s sem armazem salvo]"), *Account); }
	return Out;
}

void UAoaDataServerSubsystem::HandleQuestGet(FTcpClient& Client, const uint8* P, int32 Size)
{
	// C1 1C 34: pad@3 | index@4 | account@6(11) | name@17(11) -> C1 4F 34: index@4 | account@6 | name@17 | result@28 | quest[50]@29
	if (Size < 28) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	const FDataAccount* Acc = FindAccount(AccountName);
	const FDataCharacter* C = Acc ? FindCharacter(*Acc, Name) : nullptr;
	TArray<uint8> R;
	R.SetNumZeroed(79);
	R[0] = 0xC1; R[1] = 0x4F; R[2] = 0x34;
	DsPutLE16(R, 4, static_cast<uint16>(Index));
	DsWriteFixed(R, 6, 11, AccountName);
	DsWriteFixed(R, 17, 11, Name);
	R[28] = C ? 1 : 0;
	if (C)
	{
		const int32 Copy = FMath::Min(C->Quest.Num(), DsQuestSize);
		if (Copy > 0) { FMemory::Memcpy(R.GetData() + 29, C->Quest.GetData(), Copy); }
	}
	SendTo(Client.Socket, R);
	++CounterQuestGets;
}

void UAoaDataServerSubsystem::HandleQuestSave(const uint8* P, int32 Size)
{
	// C1 4E 35: pad@3 | index@4 | account@6(11) | name@17(11) | quest[50]@28..77
	if (Size < 78) { ++CounterInvalid; return; }
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = DsReadFixed(P + 17, 11);
	if (AccountName.IsEmpty() || Name.IsEmpty()) { ++CounterInvalid; return; }
	FDataAccount& Acc = FindOrCreateAccount(AccountName);
	FDataCharacter* C = FindCharacter(Acc, Name);
	if (!C)
	{
		const int32 FreeSlot = FindFreeSlot(Acc);
		if (FreeSlot < 0) { ++CounterInvalid; return; }
		FDataCharacter NewC;
		NewC.Slot = FreeSlot;
		NewC.Name = Name;
		C = &Acc.Characters[Acc.Characters.Add(MoveTemp(NewC))];
	}
	DsCopyBytes(C->Quest, P, 28, DsQuestSize);
	SaveStore();
	++CounterQuestSaves;
}

FString UAoaDataServerSubsystem::GetQuestSummary(const FString& Account, const FString& Name) const
{
	const FDataAccount* Acc = FindAccount(Account);
	const FDataCharacter* C = Acc ? FindCharacter(*Acc, Name) : nullptr;
	if (!C)
	{
		return FString::Printf(TEXT("quest account=%s char=%s result=0 (personagem inexistente)"), *Account, *Name);
	}
	const TArray<uint8>& Q = C->Quest;
	const uint8 S0 = Q.Num() > 0 ? Q[0] : 0, S1 = Q.Num() > 1 ? Q[1] : 0, S2 = Q.Num() > 2 ? Q[2] : 0, S3 = Q.Num() > 3 ? Q[3] : 0;
	const uint8 S4 = Q.Num() > 4 ? Q[4] : 0, S5 = Q.Num() > 5 ? Q[5] : 0, S6 = Q.Num() > 6 ? Q[6] : 0;
	const uint8 Tier = Q.Num() > 7 ? Q[7] : 0;
	const uint8 Hero = Q.Num() > 8 ? Q[8] : 0, Combo = Q.Num() > 9 ? Q[9] : 0;
	const uint32 Points = (Q.Num() > 13) ? static_cast<uint32>(Q[10] | (Q[11] << 8) | (Q[12] << 16) | (Q[13] << 24)) : 0;
	return FString::Printf(TEXT("quest account=%s char=%s questHex=%s | states=[%d,%d,%d,%d,%d,%d,%d] tier=%d hero=%d combo=%d points=%u kills={409:%d 410:%d 411:%d 412:%d}"),
		*Account, *Name, *DsToHex(Q), S0, S1, S2, S3, S4, S5, S6, Tier, Hero, Combo, Points,
		Q.Num() > 14 ? Q[14] : 0, Q.Num() > 15 ? Q[15] : 0, Q.Num() > 16 ? Q[16] : 0, Q.Num() > 17 ? Q[17] : 0);
}

int32 UAoaDataServerSubsystem::GetConfirmedClassTier(const FString& Account, const FString& Name) const
{
	const FDataAccount* Acc = FindAccount(Account);
	const FDataCharacter* C = Acc ? FindCharacter(*Acc, Name) : nullptr;
	if (!C || C->Quest.Num() <= 7) { return -1; }
	return static_cast<int32>(C->Quest[7]);
}

bool UAoaDataServerSubsystem::DevSetConfirmedClassTier(const FString& CharName, int32 Tier)
{
	for (FDataAccount& Acc : Accounts)
	{
		for (FDataCharacter& C : Acc.Characters)
		{
			if (C.Name.Equals(CharName, ESearchCase::IgnoreCase))
			{
				if (C.Quest.Num() < 8) { C.Quest.Init(0, 50); }
				C.Quest[7] = static_cast<uint8>(FMath::Clamp(Tier, 0, 255));
				SaveStore();
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[DataServer]: class_tier confirmado (dev) char=%s conta=%s tier=%d"), *C.Name, *Acc.Account, C.Quest[7]);
				return true;
			}
		}
	}
	return false;
}

FString UAoaDataServerSubsystem::GetInventorySummary(const FString& Account, const FString& Name) const
{
	const FDataAccount* Acc = FindAccount(Account);
	const FDataCharacter* C = Acc ? FindCharacter(*Acc, Name) : nullptr;
	if (!C) { return FString::Printf(TEXT("inventory account=%s char=%s result=0 (personagem inexistente)"), *Account, *Name); }
	int32 Items = 0;
	FString List;
	for (int32 S = 0; S < 249; ++S)
	{
		if (S * 16 + 15 >= C->Inventory.Num()) { break; }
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
	return FString::Printf(TEXT("inventory account=%s char=%s extInventory=%d extWarehouse=%d items=%d itemsHexHead=%s | %s"),
		*Account, *Name, C->ExtInventory, Acc ? Acc->ExtWarehouse : 0, Items, *DsToHex(TArray<uint8>(C->Inventory.GetData(), 32)), *List);
}

FString UAoaDataServerSubsystem::GetWarehouseItemsSummary(const FString& Account, int32 Number) const
{
	const FWarehouseData* W = FindWarehouse(Account, Number);
	if (!W) { return FString::Printf(TEXT("warehouseItems account=%s number=%d result=0 (sem armazem)"), *Account, Number); }
	int32 Items = 0;
	FString List;
	for (int32 S = 0; S < 240; ++S)
	{
		if (S * 16 + 15 >= W->Items.Num()) { break; }
		const uint8* Rec = W->Items.GetData() + S * 16;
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
	return FString::Printf(TEXT("warehouseItems account=%s number=%d items=%d money=%lld | %s"), *Account, Number, Items, W->Money, *List);
}

FString UAoaDataServerSubsystem::GetAccountsSummary() const
{
	FString Out = FString::Printf(TEXT("accounts=%d nextSerial=%lld clients=%d | "), Accounts.Num(), NextSerial, Clients.Num());
	for (int32 i = 0; i < Accounts.Num() && i < 10; ++i)
	{
		const FDataAccount& A = Accounts[i];
		Out += FString::Printf(TEXT("%s(chars=%d max=%d extWh=%d); "), *A.Account, A.Characters.Num(), A.MaxCharacter, A.ExtWarehouse);
	}
	return Out;
}

FString UAoaDataServerSubsystem::GetAccountDetail(const FString& Account) const
{
	const FDataAccount* Acc = FindAccount(Account);
	if (!Acc) { return FString::Printf(TEXT("account=%s nao encontrado"), *Account); }
	FString Out = FString::Printf(TEXT("account=%s moveCnt=%d extClass=%d extWarehouse=%d maxCharacter=%d chars=%d | "),
		*Acc->Account, Acc->MoveCnt, Acc->ExtClass, Acc->ExtWarehouse, Acc->MaxCharacter, Acc->Characters.Num());
	for (const FDataCharacter& C : Acc->Characters)
	{
		Out += FString::Printf(TEXT("[slot=%d %s lvl=%d class=%d money=%lld map=%d x=%d y=%d str=%d dex=%d vit=%d ene=%d reset=%lld] "),
			C.Slot, *C.Name, C.Level, C.Class, C.Money, C.Map, C.X, C.Y, C.Strength, C.Dexterity, C.Vitality, C.Energy, C.Reset);
	}
	Out += FString::Printf(TEXT("options=%d"), Acc->Options.Num());
	return Out;
}

// ================================================================ UE-CP-085: TradeX / Crywolf / Rankings / Castle Siege

UAoaDataServerSubsystem::FTradeXRecord* UAoaDataServerSubsystem::FindTradeX(const FString& Account, const FString& Name)
{
	for (FTradeXRecord& T : TradeX)
	{
		if (T.Account.Equals(Account, ESearchCase::IgnoreCase) && T.Name.Equals(Name, ESearchCase::IgnoreCase)) { return &T; }
	}
	return nullptr;
}

UAoaDataServerSubsystem::FCrywolfState& UAoaDataServerSubsystem::FindOrCreateCrywolf(int32 Group)
{
	for (FCrywolfState& S : CrywolfStates) { if (S.MapServerGroup == Group) { return S; } }
	FCrywolfState NewS;
	NewS.MapServerGroup = Group;
	return CrywolfStates[CrywolfStates.Add(MoveTemp(NewS))];
}

UAoaDataServerSubsystem::FCastleSiege& UAoaDataServerSubsystem::FindOrCreateCastle(int32 Group)
{
	for (FCastleSiege& C : Castles) { if (C.MapServerGroup == Group) { return C; } }
	FCastleSiege NewC;
	NewC.MapServerGroup = Group;
	return Castles[Castles.Add(MoveTemp(NewC))];
}

void UAoaDataServerSubsystem::HandleTradeXGet(FTcpClient& Client, const uint8* P, int32 Size)
{
	// C2 05 31 (PSWMSG_HEAD): index@6 | account@8(11) | name@19(11); C1 05 41: index@4 | account@6 | name@17
	const bool bC2 = (P[0] == 0xC2 || P[0] == 0xC4);
	const int32 Off = bC2 ? 6 : 4;
	if (Size < Off + 22) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + Off);
	const FString AccountName = DsReadFixed(P + Off + 2, 11);
	const FString Name = DsReadFixed(P + Off + 13, 11);
	const FTradeXRecord* T = FindTradeX(AccountName, Name);
	// C2 05 32 (SDHP_TRADEX_GET_ITEM_SAVE_SEND, MSVC): size 1964 | index@6 | account@8(11) | name@19(11) | target@30(11) | Itens@41 | State@42 | items@43(120x16)
	const int32 Total = 1964;
	TArray<uint8> R;
	R.SetNumZeroed(Total);
	R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = 0x05; R[4] = 0x41;
	DsPutLE16(R, 6, static_cast<uint16>(Index));
	DsWriteFixed(R, 8, 11, AccountName);
	DsWriteFixed(R, 19, 11, Name);
	if (T)
	{
		DsWriteFixed(R, 30, 11, T->Target);
		R[41] = 1;
		R[42] = static_cast<uint8>(T->State & 0xFF);
		FMemory::Memcpy(R.GetData() + 43, T->Items.GetData(), FMath::Min(T->Items.Num(), 120 * 16));
	}
	else
	{
		R[41] = 0; // Itens = 0 (sem registro TradeX)
	}
	SendTo(Client.Socket, R);
	++CounterTradeXGets;
}

void UAoaDataServerSubsystem::HandleTradeXSave(const uint8* P, int32 Size)
{
	// C2 05 30 (SDHP_TRADEX_ITEM_SAVE_RECV, MSVC): index@6 | account@8(11) | name@19(11) | target@30(11) | items@41(1920) | State@1961 | Clean@1962
	const bool bC2 = (P[0] == 0xC2 || P[0] == 0xC4);
	const int32 Off = bC2 ? 6 : 4;
	const int32 ItemsOff = Off + 35; // C2: 41 ; C1: 39
	if (Size < ItemsOff + 120 * 16 + 2) { ++CounterInvalid; return; }
	const FString AccountName = DsReadFixed(P + Off + 2, 11);
	const FString Name = DsReadFixed(P + Off + 13, 11);
	const FString Target = DsReadFixed(P + Off + 24, 11);
	const int32 State = P[ItemsOff + 120 * 16];
	const int32 Clean = P[ItemsOff + 120 * 16 + 1];
	if (AccountName.IsEmpty() || Name.IsEmpty()) { ++CounterInvalid; return; }
	FTradeXRecord* T = FindTradeX(AccountName, Name);
	if (T && Clean == 0)
	{
		// original: Clean == 0 em registro existente -> DELETE
		TradeX.RemoveAll([&](const FTradeXRecord& X) { return X.Account.Equals(AccountName, ESearchCase::IgnoreCase) && X.Name.Equals(Name, ESearchCase::IgnoreCase); });
		SaveStore();
		++CounterTradeXSaves;
		return;
	}
	if (T)
	{
		T->Target = Target;
		T->State = State;
		T->Items.SetNumZeroed(120 * 16);
		FMemory::Memcpy(T->Items.GetData(), P + ItemsOff, 120 * 16);
	}
	else
	{
		FTradeXRecord NewT;
		NewT.Account = AccountName;
		NewT.Name = Name;
		NewT.Target = Target;
		NewT.State = State;
		NewT.Items.SetNumZeroed(120 * 16);
		FMemory::Memcpy(NewT.Items.GetData(), P + ItemsOff, 120 * 16);
		TradeX.Add(MoveTemp(NewT));
	}
	SaveStore();
	++CounterTradeXSaves;
}

FString UAoaDataServerSubsystem::GetTradeXSummary(const FString& Account) const
{
	FString Out = FString::Printf(TEXT("tradex=%d | "), TradeX.Num());
	bool bAny = false;
	for (const FTradeXRecord& T : TradeX)
	{
		if (!Account.IsEmpty() && !T.Account.Equals(Account, ESearchCase::IgnoreCase)) { continue; }
		bAny = true;
		int32 Items = 0;
		for (int32 S = 0; S < 120; ++S)
		{
			const uint8* Rec = T.Items.GetData() + S * 16;
			if (Rec[0] == 0xFF && Rec[1] == 0xFF) { continue; }
			++Items;
		}
		Out += FString::Printf(TEXT("[account=%s name=%s target=%s state=%d items=%d] "), *T.Account, *T.Name, *T.Target, T.State, Items);
	}
	if (!bAny) { Out += FString::Printf(TEXT("[account=%s sem TradeX]"), *Account); }
	return Out;
}

void UAoaDataServerSubsystem::HandleCrywolfSync(FTcpClient& Client, const uint8* P, int32 Size)
{
	// C1 1E (PBMSG_HEAD C1:1E): MapServerGroup@4 | CrywolfState@6 | OccupationState@10 (size 14)
	if (Size < 14) { ++CounterInvalid; return; }
	const int32 Group = DsReadLE16(P + 4);
	const uint32 Cw = DsReadLE32(P + 6);
	const uint32 Occ = DsReadLE32(P + 10);
	FCrywolfState& S = FindOrCreateCrywolf(Group);
	S.CrywolfState = Cw; S.OccupationState = Occ;
	// igual ao original: retransmite SDHP_CRYWOLF_SYNC_SEND (C1:1E) para todos os servidores registrados
	TArray<uint8> R;
	R.SetNumZeroed(14);
	R[0] = 0xC1; R[1] = 14; R[2] = 0x1E;
	DsPutLE16(R, 4, static_cast<uint16>(Group));
	DsPutLE32(R, 6, Cw);
	DsPutLE32(R, 10, Occ);
	for (const FTcpClient& C : Clients)
	{
		if (C.bServerRegistered && C.Socket) { SendTo(C.Socket, R); }
	}
	++CounterCrywolfSyncs;
}

void UAoaDataServerSubsystem::HandleCrywolfInfo(FTcpClient& Client, const uint8* P, int32 Size)
{
	// C1 1F: MapServerGroup@4 ; resposta C1 1F (SDHP_CRYWOLF_INFO_SEND): MapServerGroup@4 | CrywolfState@6 | OccupationState@10 (size 14)
	if (Size < 8) { ++CounterInvalid; return; }
	const int32 Group = DsReadLE16(P + 4);
	uint32 Cw = 0, Occ = 0;
	for (const FCrywolfState& S : CrywolfStates)
	{
		if (S.MapServerGroup == Group) { Cw = S.CrywolfState; Occ = S.OccupationState; break; }
	}
	TArray<uint8> R;
	R.SetNumZeroed(14);
	R[0] = 0xC1; R[1] = 14; R[2] = 0x1F;
	DsPutLE16(R, 4, static_cast<uint16>(Group));
	DsPutLE32(R, 6, Cw);
	DsPutLE32(R, 10, Occ);
	SendTo(Client.Socket, R);
	++CounterCrywolfInfos;
}

void UAoaDataServerSubsystem::HandleCrywolfSave(const uint8* P, int32 Size)
{
	// C1 49 (SDHP_CRYWOLF_INFO_SAVE_RECV): MapServerGroup@4 | CrywolfState@6 | OccupationState@10
	if (Size < 14) { ++CounterInvalid; return; }
	FCrywolfState& S = FindOrCreateCrywolf(DsReadLE16(P + 4));
	S.CrywolfState = DsReadLE32(P + 6);
	S.OccupationState = DsReadLE32(P + 10);
	SaveStore();
	++CounterCrywolfSaves;
}

FString UAoaDataServerSubsystem::GetCrywolfSummary() const
{
	FString Out = FString::Printf(TEXT("crywolf=%d | "), CrywolfStates.Num());
	for (const FCrywolfState& S : CrywolfStates)
	{
		Out += FString::Printf(TEXT("[group=%d crywolfState=%u occupationState=%u] "), S.MapServerGroup, S.CrywolfState, S.OccupationState);
	}
	return Out;
}

void UAoaDataServerSubsystem::HandleRankingSave(uint8 Head, const uint8* P, int32 Size)
{
	// C1 3C..40/55 (PBMSG_HEAD): index@4 | account@6(11) | name@17(11) | scores@28...
	// 3C Duel: WinScore@28, LoseScore@32 ; 3D/3E/3F/40: score@28 ; 55 CustomArena: number@28, score@32, rank@36
	FString Cat;
	uint32 Score = 0, Win = 0, Lose = 0, Number = 0, Rank = 0;
	if (Head == 0x3C)
	{
		if (Size < 36) { ++CounterInvalid; return; }
		Cat = TEXT("duel"); Win = DsReadLE32(P + 28); Lose = DsReadLE32(P + 32);
	}
	else if (Head == 0x3D) { if (Size < 32) { ++CounterInvalid; return; } Cat = TEXT("bloodcastle"); Score = DsReadLE32(P + 28); }
	else if (Head == 0x3E) { if (Size < 32) { ++CounterInvalid; return; } Cat = TEXT("chaoscastle"); Score = DsReadLE32(P + 28); }
	else if (Head == 0x3F) { if (Size < 32) { ++CounterInvalid; return; } Cat = TEXT("devilsquare"); Score = DsReadLE32(P + 28); }
	else if (Head == 0x40) { if (Size < 32) { ++CounterInvalid; return; } Cat = TEXT("illusiontemple"); Score = DsReadLE32(P + 28); }
	else if (Head == 0x55) { if (Size < 40) { ++CounterInvalid; return; } Cat = TEXT("customarena"); Number = DsReadLE32(P + 28); Score = DsReadLE32(P + 32); Rank = DsReadLE32(P + 36); }
	else { ++CounterInvalid; return; }
	const FString Name = DsReadFixed(P + 17, 11);
	if (Name.IsEmpty()) { ++CounterInvalid; return; }
	TArray<FRankingEntry>& List = Rankings.FindOrAdd(Cat);
	FRankingEntry* Existing = nullptr;
	for (FRankingEntry& E : List)
	{
		if (Cat == TEXT("customarena"))
		{
			if (E.Name.Equals(Name, ESearchCase::IgnoreCase) && E.Number == Number) { Existing = &E; break; }
		}
		else if (E.Name.Equals(Name, ESearchCase::IgnoreCase)) { Existing = &E; break; }
	}
	if (Existing)
	{
		// original: UPDATE ... Score=Score+%d (Duel: WinScore/LoseScore cumulativos; CustomArena: sobrescreve score/rank)
		if (Cat == TEXT("duel")) { Existing->WinScore += Win; Existing->LoseScore += Lose; }
		else if (Cat == TEXT("customarena")) { Existing->Score = Score; Existing->Rank = Rank; }
		else { Existing->Score += Score; }
	}
	else
	{
		FRankingEntry E;
		E.Name = Name; E.Score = Score; E.WinScore = Win; E.LoseScore = Lose; E.Number = Number; E.Rank = Rank;
		List.Add(MoveTemp(E));
	}
	SaveStore();
	++CounterRankingSaves;
}

FString UAoaDataServerSubsystem::GetRankingsSummary(const FString& Category) const
{
	const FString Cat = Category.ToLower();
	FString Out = FString::Printf(TEXT("rankings=%d | "), Rankings.Num());
	for (const TPair<FString, TArray<FRankingEntry>>& Pair : Rankings)
	{
		if (!Cat.IsEmpty() && Pair.Key != Cat) { continue; }
		Out += FString::Printf(TEXT("%s(%d)["), *Pair.Key, Pair.Value.Num());
		for (const FRankingEntry& E : Pair.Value)
		{
			if (Pair.Key == TEXT("duel")) { Out += FString::Printf(TEXT(" %s w=%u l=%u;"), *E.Name, E.WinScore, E.LoseScore); }
			else if (Pair.Key == TEXT("customarena")) { Out += FString::Printf(TEXT(" %s n=%u s=%u r=%u;"), *E.Name, E.Number, E.Score, E.Rank); }
			else { Out += FString::Printf(TEXT(" %s s=%u;"), *E.Name, E.Score); }
		}
		Out += TEXT("] ");
	}
	return Out;
}

void UAoaDataServerSubsystem::HandleCastleSiege(FTcpClient& Client, const uint8* P, int32 Size)
{
	// Head 0x80 (PSBMSG_HEAD = 4 bytes): sub = P[3] | wMapSvrNum@4 (WORD) | ... campos alinhados a partir de 8
	if (Size < 8) { ++CounterInvalid; return; }
	const uint8 Sub = P[3];
	const int32 Group = DsReadLE16(P + 4);
	FCastleSiege& C = FindOrCreateCastle(Group);
	auto BeginResp = [](int32 Total, uint8 SubH) -> TArray<uint8>
	{
		TArray<uint8> R; R.SetNumZeroed(Total);
		R[0] = 0xC1; R[1] = static_cast<uint8>(Total & 0xFF); R[2] = 0x80; R[3] = SubH;
		return R;
	};
	auto PutLE64 = [](TArray<uint8>& D, int32 Off, int64 V) { DsPutLE32(D, Off, static_cast<uint32>(static_cast<uint64>(V) & 0xFFFFFFFFu)); DsPutLE32(D, Off + 4, static_cast<uint32>((static_cast<uint64>(V) >> 32) & 0xFFFFFFFFu)); };
	bool bMutated = false;
	switch (Sub)
	{
	case 0x00: // CSP_REQ_CASTLEDATA -> CSP_ANS_CASTLEDATA (size 56)
	{
		TArray<uint8> R = BeginResp(56, 0x00);
		DsPutLE32(R, 4, 1); // iResult
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE16(R, 10, C.StartYear); R[12] = C.StartMonth; R[13] = C.StartDay;
		DsPutLE16(R, 14, C.EndYear); R[16] = C.EndMonth; R[17] = C.EndDay;
		R[18] = C.bIsSiegeGuildList ? 1 : 0; R[19] = C.bIsSiegeEnded ? 1 : 0; R[20] = C.bIsCastleOccupied ? 1 : 0;
		DsWriteFixedN(R, 21, 8, C.OwnerGuild);
		PutLE64(R, 32, C.Money);
		DsPutLE32(R, 40, static_cast<uint32>(C.TaxRateChaos));
		DsPutLE32(R, 44, static_cast<uint32>(C.TaxRateStore));
		DsPutLE32(R, 48, static_cast<uint32>(C.TaxHuntZone));
		DsPutLE32(R, 52, static_cast<uint32>(C.FirstCreate));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x01: // OwnerGuildMaster (size 36)
	{
		const int32 Index = DsReadLE32(P + 8);
		TArray<uint8> R = BeginResp(36, 0x01);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsWriteFixedN(R, 16, 8, C.OwnerGuild);
		DsWriteFixed(R, 24, 10, C.OwnerGuildMaster);
		SendTo(Client.Socket, R);
		break;
	}
	case 0x03: // NPCBuy (req 44 -> resp 28)
	{
		if (Size < 44) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		FCastleNpc NewN;
		NewN.Number = static_cast<int32>(DsReadLE32(P + 12));
		NewN.Index = static_cast<int32>(DsReadLE32(P + 16));
		NewN.DfLevel = static_cast<int32>(DsReadLE32(P + 20));
		NewN.RgLevel = static_cast<int32>(DsReadLE32(P + 24));
		NewN.MaxHp = static_cast<int32>(DsReadLE32(P + 28));
		NewN.Hp = static_cast<int32>(DsReadLE32(P + 32));
		NewN.X = P[36]; NewN.Y = P[37]; NewN.Dir = P[38];
		const int32 BuyCost = static_cast<int32>(DsReadLE32(P + 40));
		bool bExists = false;
		for (const FCastleNpc& N : C.Npcs) { if (N.Number == NewN.Number && N.Index == NewN.Index) { bExists = true; break; } }
		// UE-CP-118: fiel ao DataServer original - o DB de NPCs nao debita tesouro nem valida dinheiro (ZEN/gems sao cobrados pelo GameServer)
		uint8 Res = 0;
		if (!bExists)
		{
			C.Npcs.Add(NewN);
			Res = 1; bMutated = true;
		}
		TArray<uint8> R = BeginResp(28, 0x03);
		DsPutLE32(R, 4, Res);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE32(R, 16, static_cast<uint32>(NewN.Number));
		DsPutLE32(R, 20, static_cast<uint32>(NewN.Index));
		DsPutLE32(R, 24, static_cast<uint32>(BuyCost));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x04: // NPCRepair (req 24 -> resp 36)
	{
		if (Size < 24) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const int32 Number = static_cast<int32>(DsReadLE32(P + 12));
		const int32 NpcIndex = static_cast<int32>(DsReadLE32(P + 16));
		const int32 RepairCost = static_cast<int32>(DsReadLE32(P + 20));
		FCastleNpc* Npc = nullptr;
		for (FCastleNpc& N : C.Npcs) { if (N.Number == Number && N.Index == NpcIndex) { Npc = &N; break; } }
		// UE-CP-118: DataServer original so restaura HP do NPC (custo pago pelo jogador no GameServer)
		uint8 Res = 0;
		if (Npc)
		{
			Npc->Hp = Npc->MaxHp;
			Res = 1; bMutated = true;
		}
		TArray<uint8> R = BeginResp(36, 0x04);
		DsPutLE32(R, 4, Res);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE32(R, 16, static_cast<uint32>(Number));
		DsPutLE32(R, 20, static_cast<uint32>(NpcIndex));
		DsPutLE32(R, 24, static_cast<uint32>(Npc ? Npc->MaxHp : 0));
		DsPutLE32(R, 28, static_cast<uint32>(Npc ? Npc->Hp : 0));
		DsPutLE32(R, 32, static_cast<uint32>(RepairCost));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x05: // NPCUpgrade (req 32 -> resp 36)
	{
		if (Size < 32) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const int32 Number = static_cast<int32>(DsReadLE32(P + 12));
		const int32 NpcIndex = static_cast<int32>(DsReadLE32(P + 16));
		const int32 UpType = static_cast<int32>(DsReadLE32(P + 20));
		const int32 UpValue = static_cast<int32>(DsReadLE32(P + 24));
		const int32 UpIndex = static_cast<int32>(DsReadLE32(P + 28));
		FCastleNpc* Npc = nullptr;
		for (FCastleNpc& N : C.Npcs) { if (N.Number == Number && N.Index == NpcIndex) { Npc = &N; break; } }
		// UE-CP-118: fiel ao DataServer original (WZ_CS_ReqNpcUpgrade) - grava o NOVO valor (nivel DF/RG ou MaxHp); GS cobra ZEN/gems
		uint8 Res = 0;
		if (Npc && UpValue > 0 && UpType >= 1 && UpType <= 3)
		{
			if (UpType == 1) { Npc->DfLevel = UpValue; }
			else if (UpType == 2) { Npc->RgLevel = UpValue; }
			else if (UpType == 3) { Npc->MaxHp = FMath::Max(1, UpValue); Npc->Hp = Npc->MaxHp; }
			Res = 1; bMutated = true;
		}
		TArray<uint8> R = BeginResp(36, 0x05);
		DsPutLE32(R, 4, Res);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE32(R, 16, static_cast<uint32>(Number));
		DsPutLE32(R, 20, static_cast<uint32>(NpcIndex));
		DsPutLE32(R, 24, static_cast<uint32>(UpType));
		DsPutLE32(R, 28, static_cast<uint32>(UpValue));
		DsPutLE32(R, 32, static_cast<uint32>(UpIndex));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x16: // NPCRemove (req 16 -> resp 20)
	{
		if (Size < 16) { ++CounterInvalid; return; }
		const int32 Number = static_cast<int32>(DsReadLE32(P + 8));
		const int32 NpcIndex = static_cast<int32>(DsReadLE32(P + 12));
		const int32 Before = C.Npcs.Num();
		C.Npcs.RemoveAll([Number, NpcIndex](const FCastleNpc& N) { return N.Number == Number && N.Index == NpcIndex; });
		const uint8 Res = C.Npcs.Num() < Before ? 1 : 0;
		if (Res) { bMutated = true; }
		TArray<uint8> R = BeginResp(20, 0x16);
		DsPutLE32(R, 4, Res);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Number));
		DsPutLE32(R, 16, static_cast<uint32>(NpcIndex));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x17: // CastleStateSync (req 32 -> broadcast CSP_ANS_CASTLESTATESYNC 32)
	{
		if (Size < 32) { ++CounterInvalid; return; }
		C.TaxRateChaos = static_cast<int32>(DsReadLE32(P + 12));
		C.TaxRateStore = static_cast<int32>(DsReadLE32(P + 16));
		C.TaxHuntZone = static_cast<int32>(DsReadLE32(P + 20));
		C.OwnerGuild = DsReadFixed(P + 24, 8);
		C.bIsCastleOccupied = !C.OwnerGuild.IsEmpty();
		bMutated = true;
		TArray<uint8> R = BeginResp(32, 0x17);
		DsPutLE16(R, 4, static_cast<uint16>(Group));
		DsPutLE32(R, 8, DsReadLE32(P + 8));
		DsPutLE32(R, 12, static_cast<uint32>(C.TaxRateChaos));
		DsPutLE32(R, 16, static_cast<uint32>(C.TaxRateStore));
		DsPutLE32(R, 20, static_cast<uint32>(C.TaxHuntZone));
		DsWriteFixedN(R, 24, 8, C.OwnerGuild);
		for (const FTcpClient& Cl : Clients)
		{
			if (Cl.bServerRegistered && Cl.Socket) { SendTo(Cl.Socket, R); }
		}
		if (!R.Num()) { SendTo(Client.Socket, R); }
		break;
	}
	case 0x18: // CastleTributeMoney (req 12 -> resp 12)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 Amount = static_cast<int32>(DsReadLE32(P + 8));
		uint8 Res = 0;
		if (Amount >= 0) { C.Money += Amount; Res = 1; bMutated = true; }
		TArray<uint8> R = BeginResp(12, 0x18);
		DsPutLE32(R, 4, Res);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x19: // ResetCastleTaxInfo
	{
		if (Size < 8) { ++CounterInvalid; return; }
		C.TaxRateChaos = 0; C.TaxRateStore = 0; C.TaxHuntZone = 0;
		bMutated = true;
		TArray<uint8> R = BeginResp(12, 0x19);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x1A: // ResetSiegeGuildInfo (limpa total guilds do siege)
	{
		if (Size < 8) { ++CounterInvalid; return; }
		C.TotalGuilds.Reset();
		bMutated = true;
		TArray<uint8> R = BeginResp(12, 0x1A);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x1B: // ResetRegSiegeInfo (limpa guild marks/giveup de registro)
	{
		if (Size < 8) { ++CounterInvalid; return; }
		C.GuildMarks.Reset();
		C.GuildGiveUp.Reset();
		bMutated = true;
		TArray<uint8> R = BeginResp(12, 0x1B);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x06: // TaxInfo -> CSP_ANS_TAXINFO (size 36)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		TArray<uint8> R = BeginResp(36, 0x06);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		PutLE64(R, 16, C.Money);
		DsPutLE32(R, 24, static_cast<uint32>(C.TaxRateChaos));
		DsPutLE32(R, 28, static_cast<uint32>(C.TaxRateStore));
		DsPutLE32(R, 32, static_cast<uint32>(C.TaxHuntZone));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x07: // TaxRateChange (req 20 -> resp 24)
	{
		if (Size < 20) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const int32 Kind = DsReadLE32(P + 12);
		const int32 Rate = FMath::Clamp(static_cast<int32>(DsReadLE32(P + 16)), 0, 100);
		uint8 Res = 0;
		if (Kind == 1) { C.TaxRateChaos = Rate; Res = 1; }
		else if (Kind == 2) { C.TaxRateStore = Rate; Res = 1; }
		else if (Kind == 3) { C.TaxHuntZone = Rate; Res = 1; }
		TArray<uint8> R = BeginResp(24, 0x07);
		DsPutLE32(R, 4, Res);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE32(R, 16, static_cast<uint32>(Kind));
		DsPutLE32(R, 20, static_cast<uint32>(Rate));
		SendTo(Client.Socket, R);
		if (Res) { bMutated = true; }
		break;
	}
	case 0x08: // CastleMoneyChange (req 16 -> resp 32)
	{
		if (Size < 16) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const int32 Changed = static_cast<int32>(DsReadLE32(P + 12));
		uint8 Res = 0;
		if (C.Money + Changed >= 0) { C.Money += Changed; Res = 1; bMutated = true; }
		TArray<uint8> R = BeginResp(32, 0x08);
		DsPutLE32(R, 4, Res);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE32(R, 16, static_cast<uint32>(Changed));
		PutLE64(R, 24, C.Money);
		SendTo(Client.Socket, R);
		break;
	}
	case 0x09: // SiegeDateChange (req 20 -> resp 24)
	{
		if (Size < 20) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		C.StartYear = DsReadLE16(P + 12); C.StartMonth = P[14]; C.StartDay = P[15];
		C.EndYear = DsReadLE16(P + 16); C.EndMonth = P[18]; C.EndDay = P[19];
		bMutated = true;
		TArray<uint8> R = BeginResp(24, 0x09);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE16(R, 16, C.StartYear); R[18] = C.StartMonth; R[19] = C.StartDay;
		DsPutLE16(R, 20, C.EndYear); R[22] = C.EndMonth; R[23] = C.EndDay;
		SendTo(Client.Socket, R);
		break;
	}
	case 0x0A: // GuildMarkRegInfo (req 24 -> resp 32)
	{
		if (Size < 20) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const FString Guild = DsReadFixed(P + 12, 8);
		const int32 Marks = C.GuildMarks.FindRef(Guild);
		const bool bGiveUp = C.GuildGiveUp.FindRef(Guild);
		TArray<uint8> R = BeginResp(32, 0x0A);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsWriteFixedN(R, 16, 8, Guild);
		DsPutLE32(R, 24, static_cast<uint32>(Marks));
		R[28] = bGiveUp ? 1 : 0;
		R[29] = 1; // btRegRank (1 = registrado)
		SendTo(Client.Socket, R);
		break;
	}
	case 0x0B: // SiegeEndedChange (req 12 -> resp 16)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 Ended = static_cast<int32>(DsReadLE32(P + 8));
		C.bIsSiegeEnded = Ended != 0;
		bMutated = true;
		TArray<uint8> R = BeginResp(16, 0x0B);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Ended));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x0C: // CastleOwnerChange (req 20 -> resp 24)
	{
		if (Size < 20) { ++CounterInvalid; return; }
		const int32 Occupied = static_cast<int32>(DsReadLE32(P + 8));
		const FString Guild = DsReadFixed(P + 12, 8);
		C.bIsCastleOccupied = Occupied != 0;
		C.OwnerGuild = C.bIsCastleOccupied ? Guild : FString();
		if (!C.bIsCastleOccupied) { C.OwnerGuildMaster.Empty(); }
		bMutated = true;
		TArray<uint8> R = BeginResp(24, 0x0C);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Occupied));
		DsWriteFixedN(R, 16, 8, C.OwnerGuild);
		SendTo(Client.Socket, R);
		break;
	}
	case 0x0D: // RegAttackGuild (req 20 -> resp 24)
	{
		if (Size < 20) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const FString Guild = DsReadFixed(P + 12, 8);
		TArray<uint8> R = BeginResp(24, 0x0D);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsWriteFixedN(R, 16, 8, Guild);
		SendTo(Client.Socket, R);
		break;
	}
	case 0x0E: // RestartCastleState (req 8 -> resp 12)
	{
		C.bIsSiegeEnded = false;
		C.bIsSiegeGuildList = false;
		bMutated = true;
		TArray<uint8> R = BeginResp(12, 0x0E);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x10: // GuildMarkRegMark (req 24 -> resp 32)
	{
		if (Size < 24) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const FString Guild = DsReadFixed(P + 12, 8);
		const int32 ItemPos = DsReadLE32(P + 20);
		int32& Marks = C.GuildMarks.FindOrAdd(Guild);
		if (ItemPos >= 0) { ++Marks; bMutated = true; }
		TArray<uint8> R = BeginResp(32, 0x10);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsWriteFixedN(R, 16, 8, Guild);
		DsPutLE32(R, 24, static_cast<uint32>(ItemPos));
		DsPutLE32(R, 28, static_cast<uint32>(Marks));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x11: // GuildMarkReset (req 20 -> resp 28)
	{
		if (Size < 20) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const FString Guild = DsReadFixed(P + 12, 8);
		C.GuildMarks.FindOrAdd(Guild) = 0;
		C.GuildGiveUp.FindOrAdd(Guild) = false;
		bMutated = true;
		TArray<uint8> R = BeginResp(28, 0x11);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsWriteFixedN(R, 16, 8, Guild);
		DsPutLE32(R, 24, 0);
		SendTo(Client.Socket, R);
		break;
	}
	case 0x12: // GuildSetGiveUp (req 24 -> resp 32)
	{
		if (Size < 24) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const FString Guild = DsReadFixed(P + 12, 8);
		const bool bGiveUp = DsReadLE32(P + 20) != 0;
		C.GuildGiveUp.FindOrAdd(Guild) = bGiveUp;
		bMutated = true;
		TArray<uint8> R = BeginResp(32, 0x12);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsWriteFixedN(R, 16, 8, Guild);
		DsPutLE32(R, 24, bGiveUp ? 1u : 0u);
		DsPutLE32(R, 28, static_cast<uint32>(C.GuildMarks.FindRef(Guild)));
		SendTo(Client.Socket, R);
		break;
	}
	default:
		++CounterInvalid;
		return;
	}
	++CounterCastleOps;
	if (bMutated) { SaveStore(); }
}

FString UAoaDataServerSubsystem::GetCastleSummary() const
{
	FString Out = FString::Printf(TEXT("castles=%d | "), Castles.Num());
	for (const FCastleSiege& C : Castles)
	{
		Out += FString::Printf(TEXT("[group=%d siege=%04d-%02d-%02d..%04d-%02d-%02d ended=%d occupied=%d owner=%s master=%s money=%lld tax=%d/%d/%d guildList=%d marks=%d] "),
			C.MapServerGroup, C.StartYear, C.StartMonth, C.StartDay, C.EndYear, C.EndMonth, C.EndDay,
			C.bIsSiegeEnded ? 1 : 0, C.bIsCastleOccupied ? 1 : 0, *C.OwnerGuild, *C.OwnerGuildMaster, C.Money,
			C.TaxRateChaos, C.TaxRateStore, C.TaxHuntZone, C.bIsSiegeGuildList ? 1 : 0, C.GuildMarks.Num());
	}
	return Out;
}

// ================================================================ UE-CP-086: Castle extra (0x81-0x88) + Guild

void UAoaDataServerSubsystem::HandleCastleExtra(FTcpClient& Client, const uint8* P, int32 Size, uint8 Head)
{
	auto BeginC2 = [](int32 Total, uint8 H) -> TArray<uint8>
	{
		TArray<uint8> R; R.SetNumZeroed(Total);
		R[0] = 0xC2; R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF); R[3] = H;
		return R;
	};
	auto PutLE64 = [](TArray<uint8>& D, int32 Off, int64 V) { DsPutLE32(D, Off, static_cast<uint32>(static_cast<uint64>(V) & 0xFFFFFFFFu)); DsPutLE32(D, Off + 4, static_cast<uint32>((static_cast<uint64>(V) >> 32) & 0xFFFFFFFFu)); };
	const int32 Group = Size >= 8 ? DsReadLE16(P + 4) : 0;
	FCastleSiege& C = FindOrCreateCastle(Group);
	bool bMutated = false;
	switch (Head)
	{
	case 0x81: // CSP_REQ_CSINITDATA -> CSP_ANS_CSINITDATA (64 B header + N*28 NPCs)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 N = FMath::Min(C.Npcs.Num(), 200);
		const int32 Total = 64 + N * 28;
		TArray<uint8> R = BeginC2(Total, 0x81);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE16(R, 10, C.StartYear); R[12] = C.StartMonth; R[13] = C.StartDay;
		DsPutLE16(R, 14, C.EndYear); R[16] = C.EndMonth; R[17] = C.EndDay;
		R[18] = C.bIsSiegeGuildList ? 1 : 0; R[19] = C.bIsSiegeEnded ? 1 : 0; R[20] = C.bIsCastleOccupied ? 1 : 0;
		DsWriteFixedN(R, 21, 8, C.OwnerGuild);
		PutLE64(R, 32, C.Money);
		DsPutLE32(R, 40, static_cast<uint32>(C.TaxRateChaos));
		DsPutLE32(R, 44, static_cast<uint32>(C.TaxRateStore));
		DsPutLE32(R, 48, static_cast<uint32>(C.TaxHuntZone));
		DsPutLE32(R, 52, static_cast<uint32>(C.FirstCreate));
		DsPutLE32(R, 56, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const FCastleNpc& Npc = C.Npcs[i];
			const int32 O = 64 + i * 28;
			DsPutLE32(R, O + 0, static_cast<uint32>(Npc.Number));
			DsPutLE32(R, O + 4, static_cast<uint32>(Npc.Index));
			DsPutLE32(R, O + 8, static_cast<uint32>(Npc.DfLevel));
			DsPutLE32(R, O + 12, static_cast<uint32>(Npc.RgLevel));
			DsPutLE32(R, O + 16, static_cast<uint32>(Npc.MaxHp));
			DsPutLE32(R, O + 20, static_cast<uint32>(Npc.Hp));
			R[O + 24] = Npc.X; R[O + 25] = Npc.Y; R[O + 26] = Npc.Dir;
		}
		SendTo(Client.Socket, R);
		break;
	}
	case 0x82: // CSP_REQ_NPCDATA -> CSP_ANS_NPCDATA (20 B + N*28)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		const int32 N = FMath::Min(C.Npcs.Num(), 200);
		const int32 Total = 20 + N * 28;
		TArray<uint8> R = BeginC2(Total, 0x82);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE32(R, 16, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const FCastleNpc& Npc = C.Npcs[i];
			const int32 O = 20 + i * 28;
			DsPutLE32(R, O + 0, static_cast<uint32>(Npc.Number));
			DsPutLE32(R, O + 4, static_cast<uint32>(Npc.Index));
			DsPutLE32(R, O + 8, static_cast<uint32>(Npc.DfLevel));
			DsPutLE32(R, O + 12, static_cast<uint32>(Npc.RgLevel));
			DsPutLE32(R, O + 16, static_cast<uint32>(Npc.MaxHp));
			DsPutLE32(R, O + 20, static_cast<uint32>(Npc.Hp));
			R[O + 24] = Npc.X; R[O + 25] = Npc.Y; R[O + 26] = Npc.Dir;
		}
		SendTo(Client.Socket, R);
		break;
	}
	case 0x83: // CSP_REQ_ALLGUILDREGINFO -> CSP_ANS_ALLGUILDREGINFO (20 B + N*16)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE32(P + 8);
		struct FRow { FString Name; int32 Marks; bool bGiveUp; };
		TArray<FRow> Rows;
		for (const TPair<FString, int32>& Pair : C.GuildMarks) { Rows.Add({ Pair.Key, Pair.Value, C.GuildGiveUp.FindRef(Pair.Key) }); }
		Rows.Sort([](const FRow& A, const FRow& B) { if (A.Marks != B.Marks) { return A.Marks > B.Marks; } return A.Name < B.Name; });
		const int32 N = FMath::Min(Rows.Num(), 100);
		const int32 Total = 20 + N * 16;
		TArray<uint8> R = BeginC2(Total, 0x83);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(Index));
		DsPutLE32(R, 16, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const int32 O = 20 + i * 16;
			DsWriteFixedN(R, O, 8, Rows[i].Name);
			DsPutLE32(R, O + 8, static_cast<uint32>(Rows[i].Marks));
			R[O + 12] = Rows[i].bGiveUp ? 1 : 0;
			R[O + 13] = static_cast<uint8>(FMath::Clamp(i + 1, 0, 255));
		}
		SendTo(Client.Socket, R);
		break;
	}
	case 0x84: // CSP_REQ_NPCSAVEDATA (C2, body@12 N*28) -> CSP_ANS_NPCSAVEDATA (C1 12)
	case 0x89: // CSP_REQ_NPCUPDATEDATA (C2, mesmo layout) -> CSP_ANS_NPCSAVEDATA (C1 12)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 Count = static_cast<int32>(DsReadLE32(P + 8));
		if (Count < 0 || Size < 12 + Count * 28) { ++CounterInvalid; return; }
		C.Npcs.Reset();
		for (int32 i = 0; i < Count && i < 200; ++i)
		{
			const int32 O = 12 + i * 28;
			FCastleNpc Npc;
			Npc.Number = static_cast<int32>(DsReadLE32(P + O + 0));
			Npc.Index = static_cast<int32>(DsReadLE32(P + O + 4));
			Npc.DfLevel = static_cast<int32>(DsReadLE32(P + O + 8));
			Npc.RgLevel = static_cast<int32>(DsReadLE32(P + O + 12));
			Npc.MaxHp = static_cast<int32>(DsReadLE32(P + O + 16));
			Npc.Hp = static_cast<int32>(DsReadLE32(P + O + 20));
			Npc.X = P[O + 24]; Npc.Y = P[O + 25]; Npc.Dir = P[O + 26];
			C.Npcs.Add(Npc);
		}
		bMutated = true;
		TArray<uint8> R; R.SetNumZeroed(12);
		R[0] = 0xC1; R[1] = 12; R[2] = Head;
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x85: // CSP_REQ_CALCREGGUILDLIST -> CSP_ANS_CALCREGGUILDLIST (16 B + N*24)
	{
		if (Size < 8) { ++CounterInvalid; return; }
		struct FRow { FString Name; int32 Marks; int32 Members; int32 MasterLevel; };
		TArray<FRow> Rows;
		for (const TPair<FString, int32>& Pair : C.GuildMarks)
		{
			FRow Row; Row.Name = Pair.Key; Row.Marks = Pair.Value; Row.Members = 0; Row.MasterLevel = 0;
			for (const FAoaGuildRecordWire& G : Guilds)
			{
				if (!G.GuildName.Equals(Pair.Key, ESearchCase::IgnoreCase)) { continue; }
				Row.Members = G.Members.Num();
				for (const FAoaGuildMemberWire& M : G.Members) { if (M.Name.Equals(G.Master, ESearchCase::IgnoreCase)) { Row.MasterLevel = M.Level; break; } }
				break;
			}
			Rows.Add(Row);
		}
		Rows.Sort([](const FRow& A, const FRow& B) { if (A.Marks != B.Marks) { return A.Marks > B.Marks; } return A.Name < B.Name; });
		const int32 N = FMath::Min(Rows.Num(), 100);
		const int32 Total = 16 + N * 24;
		TArray<uint8> R = BeginC2(Total, 0x85);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const int32 O = 16 + i * 24;
			DsWriteFixedN(R, O, 8, Rows[i].Name);
			DsPutLE32(R, O + 8, static_cast<uint32>(Rows[i].Marks));
			DsPutLE32(R, O + 12, static_cast<uint32>(Rows[i].Members));
			DsPutLE32(R, O + 16, static_cast<uint32>(Rows[i].MasterLevel));
			DsPutLE32(R, O + 20, static_cast<uint32>(i + 1));
		}
		SendTo(Client.Socket, R);
		break;
	}
	case 0x86: // CSP_REQ_CSGUILDUNIONINFO (body@12 N*12) -> CSP_ANS_CSGUILDUNIONINFO (16 B + N*12)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 ReqCount = static_cast<int32>(DsReadLE32(P + 8));
		if (ReqCount < 0 || Size < 12 + ReqCount * 12) { ++CounterInvalid; return; }
		TArray<TPair<FString, int32>> OutPairs;
		for (int32 i = 0; i < ReqCount && i < 100; ++i)
		{
			const int32 O = 12 + i * 12;
			const FString GName = DsReadFixed(P + O, 8);
			const int32 GId = static_cast<int32>(DsReadLE32(P + O + 8));
			bool bFound = false;
			for (const FCastleTotalGuild& TG : C.TotalGuilds)
			{
				if (TG.Name.Equals(GName, ESearchCase::IgnoreCase))
				{
					OutPairs.Add({ TG.Name, TG.CsGuildID });
					bFound = true;
					break;
				}
			}
			if (!bFound) { OutPairs.Add({ GName, GId }); }
		}
		const int32 N = OutPairs.Num();
		const int32 Total = 16 + N * 12;
		TArray<uint8> R = BeginC2(Total, 0x86);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const int32 O = 16 + i * 12;
			DsWriteFixedN(R, O, 8, OutPairs[i].Key);
			DsPutLE32(R, O + 8, static_cast<uint32>(OutPairs[i].Value));
		}
		SendTo(Client.Socket, R);
		break;
	}
	case 0x87: // CSP_REQ_CSSAVETOTALGUILDINFO (body@12 N*20) -> CSP_ANS_CSSAVETOTALGUILDINFO (C1 12)
	{
		if (Size < 12) { ++CounterInvalid; return; }
		const int32 Count = static_cast<int32>(DsReadLE32(P + 8));
		if (Count < 0 || Size < 12 + Count * 20) { ++CounterInvalid; return; }
		C.TotalGuilds.Reset();
		for (int32 i = 0; i < Count && i < 100; ++i)
		{
			const int32 O = 12 + i * 20;
			FCastleTotalGuild G;
			G.Name = DsReadFixed(P + O, 8);
			G.CsGuildID = static_cast<int32>(DsReadLE32(P + O + 8));
			G.Involved = static_cast<int32>(DsReadLE32(P + O + 12));
			G.Score = static_cast<int32>(DsReadLE32(P + O + 16));
			C.TotalGuilds.Add(MoveTemp(G));
		}
		bMutated = true;
		TArray<uint8> R; R.SetNumZeroed(12);
		R[0] = 0xC1; R[1] = 12; R[2] = 0x87;
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		SendTo(Client.Socket, R);
		break;
	}
	case 0x88: // CSP_REQ_CSLOADTOTALGUILDINFO -> CSP_ANS_CSLOADTOTALGUILDINFO (16 B + N*20)
	{
		if (Size < 8) { ++CounterInvalid; return; }
		const int32 N = FMath::Min(C.TotalGuilds.Num(), 100);
		const int32 Total = 16 + N * 20;
		TArray<uint8> R = BeginC2(Total, 0x88);
		DsPutLE32(R, 4, 1);
		DsPutLE16(R, 8, static_cast<uint16>(Group));
		DsPutLE32(R, 12, static_cast<uint32>(N));
		for (int32 i = 0; i < N; ++i)
		{
			const FCastleTotalGuild& G = C.TotalGuilds[i];
			const int32 O = 16 + i * 20;
			DsWriteFixedN(R, O, 8, G.Name);
			DsPutLE32(R, O + 8, static_cast<uint32>(G.CsGuildID));
			DsPutLE32(R, O + 12, static_cast<uint32>(G.Involved));
			DsPutLE32(R, O + 16, static_cast<uint32>(G.Score));
		}
		SendTo(Client.Socket, R);
		break;
	}
	default:
		++CounterInvalid;
		return;
	}
	++CounterCastleExtras;
	if (bMutated) { SaveStore(); }
}

void UAoaDataServerSubsystem::HandleGuildGet(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < AoaGuildWire::GetRequestSize) { ++CounterInvalid; return; }
	const int32 Index = DsReadLE16(P + 4);
	const FString AccountName = DsReadFixed(P + 6, 11);
	const FString Name = AoaGuildWire::ReadFixed(P + 17, 16);
	const FAoaGuildRecordWire* Found = nullptr;
	for (const FAoaGuildRecordWire& G : Guilds)
	{
		if (G.GuildName.Equals(Name, ESearchCase::IgnoreCase)) { Found = &G; break; }
		for (const FAoaGuildMemberWire& M : G.Members)
		{
			if (M.Name.Equals(Name, ESearchCase::IgnoreCase)) { Found = &G; break; }
		}
		if (Found) { break; }
	}
	TArray<uint8> R;
	AoaGuildWire::EncodeGetResponse(R, Index, AccountName, Name, Found ? 1 : 0, Found);
	SendTo(Client.Socket, R);
	++CounterGuildGets;
}

void UAoaDataServerSubsystem::HandleGuildSave(FTcpClient& Client, const uint8* P, int32 Size)
{
	if (Size < AoaGuildWire::RecordTotal) { ++CounterInvalid; return; }
	FAoaGuildRecordWire Rec;
	int32 Index = 0; FString AccountName, Name; uint8 Result = 0;
	if (!AoaGuildWire::DecodeRecord(P, Size, AoaGuildWire::RecordOffset, Rec, &Index, &AccountName, &Name, &Result)) { ++CounterInvalid; return; }
	for (FAoaGuildMemberWire& M : Rec.Members) { M.Level = FMath::Max(1, M.Level); M.Rank = FMath::Clamp(M.Rank, 0, 2); }
	if (Rec.Master.IsEmpty() && Rec.Members.Num() > 0)
	{
		for (const FAoaGuildMemberWire& M : Rec.Members) { if (M.Rank == 2) { Rec.Master = M.Name; break; } }
		if (Rec.Master.IsEmpty()) { Rec.Master = Rec.Members[0].Name; }
	}
	bool bOk = true;
	if (Rec.GuildName.IsEmpty() || Rec.Members.Num() == 0)
	{
		// exclusao (guilda vazia ou nome vazio): remove por nome se informado
		if (!Rec.GuildName.IsEmpty())
		{
			Guilds.RemoveAll([&Rec](const FAoaGuildRecordWire& G) { return G.GuildName.Equals(Rec.GuildName, ESearchCase::IgnoreCase); });
		}
	}
	else
	{
		if (Rec.Members.Num() > AoaGuildWire::MaxMembers) { Rec.Members.SetNum(AoaGuildWire::MaxMembers); }
		bool bUpdated = false;
		for (FAoaGuildRecordWire& G : Guilds)
		{
			if (G.GuildName.Equals(Rec.GuildName, ESearchCase::IgnoreCase)) { G = Rec; bUpdated = true; break; }
		}
		if (!bUpdated) { Guilds.Add(Rec); }
	}
	SaveStore();
	++CounterGuildSaves;
	TArray<uint8> R;
	AoaGuildWire::EncodeSaveResponse(R, Index, AccountName, Name, bOk ? 1 : 0);
	SendTo(Client.Socket, R);
}

void UAoaDataServerSubsystem::HandleNpcTalk(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub)
{
	// UE-CP-096: C1 0E: 00 Leo helper get / 01 Santa get (C1 0E 00/01 29 B: index@4, account[11]@6, name[11]@17, status@28)
	//           30 Leo save / 31 Santa save (mesmo layout, sem resposta) -- original CNpcTalk (DataServer NpcTalk.cpp)
	if (Sub == 0x00 || Sub == 0x01)
	{
		if (Size < 28) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Name = DsReadFixed(P + 17, 11);
		TArray<FNpcEventState>& States = (Sub == 0x00) ? NpcLeoStates : NpcSantaStates;
		FNpcEventState* Found = States.FindByPredicate([&Name](const FNpcEventState& S) { return S.Name.Equals(Name, ESearchCase::IgnoreCase); });
		if (!Found)
		{
			FNpcEventState N; N.Name = Name; N.Status = 0; States.Add(N);
			Found = &States.Last();
			SaveStore();
		}
		TArray<uint8> R; R.SetNumZeroed(29);
		R[0] = 0xC1; R[1] = 29; R[2] = 0x0E; R[3] = Sub;
		R[4] = static_cast<uint8>(Index & 0xFF); R[5] = static_cast<uint8>((Index >> 8) & 0xFF);
		DsWriteFixedN(R, 6, 11, Account);
		DsWriteFixedN(R, 17, 11, Name);
		R[28] = Found->Status;
		SendTo(Client.Socket, R);
		++CounterNpcTalkGets;
		return;
	}
	if (Sub == 0x30 || Sub == 0x31)
	{
		if (Size < 29) { ++CounterInvalid; return; }
		const FString Name = DsReadFixed(P + 17, 11);
		const uint8 StateValue = P[28];
		TArray<FNpcEventState>& States = (Sub == 0x30) ? NpcLeoStates : NpcSantaStates;
		FNpcEventState* Found = States.FindByPredicate([&Name](const FNpcEventState& S) { return S.Name.Equals(Name, ESearchCase::IgnoreCase); });
		if (Found) { Found->Status = StateValue; }
		else { FNpcEventState N; N.Name = Name; N.Status = StateValue; States.Add(N); }
		SaveStore();
		++CounterNpcTalkSaves;
		return;
	}
	++CounterInvalid;
}

int32 UAoaDataServerSubsystem::FindGensMember(const FString& Name) const
{
	for (int32 i = 0; i < GensMembers.Num(); ++i) { if (GensMembers[i].Name.Equals(Name, ESearchCase::IgnoreCase)) { return i; } }
	return INDEX_NONE;
}

int32 UAoaDataServerSubsystem::ComputeGensRank(const FString& Name, int32 Family) const
{
	const int32 SelfIdx = FindGensMember(Name);
	if (SelfIdx == INDEX_NONE) { return 0; }
	const FGensMember& Me = GensMembers[SelfIdx];
	const int32 Fam = (Family > 0) ? Family : Me.Family;
	if (Me.Family != Fam) { return 0; }
	int32 Rank = 1;
	for (const FGensMember& M : GensMembers)
	{
		if (M.Family != Fam || M.Name.Equals(Me.Name, ESearchCase::IgnoreCase)) { continue; }
		if (M.Contribution > Me.Contribution) { ++Rank; }
		else if (M.Contribution == Me.Contribution && M.Name.Compare(Me.Name, ESearchCase::IgnoreCase) < 0) { ++Rank; }
	}
	return Rank;
}

void UAoaDataServerSubsystem::SendGensCreateBroadcast(int32 Family, int32 RankStart, int32 RankFinal)
{
	// C1 10 11 70 (SDHP_GENS_SYSTEM_CREATE_SEND): GensFamily@4, GensRankStart@8, GensRankFinal@12
	TArray<uint8> R; R.SetNumZeroed(16);
	R[0] = 0xC1; R[1] = 16; R[2] = 0x11; R[3] = 0x70;
	DsPutLE32(R, 4, static_cast<uint32>(Family));
	DsPutLE32(R, 8, static_cast<uint32>(RankStart));
	DsPutLE32(R, 12, static_cast<uint32>(RankFinal));
	for (FTcpClient& C : Clients)
	{
		if (C.bServerRegistered) { SendTo(C.Socket, R); }
	}
	++CounterGensBroadcasts;
}

void UAoaDataServerSubsystem::HandleGens(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub)
{
	// UE-CP-096: protocolo Gens do DataServer original (0x11): 00 insert, 01 delete, 02 member, 03 update, 04 reward, 30 reward save, 70 create broadcast
	auto SendState = [this, &Client](uint8 RespSub, int32 Index, const FString& Account, const FString& Name, uint8 Result, uint8 Family, int32 Rank, int32 Contribution)
	{
		TArray<uint8> R; R.SetNumZeroed(38);
		R[0] = 0xC1; R[1] = 38; R[2] = 0x11; R[3] = RespSub;
		R[4] = static_cast<uint8>(Index & 0xFF); R[5] = static_cast<uint8>((Index >> 8) & 0xFF);
		DsWriteFixedN(R, 6, 11, Account);
		DsWriteFixedN(R, 17, 11, Name);
		R[28] = Result; R[29] = Family;
		DsPutLE32(R, 30, static_cast<uint32>(FMath::Max(0, Rank)));
		DsPutLE32(R, 34, static_cast<uint32>(FMath::Max(0, Contribution)));
		SendTo(Client.Socket, R);
	};
	if (Sub == 0x00)
	{
		if (Size < 29) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Name = DsReadFixed(P + 17, 11);
		const uint8 Family = P[28];
		++CounterGensInserts;
		if (Name.IsEmpty() || (Family != 1 && Family != 2) || FindGensMember(Name) != INDEX_NONE)
		{
			SendState(0x00, Index, Account, Name, 1, 0, 0, 0);
			return;
		}
		FGensMember M; M.Name = Name; M.Family = Family; M.Contribution = 0;
		GensMembers.Add(MoveTemp(M));
		SaveStore();
		SendState(0x00, Index, Account, Name, 0, Family, ComputeGensRank(Name, Family), 0);
		return;
	}
	if (Sub == 0x01)
	{
		if (Size < 33) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Name = DsReadFixed(P + 17, 11);
		const uint8 Family = P[28];
		const int32 OldRank = static_cast<int32>(DsReadLE32(P + 29));
		const int32 Idx = FindGensMember(Name);
		uint8 Result = 1;
		if (Idx != INDEX_NONE) { GensMembers.RemoveAt(Idx); Result = 0; SaveStore(); }
		TArray<uint8> R; R.SetNumZeroed(29);
		R[0] = 0xC1; R[1] = 29; R[2] = 0x11; R[3] = 0x01;
		R[4] = static_cast<uint8>(Index & 0xFF); R[5] = static_cast<uint8>((Index >> 8) & 0xFF);
		DsWriteFixedN(R, 6, 11, Account);
		DsWriteFixedN(R, 17, 11, Name);
		R[28] = Result;
		SendTo(Client.Socket, R);
		++CounterGensDeletes;
		if (Result == 0)
		{
			// original: DGGensSystemCreateSend(Family, GensRank+1, 0xFFFFFFFF)
			const int32 Fam = (Family != 0) ? static_cast<int32>(Family) : 1;
			SendGensCreateBroadcast(Fam, OldRank + 1, static_cast<int32>(0xFFFFFFFFu));
		}
		return;
	}
	if (Sub == 0x02)
	{
		if (Size < 28) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Name = DsReadFixed(P + 17, 11);
		const int32 Idx = FindGensMember(Name);
		++CounterGensGets;
		if (Idx == INDEX_NONE) { SendState(0x02, Index, Account, Name, 1, 0, 0, 0); return; }
		const FGensMember& M = GensMembers[Idx];
		SendState(0x02, Index, Account, Name, 0, static_cast<uint8>(M.Family), ComputeGensRank(Name, M.Family), M.Contribution);
		return;
	}
	if (Sub == 0x03)
	{
		if (Size < 37) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Name = DsReadFixed(P + 17, 11);
		const uint8 Family = P[28];
		const int32 OldRank = static_cast<int32>(DsReadLE32(P + 29));
		const int32 Contribution = static_cast<int32>(DsReadLE32(P + 33));
		++CounterGensUpdates;
		const int32 Idx = FindGensMember(Name);
		if (Idx == INDEX_NONE) { SendState(0x03, Index, Account, Name, 1, 0, 0, 0); return; }
		GensMembers[Idx].Contribution = FMath::Max(0, Contribution);
		SaveStore();
		const int32 NewRank = ComputeGensRank(Name, GensMembers[Idx].Family);
		if (NewRank == OldRank)
		{
			SendState(0x03, Index, Account, Name, 0, static_cast<uint8>(GensMembers[Idx].Family), NewRank, GensMembers[Idx].Contribution);
			return;
		}
		// original: sem resposta 0x11:03 quando o rank muda; broadcast 0x11:70 com a faixa alterada
		if (NewRank < OldRank) { SendGensCreateBroadcast(GensMembers[Idx].Family, NewRank, OldRank); }
		else { SendGensCreateBroadcast(GensMembers[Idx].Family, NewRank, NewRank); }
		return;
	}
	if (Sub == 0x04)
	{
		if (Size < 29) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Name = DsReadFixed(P + 17, 11);
		const uint8 Family = P[28];
		++CounterGensRewards;
		const FGensReward* Found = GensRewards.FindByPredicate([&Name](const FGensReward& Rw) { return Rw.Name.Equals(Name, ESearchCase::IgnoreCase); });
		if (!Found) { SendState(0x04, Index, Account, Name, 1, 0, 0, 0); return; }
		TArray<uint8> R; R.SetNumZeroed(38);
		R[0] = 0xC1; R[1] = 38; R[2] = 0x11; R[3] = 0x04;
		R[4] = static_cast<uint8>(Index & 0xFF); R[5] = static_cast<uint8>((Index >> 8) & 0xFF);
		DsWriteFixedN(R, 6, 11, Account);
		DsWriteFixedN(R, 17, 11, Name);
		R[28] = 0; R[29] = Family;
		DsPutLE32(R, 30, static_cast<uint32>(FMath::Max(0, Found->Rank)));
		DsPutLE32(R, 34, static_cast<uint32>(FMath::Max(0, Found->Status)));
		SendTo(Client.Socket, R);
		return;
	}
	if (Sub == 0x30)
	{
		if (Size < 37) { ++CounterInvalid; return; }
		const FString Name = DsReadFixed(P + 17, 11);
		const uint8 Family = P[28];
		const int32 Rank = static_cast<int32>(DsReadLE32(P + 29));
		const int32 RewardState = static_cast<int32>(DsReadLE32(P + 33));
		FGensReward* Found = GensRewards.FindByPredicate([&Name](const FGensReward& Rw) { return Rw.Name.Equals(Name, ESearchCase::IgnoreCase); });
		if (Found) { Found->Family = Family; Found->Rank = Rank; Found->Status = RewardState; }
		else { FGensReward Rw; Rw.Name = Name; Rw.Family = Family; Rw.Rank = Rank; Rw.Status = RewardState; GensRewards.Add(Rw); }
		SaveStore();
		++CounterGensRewardSaves;
		return;
	}
	++CounterInvalid;
}

static FString AoaMarkHex(const TArray<uint8>& Mark)
{
	FString Out;
	Out.Reserve(64);
	for (int32 i = 0; i < 32; ++i)
	{
		const uint8 B = (i < Mark.Num()) ? Mark[i] : 0;
		Out += FString::Printf(TEXT("%02x"), static_cast<int32>(B));
	}
	return Out;
}

FString UAoaDataServerSubsystem::GetGuildsSummary() const
{
	FString Out = FString::Printf(TEXT("guilds=%d | "), Guilds.Num());
	for (const FAoaGuildRecordWire& G : Guilds)
	{
		FString Names;
		for (const FAoaGuildMemberWire& M : G.Members)
		{
			Names += (Names.IsEmpty() ? FString() : TEXT(",")) + FString::Printf(TEXT("%s:%d:r%d"), *M.Name, M.Level, M.Rank);
		}
		Out += FString::Printf(TEXT("[guild=%s master=%s members=%d score=%d notice=%s type=%d number=%d union=%s rival=%s war=%d/%d warScore=%d mark=%s list=%s] "),
			*G.GuildName, *G.Master, G.Members.Num(), G.Score, *G.Notice, G.GuildType, G.GuildNumber, *G.UnionGuild, *G.RivalGuild, G.WarState, G.WarType, G.WarScore, *AoaMarkHex(G.Mark), *Names);
	}
	return Out;
}

FString UAoaDataServerSubsystem::GetGuildSummary(const FString& NameOrGuild) const
{
	for (const FAoaGuildRecordWire& G : Guilds)
	{
		bool bMatch = G.GuildName.Equals(NameOrGuild, ESearchCase::IgnoreCase);
		if (!bMatch) { for (const FAoaGuildMemberWire& M : G.Members) { if (M.Name.Equals(NameOrGuild, ESearchCase::IgnoreCase)) { bMatch = true; break; } } }
		if (!bMatch) { continue; }
		FString Names;
		for (const FAoaGuildMemberWire& M : G.Members) { Names += (Names.IsEmpty() ? FString() : TEXT(", ")) + FString::Printf(TEXT("%s(Nv%d rank=%d %s)"), *M.Name, M.Level, M.Rank, M.bOnline ? TEXT("on") : TEXT("off")); }
		return FString::Printf(TEXT("guild=%s master=%s score=%d notice=%s type=%d number=%d union=%s unionId=%d rival=%s rivalId=%d war=%d/%d warScore=%d mark=%s members=%d | %s"),
			*G.GuildName, *G.Master, G.Score, *G.Notice, G.GuildType, G.GuildNumber, *G.UnionGuild, G.UnionId, *G.RivalGuild, G.RivalId, G.WarState, G.WarType, G.WarScore, *AoaMarkHex(G.Mark), G.Members.Num(), *Names);
	}
	return FString::Printf(TEXT("guild=0 (%s nao encontrado)"), *NameOrGuild);
}

void UAoaDataServerSubsystem::HandleMasterSkillTree(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub)
{
	// UE-CP-100: original DataServer MasterSkillTree.cpp (0x0D)
	//   get  C1:0D:00 (28 B): index@4, account[11]@6, name[11]@17 -> resposta C2:0D:00 (405 B)
	//   save C2:0D:30 (405 B): index@5, account@7, name@18, MasterLevel@29, MasterPoint@33, MasterExperience@37, MasterSkill[120][3]@45 (sem resposta)
	if (Sub == 0x00)
	{
		if (Size < 28) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Name = DsReadFixed(P + 17, 11);
		const FMasterSkillTreeData* Rec = FindMasterTree(Name);
		TArray<uint8> R; R.SetNumZeroed(405);
		R[0] = 0xC2; R[1] = 0x01; R[2] = 0x95; // 405 bytes
		R[3] = 0x0D; R[4] = 0x00;
		DsPutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 7, 11, Account);
		DsWriteFixedN(R, 18, 11, Name);
		DsPutLE32(R, 29, static_cast<uint32>(Rec ? FMath::Max(0, Rec->MasterLevel) : 0));
		DsPutLE32(R, 33, static_cast<uint32>(Rec ? FMath::Max(0, Rec->MasterPoint) : 0));
		DsPutLE64(R, 37, static_cast<uint64>(Rec ? FMath::Max<int64>(0, Rec->MasterExperience) : 0));
		if (Rec && Rec->Skills.Num() == 120 * 3) { FMemory::Memcpy(R.GetData() + 45, Rec->Skills.GetData(), 120 * 3); }
		else { FMemory::Memset(R.GetData() + 45, 0xFF, 120 * 3); }
		SendTo(Client.Socket, R);
		++CounterMasterGets;
		return;
	}
	if (Sub == 0x30)
	{
		if (Size < 405) { ++CounterInvalid; return; }
		const FString Name = DsReadFixed(P + 18, 11);
		if (Name.IsEmpty()) { ++CounterInvalid; return; }
		FMasterSkillTreeData* Rec = FindMasterTree(Name);
		if (!Rec)
		{
			FMasterSkillTreeData N; N.Name = Name;
			Rec = &MasterTrees[MasterTrees.Add(MoveTemp(N))];
		}
		Rec->MasterLevel = static_cast<int32>(DsReadLE32(P + 29));
		Rec->MasterPoint = static_cast<int32>(DsReadLE32(P + 33));
		Rec->MasterExperience = static_cast<int64>(DsReadLE64(P + 37));
		Rec->Skills.SetNumUninitialized(120 * 3);
		FMemory::Memcpy(Rec->Skills.GetData(), P + 45, 120 * 3);
		SaveStore();
		++CounterMasterSaves;
		return;
	}
	++CounterInvalid;
}

int32 UAoaDataServerSubsystem::AllocCashItemCode()
{
	if (NextCashItemCode <= 0) { NextCashItemCode = 1; }
	return NextCashItemCode++;
}

FString UAoaDataServerSubsystem::FindAccountByCharacterName(const FString& CharName) const
{
	for (const FDataAccount& A : Accounts)
	{
		for (const FDataCharacter& C : A.Characters)
		{
			if (C.Name.Equals(CharName, ESearchCase::IgnoreCase)) { return A.Account; }
		}
	}
	return FString();
}

UAoaDataServerSubsystem::FCashShopItemData* UAoaDataServerSubsystem::FindCashItemByBaseCode(int32 BaseItemCode)
{
	for (FCashShopAccountData& Acc : CashAccounts)
	{
		for (FCashShopItemData& It : Acc.Items) { if (It.BaseItemCode == BaseItemCode) { return &It; } }
	}
	return nullptr;
}

const UAoaDataServerSubsystem::FCashShopItemData* UAoaDataServerSubsystem::FindCashItemByBaseCode(int32 BaseItemCode) const
{
	for (const FCashShopAccountData& Acc : CashAccounts)
	{
		for (const FCashShopItemData& It : Acc.Items) { if (It.BaseItemCode == BaseItemCode) { return &It; } }
	}
	return nullptr;
}

int32 UAoaDataServerSubsystem::CountCashItems(const FString& Account, int32 InventoryType) const
{
	const FCashShopAccountData* Acc = FindCashAccount(Account);
	if (!Acc) { return 0; }
	int32 Count = 0;
	for (const FCashShopItemData& It : Acc->Items) { if (It.InventoryType == InventoryType) { ++Count; } }
	return Count;
}

void UAoaDataServerSubsystem::HandleCashShop(FTcpClient& Client, const uint8* P, int32 Size, uint8 Sub)
{
	// UE-CP-100/114: original DataServer CashShop.cpp (0x18): CashShopData (pontos) e CashShopInventory (itens) e CashShopPeriodicItem
	//   00 get pontos (C1 17 18 00: index@4, account@6) -> C1 30 18 00 (index@4, account@6, result@17, WCoinC@18, WCoinP@22, GoblinPoint@26)
	//   01 item buy   (C1 24 18 01: index@4, account@6, PackageMainIndex@17, Category@21, ProductMainIndex@25, ItemIndex@29, CoinIndex@31, MileageFlag@35)
	//        -> C1 35 18 01 (index@4, account@6, result@17, PackageMainIndex@18, Category@22, ProductMainIndex@26, ItemIndex@30, CoinIndex@32, MileageFlag@36, WCoinC@37, WCoinP@41, GoblinPoint@45, ItemCount@49)
	//   02 item gif   (C2 18 02, 252 B) -> C2 18 02 (280 B: ... GiftAccount@253, WCoinC@264, WCoinP@268, GoblinPoint@272, ItemCount@276)
	//   03 item num   (C1 16 18 03: index@4, account@6, InventoryPage@17, InventoryType@21) -> C2 18 03 (2192 B: result@18, InventoryPage@19, InventoryType@23, ItemCount@24, PageCount@28, ProductInfo[9]@32 240 B cada)
	//   04 item use   (C1 1C 18 04: index@4, account@6, BaseItemCode@17, MainItemCode@21, ItemIndex@25, ProductType@27) -> C2 18 04 (270 B: result@18, BaseItemCode@19, MainItemCode@23, ItemIndex@27, ProductType@29, ProductInfo@30)
	//   05 periodic   (C2 18 05: count@18, {slot u8, serial u32}@19) -> C2 18 05 (count@18, {slot u8, serial u32, time u32}@19)
	//   06 recv point (C1 1D 18 06: CallbackFunc@17, CallbackArg1@21, CallbackArg2@25) -> C1 29 18 06 (... WCoinC@29, WCoinP@33, GoblinPoint@37)
	//   30 add pontos / 31 sub pontos (C1 40 18 30/31: index@4, account@6, GiftAccount@17, WCoinC@28, WCoinP@32, GoblinPoint@36)
	//   32 insert item (C2 18 32, 262 B: index@5, account@7, GiftAccount@18, InventoryType@29, PackageMainIndex@30, ProductBaseIndex@34, ProductMainIndex@38, CoinValue@42, ProductType@50, GiftName@51, GiftText@62)
	//   33 delete item (C1 36 18 33: index@4, account@6, GiftAccount@17, BaseItemCode@28, MainItemCode@32)
	//   34 periodic save (C2 18 34: count@18, {serial u32, time u32}@19)
	if (Sub == 0x00)
	{
		if (Size < 17) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		FCashShopAccountData& Acc = FindOrCreateCashAccount(Account);
		TArray<uint8> R; R.SetNumZeroed(30);
		R[0] = 0xC1; R[1] = 30; R[2] = 0x18; R[3] = 0x00;
		DsPutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 6, 11, Account);
		R[17] = 0;
		DsPutLE32(R, 18, static_cast<uint32>(FMath::Clamp<int64>(Acc.WCoinC, 0, 0x7FFFFFFFLL)));
		DsPutLE32(R, 22, static_cast<uint32>(FMath::Clamp<int64>(Acc.WCoinP, 0, 0x7FFFFFFFLL)));
		DsPutLE32(R, 26, static_cast<uint32>(FMath::Clamp<int64>(Acc.GoblinPoint, 0, 0x7FFFFFFFLL)));
		SendTo(Client.Socket, R);
		++CounterCashPoints;
		return;
	}
	if (Sub == 0x01)
	{
		if (Size < 36) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const uint32 PackageMainIndex = DsReadLE32(P + 17);
		const uint32 Category = DsReadLE32(P + 21);
		const uint32 ProductMainIndex = DsReadLE32(P + 25);
		const uint16 ItemIndex = DsReadLE16(P + 29);
		const uint32 CoinIndex = DsReadLE32(P + 31);
		const uint8 MileageFlag = P[35];
		// original: SELECT * FROM CashShopData WHERE AccountID; inexistente -> result=1; senao saldos + count(*) CashShopInventory InventoryType=83
		const FCashShopAccountData* Acc = FindCashAccount(Account);
		TArray<uint8> R; R.SetNumZeroed(53);
		R[0] = 0xC1; R[1] = 53; R[2] = 0x18; R[3] = 0x01;
		DsPutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 6, 11, Account);
		R[17] = Acc ? 0 : 1;
		DsPutLE32(R, 18, PackageMainIndex);
		DsPutLE32(R, 22, Category);
		DsPutLE32(R, 26, ProductMainIndex);
		DsPutLE16(R, 30, ItemIndex);
		DsPutLE32(R, 32, CoinIndex);
		R[36] = MileageFlag;
		if (Acc)
		{
			DsPutLE32(R, 37, static_cast<uint32>(FMath::Clamp<int64>(Acc->WCoinC, 0, 0x7FFFFFFFLL)));
			DsPutLE32(R, 41, static_cast<uint32>(FMath::Clamp<int64>(Acc->WCoinP, 0, 0x7FFFFFFFLL)));
			DsPutLE32(R, 45, static_cast<uint32>(FMath::Clamp<int64>(Acc->GoblinPoint, 0, 0x7FFFFFFFLL)));
			DsPutLE32(R, 49, static_cast<uint32>(FMath::Max(0, CountCashItems(Account, 83))));
		}
		SendTo(Client.Socket, R);
		++CounterCashItemBuys;
		return;
	}
	if (Sub == 0x02)
	{
		if (Size < 252) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 5);
		const FString Account = DsReadFixed(P + 7, 11);
		const uint32 PackageMainIndex = DsReadLE32(P + 18);
		const uint32 Category = DsReadLE32(P + 22);
		const uint32 ProductMainIndex = DsReadLE32(P + 26);
		const uint32 SaleZone = DsReadLE32(P + 30);
		const uint16 ItemIndex = DsReadLE16(P + 34);
		const uint32 CoinIndex = DsReadLE32(P + 36);
		const uint8 MileageFlag = P[40];
		const FString GiftName = DsReadFixed(P + 41, 11);
		const FString GiftText = DsReadFixed(P + 52, 200);
		TArray<uint8> R; R.SetNumZeroed(280);
		R[0] = 0xC2; R[1] = 0x01; R[2] = 0x18; R[3] = 0x18; R[4] = 0x02;
		DsPutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 7, 11, Account);
		DsPutLE32(R, 19, PackageMainIndex);
		DsPutLE32(R, 23, Category);
		DsPutLE32(R, 27, ProductMainIndex);
		DsPutLE32(R, 31, SaleZone);
		DsPutLE16(R, 35, ItemIndex);
		DsPutLE32(R, 37, CoinIndex);
		R[41] = MileageFlag;
		DsWriteFixedN(R, 42, 11, GiftName);
		DsWriteFixedN(R, 53, 200, GiftText);
		// original: SELECT AccountID FROM Character WHERE Name=GiftName; SELECT CashShopData; count(*) WHERE AccountID=GiftAccount AND InventoryType=71
		const FString GiftAccount = FindAccountByCharacterName(GiftName);
		const FCashShopAccountData* Acc = FindCashAccount(Account);
		R[18] = 0;
		if (GiftAccount.IsEmpty()) { R[18] = 1; }
		else if (!Acc) { R[18] = 1; }
		DsWriteFixedN(R, 253, 11, GiftAccount);
		if (R[18] == 0 && Acc)
		{
			DsPutLE32(R, 264, static_cast<uint32>(FMath::Clamp<int64>(Acc->WCoinC, 0, 0x7FFFFFFFLL)));
			DsPutLE32(R, 268, static_cast<uint32>(FMath::Clamp<int64>(Acc->WCoinP, 0, 0x7FFFFFFFLL)));
			DsPutLE32(R, 272, static_cast<uint32>(FMath::Clamp<int64>(Acc->GoblinPoint, 0, 0x7FFFFFFFLL)));
			DsPutLE32(R, 276, static_cast<uint32>(FMath::Max(0, CountCashItems(GiftAccount, 71))));
		}
		SendTo(Client.Socket, R);
		++CounterCashItemGifs;
		return;
	}
	if (Sub == 0x03)
	{
		if (Size < 22) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const uint32 InventoryPage = DsReadLE32(P + 17);
		const uint8 InventoryType = P[21];
		const FCashShopAccountData* Acc = FindCashAccount(Account);
		TArray<uint8> R; R.SetNumZeroed(2192);
		R[0] = 0xC2; R[1] = 0x08; R[2] = 0x90; R[3] = 0x18; R[4] = 0x03; // 2192 = 0x0890
		DsPutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 7, 11, Account);
		R[18] = 0; // result
		DsPutLE32(R, 19, InventoryPage);
		R[23] = InventoryType;
		uint32 ItemCount = 0;
		uint32 PageCount = 0;
		if (Acc)
		{
			for (const FCashShopItemData& It : Acc->Items)
			{
				if (It.InventoryType != InventoryType) { continue; }
				const uint32 PageOfItem = ((ItemCount++) / 9) + 1;
				if (PageOfItem != InventoryPage) { continue; }
				if (PageCount >= 9) { continue; }
				uint8* E = R.GetData() + 32 + PageCount * 240;
				DsPutU32(E + 0, static_cast<uint32>(FMath::Max(0, It.BaseItemCode)));
				DsPutU32(E + 4, static_cast<uint32>(FMath::Max(0, It.MainItemCode)));
				DsPutU32(E + 8, static_cast<uint32>(FMath::Max(0, It.PackageMainIndex)));
				DsPutU32(E + 12, static_cast<uint32>(FMath::Max(0, It.ProductBaseIndex)));
				DsPutU32(E + 16, static_cast<uint32>(FMath::Max(0, It.ProductMainIndex)));
				const double Coin = It.CoinValue;
				FMemory::Memcpy(E + 20, &Coin, 8);
				E[28] = static_cast<uint8>(FMath::Clamp(It.ProductType, 0, 255));
				DsWriteFixedN(R, static_cast<int32>(32 + PageCount * 240 + 29), 11, It.GiftName);
				DsWriteFixedN(R, static_cast<int32>(32 + PageCount * 240 + 40), 200, It.GiftText);
				++PageCount;
			}
		}
		DsPutLE32(R, 24, ItemCount);
		DsPutLE32(R, 28, PageCount);
		SendTo(Client.Socket, R);
		++CounterCashItemNums;
		return;
	}
	if (Sub == 0x04)
	{
		if (Size < 28) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const uint32 BaseItemCode = DsReadLE32(P + 17);
		const uint32 MainItemCode = DsReadLE32(P + 21);
		const uint16 ItemIndex = DsReadLE16(P + 25);
		const uint8 ProductType = P[27];
		// original: SELECT * FROM CashShopInventory WHERE BaseItemCode=%d
		const FCashShopItemData* It = FindCashItemByBaseCode(static_cast<int32>(BaseItemCode));
		TArray<uint8> R; R.SetNumZeroed(270);
		R[0] = 0xC2; R[1] = 0x01; R[2] = 0x0E; R[3] = 0x18; R[4] = 0x04; // 270 = 0x010E
		DsPutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 7, 11, Account);
		R[18] = It ? 0 : 1;
		DsPutLE32(R, 19, BaseItemCode);
		DsPutLE32(R, 23, MainItemCode);
		DsPutLE16(R, 27, ItemIndex);
		R[29] = ProductType;
		if (It)
		{
			uint8* E = R.GetData() + 30;
			DsPutU32(E + 0, static_cast<uint32>(FMath::Max(0, It->BaseItemCode)));
			DsPutU32(E + 4, static_cast<uint32>(FMath::Max(0, It->MainItemCode)));
			DsPutU32(E + 8, static_cast<uint32>(FMath::Max(0, It->PackageMainIndex)));
			DsPutU32(E + 12, static_cast<uint32>(FMath::Max(0, It->ProductBaseIndex)));
			DsPutU32(E + 16, static_cast<uint32>(FMath::Max(0, It->ProductMainIndex)));
			const double Coin = It->CoinValue;
			FMemory::Memcpy(E + 20, &Coin, 8);
			E[28] = static_cast<uint8>(FMath::Clamp(It->ProductType, 0, 255));
			DsWriteFixedN(R, 30 + 29, 11, It->GiftName);
			DsWriteFixedN(R, 30 + 40, 200, It->GiftText);
		}
		SendTo(Client.Socket, R);
		++CounterCashItemUses;
		return;
	}
	if (Sub == 0x05)
	{
		if (Size < 19) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 5);
		const FString Account = DsReadFixed(P + 7, 11);
		const int32 Count = FMath::Clamp(static_cast<int32>(P[18]), 0, FMath::Max(0, (Size - 19) / 5));
		TArray<uint8> R; R.SetNumZeroed(19 + Count * 9);
		R[0] = 0xC2;
		const int32 Total = R.Num();
		R[1] = static_cast<uint8>((Total >> 8) & 0xFF); R[2] = static_cast<uint8>(Total & 0xFF);
		R[3] = 0x18; R[4] = 0x05;
		DsPutLE16(R, 5, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 7, 11, Account);
		R[18] = static_cast<uint8>(Count & 0xFF);
		for (int32 n = 0; n < Count; ++n)
		{
			const uint8* In = P + 19 + n * 5;
			const uint8 Slot = In[0];
			const uint32 Serial = DsReadLE32(In + 1);
			uint32* Found = CashPeriodicItems.Find(Serial);
			if (!Found) { CashPeriodicItems.Add(Serial, 0); Found = CashPeriodicItems.Find(Serial); }
			uint8* Out = R.GetData() + 19 + n * 9;
			Out[0] = Slot;
			DsPutU32(Out + 1, Serial);
			DsPutU32(Out + 5, Found ? *Found : 0);
		}
		SendTo(Client.Socket, R);
		SaveStore();
		++CounterCashPeriodicGets;
		return;
	}
	if (Sub == 0x06)
	{
		if (Size < 29) { ++CounterInvalid; return; }
		const int32 Index = DsReadLE16(P + 4);
		const FString Account = DsReadFixed(P + 6, 11);
		const FCashShopAccountData* Acc = FindCashAccount(Account);
		TArray<uint8> R; R.SetNumZeroed(41);
		R[0] = 0xC1; R[1] = 41; R[2] = 0x18; R[3] = 0x06;
		DsPutLE16(R, 4, static_cast<uint16>(Index & 0xFFFF));
		DsWriteFixedN(R, 6, 11, Account);
		DsPutLE32(R, 17, DsReadLE32(P + 17)); // CallbackFunc
		DsPutLE32(R, 21, DsReadLE32(P + 21)); // CallbackArg1
		DsPutLE32(R, 25, DsReadLE32(P + 25)); // CallbackArg2
		DsPutLE32(R, 29, static_cast<uint32>(Acc ? FMath::Clamp<int64>(Acc->WCoinC, 0, 0x7FFFFFFFLL) : 0));
		DsPutLE32(R, 33, static_cast<uint32>(Acc ? FMath::Clamp<int64>(Acc->WCoinP, 0, 0x7FFFFFFFLL) : 0));
		DsPutLE32(R, 37, static_cast<uint32>(Acc ? FMath::Clamp<int64>(Acc->GoblinPoint, 0, 0x7FFFFFFFLL) : 0));
		SendTo(Client.Socket, R);
		++CounterCashReceivePoints;
		return;
	}
	if (Sub == 0x30 || Sub == 0x31)
	{
		if (Size < 40) { ++CounterInvalid; return; }
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Gift = DsReadFixed(P + 17, 11);
		const FString Target = Gift.IsEmpty() ? Account : Gift;
		const uint32 V1 = DsReadLE32(P + 28), V2 = DsReadLE32(P + 32), V3 = DsReadLE32(P + 36);
		FCashShopAccountData& Acc = FindOrCreateCashAccount(Target);
		if (Sub == 0x30)
		{
			Acc.WCoinC = FMath::Min<int64>(0x7FFFFFFFLL, Acc.WCoinC + static_cast<int64>(V1));
			Acc.WCoinP = FMath::Min<int64>(0x7FFFFFFFLL, Acc.WCoinP + static_cast<int64>(V2));
			Acc.GoblinPoint = FMath::Min<int64>(0x7FFFFFFFLL, Acc.GoblinPoint + static_cast<int64>(V3));
		}
		else
		{
			Acc.WCoinC = FMath::Max<int64>(0, Acc.WCoinC - static_cast<int64>(V1));
			Acc.WCoinP = FMath::Max<int64>(0, Acc.WCoinP - static_cast<int64>(V2));
			Acc.GoblinPoint = FMath::Max<int64>(0, Acc.GoblinPoint - static_cast<int64>(V3));
		}
		SaveStore();
		++CounterCashPointSaves;
		return;
	}
	if (Sub == 0x32)
	{
		if (Size < 262) { ++CounterInvalid; return; }
		const FString Account = DsReadFixed(P + 7, 11);
		const FString Gift = DsReadFixed(P + 18, 11);
		const FString Target = Gift.IsEmpty() ? Account : Gift;
		FCashShopAccountData& Acc = FindOrCreateCashAccount(Target);
		FCashShopItemData It;
		It.BaseItemCode = AllocCashItemCode();
		It.MainItemCode = It.BaseItemCode;
		It.InventoryType = P[29];
		It.PackageMainIndex = static_cast<int32>(DsReadLE32(P + 30));
		It.ProductBaseIndex = static_cast<int32>(DsReadLE32(P + 34));
		It.ProductMainIndex = static_cast<int32>(DsReadLE32(P + 38));
		double Coin = 0.0;
		FMemory::Memcpy(&Coin, P + 42, sizeof(double));
		It.CoinValue = Coin;
		It.ProductType = P[50];
		It.GiftName = DsReadFixed(P + 51, 11);
		It.GiftText = DsReadFixed(P + 62, 200);
		Acc.Items.Add(MoveTemp(It));
		SaveStore();
		++CounterCashItemSaves;
		return;
	}
	if (Sub == 0x33)
	{
		if (Size < 36) { ++CounterInvalid; return; }
		const FString Account = DsReadFixed(P + 6, 11);
		const FString Gift = DsReadFixed(P + 17, 11);
		const FString Target = Gift.IsEmpty() ? Account : Gift;
		const int32 BaseCode = static_cast<int32>(DsReadLE32(P + 28));
		FCashShopAccountData* Acc = const_cast<FCashShopAccountData*>(FindCashAccount(Target));
		if (Acc)
		{
			// UE-CP-114: original DELETE WHERE BaseItemCode=%d; fallback para ProductBaseIndex (compatibilidade da extensao UE CP-100)
			int32 Removed = Acc->Items.RemoveAll([BaseCode](const FCashShopItemData& X) { return X.BaseItemCode == BaseCode; });
			if (Removed == 0) { Acc->Items.RemoveAll([BaseCode](const FCashShopItemData& X) { return X.ProductBaseIndex == BaseCode; }); }
			SaveStore();
		}
		++CounterCashItemSaves;
		return;
	}
	if (Sub == 0x34)
	{
		if (Size < 19) { ++CounterInvalid; return; }
		const int32 Count = FMath::Clamp(static_cast<int32>(P[18]), 0, FMath::Max(0, (Size - 19) / 8));
		for (int32 n = 0; n < Count; ++n)
		{
			const uint8* In = P + 19 + n * 8;
			const uint32 Serial = DsReadLE32(In + 0);
			const uint32 Time = DsReadLE32(In + 4);
			CashPeriodicItems.Add(Serial, Time);
		}
		SaveStore();
		++CounterCashPeriodicSaves;
		return;
	}
	++CounterInvalid;
}

FString UAoaDataServerSubsystem::GetNpcTalkSummary() const
{
	FString Leo; for (const FNpcEventState& S : NpcLeoStates) { Leo += FString::Printf(TEXT("[%s=%d] "), *S.Name, static_cast<int32>(S.Status)); }
	FString Santa; for (const FNpcEventState& S : NpcSantaStates) { Santa += FString::Printf(TEXT("[%s=%d] "), *S.Name, static_cast<int32>(S.Status)); }
	return FString::Printf(TEXT("npctalk leo=%d santa=%d | leo: %s| santa: %s"), NpcLeoStates.Num(), NpcSantaStates.Num(), Leo.IsEmpty() ? TEXT("(vazio) ") : *Leo, Santa.IsEmpty() ? TEXT("(vazio)") : *Santa);
}

FString UAoaDataServerSubsystem::GetNpcTalkState(const FString& EventName, const FString& CharacterName) const
{
	const FString Ev = EventName.ToLower();
	const bool bSanta = Ev.StartsWith(TEXT("santa"));
	const TArray<FNpcEventState>& States = bSanta ? NpcSantaStates : NpcLeoStates;
	const FNpcEventState* Found = States.FindByPredicate([&CharacterName](const FNpcEventState& S) { return S.Name.Equals(CharacterName, ESearchCase::IgnoreCase); });
	const TCHAR* Label = bSanta ? TEXT("santa") : TEXT("leo");
	if (!Found) { return FString::Printf(TEXT("npctalk event=%s name=%s status=-1 (nao registrado)"), Label, *CharacterName); }
	return FString::Printf(TEXT("npctalk event=%s name=%s status=%d"), Label, *Found->Name, static_cast<int32>(Found->Status));
}

FString UAoaDataServerSubsystem::GetGensSummary() const
{
	FString Out = FString::Printf(TEXT("gens members=%d rewards=%d | "), GensMembers.Num(), GensRewards.Num());
	for (const FGensMember& M : GensMembers)
	{
		Out += FString::Printf(TEXT("[m:%s fam=%d contrib=%d rank=%d] "), *M.Name, M.Family, M.Contribution, ComputeGensRank(M.Name, M.Family));
	}
	for (const FGensReward& R : GensRewards)
	{
		Out += FString::Printf(TEXT("[r:%s fam=%d rank=%d status=%d] "), *R.Name, R.Family, R.Rank, R.Status);
	}
	return Out;
}

FString UAoaDataServerSubsystem::GetGensMemberSummary(const FString& Name) const
{
	const int32 Idx = FindGensMember(Name);
	const FGensReward* Reward = GensRewards.FindByPredicate([&Name](const FGensReward& Rw) { return Rw.Name.Equals(Name, ESearchCase::IgnoreCase); });
	FString RewardText = Reward ? FString::Printf(TEXT("reward fam=%d rank=%d status=%d"), Reward->Family, Reward->Rank, Reward->Status) : FString(TEXT("reward=none"));
	if (Idx == INDEX_NONE) { return FString::Printf(TEXT("gens name=%s nao_encontrado | %s"), *Name, *RewardText); }
	const FGensMember& M = GensMembers[Idx];
	return FString::Printf(TEXT("gens name=%s family=%d contribution=%d rank=%d | %s"), *M.Name, M.Family, M.Contribution, ComputeGensRank(Name, M.Family), *RewardText);
}

FString UAoaDataServerSubsystem::GetCounters() const
{
	const FString BaseCounters = FString::Printf(TEXT("frames=%d serverInfo=%d charLists=%d creates=%d deletes=%d infos=%d infoSaves=%d invSaves=%d optionGets=%d optionSaves=%d nameChecks=%d nameChanges=%d items=%d pets=%d whGets=%d whSaves=%d whFree=%d questGets=%d questSaves=%d tradexGets=%d tradexSaves=%d crywolfSync=%d crywolfInfo=%d crywolfSaves=%d rankingSaves=%d castleOps=%d castleExtras=%d guildGets=%d guildSaves=%d npcTalkGets=%d npcTalkSaves=%d gensInserts=%d gensDeletes=%d gensGets=%d gensUpdates=%d gensRewards=%d gensRewardSaves=%d gensBroadcasts=%d masterGets=%d masterSaves=%d cashPoints=%d cashPointSaves=%d cashItemSaves=%d invalid=%d clients=%d"),
		CounterFrames, CounterServerInfo, CounterCharLists, CounterCreates, CounterDeletes, CounterInfos, CounterInfoSaves, CounterInvSaves,
		CounterOptionGets, CounterOptionSaves, CounterNameChecks, CounterNameChanges, CounterItems, CounterPets,
		CounterWarehouseGets, CounterWarehouseSaves, CounterWarehouseFree, CounterQuestGets, CounterQuestSaves,
		CounterTradeXGets, CounterTradeXSaves, CounterCrywolfSyncs, CounterCrywolfInfos, CounterCrywolfSaves, CounterRankingSaves,
		CounterCastleOps, CounterCastleExtras, CounterGuildGets, CounterGuildSaves,
		CounterNpcTalkGets, CounterNpcTalkSaves, CounterGensInserts, CounterGensDeletes, CounterGensGets, CounterGensUpdates,
		CounterGensRewards, CounterGensRewardSaves, CounterGensBroadcasts, CounterMasterGets, CounterMasterSaves, CounterCashPoints, CounterCashPointSaves, CounterCashItemSaves, CounterInvalid, Clients.Num());
	return BaseCounters + FString::Printf(TEXT(" cashBuys=%d cashGifs=%d cashNums=%d cashUses=%d cashPeriodicGets=%d cashPeriodicSaves=%d cashRecvPoints=%d nextCashCode=%d periodic=%d"),
		CounterCashItemBuys, CounterCashItemGifs, CounterCashItemNums, CounterCashItemUses, CounterCashPeriodicGets, CounterCashPeriodicSaves, CounterCashReceivePoints, NextCashItemCode, CashPeriodicItems.Num());
}

FString UAoaDataServerSubsystem::GetMasterSkillSummary(const FString& Name) const
{
	if (!Name.IsEmpty())
	{
		const FMasterSkillTreeData* Rec = FindMasterTree(Name);
		if (!Rec) { return FString::Printf(TEXT("master name=%s nao_encontrado"), *Name); }
		FString SkillsText;
		int32 Learned = 0;
		for (int32 n = 0; n < 120; ++n)
		{
			const uint8 B0 = Rec->Skills[n * 3 + 0], B1 = Rec->Skills[n * 3 + 1], B2 = Rec->Skills[n * 3 + 2];
			const int32 Index = B0 | (B2 << 8);
			if (Index == 0xFFFF) { continue; }
			++Learned;
			SkillsText += FString::Printf(TEXT("%d:%d "), Index, static_cast<int32>(B1));
		}
		return FString::Printf(TEXT("master name=%s level=%d point=%d experience=%lld skills=%d | %s"), *Rec->Name, Rec->MasterLevel, Rec->MasterPoint, Rec->MasterExperience, Learned, *SkillsText);
	}
	FString Out = FString::Printf(TEXT("master records=%d | "), MasterTrees.Num());
	for (const FMasterSkillTreeData& Rec : MasterTrees)
	{
		int32 Learned = 0;
		for (int32 n = 0; n < 120; ++n) { if ((Rec.Skills[n * 3 + 0] | (Rec.Skills[n * 3 + 2] << 8)) != 0xFFFF) { ++Learned; } }
		Out += FString::Printf(TEXT("[%s level=%d point=%d exp=%lld skills=%d] "), *Rec.Name, Rec.MasterLevel, Rec.MasterPoint, Rec.MasterExperience, Learned);
	}
	return Out;
}

FString UAoaDataServerSubsystem::GetCashShopSummary(const FString& Account) const
{
	if (!Account.IsEmpty())
	{
		const FCashShopAccountData* Acc = FindCashAccount(Account);
		if (!Acc) { return FString::Printf(TEXT("cash account=%s nao_encontrado"), *Account); }
		FString ItemsText;
		for (const FCashShopItemData& It : Acc->Items)
		{
			ItemsText += FString::Printf(TEXT("[code=%d/%d base=%d main=%d pkg=%d coin=%.2f type=%d inv=%d] "), It.BaseItemCode, It.MainItemCode, It.ProductBaseIndex, It.ProductMainIndex, It.PackageMainIndex, It.CoinValue, It.ProductType, It.InventoryType);
		}
		return FString::Printf(TEXT("cash account=%s wcoin_c=%lld wcoin_p=%lld goblin=%lld items=%d | %s"), *Acc->Account, Acc->WCoinC, Acc->WCoinP, Acc->GoblinPoint, Acc->Items.Num(), *ItemsText);
	}
	FString Out = FString::Printf(TEXT("cash accounts=%d | "), CashAccounts.Num());
	for (const FCashShopAccountData& Acc : CashAccounts)
	{
		Out += FString::Printf(TEXT("[%s wcoin_c=%lld wcoin_p=%lld gp=%lld items=%d] "), *Acc.Account, Acc.WCoinC, Acc.WCoinP, Acc.GoblinPoint, Acc.Items.Num());
	}
	return Out;
}

UAoaDataServerSubsystem::FMasterSkillTreeData* UAoaDataServerSubsystem::FindMasterTree(const FString& Name)
{
	for (FMasterSkillTreeData& Rec : MasterTrees) { if (Rec.Name.Equals(Name, ESearchCase::IgnoreCase)) { return &Rec; } }
	return nullptr;
}

const UAoaDataServerSubsystem::FMasterSkillTreeData* UAoaDataServerSubsystem::FindMasterTree(const FString& Name) const
{
	for (const FMasterSkillTreeData& Rec : MasterTrees) { if (Rec.Name.Equals(Name, ESearchCase::IgnoreCase)) { return &Rec; } }
	return nullptr;
}

UAoaDataServerSubsystem::FCashShopAccountData& UAoaDataServerSubsystem::FindOrCreateCashAccount(const FString& Account)
{
	if (FCashShopAccountData* Acc = const_cast<FCashShopAccountData*>(FindCashAccount(Account))) { return *Acc; }
	FCashShopAccountData NewAcc;
	NewAcc.Account = Account;
	return CashAccounts[CashAccounts.Add(MoveTemp(NewAcc))];
}

const UAoaDataServerSubsystem::FCashShopAccountData* UAoaDataServerSubsystem::FindCashAccount(const FString& Account) const
{
	for (const FCashShopAccountData& Acc : CashAccounts) { if (Acc.Account.Equals(Account, ESearchCase::IgnoreCase)) { return &Acc; } }
	return nullptr;
}
