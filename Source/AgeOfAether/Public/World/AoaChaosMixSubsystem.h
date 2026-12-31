#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaChaosMixSubsystem.generated.h"

class UAoaInventoryComponent;
class UAoaWalletComponent;
class AAoaCharacter;

USTRUCT(BlueprintType)
struct FAoaChaosIngredient
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") int32 Quantity = 1;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") FString Label;
};

USTRUCT(BlueprintType)
struct FAoaChaosReward
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") int32 Quantity = 1;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") int32 Weight = 1;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") int32 Level = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") FString Label;
};

USTRUCT(BlueprintType)
struct FAoaChaosRecipe
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") FString Id;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") FString Category;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") FString RateKey;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") float FallbackRate = 50.f;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") int32 Zen = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") TArray<FAoaChaosIngredient> Ingredients;
	UPROPERTY(BlueprintReadOnly, Category = "ChaosMix") TArray<FAoaChaosReward> Rewards;
};

/**
 * Chaos Mix / Item Mix original (GameServerInfo - ChaosMix.dat + ChaosMachine.lua + item_rules.json):
 * receitas editaveis em Config/AoaGameData/chaos_mix.json; taxas por VIP (FREE/VIP1/VIP2/VIP3) vindas de
 * server.json (game_server.chaosmix) com fallback da receita, override e multiplicador em runtime.json -> chaos_mix.
 * Mix valida e consome ingredientes/Zen do inventario/carteira reais (sucesso ou falha) e entrega o item
 * original mu.<id> no inventario. Resultado deterministico quando um seed e informado (testes).
 */
UCLASS()
class UAoaChaosMixSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "ChaosMix") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") int32 GetRecipeCount() const { return Recipes.Num(); }
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") FString GetStatus() const;
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") FString GetRecipesSummary() const;
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") FString GetRecipeInfo(const FString& RecipeId) const;
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") float GetRecipeRate(const FString& RecipeId) const;
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") bool FindRecipe(const FString& RecipeId, FAoaChaosRecipe& Out) const;
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") TArray<FString> GetRecipeIds() const;
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") FString GetLastResult() const { return LastResult; }

	/** Verifica ingredientes e Zen sem consumir nada. OutReason explica o que falta. */
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") bool CanMix(const FString& RecipeId, UAoaInventoryComponent* Inventory, UAoaWalletComponent* Wallet, FString& OutReason) const;

	/** Executa o mix (consome itens/Zen; sucesso ou falha conforme taxa). Seed < 0 = aleatorio. */
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") FString Mix(const FString& RecipeId, AAoaCharacter* Player, int32 Seed = -1);

	/** Helper de demonstracao/teste: adiciona os ingredientes da receita e completa o Zen necessario. */
	UFUNCTION(BlueprintCallable, Category = "ChaosMix") FString GiveRecipeKit(const FString& RecipeId, AAoaCharacter* Player);

private:
	int32 FindRecipeIndex(const FString& RecipeId) const;
	int32 CountItem(UAoaInventoryComponent* Inventory, int32 MuItemId) const;

	UPROPERTY() TArray<FAoaChaosRecipe> Recipes;
	FString VipTier = TEXT("FREE");
	float RateMultiplier = 1.0f;
	bool bFailureConsumesIngredients = true;
	bool bFailureConsumesZen = true;
	TMap<FString, float> RuntimeRates;
	FString LastResult = TEXT("nenhum mix executado");
	int32 MixAttempts = 0;
	int32 MixSuccesses = 0;
	int32 MixFailures = 0;
};
