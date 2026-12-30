#include "Combat/AoaAttributeComponent.h"

UAoaAttributeComponent::UAoaAttributeComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	CurrentHP = Base.MaxHP;
	CurrentMana = Base.MaxMana;
}

void UAoaAttributeComponent::SetBaseAttributes(const FAoaAttrSet& InBase, bool bRefillVitals)
{
	Base = InBase;
	Base.MaxHP = FMath::Max(1, Base.MaxHP);
	Base.MaxMana = FMath::Max(0, Base.MaxMana);
	Base.Attack = FMath::Max(0, Base.Attack);
	Base.Defense = FMath::Max(0, Base.Defense);
	if (bRefillVitals)
	{
		KillingSource.Reset();
		bAlive = true;
		CurrentHP = GetMaxHP();
		CurrentMana = GetMaxMana();
		LastOverkill = 0;
	}
	else
	{
		CurrentHP = FMath::Clamp(CurrentHP, 0, GetMaxHP());
		CurrentMana = FMath::Clamp(CurrentMana, 0, GetMaxMana());
		if (CurrentHP > 0) { bAlive = true; }
	}
	OnAttributesChanged.Broadcast();
}

void UAoaAttributeComponent::SetDefaultBaseAttributes(int32 MaxHP, int32 MaxMana, int32 Attack, int32 Defense, bool bRefillVitals)
{
	FAoaAttrSet S;
	S.MaxHP = MaxHP; S.MaxMana = MaxMana; S.Attack = Attack; S.Defense = Defense;
	SetBaseAttributes(S, bRefillVitals);
}

void UAoaAttributeComponent::SetEquipmentMods(const FAoaAttrMods& InMods)
{
	Mods = InMods;
	// clamp seguro: mudanca de MaxHP/MaxMana nunca deixa vitals fora da faixa; nao cura nem concede mana
	CurrentHP = FMath::Clamp(CurrentHP, 0, GetMaxHP());
	CurrentMana = FMath::Clamp(CurrentMana, 0, GetMaxMana());
	if (CurrentHP == 0 && bAlive)
	{
		bAlive = false;
		OnDeath.Broadcast(this);
	}
	OnAttributesChanged.Broadcast();
}

void UAoaAttributeComponent::SetMasterMods(const FAoaAttrMods& InMods, const FAoaPrimaryAttrs& InPrimary)
{
	MasterMods = InMods;
	MasterPrimary = InPrimary;
	CurrentHP = FMath::Clamp(CurrentHP, 0, GetMaxHP());
	CurrentMana = FMath::Clamp(CurrentMana, 0, GetMaxMana());
	if (CurrentHP == 0 && bAlive)
	{
		bAlive = false;
		OnDeath.Broadcast(this);
	}
	OnAttributesChanged.Broadcast();
}

void UAoaAttributeComponent::SetBasePrimary(const FAoaPrimaryAttrs& InBase)
{
	BasePrimary.Strength = FMath::Max(0, InBase.Strength);
	BasePrimary.Dexterity = FMath::Max(0, InBase.Dexterity);
	BasePrimary.Vitality = FMath::Max(0, InBase.Vitality);
	BasePrimary.Energy = FMath::Max(0, InBase.Energy);
	BasePrimary.Leadership = FMath::Max(0, InBase.Leadership);
	OnAttributesChanged.Broadcast();
}

void UAoaAttributeComponent::SetAssignedPoints(const FAoaPrimaryAttrs& InPoints)
{
	AssignedPoints = InPoints;
	CurrentHP = FMath::Min(CurrentHP, GetMaxHP());
	CurrentMana = FMath::Min(CurrentMana, GetMaxMana());
	OnAttributesChanged.Broadcast();
}

FAoaPrimaryAttrs UAoaAttributeComponent::GetEffectivePrimary() const
{
	FAoaPrimaryAttrs P;
	P.Strength = FMath::Max(0, BasePrimary.Strength + MasterPrimary.Strength + AssignedPoints.Strength);
	P.Dexterity = FMath::Max(0, BasePrimary.Dexterity + MasterPrimary.Dexterity + AssignedPoints.Dexterity);
	P.Vitality = FMath::Max(0, BasePrimary.Vitality + MasterPrimary.Vitality + AssignedPoints.Vitality);
	P.Energy = FMath::Max(0, BasePrimary.Energy + MasterPrimary.Energy + AssignedPoints.Energy);
	P.Leadership = FMath::Max(0, BasePrimary.Leadership + MasterPrimary.Leadership + AssignedPoints.Leadership);
	return P;
}

void UAoaAttributeComponent::AddTempAttack(int32 Delta)
{
	if (Delta == 0) { return; }
	TempAttackBonus += Delta;
	OnAttributesChanged.Broadcast();
}

void UAoaAttributeComponent::AddTempDefense(int32 Delta)
{
	if (Delta == 0) { return; }
	TempDefenseBonus += Delta;
	OnAttributesChanged.Broadcast();
}

int32 UAoaAttributeComponent::PreviewIncomingDamage(int32 RawDamage, const FAoaCombatParams& Params) const
{
	return AoaCombatFormulas::ComputeFinalDamage(RawDamage, GetEffectiveAttributes().Defense, Params.DefenseConstantK, Params.MinDamage);
}

int32 UAoaAttributeComponent::ApplyIncomingDamage(int32 RawDamage, const FAoaCombatParams& Params, TWeakObjectPtr<AActor> Source)
{
	if (!bAlive || RawDamage <= 0) { return 0; }
	const int32 Final = PreviewIncomingDamage(RawDamage, Params);
	if (Final <= 0) { return 0; }
	return ApplyFinalDamageFrom(Final, Source);
}

int32 UAoaAttributeComponent::ApplyFinalDamage(int32 FinalDamage)
{
	return ApplyFinalDamageFrom(FinalDamage, {});
}

int32 UAoaAttributeComponent::ApplyFinalDamageFrom(int32 FinalDamage, TWeakObjectPtr<AActor> Source)
{
	if (!bAlive || FinalDamage <= 0) { return 0; }
	const int32 Applied = FMath::Min(FinalDamage, CurrentHP);
	LastOverkill = FMath::Max(0, FinalDamage - CurrentHP);
	CurrentHP -= Applied;
	if (CurrentHP == 0) { KillingSource = Source; }
	OnDamaged.Broadcast(Applied, CurrentHP);
	OnAttributesChanged.Broadcast();
	if (CurrentHP <= 0 && bAlive)
	{
		CurrentHP = 0;
		bAlive = false;
		OnDeath.Broadcast(this);
	}
	return Applied;
}

bool UAoaAttributeComponent::TrySpendMana(int32 Cost)
{
	if (Cost < 0 || CurrentMana < Cost) { return false; }
	if (Cost > 0)
	{
		CurrentMana -= Cost;
		OnAttributesChanged.Broadcast();
	}
	return true;
}

int32 UAoaAttributeComponent::RestoreMana(int32 Amount)
{
	if (Amount <= 0) { return 0; }
	const int32 Before = CurrentMana;
	CurrentMana = FMath::Min(GetMaxMana(), CurrentMana + Amount);
	const int32 Delta = CurrentMana - Before;
	if (Delta > 0) { OnAttributesChanged.Broadcast(); }
	return Delta;
}

int32 UAoaAttributeComponent::Heal(int32 Amount)
{
	if (!bAlive || Amount <= 0) { return 0; }
	const int32 Before = CurrentHP;
	CurrentHP = FMath::Min(GetMaxHP(), CurrentHP + Amount);
	const int32 Delta = CurrentHP - Before;
	if (Delta > 0) { OnAttributesChanged.Broadcast(); }
	return Delta;
}

void UAoaAttributeComponent::RefillVitals()
{
	CurrentHP = GetMaxHP();
	CurrentMana = GetMaxMana();
	LastOverkill = 0;
	OnAttributesChanged.Broadcast();
}

void UAoaAttributeComponent::ReviveFull()
{
	KillingSource.Reset();
	bAlive = true;
	CurrentHP = GetMaxHP();
	CurrentMana = GetMaxMana();
	LastOverkill = 0;
	OnAttributesChanged.Broadcast();
}

void UAoaAttributeComponent::ForceKill()
{
	if (!bAlive) { return; }
	KillingSource.Reset();
	const int32 Applied = CurrentHP;
	CurrentHP = 0;
	LastOverkill = 0;
	OnDamaged.Broadcast(Applied, 0);
	OnAttributesChanged.Broadcast();
	bAlive = false;
	OnDeath.Broadcast(this);
}
