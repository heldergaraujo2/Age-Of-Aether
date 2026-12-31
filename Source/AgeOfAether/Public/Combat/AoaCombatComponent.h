#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Combat/AoaCombatFormulas.h"
#include "AoaCombatComponent.generated.h"

class UAoaAttributeComponent;

UENUM(BlueprintType)
enum class EAoaCombatOp : uint8
{
	Ok,
	InvalidRequest,
	InvalidAttacker,
	AttackerDead,
	InvalidTarget,
	TargetDead,
	OutOfRange,
	LineOfSightBlocked,
	InvalidSkill,
	InsufficientMana,
	OnCooldown,
	DuplicateConflict,
	RevisionConflict,
	ClassRestricted,
	LevelTooLow,
	RequirementsNotMet,
	PvpBlocked
};

USTRUCT(BlueprintType)
struct FAoaCombatResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	EAoaCombatOp Op = EAoaCombatOp::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FString Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FName SkillId;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	int32 RawDamage = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	int32 FinalDamage = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	int32 ManaSpent = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	double CooldownReadyAt = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	bool bKilled = false;

	/** Descricao do efeito real aplicado pela skill (dot/slow/buff/heal) quando houver regra em skill_effects.json. */
	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	FString EffectText;

	// ---- Arvore Master no combate (UE-CP-085): dano % por skill, criticos e reducoes
	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	bool bMasterCritical = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	bool bMasterDoubleDamage = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	bool bMasterExcellentDamage = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	bool bMasterIgnoreDefense = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	float MasterSkillDamagePct = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	int32 EffectiveManaCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	double EffectiveCooldown = 0.0;

	// UE-CP-110: reflexo total (FullDamageReflectRate) e procs Enhanced da Arvore Master
	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	bool bMasterReflectProc = false;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	int32 MasterReflectDamage = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Combat|MasterTree")
	float MasterReflectRate = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "Combat")
	int32 Revision = 0;

	static FAoaCombatResult MakeOk() { FAoaCombatResult R; R.bSuccess = true; R.Op = EAoaCombatOp::Ok; return R; }
	static FAoaCombatResult MakeError(EAoaCombatOp InOp, const FString& InDetail) { FAoaCombatResult R; R.bSuccess = false; R.Op = InOp; R.Detail = InDetail; return R; }
};

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAoaAttackExecuted, const FAoaCombatResult& /*Result*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAoaHitImpact, AActor* /*Target*/, const FAoaCombatResult& /*Result*/);
DECLARE_MULTICAST_DELEGATE_OneParam(FOnAoaDeathEvent, AActor* /*DeadActor*/);

/**
 * Combate do atacante (U07): ataque basico + habilidade com custo/recarga; validacao de alvo, alcance,
 * linha de visao, mana, recarga e estado vivo/morto ANTES do commit; relogio controlado (NowSeconds);
 * idempotencia por OpId e revisao. Dano e resolvido no dominio; animacao/VFX/UI sao apenas ouvintes dos eventos.
 */
UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class UAoaCombatComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaCombatComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	TArray<FAoaSkillDef> Skills;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Combat")
	FAoaCombatParams Params;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	int32 GetRevision() const { return Revision; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	UAoaAttributeComponent* GetOwnerAttributes() const;

	const FAoaSkillDef* FindSkill(FName SkillId) const;
	bool IsSelfCast(FName SkillId) const;

	/** Recarrega a lista de habilidades do registro (fixtures + skills.json original). */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ReloadSkills();

	// ---- UE-CP-120: magias aprendidas por Tomo de Magias (1 tomo por classe ensina todas as magias da classe)
	/** Skills aprendidas: liberam requisito de nivel/energia/lideranca ao conjurar (classe continua obrigatoria). */
	UPROPERTY(BlueprintReadOnly, Category = "Combat|Learned")
	TSet<FName> LearnedSkills;

	/** Aprende todas as skills da classe (bitmask ClassMask); retorna quantas foram adicionadas agora. */
	UFUNCTION(BlueprintCallable, Category = "Combat|Learned")
	int32 LearnAllClassSkills(int32 ClassIndex);

	/** Quantidade de skills da classe no registro (exclui ataque basico). */
	UFUNCTION(BlueprintCallable, Category = "Combat|Learned")
	int32 GetClassSkillCount(int32 ClassIndex) const;

	/** Quantas skills da classe ja estao aprendidas. */
	UFUNCTION(BlueprintCallable, Category = "Combat|Learned")
	int32 GetLearnedClassSkillCount(int32 ClassIndex) const;

	/** Todas as skills da classe ja foram aprendidas? */
	UFUNCTION(BlueprintCallable, Category = "Combat|Learned")
	bool HasAllClassSkills(int32 ClassIndex) const;

	/** A skill esta aprendida? */
	UFUNCTION(BlueprintCallable, Category = "Combat|Learned")
	bool IsSkillLearned(FName SkillId) const { return LearnedSkills.Contains(SkillId); }

	UFUNCTION(BlueprintCallable, Category = "Combat|Learned")
	int32 GetLearnedSkillCount() const { return LearnedSkills.Num(); }

	UFUNCTION(BlueprintCallable, Category = "Combat|Learned")
	void ResetLearnedSkills() { LearnedSkills.Reset(); }

	/** Executa ataque/habilidade: valida tudo, aplica custo/recarga/dano em transacao; falha = nada gasto/aplicado. */
	FAoaCombatResult ExecuteAttack(FName SkillId, AActor* Target, double NowSeconds, const FGuid& OpId = FGuid(), int32 ExpectedRevision = -1);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool IsSkillReady(FName SkillId, double NowSeconds) const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	double GetCooldownRemaining(FName SkillId, double NowSeconds) const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	FString DebugDump(double NowSeconds) const;

	FOnAoaAttackExecuted OnAttackExecuted;
	FOnAoaHitImpact OnHitImpact;
	FOnAoaDeathEvent OnDeathEvent;

protected:
	int32 Revision = 0;
	TMap<FName, double> CooldownReadyAt;

	struct FProcessedCombatOp
	{
		FAoaCombatResult Result;
		FString Signature;
	};
	TMap<FGuid, FProcessedCombatOp> ProcessedOps;
	TArray<FGuid> OpOrder;

	bool TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaCombatResult& OutResult);
	void RecordOp(const FGuid& OpId, const FString& Signature, const FAoaCombatResult& Result);
};
