// Testes Automation U09 - Mundo jogavel, IA de monstros, spawners e progressao (U09-01..U09-12)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Combat/AoaCombatFormulas.h"
#include "Combat/AoaEnemyActor.h"
#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "Foundation/AoaHud.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Loot/AoaLootEntity.h"
#include "Loot/AoaLootManager.h"
#include "Progression/AoaProgressionComponent.h"
#include "World/AoaMonsterDefinition.h"
#include "World/AoaMonsterSpawner.h"
#include "World/AoaMonsterAIController.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "EngineUtils.h"
#include "TimerManager.h"

namespace
{
	UWorld* MakeU09World(const FString& Name)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, *Name);
		if (!World) { return nullptr; }
		FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
		Ctx.SetCurrentWorld(World);
		World->AddToRoot();
		World->InitializeActorsForPlay(FURL());
		World->GetWorldSettings()->NotifyBeginPlay();
		return World;
	}

	void EndU09World(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	void TickU09World(UWorld* World, float Dt, int32 Steps)
	{
		for (int32 i = 0; i < Steps && World; ++i)
		{
			// Mundo transitorio de teste: avanca o relogio sem tickar atores (TimeOnly), ticka os timers
			// e entao executa o Tick de cada ator exatamente uma vez (no PIE o loop da engine faz o mesmo).
			World->Tick(LEVELTICK_TimeOnly, Dt);
			// FTimerManager ignora um segundo Tick no mesmo GFrameCounter (ausente no loop manual de teste).
			++GFrameCounter;
			World->GetTimerManager().Tick(Dt);
			for (TActorIterator<AActor> It(World); It; ++It)
			{
				AActor* A = *It;
				if (A && A->PrimaryActorTick.bCanEverTick) { A->Tick(Dt); }
			}
		}
	}

	UAoaMonsterDefinition* LoadU09Def(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/AgeOfAether/World/Monsters/%s.%s"), Name, Name);
		return LoadObject<UAoaMonsterDefinition>(nullptr, *Path);
	}

	/** Copia a parte visual/loot de um Data Asset real para uma definicao transitoria com numeros deterministicos. */
	UAoaMonsterDefinition* MakeU09TestDef(UWorld* World, UAoaMonsterDefinition* Template)
	{
		UAoaMonsterDefinition* Def = NewObject<UAoaMonsterDefinition>(World ? static_cast<UObject*>(World) : GetTransientPackage());
		Def->MonsterId = TEXT("TestMonster");
		Def->DisplayName = FText::FromString(TEXT("Hound de Teste"));
		Def->MaxHP = 45; Def->Attack = 9; Def->Defense = 1; Def->MaxMana = 30; Def->Level = 1;
		Def->MoveSpeed = 300.f; Def->AttackRangeCm = 140.f; Def->PerceptionRangeCm = 500.f; Def->LeashRangeCm = 600.f;
		Def->AttackCooldownSeconds = 3.0f; Def->AttackWindupSeconds = 0.2f;
		Def->PatrolRadiusCm = 0.f; Def->PatrolWaitSeconds = 1.f; Def->bAggressive = true;
		Def->XP = 20; Def->LootSeed = 2021; Def->RespawnSeconds = 5.f;
		Def->CapsuleRadius = 55.f; Def->CapsuleHalfHeight = 95.f; Def->MeshScale = 1.f;
		if (Template)
		{
			Def->Mesh = Template->Mesh;
			Def->AnimIdle = Template->AnimIdle; Def->AnimWalk = Template->AnimWalk;
			Def->AnimAttack1 = Template->AnimAttack1; Def->AnimAttack2 = Template->AnimAttack2;
			Def->AnimHit = Template->AnimHit; Def->AnimDeath = Template->AnimDeath;
			Def->VfxMesh = Template->VfxMesh; Def->VfxAnim = Template->VfxAnim; Def->VfxScale = Template->VfxScale;
			Def->LootTable = Template->LootTable;
			Def->MeshScale = Template->MeshScale; Def->CapsuleRadius = Template->CapsuleRadius; Def->CapsuleHalfHeight = Template->CapsuleHalfHeight;
		}
		return Def;
	}

	AAoaEnemyActor* SpawnU09Enemy(UWorld* World, UAoaMonsterDefinition* Def, const FVector& Loc, int32 LevelOverride = 0)
	{
		const FTransform Xf(FRotator::ZeroRotator, Loc);
		AAoaEnemyActor* E = World->SpawnActorDeferred<AAoaEnemyActor>(AAoaEnemyActor::StaticClass(), Xf, nullptr, nullptr,
			ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (!E) { return nullptr; }
		E->Definition = Def;
		E->DefinitionLevelOverride = LevelOverride;
		E->FinishSpawning(Xf);
		if (E && !E->GetController()) { E->SpawnDefaultController(); }
		return E;
	}

	AAoaCharacter* SpawnU09Char(UWorld* World, const FVector& Loc, bool bDisableMovement = true)
	{
		AAoaCharacter* C = World->SpawnActor<AAoaCharacter>(Loc, FRotator::ZeroRotator);
		if (C && bDisableMovement && C->GetCharacterMovement())
		{
			// mundo transitorio sem piso: desliga o tick do movimento para o personagem nao cair por gravidade
			C->GetCharacterMovement()->SetComponentTickEnabled(false);
		}
		return C;
	}

	void FillU09Inventory(UAoaInventoryComponent* In, int32 LeaveFreeCells = 0)
	{
		int32 Free = 64 - LeaveFreeCells;
		for (int32 Y = 0; Y < 8 && Free > 0; ++Y)
		{
			for (int32 X = 0; X < 8 && Free > 0; ++X)
			{
				if (!In->IsCellOccupied(X, Y)) { In->TryAdd(TEXT("aoa.frag.ardosia"), 1, X, Y); --Free; }
			}
		}
	}
}

// U09-01: Data Assets reais distintos (Hound/HellSpider/Giant) com modelo, clipes, atributos, IA, XP e loot configuraveis
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0901Definitions, "AgeOfAether.U09.U0901_MonsterDefinitionAssets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0901Definitions::RunTest(const FString&)
{
	UAoaMonsterDefinition* Hound = LoadU09Def(TEXT("DA_Hound"));
	UAoaMonsterDefinition* Spider = LoadU09Def(TEXT("DA_HellSpider"));
	UAoaMonsterDefinition* Giant = LoadU09Def(TEXT("DA_Giant"));
	TestNotNull(TEXT("DA_Hound existe"), Hound);
	TestNotNull(TEXT("DA_HellSpider existe"), Spider);
	TestNotNull(TEXT("DA_Giant existe"), Giant);
	if (!Hound || !Spider || !Giant) { return false; }

	UAoaMonsterDefinition* Defs[3] = { Hound, Spider, Giant };
	const TCHAR* MeshTokens[3] = { TEXT("Monster02"), TEXT("Monster09"), TEXT("Monster06") };
	TSet<FString> Meshes;
	for (int32 i = 0; i < 3; ++i)
	{
		UAoaMonsterDefinition* D = Defs[i];
		USkeletalMesh* M = D->Mesh.LoadSynchronous();
		UAnimSequence* Idle = D->AnimIdle.LoadSynchronous();
		UAnimSequence* Walk = D->AnimWalk.LoadSynchronous();
		UAnimSequence* Atk1 = D->AnimAttack1.LoadSynchronous();
		UAnimSequence* Atk2 = D->AnimAttack2.LoadSynchronous();
		UAnimSequence* Hit = D->AnimHit.LoadSynchronous();
		UAnimSequence* Die = D->AnimDeath.LoadSynchronous();
		TestNotNull(FString::Printf(TEXT("%s mesh carregado"), *D->MonsterId.ToString()), M);
		TestTrue(FString::Printf(TEXT("%s mesh %s"), *D->MonsterId.ToString(), MeshTokens[i]), M && M->GetName().Contains(MeshTokens[i]));
		if (M) { Meshes.Add(M->GetPathName()); }
		TestNotNull(FString::Printf(TEXT("%s idle"), *D->MonsterId.ToString()), Idle);
		TestNotNull(FString::Printf(TEXT("%s walk/run"), *D->MonsterId.ToString()), Walk);
		TestNotNull(FString::Printf(TEXT("%s attack1"), *D->MonsterId.ToString()), Atk1);
		TestNotNull(FString::Printf(TEXT("%s attack2"), *D->MonsterId.ToString()), Atk2);
		TestNotNull(FString::Printf(TEXT("%s hit"), *D->MonsterId.ToString()), Hit);
		TestNotNull(FString::Printf(TEXT("%s death"), *D->MonsterId.ToString()), Die);
		TestTrue(FString::Printf(TEXT("%s HP/ATQ/DEF/XP > 0"), *D->MonsterId.ToString()), D->MaxHP > 0 && D->Attack > 0 && D->Defense >= 0 && D->XP > 0);
		TestTrue(FString::Printf(TEXT("%s IA configuravel > 0"), *D->MonsterId.ToString()),
			D->MoveSpeed > 0.f && D->AttackRangeCm > 0.f && D->PerceptionRangeCm > 0.f && D->LeashRangeCm >= D->PerceptionRangeCm && D->AttackCooldownSeconds > 0.f && D->AttackWindupSeconds > 0.f);
		TestTrue(FString::Printf(TEXT("%s loot table propria"), *D->MonsterId.ToString()), D->LootTable.Num() > 0 && D->RespawnSeconds > 0.f && D->VfxMesh.LoadSynchronous() != nullptr);
		TestTrue(FString::Printf(TEXT("%s clips reais distintos"), *D->MonsterId.ToString()), Idle && Atk1 && Die && Idle != Atk1 && Atk1 != Die);
	}
	TestEqual(TEXT("3 modelos distintos"), Meshes.Num(), 3);

	UWorld* World = MakeU09World(TEXT("AoaU09DefWorld"));
	if (!World) { return false; }
	AAoaEnemyActor* H = SpawnU09Enemy(World, Hound, FVector(0.f, 0.f, 0.f));
	TestNotNull(TEXT("Hound spawnado"), H);
	if (H)
	{
		TestEqual(TEXT("def atribuida"), H->GetMonsterDefinition(), Hound);
		TestEqual(TEXT("nivel 1"), H->GetEffectiveLevel(), 1);
		TestEqual(TEXT("XP 20"), H->GetEffectiveXP(), 20);
		TestEqual(TEXT("HP max 45"), H->GetAttributes()->GetMaxHP(), 45);
		TestTrue(TEXT("mesh Monster02 aplicada"), H->GetMeshComponent() && H->GetMeshComponent()->GetSkeletalMeshAsset() && H->GetMeshComponent()->GetSkeletalMeshAsset()->GetName().Contains(TEXT("Monster02")));
		TestTrue(TEXT("clipe idle real Hound"), H->GetCurrentClipName().Contains(TEXT("Monster02_Act00")));
	}
	AAoaEnemyActor* H3 = SpawnU09Enemy(World, Hound, FVector(400.f, 0.f, 0.f), 3);
	if (H3)
	{
		TestEqual(TEXT("override de nivel 3"), H3->GetEffectiveLevel(), 3);
		TestEqual(TEXT("HP escalado 45*1.4=63"), H3->GetAttributes()->GetMaxHP(), 63);
		TestEqual(TEXT("XP escalado 20*1.4=28"), H3->GetEffectiveXP(), 28);
		TestEqual(TEXT("ATQ escalado 9*1.2=11"), H3->GetAttributes()->GetEffectiveAttack(), 11);
	}
	AAoaEnemyActor* Legacy = World->SpawnActor<AAoaEnemyActor>(FVector(-400.f, 0.f, 0.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("inimigo legado spawnado"), Legacy);
	if (Legacy)
	{
		TestNull(TEXT("legado sem Definition"), Legacy->GetMonsterDefinition());
		TestEqual(TEXT("legado XP 0"), Legacy->GetEffectiveXP(), 0);
		TestEqual(TEXT("legado HP 60"), Legacy->GetAttributes()->GetMaxHP(), 60);
		TestTrue(TEXT("legado mesh Monster06"), Legacy->GetMeshComponent() && Legacy->GetMeshComponent()->GetSkeletalMeshAsset() && Legacy->GetMeshComponent()->GetSkeletalMeshAsset()->GetName().Contains(TEXT("Monster06")));
	}
	EndU09World(World);
	return true;
}

// U09-02: progressao funcional - XP para proximo nivel, multiplos niveis, crescimento de atributos e equipamento preservado
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0902Progression, "AgeOfAether.U09.U0902_ProgressionXPAndGrowth",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0902Progression::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09ProgWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU09Char(World, FVector(0.f, 0.f, 0.f));
	UAoaProgressionComponent* P = Char ? Char->GetProgression() : nullptr;
	TestNotNull(TEXT("componente de progressao"), P);
	if (!Char || !P) { EndU09World(World); return false; }

	TestEqual(TEXT("nivel inicial 1"), P->GetLevel(), 1);
	TestEqual(TEXT("XP inicial 0"), P->GetCurrentXP(), 0);
	TestEqual(TEXT("XP para nivel 2 = 100"), P->GetXPToNext(), 100);
	TestEqual(TEXT("XP nivel 1 = 100"), P->GetXPForLevel(1), 100);
	TestEqual(TEXT("XP nivel 2 = 150"), P->GetXPForLevel(2), 150);
	TestEqual(TEXT("XP nivel 3 = 200"), P->GetXPForLevel(3), 200);
	TestEqual(TEXT("HP base 100"), Char->GetAttributes()->GetMaxHP(), 100);

	int32 LevelUps = 0;
	P->OnLevelUp.AddLambda([&LevelUps](int32) { ++LevelUps; });

	Char->GrantXP(50);
	TestEqual(TEXT("XP 50 mantem nivel 1"), P->GetLevel(), 1);
	TestEqual(TEXT("XP parcial 50"), P->GetCurrentXP(), 50);
	TestEqual(TEXT("sem evento de nivel ainda"), LevelUps, 0);

	Char->GrantXP(50);
	TestEqual(TEXT("sobe para nivel 2"), P->GetLevel(), 2);
	TestEqual(TEXT("XP zerado no novo nivel"), P->GetCurrentXP(), 0);
	TestEqual(TEXT("proximo 150"), P->GetXPToNext(), 150);
	TestEqual(TEXT("1 evento de level up"), LevelUps, 1);
	TestEqual(TEXT("nivel no personagem"), Char->GetCharacterLevel(), 2);
	TestEqual(TEXT("HP +12 = 112"), Char->GetAttributes()->GetMaxHP(), 112);
	TestEqual(TEXT("MP +6 = 66"), Char->GetAttributes()->GetMaxMana(), 66);
	TestEqual(TEXT("ATQ +2 = 12"), Char->GetAttributes()->GetEffectiveAttack(), 12);
	TestEqual(TEXT("DEF +1 = 6"), Char->GetAttributes()->GetEffectiveDefense(), 6);
	TestEqual(TEXT("HP atual restaurado ao novo maximo"), Char->GetAttributes()->GetCurrentHP(), 112);

	Char->GrantXP(350); // 150 (nv2->3) + 200 (nv3->4) = 450 total
	TestEqual(TEXT("dois niveis de uma vez -> nivel 4"), P->GetLevel(), 4);
	TestEqual(TEXT("XP restante 0"), P->GetCurrentXP(), 0);
	TestEqual(TEXT("proximo 250"), P->GetXPToNext(), 250);
	TestEqual(TEXT("3 eventos de level up"), LevelUps, 3);
	TestEqual(TEXT("total XP 450"), P->GetTotalXP(), static_cast<int64>(450));
	TestEqual(TEXT("HP nivel 4 = 136"), Char->GetAttributes()->GetMaxHP(), 136);
	TestEqual(TEXT("ATQ nivel 4 = 16"), Char->GetAttributes()->GetEffectiveAttack(), 16);
	TestEqual(TEXT("DEF nivel 4 = 8"), Char->GetAttributes()->GetEffectiveDefense(), 8);

	// equipamento preservado apos evolucao: espada +8 ATQ, escudo +4 DEF/+15 HP
	FGuid SwordId, ShieldId;
	TestTrue(TEXT("adiciona espada"), Char->GetInventory()->TryAdd(TEXT("aoa.espada.aco"), 1, -1, -1, SwordId).bSuccess);
	TestTrue(TEXT("equipa espada"), Char->GetEquipment()->TryEquip(Char->GetInventory(), SwordId).bSuccess);
	TestTrue(TEXT("adiciona escudo"), Char->GetInventory()->TryAdd(TEXT("aoa.escudo.aco"), 1, -1, -1, ShieldId).bSuccess);
	TestTrue(TEXT("equipa escudo"), Char->GetEquipment()->TryEquip(Char->GetInventory(), ShieldId).bSuccess);
	TestEqual(TEXT("ATQ 16+8=24"), Char->GetAttributes()->GetEffectiveAttack(), 24);
	TestEqual(TEXT("DEF 8+4=12"), Char->GetAttributes()->GetEffectiveDefense(), 12);
	TestEqual(TEXT("HP max 136+15=151"), Char->GetAttributes()->GetMaxHP(), 151);

	Char->GrantXP(250); // nv4->5
	TestEqual(TEXT("nivel 5"), P->GetLevel(), 5);
	TestEqual(TEXT("HP 136+12=148 +15 equip = 163"), Char->GetAttributes()->GetMaxHP(), 163);
	TestEqual(TEXT("ATQ 16+2+8=26"), Char->GetAttributes()->GetEffectiveAttack(), 26);
	TestEqual(TEXT("DEF 8+1+4=13"), Char->GetAttributes()->GetEffectiveDefense(), 13);
	TestTrue(TEXT("equipamento continua equipado"), Char->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Weapon));
	TestTrue(TEXT("vivo e com HP > 0"), Char->GetAttributes()->IsAlive() && Char->GetAttributes()->GetCurrentHP() > 0);

	P->ResetProgression();
	TestEqual(TEXT("reset volta ao nivel 1"), P->GetLevel(), 1);
	TestEqual(TEXT("reset zera XP total"), P->GetTotalXP(), static_cast<int64>(0));
	EndU09World(World);
	return true;
}

// U09-03: morte de monstro concede XP e loot UMA unica vez (sem duplicar em morte/dano repetido)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0903RewardsOnce, "AgeOfAether.U09.U0903_KillRewardsOnceNoDuplicate",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0903RewardsOnce::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09RewardWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU09Char(World, FVector(0.f, 0.f, 0.f));
	AAoaLootManager* Manager = World->SpawnActor<AAoaLootManager>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator);
	UAoaMonsterDefinition* Hound = LoadU09Def(TEXT("DA_Hound"));
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, Hound);
	AAoaEnemyActor* Enemy = SpawnU09Enemy(World, Def, FVector(120.f, 0.f, 0.f));
	TestNotNull(TEXT("char"), Char); TestNotNull(TEXT("manager"), Manager); TestNotNull(TEXT("enemy"), Enemy);
	if (!Char || !Manager || !Enemy || !Def) { EndU09World(World); return false; }
	if (Manager) { Manager->bAutoCleanup = false; }
	// Exercita tambem uma morte apos o primeiro tick. LOOT11 cobre o proprio frame de spawn.
	TickU09World(World, 0.02f, 1);

	int32 DeathEvents = 0;
	Enemy->OnEnemyDied.AddLambda([&DeathEvents](AAoaEnemyActor*) { ++DeathEvents; });
	const int32 EnemyXP = Enemy->GetEffectiveXP();
	TestEqual(TEXT("XP efetivo 20"), EnemyXP, 20);

	Enemy->GetAttributes()->ApplyIncomingDamage(100000);
	TestTrue(TEXT("inimigo morto"), Enemy->IsDead());
	TestEqual(TEXT("estado Dead"), (int32)Enemy->GetAIState(), (int32)EAoaAIState::Dead);
	TestTrue(TEXT("clipe de morte Act06"), Enemy->GetCurrentClipName().Contains(TEXT("Act06")));
	TestEqual(TEXT("1 evento de morte"), DeathEvents, 1);
	TestEqual(TEXT("DeathHandledCount 1"), Enemy->DeathHandledCount, 1);
	TestEqual(TEXT("XP concedido ao jogador"), Char->GetProgression()->GetTotalXP(), static_cast<int64>(EnemyXP));
	TestTrue(TEXT("flag de recompensa"), Enemy->bRewardsGranted);
	TestTrue(TEXT("flag de loot"), Enemy->bLootGenerated);
	TestTrue(TEXT("loot gerado pelo menos 1"), Manager && Manager->GetActiveLootCount() >= 1);
	const int32 LootAfterFirst = Manager ? Manager->GetActiveLootCount() : 0;
	bool bLootFromTable = LootAfterFirst > 0;
	if (Manager)
	{
		for (AAoaLootEntity* L : Manager->GetActiveLoot())
		{
			bool bFound = false;
			for (const FAoaLootTableEntry& E : Def->LootTable) { if (L && E.DefinitionId == L->DefinitionId) { bFound = true; break; } }
			if (!bFound) { bLootFromTable = false; }
		}
	}
	TestTrue(TEXT("loot veio da tabela da definicao"), bLootFromTable);

	// dano/morte repetidos e chamada manual de recompensa nao duplicam XP, loot ou eventos
	Enemy->GetAttributes()->ApplyIncomingDamage(100000);
	Enemy->GrantRewardsOnce();
	Enemy->OnEnemyDied.Broadcast(Enemy);
	const TArray<AAoaLootEntity*> Again = Manager ? Manager->GenerateLootForEnemy(Enemy, Char->GetPlayerId(), 55.0) : TArray<AAoaLootEntity*>();
	TestEqual(TEXT("XP continua 20"), Char->GetProgression()->GetTotalXP(), static_cast<int64>(EnemyXP));
	TestEqual(TEXT("DeathHandledCount continua 1"), Enemy->DeathHandledCount, 1);
	TestEqual(TEXT("loot nao duplicou"), Manager ? Manager->GetActiveLootCount() : -1, LootAfterFirst);
	TestEqual(TEXT("GenerateLoot repetido retorna vazio"), Again.Num(), 0);

	// segundo inimigo vivo: morte concede de novo (nao e bloqueio global)
	AAoaEnemyActor* Enemy2 = SpawnU09Enemy(World, Def, FVector(-120.f, 0.f, 0.f));
	if (Enemy2)
	{
		TickU09World(World, 0.02f, 1);
		Enemy2->GetAttributes()->ApplyIncomingDamage(100000);
		TestEqual(TEXT("segundo inimigo concede XP"), Char->GetProgression()->GetTotalXP(), static_cast<int64>(EnemyXP * 2));
		TestTrue(TEXT("loot do segundo inimigo gerado"), Manager && Manager->GetActiveLootCount() > LootAfterFirst);
	}
	EndU09World(World);
	return true;
}

// U09-04: IA real - Idle -> deteccao -> Chase (anda com clipe) -> Attack (windup) -> dano no jogador; recompensas/estado
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0904AIChaseAttack, "AgeOfAether.U09.U0904_AIIdlePerceptionChaseAttack",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0904AIChaseAttack::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09AIWorld"));
	if (!World) { return false; }
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, LoadU09Def(TEXT("DA_Hound")));
	AAoaCharacter* Char = SpawnU09Char(World, FVector(2000.f, 0.f, 0.f));
	AAoaEnemyActor* Enemy = SpawnU09Enemy(World, Def, FVector(0.f, 0.f, 0.f));
	TestNotNull(TEXT("char"), Char); TestNotNull(TEXT("enemy"), Enemy);
	if (!Char || !Enemy) { EndU09World(World); return false; }
	TestNotNull(TEXT("controller de IA"), Enemy->GetController());
	TestNotNull(TEXT("AIController e AAoaMonsterAIController"), Cast<AAoaMonsterAIController>(Enemy->GetController()));

	TickU09World(World, 0.1f, 3);
	TestEqual(TEXT("jogador fora da percepcao -> Idle"), (int32)Enemy->GetAIState(), (int32)EAoaAIState::Idle);
	TestEqual(TEXT("HP do jogador intacto"), Char->GetAttributes()->GetCurrentHP(), 100);
	TestEqual(TEXT("clipe idle"), Enemy->GetCurrentClipName().Contains(TEXT("Act00")), true);

	// jogador entra na percepcao (400 <= 500) -> Chase, anda em direcao ao jogador
	Char->SetActorLocation(FVector(400.f, 0.f, 0.f));
	TickU09World(World, 0.1f, 1);
	TestEqual(TEXT("detectou jogador -> Chase"), (int32)Enemy->GetAIState(), (int32)EAoaAIState::Chase);
	TestTrue(TEXT("e agressivo"), Enemy->IsAggroActive());

	bool bSawAttack = false, bSawWalkClip = false, bSawAttackClip = false;
	const FVector StartX = Enemy->GetActorLocation();
	int32 Steps = 0;
	for (; Steps < 60; ++Steps)
	{
		TickU09World(World, 0.1f, 1);
		if (Enemy->GetAIState() == EAoaAIState::Attack) { bSawAttack = true; }
		const FString Clip = Enemy->GetCurrentClipName();
		if (Clip.Contains(TEXT("Act02"))) { bSawWalkClip = true; }
		if (Clip.Contains(TEXT("Act03")) || Clip.Contains(TEXT("Act04"))) { bSawAttackClip = true; }
		if (Char->GetLastDamageReceived() > 0) { break; }
	}
	TestTrue(TEXT("perseguiu o jogador (moveu no eixo X)"), Enemy->GetActorLocation().X - StartX.X > 100.f);
	TestTrue(TEXT("entrou em Attack"), bSawAttack);
	TestTrue(TEXT("usou clipe de caminhada Act02 ao perseguir"), bSawWalkClip);
	TestTrue(TEXT("usou clipe de ataque Act03/Act04"), bSawAttackClip);
	TestTrue(TEXT("atacou e causou dano real no jogador"), Char->GetLastDamageReceived() > 0 && Char->GetAttributes()->GetCurrentHP() < 100);
	TestEqual(TEXT("HP atual = 100 - dano recebido"), Char->GetAttributes()->GetCurrentHP(), 100 - Char->GetLastDamageReceived());
	TestEqual(TEXT("TotalDamageReceived soma o dano"), Char->GetTotalDamageReceived(), Char->GetLastDamageReceived());
	TestTrue(TEXT("estado de combate ativo"), Char->IsInCombat());
	TestEqual(TEXT("ataque resolvido sem ficar pendente"), Enemy->IsAttackPending(), false);
	EndU09World(World);
	return true;
}

// U09-05: obstaculo bloqueia linha de visao/ataque; leash leva a Return e cura/volta a origem (Idle)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0905LOSLeashReturn, "AgeOfAether.U09.U0905_ObstacleLOSLeashReturnHeal",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0905LOSLeashReturn::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09LOSWorld"));
	if (!World) { return false; }
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, LoadU09Def(TEXT("DA_Hound")));
	Def->PerceptionRangeCm = 520.f; Def->LeashRangeCm = 600.f; Def->AttackRangeCm = 140.f;
	AAoaCharacter* Char = SpawnU09Char(World, FVector(380.f, 0.f, 0.f));
	// parede de 200cm de largura/altura entre inimigo (x=0) e jogador (x=380)
	AStaticMeshActor* Blocker = World->SpawnActor<AStaticMeshActor>(FVector(200.f, 0.f, 80.f), FRotator::ZeroRotator);
	if (Blocker)
	{
		Blocker->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Blocker->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
		Blocker->SetActorScale3D(FVector(0.4f, 4.f, 4.f));
		Blocker->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
	}
	AAoaEnemyActor* Enemy = SpawnU09Enemy(World, Def, FVector(0.f, 0.f, 0.f));
	TestNotNull(TEXT("char"), Char); TestNotNull(TEXT("blocker"), Blocker); TestNotNull(TEXT("enemy"), Enemy);
	if (!Char || !Enemy || !Blocker) { EndU09World(World); return false; }
	TestTrue(TEXT("parede tem cubo de colisao"), Blocker->GetStaticMeshComponent()->GetStaticMesh() != nullptr);

	TestFalse(TEXT("LOS bloqueada pela parede"), Enemy->HasLineOfSightTo(Char));
	TickU09World(World, 0.1f, 3);
	TestEqual(TEXT("sem LOS nao detecta o jogador (permanece Idle)"), (int32)Enemy->GetAIState(), (int32)EAoaAIState::Idle);
	Enemy->ForceAggro(Char);
	TestEqual(TEXT("ForceAggro -> Chase"), (int32)Enemy->GetAIState(), (int32)EAoaAIState::Chase);
	TickU09World(World, 0.1f, 15);
	TestFalse(TEXT("nao atacou atraves do obstaculo"), Char->GetLastDamageReceived() > 0);
	TestEqual(TEXT("HP intacto atras do obstaculo"), Char->GetAttributes()->GetCurrentHP(), 100);
	TestTrue(TEXT("nao entrou em Attack com LOS bloqueada"), Enemy->GetAIState() != EAoaAIState::Attack);

	// remove o obstaculo: agora a IA ve, persegue e ataca de verdade
	World->DestroyActor(Blocker);
	TestTrue(TEXT("LOS liberada sem a parede"), Enemy->HasLineOfSightTo(Char));
	bool bDamaged = false;
	for (int32 i = 0; i < 50 && !bDamaged; ++i)
	{
		TickU09World(World, 0.1f, 1);
		bDamaged = Char->GetLastDamageReceived() > 0;
	}
	TestTrue(TEXT("sem obstaculo o monstro ataca e causa dano"), bDamaged);

	// leash: jogador some e inimigo e levado para alem do limite de perseguicao -> Return
	Char->SetActorLocation(FVector(5000.f, 5000.f, 0.f));
	Enemy->SetActorLocation(FVector(0.f, -700.f, 0.f));
	const int32 HPBefore = Enemy->GetAttributes()->GetCurrentHP();
	Enemy->GetAttributes()->ApplyIncomingDamage(12);
	TestTrue(TEXT("inimigo ferido antes de retornar"), Enemy->GetAttributes()->GetCurrentHP() < Enemy->GetAttributes()->GetMaxHP());
	// hit stun (<=0.9s) atrasa a reacao; apos ele o leash leva a Return
	bool bReturning = false;
	for (int32 i = 0; i < 14 && !bReturning; ++i)
	{
		TickU09World(World, 0.1f, 1);
		bReturning = Enemy->GetAIState() == EAoaAIState::Return;
	}
	TestTrue(TEXT("fora do leash -> Return"), bReturning);
	bool bBackHome = false;
	for (int32 i = 0; i < 70 && !bBackHome; ++i)
	{
		TickU09World(World, 0.1f, 1);
		if (Enemy->GetAIState() == EAoaAIState::Idle) { bBackHome = true; }
	}
	TestTrue(TEXT("voltou para casa e ficou Idle"), bBackHome);
	TestTrue(TEXT("perto da origem"), FVector::Dist2D(Enemy->GetActorLocation(), Enemy->GetHomeLocation()) <= 140.f);
	TestEqual(TEXT("HP restaurado ao voltar para casa"), Enemy->GetAttributes()->GetCurrentHP(), Enemy->GetAttributes()->GetMaxHP());
	TestTrue(TEXT("HP antes estava menor"), HPBefore > 0);
	EndU09World(World);
	return true;
}

// U09-06: combate do jogador - fora de alcance recusa sem dano; dentro do alcance aplica dano, alvo e estatisticas
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0906RangeAndTarget, "AgeOfAether.U09.U0906_OutOfRangeAttackTargetAndDamageStats",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0906RangeAndTarget::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09RangeWorld"));
	if (!World) { return false; }
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, LoadU09Def(TEXT("DA_Hound")));
	Def->bAggressive = false;
	AAoaCharacter* Char = SpawnU09Char(World, FVector(600.f, 0.f, 0.f));
	AAoaEnemyActor* Enemy = SpawnU09Enemy(World, Def, FVector(0.f, 0.f, 0.f));
	TestNotNull(TEXT("char"), Char); TestNotNull(TEXT("enemy"), Enemy);
	if (!Char || !Enemy) { EndU09World(World); return false; }
	TestEqual(TEXT("HP inicial 45"), Enemy->GetAttributes()->GetCurrentHP(), 45);

	const FAoaCombatResult Far = Char->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Enemy, 5.0);
	TestFalse(TEXT("ataque fora de alcance falha"), Far.bSuccess);
	TestEqual(TEXT("motivo OutOfRange"), (int32)Far.Op, (int32)EAoaCombatOp::OutOfRange);
	TestEqual(TEXT("HP do inimigo intacto"), Enemy->GetAttributes()->GetCurrentHP(), 45);

	// inimigo fora de alcance tampem nao consegue atacar (mesmo dominio UAoaCombatComponent)
	const FAoaCombatResult EnemyFar = Enemy->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Char, 5.0);
	TestFalse(TEXT("inimigo fora de alcance falha"), EnemyFar.bSuccess);
	TestEqual(TEXT("motivo OutOfRange no inimigo"), (int32)EnemyFar.Op, (int32)EAoaCombatOp::OutOfRange);
	TestEqual(TEXT("jogador intacto"), Char->GetAttributes()->GetCurrentHP(), 100);

	Char->SetActorLocation(FVector(120.f, 0.f, 0.f));
	const FAoaCombatResult Hit = Char->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Enemy, 6.0);
	TestTrue(TEXT("ataque dentro do alcance acerta"), Hit.bSuccess);
	TestTrue(TEXT("dano aplicado > 0"), Hit.FinalDamage > 0);
	TestEqual(TEXT("HP do inimigo reduzido"), Enemy->GetAttributes()->GetCurrentHP(), 45 - Hit.FinalDamage);
	TestEqual(TEXT("alvo selecionado"), Char->GetCurrentTarget(), Enemy);
	TestTrue(TEXT("nome do alvo com nivel"), Char->GetCurrentTargetName().Contains(TEXT("Hound de Teste")) && Char->GetCurrentTargetName().Contains(TEXT("Nv 1")));
	TestEqual(TEXT("HP do alvo no HUD/model"), Char->GetCurrentTargetHP(), Enemy->GetAttributes()->GetCurrentHP());
	TestEqual(TEXT("HP max do alvo"), Char->GetCurrentTargetMaxHP(), 45);
	TestEqual(TEXT("ultimo dano causado"), Char->GetLastDamageDealt(), Hit.FinalDamage);
	TestEqual(TEXT("total causado"), Char->GetTotalDamageDealt(), Hit.FinalDamage);
	TestTrue(TEXT("em combate apos atacar"), Char->IsInCombat());

	// habilidade de dano (Golpe Ardosiano) no mesmo alvo, cooldown separado
	const FAoaCombatResult Skill = Char->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, Enemy, 7.0);
	TestTrue(TEXT("habilidade acerta"), Skill.bSuccess);
	TestEqual(TEXT("mana gasta 15"), Skill.ManaSpent, 15);
	TestEqual(TEXT("mana atual 45"), Char->GetAttributes()->GetCurrentMana(), 45);
	TestTrue(TEXT("dano da habilidade maior que basico"), Skill.FinalDamage > Hit.FinalDamage);
	TestEqual(TEXT("total causado acumulado"), Char->GetTotalDamageDealt(), Hit.FinalDamage + Skill.FinalDamage);
	EndU09World(World);
	return true;
}

// U09-07: contrato de morte/respawn do jogador - morte unica, sem perda de XP/inventario, respawn no ponto seguro
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0907DeathRespawn, "AgeOfAether.U09.U0907_PlayerDeathRespawnContract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0907DeathRespawn::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09DeathWorld"));
	if (!World) { return false; }
	// movimento desligado (sem piso no mundo transitorio), mas o Tick do personagem permanece ativo para o respawn
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, LoadU09Def(TEXT("DA_Hound")));
	AAoaCharacter* Char = SpawnU09Char(World, FVector(0.f, 0.f, 0.f));
	TestNotNull(TEXT("char"), Char);
	if (!Char) { EndU09World(World); return false; }
	Char->PlayerRespawnSeconds = 0.4f;
	Char->SetRespawnPoint(FVector(500.f, 700.f, 90.f));
	Char->GrantXP(40);
	FGuid SwordId;
	Char->GetInventory()->TryAdd(TEXT("aoa.espada.aco"), 1, -1, -1, SwordId);
	Char->GetEquipment()->TryEquip(Char->GetInventory(), SwordId);
	const int32 InvRevBefore = Char->GetInventory()->QuerySnapshot().Revision;
	const int32 InvCellsBefore = Char->GetInventory()->GetOccupiedCellCount();
	const int32 LookBefore = Char->GetLookUpCallCount();

	AAoaEnemyActor* Enemy = SpawnU09Enemy(World, Def, FVector(700.f, 700.f, 0.f));
	if (Enemy) { Enemy->ForceAggro(Char); }
	TestEqual(TEXT("inimigo em Chase"), Enemy ? (int32)Enemy->GetAIState() : -1, (int32)EAoaAIState::Chase);

	int32 DeathEvents = 0;
	Char->GetAttributes()->OnDeath.AddLambda([&DeathEvents](UAoaAttributeComponent*) { ++DeathEvents; });
	Char->GetAttributes()->ApplyIncomingDamage(100000);
	TestTrue(TEXT("jogador morto"), Char->IsPlayerDead());
	TestEqual(TEXT("HP 0"), Char->GetAttributes()->GetCurrentHP(), 0);
	TestEqual(TEXT("DeathCount 1"), Char->GetDeathCount(), 1);
	TestEqual(TEXT("evento de morte 1 vez"), DeathEvents, 1);
	TestEqual(TEXT("animacao de morte"), (int32)Char->GetAnimState(), (int32)EAoaAnimState::Death);
	TestTrue(TEXT("respawn pendente > 0"), Char->GetRespawnRemaining() > 0.0 && Char->GetRespawnRemaining() <= 0.4 + 0.01);

	// controles ignorados enquanto morto
	Char->ConsumeMovementInputVector();
	Char->DebugMoveForward(1.f);
	Char->DebugMoveRight(1.f);
	TestTrue(TEXT("movimento bloqueado morto"), Char->ConsumeMovementInputVector().IsNearlyZero());
	Char->DebugLookUp(1.f);
	TestEqual(TEXT("look ignorado morto"), Char->GetLookUpCallCount(), LookBefore);
	Char->TryBasicAttackNearest();
	TestEqual(TEXT("sem dano em inimigo morto"), Char->GetTotalDamageDealt(), 0);

	// segundo dano nao dispara outra morte
	Char->GetAttributes()->ApplyIncomingDamage(1000);
	TestEqual(TEXT("DeathCount continua 1"), Char->GetDeathCount(), 1);
	TestEqual(TEXT("evento de morte continua 1"), DeathEvents, 1);

	// IA para de perseguir jogador morto -> Return
	if (Enemy)
	{
		TickU09World(World, 0.1f, 1);
		TestEqual(TEXT("inimigo retorna quando jogador morre"), (int32)Enemy->GetAIState(), (int32)EAoaAIState::Return);
	}

	// avanca o tempo ate o respawn automatico
	bool bRevived = false;
	for (int32 i = 0; i < 15 && !bRevived; ++i)
	{
		TickU09World(World, 0.1f, 1);
		bRevived = !Char->IsPlayerDead();
	}
	TestTrue(TEXT("renasceu automaticamente"), bRevived);
	TestTrue(TEXT("no ponto de respawn seguro"), FVector::Dist(Char->GetActorLocation(), FVector(500.f, 700.f, 90.f)) < 2.f);
	TestEqual(TEXT("HP cheio"), Char->GetAttributes()->GetCurrentHP(), Char->GetAttributes()->GetMaxHP());
	TestEqual(TEXT("MP cheio"), Char->GetAttributes()->GetCurrentMana(), Char->GetAttributes()->GetMaxMana());
	TestTrue(TEXT("vivo"), Char->GetAttributes()->IsAlive());
	TestEqual(TEXT("DeathCount 1 apos respawn"), Char->GetDeathCount(), 1);
	TestEqual(TEXT("XP preservado"), Char->GetProgression()->GetTotalXP(), static_cast<int64>(40));
	TestEqual(TEXT("inventario preservado"), Char->GetInventory()->GetOccupiedCellCount(), InvCellsBefore);
	TestTrue(TEXT("revisao do inventario sem perda"), Char->GetInventory()->QuerySnapshot().Revision >= InvRevBefore);
	TestTrue(TEXT("equipamento preservado"), Char->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Weapon));
	TestEqual(TEXT("estado Idle apos respawn"), (int32)Char->GetAnimState(), (int32)EAoaAnimState::Idle);
	Char->DebugLookUp(2.f);
	TestEqual(TEXT("controles voltam apos respawn"), Char->GetLookUpCallCount(), LookBefore + 1);
	EndU09World(World);
	return true;
}

// U09-08: spawner modular - MaxAlive, multiplos monstros simultaneos, respawn pos-morte e limpeza de cadaver
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0908Spawner, "AgeOfAether.U09.U0908_SpawnerMaxAliveRespawnMultipleMonsters",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0908Spawner::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09SpawnerWorld"));
	if (!World) { return false; }
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, LoadU09Def(TEXT("DA_Hound")));
	Def->bAggressive = false; Def->MoveSpeed = 0.f; Def->PatrolRadiusCm = 0.f; Def->RespawnSeconds = 0.5f;
	const FTransform Xf(FRotator::ZeroRotator, FVector(0.f, 0.f, 0.f));
	AAoaMonsterSpawner* Spawner = World->SpawnActorDeferred<AAoaMonsterSpawner>(AAoaMonsterSpawner::StaticClass(), Xf);
	TestNotNull(TEXT("spawner criado"), Spawner);
	if (!Spawner) { EndU09World(World); return false; }
	Spawner->MonsterDefinition = Def;
	Spawner->MaxAlive = 3;
	Spawner->SpawnRadiusCm = 60.f;
	Spawner->RespawnIntervalSeconds = 0.6f;
	Spawner->DeathCleanupSeconds = 0.6f;
	Spawner->PatrolRadiusCm = 0.f;
	Spawner->AggroOverride = 0;
	Spawner->SpawnSeed = 777;
	Spawner->bSpawnOnBeginPlay = true;
	Spawner->FinishSpawning(Xf);

	TestEqual(TEXT("MaxAlive: 3 vivos no BeginPlay"), Spawner->GetAliveCount(), 3);
	TArray<AAoaEnemyActor*> Spawned;
	for (TActorIterator<AAoaEnemyActor> It(World); It; ++It) { Spawned.Add(*It); }
	TestEqual(TEXT("3 atores AAoaEnemyActor no mundo"), Spawned.Num(), 3);
	bool bAllDef = Spawned.Num() == 3;
	for (AAoaEnemyActor* E : Spawned) { if (!E || E->GetMonsterDefinition() != Def) { bAllDef = false; } }
	TestTrue(TEXT("todos com a definicao do spawner"), bAllDef);
	TestEqual(TEXT("respawn efetivo 0.6"), Spawner->GetEffectiveRespawnSeconds(), 0.6f);

	TWeakObjectPtr<AAoaEnemyActor> Victim;
	if (Spawned.Num() > 0) { Victim = Spawned[0]; }
	if (Victim.IsValid())
	{
		Victim->GetAttributes()->ApplyIncomingDamage(100000);
	}
	TestEqual(TEXT("apos 1 morte: 2 vivos"), Spawner->GetAliveCount(), 2);
	TestEqual(TEXT("1 respawn pendente"), Spawner->GetPendingRespawns(), 1);

	// antes do intervalo de respawn nao repovoa
	TickU09World(World, 0.1f, 3); // 0.3s
	TestEqual(TEXT("antes de 0.6s ainda 2 vivos"), Spawner->GetAliveCount(), 2);
	// apos o intervalo: repovoa respeitando MaxAlive
	TickU09World(World, 0.1f, 6); // +0.6s = 0.9s
	TestEqual(TEXT("apos respawn: 3 vivos novamente"), Spawner->GetAliveCount(), 3);
	TestEqual(TEXT("sem respawns pendentes"), Spawner->GetPendingRespawns(), 0);
	// limpeza do cadaver apos DeathCleanupSeconds
	TickU09World(World, 0.1f, 10);
	AAoaEnemyActor* VictimPtr = Victim.Get();
	TestTrue(TEXT("cadaver removido do mundo apos limpeza"), VictimPtr == nullptr || VictimPtr->IsActorBeingDestroyed());

	// reduzir MaxAlive e matar dois: nunca ultrapassa o limite
	if (Spawned.Num() >= 3 && Spawned[1] && Spawned[2])
	{
		Spawned[1]->GetAttributes()->ApplyIncomingDamage(100000);
		TestEqual(TEXT("2 vivos com 1 pendente"), Spawner->GetAliveCount(), 2);
		TickU09World(World, 0.1f, 12);
		int32 Alive = 0;
		for (TActorIterator<AAoaEnemyActor> It(World); It; ++It) { if (It->GetAttributes() && It->GetAttributes()->IsAlive()) { ++Alive; } }
		TestTrue(TEXT("respawn manteve no maximo 3 vivos"), Alive <= 3 && Spawner->GetAliveCount() <= 3);
		TestTrue(TEXT("repovoou apos segunda morte"), Spawner->GetAliveCount() == 3);
	}
	EndU09World(World);
	return true;
}

// U09-09: falha de navegacao (sem NavMesh) usa fallback direto; colisao do monstro bloqueia o canal Pawn
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0909NavAndCollision, "AgeOfAether.U09.U0909_NavigationFailureFallbackAndCollision",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0909NavAndCollision::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09NavWorld"));
	if (!World) { return false; }
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, LoadU09Def(TEXT("DA_Hound")));
	Def->bAggressive = false; Def->MoveSpeed = 300.f; Def->PatrolRadiusCm = 0.f; Def->PatrolWaitSeconds = 5.f;
	AAoaEnemyActor* Enemy = SpawnU09Enemy(World, Def, FVector(0.f, 0.f, 0.f));
	TestNotNull(TEXT("enemy"), Enemy);
	if (!Enemy) { EndU09World(World); return false; }

	// colisao fisica: capsula do monstro bloqueia o canal Pawn (jogador nao atravessa)
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(U09CollisionTest), false);
	const bool bHit = World->LineTraceSingleByChannel(Hit, FVector(-400.f, 0.f, 0.f), FVector(400.f, 0.f, 0.f), ECC_Pawn, Params);
	TestTrue(TEXT("trace no canal Pawn acerta a capsula do monstro"), bHit && Hit.GetActor() == Enemy);
	TestEqual(TEXT("capsula bloqueia Pawn"), (int32)Enemy->GetCapsule()->GetCollisionResponseToChannel(ECC_Pawn), (int32)ECR_Block);

	AAoaMonsterAIController* AIC = Cast<AAoaMonsterAIController>(Enemy->GetController());
	TestNotNull(TEXT("AIController"), AIC);
	if (AIC)
	{
		// falha de navegacao: controller sem pawn nao aceita requisicao de movimento
		AIC->UnPossess();
		TestFalse(TEXT("sem pawn/posse a requisicao de navegacao falha"), AIC->RequestMoveTo(FVector(300.f, 0.f, 0.f), 60.f));
		TestFalse(TEXT("ultima requisicao sem sucesso"), AIC->WasLastRequestSuccessful());
		TestFalse(TEXT("sem movimento de path ativo"), AIC->IsMoveRequestActive());
	}
	TestNull(TEXT("monstro sem controller (navegacao indisponivel)"), Enemy->GetController());
	// sem AIC/path o ForceMoveTo retorna false e o fallback direto move o monstro ate o destino
	const bool bPathOk = Enemy->ForceMoveTo(FVector(300.f, 0.f, 0.f));
	TestFalse(TEXT("ForceMoveTo sem navegacao retorna false"), bPathOk);
	TestEqual(TEXT("estado Patrol"), (int32)Enemy->GetAIState(), (int32)EAoaAIState::Patrol);
	TickU09World(World, 0.05f, 5); // 0.25s a 300cm/s = 75cm de deslocamento
	const float X = Enemy->GetActorLocation().X;
	TestTrue(TEXT("fallback moveu o monstro para perto do destino"), X >= 55.f && X <= 250.f);
	EndU09World(World);
	return true;
}

// U09-10: inventario cheio bloqueia coleta de loot (entidade intacta, sem perda/duplicacao)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0910InventoryFull, "AgeOfAether.U09.U0910_InventoryFullBlocksLootCollection",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0910InventoryFull::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09InvFullWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU09Char(World, FVector(0.f, 0.f, 0.f));
	AAoaLootManager* Manager = World->SpawnActor<AAoaLootManager>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("char"), Char); TestNotNull(TEXT("manager"), Manager);
	if (!Char || !Manager) { EndU09World(World); return false; }
	Manager->bAutoCleanup = false;
	UAoaMonsterDefinition* Def = MakeU09TestDef(World, LoadU09Def(TEXT("DA_Hound")));
	Def->bAggressive = false; Def->LootTable.Reset();
	FAoaLootTableEntry Guaranteed; Guaranteed.DefinitionId = TEXT("aoa.reliquia.monstro"); Guaranteed.MinQty = 1; Guaranteed.MaxQty = 1; Guaranteed.Chance = 1.f;
	Def->LootTable.Add(Guaranteed);
	AAoaEnemyActor* Enemy = SpawnU09Enemy(World, Def, FVector(120.f, 0.f, 0.f));
	if (!Enemy) { EndU09World(World); return false; }
	FillU09Inventory(Char->GetInventory(), 0);
	TestEqual(TEXT("inventario 64/64"), Char->GetInventory()->GetOccupiedCellCount(), 64);
	const FAoaInventorySnapshot Snap = Char->GetInventory()->QuerySnapshot();
	const int32 RevBefore = Snap.Revision;

	TickU09World(World, 0.02f, 1);
	Enemy->GetAttributes()->ApplyIncomingDamage(100000);
	TestTrue(TEXT("loot garantido gerado"), Manager->GetActiveLootCount() >= 1);
	AAoaLootEntity* Relic = Manager->GetActiveLoot().Num() > 0 ? Manager->GetActiveLoot()[0] : nullptr;
	TestNotNull(TEXT("entidade de loot"), Relic);
	if (Relic)
	{
		const FAoaLootResult R = Manager->TryCollect(Relic, Char->GetInventory(), Char->GetActorLocation(), Char->GetPlayerId(), 10.0);
		TestFalse(TEXT("coleta falha com inventario cheio"), R.bSuccess);
		TestEqual(TEXT("motivo InventoryFull"), (int32)R.Op, (int32)EAoaLootOp::InventoryFull);
		TestFalse(TEXT("entidade nao foi coletada"), Relic->bCollected);
		TestEqual(TEXT("entidade permanece ativa"), Manager->GetActiveLootCount(), 1);
		const FAoaInventorySnapshot After = Char->GetInventory()->QuerySnapshot();
		TestEqual(TEXT("revisao do inventario intacta"), After.Revision, RevBefore);
		TestEqual(TEXT("inventario continua 64/64"), Char->GetInventory()->GetOccupiedCellCount(), 64);
		// XP da morte nao depende da coleta
		TestEqual(TEXT("XP concedido mesmo com inventario cheio"), Char->GetProgression()->GetTotalXP(), static_cast<int64>(Enemy->GetEffectiveXP()));
	}
	EndU09World(World);
	return true;
}

// U09-11: comerciantes do mundo (Smith/ElfMerchant) com papeis/perfis e kit inicial do mundo integrados a economia
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0911MerchantsKit, "AgeOfAether.U09.U0911_MerchantProfilesRolesAndStarterKit",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0911MerchantsKit::RunTest(const FString&)
{
	UWorld* World = MakeU09World(TEXT("AoaU09MerchantWorld"));
	if (!World) { return false; }
	auto SpawnMerchant = [World](const FVector& Loc, EAoaNpcVisual Visual, const TCHAR* Profile) -> AAoaMerchantActor*
	{
		const FTransform Xf(FRotator::ZeroRotator, Loc);
		AAoaMerchantActor* M = World->SpawnActorDeferred<AAoaMerchantActor>(AAoaMerchantActor::StaticClass(), Xf);
		if (!M) { return nullptr; }
		M->Visual = Visual;
		M->StockProfile = Profile;
		M->NpcRole = EAoaNpcRole::Merchant;
		M->FinishSpawning(Xf);
		return M;
	};
	AAoaMerchantActor* Smith = SpawnMerchant(FVector(300.f, 0.f, 0.f), EAoaNpcVisual::Smith, TEXT("Smith"));
	AAoaMerchantActor* Elf = SpawnMerchant(FVector(-300.f, 0.f, 0.f), EAoaNpcVisual::ElfMerchant, TEXT("Goods"));
	TestNotNull(TEXT("ferreiro"), Smith); TestNotNull(TEXT("mercadora elf"), Elf);
	if (!Smith || !Elf) { EndU09World(World); return false; }
	TestEqual(TEXT("papel Merchant"), (int32)Smith->GetNpcRole(), (int32)EAoaNpcRole::Merchant);
	TestEqual(TEXT("nome ferreiro"), Smith->GetMerchantDisplayName(), FString(TEXT("Ferreiro Smith")));
	TestEqual(TEXT("nome mercadora"), Elf->GetMerchantDisplayName(), FString(TEXT("Mercadora Elf")));
	TestTrue(TEXT("corpo 3D Smith01"), Smith->GetBodyMesh() && Smith->GetBodyMesh()->GetSkeletalMeshAsset() && Smith->GetBodyMesh()->GetSkeletalMeshAsset()->GetName().Contains(TEXT("NPC_Smith")));
	TestTrue(TEXT("corpo 3D ElfMerchant01"), Elf->GetBodyMesh() && Elf->GetBodyMesh()->GetSkeletalMeshAsset() && Elf->GetBodyMesh()->GetSkeletalMeshAsset()->GetName().Contains(TEXT("ElfMerchant")));
	TestEqual(TEXT("estoque espada no ferreiro"), Smith->GetMerchant()->GetStock(TEXT("aoa.espada.aco")), -1);
	TestEqual(TEXT("ferreiro compra reliquia por 25"), Smith->GetMerchant()->GetSellPrice(TEXT("aoa.reliquia.monstro")), 25);
	TestEqual(TEXT("elf nao vende reliquia (estoque 0)"), Elf->GetMerchant()->GetStock(TEXT("aoa.reliquia.monstro")), 0);
	TestEqual(TEXT("elf vende frasco"), Elf->GetMerchant()->GetStock(TEXT("aoa.frasco.resina")), -1);
	TestTrue(TEXT("enum de papeis futuros presente"), (int32)EAoaNpcRole::QuestGiver != (int32)EAoaNpcRole::Merchant && (int32)EAoaNpcRole::Teleporter != (int32)EAoaNpcRole::Merchant && (int32)EAoaNpcRole::Storage != (int32)EAoaNpcRole::Merchant);

	// kit inicial do mundo + compra no ferreiro + equipamento integrados
	AAoaCharacter* Char = SpawnU09Char(World, FVector(0.f, 0.f, 0.f));
	TestNotNull(TEXT("char"), Char);
	if (!Char) { EndU09World(World); return false; }
	Char->GrantWorldStarterKit();
	TestEqual(TEXT("kit: 400 de ouro"), Char->GetWallet()->GetBalance(), (int64)400);
	TestEqual(TEXT("kit: 1 frasco"), Char->GetInventory()->CountTotalQuantity(TEXT("aoa.frasco.resina")), 1);
	const FAoaTradeResult Buy = Smith->GetMerchant()->TryBuy(Char->GetWallet(), Char->GetInventory(), TEXT("aoa.espada.aco"), 1);
	TestTrue(TEXT("compra da espada no ferreiro"), Buy.bSuccess);
	TestEqual(TEXT("saldo 400-120=280"), Char->GetWallet()->GetBalance(), (int64)280);
	TestEqual(TEXT("oferta continua ilimitada"), Smith->GetMerchant()->GetStock(TEXT("aoa.espada.aco")), -1);
	FGuid SwordId;
	const FAoaInventorySnapshot Inv = Char->GetInventory()->QuerySnapshot();
	for (const FAoaItemInstance& I : Inv.Items) { if (I.DefinitionId == FName(TEXT("aoa.espada.aco"))) { SwordId = I.InstanceId; break; } }
	TestTrue(TEXT("espada no inventario"), SwordId.IsValid());
	TestTrue(TEXT("equipa espada comprada"), Char->GetEquipment()->TryEquip(Char->GetInventory(), SwordId).bSuccess);
	TestEqual(TEXT("ATQ 10+8=18"), Char->GetAttributes()->GetEffectiveAttack(), 18);
	EndU09World(World);
	return true;
}

// U09-12: modelo do HUD Black Steel (nivel/XP, alvo, estado de combate, dano causado/recebido) + formatos preservados
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU0912HudModel, "AgeOfAether.U09.U0912_HudModelProgressTargetCombatState",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU0912HudModel::RunTest(const FString&)
{
	const FString Progress = FAoaHudModel::FormatProgress(2, 30, 150);
	TestTrue(TEXT("HUD progresso contem nivel"), Progress.Contains(TEXT("NIVEL 2")));
	TestTrue(TEXT("HUD progresso contem XP atual/proximo"), Progress.Contains(TEXT("30/150")));
	const FString Target = FAoaHudModel::FormatTarget(TEXT("Hound de Teste (Nv 1)"), 32, 45);
	TestTrue(TEXT("HUD alvo com nome/nivel"), Target.Contains(TEXT("ALVO:")) && Target.Contains(TEXT("Hound de Teste (Nv 1)")));
	TestTrue(TEXT("HUD alvo com HP"), Target.Contains(TEXT("32/45")));
	TestTrue(TEXT("HUD sem alvo"), FAoaHudModel::FormatTarget(FString(), 0, 0).Contains(TEXT("sem alvo")));
	const FString InCombat = FAoaHudModel::FormatCombatState(true, false, 0.0, 12, 5);
	TestTrue(TEXT("HUD estado COMBATE"), InCombat.Contains(TEXT("COMBATE")));
	TestTrue(TEXT("HUD dano causado/recebido"), InCombat.Contains(TEXT("DANO CAUSADO -12")) && InCombat.Contains(TEXT("RECEBIDO -5")));
	const FString Peace = FAoaHudModel::FormatCombatState(false, false, 0.0, 0, 0);
	TestTrue(TEXT("HUD estado PACIFICO"), Peace.Contains(TEXT("PACIFICO")));
	const FString Dead = FAoaHudModel::FormatCombatState(false, true, 2.4, 0, 0);
	TestTrue(TEXT("HUD estado MORTO com contagem"), Dead.Contains(TEXT("MORTO")) && Dead.Contains(TEXT("2.4")));
	// contratos anteriores preservados
	TestTrue(TEXT("FormatPosition preservado"), FAoaHudModel::FormatPosition(FVector(0.f, -2100.f, 90.f)).Contains(TEXT("POS:")));

	UWorld* World = MakeU09World(TEXT("AoaU09HudWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = SpawnU09Char(World, FVector(0.f, 0.f, 0.f));
	if (Char)
	{
		const FString WalletLine = FAoaHudModel::FormatWallet(Char->GetWallet());
		const FString Vitals = FAoaHudModel::FormatVitals(Char->GetAttributes());
		const FString Stats = FAoaHudModel::FormatCombatStats(Char->GetAttributes(), Char->GetEquipment(), Char->GetCharacterLevel());
		const FString Skills = FAoaHudModel::FormatSkills(Char->GetCombat(), 0.0);
		TestTrue(TEXT("FormatVitals preservado"), Vitals.Contains(TEXT("HP 100/100")) && Vitals.Contains(TEXT("MP 60/60")));
		TestTrue(TEXT("FormatCombatStats preservado"), Stats.Contains(TEXT("ATQ 10")) && Stats.Contains(TEXT("DEF 5")) && Stats.Contains(TEXT("NV 1")));
		TestTrue(TEXT("FormatWallet preservado"), WalletLine.Contains(TEXT("Ouro: 0")));
		TestTrue(TEXT("FormatSkills preservado"), Skills.Contains(TEXT("ATQ[OK]")) && Skills.Contains(TEXT("HAB[OK 15MP]")));
	}
	EndU09World(World);
	return true;
}

#endif
