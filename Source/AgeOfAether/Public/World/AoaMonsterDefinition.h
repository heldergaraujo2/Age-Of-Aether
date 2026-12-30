#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Loot/AoaLootManager.h"
#include "AoaMonsterDefinition.generated.h"

class USkeletalMesh;
class UAnimSequence;

/**
 * Definicao reutilizavel de monstro (U09): modelo, animacoes, atributos, IA/recompensas e loot.
 * Um unico AAoaEnemyActor generico + AAoaMonsterAIController + AAoaMonsterSpawner atende todos os tipos.
 */
UCLASS(BlueprintType)
class UAoaMonsterDefinition : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FName MonsterId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Identity")
	FText DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<USkeletalMesh> Mesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	float MeshScale = 1.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	float CapsuleRadius = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	float CapsuleHalfHeight = 85.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> AnimIdle;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> AnimWalk;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> AnimAttack1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> AnimAttack2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> AnimHit;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TSoftObjectPtr<UAnimSequence> AnimDeath;

	/** VFX opcional do acervo (ex.: FlameStrike) para impacto/morte. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<USkeletalMesh> VfxMesh;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	TSoftObjectPtr<UAnimSequence> VfxAnim;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Visual")
	float VfxScale = 1.f;

	// ---- Atributos base (nivel 1; escalados por LevelOverride no spawner)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 Level = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 MaxHP = 60;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 Attack = 10;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 Defense = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stats")
	int32 MaxMana = 30;

	// ---- IA
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float MoveSpeed = 250.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float AttackRangeCm = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float PerceptionRangeCm = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float LeashRangeCm = 1600.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float AttackCooldownSeconds = 1.8f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float AttackWindupSeconds = 0.45f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float PatrolRadiusCm = 450.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	float PatrolWaitSeconds = 1.5f;

	/** true = detecta o jogador por visao; false = passivo (so reage ao receber dano). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	bool bAggressive = true;

	// ---- Recompensas
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards")
	int32 XP = 20;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards")
	int32 LootSeed = 1337;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards")
	float RespawnSeconds = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards")
	TArray<FAoaLootTableEntry> LootTable;
};
