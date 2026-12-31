#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "AoaEnemyActor.generated.h"

class UAoaAttributeComponent;
class UAoaCombatComponent;
class UAoaMonsterDefinition;
class USkeletalMeshComponent;
class UCapsuleComponent;
class UFloatingPawnMovement;
class UAnimSequence;
class AAoaCharacter;

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAoaEnemyDied, class AAoaEnemyActor* /*Enemy*/);

/** Estados da IA do monstro (U09). */
UENUM(BlueprintType)
enum class EAoaAIState : uint8
{
	Idle,
	Patrol,
	Chase,
	Attack,
	Return,
	Dead
};

/**
 * Monstro generico (U07/U09): usa Monster06 legado quando Definition == null (laboratorio/regressao)
 * ou uma UAoaMonsterDefinition configuravel (modelo, animacoes, atributos, IA, XP, loot, respawn).
 * IA em maquina de estados C++ dirigida por AAoaMonsterAIController + NavMesh: Idle, Patrol, Chase,
 * Attack (windup + cooldown), Return (leash/retorno a origem) e Dead; recebe dano via UAoaAttributeComponent,
 * ataca o jogador pelo mesmo UAoaCombatComponent do dominio (dano/LOS/alcance/cooldown) e concede
 * XP/loot UMA unica vez por morte.
 */
UCLASS()
class AAoaEnemyActor : public APawn
{
	GENERATED_BODY()

public:
	AAoaEnemyActor();

	virtual void Tick(float DeltaSeconds) override;
	virtual void PostInitializeComponents() override;
	virtual void BeginPlay() override;

	/** APawn usa BaseEyeHeight; aqui o agente de navegacao e o ponto dos pes (centro - HalfHeight) sobre o NavMesh. */
	virtual FVector GetNavAgentLocation() const override;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	UAoaAttributeComponent* GetAttributes() const { return Attributes; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	FString GetEnemyDisplayName() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool IsDead() const;

	/** Efeito real de lentidao (skills de gelo): reduz Movement->MaxSpeed por percentual enquanto ativo. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void SetSlowPercent(float Percent);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	float GetSlowPercent() const { return CurrentSlowPercent; }

	/** UE-CP-110: atordoamento/imobilizacao real (Master Enhanced: Ice Storm 3s, Fire Burst/Earthquake 2s). */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ApplyStun(float Duration);

	UFUNCTION(BlueprintCallable, Category = "Combat")
	void ClearStun();

	UFUNCTION(BlueprintCallable, Category = "Combat")
	bool IsStunned() const;

	UFUNCTION(BlueprintCallable, Category = "Combat")
	double GetStunRemaining() const;

	/** Nome do clipe atualmente atribuido (single-node) - prova de animacao real ligada a eventos. */
	UFUNCTION(BlueprintCallable, Category = "Combat")
	FString GetCurrentClipName() const;

	UFUNCTION(BlueprintCallable, Category = "Visual")
	USkeletalMeshComponent* GetMeshComponent() const { return MeshComp; }

	UFUNCTION(BlueprintCallable, Category = "Combat")
	UAoaCombatComponent* GetCombat() const { return Combat; }

	UFUNCTION(BlueprintCallable, Category = "Collision")
	UCapsuleComponent* GetCapsule() const { return Capsule; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	UAoaMonsterDefinition* GetMonsterDefinition() const { return Definition; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	EAoaAIState GetAIState() const { return AIState; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	FString GetAIStateName() const;

	UFUNCTION(BlueprintCallable, Category = "AI")
	int32 GetEffectiveLevel() const { return EffectiveLevel; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	int32 GetEffectiveXP() const { return EffectiveXP; }

	/** P-UE-45: grau de loot/equipamento G1..G10 (faixa F1..F10) do nivel efetivo do monstro. */
	UFUNCTION(BlueprintCallable, Category = "AI")
	int32 GetEffectiveLootGrade() const { return EffectiveLootGrade; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	bool IsBossEnemy() const { return bBossOverride; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	float GetAttackRangeCm() const { return AttackRangeCm; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	float GetPerceptionRangeCm() const { return PerceptionRangeCm; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	float GetLeashRangeCm() const { return LeashRangeCm; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	FVector GetHomeLocation() const { return HomeLocation; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	bool IsAggroActive() const { return AIState == EAoaAIState::Chase || AIState == EAoaAIState::Attack; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	bool IsAttackPending() const { return bAttackPending; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	bool HasLineOfSightTo(AActor* Other) const;

	/** Forca aggro imediato no alvo (usado por testes e por dano recebido). */
	UFUNCTION(BlueprintCallable, Category = "AI")
	void ForceAggro(AActor* Target);

	/** Forca um destino de patrulha/perseguicao (teste de navegacao/falha de caminho). */
	UFUNCTION(BlueprintCallable, Category = "AI")
	bool ForceMoveTo(const FVector& Destination);

	/** Concede XP/loot uma unica vez (guarda bRewardsGranted/bLootGenerated). */
	UFUNCTION(BlueprintCallable, Category = "Rewards")
	void GrantRewardsOnce();

	AAoaCharacter* GetRewardPlayer() const;

	/** Evento de morte (para U08 gerar loot e U09 conceder XP uma unica vez). */
	FOnAoaEnemyDied OnEnemyDied;

	/** Animacao real (feedback visual) disparada pelos eventos de dano. */
	void PlayHitFeedback();
	void PlayDeathFeedback();

	// ---------------------------------------------------------------- Configuracao
	/** Definicao data-driven (U09). Null = comportamento legado Monster06 do laboratorio. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	TObjectPtr<UAoaMonsterDefinition> Definition = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 DefinitionLevelOverride = 0;

	/** P-UE-45: true = chefe (HP x BossHPMultiplier da faixa, XP 12x do abate normal). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	bool bBossOverride = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	float DefinitionPatrolRadiusOverride = -1.f;

	/** -1 = definicao; 0 = passivo; 1 = agressivo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 DefinitionAggroOverride = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 DefinitionSeedOverride = 0;

	// ---- Propriedades legadas (laboratorio/regressao; sobrescritas quando Definition != null)
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 MaxHP = 60;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 Attack = 10;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 Defense = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 MaxMana = 30;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Enemy")
	int32 LootSeed = 1337;

	/** Guarda de loot: U08 marca true ao gerar loot; morte repetida nao gera loot de novo. */
	UPROPERTY(BlueprintReadOnly, Category = "Enemy")
	bool bLootGenerated = false;

	/** Guarda de XP: concede recompensa de experiencia uma unica vez por morte. */
	UPROPERTY(BlueprintReadOnly, Category = "Enemy")
	bool bRewardsGranted = false;

	/** Contador de mortes processadas (guarda de evento unico). */
	UPROPERTY(BlueprintReadOnly, Category = "Enemy")
	int32 DeathHandledCount = 0;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	UCapsuleComponent* Capsule;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	USkeletalMeshComponent* MeshComp;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	UFloatingPawnMovement* Movement;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	UAoaAttributeComponent* Attributes;

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	UAoaCombatComponent* Combat;

	UPROPERTY()
	UAnimSequence* IdleAnim = nullptr;

	UPROPERTY()
	UAnimSequence* MoveAnim = nullptr;

	UPROPERTY()
	UAnimSequence* AttackAnim = nullptr;

	UPROPERTY()
	UAnimSequence* Attack2Anim = nullptr;

	UPROPERTY()
	UAnimSequence* SkillAnim = nullptr;

	UPROPERTY()
	UAnimSequence* HitAnim = nullptr;

	UPROPERTY()
	UAnimSequence* DeathAnim = nullptr;

	UPROPERTY()
	TObjectPtr<UAnimSequence> CurrentClip = nullptr;

	FTimerHandle HitRestoreTimer;
	bool bAppliedConfig = false;
	bool bDeathHandled = false;

	// ---- Runtime IA (U09)
	EAoaAIState AIState = EAoaAIState::Idle;
	FVector HomeLocation = FVector::ZeroVector;
	FVector PatrolTarget = FVector::ZeroVector;
	FVector LastMoveDest = FVector::ZeroVector;
	TWeakObjectPtr<AActor> PendingAttackTarget;
	FRandomStream AIRng;
	double NextPatrolTime = 0.0;
	double NextAttackTime = 0.0;
	double AttackImpactTime = 0.0;
	double HitStunUntil = 0.0;
	double StunUntil = 0.0; // UE-CP-110: stun/imobilizacao de skill (Master Enhanced)
	double LastDamagedTime = -1000.0;
	double AggroUntil = 0.0;
	double LastPathRequestTime = -1000.0;
	bool bAttackPending = false;
	bool bFallbackMove = false;
	/** P-UE-43 (CP-055): rota macro-navegacao (A* 200x200) usada pela IA quando nao ha NavMesh (transicoes). */
	TArray<FVector> MacroMovePath;
	int32 MacroMoveIndex = 0;
	FVector MacroMoveGoal = FVector::ZeroVector;
	double MacroMoveRepathTime = -1000.0;
	bool bHomeInitialized = false;
	int32 AttackCounter = 0;

	int32 EffectiveLevel = 1;
	int32 EffectiveXP = 20;
	int32 EffectiveLootGrade = 1;
	float MoveSpeedCm = 250.f;
	float CurrentSlowPercent = 0.f;
	float AttackRangeCm = 190.f;
	float PerceptionRangeCm = 900.f;
	float LeashRangeCm = 1600.f;
	float AttackCooldownSeconds = 1.8f;
	float AttackWindupSeconds = 0.45f;
	float PatrolRadiusCm = 450.f;
	float PatrolWaitSeconds = 1.5f;
	float RespawnSecondsCfg = 10.f;
	bool bAggressiveCfg = true;

	void ApplyConfig();
	void ApplyDefinitionConfig(UAoaMonsterDefinition* Def);
	void PlayClip(UAnimSequence* Clip, bool bLoop);
	void RestoreIdle();
	float GetClipDuration(const UAnimSequence* Clip) const;

	UFUNCTION()
	void HandleDamaged(int32 Delta, int32 NewHP);

	UFUNCTION()
	void HandleDeath(UAoaAttributeComponent* Victim);

	// ---- Helpers IA
	AAoaCharacter* FindPlayer() const;
	AAoaCharacter* ResolveRewardPlayer() const;
	TWeakObjectPtr<AAoaCharacter> RewardPlayer;
	void SetAIState(EAoaAIState NewState);
	void TickAI(float DeltaSeconds);
	void StartAttack(AActor* Target);
	void ResolveAttack();
	void MoveTowards(const FVector& Dest, float AcceptanceRadius);
	void FaceLocation(const FVector& Loc, float DeltaSeconds);
	void ChoosePatrolPoint(FVector& OutPoint) const;
	void SpawnDeathVfx();
};
