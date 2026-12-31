#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/AoaCombatFormulas.h"
#include "AoaAttributeComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAoaDamaged, int32 /*Delta*/, int32 /*NewHP*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnAoaDied, class UAoaAttributeComponent* /*Victim*/);
DECLARE_MULTICAST_DELEGATE(FOnAoaAttributesChanged);

/**
 * Atributos, vida e mana (U05/U07) — base + modificadores de equipamento (derivados), clamp de vida/mana,
 * dano com mitigacao, morte com evento unico (OnDeath broadcast somente na transicao vivo -> morto).
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class UAoaAttributeComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaAttributeComponent();

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void SetBaseAttributes(const FAoaAttrSet& InBase, bool bRefillVitals = false);

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void SetDefaultBaseAttributes(int32 MaxHP, int32 MaxMana, int32 Attack, int32 Defense, bool bRefillVitals = true);

	/** Modificadores derivados do equipamento (recalculados a cada mudanca; nunca acumulam). */
	void SetEquipmentMods(const FAoaAttrMods& Mods);

	/** Bonus derivados da Arvore Master (recalculados a cada mudanca; nunca acumulam). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void SetMasterMods(const FAoaAttrMods& InMods, const FAoaPrimaryAttrs& InPrimary);

	/** Atributos primarios base (config runtime.json -> master_tree base_*). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void SetBasePrimary(const FAoaPrimaryAttrs& InBase);

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaPrimaryAttrs GetBasePrimary() const { return BasePrimary; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaAttrMods GetMasterMods() const { return MasterMods; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaPrimaryAttrs GetMasterPrimary() const { return MasterPrimary; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaPrimaryAttrs GetEffectivePrimary() const;
	const FAoaPrimaryAttrs& GetAssignedPoints() const { return AssignedPoints; }
	void SetAssignedPoints(const FAoaPrimaryAttrs& InPoints);

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetEffectiveStrength() const { return GetEffectivePrimary().Strength; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetEffectiveDexterity() const { return GetEffectivePrimary().Dexterity; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetEffectiveVitality() const { return GetEffectivePrimary().Vitality; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetEffectiveEnergy() const { return GetEffectivePrimary().Energy; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetEffectiveLeadership() const { return GetEffectivePrimary().Leadership; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaAttrSet GetBaseAttributes() const { return Base; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaAttrMods GetEquipmentMods() const { return Mods; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	FAoaAttrSet GetEffectiveAttributes() const
	{
		FAoaAttrSet E = AoaCombatFormulas::Combine(Base, Mods);
		E.MaxHP = FMath::Max(1, E.MaxHP + MasterMods.MaxHP);
		E.MaxMana = FMath::Max(0, E.MaxMana + MasterMods.MaxMana);
		E.Attack = FMath::Max(0, E.Attack + MasterMods.Attack);
		E.Defense = FMath::Max(0, E.Defense + MasterMods.Defense);
		// Conversao local de pontos adicionais. Nao conta a base ou a arvore Master duas vezes.
		E.Attack += AssignedPoints.Strength;
		E.Defense += AssignedPoints.Dexterity;
		E.MaxHP += 2 * AssignedPoints.Vitality;
		E.MaxMana += 2 * AssignedPoints.Energy;
		E.Attack = FMath::Max(0, E.Attack + TempAttackBonus);
		E.Defense = FMath::Max(0, E.Defense + TempDefenseBonus);
		return E;
	}

	/** Bonus/penalidades temporarias de skill (buffs/debuffs com duracao; removidos pelo UAoaSkillEffectSubsystem). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void AddTempAttack(int32 Delta);

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void AddTempDefense(int32 Delta);

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetTempAttackBonus() const { return TempAttackBonus; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetTempDefenseBonus() const { return TempDefenseBonus; }

	/** Atalho Blueprint/Python para aplicar dano com os parametros padrao (testes de cura/efeitos). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 DevApplyDamage(int32 RawDamage) { return ApplyIncomingDamage(RawDamage, FAoaCombatParams()); }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetMaxHP() const { return GetEffectiveAttributes().MaxHP; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetMaxMana() const { return GetEffectiveAttributes().MaxMana; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetEffectiveAttack() const { return GetEffectiveAttributes().Attack; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetEffectiveDefense() const { return GetEffectiveAttributes().Defense; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetCurrentHP() const { return CurrentHP; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetCurrentMana() const { return CurrentMana; }

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	bool IsAlive() const { return bAlive; }

	/** Dano previsto por esta formula (sem mutacao) para o dano bruto informado. */
	int32 PreviewIncomingDamage(int32 RawDamage, const FAoaCombatParams& Params = FAoaCombatParams()) const;

	/**
	 * Aplica dano bruto com mitigacao pela defesa efetiva e clamp em [0, MaxHP].
	 * Retorno = dano efetivamente aplicado (HP perdido). Em morte: OnDeath emitido UMA vez.
	 */
	int32 ApplyIncomingDamage(int32 RawDamage, const FAoaCombatParams& Params = FAoaCombatParams(),
		TWeakObjectPtr<AActor> Source = {});

	/** Preserva o autor do golpe mesmo quando a morte e notificada dentro da aplicacao do dano. */
	int32 ApplyFinalDamageFrom(int32 FinalDamage, TWeakObjectPtr<AActor> Source);
	TWeakObjectPtr<AActor> GetKillingSource() const { return KillingSource; }

	/** Aplica dano ja mitigado (ex.: ataque com Ignore Defense da Arvore Master) com o mesmo tratamento de vida/morte. */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 ApplyFinalDamage(int32 FinalDamage);

	/** Gasta mana somente se 0 <= Cost <= mana atual; falha sem mutacao. */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	bool TrySpendMana(int32 Cost);

	/** Recupera mana com clamp em MaxMana (retorna valor efetivamente recuperado). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 RestoreMana(int32 Amount);

	/** Cura com clamp em MaxHP; morto nao e curado (retorna 0). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 Heal(int32 Amount);

	/** Repoe vida e mana aos maximos efetivos (sem alterar estado vivo/morto). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void RefillVitals();

	/** Revive com vida/mana cheios (fixture de sessao/nova sessao). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void ReviveFull();

	/** Helper de teste/depuracao: leva a vida a 0 imediatamente (dispara OnDamaged/OnDeath uma unica vez). */
	UFUNCTION(BlueprintCallable, Category = "Attributes")
	void ForceKill();

	UFUNCTION(BlueprintCallable, Category = "Attributes")
	int32 GetOverkill() const { return LastOverkill; }

	FOnAoaDamaged OnDamaged;
	FOnAoaDied OnDeath;
	FOnAoaAttributesChanged OnAttributesChanged;

protected:
	FAoaAttrSet Base;
	FAoaAttrMods Mods;
	FAoaAttrMods MasterMods;
	FAoaPrimaryAttrs BasePrimary;
	FAoaPrimaryAttrs MasterPrimary;
	FAoaPrimaryAttrs AssignedPoints;
	int32 CurrentHP = 100;
	int32 CurrentMana = 60;
	bool bAlive = true;
	int32 LastOverkill = 0;
	TWeakObjectPtr<AActor> KillingSource;
	int32 TempAttackBonus = 0;
	int32 TempDefenseBonus = 0;
};
