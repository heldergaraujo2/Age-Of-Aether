#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "AoaItemEnhanceSubsystem.generated.h"

class AAoaCharacter;
class UAoaInventoryComponent;
class UAoaWalletComponent;

/**
 * Aprimoramento de itens original do MuServer Season 6 (ChaosBox.cpp / ObjectManager.cpp / JewelOfHarmonyOption.cpp /
 * 380ItemOption.cpp / SocketItemOption.cpp): upgrade +0..+15 (Jewel of Bless/Soul/Life + PlusItemLevelMix),
 * Jewel of Harmony + refining stones (smelt), opcao 380 e Sockets (Seed/Seed Sphere/Mount/Unmount).
 * Tabelas e regras editaveis em Config/AoaGameData/item_enhance.json; taxas em server.json
 * (game_server.common / game_server.chaosmix -> <chave>_<VIP>) com overrides em runtime.json -> item_enhance.
 */
UCLASS()
class UAoaItemEnhanceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString GetStatus() const;
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString GetRulesSummary() const;
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString DescribeDefinition(int32 MuItemId) const;
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString ListInventory(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString DescribeInventoryItem(AAoaCharacter* Player, int32 Index) const;

	/** Jewel of Bless/Soul/Life/Harmony/Smelt Stone usada diretamente sobre o item alvo (indice no snapshot do inventario). */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString UseJewel(AAoaCharacter* Player, int32 TargetIndex, const FString& JewelKind, int32 Seed = -1);
	/** Chaos Machine PlusItemLevelMix: tipo 0..5 (item +9..+14 -> +10..+15) com Jewel of Chaos + Bless + Soul + Zen. */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString PlusMix(AAoaCharacter* Player, int32 TargetIndex, int32 MixType, int32 Seed = -1);
	/** Chaos Machine Item380Mix: item +4.. (AddOption >= 1) + Jewel of Guardian + Jewel of Harmony + Zen -> bit 0x80. */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString Mix380(AAoaCharacter* Player, int32 TargetIndex, int32 Seed = -1);
	/** Inicializa sockets vazios (0xFE) de um item de SocketItemType (equivalente ao MakeSocketOption original). */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString InitSockets(AAoaCharacter* Player, int32 TargetIndex, int32 Count = -1);
	/** SocketItemCreateSeedMix: Chaos + Creation + Harmony + item catalisador +4.. -> Seed aleatoria (mu.6204..6209). */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString CreateSeed(AAoaCharacter* Player, int32 CatalystIndex, int32 Seed = -1);
	/** SocketItemCreateSeedSphereMix: Chaos + Creation + Seed + Sphere + Zen -> Seed Sphere (mu.6244..6273). */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString CreateSeedSphere(AAoaCharacter* Player, int32 SeedIndex, int32 SphereIndex, int32 Seed = -1);
	/** SocketItemMountSeedSphereMix: encaixa Seed Sphere no socket (0..4) de um item socketavel. */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString MountSeedSphere(AAoaCharacter* Player, int32 TargetIndex, int32 SphereIndex, int32 SocketIndex);
	/** SocketItemUnMountSeedSphereMix: esvazia o socket (0..4) do item socketavel. */
	UFUNCTION(BlueprintCallable, Category = "ItemEnhance") FString UnmountSeedSphere(AAoaCharacter* Player, int32 TargetIndex, int32 SocketIndex);

	/** Atributos finais do item (base + upgrade + AddOption + harmony + sockets + bonus + 380). */
	FAoaAttrMods ComputeMods(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh) const;
	FString DescribeEnhancement(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh) const;

	int32 GetHarmonyItemType(int32 MuItemId) const;
	int32 GetHarmonyMinItemLevel(int32 MuItemId) const;
	int32 GetMaxSockets(int32 MuItemId) const;
	bool Is380Type(int32 MuItemId) const;
	int32 GetSeedSocketType(int32 MuItemId) const;
	FString GetHarmonyOptionsText(int32 Type) const;
	FString GetSocketOptionsText() const;

private:
	struct FHarmonyOpt
	{
		int32 Index = 0; FString Name; int32 Rate = 0; int32 MinLevel = 0; TArray<int32> Values; TArray<int32> Money;
	};
	struct FSocketOpt
	{
		int32 Index = 0; int32 Type = 0; int32 SubIndex = 0; FString Name; int32 Rate = 0; TArray<int32> Values;
	};
	struct FSocketBonus
	{
		int32 Index = 0; int32 MinSection = 0; int32 MaxSection = 0; FString Name; int32 Value = 0; TArray<int32> RequireTypes;
	};
	struct FItem380
	{
		int32 MuItemId = 0; TArray<int32> OptionIndex; TArray<int32> OptionValue;
	};
	struct FItem380Opt
	{
		int32 Index = 0; FString Name; int32 Value = 0;
	};

	TMap<int32, TArray<FHarmonyOpt>> HarmonyOptions; // type 1..3
	TMap<int32, int32> HarmonyTypeMinLevel;          // muItemId -> level minimo do item
	TMap<int32, int32> SocketItemMax;                // muItemId -> max sockets
	TMap<int32, FSocketOpt> SocketOptions;           // index -> opcao
	TArray<FSocketBonus> SocketBonuses;
	TMap<int32, FItem380> Item380Types;
	TMap<int32, FItem380Opt> Item380Options;

	int32 MaxUpgradeLevel = 15;
	int32 BlessMaxLevel = 6;
	int32 SoulMaxLevel = 9;
	int32 MaxAddOption = 7;
	int32 HarmonyMaxOptionLevel = 13;
	int32 PlusMixTypes = 6;
	int32 PlusMixZenPerType = 2000000;
	int32 Zen380 = 10000000;
	int32 Zen380MinLevel = 4;
	int32 Zen380MinAddOption = 1;
	int32 SeedMixZen = 1000000;
	int32 SphereMixZen = 1000000;
	int32 MountZen = 1000000;
	int32 UnmountZen = 1000000;
	int32 SeedMixMinLevel = 4;
	int32 DynamicRateCap = 90;
	int32 SeedValue = 500000;
	int32 SphereValue = 500000;
	bool bFailureConsumesItemPlus = true;
	bool bFailureKeepsItem380 = true;
	int32 IdChaos = 6159;
	int32 IdCreation = 7190;
	int32 IdBless = 7181;
	int32 IdSoul = 7182;
	int32 IdLife = 7184;
	int32 IdHarmony = 7210;
	int32 IdGuardian = 7199;
	int32 IdSmeltLow = 7211;
	int32 IdSmeltHigh = 7212;
	int32 SeedFirst = 6204;
	int32 SeedLast = 6209;
	int32 SphereFirst = 6214;
	int32 SphereLast = 6216;
	int32 SeedSphereFirst = 6244;
	int32 SeedSphereLast = 6273;
	int32 UpWeaponAtk = 3;
	int32 UpShieldDef = 1;
	int32 UpWings2Def = 2;
	int32 UpOtherDef = 3;
	bool bUpHighBonus = true;
	int32 AddOptWeaponAtk = 5;
	int32 AddOptArmorDef = 2;

	FString VipTier = TEXT("FREE");
	float RateMultiplier = 1.0f;
	TMap<FString, float> RateDefaults;
	TMap<FString, float> Overrides;

	float GetRate(const FString& Key, bool bChaosMixSection, float Fallback = 50.f) const;
	float GetRawServerRate(const FString& Key, bool bChaosMixSection) const;
	int32 RollChance(float Rate, int32& InOutSeed) const;
	static FRandomStream MakeRng(int32& InOutSeed);
	FString JewelName(const FString& Kind) const;
	int32 HarvestJewel(UAoaInventoryComponent* Inventory, int32 MuItemId) const;
	FAoaItemEnhancement* ResolveEnhancement(UAoaInventoryComponent* Inventory, int32 Index, FAoaItemInstance& OutInst, bool& bOutOk) const;
	int32 ComputeSocketBonus(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh) const;
	bool IsSocketOptionAllowed(const FAoaItemDefinition& Def, const FAoaItemEnhancement& Enh, int32 OptionIndex) const;
	const FSocketOpt* FindSocketOption(int32 Type, int32 SubIndex) const;
	const FHarmonyOpt* FindHarmonyOption(int32 Type, int32 Index) const;
};
