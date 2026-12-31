#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Combat/AoaCombatFormulas.h"
#include "AoaSkillEffectSubsystem.generated.h"

class UAoaAttributeComponent;
class AAoaEnemyActor;

USTRUCT(BlueprintType)
struct FAoaSkillEffectRule
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") FString Id;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") FString Type;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") TArray<int32> SkillIds;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") TArray<int32> EffectIds;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") TArray<FString> NameContains;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") double DamagePercent = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") int32 FlatDamage = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") double Duration = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") double Interval = 1.0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") int32 Amount = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") double PercentOfAttack = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") double PercentOfDefense = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") double PercentOfMax = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") int32 FlatHeal = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") bool bNoDamage = false;
	UPROPERTY(BlueprintReadOnly, Category = "SkillEffects") FString Label;
};

/**
 * Efeitos reais das skills originais (UE-CP-077): le Config/AoaGameData/skill_effects.json (editavel) e aplica
 *  - dot: dano periodico real no alvo (ApplyIncomingDamage a cada intervalo; pode matar e disparar morte/loot/quests);
 *  - slow: reduz Movement->MaxSpeed do AAoaEnemyActor (SetSlowPercent) enquanto durar;
 *  - defense_down / buff_defense / buff_attack: bonus/penalidade temporaria em UAoaAttributeComponent (revertido ao expirar);
 *  - heal_self: cura o atacante (Heal) e, com no_damage=true, a skill nao causa dano no alvo.
 */
UCLASS()
class UAoaSkillEffectSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return Active.Num() > 0; }

	UFUNCTION(BlueprintCallable, Category = "SkillEffects") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") int32 GetRuleCount() const { return Rules.Num(); }
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") FString GetRulesSummary() const;
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") FString GetSummary() const;
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") FString GetActiveText() const;
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") int32 GetActiveCount() const { return Active.Num(); }
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") int32 GetTotalDotDamage() const { return TotalDotDamage; }
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") int32 GetTotalStuns() const { return TotalStuns; }
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") int32 GetTotalEnhanced() const { return TotalEnhanced; }
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") FString GetLastApplied() const { return LastApplied; }
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") void DevClearAll();
	/** Remove apenas efeitos de um tipo (dot/slow/temp_attack/temp_defense); vazio ou "all" limpa tudo. */
	UFUNCTION(BlueprintCallable, Category = "SkillEffects") void DevClearByType(const FString& TypeFilter);

	const FAoaSkillEffectRule* MatchRule(const FAoaSkillDef& Skill) const;
	/** Aplica o efeito da regra casada e retorna a descricao (ex.: "effect=dot(Envenenado) ..."). */
	FString ApplySkillEffect(AActor* Attacker, AActor* Target, const FAoaSkillDef& Skill, int32 FinalDamage, UAoaAttributeComponent* AttackerAttrs, UAoaAttributeComponent* TargetAttrs, int32 ProcSeed = 0);

private:
	struct FActiveEffect
	{
		TWeakObjectPtr<AActor> Target;
		TWeakObjectPtr<AActor> Source;
		FString Type;
		FString RuleId;
		FString Label;
		double Remaining = 0.0;
		double Interval = 1.0;
		double NextTick = 0.0;
		int32 TickRaw = 0;
		int32 Delta = 0;
		int32 Ticks = 0;
	};

	TArray<FAoaSkillEffectRule> Rules;
	TArray<FActiveEffect> Active;
	FString LastApplied = TEXT("nenhum efeito aplicado");
	int32 TotalDotDamage = 0;
	int32 TotalDotTicks = 0;
	int32 TotalHeals = 0;
	int32 TotalSlows = 0;
	int32 TotalBuffs = 0;
	int32 TotalStuns = 0;
	int32 TotalEnhanced = 0;
};
