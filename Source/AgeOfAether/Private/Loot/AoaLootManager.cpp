#include "Loot/AoaLootManager.h"
#include "Loot/AoaLootEntity.h"
#include "Character/AoaCharacter.h"
#include "EngineUtils.h"
#include "Combat/AoaEnemyActor.h"
#include "Combat/AoaAttributeComponent.h"
#include "World/AoaMonsterDefinition.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "Progression/AoaBalanceLibrary.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"

const TArray<FAoaLootTableEntry>& FAoaLootTableRegistry::GetDefaults()
{
	static const TArray<FAoaLootTableEntry> Defaults = [] {
		TArray<FAoaLootTableEntry> T;
		// Tabela de teste configuravel do Monster06 (U08): mesma seed -> mesmo resultado.
		FAoaLootTableEntry Relic;
		Relic.DefinitionId = TEXT("aoa.reliquia.monstro"); Relic.MinQty = 1; Relic.MaxQty = 1; Relic.Chance = 1.0f;
		T.Add(Relic);
		FAoaLootTableEntry Sword;
		Sword.DefinitionId = TEXT("aoa.espada.aco"); Sword.MinQty = 1; Sword.MaxQty = 1; Sword.Chance = 0.5f;
		T.Add(Sword);
		FAoaLootTableEntry Flask;
		Flask.DefinitionId = TEXT("aoa.frasco.resina"); Flask.MinQty = 1; Flask.MaxQty = 2; Flask.Chance = 0.5f;
		T.Add(Flask);
		return T;
	}();
	return Defaults;
}

void FAoaLootTableRegistry::RollWithSeed(int32 Seed, TArray<FName>& OutDefinitions, TArray<int32>& OutQuantities)
{
	OutDefinitions.Reset();
	OutQuantities.Reset();
	FRandomStream Stream(Seed);
	for (const FAoaLootTableEntry& Entry : GetDefaults())
	{
		if (!FAoaItemRegistry::Find(Entry.DefinitionId)) { continue; }
		const float Roll = Stream.FRand(); // sempre consome 1 numero por entrada (determinismo estavel)
		if (Roll <= Entry.Chance)
		{
			const int32 Qty = Stream.RandRange(FMath::Max(1, Entry.MinQty), FMath::Max(Entry.MinQty, Entry.MaxQty));
			OutDefinitions.Add(Entry.DefinitionId);
			OutQuantities.Add(Qty);
		}
	}
}

void FAoaLootTableRegistry::RollForGrade(int32 Seed, int32 Grade, TArray<FName>& OutDefinitions, TArray<int32>& OutQuantities)
{
	RollWithSeed(Seed, OutDefinitions, OutQuantities);
	const int32 G = FMath::Clamp(Grade, 1, 10);
	TArray<FName> GradeIds;
	UAoaBalanceLibrary::GradeItemIds(G, GradeIds);
	if (GradeIds.Num() == 0) { return; }
	FRandomStream GradeStream(static_cast<int32>(static_cast<uint32>(Seed) * 31u + static_cast<uint32>(G) * 7u + 17u));
	const int32 Pick = GradeStream.RandRange(0, GradeIds.Num() - 1);
	if (GradeIds.IsValidIndex(Pick) && FAoaItemRegistry::Find(GradeIds[Pick]))
	{
		OutDefinitions.Add(GradeIds[Pick]);
		OutQuantities.Add(1);
	}
}

AAoaLootManager::AAoaLootManager()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.5f; // A expiracao tambem e validada na coleta.
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

AAoaLootManager* AAoaLootManager::EnsureForWorld(UWorld* World)
{
	if (!World) { return nullptr; }
	for (TActorIterator<AAoaLootManager> It(World); It; ++It)
	{
		if (IsValid(*It)) { return *It; }
	}
	return World->SpawnActor<AAoaLootManager>(FVector::ZeroVector, FRotator::ZeroRotator);
}

void AAoaLootManager::BeginPlay()
{
	Super::BeginPlay();
	if (UWorld* World = GetWorld())
	{
		SpawnHandle = World->AddOnActorSpawnedHandler(
			FOnActorSpawned::FDelegate::CreateUObject(this, &AAoaLootManager::ObserveSpawn));
		for (TActorIterator<AAoaEnemyActor> It(World); It; ++It) { ObserveSpawn(*It); }
	}
}

void AAoaLootManager::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->RemoveOnActorSpawnedHandler(SpawnHandle);
		SpawnHandle.Reset();
		for (TActorIterator<AAoaEnemyActor> It(World); It; ++It) { It->OnEnemyDied.RemoveAll(this); }
	}
	Super::EndPlay(EndPlayReason);
}

void AAoaLootManager::ObserveSpawn(AActor* Actor)
{
	AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(Actor);
	if (Enemy && !Enemy->OnEnemyDied.IsBoundToObject(this))
	{
		Enemy->OnEnemyDied.AddUObject(this, &AAoaLootManager::HandleEnemyDied);
	}
}

void AAoaLootManager::HandleEnemyDied(AAoaEnemyActor* Enemy)
{
	if (!bAutoLootOnEnemyDeath || !Enemy || !GetWorld()) { return; }
	AAoaCharacter* Player = Enemy->GetRewardPlayer();
	if (!Player || Player->IsPlayerDead() || !Player->GetPlayerId().IsValid()) { return; }
	const double Now = static_cast<double>(GetWorld()->GetTimeSeconds());
	const TArray<AAoaLootEntity*> Spawned = GenerateLootForEnemy(Enemy, Player->GetPlayerId(), Now);
	if (Spawned.Num() > 0)
	{
		UE_LOG(LogTemp, Log, TEXT("AoaLoot: morte de %s gerou %d entidade(s) de loot (auto, uma vez)"), *Enemy->GetEnemyDisplayName(), Spawned.Num());
		Player->Notify(FString::Printf(TEXT("Loot no chao: %s"), *Spawned[0]->GetLootSummary()), 3.0f);
	}
}

void AAoaLootManager::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!HasActorBegunPlay()) { return; }
	if (bAutoCleanup)
	{
		if (UWorld* World = GetWorld())
		{
			CleanupExpired(static_cast<double>(World->GetTimeSeconds()));
		}
	}
}

bool AAoaLootManager::TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaLootResult& OutResult)
{
	if (!OpId.IsValid()) { return false; }
	if (const FProcessedLootOp* Found = ProcessedOps.Find(OpId))
	{
		if (Found->Signature == Signature)
		{
			OutResult = Found->Result;
			OutResult.Detail += TEXT(" (replay idempotente)");
			return true;
		}
		OutResult = FAoaLootResult::MakeError(EAoaLootOp::DuplicateConflict, TEXT("OpId reutilizado com pedido diferente"));
		return true;
	}
	return false;
}

void AAoaLootManager::RecordOp(const FGuid& OpId, const FString& Signature, const FAoaLootResult& Result)
{
	if (!OpId.IsValid()) { return; }
	FProcessedLootOp Entry; Entry.Result = Result; Entry.Signature = Signature;
	ProcessedOps.Add(OpId, Entry);
	OpOrder.Add(OpId);
	while (OpOrder.Num() > 64)
	{
		ProcessedOps.Remove(OpOrder[0]);
		OpOrder.RemoveAt(0);
	}
}

FAoaLootResult AAoaLootManager::SpawnLootEntity(FName DefinitionId, int32 Quantity, const FGuid& OwnerId, const FVector& Location, double ExpireAtSeconds, bool bDiscarded, double NowSeconds, const FAoaItemEnhancement* Options)
{
	FAoaLootResult Out;
	UWorld* World = GetWorld();
	if (!World) { return FAoaLootResult::MakeError(EAoaLootOp::InvalidRequest, TEXT("sem mundo")); }
	if (!FAoaItemRegistry::Find(DefinitionId)) { return FAoaLootResult::MakeError(EAoaLootOp::InvalidRequest, TEXT("definicao invalida para loot")); }
	if (Quantity < 1) { return FAoaLootResult::MakeError(EAoaLootOp::InvalidQuantity, TEXT("quantidade < 1")); }

	FVector Ground = Location;
	FHitResult Surface;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaItemFloor), false, this);
	if (World->LineTraceSingleByObjectType(Surface, Location + FVector(0.f, 0.f, 30.f),
		Location - FVector(0.f, 0.f, 350.f), FCollisionObjectQueryParams(ECC_WorldStatic), Params) &&
		Surface.ImpactNormal.Z >= 0.55f)
	{
		Ground.Z = Surface.ImpactPoint.Z;
	}
	const FTransform Xf(FRotator::ZeroRotator, Ground);
	AAoaLootEntity* Entity = World->SpawnActor<AAoaLootEntity>(AAoaLootEntity::StaticClass(), Xf);
	if (!Entity) { return FAoaLootResult::MakeError(EAoaLootOp::InvalidRequest, TEXT("falha ao spawnar entidade de loot")); }
	if (Options) { Entity->Enhancement = *Options; }
	Entity->InitLoot(FGuid::NewGuid(), DefinitionId, Quantity, OwnerId, ExpireAtSeconds, bDiscarded, NowSeconds);
	ActiveLoot.Add(Entity);
	Out = FAoaLootResult::MakeOk();
	Out.LootId = Entity->LootId;
	Out.DefinitionId = DefinitionId;
	Out.Quantity = Quantity;
	return Out;
}

TArray<AAoaLootEntity*> AAoaLootManager::GenerateLoot(AAoaEnemyActor* Enemy, const FGuid& OwnerId, int32 Seed, double NowSeconds)
{
	TArray<AAoaLootEntity*> Spawned;
	if (!Enemy || !Enemy->GetAttributes() || Enemy->GetAttributes()->IsAlive())
	{
		return Spawned;
	}
	if (Enemy->bLootGenerated)
	{
		return Spawned; // morte repetida/evento duplicado nunca gera loot de novo
	}
	Enemy->bLootGenerated = true;

	TArray<FName> Defs;
	TArray<int32> Qtys;
	UAoaMonsterDefinition* MonsterDef = Enemy->GetMonsterDefinition();
	if (MonsterDef && MonsterDef->LootTable.Num() > 0)
	{
		// Tabela de loot configuravel por tipo de monstro (U09) - mesmo algoritmo deterministico por seed.
		FRandomStream TableStream(Seed);
		for (const FAoaLootTableEntry& Entry : MonsterDef->LootTable)
		{
			if (!FAoaItemRegistry::Find(Entry.DefinitionId)) { continue; }
			const float Roll = TableStream.FRand();
			if (Roll <= Entry.Chance)
			{
				const int32 Qty = TableStream.RandRange(FMath::Max(1, Entry.MinQty), FMath::Max(Entry.MinQty, Entry.MaxQty));
				Defs.Add(Entry.DefinitionId);
				Qtys.Add(Qty);
			}
		}
	}
	else
	{
		// P-UE-45: no Mundo Aberto o loot segue o grau G1..G10 do nivel AoA do monstro; legado permanece igual.
		const bool bAoAGradeLoot = GetWorld() && GetWorld()->GetMapName().Contains(TEXT("WorldOpen"));
		if (bAoAGradeLoot)
		{
			FAoaLootTableRegistry::RollForGrade(Seed, Enemy->GetEffectiveLootGrade(), Defs, Qtys);
		}
		else
		{
			FAoaLootTableRegistry::RollWithSeed(Seed, Defs, Qtys);
		}
	}
	const FVector Base = Enemy->GetActorLocation();
	for (int32 i = 0; i < Defs.Num(); ++i)
	{
		const FVector Offset(0.f, -70.f + i * 70.f, 0.f);
		const FAoaLootResult R = SpawnLootEntity(Defs[i], Qtys[i], OwnerId, Base + Offset, NowSeconds + LootLifetimeSeconds, false, NowSeconds);
		if (R.bSuccess)
		{
			if (AAoaLootEntity* E = Cast<AAoaLootEntity>(ActiveLoot.Last()))
			{
				Spawned.Add(E);
				OnLootSpawned.Broadcast(E->DefinitionId, E->Quantity);
			}
		}
	}
	return Spawned;
}

TArray<AAoaLootEntity*> AAoaLootManager::GenerateLootForEnemy(AAoaEnemyActor* Enemy, const FGuid& OwnerId, double NowSeconds)
{
	return Enemy ? GenerateLoot(Enemy, OwnerId, Enemy->LootSeed, NowSeconds) : TArray<AAoaLootEntity*>();
}

FAoaLootResult AAoaLootManager::TryCollect(AAoaLootEntity* Entity, UAoaInventoryComponent* Inventory, const FVector& CollectorLocation, const FGuid& OwnerId, double NowSeconds, const FGuid& OpId)
{
	if (!IsValid(Inventory) || !IsValid(Entity) || !FMath::IsFinite(NowSeconds) || CollectorLocation.ContainsNaN())
	{
		return FAoaLootResult::MakeError(EAoaLootOp::InvalidRequest, TEXT("coleta invalida"));
	}
	const FString Sig = FString::Printf(TEXT("Collect|%s|%s|%u"), *Entity->LootId.ToString(), *OwnerId.ToString(), Inventory->GetUniqueID());
	FAoaLootResult Replay;
	if (TryReplayOp(OpId, Sig, Replay)) { return Replay; }

	if (const AAoaCharacter* Collector = Cast<AAoaCharacter>(Inventory->GetOwner()))
	{
		if (Collector->GetPlayerId() != OwnerId || Collector->IsPlayerDead())
		{
			return FAoaLootResult::MakeError(EAoaLootOp::NotOwner, TEXT("coletor invalido"));
		}
	}
	if (Entity->bCollected) { return FAoaLootResult::MakeError(EAoaLootOp::AlreadyCollected, TEXT("loot ja coletado")); }
	if (!ActiveLoot.Contains(Entity)) { return FAoaLootResult::MakeError(EAoaLootOp::LootNotFound, TEXT("entidade nao pertence a este gerenciador")); }
	if (NowSeconds >= Entity->ExpireAtSeconds)
	{
		return FAoaLootResult::MakeError(EAoaLootOp::Expired, TEXT("loot expirado"));
	}
	if (Entity->OwnerId.IsValid() && Entity->OwnerId != OwnerId)
	{
		return FAoaLootResult::MakeError(EAoaLootOp::NotOwner, TEXT("loot pertence a outro jogador"));
	}
	const double Dist = FVector::Dist(CollectorLocation, Entity->GetActorLocation());
	if (Dist > static_cast<double>(CollectRangeCm) + 0.01)
	{
		return FAoaLootResult::MakeError(EAoaLootOp::OutOfRange, FString::Printf(TEXT("distancia %.1f cm > alcance %.1f cm"), Dist, CollectRangeCm));
	}
	FString Why;
	const bool bIndividual = Entity->Enhancement.HasInstanceOptions();
	if (!(bIndividual ? Inventory->CanAddInstance(Entity->DefinitionId, Why) :
		Inventory->CanAddQuantity(Entity->DefinitionId, Entity->Quantity, Why)))
	{
		return FAoaLootResult::MakeError(EAoaLootOp::InventoryFull, FString::Printf(TEXT("inventario sem espaco: %s"), *Why));
	}

	// commit: transfere ao inventario e SOMENTE depois marca/remove a entidade
	const FAoaInventoryStateBackup Backup = Inventory->BackupState();
	TArray<FGuid> AddedIds;
	FAoaInvResult AddRes;
	if (bIndividual)
	{
		const FGuid Id = FGuid::NewGuid();
		AddRes = Inventory->TryAddWithIdEx(Entity->DefinitionId, Entity->Quantity, Id, -1, -1, Entity->Enhancement);
		if (AddRes.bSuccess) { AddedIds.Add(Id); }
	}
	else { AddRes = Inventory->TryAddQuantity(Entity->DefinitionId, Entity->Quantity, AddedIds); }
	if (!AddRes.bSuccess)
	{
		Inventory->RestoreState(Backup);
		return FAoaLootResult::MakeError(EAoaLootOp::InventoryFull, AddRes.Detail);
	}
	Entity->bCollected = true;
	const FName DefId = Entity->DefinitionId;
	const int32 Qty = Entity->Quantity;
	const FGuid LootId = Entity->LootId;
	ActiveLoot.Remove(Entity);
	// entidade some do mundo APOS o commit; objeto mantido oculto para replay idempotente de OpId
	Entity->SetActorHiddenInGame(true);
	Entity->SetActorEnableCollision(false);
	CollectedLoot.Add(Entity);

	FAoaLootResult Result = FAoaLootResult::MakeOk();
	Result.LootId = LootId;
	Result.DefinitionId = DefId;
	Result.Quantity = Qty;
	Result.InstanceIds = AddedIds;
	Result.InventoryRevision = Inventory->GetRevision();
	RecordOp(OpId, Sig, Result);
	OnLootCollected.Broadcast(DefId, Qty);
	return Result;
}

FAoaLootResult AAoaLootManager::TryDiscard(UAoaInventoryComponent* Inventory, const FGuid& InstanceId, int32 Quantity, const FVector& DropLocation, const FGuid& OwnerId, double NowSeconds, const FGuid& OpId)
{
	const FString Sig = FString::Printf(TEXT("Discard|%s|%d|%s|%u"), *InstanceId.ToString(), Quantity,
		*OwnerId.ToString(), IsValid(Inventory) ? Inventory->GetUniqueID() : 0u);
	FAoaLootResult Replay;
	if (TryReplayOp(OpId, Sig, Replay)) { return Replay; }

	if (!IsValid(Inventory) || !FMath::IsFinite(NowSeconds) || DropLocation.ContainsNaN())
	{
		return FAoaLootResult::MakeError(EAoaLootOp::InvalidRequest, TEXT("descarte invalido"));
	}
	if (const AAoaCharacter* Player = Cast<AAoaCharacter>(Inventory->GetOwner()))
	{
		if (Player->GetPlayerId() != OwnerId || Player->IsPlayerDead())
		{
			return FAoaLootResult::MakeError(EAoaLootOp::NotOwner, TEXT("jogador invalido para descarte"));
		}
	}
	const FAoaItemInstance* Found = Inventory->FindById(InstanceId);
	if (!Found)
	{
		// item equipado nao esta no inventario: descarte exige desequipar antes (contrato explicito)
		return FAoaLootResult::MakeError(EAoaLootOp::NotFound, TEXT("item inexistente no inventario (equipado ou nao possuido)"));
	}
	if (Quantity < 1 || Quantity > Found->Quantity)
	{
		return FAoaLootResult::MakeError(EAoaLootOp::InvalidQuantity, FString::Printf(TEXT("quantidade invalida (%d de %d)"), Quantity, Found->Quantity));
	}
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Found->DefinitionId);
	if (!Def) { return FAoaLootResult::MakeError(EAoaLootOp::NotFound, TEXT("definicao inexistente")); }
	if (!Def->bDiscardable)
	{
		return FAoaLootResult::MakeError(EAoaLootOp::NotDiscardable, FString::Printf(TEXT("%s nao pode ser descartado"), *Def->DisplayName.ToString()));
	}
	const FName DefId = Found->DefinitionId;
	const FAoaItemEnhancement Options = Found->Enhancement;
	const int32 Qty = Quantity;

	// commit: retira do inventario atomicamente e cria UMA entidade; falha no spawn restaura o inventario
	const FAoaInventoryStateBackup Backup = Inventory->BackupState();
	const FAoaInvResult RemRes = Inventory->TryRemove(InstanceId, Quantity);
	if (!RemRes.bSuccess)
	{
		Inventory->RestoreState(Backup);
		return FAoaLootResult::MakeError(EAoaLootOp::InvalidQuantity, RemRes.Detail);
	}
	const FAoaLootResult SpawnRes = SpawnLootEntity(DefId, Qty, OwnerId, DropLocation, NowSeconds + LootLifetimeSeconds, true, NowSeconds, &Options);
	if (!SpawnRes.bSuccess)
	{
		Inventory->RestoreState(Backup);
		return SpawnRes;
	}
	FAoaLootResult Result = SpawnRes;
	Result.InventoryRevision = Inventory->GetRevision();
	RecordOp(OpId, Sig, Result);
	OnLootDiscarded.Broadcast(DefId, Qty);
	return Result;
}

int32 AAoaLootManager::CleanupExpired(double NowSeconds)
{
	int32 Removed = 0;
	for (int32 i = ActiveLoot.Num() - 1; i >= 0; --i)
	{
		AAoaLootEntity* Entity = ActiveLoot[i];
		if (!IsValid(Entity)) { ActiveLoot.RemoveAt(i); continue; }
		if (NowSeconds >= Entity->ExpireAtSeconds)
		{
			const FName DefId = Entity->DefinitionId;
			const int32 Qty = Entity->Quantity;
			ActiveLoot.RemoveAt(i);
			Entity->Destroy();
			OnLootExpired.Broadcast(DefId, Qty);
			++Removed;
		}
	}
	// poda registros coletados antigos (nao toca inventario nem entidades ativas)
	for (int32 i = CollectedLoot.Num() - 1; i >= 0; --i)
	{
		if (!IsValid(CollectedLoot[i].Get()) || NowSeconds >= CollectedLoot[i]->ExpireAtSeconds + 60.0)
		{
			AAoaLootEntity* Collected = CollectedLoot[i].Get();
			CollectedLoot.RemoveAt(i);
			if (IsValid(Collected)) { Collected->Destroy(); }
		}
	}
	return Removed;
}

int32 AAoaLootManager::GetActiveLootCount() const
{
	int32 N = 0;
	for (const TObjectPtr<AAoaLootEntity>& E : ActiveLoot) { if (E) { ++N; } }
	return N;
}

AAoaLootEntity* AAoaLootManager::FindNearestActiveLoot(const FVector& From) const
{
	AAoaLootEntity* Best = nullptr;
	double BestDist = TNumericLimits<double>::Max();
	for (const TObjectPtr<AAoaLootEntity>& E : ActiveLoot)
	{
		if (!IsValid(E.Get()) || E->bCollected) { continue; }
		const double D = FVector::Dist(From, E->GetActorLocation());
		if (D < BestDist) { BestDist = D; Best = E; }
	}
	return Best;
}

AAoaLootEntity* AAoaLootManager::FindForCollection(const FVector& From, const FGuid& CollectorId,
	double NowSeconds, const UAoaInventoryComponent& Inventory) const
{
	AAoaLootEntity* Best = nullptr;
	AAoaLootEntity* NearestFull = nullptr;
	double BestSq = FMath::Square(static_cast<double>(CollectRangeCm) + 0.01);
	double FullSq = BestSq;
	for (const TObjectPtr<AAoaLootEntity>& Entry : ActiveLoot)
	{
		AAoaLootEntity* E = Entry.Get();
		if (!IsValid(E) || E->bCollected || NowSeconds >= E->ExpireAtSeconds) { continue; }
		if (E->OwnerId.IsValid() && E->OwnerId != CollectorId) { continue; }
		const double DistSq = FVector::DistSquared(From, E->GetActorLocation());
		if (DistSq > BestSq) { continue; }
		FString Why;
		if (E->Enhancement.HasInstanceOptions() ? Inventory.CanAddInstance(E->DefinitionId, Why) : Inventory.CanAddQuantity(E->DefinitionId, E->Quantity, Why))
		{
			Best = E;
			BestSq = DistSq;
		}
		else if (!Best && DistSq <= FullSq)
		{
			NearestFull = E;
			FullSq = DistSq;
		}
	}
	// Se nada cabe, TryCollect devolve a mensagem de mochila cheia para o item mais proximo.
	return Best ? Best : NearestFull;
}
