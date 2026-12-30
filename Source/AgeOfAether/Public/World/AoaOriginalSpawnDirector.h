#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaOriginalSpawnDirector.generated.h"

class AActor;

/**
 * Diretor de spawns originais: instancia NPCs/comerciantes e monstros do MuServer S6 nos mapas existentes do
 * Unreal usando Config/AoaGameData/spawns.json + monsters.json + shops.json e a conversao MU->Unreal
 * (UAoaOriginalMapLibrary). Respeita o agendamento configuravel em runtime.json:
 *   game_server.auto_spawn_npcs (default true), auto_spawn_monsters (default true), auto_spawn_maps
 *   (default: mapas mapeados 0,1,2,3,8), auto_spawn_from_monster_set_base (legado), default_map,
 *   spawn_density, max_spawners, spawn_npcs.
 *   spell_shop (top-level): NPC Mestre das Magias (7 Tomos de Magias, 1 por classe).
 * Todos os atores criados recebem a tag "AoaOrigSpawn" e podem ser removidos por ClearOriginalSpawns().
 */
UCLASS()
class UAoaOriginalSpawnDirector : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Spawna os registros originais de um mapa (0 Lorencia, 1 Dungeon, 2 Devias, 3 Noria, 8 Tarkan). */
	UFUNCTION(BlueprintCallable, Category = "World|Original")
	int32 SpawnOriginalMap(int32 MapNumber, float Density = 0.25f, int32 MaxSpawners = 8, bool bSpawnNpcs = true, bool bSpawnMonsters = true);

	/** UE-CP-120: spawna o NPC Mestre das Magias (runtime.json -> spell_shop) no mapa indicado; retorna 1 se criado. */
	UFUNCTION(BlueprintCallable, Category = "World|Original")
	int32 SpawnSpellMentor(int32 MapNumber);

	/** Remove todos os atores com tag AoaOrigSpawn e zera o relatorio. */
	UFUNCTION(BlueprintCallable, Category = "World|Original")
	int32 ClearOriginalSpawns();

	UFUNCTION(BlueprintCallable, Category = "World|Original")
	FString GetSpawnReport() const { return LastReport; }

	UFUNCTION(BlueprintCallable, Category = "World|Original")
	int32 GetSpawnedActorCount() const { return SpawnedActors.Num(); }

	/** Aplica o agendamento de runtime.json (auto_spawn_from_monster_set_base/default_map/...). */
	UFUNCTION(BlueprintCallable, Category = "World|Original")
	int32 ApplyRuntimeConfig();

	/** UE-CP-115: spawna fisicamente os NPCs de dialogo (mordomos Gens 543/544) de spawns.json no mapa mapeado. */
	UFUNCTION(BlueprintCallable, Category = "World|Original")
	int32 SpawnConfiguredTalkNpcs(int32 MapNumber, const TArray<int32>& Classes);

	UFUNCTION(BlueprintCallable, Category = "World|Original")
	int32 GetLastSpawnedTalkNpcs() const { return LastSpawnedTalkNpcs; }

private:
	int32 FindOriginalShopForNpc(const class UAoaGameDataSubsystem* GD, const FString& NpcName) const;
	int32 SpawnOriginalMapInternal(int32 MapNumber, float Density, int32 MaxSpawners, bool bSpawnNpcs, bool bSpawnMonsters);
	int32 SpawnSpellMentorInternal(int32 MapNumber);
	UPROPERTY()
	TArray<TObjectPtr<AActor>> SpawnedActors;

	FString LastReport;
	int32 LastSpawnedNpc = 0;
	int32 LastSpawnedSpawners = 0;
	int32 LastSpawnedEnemies = 0;
	int32 LastSkippedNpcs = 0;
	int32 LastSkippedMonsters = 0;
	int32 LastSpawnedTalkNpcs = 0;
	FString LastMapName;

	float ResolveGroundZ(const FVector& WorldXY, const AActor* IgnoreActor) const;
};
