#include "Combat/AoaSkillEffectSubsystem.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "Character/AoaCharacter.h"
#include "World/AoaMasterSkillSubsystem.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Stats/Stats.h"

namespace
{
	TSharedPtr<FJsonObject> SeReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	FString SeStr(const TSharedPtr<FJsonObject>& O, const TCHAR* K, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::String) { return V->AsString(); }
		return Def;
	}

	double SeNum(const TSharedPtr<FJsonObject>& O, const TCHAR* K, double Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}

	bool SeBool(const TSharedPtr<FJsonObject>& O, const TCHAR* K, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}

	void SeIntArray(const TSharedPtr<FJsonObject>& O, const TCHAR* K, TArray<int32>& Out)
	{
		if (!O.IsValid()) { return; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid() || V->Type != EJson::Array) { return; }
		for (const TSharedPtr<FJsonValue>& E : V->AsArray())
		{
			if (!E.IsValid()) { continue; }
			if (E->Type == EJson::Number) { Out.Add(static_cast<int32>(E->AsNumber())); }
			else if (E->Type == EJson::String) { Out.Add(FCString::Atoi(*E->AsString())); }
		}
	}

	void SeStrArray(const TSharedPtr<FJsonObject>& O, const TCHAR* K, TArray<FString>& Out)
	{
		if (!O.IsValid()) { return; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid() || V->Type != EJson::Array) { return; }
		for (const TSharedPtr<FJsonValue>& E : V->AsArray())
		{
			if (E.IsValid() && E->Type == EJson::String && !E->AsString().IsEmpty()) { Out.Add(E->AsString().ToLower()); }
		}
	}
}

TStatId UAoaSkillEffectSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaSkillEffectSubsystem, STATGROUP_Tickables);
}

void UAoaSkillEffectSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	ReloadConfig();
}

void UAoaSkillEffectSubsystem::Deinitialize()
{
	Active.Reset();
	Rules.Reset();
	Super::Deinitialize();
}

void UAoaSkillEffectSubsystem::ReloadConfig()
{
	Rules.Reset();
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("skill_effects.json"));
	const TSharedPtr<FJsonObject> Root = SeReadJson(Path);
	if (!Root.IsValid()) { return; }
	const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("rules"));
	if (!Arr.IsValid() || Arr->Type != EJson::Array) { return; }
	for (const TSharedPtr<FJsonValue>& RV : Arr->AsArray())
	{
		const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
		if (!RO.IsValid()) { continue; }
		FAoaSkillEffectRule R;
		R.Id = SeStr(RO, TEXT("id"), TEXT("rule"));
		R.Type = SeStr(RO, TEXT("type")).ToLower();
		SeIntArray(RO, TEXT("match_skill_ids"), R.SkillIds);
		SeIntArray(RO, TEXT("match_effect_ids"), R.EffectIds);
		SeStrArray(RO, TEXT("match_name_contains"), R.NameContains);
		R.DamagePercent = SeNum(RO, TEXT("damage_percent"), 0.0);
		R.FlatDamage = static_cast<int32>(SeNum(RO, TEXT("flat_damage"), 0.0));
		R.Duration = FMath::Max(0.0, SeNum(RO, TEXT("duration"), 0.0));
		R.Interval = FMath::Clamp(SeNum(RO, TEXT("interval"), 1.0), 0.1, 60.0);
		R.Amount = static_cast<int32>(SeNum(RO, TEXT("amount"), 0.0));
		R.PercentOfAttack = SeNum(RO, TEXT("percent_of_attack"), 0.0);
		R.PercentOfDefense = SeNum(RO, TEXT("percent_of_defense"), 0.0);
		R.PercentOfMax = SeNum(RO, TEXT("percent_of_max"), 0.0);
		R.FlatHeal = static_cast<int32>(SeNum(RO, TEXT("flat_heal"), 0.0));
		R.bNoDamage = SeBool(RO, TEXT("no_damage"), false);
		R.Label = SeStr(RO, TEXT("label"), R.Id);
		if (!R.Type.IsEmpty()) { Rules.Add(MoveTemp(R)); }
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SkillEffects]: regras carregadas=%d (%s)"), Rules.Num(), *Path);
}

const FAoaSkillEffectRule* UAoaSkillEffectSubsystem::MatchRule(const FAoaSkillDef& Skill) const
{
	const FString NameLower = Skill.DisplayName.ToString().ToLower();
	for (const FAoaSkillEffectRule& R : Rules)
	{
		if (R.SkillIds.Num() == 0 && R.EffectIds.Num() == 0 && R.NameContains.Num() == 0) { continue; }
		bool bHit = false;
		if (R.SkillIds.Num() > 0 && Skill.MuSkillId > 0 && R.SkillIds.Contains(Skill.MuSkillId)) { bHit = true; }
		if (!bHit && R.EffectIds.Num() > 0 && Skill.EffectId > 0 && R.EffectIds.Contains(Skill.EffectId)) { bHit = true; }
		if (!bHit && R.NameContains.Num() > 0)
		{
			for (const FString& Sub : R.NameContains)
			{
				if (!Sub.IsEmpty() && NameLower.Contains(Sub)) { bHit = true; break; }
			}
		}
		if (bHit) { return &R; }
	}
	return nullptr;
}

FString UAoaSkillEffectSubsystem::ApplySkillEffect(AActor* Attacker, AActor* Target, const FAoaSkillDef& Skill, int32 FinalDamage, UAoaAttributeComponent* AttackerAttrs, UAoaAttributeComponent* TargetAttrs, int32 ProcSeed)
{
	// UE-CP-110: procs Enhanced da Arvore Master (MasterSkillTree.h/SkillManager.cpp originais):
	//  393 Ice Storm Enhanced -> imobiliza 3s (substitui o slow base); 514 Fire Burst / 516 Earthquake -> atordoa 2s.
	FString MasterText;
	if (Attacker && Target && Skill.MuSkillId > 0)
	{
		if (const AAoaCharacter* AttackerChar = Cast<AAoaCharacter>(Attacker))
		{
			UWorld* MW = GetWorld();
			UAoaMasterSkillSubsystem* Mt = MW ? MW->GetSubsystem<UAoaMasterSkillSubsystem>() : nullptr;
			if (Mt)
			{
				FAoaMasterCombatEffects MCE;
				Mt->ComputeCombatEffects(const_cast<AAoaCharacter*>(AttackerChar), MCE);
				float Rate = 0.f; const TCHAR* EffId = nullptr; double Dur = 0.0;
				if (Skill.MuSkillId == 39) { Rate = MCE.IceStormEnhancedRate; EffId = TEXT("ice_storm_enhanced"); Dur = 3.0; }
				else if (Skill.MuSkillId == 61) { Rate = MCE.FireBurstEnhancedRate; EffId = TEXT("fire_burst_enhanced"); Dur = 2.0; }
				else if (Skill.MuSkillId == 62) { Rate = MCE.EarthquakeEnhancedRate; EffId = TEXT("earthquake_enhanced"); Dur = 2.0; }
				if (Rate > 0.f && EffId)
				{
					const uint32 Seed = static_cast<uint32>(HashCombine(static_cast<uint32>(ProcSeed), static_cast<uint32>(Skill.MuSkillId * 7919 + 131)));
					FRandomStream Rng(static_cast<int32>(Seed & 0x7FFFFFFFu));
					const float Roll = Rng.FRandRange(0.f, 100.f);
					const bool bProc = Rate >= 100.f - KINDA_SMALL_NUMBER || Roll < Rate;
					if (bProc)
					{
						if (AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(Target))
						{
							Enemy->ApplyStun(static_cast<float>(Dur));
							FActiveEffect E;
							E.Target = Target;
							E.Type = TEXT("stun");
							E.RuleId = EffId;
							E.Label = (Skill.MuSkillId == 39) ? TEXT("Congelado (Ice Storm Enhanced)") : TEXT("Atordoado (Master Enhanced)");
							E.Remaining = Dur;
							E.Delta = FMath::RoundToInt(Rate);
							Active.Add(MoveTemp(E));
							++TotalStuns;
							++TotalEnhanced;
							MasterText = FString::Printf(TEXT("master=%s proc=1 rate=%.1f roll=%.2f duration=%.1f stun=1"), EffId, Rate, Roll, Dur);
						}
						else
						{
							MasterText = FString::Printf(TEXT("master=%s proc=1 rate=%.1f roll=%.2f sem_stun_para_alvo=1"), EffId, Rate, Roll);
						}
					}
					else
					{
						MasterText = FString::Printf(TEXT("master=%s proc=0 rate=%.1f roll=%.2f"), EffId, Rate, Roll);
					}
				}
			}
		}
	}
	if (Skill.MuSkillId == 39 && MasterText.Contains(TEXT("proc=1")))
	{
		// ApplyIceStormEffect original: Enhanced substitui o slow base por EFFECT_ICE_STORM_ENHANCED (3s).
		LastApplied = MasterText;
		return MasterText;
	}
	const FAoaSkillEffectRule* Rule = MatchRule(Skill);
	if (!Rule)
	{
		if (!MasterText.IsEmpty()) { LastApplied = MasterText; }
		return MasterText;
	}
	UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	if (Rule->Type == TEXT("dot"))
	{
		if (!Target || !TargetAttrs || Rule->Duration <= 0.0) { return FString(); }
		const int32 TickRaw = FMath::Max(1, FMath::RoundToInt(FinalDamage * Rule->DamagePercent / 100.0) + Rule->FlatDamage);
		FActiveEffect E;
		E.Target = Target;
		E.Type = TEXT("dot");
		E.Source = Attacker;
		E.RuleId = Rule->Id;
		E.Label = Rule->Label;
		E.Remaining = Rule->Duration;
		E.Interval = Rule->Interval;
		E.NextTick = Now + Rule->Interval;
		E.TickRaw = TickRaw;
		Active.Add(MoveTemp(E));
		LastApplied = FString::Printf(TEXT("effect=dot(%s) tickRaw=%d interval=%.2f duration=%.1f nextTick=%.2f"), *Rule->Label, TickRaw, Rule->Interval, Rule->Duration, Now + Rule->Interval);
		return LastApplied;
	}
	if (Rule->Type == TEXT("slow"))
	{
		if (!Target || Rule->Duration <= 0.0) { return FString(); }
		AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(Target);
		if (!Enemy) { return FString(); }
		Enemy->SetSlowPercent(FMath::Max(Enemy->GetSlowPercent(), static_cast<float>(Rule->Amount)));
		FActiveEffect E;
		E.Target = Target;
		E.Type = TEXT("slow");
		E.RuleId = Rule->Id;
		E.Label = Rule->Label;
		E.Remaining = Rule->Duration;
		E.Delta = Rule->Amount;
		Active.Add(MoveTemp(E));
		++TotalSlows;
		const FString SlowText = FString::Printf(TEXT("effect=slow(%s) amount=%d%% duration=%.1f targetSlow=%.0f%%"), *Rule->Label, Rule->Amount, Rule->Duration, Enemy->GetSlowPercent());
		LastApplied = MasterText.IsEmpty() ? SlowText : (MasterText + TEXT(" | ") + SlowText);
		return LastApplied;
	}
	if (Rule->Type == TEXT("defense_down"))
	{
		if (!Target || !TargetAttrs || Rule->Duration <= 0.0) { return FString(); }
		const int32 Def = TargetAttrs->GetEffectiveDefense();
		const int32 Delta = FMath::Max(1, FMath::RoundToInt(Def * Rule->Amount / 100.0));
		TargetAttrs->AddTempDefense(-Delta);
		FActiveEffect E;
		E.Target = Target;
		E.Type = TEXT("temp_defense");
		E.RuleId = Rule->Id;
		E.Label = Rule->Label;
		E.Remaining = Rule->Duration;
		E.Delta = -Delta;
		Active.Add(MoveTemp(E));
		++TotalBuffs;
		LastApplied = FString::Printf(TEXT("effect=defense_down(%s) delta=-%d duration=%.1f targetDef=%d->%d"), *Rule->Label, Delta, Rule->Duration, Def, TargetAttrs->GetEffectiveDefense());
		return LastApplied;
	}
	if (Rule->Type == TEXT("buff_attack") || Rule->Type == TEXT("buff_defense"))
	{
		if (!Attacker || !AttackerAttrs || Rule->Duration <= 0.0) { return FString(); }
		const bool bAttack = Rule->Type == TEXT("buff_attack");
		const int32 Base = bAttack ? AttackerAttrs->GetEffectiveAttack() : AttackerAttrs->GetEffectiveDefense();
		const double Pct = bAttack ? Rule->PercentOfAttack : Rule->PercentOfDefense;
		const int32 Delta = FMath::Max(1, FMath::RoundToInt(Base * Pct / 100.0));
		if (bAttack) { AttackerAttrs->AddTempAttack(Delta); } else { AttackerAttrs->AddTempDefense(Delta); }
		FActiveEffect E;
		E.Target = Attacker;
		E.Type = bAttack ? TEXT("temp_attack") : TEXT("temp_defense");
		E.RuleId = Rule->Id;
		E.Label = Rule->Label;
		E.Remaining = Rule->Duration;
		E.Delta = Delta;
		Active.Add(MoveTemp(E));
		++TotalBuffs;
		const int32 After = bAttack ? AttackerAttrs->GetEffectiveAttack() : AttackerAttrs->GetEffectiveDefense();
		LastApplied = FString::Printf(TEXT("effect=%s(%s) delta=+%d duration=%.1f %s=%d->%d"), *Rule->Type, *Rule->Label, Delta, Rule->Duration, bAttack ? TEXT("atk") : TEXT("def"), Base, After);
		return LastApplied;
	}
	if (Rule->Type == TEXT("heal_self"))
	{
		if (!AttackerAttrs) { return FString(); }
		const int32 Requested = FMath::Max(1, FMath::RoundToInt(AttackerAttrs->GetMaxHP() * Rule->PercentOfMax / 100.0) + Rule->FlatHeal);
		const int32 Healed = AttackerAttrs->Heal(Requested);
		++TotalHeals;
		LastApplied = FString::Printf(TEXT("effect=heal_self(%s) healRequested=%d healed=%d hp=%d/%d"), *Rule->Label, Requested, Healed, AttackerAttrs->GetCurrentHP(), AttackerAttrs->GetMaxHP());
		return LastApplied;
	}
	return FString();
}

void UAoaSkillEffectSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Active.Num() == 0) { return; }
	UWorld* World = GetWorld();
	const double Now = World ? World->GetTimeSeconds() : 0.0;
	for (int32 i = Active.Num() - 1; i >= 0; --i)
	{
		FActiveEffect& A = Active[i];
		AActor* T = A.Target.Get();
		UAoaAttributeComponent* Attr = T ? T->FindComponentByClass<UAoaAttributeComponent>() : nullptr;
		if (!T || !Attr) { Active.RemoveAt(i); continue; }
		if (A.Type == TEXT("dot"))
		{
			if (!Attr->IsAlive()) { Active.RemoveAt(i); continue; }
			int32 Guard = 0;
			while (Now + 1e-6 >= A.NextTick && A.Remaining > 0.0 && Attr->IsAlive() && Guard++ < 32)
			{
				const int32 Applied = Attr->ApplyIncomingDamage(A.TickRaw, FAoaCombatParams(), A.Source);
				TotalDotDamage += Applied;
				++TotalDotTicks;
				++A.Ticks;
				A.NextTick += A.Interval;
				A.Remaining -= A.Interval;
			}
			if (A.Remaining <= 0.0 || !Attr->IsAlive()) { Active.RemoveAt(i); }
			continue;
		}
		A.Remaining -= DeltaTime;
		if (A.Remaining <= 0.0)
		{
			if (A.Type == TEXT("temp_attack")) { Attr->AddTempAttack(-A.Delta); }
			else if (A.Type == TEXT("temp_defense")) { Attr->AddTempDefense(-A.Delta); }
			else if (A.Type == TEXT("slow"))
			{
				if (AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(T))
				{
					int32 Strongest = 0;
					for (const FActiveEffect& Other : Active)
					{
						if (Other.Remaining > 0.0 && Other.Target.Get() == T && Other.Type == TEXT("slow"))
						{
							Strongest = FMath::Max(Strongest, Other.Delta);
						}
					}
					Enemy->SetSlowPercent(static_cast<float>(Strongest));
				}
			}
			Active.RemoveAt(i);
		}
	}
}

void UAoaSkillEffectSubsystem::DevClearAll()
{
	DevClearByType(TEXT("all"));
}

void UAoaSkillEffectSubsystem::DevClearByType(const FString& TypeFilter)
{
	const FString Filter = TypeFilter.ToLower();
	const bool bAll = Filter.IsEmpty() || Filter == TEXT("all");
	for (int32 i = Active.Num() - 1; i >= 0; --i)
	{
		FActiveEffect& A = Active[i];
		if (!bAll && A.Type != Filter) { continue; }
		AActor* T = A.Target.Get();
		UAoaAttributeComponent* Attr = T ? T->FindComponentByClass<UAoaAttributeComponent>() : nullptr;
		if (T && Attr)
		{
			if (A.Type == TEXT("temp_attack")) { Attr->AddTempAttack(-A.Delta); }
			else if (A.Type == TEXT("temp_defense")) { Attr->AddTempDefense(-A.Delta); }
			else if (A.Type == TEXT("slow"))
			{
				if (AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(T)) { Enemy->SetSlowPercent(0.f); }
			}
			else if (A.Type == TEXT("stun"))
			{
				if (AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(T)) { Enemy->ClearStun(); }
			}
		}
		Active.RemoveAt(i);
	}
	LastApplied = FString::Printf(TEXT("efeitos ativos limpos (DevClearByType=%s)"), *Filter);
}

FString UAoaSkillEffectSubsystem::GetActiveText() const
{
	FString Out;
	for (const FActiveEffect& A : Active)
	{
		const FString TName = A.Target.IsValid() ? A.Target->GetName() : FString(TEXT("?"));
		Out += FString::Printf(TEXT("[%s %s target=%s rem=%.2f delta=%d tickRaw=%d ticks=%d] "), *A.Type, *A.RuleId, *TName, A.Remaining, A.Delta, A.TickRaw, A.Ticks);
	}
	return Out.IsEmpty() ? FString(TEXT("nenhum")) : Out;
}

FString UAoaSkillEffectSubsystem::GetRulesSummary() const
{
	FString Out = FString::Printf(TEXT("rules=%d | "), Rules.Num());
	for (const FAoaSkillEffectRule& R : Rules)
	{
		FString Sk; for (int32 V : R.SkillIds) { Sk += FString::Printf(TEXT("%d,"), V); }
		FString Ef; for (int32 V : R.EffectIds) { Ef += FString::Printf(TEXT("%d,"), V); }
		Out += FString::Printf(TEXT("%s(%s skills=[%s] effects=[%s] names=[%s] noDamage=%d dur=%.1f) ; "), *R.Id, *R.Type, *Sk, *Ef, *FString::Join(R.NameContains, TEXT(",")), R.bNoDamage ? 1 : 0, R.Duration);
	}
	return Out;
}

FString UAoaSkillEffectSubsystem::GetSummary() const
{
	return FString::Printf(TEXT("rules=%d active=%d dotTicks=%d dotTotalDamage=%d heals=%d slows=%d buffs=%d stuns=%d enhanced=%d | active=%s | last=%s"),
		Rules.Num(), Active.Num(), TotalDotTicks, TotalDotDamage, TotalHeals, TotalSlows, TotalBuffs, TotalStuns, TotalEnhanced, *GetActiveText(), *LastApplied);
}
