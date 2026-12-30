#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AoaBalanceLibrary.generated.h"

/**
 * P-UE-45: balanceamento AoA 1-400 (planejamento REV02, secao 3.1).
 * - 10 faixas de 40 niveis (F1..F10 = graus de equipamento/loot G1..G10).
 * - XP_next(L) = 100 * L^2 * (1 + L/100)  (total 1->400 = 8.573.380.000).
 * - Multiplicadores por faixa (HP / Dano / Defesa / HP de chefe) com interpolacao dentro da faixa.
 * - ~28 abates normais por nivel; chefe = 12x; elite = 4x; ouro = 8x nivel (normal) / 150x nivel (chefe).
 */
UCLASS()
class AGEOFAETHER_API UAoaBalanceLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static constexpr int32 AoAMaxLevel = 400;
	static constexpr int32 AoABandSize = 40;
	static constexpr int32 AoABandCount = 10;

	/** Faixa 1..10 (F1..F10) do nivel informado. */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 BandForLevel(int32 Level);

	/** Grado de equipamento/loot G1..G10 correspondente ao nivel (mesma faixa F). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 LootGradeForLevel(int32 Level);

	/** XP necessario para sair do nivel L (1..400): round(100 * L^2 * (1 + L/100)); 0 em L>=400. */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 PlayerXPForLevel(int32 Level);

	/** XP acumulado de 1 ate completar o nivel informado (soma de XP_next(1..Level); 8.573.380.000 em 400). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int64 TotalXPForLevel(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static float HPMultiplier(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static float DamageMultiplier(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static float DefenseMultiplier(int32 Level);

	/** Multiplicador de HP de chefe da faixa (1x em F1 ate 30x em F10). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static float BossHPMultiplier(int32 Level);

	/** HP final do monstro: BaseHP * HPMult * (chefe ? BossHPMult : 1). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 MonsterMaxHP(int32 BaseHP, int32 Level, bool bBoss);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 MonsterAttack(int32 BaseAttack, int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 MonsterDefense(int32 BaseDefense, int32 Level);

	/** XP de abate AoA (alvo de 28 abates normais por nivel): chefe = 12x, elite = 4x. */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 MonsterKillXP(int32 Level, bool bBoss, bool bElite = false);

	/** Ouro por abate: 8x nivel (normal) ou 150x nivel (chefe). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int64 GoldForKill(int32 Level, bool bBoss);

	/** P-UE-45 (CP-045): curva de atributos-base do jogador por faixa (modo AoA 400). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 PlayerMaxHPForLevel(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 PlayerMaxManaForLevel(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 PlayerAttackForLevel(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static int32 PlayerDefenseForLevel(int32 Level);

	/** P-UE-45 (CP-045): catalogo G1..G10 - nivel minimo e ids das 3 pecas por grau (arma/armadura/acessorio). */
	static int32 GradeRequiredLevel(int32 Grade);
	static void GradeItemIds(int32 Grade, TArray<FName>& OutIds);

	UFUNCTION(BlueprintCallable, Category = "AoA|Balance")
	static FString DescribeBalance();
};
