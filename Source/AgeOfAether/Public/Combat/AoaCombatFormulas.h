#pragma once

#include "CoreMinimal.h"
#include "Items/AoaItemTypes.h"
#include "AoaCombatFormulas.generated.h"

/**
 * Formulas e parametros de combate (U07) — proprios do projeto, documentados e parametrizados.
 * Dano bruto     = max(0, RoundToInt(AtaqueEfetivo * MultiplicadorHabilidade))
 * Dano mitigado  = max(DanoMinimo, RoundToInt(DanoBruto * K / (K + DefesaEfetiva)))   (K = DefenseConstantK, default 100)
 * Vida final     = clamp(VidaAtual - DanoMitigado, 0, VidaMaxima) ; dano aplicado = VidaAtual - VidaFinal
 * Mana           = custo gasto somente no commit da habilidade; recarga = ReadyAt = Agora + CooldownSeconds
 * Parametros de cada habilidade (custo, recarga, multiplicador, alcance) ficam em FAoaSkillDef (registro de defaults).
 */

USTRUCT(BlueprintType)
struct FAoaAttrSet
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 MaxHP = 100;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 MaxMana = 60;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 Attack = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 Defense = 5;
};

USTRUCT(BlueprintType)
struct FAoaCombatParams
{
	GENERATED_BODY()

	/** Constante K da mitigacao por defesa (100 = 1 ponto de defesa = 1% de reducao relativa). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	int32 DefenseConstantK = 100;

	/** Dano minimo apos mitigacao quando o dano bruto e positivo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	int32 MinDamage = 1;
};

USTRUCT(BlueprintType)
struct FAoaSkillDef
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FName SkillId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	int32 ManaCost = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	double CooldownSeconds = 0.0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float DamageMultiplier = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	float RangeCm = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	bool bBasicAttack = false;

	// ---- Metadados originais (skills.json = Data/Skill/Skill.txt) usados no filtro e nos efeitos (UE-CP-077)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	int32 MuSkillId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	int32 BaseDamage = 0;

	/** Nivel minimo do personagem para usar a skill (max(reqLevel, valor da coluna da classe)). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	int32 RequireLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	int32 RequireEnergy = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	int32 RequireLeadership = 0;

	/** Coluna Effect do Skill.txt (usada pelas regras de skill_effects.json). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	int32 EffectId = 0;

	/** Coluna Type do Skill.txt ("*", "1".."6"). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	FString SkillType;

	/** Bitmask de classes permitidas: bit0 DW, bit1 DK, bit2 FE, bit3 MG, bit4 DL, bit5 SU, bit6 RF. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat|Original")
	int32 ClassMask = 0;
};

namespace AoaCombatFormulas
{
	/** Soma base + modificadores de equipamento (sempre derivado). */
	FAoaAttrSet Combine(const FAoaAttrSet& Base, const FAoaAttrMods& Mods);

	/** Dano bruto = max(0, round(Ataque * Multiplicador)). */
	int32 ComputeRawDamage(int32 AttackPower, float Multiplier);

	/** Dano mitigado = max(MinDamage, round(Raw * K / (K + max(0, Defense)))) quando Raw > 0; 0 se Raw <= 0. */
	int32 ComputeFinalDamage(int32 RawDamage, int32 Defense, int32 DefenseConstantK = 100, int32 MinDamage = 1);
}

/** Registro de habilidades originais de teste (U07): ataque basico + 1 habilidade com custo e recarga. */
struct FAoaSkillRegistry
{
	static const FName BasicAttackId;
	static const FName ArdosianStrikeId;
	static const TArray<FAoaSkillDef>& GetDefaults();
	static const FAoaSkillDef* Find(FName SkillId);
	/** Recarrega habilidades das fixtures + Config/AoaGameData/skills.json (386 skills originais). */
	static void ReloadFromConfig();
	/** Id de definicao da skill original (ex.: id MU 4 -> "mu.4"). */
	static FName OriginalSkillId(int32 MuSkillId);
	/** Quantidade de skills originais carregadas do JSON (-1 = nao carregado). */
	static int32 GetOriginalSkillCount();
};
