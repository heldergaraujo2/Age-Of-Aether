#include "Combat/AoaCombatComponent.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatVisibility.h"
#include "Combat/AoaEnemyActor.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Combat/AoaSkillEffectSubsystem.h"
#include "Character/AoaCharacter.h"
#include "World/AoaMasterSkillSubsystem.h"
#include "Progression/AoaProgressionComponent.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"

UAoaCombatComponent::UAoaCombatComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Skills = FAoaSkillRegistry::GetDefaults();
}

UAoaAttributeComponent* UAoaCombatComponent::GetOwnerAttributes() const
{
	AActor* Owner = GetOwner();
	return Owner ? Owner->FindComponentByClass<UAoaAttributeComponent>() : nullptr;
}

bool UAoaCombatComponent::IsSelfCast(FName SkillId) const
{
	const auto* Def = FindSkill(SkillId);
	const auto* System = GetWorld() ? GetWorld()->GetSubsystem<UAoaSkillEffectSubsystem>() : nullptr;
	const auto* Rule = System && Def ? System->MatchRule(*Def) : nullptr;
	return Rule && Rule->bNoDamage &&
		(Rule->Type == TEXT("buff_attack") || Rule->Type == TEXT("buff_defense") || Rule->Type == TEXT("heal_self"));
}

const FAoaSkillDef* UAoaCombatComponent::FindSkill(FName SkillId) const
{
	for (const FAoaSkillDef& S : Skills)
	{
		if (S.SkillId == SkillId) { return &S; }
	}
	// fallback para o registro global (ex.: skill recem-recarregada de skills.json)
	if (const FAoaSkillDef* Global = FAoaSkillRegistry::Find(SkillId)) { return Global; }
	return nullptr;
}

void UAoaCombatComponent::ReloadSkills()
{
	Skills = FAoaSkillRegistry::GetDefaults();
}

namespace
{
	bool AoaIsClassSkillForLearning(const FAoaSkillDef& S, int32 ClassIndex)
	{
		if (ClassIndex < 0 || ClassIndex > 6) { return false; }
		if (S.SkillId.IsNone() || S.SkillId == FAoaSkillRegistry::BasicAttackId) { return false; }
		return (S.ClassMask & (1 << ClassIndex)) != 0;
	}
}

int32 UAoaCombatComponent::LearnAllClassSkills(int32 ClassIndex)
{
	if (ClassIndex < 0 || ClassIndex > 6) { return 0; }
	if (Skills.Num() == 0) { ReloadSkills(); }
	int32 Added = 0;
	for (const FAoaSkillDef& S : Skills)
	{
		if (!AoaIsClassSkillForLearning(S, ClassIndex)) { continue; }
		if (!LearnedSkills.Contains(S.SkillId))
		{
			LearnedSkills.Add(S.SkillId);
			++Added;
		}
	}
	return Added;
}

int32 UAoaCombatComponent::GetClassSkillCount(int32 ClassIndex) const
{
	if (ClassIndex < 0 || ClassIndex > 6) { return 0; }
	const TArray<FAoaSkillDef>& All = Skills.Num() > 0 ? Skills : FAoaSkillRegistry::GetDefaults();
	int32 Total = 0;
	for (const FAoaSkillDef& S : All)
	{
		if (AoaIsClassSkillForLearning(S, ClassIndex)) { ++Total; }
	}
	return Total;
}

int32 UAoaCombatComponent::GetLearnedClassSkillCount(int32 ClassIndex) const
{
	if (ClassIndex < 0 || ClassIndex > 6) { return 0; }
	const TArray<FAoaSkillDef>& All = Skills.Num() > 0 ? Skills : FAoaSkillRegistry::GetDefaults();
	int32 Total = 0;
	for (const FAoaSkillDef& S : All)
	{
		if (AoaIsClassSkillForLearning(S, ClassIndex) && LearnedSkills.Contains(S.SkillId)) { ++Total; }
	}
	return Total;
}

bool UAoaCombatComponent::HasAllClassSkills(int32 ClassIndex) const
{
	if (ClassIndex < 0 || ClassIndex > 6) { return false; }
	const TArray<FAoaSkillDef>& All = Skills.Num() > 0 ? Skills : FAoaSkillRegistry::GetDefaults();
	int32 Total = 0;
	for (const FAoaSkillDef& S : All)
	{
		if (!AoaIsClassSkillForLearning(S, ClassIndex)) { continue; }
		++Total;
		if (!LearnedSkills.Contains(S.SkillId)) { return false; }
	}
	return Total > 0;
}

bool UAoaCombatComponent::TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaCombatResult& OutResult)
{
	if (!OpId.IsValid()) { return false; }
	if (const FProcessedCombatOp* Found = ProcessedOps.Find(OpId))
	{
		if (Found->Signature == Signature)
		{
			OutResult = Found->Result;
			OutResult.Detail += TEXT(" (replay idempotente)");
			return true;
		}
		OutResult = FAoaCombatResult::MakeError(EAoaCombatOp::DuplicateConflict, TEXT("OpId reutilizado com pedido diferente"));
		return true;
	}
	return false;
}

void UAoaCombatComponent::RecordOp(const FGuid& OpId, const FString& Signature, const FAoaCombatResult& Result)
{
	if (!OpId.IsValid()) { return; }
	FProcessedCombatOp Entry; Entry.Result = Result; Entry.Signature = Signature;
	ProcessedOps.Add(OpId, Entry);
	OpOrder.Add(OpId);
	while (OpOrder.Num() > 64)
	{
		ProcessedOps.Remove(OpOrder[0]);
		OpOrder.RemoveAt(0);
	}
}

FAoaCombatResult UAoaCombatComponent::ExecuteAttack(FName SkillId, AActor* Target, double NowSeconds, const FGuid& OpId, int32 ExpectedRevision)
{
	const FString Sig = FString::Printf(TEXT("Attack|%s|%s"), *SkillId.ToString(), Target ? *Target->GetName() : TEXT("none"));
	FAoaCombatResult Replay;
	if (TryReplayOp(OpId, Sig, Replay)) { return Replay; }

	AActor* Owner = GetOwner();
	if (!IsValid(Owner) || !IsValid(Target) || !FMath::IsFinite(NowSeconds) || NowSeconds < 0.0)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::InvalidRequest, TEXT("atacante/alvo/relogio invalido"));
	}
	if (ExpectedRevision >= 0 && ExpectedRevision != Revision)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::RevisionConflict, FString::Printf(TEXT("revisao esperada %d != atual %d"), ExpectedRevision, Revision));
	}
	UAoaAttributeComponent* AttackerAttrs = GetOwnerAttributes();
	if (!AttackerAttrs)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::InvalidAttacker, TEXT("atacante sem atributos"));
	}
	if (!AttackerAttrs->IsAlive())
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::AttackerDead, TEXT("atacante morto"));
	}
	const FAoaSkillDef* Skill = FindSkill(SkillId);
	if (!Skill)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::InvalidSkill, FString::Printf(TEXT("habilidade desconhecida: %s"), *SkillId.ToString()));
	}
	// Filtro por classe e nivel (skills originais: skills.json colunas classes/reqLevel)
	if (Skill->ClassMask != 0)
	{
		if (const AAoaCharacter* Char = Cast<AAoaCharacter>(Owner))
		{
			const int32 AttackerClass = Char->GetCharacterClassIndex();
			if (AttackerClass >= 0 && AttackerClass < 7)
			{
				if ((Skill->ClassMask & (1 << AttackerClass)) == 0)
				{
					return FAoaCombatResult::MakeError(EAoaCombatOp::ClassRestricted,
						FString::Printf(TEXT("classe %s nao pode usar %s (%s)"), *AAoaCharacter::ClassCodeFromIndex(AttackerClass), *Skill->DisplayName.ToString(), *SkillId.ToString()));
				}
				// UE-CP-120: Tomo de Magias - skills aprendidas nao exigem nivel/energia/lideranca (classe continua obrigatoria)
				const bool bLearned = LearnedSkills.Contains(SkillId);
				int32 AttackerLevel = 0;
				if (const UAoaProgressionComponent* Prog = Char->GetProgression()) { AttackerLevel = Prog->GetLevel(); }
				if (!bLearned && AttackerLevel > 0 && AttackerLevel < Skill->RequireLevel)
				{
					return FAoaCombatResult::MakeError(EAoaCombatOp::LevelTooLow,
						FString::Printf(TEXT("nivel %d < requerido %d para %s (%s)"), AttackerLevel, Skill->RequireLevel, *Skill->DisplayName.ToString(), *SkillId.ToString()));
				}
			}
			// requisitos de energia/lideranca da skill (Skill.txt ReqEnergy/ReqLeadership) contra o eff. primario
			if (!LearnedSkills.Contains(SkillId) && (Skill->RequireEnergy > 0 || Skill->RequireLeadership > 0))
			{
				const FAoaPrimaryAttrs P = Char->GetEffectivePrimaryStats();
				if (Skill->RequireEnergy > 0 && P.Energy < Skill->RequireEnergy)
				{
					return FAoaCombatResult::MakeError(EAoaCombatOp::RequirementsNotMet,
						FString::Printf(TEXT("energia %d < requerida %d para %s (%s)"), P.Energy, Skill->RequireEnergy, *Skill->DisplayName.ToString(), *SkillId.ToString()));
				}
				if (Skill->RequireLeadership > 0 && P.Leadership < Skill->RequireLeadership)
				{
					return FAoaCombatResult::MakeError(EAoaCombatOp::RequirementsNotMet,
						FString::Printf(TEXT("lideranca %d < requerida %d para %s (%s)"), P.Leadership, Skill->RequireLeadership, *Skill->DisplayName.ToString(), *SkillId.ToString()));
				}
			}
		}
	}
	UAoaAttributeComponent* TargetAttrs = Target->FindComponentByClass<UAoaAttributeComponent>();
	const bool bSelfCast = Target == Owner && IsSelfCast(SkillId);
	if ((Target == Owner && !bSelfCast) || !TargetAttrs)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::InvalidTarget, TEXT("alvo invalido"));
	}
	if (!TargetAttrs->IsAlive())
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::TargetDead, TEXT("alvo morto"));
	}

	// alcance (distancia entre atores)
	const double Dist = FVector::Dist(Owner->GetActorLocation(), Target->GetActorLocation());
	if (Dist > static_cast<double>(Skill->RangeCm) + 0.01)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::OutOfRange, FString::Printf(TEXT("distancia %.1f cm > alcance %.1f cm"), Dist, Skill->RangeCm));
	}

	// linha de visao: trace de visibilidade ignorando atacante e alvo
	if (UWorld* World = Owner->GetWorld())
	{
		const FVector Start = Owner->GetActorLocation() + FVector(0.f, 0.f, 50.f);
		const FVector End = Target->GetActorLocation() + FVector(0.f, 0.f, 50.f);
		FHitResult Hit;
		if (!bSelfCast && AoaCombatVisibility::IsBlocked(*World, Start, End, Owner, Target, Hit))
		{
			return FAoaCombatResult::MakeError(EAoaCombatOp::LineOfSightBlocked,
				FString::Printf(TEXT("linha de visao bloqueada por %s"), *GetNameSafe(Hit.GetActor())));
		}
	}

	// UE-CP-109: bloqueio de dano PvP em area segura / mapa NonPK / nivel minimo (duelo ativo permitido)
	if (const AAoaCharacter* AttackerChar = Cast<AAoaCharacter>(Owner))
	{
		if (const AAoaCharacter* TargetChar = Cast<AAoaCharacter>(Target))
		{
			FString PvpBlockReason;
			if (!bSelfCast && !AttackerChar->CanDealPvpDamageTo(TargetChar, &PvpBlockReason))
			{
				return FAoaCombatResult::MakeError(EAoaCombatOp::PvpBlocked, FString::Printf(TEXT("pvp bloqueado: %s"), *PvpBlockReason));
			}
		}
	}

	// Arvore Master no combate: dano % por skill (Improved/Enhanced/Mastered), criticos, reducoes
	FAoaMasterCombatEffects MCE;
	if (const AAoaCharacter* MasterChar = Cast<AAoaCharacter>(Owner))
	{
		if (UWorld* OwnerWorldTmp = Owner->GetWorld())
		{
			if (UAoaMasterSkillSubsystem* Mt = OwnerWorldTmp->GetSubsystem<UAoaMasterSkillSubsystem>())
			{
				Mt->ComputeCombatEffects(const_cast<AAoaCharacter*>(MasterChar), MCE);
			}
		}
	}
	const double ManaRed = FMath::Clamp(static_cast<double>(MCE.ManaCostReductionPct), 0.0, 95.0);
	const int32 ManaCost = FMath::Max(0, FMath::RoundToInt(static_cast<double>(Skill->ManaCost) * (1.0 - ManaRed / 100.0)));
	const double CdRed = FMath::Clamp(static_cast<double>(MCE.CooldownReductionPct), 0.0, 95.0);
	const double EffectiveCooldown = FMath::Max(0.0, Skill->CooldownSeconds * (1.0 - CdRed / 100.0));

	// recurso e recarga
	if (AttackerAttrs->GetCurrentMana() < ManaCost)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::InsufficientMana, FString::Printf(TEXT("mana %d < custo %d"), AttackerAttrs->GetCurrentMana(), ManaCost));
	}
	const double ReadyAt = CooldownReadyAt.FindRef(SkillId);
	if (NowSeconds + 1e-6 < ReadyAt)
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::OnCooldown, FString::Printf(TEXT("recarga ativa por %.3f s"), ReadyAt - NowSeconds));
	}

	// commit: mana, recarga, dano (resolucao imediata no dominio; clipe/VFX nao controlam timing)
	if (!AttackerAttrs->TrySpendMana(ManaCost))
	{
		return FAoaCombatResult::MakeError(EAoaCombatOp::InsufficientMana, TEXT("falha ao gastar mana"));
	}
	const double NewReadyAt = NowSeconds + EffectiveCooldown;
	CooldownReadyAt.Add(SkillId, NewReadyAt);

	UWorld* OwnerWorld = Owner->GetWorld();
	UAoaSkillEffectSubsystem* EffectSys = OwnerWorld ? OwnerWorld->GetSubsystem<UAoaSkillEffectSubsystem>() : nullptr;
	const FAoaSkillEffectRule* EffectRule = EffectSys ? EffectSys->MatchRule(*Skill) : nullptr;
	float ClassRate = 1.f;
	if (const AAoaCharacter* Attacker = Cast<AAoaCharacter>(Owner))
	{
		const bool bPlayerTarget = Target->IsA<AAoaCharacter>();
		if ((bPlayerTarget || Target->IsA<AAoaEnemyActor>()) && GetWorld())
		{
			if (const auto* Config = GetWorld()->GetSubsystem<UAoaGameDataSubsystem>())
			{
				const FString RateKey = AAoaCharacter::ClassCodeFromIndex(Attacker->GetCharacterClassIndex()) +
					(bPlayerTarget ? TEXT("DamageRatePvP") : TEXT("DamageRatePvM"));
				const FString Value = Config->GetServerConfigValue(TEXT("game_server.character"), TEXT("GameServerInfo"), RateKey, TEXT("100"));
				if (Value.IsNumeric()) { ClassRate = FMath::Clamp(FCString::Atof(*Value), 0.f, 1000.f) / 100.f; }
			}
		}
	}
	const bool bNoDamage = ClassRate <= 0.f || (EffectRule && EffectRule->bNoDamage);

	const int32 AttackPower = AttackerAttrs->GetEffectiveAttack();
	const float SkillPct = MCE.GetSkillDamagePct(Skill->MuSkillId);
	const float MasterMult = Skill->DamageMultiplier * (1.0f + FMath::Max(0.f, SkillPct) / 100.0f);
	int32 Raw = bNoDamage ? 0 : AoaCombatFormulas::ComputeRawDamage(AttackPower, MasterMult * ClassRate);
	bool bCrit = false, bDouble = false, bExcellent = false, bIgnore = false;
	// rolagem deterministica por ataque (revisao + skill + atacante + alvo): testes reproduziveis
	const uint32 AttackSeed = static_cast<uint32>(HashCombine(HashCombine(GetTypeHash(SkillId), GetTypeHash(Owner->GetName())), HashCombine(GetTypeHash(Target->GetName()), static_cast<uint32>(Revision) * 7919u + 17u)));
	if (Raw > 0 && (MCE.CriticalDamageRate > 0.f || MCE.DoubleDamageRate > 0.f || MCE.ExcellentDamageRate > 0.f || MCE.IgnoreDefenseRate > 0.f))
	{
		FRandomStream Rng(static_cast<int32>(AttackSeed & 0x7FFFFFFFu));
		bIgnore = MCE.IgnoreDefenseRate > 0.f && (Rng.FRand() * 100.f) < MCE.IgnoreDefenseRate;
		bExcellent = MCE.ExcellentDamageRate > 0.f && (Rng.FRand() * 100.f) < MCE.ExcellentDamageRate;
		bCrit = MCE.CriticalDamageRate > 0.f && (Rng.FRand() * 100.f) < MCE.CriticalDamageRate;
		bDouble = MCE.DoubleDamageRate > 0.f && (Rng.FRand() * 100.f) < MCE.DoubleDamageRate;
		double Bonus = 1.0;
		if (bExcellent) { Bonus *= 1.2; }
		if (bCrit) { Bonus *= 1.5; }
		if (bDouble) { Bonus *= 2.0; }
		if (Bonus > 1.0) { Raw = FMath::Max(1, FMath::RoundToInt(static_cast<double>(Raw) * Bonus)); }
	}
	const int32 TargetHPBefore = TargetAttrs->GetCurrentHP();
	int32 Applied = 0;
	if (!bNoDamage)
	{
		if (bIgnore)
		{
			const int32 FinalNoDef = AoaCombatFormulas::ComputeFinalDamage(Raw, 0, Params.DefenseConstantK, Params.MinDamage);
			Applied = TargetAttrs->ApplyFinalDamageFrom(FinalNoDef, Owner);
		}
		else
		{
			Applied = TargetAttrs->ApplyIncomingDamage(Raw, Params, Owner);
		}
	}
	const bool bKilled = TargetHPBefore > 0 && !TargetAttrs->IsAlive();

	++Revision;
	FAoaCombatResult Result = FAoaCombatResult::MakeOk();
	Result.SkillId = SkillId;
	Result.RawDamage = Raw;
	Result.FinalDamage = Applied;
	Result.ManaSpent = ManaCost;
	Result.CooldownReadyAt = NewReadyAt;
	Result.bKilled = bKilled;
	Result.Revision = Revision;
	Result.bMasterCritical = bCrit;
	Result.bMasterDoubleDamage = bDouble;
	Result.bMasterExcellentDamage = bExcellent;
	Result.bMasterIgnoreDefense = bIgnore;
	Result.MasterSkillDamagePct = SkillPct;
	Result.EffectiveManaCost = ManaCost;
	Result.EffectiveCooldown = EffectiveCooldown;
	// UE-CP-110: reflexo total do defensor (MasterSkillTree.cpp 316/594 -> FullDamageReflectRate; Attack.cpp 870)
	if (Result.FinalDamage > 0 && Target != Owner)
	{
		if (const AAoaCharacter* TargetChar = Cast<AAoaCharacter>(Target))
		{
			FAoaMasterCombatEffects TargetMCE;
			if (UWorld* TW = TargetChar->GetWorld())
			{
				if (UAoaMasterSkillSubsystem* Mt = TW->GetSubsystem<UAoaMasterSkillSubsystem>())
				{
					Mt->ComputeCombatEffects(const_cast<AAoaCharacter*>(TargetChar), TargetMCE);
				}
			}
			Result.MasterReflectRate = TargetMCE.ReflectDamagePct;
			if (TargetMCE.ReflectDamagePct > 0.f)
			{
				FRandomStream ReflectRng(static_cast<int32>(HashCombine(AttackSeed, 0x5A17u) & 0x7FFFFFFFu));
				const float ReflectRoll = ReflectRng.FRandRange(0.f, 100.f);
				if (TargetMCE.ReflectDamagePct >= 100.f - KINDA_SMALL_NUMBER || ReflectRoll < TargetMCE.ReflectDamagePct)
				{
					Result.bMasterReflectProc = true;
					Result.MasterReflectDamage = AttackerAttrs->ApplyFinalDamageFrom(Result.FinalDamage, Target);
				}
			}
		}
	}
	if (EffectSys)
	{
		Result.EffectText = EffectSys->ApplySkillEffect(Owner, Target, *Skill, Result.FinalDamage, AttackerAttrs, TargetAttrs, static_cast<int32>(AttackSeed));
	}
	RecordOp(OpId, Sig, Result);

	// eventos (apresentacao/animacao/VFX sao ouvintes; falha visual nao altera o resultado)
	OnAttackExecuted.Broadcast(Result);
	OnHitImpact.Broadcast(Target, Result);
	if (bKilled)
	{
		OnDeathEvent.Broadcast(Target);
	}
	return Result;
}

bool UAoaCombatComponent::IsSkillReady(FName SkillId, double NowSeconds) const
{
	return NowSeconds + 1e-6 >= CooldownReadyAt.FindRef(SkillId);
}

double UAoaCombatComponent::GetCooldownRemaining(FName SkillId, double NowSeconds) const
{
	return FMath::Max(0.0, CooldownReadyAt.FindRef(SkillId) - NowSeconds);
}

FString UAoaCombatComponent::DebugDump(double NowSeconds) const
{
	UAoaAttributeComponent* A = GetOwnerAttributes();
	FString Out = FString::Printf(TEXT("combat rev=%d atk=%d def=%d hp=%d/%d mana=%d/%d alive=%d\n"),
		Revision, A ? A->GetEffectiveAttack() : 0, A ? A->GetEffectiveDefense() : 0,
		A ? A->GetCurrentHP() : 0, A ? A->GetMaxHP() : 0, A ? A->GetCurrentMana() : 0, A ? A->GetMaxMana() : 0,
		A && A->IsAlive() ? 1 : 0);
	for (const FAoaSkillDef& S : Skills)
	{
		Out += FString::Printf(TEXT("  skill %s cost=%d cd=%.2f mult=%.2f range=%.0f ready=%.2f\n"),
			*S.SkillId.ToString(), S.ManaCost, S.CooldownSeconds, S.DamageMultiplier, S.RangeCm, GetCooldownRemaining(S.SkillId, NowSeconds));
	}
	return Out;
}
