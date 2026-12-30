#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AoaMonsterSpawner.generated.h"

class AAoaEnemyActor;
class UAoaMonsterDefinition;

/**
 * Ponto de spawn modular (U09): configura tipo de monstro (Definition), quantidade maxima,
 * area de nascimento, intervalo de respawn, patrulhamento, nivel e regras de aggro.
 * Spawna monstros reais no BeginPlay, ouve a morte de cada um e repovoa respeitando MaxAlive.
 */
UCLASS()
class AAoaMonsterSpawner : public AActor
{
	GENERATED_BODY()

public:
	AAoaMonsterSpawner();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	TObjectPtr<UAoaMonsterDefinition> MonsterDefinition = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	int32 MaxAlive = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	float SpawnRadiusCm = 320.f;

	/** Intervalo de respawn; <= 0 usa RespawnSeconds da definicao. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	float RespawnIntervalSeconds = -1.f;

	/** Raio de patrulha; <= 0 usa PatrolRadiusCm da definicao. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	float PatrolRadiusCm = -1.f;

	/** 0 = usa Level da definicao. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	int32 LevelOverride = 0;

	/** P-UE-45: true = spawner de chefe (aplica multiplicador de HP de chefe da faixa e XP 12x). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	bool bBossSpawn = false;

	/** Agressividade: 0 = passivo, 1 = agressivo, -1 = usa definicao. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	int32 AggroOverride = -1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	bool bSpawnOnBeginPlay = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	int32 SpawnSeed = 1234;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Spawner")
	float DeathCleanupSeconds = 4.0f;

	/** Configura MonsterDefinition a partir de um monstro original (Config/AoaGameData/monsters.json). */
	UFUNCTION(BlueprintCallable, Category = "Spawner|Original")
	bool ConfigureFromOriginalMonster(int32 MonsterIndex, int32 InLevelOverride = 0);

	/** Instancia um inimigo original avulso (arenas/eventos) sem spawner persistente. */
	UFUNCTION(BlueprintCallable, Category = "Spawner|Original")
	static AAoaEnemyActor* SpawnOriginalEnemyAt(UWorld* World, int32 MonsterIndex, const FVector& Location, float Yaw = 0.f, int32 Seed = 1337);

	UFUNCTION(BlueprintCallable, Category = "Spawner")
	int32 GetAliveCount() const;

	UFUNCTION(BlueprintCallable, Category = "Spawner")
	AAoaEnemyActor* SpawnOne();

	UFUNCTION(BlueprintCallable, Category = "Spawner")
	void HandleEnemyDied(AAoaEnemyActor* Enemy);

	UFUNCTION(BlueprintCallable, Category = "Spawner")
	int32 GetPendingRespawns() const { return PendingRespawns; }

	UFUNCTION(BlueprintCallable, Category = "Spawner")
	float GetEffectiveRespawnSeconds() const;

protected:
	UPROPERTY()
	TArray<TObjectPtr<AAoaEnemyActor>> AliveEnemies;

	UPROPERTY()
	TArray<TObjectPtr<AAoaEnemyActor>> DeadEnemies;

	FRandomStream Rng;
	int32 PendingRespawns = 0;
	double NextRespawnTime = -1.0;
	bool bInitialized = false;

	FVector PickSpawnLocation();
	void ScheduleRespawn(double Now);
};
