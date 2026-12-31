#include "World/AoaItemEnhanceSubsystem.h"
#include "AoaMixTransaction.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TSharedPtr<FJsonObject> EnhReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}
	FString EnhStr(const TSharedPtr<FJsonObject>& O, const TCHAR* K, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		return (V.IsValid() && V->Type == EJson::String) ? V->AsString() : Def;
	}
	double EnhNum(const TSharedPtr<FJsonObject>& O, const TCHAR* K, double Def = 0.0)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		if (V->Type == EJson::Boolean) { return V->AsBool() ? 1.0 : 0.0; }
		return Def;
	}
	int32 EnhInt(const TSharedPtr<FJsonObject>& O, const TCHAR* K, int32 Def = 0)
	{
		return static_cast<int32>(FMath::RoundToInt(EnhNum(O, K, static_cast<double>(Def))));
	}
	bool EnhBool(const TSharedPtr<FJsonObject>& O, const TCHAR* K, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}
	TSharedPtr<FJsonObject> EnhObj(const TSharedPtr<FJsonObject>& O, const TCHAR* K)
	{
		if (!O.IsValid()) { return nullptr; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		return (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
	}
	void EnhIntArray(const TSharedPtr<FJsonObject>& O, const TCHAR* K, TArray<int32>& Out)
	{
		Out.Reset();
		if (!O.IsValid()) { return; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid() || V->Type != EJson::Array) { return; }
		for (const TSharedPtr<FJsonValue>& Iv : V->AsArray())
		{
			if (Iv.IsValid() && Iv->Type == EJson::Number) { Out.Add(static_cast<int32>(FMath::RoundToInt(Iv->AsNumber()))); }
			else { Out.Add(0); }
		}
	}
}

void UAoaItemEnhanceSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	ReloadConfig();
}

void UAoaItemEnhanceSubsystem::Deinitialize()
{
	HarmonyOptions.Reset();
	HarmonyTypeMinLevel.Reset();
	SocketItemMax.Reset();
	SocketOptions.Reset();
	SocketBonuses.Reset();
	Item380Types.Reset();
	Item380Options.Reset();
	RateDefaults.Reset();
	Overrides.Reset();
	Super::Deinitialize();
}

void UAoaItemEnhanceSubsystem::ReloadConfig()
{
	const FString Dir = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"));
	HarmonyOptions.Reset();
	HarmonyTypeMinLevel.Reset();
	SocketItemMax.Reset();
	SocketOptions.Reset();
	SocketBonuses.Reset();
	Item380Types.Reset();
	Item380Options.Reset();
	RateDefaults.Reset();

	const TSharedPtr<FJsonObject> Root = EnhReadJson(FPaths::Combine(Dir, TEXT("item_enhance.json")));
	if (Root.IsValid())
	{
		const TSharedPtr<FJsonObject> RulesV = EnhObj(Root, TEXT("rules"));
		if (RulesV.IsValid())
		{
			MaxUpgradeLevel = EnhInt(RulesV, TEXT("max_upgrade_level"), 15);
			BlessMaxLevel = EnhInt(RulesV, TEXT("bless_max_level"), 6);
			SoulMaxLevel = EnhInt(RulesV, TEXT("soul_max_level"), 9);
			MaxAddOption = EnhInt(RulesV, TEXT("max_add_option"), 7);
			HarmonyMaxOptionLevel = EnhInt(RulesV, TEXT("harmony_max_option_level"), 13);
			PlusMixTypes = EnhInt(RulesV, TEXT("plus_mix_types"), 6);
			PlusMixZenPerType = EnhInt(RulesV, TEXT("plus_mix_zen_per_type"), 2000000);
			Zen380 = EnhInt(RulesV, TEXT("item380_zen"), 10000000);
			Zen380MinLevel = EnhInt(RulesV, TEXT("item380_min_level"), 4);
			Zen380MinAddOption = EnhInt(RulesV, TEXT("item380_min_add_option"), 1);
			SeedMixZen = EnhInt(RulesV, TEXT("seed_mix_zen"), 1000000);
			SphereMixZen = EnhInt(RulesV, TEXT("sphere_mix_zen"), 1000000);
			MountZen = EnhInt(RulesV, TEXT("mount_sphere_zen"), 1000000);
			UnmountZen = EnhInt(RulesV, TEXT("unmount_sphere_zen"), 1000000);
			SeedMixMinLevel = EnhInt(RulesV, TEXT("seed_mix_min_level"), 4);
			DynamicRateCap = EnhInt(RulesV, TEXT("dynamic_rate_cap"), 90);
			SeedValue = EnhInt(RulesV, TEXT("seed_value"), 500000);
			SphereValue = EnhInt(RulesV, TEXT("sphere_value"), 500000);
			bFailureConsumesItemPlus = EnhBool(RulesV, TEXT("failure_consumes_item_plus"), true);
			bFailureKeepsItem380 = EnhBool(RulesV, TEXT("failure_keeps_item_380"), true);
			IdChaos = EnhInt(RulesV, TEXT("jewel_of_chaos_item_id"), 6159);
			IdCreation = EnhInt(RulesV, TEXT("jewel_of_creation_item_id"), 7190);
			IdBless = EnhInt(RulesV, TEXT("jewel_of_bless_item_id"), 7181);
			IdSoul = EnhInt(RulesV, TEXT("jewel_of_soul_item_id"), 7182);
			IdLife = EnhInt(RulesV, TEXT("jewel_of_life_item_id"), 7184);
			IdHarmony = EnhInt(RulesV, TEXT("jewel_of_harmony_item_id"), 7210);
			IdGuardian = EnhInt(RulesV, TEXT("jewel_of_guardian_item_id"), 7199);
			IdSmeltLow = EnhInt(RulesV, TEXT("smelt_stone_low_item_id"), 7211);
			IdSmeltHigh = EnhInt(RulesV, TEXT("smelt_stone_high_item_id"), 7212);
			SeedFirst = EnhInt(RulesV, TEXT("seed_first_item_id"), 6204);
			SeedLast = EnhInt(RulesV, TEXT("seed_last_item_id"), 6209);
			SphereFirst = EnhInt(RulesV, TEXT("sphere_first_item_id"), 6214);
			SphereLast = EnhInt(RulesV, TEXT("sphere_last_item_id"), 6216);
			SeedSphereFirst = EnhInt(RulesV, TEXT("seed_sphere_first_item_id"), 6244);
			SeedSphereLast = EnhInt(RulesV, TEXT("seed_sphere_last_item_id"), 6273);
		}
		const TSharedPtr<FJsonObject> FormV = EnhObj(Root, TEXT("formulas"));
		if (FormV.IsValid())
		{
			UpWeaponAtk = EnhInt(FormV, TEXT("upgrade_weapon_attack_per_level"), 3);
			UpShieldDef = EnhInt(FormV, TEXT("upgrade_shield_defense_per_level"), 1);
			UpWings2Def = EnhInt(FormV, TEXT("upgrade_wings2_defense_per_level"), 2);
			UpOtherDef = EnhInt(FormV, TEXT("upgrade_other_defense_per_level"), 3);
			bUpHighBonus = EnhBool(FormV, TEXT("upgrade_high_level_bonus"), true);
			AddOptWeaponAtk = EnhInt(FormV, TEXT("add_option_weapon_attack"), 5);
			AddOptArmorDef = EnhInt(FormV, TEXT("add_option_armor_defense"), 2);
		}
		const TSharedPtr<FJsonObject> DefV = EnhObj(Root, TEXT("rateDefaults"));
		if (DefV.IsValid())
		{
			for (const TCHAR* Key : { TEXT("SoulSuccessRate"), TEXT("AddLuckSuccessRate1"), TEXT("AddLuckSuccessRate2"), TEXT("LifeSuccessRate"), TEXT("HarmonySuccessRate"), TEXT("SmeltStoneSuccessRate1"), TEXT("SmeltStoneSuccessRate2"), TEXT("PlusItemLevelMixRate1"), TEXT("PlusItemLevelMixRate2"), TEXT("PlusItemLevelMixRate3"), TEXT("PlusItemLevelMixRate4"), TEXT("PlusItemLevelMixRate5"), TEXT("PlusItemLevelMixRate6"), TEXT("Item380MixRate1"), TEXT("Item380MixRate2"), TEXT("SocketItemCreateSeedMixRate"), TEXT("SocketItemCreateSeedSphereMixRate") })
			{
				const TSharedPtr<FJsonValue> TV = DefV->TryGetField(Key);
				const TSharedPtr<FJsonObject> TO = (TV.IsValid() && TV->Type == EJson::Object) ? TV->AsObject() : nullptr;
				if (!TO.IsValid()) { continue; }
				for (const TCHAR* Tier : { TEXT("FREE"), TEXT("VIP1"), TEXT("VIP2"), TEXT("VIP3") })
				{
					RateDefaults.Add(FString::Printf(TEXT("%s_%s"), Key, Tier), static_cast<float>(EnhNum(TO, Tier, -1.0)));
				}
			}
		}
		// harmonyTypes
		const TSharedPtr<FJsonValue> HTV = Root->TryGetField(TEXT("harmonyTypes"));
		if (HTV.IsValid() && HTV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& V : HTV->AsArray())
			{
				const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
				if (!O.IsValid()) { continue; }
				HarmonyTypeMinLevel.Add(EnhInt(O, TEXT("muItemId"), -1), EnhInt(O, TEXT("level"), 0));
			}
		}
		// harmonyOptions (object keyed by type "1".."3")
		const TSharedPtr<FJsonValue> HOV = Root->TryGetField(TEXT("harmonyOptions"));
		const TSharedPtr<FJsonObject> HOO = (HOV.IsValid() && HOV->Type == EJson::Object) ? HOV->AsObject() : TSharedPtr<FJsonObject>();
		if (HOO.IsValid())
		{
			for (const TCHAR* TypeKey : { TEXT("1"), TEXT("2"), TEXT("3") })
			{
				const int32 Type = FCString::Atoi(TypeKey);
				const TSharedPtr<FJsonValue> AV = HOO->TryGetField(TypeKey);
				if (!AV.IsValid() || AV->Type != EJson::Array) { continue; }
				TArray<FHarmonyOpt>& Arr = HarmonyOptions.FindOrAdd(Type);
				for (const TSharedPtr<FJsonValue>& V : AV->AsArray())
				{
					const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
					if (!O.IsValid()) { continue; }
					FHarmonyOpt Opt;
					Opt.Index = EnhInt(O, TEXT("index"), 0);
					Opt.Name = EnhStr(O, TEXT("name"));
					Opt.Rate = EnhInt(O, TEXT("rate"), 0);
					Opt.MinLevel = EnhInt(O, TEXT("minLevel"), 0);
					EnhIntArray(O, TEXT("values"), Opt.Values);
					EnhIntArray(O, TEXT("money"), Opt.Money);
					if (Opt.Index > 0) { Arr.Add(MoveTemp(Opt)); }
				}
			}
		}
		// socketItemTypes
		const TSharedPtr<FJsonValue> SITV = Root->TryGetField(TEXT("socketItemTypes"));
		if (SITV.IsValid() && SITV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& V : SITV->AsArray())
			{
				const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
				if (!O.IsValid()) { continue; }
				SocketItemMax.Add(EnhInt(O, TEXT("muItemId"), -1), EnhInt(O, TEXT("maxSocket"), 0));
			}
		}
		// socketOptions
		const TSharedPtr<FJsonValue> SOV = Root->TryGetField(TEXT("socketOptions"));
		if (SOV.IsValid() && SOV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& V : SOV->AsArray())
			{
				const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
				if (!O.IsValid()) { continue; }
				FSocketOpt Opt;
				Opt.Index = EnhInt(O, TEXT("index"), 0);
				Opt.Type = EnhInt(O, TEXT("type"), 0);
				Opt.SubIndex = EnhInt(O, TEXT("subIndex"), 0);
				Opt.Name = EnhStr(O, TEXT("name"));
				Opt.Rate = EnhInt(O, TEXT("rate"), 0);
				EnhIntArray(O, TEXT("values"), Opt.Values);
				SocketOptions.Add(Opt.Index, MoveTemp(Opt));
			}
		}
		// socketBonusOptions
		const TSharedPtr<FJsonValue> SBV = Root->TryGetField(TEXT("socketBonusOptions"));
		if (SBV.IsValid() && SBV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& V : SBV->AsArray())
			{
				const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
				if (!O.IsValid()) { continue; }
				FSocketBonus B;
				B.Index = EnhInt(O, TEXT("index"), 0);
				B.MinSection = EnhInt(O, TEXT("minSection"), 0);
				B.MaxSection = EnhInt(O, TEXT("maxSection"), 0);
				B.Name = EnhStr(O, TEXT("name"));
				B.Value = EnhInt(O, TEXT("value"), 0);
				EnhIntArray(O, TEXT("requireTypes"), B.RequireTypes);
				SocketBonuses.Add(MoveTemp(B));
			}
		}
		// item380Types
		const TSharedPtr<FJsonValue> T380V = Root->TryGetField(TEXT("item380Types"));
		if (T380V.IsValid() && T380V->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& V : T380V->AsArray())
			{
				const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
				if (!O.IsValid()) { continue; }
				FItem380 T;
				T.MuItemId = EnhInt(O, TEXT("muItemId"), -1);
				const TSharedPtr<FJsonValue> OV = O->TryGetField(TEXT("options"));
				if (OV.IsValid() && OV->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& Ovv : OV->AsArray())
					{
						const TSharedPtr<FJsonObject> Oo = (Ovv.IsValid() && Ovv->Type == EJson::Object) ? Ovv->AsObject() : nullptr;
						if (!Oo.IsValid()) { continue; }
						T.OptionIndex.Add(EnhInt(Oo, TEXT("index"), -1));
						T.OptionValue.Add(EnhInt(Oo, TEXT("value"), -1));
					}
				}
				Item380Types.Add(T.MuItemId, MoveTemp(T));
			}
		}
		// item380Options
		const TSharedPtr<FJsonValue> O380V = Root->TryGetField(TEXT("item380Options"));
		if (O380V.IsValid() && O380V->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& V : O380V->AsArray())
			{
				const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
				if (!O.IsValid()) { continue; }
				FItem380Opt Opt;
				Opt.Index = EnhInt(O, TEXT("index"), 0);
				Opt.Name = EnhStr(O, TEXT("name"));
				Opt.Value = EnhInt(O, TEXT("value"), 0);
				Item380Options.Add(Opt.Index, MoveTemp(Opt));
			}
		}
	}

	// runtime.json -> item_enhance
	VipTier = TEXT("FREE");
	RateMultiplier = 1.0f;
	Overrides.Reset();
	const TSharedPtr<FJsonObject> Rt = EnhReadJson(FPaths::Combine(Dir, TEXT("runtime.json")));
	if (Rt.IsValid())
	{
		const TSharedPtr<FJsonObject> C = EnhObj(Rt, TEXT("item_enhance"));
		if (C.IsValid())
		{
			const FString Tier = EnhStr(C, TEXT("vip_tier"), TEXT("FREE")).ToUpper();
			if (Tier == TEXT("FREE") || Tier == TEXT("VIP1") || Tier == TEXT("VIP2") || Tier == TEXT("VIP3")) { VipTier = Tier; }
			RateMultiplier = FMath::Clamp(static_cast<float>(EnhNum(C, TEXT("rate_multiplier"), 1.0)), 0.0f, 10.0f);
			bFailureConsumesItemPlus = EnhBool(C, TEXT("failure_consumes_item_plus"), bFailureConsumesItemPlus);
			bFailureKeepsItem380 = EnhBool(C, TEXT("failure_keeps_item_380"), bFailureKeepsItem380);
			const TSharedPtr<FJsonObject> OV = EnhObj(C, TEXT("overrides"));
			if (OV.IsValid())
			{
				for (const auto& Pair : OV->Values)
				{
					const FString Key(Pair.Key);
					const TSharedPtr<FJsonValue>& Value = Pair.Value;
					if (Value.IsValid() && Value->Type == EJson::Number) { Overrides.Add(Key, static_cast<float>(Value->AsNumber())); }
				}
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ItemEnhance]: config recarregada harmonyTypes=%d harmonyOptions=%d socketItems=%d socketOptions=%d bonuses=%d item380Types=%d vip=%s mult=%.2f overrides=%d"),
		HarmonyTypeMinLevel.Num(), HarmonyOptions.Num(), SocketItemMax.Num(), SocketOptions.Num(), SocketBonuses.Num(), Item380Types.Num(), *VipTier, RateMultiplier, Overrides.Num());
}

float UAoaItemEnhanceSubsystem::GetRawServerRate(const FString& Key, bool bChaosMixSection) const
{
	if (const float* O = Overrides.Find(Key)) { return *O; }
	const UWorld* World = GetWorld();
	if (World)
	{
		if (const UAoaGameDataSubsystem* GD = World->GetSubsystem<UAoaGameDataSubsystem>())
		{
			const FString Raw = GD->GetServerConfigValue(bChaosMixSection ? TEXT("game_server.chaosmix") : TEXT("game_server.common"), TEXT("GameServerInfo"), FString::Printf(TEXT("%s_%s"), *Key, *VipTier), TEXT(""));
			if (!Raw.IsEmpty()) { return FCString::Atof(*Raw); }
		}
	}
	if (const float* Def = RateDefaults.Find(FString::Printf(TEXT("%s_%s"), *Key, *VipTier))) { return *Def; }
	return -999.f;
}

float UAoaItemEnhanceSubsystem::GetRate(const FString& Key, bool bChaosMixSection, float Fallback) const
{
	float Rate = GetRawServerRate(Key, bChaosMixSection);
	if (Rate < 0.f) { Rate = Fallback; }
	return FMath::Clamp(Rate * RateMultiplier, 0.f, 100.f);
}

FRandomStream UAoaItemEnhanceSubsystem::MakeRng(int32& InOutSeed)
{
	if (InOutSeed < 0) { InOutSeed = static_cast<int32>(FPlatformTime::Cycles()); }
	return FRandomStream(InOutSeed);
}

int32 UAoaItemEnhanceSubsystem::RollChance(float Rate, int32& InOutSeed) const
{
	if (Rate >= 100.f) { return 1; }
	if (Rate <= 0.f) { return 0; }
	FRandomStream Rng = MakeRng(InOutSeed);
	return (Rng.FRandRange(0.f, 100.f) < Rate) ? 1 : 0;
}

FString UAoaItemEnhanceSubsystem::GetStatus() const
{
	return FString::Printf(TEXT("harmonyTypes=%d harmonyOptionTypes=%d socketItems=%d socketOptions=%d socketBonuses=%d item380Types=%d item380Options=%d vip=%s mult=%.2f overrides=%d"),
		HarmonyTypeMinLevel.Num(), HarmonyOptions.Num(), SocketItemMax.Num(), SocketOptions.Num(), SocketBonuses.Num(), Item380Types.Num(), Item380Options.Num(), *VipTier, RateMultiplier, Overrides.Num());
}

FString UAoaItemEnhanceSubsystem::GetRulesSummary() const
{
	return FString::Printf(TEXT("maxUpgrade=%d blessMax=%d soulMax=%d maxAddOption=%d harmonyMaxLvl=%d plusTypes=%d plusZen=%d/item 380Zen=%d minLvl=%d minAddOpt=%d seedZen=%d sphereZen=%d mountZen=%d unmountZen=%d dynamicCap=%d | rates: Soul=%.0f Luck1=%.0f Luck2=%.0f Life=%.0f Harmony=%.0f Smelt1=%.0f Smelt2=%.0f Plus1..6=[%.0f,%.0f,%.0f,%.0f,%.0f,%.0f] 380=[%.0f,%.0f] Seed=%.0f Sphere=%.0f"),
		MaxUpgradeLevel, BlessMaxLevel, SoulMaxLevel, MaxAddOption, HarmonyMaxOptionLevel, PlusMixTypes, PlusMixZenPerType, Zen380, Zen380MinLevel, Zen380MinAddOption, SeedMixZen, SphereMixZen, MountZen, UnmountZen, DynamicRateCap,
		GetRate(TEXT("SoulSuccessRate"), false, 50.f), GetRate(TEXT("AddLuckSuccessRate1"), false, 25.f), GetRate(TEXT("AddLuckSuccessRate2"), false, 20.f), GetRate(TEXT("LifeSuccessRate"), false, 50.f), GetRate(TEXT("HarmonySuccessRate"), false, 50.f), GetRate(TEXT("SmeltStoneSuccessRate1"), false, 50.f), GetRate(TEXT("SmeltStoneSuccessRate2"), false, 70.f),
		GetRate(TEXT("PlusItemLevelMixRate1"), true, 60.f), GetRate(TEXT("PlusItemLevelMixRate2"), true, 60.f), GetRate(TEXT("PlusItemLevelMixRate3"), true, 50.f), GetRate(TEXT("PlusItemLevelMixRate4"), true, 50.f), GetRate(TEXT("PlusItemLevelMixRate5"), true, 40.f), GetRate(TEXT("PlusItemLevelMixRate6"), true, 40.f),
		GetRate(TEXT("Item380MixRate1"), true, 50.f), GetRate(TEXT("Item380MixRate2"), true, 70.f), GetRate(TEXT("SocketItemCreateSeedMixRate"), true, 80.f), GetRate(TEXT("SocketItemCreateSeedSphereMixRate"), true, 85.f));
}

int32 UAoaItemEnhanceSubsystem::GetHarmonyItemType(int32 MuItemId) const
{
	if (MuItemId < 0) { return 0; }
	const int32 Section = MuItemId / 512;
	if (Section >= 0 && Section <= 4 && MuItemId != 4 * 512 + 7 && MuItemId != 4 * 512 + 15) { return 1; }
	if (Section == 5) { return 2; }
	if (Section >= 6 && Section <= 11) { return 3; }
	return 0;
}

int32 UAoaItemEnhanceSubsystem::GetHarmonyMinItemLevel(int32 MuItemId) const
{
	const int32* L = HarmonyTypeMinLevel.Find(MuItemId);
	return L ? *L : -1;
}

int32 UAoaItemEnhanceSubsystem::GetMaxSockets(int32 MuItemId) const
{
	const int32* M = SocketItemMax.Find(MuItemId);
	return M ? *M : 0;
}

bool UAoaItemEnhanceSubsystem::Is380Type(int32 MuItemId) const
{
	return Item380Types.Contains(MuItemId);
}

const UAoaItemEnhanceSubsystem::FSocketOpt* UAoaItemEnhanceSubsystem::FindSocketOption(int32 Type, int32 SubIndex) const
{
	for (const auto& Pair : SocketOptions)
	{
		if (Pair.Value.Type == Type && Pair.Value.SubIndex == SubIndex) { return &Pair.Value; }
	}
	return nullptr;
}

const UAoaItemEnhanceSubsystem::FHarmonyOpt* UAoaItemEnhanceSubsystem::FindHarmonyOption(int32 Type, int32 Index) const
{
	const TArray<FHarmonyOpt>* Arr = HarmonyOptions.Find(Type);
	if (!Arr) { return nullptr; }
	for (const FHarmonyOpt& O : *Arr)
	{
		if (O.Index == Index) { return &O; }
	}
	return nullptr;
}

int32 UAoaItemEnhanceSubsystem::GetSeedSocketType(int32 MuItemId) const
{
	if (MuItemId >= SeedSphereFirst && MuItemId <= SeedSphereLast) { return ((MuItemId - SeedSphereFirst) % 6) + 1; }
	return 0;
}

FString UAoaItemEnhanceSubsystem::GetHarmonyOptionsText(int32 Type) const
{
	const TArray<FHarmonyOpt>* Arr = HarmonyOptions.Find(Type);
	if (!Arr) { return FString::Printf(TEXT("harmonyType=%d options=0"), Type); }
	FString Out = FString::Printf(TEXT("harmonyType=%d options=%d | "), Type, Arr->Num());
	for (const FHarmonyOpt& O : *Arr)
	{
		Out += FString::Printf(TEXT("[%d:%s rate=%d minLvl=%d vals=%d] "), O.Index, *O.Name, O.Rate, O.MinLevel, O.Values.Num());
	}
	return Out;
}

FString UAoaItemEnhanceSubsystem::GetSocketOptionsText() const
{
	FString Out = FString::Printf(TEXT("socketOptions=%d bonuses=%d | "), SocketOptions.Num(), SocketBonuses.Num());
	for (const auto& Pair : SocketOptions)
	{
		const FSocketOpt& O = Pair.Value;
		Out += FString::Printf(TEXT("[%d:t%d.%d %s rate=%d] "), O.Index, O.Type, O.SubIndex, *O.Name, O.Rate);
	}
	for (const FSocketBonus& B : SocketBonuses)
	{
		Out += FString::Printf(TEXT("bonus[%d:%s sec%d-%d val=%d] "), B.Index, *B.Name, B.MinSection, B.MaxSection, B.Value);
	}
	return Out;
}

FString UAoaItemEnhanceSubsystem::DescribeDefinition(int32 MuItemId) const
{
	const FAoaItemDefinition* Def = FAoaItemRegistry::FindByMuId(MuItemId);
	if (!Def) { return FString::Printf(TEXT("mu.%d not_registered"), MuItemId); }
	const int32 HType = GetHarmonyItemType(MuItemId);
	FString Out = FString::Printf(TEXT("mu.%d name=%s section=%d index=%d baseLevel=%d equipSlot=%d attr(atk=%d def=%d hp=%d mana=%d) reqStr=%d reqDex=%d reqLvl=%d"),
		MuItemId, *Def->DisplayName.ToString(), MuItemId / 512, MuItemId % 512, Def->BaseLevel, static_cast<int32>(Def->EquipSlot), Def->AttrMods.Attack, Def->AttrMods.Defense, Def->AttrMods.MaxHP, Def->AttrMods.MaxMana, Def->ReqStrength, Def->ReqDexterity, Def->RequiredLevel);
	Out += FString::Printf(TEXT(" | harmonyType=%d harmonyMinItemLevel=%d socketMax=%d item380Type=%d seedSocketType=%d"),
		HType, GetHarmonyMinItemLevel(MuItemId), GetMaxSockets(MuItemId), Is380Type(MuItemId) ? 1 : 0, GetSeedSocketType(MuItemId));
	return Out;
}

bool UAoaItemEnhanceSubsystem::IsSocketOptionAllowed(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh, int32 OptionIndex) const
{
	const FSocketOpt* Opt = SocketOptions.Find(OptionIndex);
	if (!Opt) { return false; }
	for (int32 i = 0; i < 5; ++i)
	{
		const uint8 S = Enh.GetSocket(i);
		if (S != 0xFF && S != 0xFE && (S % 50) == OptionIndex) { return false; }
	}
	const int32 Section = Def.MuItemId / 512;
	const int32 MuId = Def.MuItemId;
	if (Section >= 0 && Section <= 5 && MuId != 4 * 512 + 7 && MuId != 4 * 512 + 15)
	{
		return Opt->Type == 1 || Opt->Type == 3 || Opt->Type == 5;
	}
	if (Section >= 6 && Section <= 11)
	{
		return Opt->Type == 2 || Opt->Type == 4 || Opt->Type == 6;
	}
	return false;
}

int32 UAoaItemEnhanceSubsystem::ComputeSocketBonus(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh) const
{
	const int32 Section = Def.MuItemId / 512;
	for (const FSocketBonus& B : SocketBonuses)
	{
		if (Section < B.MinSection || Section > B.MaxSection) { continue; }
		bool bOk = true;
		for (int32 n = 0; n < 5 && bOk; ++n)
		{
			const int32 Req = B.RequireTypes.IsValidIndex(n) ? B.RequireTypes[n] : 0;
			if (Req == 0) { continue; }
			const uint8 S = Enh.GetSocket(n);
			if (S == 0xFF || S == 0xFE) { bOk = false; break; }
			const FSocketOpt* Opt = SocketOptions.Find(S % 50);
			if (!Opt || Opt->Type != Req) { bOk = false; }
		}
		if (bOk) { return B.Index; }
	}
	return 255;
}

FAoaAttrMods UAoaItemEnhanceSubsystem::ComputeMods(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh) const
{
	FAoaAttrMods M = Def.AttrMods;
	const int32 L = FMath::Clamp(Enh.UpgradeLevel, 0, MaxUpgradeLevel);
	const int32 Section = Def.MuItemId / 512;
	const int32 Index = Def.MuItemId % 512;
	const bool bValidEquip = Def.EquipSlot != EAoaEquipmentSlot::None;

	// 1) Upgrade +N (CItem::Convert: +3 por nivel, bonus triangular a partir de +10)
	if (bValidEquip && L > 0)
	{
		if (Def.EquipSlot == EAoaEquipmentSlot::Weapon)
		{
			int32 Add = L * UpWeaponAtk;
			if (bUpHighBonus && L >= 10) { Add += ((L - 9) * (L - 8)) / 2; }
			M.Attack += Add;
		}
		else
		{
			int32 Per = UpOtherDef;
			if (Def.EquipSlot == EAoaEquipmentSlot::Shield) { Per = UpShieldDef; }
			else if (Section == 12 && ((Index >= 3 && Index <= 6) || Index == 42)) { Per = UpWings2Def; }
			int32 Add = L * Per;
			if (bUpHighBonus && L >= 10) { Add += ((L - 9) * (L - 8)) / 2; }
			M.Defense += Add;
		}
	}
	// 2) AddOption (Option3)
	if (bValidEquip && Enh.AddOption > 0)
	{
		const int32 A = FMath::Clamp(Enh.AddOption, 0, MaxAddOption);
		if (Def.EquipSlot == EAoaEquipmentSlot::Weapon) { M.Attack += A * AddOptWeaponAtk; }
		else { M.Defense += A * AddOptArmorDef; }
	}
	// 3) Jewel of Harmony
	if (Enh.IsHarmonyItem())
	{
		const int32 Type = GetHarmonyItemType(Def.MuItemId);
		const FHarmonyOpt* Opt = FindHarmonyOption(Type, Enh.HarmonyIndex());
		const int32 Ol = Enh.HarmonyLevel();
		if (Opt && Ol <= L && Ol < HarmonyMaxOptionLevel + 1 && Opt->Values.IsValidIndex(Ol))
		{
			const int32 V = Opt->Values[Ol];
			if (Type == 1)
			{
				if (Opt->Index == 1 || Opt->Index == 2) { M.Attack += V; }
				else if (Opt->Index == 5) { M.Attack += V; }
			}
			else if (Type == 2)
			{
				if (Opt->Index == 1) { M.Attack += V; }
				else if (Opt->Index == 4) { M.Attack += V / 2; }
			}
			else if (Type == 3)
			{
				if (Opt->Index == 1) { M.Defense += V; }
				else if (Opt->Index == 3) { M.MaxHP += V; }
			}
		}
	}
	// 4) Sockets ativos
	for (int32 i = 0; i < 5; ++i)
	{
		const uint8 S = Enh.GetSocket(i);
		if (S == 0xFF || S == 0xFE) { continue; }
		const int32 OptIndex = S % 50;
		const int32 OptLevel = S / 50;
		const FSocketOpt* Opt = SocketOptions.Find(OptIndex);
		if (!Opt || !Opt->Values.IsValidIndex(OptLevel)) { continue; }
		const int32 V = Opt->Values[OptLevel];
		switch (OptIndex)
		{
		case 2: M.Attack += V / 2; break;   // Add Min Damage
		case 3: M.Attack += (V + 1) / 2; break; // Add Max Damage
		case 4: M.Attack += V; break;       // Add Damage
		case 11: M.Defense += V; break;     // Add Defense
		case 13: M.Defense += V / 2; break; // Add Damage Reduction
		case 18: M.Attack += V / 2; break;  // Add Skill Damage
		case 22: M.MaxHP += FMath::Max(1, (Def.AttrMods.MaxHP * V) / 100); break; // Mul Max HP
		case 23: M.MaxMana += (Def.AttrMods.MaxMana * V) / 100; break;           // Mul Max MP
		default: break;
		}
	}
	// 5) Bonus de socket
	if (Enh.SocketBonus != 255)
	{
		for (const FSocketBonus& B : SocketBonuses)
		{
			if (B.Index == Enh.SocketBonus)
			{
				if (B.Index <= 3) { M.Attack += B.Value; }
				else if (B.Index == 4) { M.Defense += B.Value; }
				else if (B.Index == 5) { M.MaxHP += B.Value; }
				break;
			}
		}
	}
	// 6) Opcao 380 (Add Max HP / Add Damage PvP / Add Defense PvP mapeados para atributos PvE)
	if (Enh.Is380())
	{
		if (const FItem380* T = Item380Types.Find(Def.MuItemId))
		{
			for (int32 k = 0; k < T->OptionIndex.Num(); ++k)
			{
				const int32 Oi = T->OptionIndex[k];
				int32 Val = T->OptionValue.IsValidIndex(k) ? T->OptionValue[k] : -1;
				if (Val < 0)
				{
					if (const FItem380Opt* O = Item380Options.Find(Oi)) { Val = O->Value; }
				}
				if (Val <= 0) { continue; }
				if (Oi == 2) { M.Attack += Val / 20; }      // Add Damage PvP
				else if (Oi == 4) { M.Defense += Val / 20; } // Add Defense PvP
				else if (Oi == 5) { M.MaxHP += Val; }       // Add Max HP
			}
		}
	}
	return M;
}

FString UAoaItemEnhanceSubsystem::DescribeEnhancement(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh) const
{
	FString Out = FString::Printf(TEXT("%s +%d"), *Def.DisplayName.ToString(), Enh.UpgradeLevel);
	if (Enh.Luck > 0) { Out += TEXT(" Luck"); }
	if (Enh.AddOption > 0) { Out += FString::Printf(TEXT(" AddOpt+%d"), Enh.AddOption); }
	if (Enh.IsHarmonyItem())
	{
		const int32 Type = GetHarmonyItemType(Def.MuItemId);
		const FHarmonyOpt* Opt = FindHarmonyOption(Type, Enh.HarmonyIndex());
		Out += FString::Printf(TEXT(" Harmony=%s(%d) lvl=%d"), Opt ? *Opt->Name : TEXT("?"), Enh.HarmonyIndex(), Enh.HarmonyLevel());
	}
	if (Enh.Is380()) { Out += TEXT(" 380=ON"); }
	Out += TEXT(" sockets=[");
	for (int32 i = 0; i < 5; ++i)
	{
		const uint8 S = Enh.GetSocket(i);
		if (S == 0xFF) { Out += TEXT("-"); }
		else if (S == 0xFE) { Out += TEXT("E"); }
		else
		{
			const int32 Oi = S % 50, Ol = S / 50;
			const FSocketOpt* Opt = SocketOptions.Find(Oi);
			Out += FString::Printf(TEXT("%s@%d"), Opt ? *Opt->Name : *FString::FromInt(Oi), Ol + 1);
		}
		if (i < 4) { Out += TEXT(","); }
	}
	Out += TEXT("]");
	if (Enh.SocketBonus != 255) { Out += FString::Printf(TEXT(" SocketBonus=%d"), Enh.SocketBonus); }
	const FAoaAttrMods M = ComputeMods(Def, Enh);
	Out += FString::Printf(TEXT(" mods(atk=%d def=%d hp=%d mana=%d base atk=%d def=%d hp=%d)"), M.Attack, M.Defense, M.MaxHP, M.MaxMana, Def.AttrMods.Attack, Def.AttrMods.Defense, Def.AttrMods.MaxHP);
	return Out;
}

FString UAoaItemEnhanceSubsystem::ListInventory(AAoaCharacter* Player) const
{
	if (!Player || !Player->GetInventory()) { return TEXT("inventory=null"); }
	const FAoaInventorySnapshot Snap = Player->GetInventory()->QuerySnapshot();
	FString Out = FString::Printf(TEXT("items=%d | "), Snap.Items.Num());
	for (int32 i = 0; i < Snap.Items.Num(); ++i)
	{
		const FAoaItemInstance& It = Snap.Items[i];
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(It.DefinitionId);
		Out += FString::Printf(TEXT("[%d:%s(mu.%d) qty=%d +%d%s] "), i, Def ? *Def->DisplayName.ToString() : *It.DefinitionId.ToString(), Def ? Def->MuItemId : -1, It.Quantity, It.Enhancement.UpgradeLevel,
			Def && (Def->MuItemId == IdBless || Def->MuItemId == IdSoul || Def->MuItemId == IdLife || Def->MuItemId == IdHarmony || Def->MuItemId == IdSmeltLow || Def->MuItemId == IdSmeltHigh) ? TEXT(" jewel") : TEXT(""));
	}
	return Out;
}

FString UAoaItemEnhanceSubsystem::DescribeInventoryItem(AAoaCharacter* Player, int32 Index) const
{
	if (!Player || !Player->GetInventory()) { return TEXT("inventory=null"); }
	const FAoaInventorySnapshot Snap = Player->GetInventory()->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(Index)) { return FString::Printf(TEXT("index=%d invalid (count=%d)"), Index, Snap.Items.Num()); }
	const FAoaItemInstance& It = Snap.Items[Index];
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(It.DefinitionId);
	if (!Def) { return FString::Printf(TEXT("index=%d def=%s not_found"), Index, *It.DefinitionId.ToString()); }
	return FString::Printf(TEXT("index=%d mu.%d %s | id=%s"), Index, Def->MuItemId, *DescribeEnhancement(*Def, It.Enhancement), *It.InstanceId.ToString(EGuidFormats::DigitsWithHyphens));
}

FAoaItemEnhancement* UAoaItemEnhanceSubsystem::ResolveEnhancement(UAoaInventoryComponent* Inventory, int32 Index, FAoaItemInstance& OutInst, bool& bOutOk) const
{
	bOutOk = false;
	if (!Inventory) { return nullptr; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(Index)) { return nullptr; }
	OutInst = Snap.Items[Index];
	bOutOk = true;
	return &OutInst.Enhancement;
}

int32 UAoaItemEnhanceSubsystem::HarvestJewel(UAoaInventoryComponent* Inventory, int32 MuItemId) const
{
	if (!Inventory) { return 0; }
	const FName DefId = FAoaItemRegistry::OriginalDefinitionId(MuItemId);
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& It : Snap.Items)
	{
		if (It.DefinitionId == DefId && It.Quantity >= 1)
		{
			return Inventory->TryRemove(It.InstanceId, 1).bSuccess ? 1 : 0;
		}
	}
	return 0;
}

FString UAoaItemEnhanceSubsystem::JewelName(const FString& Kind) const
{
	const FString K = Kind.ToLower();
	if (K == TEXT("bless")) { return TEXT("Jewel of Bless"); }
	if (K == TEXT("soul")) { return TEXT("Jewel of Soul"); }
	if (K == TEXT("life")) { return TEXT("Jewel of Life"); }
	if (K == TEXT("harmony")) { return TEXT("Jewel of Harmony"); }
	if (K == TEXT("smelt_low")) { return TEXT("Lower refining stone"); }
	if (K == TEXT("smelt_high")) { return TEXT("Higher refining stone"); }
	return Kind;
}

FString UAoaItemEnhanceSubsystem::UseJewel(AAoaCharacter* Player, int32 TargetIndex, const FString& JewelKind, int32 Seed)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=jewel result=error detail=no_player"); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	const FString K = JewelKind.ToLower();
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(TargetIndex)) { return FString::Printf(TEXT("op=jewel kind=%s result=error detail=target_index_invalid(%d)"), *K, TargetIndex); }
	FAoaItemInstance Target = Snap.Items[TargetIndex];
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Target.DefinitionId);
	if (!Def) { return TEXT("op=jewel result=error detail=target_def_missing"); }
	FAoaItemEnhancement& E = Target.Enhancement;

	int32 JewelMuId = 0;
	int32 Acquired = 0;
	if (K == TEXT("bless")) { JewelMuId = IdBless; }
	else if (K == TEXT("soul")) { JewelMuId = IdSoul; }
	else if (K == TEXT("life")) { JewelMuId = IdLife; }
	else if (K == TEXT("harmony")) { JewelMuId = IdHarmony; }
	else if (K == TEXT("smelt_low")) { JewelMuId = IdSmeltLow; }
	else if (K == TEXT("smelt_high")) { JewelMuId = IdSmeltHigh; }
	else { return FString::Printf(TEXT("op=jewel kind=%s result=error detail=unknown_kind"), *K); }

	int32 UseSeed = Seed;
	const FString Prefix = FString::Printf(TEXT("op=jewel kind=%s target=mu.%d"), *K, Def->MuItemId);
	auto ConsumeJewel = [&]() -> bool
	{
		Acquired = HarvestJewel(Inv, JewelMuId);
		if (Acquired <= 0)
		{
			return false;
		}
		Inv->UpdateEnhancement(Target.InstanceId, E);
		return true;
	};

	if (K == TEXT("bless") || K == TEXT("soul") || K == TEXT("life"))
	{
		const bool bValidTarget = Def->EquipSlot != EAoaEquipmentSlot::None || (Def->MuItemId / 512) == 12;
		if (!bValidTarget) { return Prefix + TEXT(" result=error detail=not_enhanceable"); }
	}

	if (K == TEXT("bless"))
	{
		if (E.UpgradeLevel >= BlessMaxLevel) { return Prefix + FString::Printf(TEXT(" result=error detail=max_bless_level(%d)"), BlessMaxLevel); }
		const int32 Before = E.UpgradeLevel;
		E.UpgradeLevel++;
		const bool bOk = ConsumeJewel();
		return FString::Printf(TEXT("%s result=%s level=%d->%d rate=100 jewel=mu.%d consumed=%d"), *Prefix, bOk ? TEXT("success") : TEXT("error_missing_jewel"), Before, E.UpgradeLevel, JewelMuId, bOk ? 1 : 0);
	}
	if (K == TEXT("soul"))
	{
		if (E.UpgradeLevel >= SoulMaxLevel) { return Prefix + FString::Printf(TEXT(" result=error detail=max_soul_level(%d)"), SoulMaxLevel); }
		float Rate = GetRate(TEXT("SoulSuccessRate"), false, 50.f);
		if (E.Luck > 0) { Rate += GetRate(TEXT("AddLuckSuccessRate1"), false, 25.f); }
		Rate = FMath::Min(Rate, 100.f);
		const int32 Roll = RollChance(Rate, UseSeed);
		const int32 Before = E.UpgradeLevel;
		if (Roll) { E.UpgradeLevel++; }
		else
		{
			if (E.UpgradeLevel >= 7) { E.UpgradeLevel = 0; }
			else if (E.UpgradeLevel >= 1) { E.UpgradeLevel--; }
		}
		const bool bOk = ConsumeJewel();
		return FString::Printf(TEXT("%s result=%s level=%d->%d rate=%.1f luck=%d roll=%d seed=%d jewel=mu.%d consumed=%d"), *Prefix, bOk ? (Roll ? TEXT("success") : TEXT("failed")) : TEXT("error_missing_jewel"), Before, E.UpgradeLevel, Rate, E.Luck, Roll, UseSeed, JewelMuId, bOk ? 1 : 0);
	}
	if (K == TEXT("life"))
	{
		if (E.AddOption >= MaxAddOption) { return Prefix + FString::Printf(TEXT(" result=error detail=max_add_option(%d)"), MaxAddOption); }
		const float Rate = GetRate(TEXT("LifeSuccessRate"), false, 50.f);
		const int32 Roll = RollChance(Rate, UseSeed);
		const int32 Before = E.AddOption;
		if (Roll) { E.AddOption++; } else { E.AddOption = 0; }
		const bool bOk = ConsumeJewel();
		return FString::Printf(TEXT("%s result=%s addopt=%d->%d rate=%.1f roll=%d seed=%d jewel=mu.%d consumed=%d"), *Prefix, bOk ? (Roll ? TEXT("success") : TEXT("failed")) : TEXT("error_missing_jewel"), Before, E.AddOption, Rate, Roll, UseSeed, JewelMuId, bOk ? 1 : 0);
	}
	if (K == TEXT("harmony"))
	{
		if (E.IsHarmonyItem()) { return Prefix + TEXT(" result=error detail=already_harmony"); }
		for (int32 i = 0; i < 5; ++i) { if (E.GetSocket(i) != 0xFF) { return Prefix + TEXT(" result=error detail=socket_item_not_allowed"); } }
		const int32 Type = GetHarmonyItemType(Def->MuItemId);
		if (Type == 0) { return Prefix + TEXT(" result=error detail=not_harmony_type"); }
		const int32 MinItemLevel = GetHarmonyMinItemLevel(Def->MuItemId);
		if (MinItemLevel > 0 && E.UpgradeLevel < MinItemLevel) { return Prefix + FString::Printf(TEXT(" result=error detail=item_level_%d_lt_%d"), E.UpgradeLevel, MinItemLevel); }
		const TArray<FHarmonyOpt>* Arr = HarmonyOptions.Find(Type);
		if (!Arr || Arr->Num() == 0) { return Prefix + TEXT(" result=error detail=no_harmony_options"); }
		FRandomStream Rng = MakeRng(UseSeed);
		int32 TotalWeight = 0;
		for (const FHarmonyOpt& O : *Arr)
		{
			if (O.MinLevel > E.UpgradeLevel) { continue; }
			if (Def->ReqStrength == 0 && Type == 1 && O.Index == 3) { continue; }
			if (Def->ReqDexterity == 0 && Type == 1 && O.Index == 4) { continue; }
			if (Def->ReqStrength == 0 && Type == 2 && O.Index == 2) { continue; }
			if (Def->ReqDexterity == 0 && Type == 2 && O.Index == 3) { continue; }
			if (O.Rate > 0) { TotalWeight += O.Rate; }
		}
		if (TotalWeight <= 0) { return Prefix + TEXT(" result=error detail=no_eligible_option"); }
		int32 RollW = Rng.RandRange(1, TotalWeight);
		const FHarmonyOpt* Chosen = nullptr;
		for (const FHarmonyOpt& O : *Arr)
		{
			if (O.MinLevel > E.UpgradeLevel) { continue; }
			if (Def->ReqStrength == 0 && Type == 1 && O.Index == 3) { continue; }
			if (Def->ReqDexterity == 0 && Type == 1 && O.Index == 4) { continue; }
			if (Def->ReqStrength == 0 && Type == 2 && O.Index == 2) { continue; }
			if (Def->ReqDexterity == 0 && Type == 2 && O.Index == 3) { continue; }
			RollW -= O.Rate;
			if (RollW <= 0) { Chosen = &O; break; }
		}
		if (!Chosen) { return Prefix + TEXT(" result=error detail=option_roll_failed"); }
		const float Rate = GetRate(TEXT("HarmonySuccessRate"), false, 50.f);
		const int32 Roll = RollChance(Rate, UseSeed);
		if (Roll) { E.HarmonyOption = (Chosen->Index << 4) | (Chosen->MinLevel & 0x0F); }
		const bool bOk = ConsumeJewel();
		return FString::Printf(TEXT("%s result=%s option=%d(%s) optLevel=%d rate=%.1f roll=%d seed=%d harmony=%d jewel=mu.%d consumed=%d"), *Prefix, bOk ? (Roll ? TEXT("success") : TEXT("failed")) : TEXT("error_missing_jewel"), Chosen->Index, *Chosen->Name, Chosen->MinLevel, Rate, Roll, UseSeed, E.HarmonyOption, JewelMuId, bOk ? 1 : 0);
	}
	if (K == TEXT("smelt_low") || K == TEXT("smelt_high"))
	{
		if (!E.IsHarmonyItem()) { return Prefix + TEXT(" result=error detail=target_has_no_harmony"); }
		const int32 Type = GetHarmonyItemType(Def->MuItemId);
		const FHarmonyOpt* Opt = FindHarmonyOption(Type, E.HarmonyIndex());
		if (!Opt) { return Prefix + TEXT(" result=error detail=harmony_option_not_found"); }
		const int32 Ol = E.HarmonyLevel();
		if (Ol >= E.UpgradeLevel || Ol >= HarmonyMaxOptionLevel) { return Prefix + FString::Printf(TEXT(" result=error detail=option_level_cannot_rise(%d itemLvl=%d max=%d)"), Ol, E.UpgradeLevel, HarmonyMaxOptionLevel); }
		const float Rate = GetRate(K == TEXT("smelt_low") ? TEXT("SmeltStoneSuccessRate1") : TEXT("SmeltStoneSuccessRate2"), false, K == TEXT("smelt_low") ? 50.f : 70.f);
		const int32 Roll = RollChance(Rate, UseSeed);
		const int32 Before = Ol;
		int32 NewOl = Ol;
		if (Roll) { NewOl = Ol + 1; } else { NewOl = Opt->MinLevel; }
		E.HarmonyOption = (E.HarmonyIndex() << 4) | (NewOl & 0x0F);
		const bool bOk = ConsumeJewel();
		return FString::Printf(TEXT("%s result=%s optionLevel=%d->%d rate=%.1f roll=%d seed=%d jewel=mu.%d consumed=%d"), *Prefix, bOk ? (Roll ? TEXT("success") : TEXT("failed")) : TEXT("error_missing_jewel"), Before, NewOl, Rate, Roll, UseSeed, JewelMuId, bOk ? 1 : 0);
	}
	return Prefix + TEXT(" result=error detail=unhandled");
}

FString UAoaItemEnhanceSubsystem::PlusMix(AAoaCharacter* Player, int32 TargetIndex, int32 MixType, int32 Seed)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=plus result=error detail=no_player"); }
	if (MixType < 0 || MixType >= PlusMixTypes || MixType > 5) { return FString::Printf(TEXT("op=plus type=%d result=error detail=invalid_type(0..%d)"), MixType, PlusMixTypes - 1); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(TargetIndex)) { return TEXT("op=plus result=error detail=target_index_invalid"); }
	FAoaItemInstance Target = Snap.Items[TargetIndex];
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Target.DefinitionId);
	if (!Def) { return TEXT("op=plus result=error detail=target_def_missing"); }
	const int32 NeedLevel = 9 + MixType;
	if (NeedLevel >= MaxUpgradeLevel || Target.Quantity != 1 || Def->IsStackable() ||
		Def->MuItemId == IdBless || Def->MuItemId == IdSoul || Def->MuItemId == IdChaos)
	{
		return TEXT("op=plus result=error detail=target_ineligible");
	}
	FString Prefix = FString::Printf(TEXT("op=plus type=%d target=mu.%d"), MixType, Def->MuItemId);
	if (Target.Enhancement.UpgradeLevel != NeedLevel)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=item_level_%d_needed_%d"), Target.Enhancement.UpgradeLevel, NeedLevel);
	}
	const int32 NeedJewels = MixType + 1;
	int32 HaveChaos = 0, HaveBless = 0, HaveSoul = 0;
	for (const FAoaItemInstance& It : Snap.Items)
	{
		const FAoaItemDefinition* IDef = FAoaItemRegistry::Find(It.DefinitionId);
		if (!IDef) { continue; }
		if (IDef->MuItemId == IdChaos) { HaveChaos += It.Quantity; }
		else if (IDef->MuItemId == IdBless) { HaveBless += It.Quantity; }
		else if (IDef->MuItemId == IdSoul) { HaveSoul += It.Quantity; }
	}
	if (HaveChaos < 1 || HaveBless < NeedJewels || HaveSoul < NeedJewels)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=missing_jewels chaos=%d/%d bless=%d/%d soul=%d/%d"), HaveChaos, 1, HaveBless, NeedJewels, HaveSoul, NeedJewels);
	}
	const int64 ZenNeed = static_cast<int64>(PlusMixZenPerType) * (MixType + 1);
	if (!Wallet || Wallet->GetBalance() < ZenNeed)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=zen_insufficient need=%lld have=%lld"), ZenNeed, Wallet ? Wallet->GetBalance() : int64(0));
	}
	float Rate = GetRate(FString::Printf(TEXT("PlusItemLevelMixRate%d"), MixType + 1), true, 50.f);
	if (Target.Enhancement.Luck > 0) { Rate += GetRate(TEXT("AddLuckSuccessRate2"), false, 20.f); }
	Rate = FMath::Min(Rate, 100.f);
	int32 UseSeed = Seed;
	const int32 Roll = RollChance(Rate, UseSeed);
	UAoaInventoryComponent* Draft = AoaMixTransaction::Draft(*Inv);
	if (!HarvestJewel(Draft, IdChaos)) { return Prefix + TEXT(" result=error detail=chaos"); }
	for (int32 i = 0; i < NeedJewels; ++i)
	{
		if (!HarvestJewel(Draft, IdBless) || !HarvestJewel(Draft, IdSoul)) { return Prefix + TEXT(" result=error detail=jewels"); }
	}
	FString ItemResult;
	if (Roll)
	{
		const int32 Before = Target.Enhancement.UpgradeLevel;
		Target.Enhancement.UpgradeLevel = FMath::Min(MaxUpgradeLevel, Before + 1);
		if (!Draft->UpdateEnhancement(Target.InstanceId, Target.Enhancement)) { return Prefix + TEXT(" result=error detail=target"); }
		ItemResult = FString::Printf(TEXT("level=%d->%d item_kept=1 reward=mu.%d"), Before, Target.Enhancement.UpgradeLevel, Def->MuItemId);
	}
	else
	{
		if (bFailureConsumesItemPlus)
		{
			if (!Draft->TryRemove(Target.InstanceId, Target.Quantity).bSuccess) { return Prefix + TEXT(" result=error detail=target"); }
			ItemResult = FString::Printf(TEXT("level=%d item_kept=0 item_destroyed=mu.%d"), NeedLevel, Def->MuItemId);
		}
		else
		{
			ItemResult = FString::Printf(TEXT("level=%d item_kept=1"), NeedLevel);
		}
	}
	if (!AoaMixTransaction::Commit(*Inv, *Draft, Wallet, ZenNeed)) { return Prefix + TEXT(" result=error detail=zen"); }
	return FString::Printf(TEXT("%s result=%s rate=%.1f luck=%d roll=%d seed=%d zenSpent=%lld wallet=%lld consumed=chaos1+bless%d+soul%d %s"),
		*Prefix, Roll ? TEXT("success") : TEXT("failed"), Rate, Target.Enhancement.Luck, Roll, UseSeed, ZenNeed, Wallet->GetBalance(), NeedJewels, NeedJewels, *ItemResult);
}

FString UAoaItemEnhanceSubsystem::Mix380(AAoaCharacter* Player, int32 TargetIndex, int32 Seed)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=380 result=error detail=no_player"); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(TargetIndex)) { return TEXT("op=380 result=error detail=target_index_invalid"); }
	FAoaItemInstance Target = Snap.Items[TargetIndex];
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Target.DefinitionId);
	if (!Def) { return TEXT("op=380 result=error detail=target_def_missing"); }
	FString Prefix = FString::Printf(TEXT("op=380 target=mu.%d"), Def->MuItemId);
	FAoaItemEnhancement& E = Target.Enhancement;
	if (E.Is380()) { return Prefix + TEXT(" result=error detail=already_380"); }
	if (E.UpgradeLevel < Zen380MinLevel) { return Prefix + FString::Printf(TEXT(" result=error detail=level_%d_lt_%d"), E.UpgradeLevel, Zen380MinLevel); }
	if (E.AddOption < Zen380MinAddOption) { return Prefix + FString::Printf(TEXT(" result=error detail=add_option_%d_lt_%d"), E.AddOption, Zen380MinAddOption); }
	int32 HaveGuardian = 0, HaveHarmony = 0;
	for (const FAoaItemInstance& It : Snap.Items)
	{
		const FAoaItemDefinition* IDef = FAoaItemRegistry::Find(It.DefinitionId);
		if (!IDef) { continue; }
		if (IDef->MuItemId == IdGuardian) { HaveGuardian += It.Quantity; }
		else if (IDef->MuItemId == IdHarmony) { HaveHarmony += It.Quantity; }
	}
	if (HaveGuardian < 1 || HaveHarmony < 1)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=missing_jewels guardian=%d/1 harmony=%d/1"), HaveGuardian, HaveHarmony);
	}
	if (!Wallet || Wallet->GetBalance() < Zen380)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=zen_insufficient need=%d have=%lld"), Zen380, Wallet ? Wallet->GetBalance() : int64(0));
	}
	float Rate = GetRate(E.UpgradeLevel >= 7 ? TEXT("Item380MixRate2") : TEXT("Item380MixRate1"), true, 50.f);
	Rate = FMath::Min(Rate, 100.f);
	int32 UseSeed = Seed;
	const int32 Roll = RollChance(Rate, UseSeed);
	Wallet->TryDebit(Zen380);
	HarvestJewel(Inv, IdGuardian);
	HarvestJewel(Inv, IdHarmony);
	FString ItemResult;
	if (Roll)
	{
		E.ItemOptionEx |= 0x80;
		Inv->UpdateEnhancement(Target.InstanceId, E);
		ItemResult = FString::Printf(TEXT("ex=0x%02X item_kept=1 reward=mu.%d"), E.ItemOptionEx, Def->MuItemId);
	}
	else
	{
		if (bFailureKeepsItem380)
		{
			ItemResult = FString::Printf(TEXT("ex=0x%02X item_kept=1"), E.ItemOptionEx);
		}
		else
		{
			Inv->TryRemove(Target.InstanceId, Target.Quantity);
			ItemResult = FString::Printf(TEXT("ex=0x%02X item_kept=0 item_destroyed=mu.%d"), E.ItemOptionEx, Def->MuItemId);
		}
	}
	return FString::Printf(TEXT("%s result=%s rate=%.1f roll=%d seed=%d zenSpent=%d wallet=%lld consumed=guardian1+harmony1 %s"),
		*Prefix, Roll ? TEXT("success") : TEXT("failed"), Rate, Roll, UseSeed, Zen380, Wallet->GetBalance(), *ItemResult);
}

FString UAoaItemEnhanceSubsystem::InitSockets(AAoaCharacter* Player, int32 TargetIndex, int32 Count)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=initsockets result=error detail=no_player"); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(TargetIndex)) { return TEXT("op=initsockets result=error detail=target_index_invalid"); }
	FAoaItemInstance Target = Snap.Items[TargetIndex];
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Target.DefinitionId);
	if (!Def) { return TEXT("op=initsockets result=error detail=target_def_missing"); }
	const int32 MaxS = GetMaxSockets(Def->MuItemId);
	if (MaxS <= 0) { return FString::Printf(TEXT("op=initsockets target=mu.%d result=error detail=not_socket_item"), Def->MuItemId); }
	FAoaItemEnhancement& E = Target.Enhancement;
	E.EnsureSockets();
	const int32 UseCount = FMath::Clamp(Count < 0 ? MaxS : Count, 0, MaxS);
	for (int32 i = 0; i < UseCount; ++i)
	{
		if (E.SocketOptions[i] == 0xFF) { E.SocketOptions[i] = 0xFE; }
	}
	E.SocketBonus = ComputeSocketBonus(*Def, E);
	Inv->UpdateEnhancement(Target.InstanceId, E);
	return FString::Printf(TEXT("op=initsockets target=mu.%d result=success max=%d initialized=%d slots=%d/%d/%d/%d/%d bonus=%d"),
		Def->MuItemId, MaxS, UseCount, E.GetSocket(0), E.GetSocket(1), E.GetSocket(2), E.GetSocket(3), E.GetSocket(4), E.SocketBonus);
}

FString UAoaItemEnhanceSubsystem::CreateSeed(AAoaCharacter* Player, int32 CatalystIndex, int32 Seed)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=seed result=error detail=no_player"); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(CatalystIndex)) { return TEXT("op=seed result=error detail=catalyst_index_invalid"); }
	FAoaItemInstance Catalyst = Snap.Items[CatalystIndex];
	const FAoaItemDefinition* CDef = FAoaItemRegistry::Find(Catalyst.DefinitionId);
	if (!CDef) { return TEXT("op=seed result=error detail=catalyst_def_missing"); }
	FString Prefix = FString::Printf(TEXT("op=seed catalyst=mu.%d"), CDef->MuItemId);
	const bool bEquipable = CDef->EquipSlot != EAoaEquipmentSlot::None || (CDef->MuItemId / 512) == 12;
	if (!bEquipable) { return Prefix + TEXT(" result=error detail=catalyst_not_equipable"); }
	if (Catalyst.Enhancement.UpgradeLevel < SeedMixMinLevel) { return Prefix + FString::Printf(TEXT(" result=error detail=catalyst_level_%d_lt_%d"), Catalyst.Enhancement.UpgradeLevel, SeedMixMinLevel); }
	int32 HaveChaos = 0, HaveCreation = 0, HaveHarmony = 0;
	for (const FAoaItemInstance& It : Snap.Items)
	{
		const FAoaItemDefinition* IDef = FAoaItemRegistry::Find(It.DefinitionId);
		if (!IDef) { continue; }
		if (IDef->MuItemId == IdChaos) { HaveChaos += It.Quantity; }
		else if (IDef->MuItemId == IdCreation) { HaveCreation += It.Quantity; }
		else if (IDef->MuItemId == IdHarmony) { HaveHarmony += It.Quantity; }
	}
	if (HaveChaos < 1 || HaveCreation < 1 || HaveHarmony < 1)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=missing_jewels chaos=%d/1 creation=%d/1 harmony=%d/1"), HaveChaos, HaveCreation, HaveHarmony);
	}
	if (!Wallet || Wallet->GetBalance() < SeedMixZen)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=zen_insufficient need=%d have=%lld"), SeedMixZen, Wallet ? Wallet->GetBalance() : int64(0));
	}
	const float RawRate = GetRawServerRate(TEXT("SocketItemCreateSeedMixRate"), true);
	float Rate;
	FString RateSource = TEXT("server");
	if (RawRate < 0.f)
	{
		Rate = static_cast<float>(FMath::Min(DynamicRateCap, (SeedValue / 2000000) + 80));
		RateSource = TEXT("dynamic");
	}
	else { Rate = FMath::Clamp(RawRate * RateMultiplier, 0.f, 100.f); }
	int32 UseSeed = Seed;
	FRandomStream Rng = MakeRng(UseSeed);
	const int32 Roll = RollChance(Rate, UseSeed);
	Wallet->TryDebit(SeedMixZen);
	HarvestJewel(Inv, IdChaos);
	HarvestJewel(Inv, IdCreation);
	HarvestJewel(Inv, IdHarmony);
	Inv->TryRemove(Catalyst.InstanceId, Catalyst.Quantity);
	if (!Roll)
	{
		return FString::Printf(TEXT("%s result=failed rate=%.1f(%s) roll=0 seed=%d zenSpent=%d consumed=chaos1+creation1+harmony1+catalyst(mu.%d)"),
			*Prefix, Rate, *RateSource, UseSeed, SeedMixZen, CDef->MuItemId);
	}
	const int32 TypeRoll = Rng.RandRange(1, 6);
	TArray<const FSocketOpt*> Candidates;
	int32 TotalW = 0;
	for (const auto& Pair : SocketOptions)
	{
		if (Pair.Value.Type == TypeRoll && Pair.Value.Rate > 0) { Candidates.Add(&Pair.Value); TotalW += Pair.Value.Rate; }
	}
	if (Candidates.Num() == 0 || TotalW <= 0) { return Prefix + TEXT(" result=failed detail=no_socket_option_for_type"); }
	int32 Pick = Rng.RandRange(1, TotalW);
	const FSocketOpt* Chosen = Candidates[0];
	for (const FSocketOpt* C : Candidates)
	{
		Pick -= C->Rate;
		if (Pick <= 0) { Chosen = C; break; }
	}
	const int32 RewardMuId = SeedFirst + (TypeRoll - 1);
	FAoaItemEnhancement Reward;
	Reward.UpgradeLevel = Chosen->SubIndex;
	FGuid RewardId;
	const FAoaInvResult AddR = Inv->TryAddEx(FAoaItemRegistry::OriginalDefinitionId(RewardMuId), Reward, -1, -1, &RewardId);
	const FString ChosenName = Chosen->Name.IsEmpty() ? FString::FromInt(Chosen->Index) : Chosen->Name;
	return FString::Printf(TEXT("%s result=success rate=%.1f(%s) seed=%d zenSpent=%d consumed=chaos1+creation1+harmony1+catalyst(mu.%d) reward=mu.%d(%s) seedSubIndex=%d added=%d"),
		*Prefix, Rate, *RateSource, UseSeed, SeedMixZen, CDef->MuItemId, RewardMuId, *ChosenName, Chosen->SubIndex, AddR.bSuccess ? 1 : 0);
}

FString UAoaItemEnhanceSubsystem::CreateSeedSphere(AAoaCharacter* Player, int32 SeedIndex, int32 SphereIndex, int32 Seed)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=sphere result=error detail=no_player"); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(SeedIndex) || !Snap.Items.IsValidIndex(SphereIndex)) { return TEXT("op=sphere result=error detail=index_invalid"); }
	FAoaItemInstance SeedInst = Snap.Items[SeedIndex];
	FAoaItemInstance SphereInst = Snap.Items[SphereIndex];
	if (SeedInst.InstanceId == SphereInst.InstanceId) { return TEXT("op=sphere result=error detail=same_instance"); }
	const FAoaItemDefinition* SeedDef = FAoaItemRegistry::Find(SeedInst.DefinitionId);
	const FAoaItemDefinition* SphereDef = FAoaItemRegistry::Find(SphereInst.DefinitionId);
	if (!SeedDef || !SphereDef) { return TEXT("op=sphere result=error detail=def_missing"); }
	FString Prefix = FString::Printf(TEXT("op=sphere seed=mu.%d sphere=mu.%d"), SeedDef->MuItemId, SphereDef->MuItemId);
	if (SeedDef->MuItemId < SeedFirst || SeedDef->MuItemId > SeedLast) { return Prefix + TEXT(" result=error detail=not_a_seed"); }
	if (SphereDef->MuItemId < SphereFirst || SphereDef->MuItemId > SphereLast) { return Prefix + TEXT(" result=error detail=not_a_sphere"); }
	const int32 SeedType = SeedDef->MuItemId - SeedFirst; // 0..5
	const int32 SphereType = SphereDef->MuItemId - SphereFirst; // 0..2 (Mono/Di/Tri)
	const int32 SeedLevel = SeedInst.Enhancement.UpgradeLevel;
	int32 HaveChaos = 0, HaveCreation = 0;
	for (const FAoaItemInstance& It : Snap.Items)
	{
		const FAoaItemDefinition* IDef = FAoaItemRegistry::Find(It.DefinitionId);
		if (!IDef) { continue; }
		if (IDef->MuItemId == IdChaos) { HaveChaos += It.Quantity; }
		else if (IDef->MuItemId == IdCreation) { HaveCreation += It.Quantity; }
	}
	if (HaveChaos < 1 || HaveCreation < 1)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=missing_jewels chaos=%d/1 creation=%d/1"), HaveChaos, HaveCreation);
	}
	if (!Wallet || Wallet->GetBalance() < SphereMixZen)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=zen_insufficient need=%d have=%lld"), SphereMixZen, Wallet ? Wallet->GetBalance() : int64(0));
	}
	const float RawRate = GetRawServerRate(TEXT("SocketItemCreateSeedSphereMixRate"), true);
	float Rate;
	FString RateSource = TEXT("server");
	if (RawRate < 0.f)
	{
		Rate = static_cast<float>(FMath::Min(DynamicRateCap, ((SeedValue + SphereValue) / 200000) + 80));
		RateSource = TEXT("dynamic");
	}
	else { Rate = FMath::Clamp(RawRate * RateMultiplier, 0.f, 100.f); }
	int32 UseSeed = Seed;
	const int32 Roll = RollChance(Rate, UseSeed);
	Wallet->TryDebit(SphereMixZen);
	HarvestJewel(Inv, IdChaos);
	HarvestJewel(Inv, IdCreation);
	Inv->TryRemove(SeedInst.InstanceId, SeedInst.Quantity);
	Inv->TryRemove(SphereInst.InstanceId, SphereInst.Quantity);
	if (!Roll)
	{
		return FString::Printf(TEXT("%s result=failed rate=%.1f(%s) roll=0 seed=%d zenSpent=%d consumed=chaos1+creation1+seed1+sphere1"), *Prefix, Rate, *RateSource, UseSeed, SphereMixZen);
	}
	const int32 RewardMuId = SeedSphereFirst + (SphereType * 6) + SeedType;
	FAoaItemEnhancement Reward;
	Reward.UpgradeLevel = SeedLevel;
	FGuid RewardId;
	const FAoaInvResult AddR = Inv->TryAddEx(FAoaItemRegistry::OriginalDefinitionId(RewardMuId), Reward, -1, -1, &RewardId);
	return FString::Printf(TEXT("%s result=success rate=%.1f(%s) seed=%d zenSpent=%d seedType=%d sphereTier=%d seedLevel=%d reward=mu.%d added=%d"),
		*Prefix, Rate, *RateSource, UseSeed, SphereMixZen, SeedType + 1, SphereType + 1, SeedLevel, RewardMuId, AddR.bSuccess ? 1 : 0);
}

FString UAoaItemEnhanceSubsystem::MountSeedSphere(AAoaCharacter* Player, int32 TargetIndex, int32 SphereIndex, int32 SocketIndex)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=mount result=error detail=no_player"); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	if (SocketIndex < 0 || SocketIndex >= 5) { return FString::Printf(TEXT("op=mount result=error detail=socket_index_invalid(%d)"), SocketIndex); }
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(TargetIndex) || !Snap.Items.IsValidIndex(SphereIndex)) { return TEXT("op=mount result=error detail=index_invalid"); }
	FAoaItemInstance Target = Snap.Items[TargetIndex];
	FAoaItemInstance SphereInst = Snap.Items[SphereIndex];
	if (Target.InstanceId == SphereInst.InstanceId) { return TEXT("op=mount result=error detail=same_instance"); }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Target.DefinitionId);
	const FAoaItemDefinition* SDef = FAoaItemRegistry::Find(SphereInst.DefinitionId);
	if (!Def || !SDef) { return TEXT("op=mount result=error detail=def_missing"); }
	FString Prefix = FString::Printf(TEXT("op=mount target=mu.%d sphere=mu.%d socket=%d"), Def->MuItemId, SDef->MuItemId, SocketIndex);
	const int32 MaxS = GetMaxSockets(Def->MuItemId);
	if (MaxS <= SocketIndex) { return Prefix + FString::Printf(TEXT(" result=error detail=not_socket_item_or_slot(max=%d)"), MaxS); }
	if (SDef->MuItemId < SeedSphereFirst || SDef->MuItemId > SeedSphereLast) { return Prefix + TEXT(" result=error detail=not_a_seed_sphere"); }
	FAoaItemEnhancement& E = Target.Enhancement;
	E.EnsureSockets();
	if (E.SocketOptions[SocketIndex] != 0xFE) { return Prefix + FString::Printf(TEXT(" result=error detail=socket_not_empty(%d)"), E.SocketOptions[SocketIndex]); }
	const int32 SphereType = (SDef->MuItemId - SeedSphereFirst) % 6; // 0..5
	const int32 SphereLvl = (SDef->MuItemId - SeedSphereFirst) / 6;  // 0..4
	const int32 SphereOption = SphereInst.Enhancement.UpgradeLevel;   // SubIndex 0..5
	const FSocketOpt* Opt = FindSocketOption(SphereType + 1, SphereOption);
	if (!Opt) { return Prefix + FString::Printf(TEXT(" result=error detail=option_not_found(type=%d sub=%d)"), SphereType + 1, SphereOption); }
	if (!IsSocketOptionAllowed(*Def, E, Opt->Index)) { return Prefix + FString::Printf(TEXT(" result=error detail=option_not_allowed(%s idx=%d)"), *Opt->Name, Opt->Index); }
	int32 HaveChaos = 0, HaveCreation = 0;
	for (const FAoaItemInstance& It : Snap.Items)
	{
		const FAoaItemDefinition* IDef = FAoaItemRegistry::Find(It.DefinitionId);
		if (!IDef) { continue; }
		if (IDef->MuItemId == IdChaos) { HaveChaos += It.Quantity; }
		else if (IDef->MuItemId == IdCreation) { HaveCreation += It.Quantity; }
	}
	if (HaveChaos < 1 || HaveCreation < 1)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=missing_jewels chaos=%d/1 creation=%d/1"), HaveChaos, HaveCreation);
	}
	if (!Wallet || Wallet->GetBalance() < MountZen)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=zen_insufficient need=%d have=%lld"), MountZen, Wallet ? Wallet->GetBalance() : int64(0));
	}
	Wallet->TryDebit(MountZen);
	HarvestJewel(Inv, IdChaos);
	HarvestJewel(Inv, IdCreation);
	Inv->TryRemove(SphereInst.InstanceId, SphereInst.Quantity);
	const int32 SocketValue = Opt->Index + SphereLvl * 50;
	E.SocketOptions[SocketIndex] = static_cast<uint8>(FMath::Clamp(SocketValue, 0, 254));
	E.SocketBonus = ComputeSocketBonus(*Def, E);
	Inv->UpdateEnhancement(Target.InstanceId, E);
	return FString::Printf(TEXT("%s result=success socketValue=%d option=%s optLevel=%d socketBonus=%d zenSpent=%d wallet=%lld consumed=chaos1+creation1+sphere(mu.%d)"),
		*Prefix, SocketValue, *Opt->Name, SphereLvl + 1, E.SocketBonus, MountZen, Wallet->GetBalance(), SDef->MuItemId);
}

FString UAoaItemEnhanceSubsystem::UnmountSeedSphere(AAoaCharacter* Player, int32 TargetIndex, int32 SocketIndex)
{
	if (!Player || !Player->GetInventory()) { return TEXT("op=unmount result=error detail=no_player"); }
	UAoaInventoryComponent* Inv = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	if (SocketIndex < 0 || SocketIndex >= 5) { return FString::Printf(TEXT("op=unmount result=error detail=socket_index_invalid(%d)"), SocketIndex); }
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	if (!Snap.Items.IsValidIndex(TargetIndex)) { return TEXT("op=unmount result=error detail=target_index_invalid"); }
	FAoaItemInstance Target = Snap.Items[TargetIndex];
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Target.DefinitionId);
	if (!Def) { return TEXT("op=unmount result=error detail=target_def_missing"); }
	FString Prefix = FString::Printf(TEXT("op=unmount target=mu.%d socket=%d"), Def->MuItemId, SocketIndex);
	FAoaItemEnhancement& E = Target.Enhancement;
	const uint8 S = E.GetSocket(SocketIndex);
	if (S == 0xFF || S == 0xFE) { return Prefix + FString::Printf(TEXT(" result=error detail=socket_empty_or_absent(%d)"), S); }
	if (!Wallet || Wallet->GetBalance() < UnmountZen)
	{
		return Prefix + FString::Printf(TEXT(" result=error detail=zen_insufficient need=%d have=%lld"), UnmountZen, Wallet ? Wallet->GetBalance() : int64(0));
	}
	Wallet->TryDebit(UnmountZen);
	E.EnsureSockets();
	E.SocketOptions[SocketIndex] = 0xFE;
	E.SocketBonus = ComputeSocketBonus(*Def, E);
	Inv->UpdateEnhancement(Target.InstanceId, E);
	return FString::Printf(TEXT("%s result=success socketValue=%d->254 socketBonus=%d zenSpent=%d wallet=%lld"), *Prefix, S, E.SocketBonus, UnmountZen, Wallet->GetBalance());
}
