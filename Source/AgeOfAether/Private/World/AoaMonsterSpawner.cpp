#include "World/AoaMonsterSpawner.h"
#include "World/AoaMonsterDefinition.h"
#include "Combat/AoaEnemyActor.h"
#include "Combat/AoaAttributeComponent.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

namespace
{
	/** Trace de chao do spawner: aceita apenas terreno/estrada/praca (tag AoaGround); nunca arvores/rochas/construcoes. */
	bool AoaSpawnerTraceGround(UWorld* World, const FVector& Start, const FVector& End, const AActor* IgnoreActor, FHitResult& OutHit)
	{
		if (!World) { return false; }
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaSpawnerGround), false, IgnoreActor);
		for (int32 i = 0; i < 12; ++i)
		{
			if (!World->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params)) { return false; }
			AActor* HitActor = OutHit.GetActor();
			if (HitActor && HitActor->ActorHasTag(TEXT("AoaGround"))) { return true; }
			Params.AddIgnoredActor(HitActor);
		}
		return false;
	}
}

AAoaMonsterSpawner::AAoaMonsterSpawner()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AAoaMonsterSpawner::BeginPlay()
{
	Super::BeginPlay();
	Rng.Initialize(SpawnSeed);
	bInitialized = true;
	if (bSpawnOnBeginPlay && MonsterDefinition)
	{
		for (int32 i = 0; i < MaxAlive; ++i)
		{
			SpawnOne();
		}
	}
}

int32 AAoaMonsterSpawner::GetAliveCount() const
{
	int32 Count = 0;
	for (const AAoaEnemyActor* E : AliveEnemies)
	{
		if (IsValid(E) && !E->IsDead()) { ++Count; }
	}
	return Count;
}

float AAoaMonsterSpawner::GetEffectiveRespawnSeconds() const
{
	if (RespawnIntervalSeconds > 0.f) { return RespawnIntervalSeconds; }
	return MonsterDefinition ? FMath::Max(0.5f, MonsterDefinition->RespawnSeconds) : 8.f;
}

FVector AAoaMonsterSpawner::PickSpawnLocation()
{
	const float Angle = Rng.FRandRange(0.f, 2.f * PI);
	const float Radius = SpawnRadiusCm * FMath::Sqrt(Rng.FRand());
	FVector Loc = GetActorLocation() + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
	// Ajusta Z ao chao real (terreno/colisao) quando existir.
	if (UWorld* World = GetWorld())
	{
		FHitResult Hit;
		const FVector Start = Loc + FVector(0.f, 0.f, 600.f);
		const FVector End = Loc - FVector(0.f, 0.f, 1500.f);
		if (AoaSpawnerTraceGround(World, Start, End, this, Hit))
		{
			Loc.Z = Hit.ImpactPoint.Z + 2.f;
		}
	}
	return Loc;
}

bool AAoaMonsterSpawner::ConfigureFromOriginalMonster(int32 MonsterIndex, int32 InLevelOverride)
{
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { return false; }
	FAoaGameMonsterRecord Rec;
	if (!GD->FindMonster(MonsterIndex, Rec)) { return false; }
	UAoaMonsterDefinition* Def = NewObject<UAoaMonsterDefinition>(this, *FString::Printf(TEXT("AoaOrigMonsterDef_%d"), MonsterIndex));
	Def->MonsterId = FName(*FString::Printf(TEXT("mu.monster.%d"), MonsterIndex));
	Def->DisplayName = FText::FromString(Rec.Name);
	Def->Level = FMath::Max(1, Rec.Level);
	Def->MaxHP = FMath::Max(1, FMath::RoundToInt(Rec.MaxLife));
	Def->MaxMana = FMath::Max(0, FMath::RoundToInt(Rec.MaxMana));
	Def->Attack = FMath::Max(1, FMath::RoundToInt((Rec.DamageMin + Rec.DamageMax) * 0.5));
	Def->Defense = FMath::Max(0, FMath::RoundToInt(Rec.Defense));
	// conversao de unidades originais (MU) para o dominio Unreal (cm/cm por segundo)
	Def->MoveSpeed = FMath::Clamp(static_cast<float>(Rec.MoveSpeed) * 0.6f, 80.f, 600.f);
	Def->AttackRangeCm = FMath::Clamp(static_cast<float>(Rec.AttackRange) * 120.f, 80.f, 1200.f);
	Def->PerceptionRangeCm = FMath::Clamp(static_cast<float>(Rec.ViewRange) * 150.f, 300.f, 2500.f);
	Def->LeashRangeCm = Def->PerceptionRangeCm * 2.f;
	Def->AttackCooldownSeconds = FMath::Clamp(Rec.AttackSpeed > 1.0 ? static_cast<float>(Rec.AttackSpeed) / 1000.f : 1.2f, 0.5f, 4.0f);
	Def->AttackWindupSeconds = 0.45f;
	Def->XP = FMath::Max(1, Rec.Level * 5);
	Def->RespawnSeconds = FMath::Clamp(static_cast<float>(Rec.RegenTime), 2.f, 120.f);
	Def->PatrolRadiusCm = 450.f;
	Def->PatrolWaitSeconds = 1.5f;
	// indices < 200 sao monstros agressivos; >= 200 sao NPCs/passivos no Monster.txt original
	Def->bAggressive = MonsterIndex < 200;
	MonsterDefinition = Def;
	if (InLevelOverride > 0) { LevelOverride = InLevelOverride; }
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameData]: monstro original '%s' (idx=%d) configurado no spawner: level=%d hp=%d atk=%d def=%d speed=%.0f xp=%d"),
		*Rec.Name, MonsterIndex, Def->Level, Def->MaxHP, Def->Attack, Def->Defense, Def->MoveSpeed, Def->XP);
	return true;
}

AAoaEnemyActor* AAoaMonsterSpawner::SpawnOriginalEnemyAt(UWorld* World, int32 MonsterIndex, const FVector& Location, float Yaw, int32 Seed)
{
	if (!World) { return nullptr; }
	UAoaGameDataSubsystem* GD = World->GetSubsystem<UAoaGameDataSubsystem>();
	if (!GD) { return nullptr; }
	FAoaGameMonsterRecord Rec;
	if (!GD->FindMonster(MonsterIndex, Rec)) { return nullptr; }
	UAoaMonsterDefinition* Def = NewObject<UAoaMonsterDefinition>(World);
	Def->MonsterId = FName(*FString::Printf(TEXT("mu.monster.%d"), MonsterIndex));
	Def->DisplayName = FText::FromString(Rec.Name);
	Def->Level = FMath::Max(1, Rec.Level);
	Def->MaxHP = FMath::Max(1, FMath::RoundToInt(Rec.MaxLife));
	Def->MaxMana = FMath::Max(0, FMath::RoundToInt(Rec.MaxMana));
	Def->Attack = FMath::Max(1, FMath::RoundToInt((Rec.DamageMin + Rec.DamageMax) * 0.5));
	Def->Defense = FMath::Max(0, FMath::RoundToInt(Rec.Defense));
	Def->MoveSpeed = FMath::Clamp(static_cast<float>(Rec.MoveSpeed) * 0.6f, 80.f, 600.f);
	Def->AttackRangeCm = FMath::Clamp(static_cast<float>(Rec.AttackRange) * 120.f, 80.f, 1200.f);
	Def->PerceptionRangeCm = FMath::Clamp(static_cast<float>(Rec.ViewRange) * 150.f, 300.f, 2500.f);
	Def->LeashRangeCm = Def->PerceptionRangeCm * 2.f;
	Def->AttackCooldownSeconds = FMath::Clamp(Rec.AttackSpeed > 1.0 ? static_cast<float>(Rec.AttackSpeed) / 1000.f : 1.2f, 0.5f, 4.0f);
	Def->AttackWindupSeconds = 0.45f;
	Def->XP = FMath::Max(1, Rec.Level * 5);
	Def->RespawnSeconds = FMath::Clamp(static_cast<float>(Rec.RegenTime), 2.f, 120.f);
	Def->PatrolRadiusCm = 450.f;
	Def->bAggressive = MonsterIndex < 200;
	const FTransform Xf(FRotator(0.f, Yaw, 0.f), Location);
	AAoaEnemyActor* Enemy = World->SpawnActorDeferred<AAoaEnemyActor>(AAoaEnemyActor::StaticClass(), Xf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy) { return nullptr; }
	Enemy->Definition = Def;
	Enemy->DefinitionSeedOverride = Seed;
	Enemy->LootSeed = Seed;
	Enemy->FinishSpawning(Xf);
	if (!Enemy->GetController()) { Enemy->SpawnDefaultController(); }
	return Enemy;
}

AAoaEnemyActor* AAoaMonsterSpawner::SpawnOne()
{
	if (!MonsterDefinition || !GetWorld()) { return nullptr; }
	// O diretor configura spawners dinamicos depois do BeginPlay.
	if (!bInitialized || Rng.GetInitialSeed() != SpawnSeed)
	{
		Rng.Initialize(SpawnSeed);
		SpawnSequence = 0;
		bInitialized = true;
	}
	const FVector Loc = PickSpawnLocation();
	const FRotator Rot(0.f, Rng.FRandRange(0.f, 360.f), 0.f);
	const FTransform SpawnXf(Rot, Loc);
	AAoaEnemyActor* Enemy = GetWorld()->SpawnActorDeferred<AAoaEnemyActor>(
		AAoaEnemyActor::StaticClass(), SpawnXf, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Enemy) { return nullptr; }
	Enemy->Definition = MonsterDefinition;
	Enemy->DefinitionLevelOverride = LevelOverride;
	Enemy->bBossOverride = bBossSpawn;
	Enemy->DefinitionPatrolRadiusOverride = PatrolRadiusCm;
	Enemy->DefinitionAggroOverride = AggroOverride;
	// Um fluxo por nascimento. Matar e repor uma vaga nao repete o mesmo drop em todo respawn.
	const uint32 BirthSeed = HashCombine(static_cast<uint32>(SpawnSeed), SpawnSequence++);
	Enemy->DefinitionSeedOverride = static_cast<int32>(BirthSeed & 0x7fffffffu);
	Enemy->LootSeed = static_cast<int32>(HashCombine(BirthSeed, static_cast<uint32>(MonsterDefinition->LootSeed)) & 0x7fffffffu);
	if (ActorHasTag(TEXT("AoaOrigSpawn"))) { Enemy->Tags.AddUnique(TEXT("AoaOrigSpawn")); }
	Enemy->OnEnemyDied.AddUObject(this, &AAoaMonsterSpawner::HandleEnemyDied);
	Enemy->FinishSpawning(SpawnXf);
	if (!Enemy->GetController())
	{
		Enemy->SpawnDefaultController();
	}
	AliveEnemies.Add(Enemy);
	return Enemy;
}

void AAoaMonsterSpawner::ScheduleRespawn(double Now)
{
	if (PendingRespawns > 0 && NextRespawnTime < 0.0)
	{
		NextRespawnTime = Now + GetEffectiveRespawnSeconds();
	}
}

void AAoaMonsterSpawner::HandleEnemyDied(AAoaEnemyActor* Enemy)
{
	if (!IsValid(Enemy) || !Enemy->IsDead() || AliveEnemies.Remove(Enemy) == 0) { return; }
	++PendingRespawns;
	ScheduleRespawn(GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0);
	// O proprio cadaver controla a remocao. Nenhum timer acessa o spawner apos um warp.
	Enemy->SetLifeSpan(FMath::Max(0.5f, DeathCleanupSeconds));
}

void AAoaMonsterSpawner::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!MonsterDefinition || !GetWorld()) { return; }
	const double Now = static_cast<double>(GetWorld()->GetTimeSeconds());
	if (PendingRespawns > 0 && NextRespawnTime >= 0.0 && Now >= NextRespawnTime && GetAliveCount() < MaxAlive)
	{
		if (SpawnOne())
		{
			--PendingRespawns;
		}
		if (PendingRespawns > 0)
		{
			NextRespawnTime = Now + GetEffectiveRespawnSeconds();
		}
		else
		{
			NextRespawnTime = -1.0;
		}
	}
}
