#include "World/AoaChaosMixSubsystem.h"
#include "AoaMixTransaction.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	TSharedPtr<FJsonObject> ReadJsonFileObj(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	FString ChStr(const TSharedPtr<FJsonObject>& O, const TCHAR* K, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		return (V.IsValid() && V->Type == EJson::String) ? V->AsString() : Def;
	}

	double ChNum(const TSharedPtr<FJsonObject>& O, const TCHAR* K, double Def = 0.0)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}

	int32 ChInt(const TSharedPtr<FJsonObject>& O, const TCHAR* K, int32 Def = 0)
	{
		return FMath::RoundToInt(ChNum(O, K, static_cast<double>(Def)));
	}

	bool ChBool(const TSharedPtr<FJsonObject>& O, const TCHAR* K, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}
}

void UAoaChaosMixSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	ReloadConfig();
}

void UAoaChaosMixSubsystem::Deinitialize()
{
	Recipes.Reset();
	RuntimeRates.Reset();
	Super::Deinitialize();
}

void UAoaChaosMixSubsystem::ReloadConfig()
{
	const FString Dir = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"));
	Recipes.Reset();
	const TSharedPtr<FJsonObject> Root = ReadJsonFileObj(FPaths::Combine(Dir, TEXT("chaos_mix.json")));
	if (Root.IsValid())
	{
		const TSharedPtr<FJsonValue> RV = Root->TryGetField(TEXT("recipes"));
		if (RV.IsValid() && RV->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& RecV : RV->AsArray())
			{
				const TSharedPtr<FJsonObject> R = (RecV.IsValid() && RecV->Type == EJson::Object) ? RecV->AsObject() : nullptr;
				if (!R.IsValid()) { continue; }
				FAoaChaosRecipe Rec;
				Rec.Id = ChStr(R, TEXT("id"));
				Rec.Name = ChStr(R, TEXT("name"));
				Rec.Category = ChStr(R, TEXT("category"));
				Rec.RateKey = ChStr(R, TEXT("rateKey"));
				Rec.FallbackRate = static_cast<float>(ChNum(R, TEXT("fallbackRate"), 50.0));
				Rec.Zen = FMath::Max(0, ChInt(R, TEXT("zen"), 0));
				const TSharedPtr<FJsonValue> IV = R->TryGetField(TEXT("ingredients"));
				if (IV.IsValid() && IV->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& Iv : IV->AsArray())
					{
						const TSharedPtr<FJsonObject> IO = (Iv.IsValid() && Iv->Type == EJson::Object) ? Iv->AsObject() : nullptr;
						if (!IO.IsValid()) { continue; }
						FAoaChaosIngredient Ing;
						Ing.ItemId = ChInt(IO, TEXT("itemId"));
						Ing.Quantity = FMath::Max(1, ChInt(IO, TEXT("quantity"), 1));
						Ing.Label = ChStr(IO, TEXT("label"));
						Rec.Ingredients.Add(MoveTemp(Ing));
					}
				}
				const TSharedPtr<FJsonValue> RW = R->TryGetField(TEXT("rewards"));
				if (RW.IsValid() && RW->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& Rv : RW->AsArray())
					{
						const TSharedPtr<FJsonObject> RO = (Rv.IsValid() && Rv->Type == EJson::Object) ? Rv->AsObject() : nullptr;
						if (!RO.IsValid()) { continue; }
						FAoaChaosReward Rew;
						Rew.ItemId = ChInt(RO, TEXT("itemId"));
						Rew.Label = ChStr(RO, TEXT("label"));
						Rew.Quantity = ChInt(RO, TEXT("quantity"), 1);
						Rew.Weight = ChInt(RO, TEXT("weight"), 1);
						Rew.Level = ChInt(RO, TEXT("level"), 0);
						Rec.Rewards.Add(MoveTemp(Rew));
					}
				}
				if (!Rec.Id.IsEmpty() && Rec.Ingredients.Num() > 0 && Rec.Rewards.Num() > 0) { Recipes.Add(MoveTemp(Rec)); }
			}
		}
	}
	// runtime.json -> chaos_mix
	VipTier = TEXT("FREE");
	RateMultiplier = 1.0f;
	bFailureConsumesIngredients = true;
	bFailureConsumesZen = true;
	RuntimeRates.Reset();
	const TSharedPtr<FJsonObject> Rt = ReadJsonFileObj(FPaths::Combine(Dir, TEXT("runtime.json")));
	if (Rt.IsValid())
	{
		const TSharedPtr<FJsonValue> CV = Rt->TryGetField(TEXT("chaos_mix"));
		const TSharedPtr<FJsonObject> C = (CV.IsValid() && CV->Type == EJson::Object) ? CV->AsObject() : nullptr;
		if (C.IsValid())
		{
			const FString Tier = ChStr(C, TEXT("vip_tier"), TEXT("FREE")).ToUpper();
			if (Tier == TEXT("FREE") || Tier == TEXT("VIP1") || Tier == TEXT("VIP2") || Tier == TEXT("VIP3")) { VipTier = Tier; }
			RateMultiplier = FMath::Clamp(static_cast<float>(ChNum(C, TEXT("rate_multiplier"), 1.0)), 0.0f, 10.0f);
			bFailureConsumesIngredients = ChBool(C, TEXT("failure_consumes_ingredients"), true);
			bFailureConsumesZen = ChBool(C, TEXT("failure_consumes_zen"), true);
			const TSharedPtr<FJsonValue> RV = C->TryGetField(TEXT("rates"));
			const TSharedPtr<FJsonObject> RO = (RV.IsValid() && RV->Type == EJson::Object) ? RV->AsObject() : nullptr;
			if (RO.IsValid())
			{
				// FJsonObject::Values usa chave compartilhada em UE 5.9; usa TryGetField nas chaves conhecidas
				for (const FAoaChaosRecipe& Rec : Recipes)
				{
					if (RO->HasField(Rec.Id)) { RuntimeRates.Add(Rec.Id, static_cast<float>(ChNum(RO, *Rec.Id, 0.0))); }
					if (!Rec.RateKey.IsEmpty() && RO->HasField(Rec.RateKey)) { RuntimeRates.Add(Rec.RateKey, static_cast<float>(ChNum(RO, *Rec.RateKey, 0.0))); }
				}
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ChaosMix]: config recarregada recipes=%d vip=%s mult=%.2f failConsumesItems=%d failConsumesZen=%d overrides=%d"),
		Recipes.Num(), *VipTier, RateMultiplier, bFailureConsumesIngredients ? 1 : 0, bFailureConsumesZen ? 1 : 0, RuntimeRates.Num());
}

int32 UAoaChaosMixSubsystem::FindRecipeIndex(const FString& RecipeId) const
{
	for (int32 i = 0; i < Recipes.Num(); ++i)
	{
		if (Recipes[i].Id.Equals(RecipeId, ESearchCase::IgnoreCase)) { return i; }
	}
	return INDEX_NONE;
}

bool UAoaChaosMixSubsystem::FindRecipe(const FString& RecipeId, FAoaChaosRecipe& Out) const
{
	const int32 Idx = FindRecipeIndex(RecipeId);
	if (Idx == INDEX_NONE) { return false; }
	Out = Recipes[Idx];
	return true;
}

TArray<FString> UAoaChaosMixSubsystem::GetRecipeIds() const
{
	TArray<FString> Out;
	Out.Reserve(Recipes.Num());
	for (const FAoaChaosRecipe& R : Recipes) { Out.Add(R.Id); }
	return Out;
}

float UAoaChaosMixSubsystem::GetRecipeRate(const FString& RecipeId) const
{
	const int32 Idx = FindRecipeIndex(RecipeId);
	if (Idx == INDEX_NONE) { return 0.f; }
	const FAoaChaosRecipe& Rec = Recipes[Idx];
	float Rate = Rec.FallbackRate;
	// taxa original por VIP de server.json (game_server.chaosmix / <rateKey>_<VIP>); -1 = nao configurada -> fallback
	const UWorld* World = GetWorld();
	if (World && !Rec.RateKey.IsEmpty())
	{
		if (const UAoaGameDataSubsystem* GD = World->GetSubsystem<UAoaGameDataSubsystem>())
		{
			const FString Key = FString::Printf(TEXT("%s_%s"), *Rec.RateKey, *VipTier);
			const FString Raw = GD->GetServerConfigValue(TEXT("game_server.chaosmix"), TEXT("GameServerInfo"), Key, TEXT("-1"));
			const float ServerRate = FCString::Atof(*Raw);
			if (ServerRate >= 0.f) { Rate = ServerRate; }
		}
	}
	if (const float* ById = RuntimeRates.Find(Rec.Id)) { Rate = *ById; }
	else if (const float* ByKey = RuntimeRates.Find(Rec.RateKey)) { Rate = *ByKey; }
	return FMath::Clamp(Rate * RateMultiplier, 0.f, 100.f);
}

int32 UAoaChaosMixSubsystem::CountItem(UAoaInventoryComponent* Inventory, int32 MuItemId) const
{
	if (!Inventory) { return 0; }
	const FName DefId = FAoaItemRegistry::OriginalDefinitionId(MuItemId);
	int32 N = 0;
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& It : Snap.Items)
	{
		if (It.DefinitionId == DefId) { N += FMath::Max(0, It.Quantity); }
	}
	return N;
}

bool UAoaChaosMixSubsystem::CanMix(const FString& RecipeId, UAoaInventoryComponent* Inventory, UAoaWalletComponent* Wallet, FString& OutReason) const
{
	const int32 Idx = FindRecipeIndex(RecipeId);
	if (Idx == INDEX_NONE) { OutReason = FString::Printf(TEXT("receita '%s' nao encontrada"), *RecipeId); return false; }
	if (!Inventory) { OutReason = TEXT("inventario ausente"); return false; }
	const FAoaChaosRecipe& Rec = Recipes[Idx];
	if (Rec.Ingredients.IsEmpty()) { OutReason = TEXT("receita sem ingredientes"); return false; }
	if (Rec.Rewards.IsEmpty() || Rec.Rewards.Num() > 256) { OutReason = TEXT("lista de resultados invalida"); return false; }
	for (const auto& Reward : Rec.Rewards)
	{
		if (Reward.Weight < 1 || Reward.Weight > 1000000 || Reward.Quantity < 1 || Reward.Quantity > 255 ||
			Reward.Level < 0 || Reward.Level > 15 || !FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(Reward.ItemId)))
		{
			OutReason = TEXT("resultado invalido ou item ausente"); return false;
		}
	}
	FString Missing;
	TSet<int32> Seen;
	for (const FAoaChaosIngredient& Ing : Rec.Ingredients)
	{
		if (Seen.Contains(Ing.ItemId)) { OutReason = TEXT("ingrediente repetido, agrupe a quantidade"); return false; }
		Seen.Add(Ing.ItemId);
		const int32 Have = CountItem(Inventory, Ing.ItemId);
		if (Have < Ing.Quantity)
		{
			if (!Missing.IsEmpty()) { Missing += TEXT("; "); }
			Missing += FString::Printf(TEXT("%s x%d (tem %d)"), *Ing.Label, Ing.Quantity, Have);
		}
	}
	if (!Missing.IsEmpty()) { OutReason = FString::Printf(TEXT("faltam itens: %s"), *Missing); return false; }
	if (Rec.Zen > 0)
	{
		if (!Wallet) { OutReason = TEXT("carteira ausente"); return false; }
		if (!Wallet->CanAfford(Rec.Zen)) { OutReason = FString::Printf(TEXT("Zen insuficiente: precisa %d, tem %lld"), Rec.Zen, Wallet->GetBalance()); return false; }
	}
	OutReason = TEXT("ok");
	return true;
}

FString UAoaChaosMixSubsystem::Mix(const FString& RecipeId, AAoaCharacter* Player, int32 Seed)
{
	const int32 Idx = FindRecipeIndex(RecipeId);
	if (Idx == INDEX_NONE) { LastResult = FString::Printf(TEXT("recipe=%s result=error not_found"), *RecipeId); return LastResult; }
	if (!Player) { LastResult = TEXT("result=error sem_jogador"); return LastResult; }
	UAoaInventoryComponent* Inventory = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	const FAoaChaosRecipe& Rec = Recipes[Idx];
	FString Reason;
	if (!CanMix(RecipeId, Inventory, Wallet, Reason))
	{
		LastResult = FString::Printf(TEXT("recipe=%s (%s) result=error detail=%s"), *Rec.Id, *Rec.Name, *Reason);
		return LastResult;
	}
	const float Rate = GetRecipeRate(Rec.Id);
	const int32 UseSeed = Seed >= 0 ? Seed : static_cast<int32>(FPlatformTime::Cycles());
	FRandomStream Rng(UseSeed);
	const float Roll = Rng.FRandRange(0.f, 100.f);
	const bool bSuccess = (Rate >= 100.f - KINDA_SMALL_NUMBER) || (Rate > 0.f && Roll < Rate);
	auto Fail = [this](const TCHAR* Detail)
	{
		LastResult = FString::Printf(TEXT("result=error detail=%s consumedItems=0 zenSpent=0"), Detail);
		return LastResult;
	};
	UAoaInventoryComponent* Draft = AoaMixTransaction::Draft(*Inventory);
	FString ConsumedItems;
	bool bConsumedAnything = false;
	if (bSuccess || bFailureConsumesIngredients)
	{
		const FAoaInventorySnapshot Snap = Draft->QuerySnapshot();
		for (const FAoaChaosIngredient& Ing : Rec.Ingredients)
		{
			const FName DefId = FAoaItemRegistry::OriginalDefinitionId(Ing.ItemId);
			int32 Need = Ing.Quantity;
			for (const FAoaItemInstance& Inst : Snap.Items)
			{
				if (Need <= 0) { break; }
				if (Inst.DefinitionId != DefId) { continue; }
				const int32 Take = FMath::Min(Need, FMath::Max(1, Inst.Quantity));
				if (Draft->TryRemove(Inst.InstanceId, Take).bSuccess)
				{
					Need -= Take;
					bConsumedAnything = true;
				}
			}
			if (Need != 0) { return Fail(TEXT("falha_ingrediente")); }
			if (!ConsumedItems.IsEmpty()) { ConsumedItems += TEXT(","); }
			ConsumedItems += FString::Printf(TEXT("%s x%d"), *Ing.Label, Ing.Quantity - Need);
		}
	}
	const int64 ZenSpent = (bSuccess || bFailureConsumesZen) ? Rec.Zen : 0;
	FString RewardInfo = TEXT("reward=none");
	if (bSuccess)
	{
		int32 TotalWeight = 0;
		for (const auto& Option : Rec.Rewards) { TotalWeight += Option.Weight; }
		int32 Pick = Rng.RandRange(1, TotalWeight);
		const FAoaChaosReward* Chosen = nullptr;
		for (const auto& Option : Rec.Rewards)
		{
			Pick -= Option.Weight;
			if (Pick <= 0) { Chosen = &Option; break; }
		}
		if (!Chosen) { return Fail(TEXT("resultado_invalido")); }
		const FName DefId = FAoaItemRegistry::OriginalDefinitionId(Chosen->ItemId);
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
		if (!Def) { return Fail(TEXT("item_ausente")); }
		if (Def->IsStackable() && Chosen->Level == 0)
		{
			TArray<FGuid> Added;
			if (!Draft->TryAddQuantity(DefId, Chosen->Quantity, Added).bSuccess) { return Fail(TEXT("mochila_cheia")); }
		}
		else
		{
			FAoaItemEnhancement Enh;
			Enh.UpgradeLevel = Chosen->Level;
			for (int32 I = 0; I < Chosen->Quantity; ++I)
			{
				if (!Draft->TryAddWithIdEx(DefId, 1, FGuid::NewGuid(), -1, -1, Enh).bSuccess) { return Fail(TEXT("mochila_cheia")); }
			}
		}
		RewardInfo = FString::Printf(TEXT("reward=%s (%s) added=1 quantity=%d level=%d"),
			*DefId.ToString(), *Def->DisplayName.ToString(), Chosen->Quantity, Chosen->Level);
	}
	if (!AoaMixTransaction::Commit(*Inventory, *Draft, Wallet, ZenSpent)) { return Fail(TEXT("debito_recusado")); }
	++MixAttempts;
	if (bSuccess) { ++MixSuccesses; } else { ++MixFailures; }
	LastResult = FString::Printf(TEXT("recipe=%s (%s) rate=%.1f%% roll=%.2f seed=%d result=%s consumedItems=%d [%s] zenSpent=%lld wallet=%lld %s"),
		*Rec.Id, *Rec.Name, Rate, Roll, UseSeed, bSuccess ? TEXT("success") : TEXT("failed"), bConsumedAnything ? 1 : 0, *ConsumedItems, ZenSpent,
		Wallet ? Wallet->GetBalance() : int64(0), *RewardInfo);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ChaosMix]: %s"), *LastResult);
	return LastResult;
}

FString UAoaChaosMixSubsystem::GiveRecipeKit(const FString& RecipeId, AAoaCharacter* Player)
{
	const int32 Idx = FindRecipeIndex(RecipeId);
	if (Idx == INDEX_NONE || !Player) { return FString::Printf(TEXT("kit=%s error not_found_or_no_player"), *RecipeId); }
	UAoaInventoryComponent* Inventory = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	const FAoaChaosRecipe& Rec = Recipes[Idx];
	int32 AddedCount = 0, Failed = 0;
	for (const FAoaChaosIngredient& Ing : Rec.Ingredients)
	{
		const int32 Have = CountItem(Inventory, Ing.ItemId);
		const int32 Need = FMath::Max(0, Ing.Quantity - Have);
		const FName DefId = FAoaItemRegistry::OriginalDefinitionId(Ing.ItemId);
		for (int32 k = 0; k < Need; ++k)
		{
			if (Inventory && FAoaItemRegistry::Find(DefId) && Inventory->TryAdd(DefId, 1, -1, -1).bSuccess) { ++AddedCount; }
			else { ++Failed; }
		}
	}
	int64 ZenGiven = 0;
	if (Rec.Zen > 0 && Wallet && Wallet->GetBalance() < Rec.Zen)
	{
		ZenGiven = Rec.Zen - Wallet->GetBalance();
		if (Wallet->TryCredit(ZenGiven)) {} else { ZenGiven = 0; }
	}
	return FString::Printf(TEXT("kit=%s itemsAdded=%d failed=%d zenGiven=%lld wallet=%lld"), *Rec.Id, AddedCount, Failed, ZenGiven, Wallet ? Wallet->GetBalance() : int64(0));
}

FString UAoaChaosMixSubsystem::GetRecipeInfo(const FString& RecipeId) const
{
	const int32 Idx = FindRecipeIndex(RecipeId);
	if (Idx == INDEX_NONE) { return FString::Printf(TEXT("recipe=%s not_found"), *RecipeId); }
	const FAoaChaosRecipe& Rec = Recipes[Idx];
	FString Ings;
	for (const FAoaChaosIngredient& Ing : Rec.Ingredients)
	{
		if (!Ings.IsEmpty()) { Ings += TEXT(" + "); }
		Ings += FString::Printf(TEXT("%s(mu.%d) x%d"), *Ing.Label, Ing.ItemId, Ing.Quantity);
	}
	FString Rews;
	for (const FAoaChaosReward& R : Rec.Rewards)
	{
		if (!Rews.IsEmpty()) { Rews += TEXT("/"); }
		Rews += FString::Printf(TEXT("%s(mu.%d)"), *R.Label, R.ItemId);
	}
	return FString::Printf(TEXT("recipe=%s name=%s category=%s rateKey=%s vip=%s rate=%.1f%% fallback=%.0f zen=%d ingredients=[%s] rewards=[%s]"),
		*Rec.Id, *Rec.Name, *Rec.Category, *Rec.RateKey, *VipTier, GetRecipeRate(Rec.Id), Rec.FallbackRate, Rec.Zen, *Ings, *Rews);
}

FString UAoaChaosMixSubsystem::GetRecipesSummary() const
{
	FString Out = FString::Printf(TEXT("recipes=%d vip=%s mult=%.2f failingConsumesItems=%d failingConsumesZen=%d | "), Recipes.Num(), *VipTier, RateMultiplier, bFailureConsumesIngredients ? 1 : 0, bFailureConsumesZen ? 1 : 0);
	for (const FAoaChaosRecipe& R : Recipes)
	{
		Out += FString::Printf(TEXT("%s:%.0f%% "), *R.Id, GetRecipeRate(R.Id));
	}
	return Out;
}

FString UAoaChaosMixSubsystem::GetStatus() const
{
	return FString::Printf(TEXT("recipes=%d vip=%s mult=%.2f overrides=%d failureConsumesItems=%d failureConsumesZen=%d attempts=%d successes=%d failures=%d | last=%s"),
		Recipes.Num(), *VipTier, RateMultiplier, RuntimeRates.Num(), bFailureConsumesIngredients ? 1 : 0, bFailureConsumesZen ? 1 : 0, MixAttempts, MixSuccesses, MixFailures, *LastResult);
}
