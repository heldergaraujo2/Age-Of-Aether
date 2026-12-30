// Testes Automation U07 — Combate e habilidades (COM-01..COM-10)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Combat/AoaCombatFormulas.h"
#include "Combat/AoaEnemyActor.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaWalletComponent.h"
#include "Economy/AoaMerchantComponent.h"
#include "Components/BoxComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	struct FCombatFixture
	{
		UWorld* World = nullptr;
		AAoaCharacter* Attacker = nullptr;
		AAoaEnemyActor* Enemy = nullptr;
		int32 AttackEvents = 0;
		int32 ImpactEvents = 0;
		int32 DeathEvents = 0;
		int32 EnemyDeaths = 0;

		FCombatFixture()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AgeOfAetherCombatWorld"));
			if (!World) { return; }
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->AddToRoot();
			World->InitializeActorsForPlay(FURL());
			World->GetWorldSettings()->NotifyBeginPlay();
			Attacker = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator);
			Enemy = World->SpawnActor<AAoaEnemyActor>(FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator);
			if (Attacker && Attacker->GetCombat())
			{
				Attacker->GetCombat()->OnAttackExecuted.AddLambda([this](const FAoaCombatResult&) { ++AttackEvents; });
				Attacker->GetCombat()->OnHitImpact.AddLambda([this](AActor*, const FAoaCombatResult&) { ++ImpactEvents; });
				Attacker->GetCombat()->OnDeathEvent.AddLambda([this](AActor*) { ++DeathEvents; });
			}
			if (Enemy)
			{
				Enemy->OnEnemyDied.AddLambda([this](AAoaEnemyActor*) { ++EnemyDeaths; });
			}
		}

		void ConfigAttacker(int32 HP = 100, int32 MP = 60, int32 Atk = 10, int32 Def = 5)
		{
			Attacker->GetAttributes()->SetDefaultBaseAttributes(HP, MP, Atk, Def, true);
		}

		void ConfigEnemy(int32 HP = 60, int32 MP = 30, int32 Atk = 10, int32 Def = 25)
		{
			Enemy->GetAttributes()->SetDefaultBaseAttributes(HP, MP, Atk, Def, true);
		}

		void ResetCounters() { AttackEvents = ImpactEvents = DeathEvents = EnemyDeaths = 0; }

		void End()
		{
			if (!World) { return; }
			World->EndPlay(EEndPlayReason::Quit);
			World->RemoveFromRoot();
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
			World = nullptr;
		}
	};
}

// COM-01: ataque valido causa dano previsto e feedback (eventos)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom01Basic, "AgeOfAether.Combat.COM01_BasicAttackValid",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom01Basic::RunTest(const FString&)
{
	FCombatFixture F;
	TestNotNull(TEXT("mundo/atacante/alvo"), F.Attacker); TestNotNull(TEXT("alvo"), F.Enemy);
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker(100, 60, 10, 5);
	F.ConfigEnemy(60, 30, 10, 25);
	const FAoaCombatResult R = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 10.0);
	TestTrue(TEXT("ataque ok"), R.bSuccess);
	TestEqual(TEXT("dano bruto 10"), R.RawDamage, 10);
	TestEqual(TEXT("dano mitigado 8 (def 25)"), R.FinalDamage, 8);
	TestEqual(TEXT("HP alvo 52"), F.Enemy->GetAttributes()->GetCurrentHP(), 52);
	TestEqual(TEXT("mana nao gasta"), F.Attacker->GetAttributes()->GetCurrentMana(), 60);
	TestFalse(TEXT("nao matou"), R.bKilled);
	TestEqual(TEXT("evento de ataque 1"), F.AttackEvents, 1);
	TestEqual(TEXT("evento de impacto 1"), F.ImpactEvents, 1);
	return true;
}

// COM-02: alvo invalido, fora de alcance ou bloqueado; sem dano indevido
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom02Invalid, "AgeOfAether.Combat.COM02_InvalidTargetRangeLos",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom02Invalid::RunTest(const FString&)
{
	FCombatFixture F;
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker();
	F.ConfigEnemy();
	const int32 Rev0 = F.Attacker->GetCombat()->GetRevision();

	const FAoaCombatResult RNull = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, nullptr, 1.0);
	TestFalse(TEXT("alvo nulo"), RNull.bSuccess);
	const FAoaCombatResult RSelf = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Attacker, 1.0);
	TestEqual(TEXT("alvo = atacante invalido"), (int32)RSelf.Op, (int32)EAoaCombatOp::InvalidTarget);
	const FAoaCombatResult RDead = [&]()
	{
		F.Enemy->GetAttributes()->SetDefaultBaseAttributes(10, 30, 10, 25, true);
		F.Enemy->GetAttributes()->ApplyIncomingDamage(1000);
		return F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 1.0);
	}();
	TestEqual(TEXT("alvo morto rejeitado"), (int32)RDead.Op, (int32)EAoaCombatOp::TargetDead);

	F.ConfigEnemy();
	F.Enemy->SetActorLocation(FVector(400.f, 0.f, 0.f));
	const FAoaCombatResult RFar = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 2.0);
	TestFalse(TEXT("fora de alcance"), RFar.bSuccess);
	TestEqual(TEXT("OutOfRange"), (int32)RFar.Op, (int32)EAoaCombatOp::OutOfRange);

	// LOS bloqueada por obstaculo real com colisao
	F.Enemy->SetActorLocation(FVector(150.f, 0.f, 0.f));
	AActor* Blocker = F.World->SpawnActor<AActor>(FVector(75.f, 0.f, 50.f), FRotator::ZeroRotator);
	UBoxComponent* Box = NewObject<UBoxComponent>(Blocker, TEXT("LosBox"));
	Box->SetBoxExtent(FVector(30.f, 30.f, 150.f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Box->SetCollisionObjectType(ECC_WorldStatic);
	Box->SetCollisionResponseToAllChannels(ECR_Block);
	Blocker->SetRootComponent(Box);
	Box->RegisterComponent();
	Box->SetWorldLocation(FVector(75.f, 0.f, 50.f));
	const FAoaCombatResult RLos = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 3.0);
	TestFalse(TEXT("linha de visao bloqueada"), RLos.bSuccess);
	TestEqual(TEXT("LineOfSightBlocked"), (int32)RLos.Op, (int32)EAoaCombatOp::LineOfSightBlocked);
	Blocker->Destroy();

	TestEqual(TEXT("nenhuma revisao avancou"), F.Attacker->GetCombat()->GetRevision(), Rev0);
	TestEqual(TEXT("alvo com HP cheio"), F.Enemy->GetAttributes()->GetCurrentHP(), 60);
	TestEqual(TEXT("atacante sem mana gasta"), F.Attacker->GetAttributes()->GetCurrentMana(), 60);
	TestTrue(TEXT("habilidade segue pronta"), F.Attacker->GetCombat()->IsSkillReady(FAoaSkillRegistry::BasicAttackId, 3.0) && F.Attacker->GetCombat()->IsSkillReady(FAoaSkillRegistry::ArdosianStrikeId, 3.0));
	return true;
}

// COM-03: equipamento modifica atributo e dano conforme regra sem acumular
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom03Equipment, "AgeOfAether.Combat.COM03_EquipmentAffectsDamage",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom03Equipment::RunTest(const FString&)
{
	FCombatFixture F;
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker(100, 60, 10, 5);
	F.ConfigEnemy(60, 30, 10, 25);
	FGuid SwordId;
	F.Attacker->GetInventory()->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId);
	TestTrue(TEXT("equipa espada"), F.Attacker->GetEquipment()->TryEquip(F.Attacker->GetInventory(), SwordId).bSuccess);
	TestEqual(TEXT("ATQ 18"), F.Attacker->GetAttributes()->GetEffectiveAttack(), 18);
	const FAoaCombatResult R1 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 10.0);
	TestTrue(TEXT("ataque 1 ok"), R1.bSuccess);
	TestEqual(TEXT("dano bruto 18"), R1.RawDamage, 18);
	TestEqual(TEXT("dano mitigado 14 (18*100/125)"), R1.FinalDamage, 14);
	TestEqual(TEXT("HP alvo 46"), F.Enemy->GetAttributes()->GetCurrentHP(), 46);

	// ciclos repetidos de desequipar/equipar nao acumulam
	for (int32 i = 0; i < 3; ++i)
	{
		TestTrue(TEXT("desequipa"), F.Attacker->GetEquipment()->TryUnequip(F.Attacker->GetInventory(), EAoaEquipmentSlot::Weapon).bSuccess);
		TestEqual(TEXT("ATQ volta a 10"), F.Attacker->GetAttributes()->GetEffectiveAttack(), 10);
		TestTrue(TEXT("reequipa"), F.Attacker->GetEquipment()->TryEquip(F.Attacker->GetInventory(), SwordId).bSuccess);
		TestEqual(TEXT("ATQ 18 (sem acumular)"), F.Attacker->GetAttributes()->GetEffectiveAttack(), 18);
	}
	F.ConfigEnemy(60, 30, 10, 25);
	const FAoaCombatResult R2 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 11.0);
	TestEqual(TEXT("dano permanece 14"), R2.FinalDamage, 14);
	// sem equipamento
	F.Attacker->GetEquipment()->TryUnequip(F.Attacker->GetInventory(), EAoaEquipmentSlot::Weapon);
	F.ConfigEnemy(60, 30, 10, 25);
	const FAoaCombatResult R3 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 12.0);
	TestEqual(TEXT("sem arma: bruto 10"), R3.RawDamage, 10);
	TestEqual(TEXT("sem arma: mitigado 8"), R3.FinalDamage, 8);
	return true;
}

// COM-04: habilidade valida: custo, cooldown e resultado previstos
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom04Skill, "AgeOfAether.Combat.COM04_SkillCostCooldown",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom04Skill::RunTest(const FString&)
{
	FCombatFixture F;
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker(100, 60, 10, 5);
	F.ConfigEnemy(100, 30, 10, 25);
	const FAoaSkillDef* Skill = FAoaSkillRegistry::Find(FAoaSkillRegistry::ArdosianStrikeId);
	TestNotNull(TEXT("habilidade registrada"), Skill);
	if (!Skill) { F.End(); return false; }
	TestEqual(TEXT("custo 15"), Skill->ManaCost, 15);
	TestEqual(TEXT("cooldown 3.0"), (int32)(Skill->CooldownSeconds * 100.0), 300);
	const FAoaCombatResult R = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 20.0);
	TestTrue(TEXT("habilidade ok"), R.bSuccess);
	TestEqual(TEXT("bruto 20 (x2)"), R.RawDamage, 20);
	TestEqual(TEXT("mitigado 16 (20*100/125)"), R.FinalDamage, 16);
	TestEqual(TEXT("HP alvo 84"), F.Enemy->GetAttributes()->GetCurrentHP(), 84);
	TestEqual(TEXT("mana 45"), F.Attacker->GetAttributes()->GetCurrentMana(), 45);
	TestEqual(TEXT("custo gasto 15"), R.ManaSpent, 15);
	TestEqual(TEXT("recarga pronta em 23.0"), (int32)(R.CooldownReadyAt * 100.0), 2300);
	TestFalse(TEXT("nao pronta em 20.5"), F.Attacker->GetCombat()->IsSkillReady(FAoaSkillRegistry::ArdosianStrikeId, 20.5));
	TestEqual(TEXT("restante 1.0 em 22.0"), (int32)(F.Attacker->GetCombat()->GetCooldownRemaining(FAoaSkillRegistry::ArdosianStrikeId, 22.0) * 100.0), 100);
	TestTrue(TEXT("pronta em 23.0"), F.Attacker->GetCombat()->IsSkillReady(FAoaSkillRegistry::ArdosianStrikeId, 23.0));
	return true;
}

// COM-05: recurso insuficiente, cooldown ativo, estado morto; erro sem mutacao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom05State, "AgeOfAether.Combat.COM05_InsufficientManaCooldownDead",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom05State::RunTest(const FString&)
{
	FCombatFixture F;
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker(100, 5, 10, 5); // mana insuficiente para custo 15
	F.ConfigEnemy(60, 30, 10, 25);
	const int32 Rev = F.Attacker->GetCombat()->GetRevision();
	const FAoaCombatResult R1 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 10.0);
	TestFalse(TEXT("mana insuficiente"), R1.bSuccess);
	TestEqual(TEXT("InsufficientMana"), (int32)R1.Op, (int32)EAoaCombatOp::InsufficientMana);
	TestTrue(TEXT("sem mana gasta/dano/recarga"), F.Attacker->GetAttributes()->GetCurrentMana() == 5 && F.Enemy->GetAttributes()->GetCurrentHP() == 60 && F.Attacker->GetCombat()->IsSkillReady(FAoaSkillRegistry::ArdosianStrikeId, 0.0) && F.Attacker->GetCombat()->GetRevision() == Rev);

	F.ConfigAttacker(100, 60, 10, 5);
	const FAoaCombatResult R2 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 30.0);
	TestTrue(TEXT("primeiro basico ok"), R2.bSuccess);
	const int32 HPAfter = F.Enemy->GetAttributes()->GetCurrentHP();
	const FAoaCombatResult R3 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 30.2);
	TestFalse(TEXT("cooldown ativo"), R3.bSuccess);
	TestEqual(TEXT("OnCooldown"), (int32)R3.Op, (int32)EAoaCombatOp::OnCooldown);
	TestTrue(TEXT("cooldown nao aplica dano extra"), F.Enemy->GetAttributes()->GetCurrentHP() == HPAfter && F.Attacker->GetAttributes()->GetCurrentMana() == 60);

	// atacante morto
	F.Attacker->GetAttributes()->ApplyIncomingDamage(100000);
	const FAoaCombatResult R4 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 40.0);
	TestFalse(TEXT("atacante morto"), R4.bSuccess);
	TestEqual(TEXT("AttackerDead"), (int32)R4.Op, (int32)EAoaCombatOp::AttackerDead);
	TestEqual(TEXT("alvo intacto"), F.Enemy->GetAttributes()->GetCurrentHP(), HPAfter);
	return true;
}

// COM-06: dano/mitigacao em bordas, clamp vida/mana e overflow
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom06Edges, "AgeOfAether.Combat.COM06_DamageEdgesClampOverflow",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom06Edges::RunTest(const FString&)
{
	// formulas (documentadas em AoaCombatFormulas.h)
	TestEqual(TEXT("dano bruto 0"), AoaCombatFormulas::ComputeRawDamage(0, 2.f), 0);
	TestEqual(TEXT("multiplicador 0"), AoaCombatFormulas::ComputeRawDamage(10, 0.f), 0);
	TestEqual(TEXT("bruto x2"), AoaCombatFormulas::ComputeRawDamage(10, 2.f), 20);
	TestEqual(TEXT("overflow bruto satura em int32 max"), AoaCombatFormulas::ComputeRawDamage(TNumericLimits<int32>::Max(), 2.f), TNumericLimits<int32>::Max());
	TestEqual(TEXT("mitigacao 0 dano"), AoaCombatFormulas::ComputeFinalDamage(0, 50, 100, 1), 0);
	TestEqual(TEXT("mitigacao dano negativo"), AoaCombatFormulas::ComputeFinalDamage(-5, 10, 100, 1), 0);
	TestEqual(TEXT("defesa 0 = dano integral"), AoaCombatFormulas::ComputeFinalDamage(10, 0, 100, 1), 10);
	TestEqual(TEXT("def 25: 10 -> 8"), AoaCombatFormulas::ComputeFinalDamage(10, 25, 100, 1), 8);
	TestEqual(TEXT("def 100: 100 -> 50"), AoaCombatFormulas::ComputeFinalDamage(100, 100, 100, 1), 50);
	TestEqual(TEXT("defesa enorme respeita dano minimo 1"), AoaCombatFormulas::ComputeFinalDamage(10, 100000, 100, 1), 1);
	TestEqual(TEXT("mitigacao nunca excede bruto"), AoaCombatFormulas::ComputeFinalDamage(10, -50, 100, 1), 10);

	UAoaAttributeComponent* Attr = NewObject<UAoaAttributeComponent>(GetTransientPackage());
	Attr->SetDefaultBaseAttributes(100, 60, 10, 0, true);
	TestEqual(TEXT("dano 30 aplicado"), Attr->ApplyIncomingDamage(30), 30);
	TestEqual(TEXT("HP 70"), Attr->GetCurrentHP(), 70);
	TestEqual(TEXT("cura clamp em MaxHP"), Attr->Heal(1000), 30);
	TestEqual(TEXT("HP 100"), Attr->GetCurrentHP(), 100);
	TestEqual(TEXT("cura excedente = 0"), Attr->Heal(10), 0);
	TestEqual(TEXT("dano 0 nao muta"), Attr->ApplyIncomingDamage(0), 0);
	// overflow: dano gigante com defesa 0 -> aplica somente HP atual, registra overkill
	Attr->SetDefaultBaseAttributes(100, 60, 10, 0, true);
	const int32 Applied = Attr->ApplyIncomingDamage(TNumericLimits<int32>::Max());
	TestEqual(TEXT("dano aplicado clampado no HP atual"), Applied, 100);
	TestEqual(TEXT("HP 0 (nunca negativo)"), Attr->GetCurrentHP(), 0);
	TestTrue(TEXT("overkill positivo registrado"), Attr->GetOverkill() > 0);
	TestFalse(TEXT("morto"), Attr->IsAlive());
	TestEqual(TEXT("morto nao cura"), Attr->Heal(50), 0);
	TestEqual(TEXT("morto nao recebe dano"), Attr->ApplyIncomingDamage(10), 0);

	// mana: clamp e limites
	UAoaAttributeComponent* M = NewObject<UAoaAttributeComponent>(GetTransientPackage());
	M->SetDefaultBaseAttributes(100, 60, 10, 5, true);
	TestTrue(TEXT("gasta 50"), M->TrySpendMana(50));
	TestEqual(TEXT("mana 10"), M->GetCurrentMana(), 10);
	TestFalse(TEXT("gastar 11 sem mana falha"), M->TrySpendMana(11));
	TestEqual(TEXT("mana preservada 10"), M->GetCurrentMana(), 10);
	TestFalse(TEXT("gastar negativo falha"), M->TrySpendMana(-5));
	TestEqual(TEXT("restaura clamp em 60"), M->RestoreMana(1000), 50);
	TestEqual(TEXT("mana 60"), M->GetCurrentMana(), 60);
	TestEqual(TEXT("restaurar excedente = 0"), M->RestoreMana(5), 0);
	return true;
}

// COM-07: dano letal: morte uma vez, evento unico, nao atacar morto
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom07Lethal, "AgeOfAether.Combat.COM07_LethalDeathOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom07Lethal::RunTest(const FString&)
{
	FCombatFixture F;
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker(100, 60, 10, 5);
	F.ConfigEnemy(8, 30, 10, 25);
	F.ResetCounters();
	const FAoaCombatResult R = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 10.0);
	TestTrue(TEXT("golpe letal ok"), R.bSuccess);
	TestTrue(TEXT("bKilled true"), R.bKilled);
	TestEqual(TEXT("dano aplicado igual ao HP restante (8)"), R.FinalDamage, 8);
	TestEqual(TEXT("HP 0"), F.Enemy->GetAttributes()->GetCurrentHP(), 0);
	TestTrue(TEXT("alvo morto"), F.Enemy->IsDead());
	TestEqual(TEXT("OnEnemyDied 1 vez"), F.EnemyDeaths, 1);
	TestEqual(TEXT("OnDeathEvent 1 vez"), F.DeathEvents, 1);
	const FAoaCombatResult R2 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 12.0);
	TestFalse(TEXT("atacar morto recusado"), R2.bSuccess);
	TestEqual(TEXT("TargetDead"), (int32)R2.Op, (int32)EAoaCombatOp::TargetDead);
	// nova aplicacao direta de dano no morto nao reemite morte
	F.Enemy->GetAttributes()->ApplyIncomingDamage(50);
	TestEqual(TEXT("evento de morte continua 1"), F.EnemyDeaths, 1);
	TestEqual(TEXT("HP permanece 0"), F.Enemy->GetAttributes()->GetCurrentHP(), 0);
	TestEqual(TEXT("eventos de ataque bem-sucedidos = 1"), F.AttackEvents, 1);
	return true;
}

// COM-08: repeticao/conflito, cooldown com relogio controlado, sem duplo efeito
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom08Repeat, "AgeOfAether.Combat.COM08_IdempotencyAndClock",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom08Repeat::RunTest(const FString&)
{
	FCombatFixture F;
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker(100, 60, 10, 5);
	F.ConfigEnemy(100, 30, 10, 25);
	const FGuid Op = FGuid::NewGuid();
	const FAoaCombatResult R1 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 30.0, Op);
	TestTrue(TEXT("execucao 1 ok"), R1.bSuccess);
	TestTrue(TEXT("mana 45 / HP 84"), F.Attacker->GetAttributes()->GetCurrentMana() == 45 && F.Enemy->GetAttributes()->GetCurrentHP() == 84);
	const int32 Rev1 = F.Attacker->GetCombat()->GetRevision();
	const int32 Attacks1 = F.AttackEvents;

	const FAoaCombatResult R2 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 30.1, Op);
	TestTrue(TEXT("replay ok"), R2.bSuccess);
	TestTrue(TEXT("replay sinalizado"), R2.Detail.Contains(TEXT("replay")));
	TestTrue(TEXT("sem duplo efeito (mana/HP/revisao/eventos)"), F.Attacker->GetAttributes()->GetCurrentMana() == 45 && F.Enemy->GetAttributes()->GetCurrentHP() == 84 && F.Attacker->GetCombat()->GetRevision() == Rev1 && F.AttackEvents == Attacks1);

	const FAoaCombatResult R3 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 30.2, Op);
	TestFalse(TEXT("mesmo OpId outro pedido = conflito"), R3.bSuccess);
	TestEqual(TEXT("DuplicateConflict"), (int32)R3.Op, (int32)EAoaCombatOp::DuplicateConflict);
	const FAoaCombatResult R4 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 30.2, FGuid::NewGuid(), 999);
	TestEqual(TEXT("RevisionConflict"), (int32)R4.Op, (int32)EAoaCombatOp::RevisionConflict);

	// relogio controlado: 31.0 e 32.9 ainda em recarga; 33.0 libera
	const FAoaCombatResult R5 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 31.0);
	TestEqual(TEXT("em recarga 31.0"), (int32)R5.Op, (int32)EAoaCombatOp::OnCooldown);
	const FAoaCombatResult R6 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 32.99, FGuid::NewGuid(), Rev1);
	TestEqual(TEXT("em recarga 32.99"), (int32)R6.Op, (int32)EAoaCombatOp::OnCooldown);
	TestTrue(TEXT("estado preservado em recarga"), F.Attacker->GetAttributes()->GetCurrentMana() == 45 && F.Enemy->GetAttributes()->GetCurrentHP() == 84);
	const FAoaCombatResult R7 = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 33.0);
	TestTrue(TEXT("liberada em 33.0"), R7.bSuccess);
	TestEqual(TEXT("mana 30"), F.Attacker->GetAttributes()->GetCurrentMana(), 30);
	TestEqual(TEXT("HP 68"), F.Enemy->GetAttributes()->GetCurrentHP(), 68);
	return true;
}

// COM-09: animacoes/VFX/SFX elegiveis ligados a eventos; falha visual nao duplica dano
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom09Presentation, "AgeOfAether.Combat.COM09_EventsDriveRealAssets",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom09Presentation::RunTest(const FString&)
{
	FCombatFixture F;
	if (!F.Attacker || !F.Enemy) { F.End(); return false; }
	F.ConfigAttacker(100, 60, 10, 5);
	F.ConfigEnemy(60, 30, 10, 25);
	F.ResetCounters();

	// assets reais importados no R03-P
	TestNotNull(TEXT("malha real Monster06 no alvo"), F.Enemy->GetMeshComponent() ? F.Enemy->GetMeshComponent()->GetSkeletalMeshAsset() : nullptr);
	if (F.Enemy->GetMeshComponent() && F.Enemy->GetMeshComponent()->GetSkeletalMeshAsset())
	{
		TestTrue(TEXT("caminho Monster06"), F.Enemy->GetMeshComponent()->GetSkeletalMeshAsset()->GetPathName().Contains(TEXT("Characters/Monster06/Monster06")));
	}
	TestNotNull(TEXT("SFX de teste SW_Aoa_TestHit"), LoadObject<USoundBase>(nullptr, TEXT("/Game/AgeOfAether/Audio/SW_Aoa_TestHit.SW_Aoa_TestHit")));
	TestNotNull(TEXT("VFX textura T_AoaVfxCircleFire03"), LoadObject<UTexture2D>(nullptr, TEXT("/Game/AgeOfAether/VFX/T_AoaVfxCircleFire03.T_AoaVfxCircleFire03")));
	TestNotNull(TEXT("VFX material M_AOA_VfxCircleFire"), LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/AgeOfAether/Materials/M_AOA_VfxCircleFire.M_AOA_VfxCircleFire")));

	// clipe idle inicial e troca para clipe de hit apos evento de dano
	TestTrue(TEXT("idle Act00 no spawn"), F.Enemy->GetCurrentClipName().Contains(TEXT("Act00")));
	const FAoaCombatResult R = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 10.0);
	TestTrue(TEXT("ataque ok"), R.bSuccess);
	TestEqual(TEXT("evento de ataque"), F.AttackEvents, 1);
	TestEqual(TEXT("evento de impacto"), F.ImpactEvents, 1);
	TestTrue(TEXT("alvo toca clipe de hit Act05 (Shock original do Monster06)"), F.Enemy->GetCurrentClipName().Contains(TEXT("Act05")));
	const int32 HPAfterHit = F.Enemy->GetAttributes()->GetCurrentHP();

	// falha visual (chamada de feedback duplicada) nao altera dano/HP
	F.Enemy->PlayHitFeedback();
	TestEqual(TEXT("HP inalterado por feedback visual"), F.Enemy->GetAttributes()->GetCurrentHP(), HPAfterHit);

	// morte: clipe de morte Act03 + evento unico
	F.ResetCounters();
	F.ConfigEnemy(8, 30, 10, 25); // alvo com 8 HP: o proximo golpe (dano 8) e letal
	const FAoaCombatResult RKill = F.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 11.0);
	TestTrue(TEXT("golpe final ok"), RKill.bSuccess);
	TestTrue(TEXT("matou"), RKill.bKilled);
	TestTrue(TEXT("alvo toca clipe de morte Act06 (queda ao chao)"), F.Enemy->GetCurrentClipName().Contains(TEXT("Act06")));
	TestEqual(TEXT("evento de morte no combate 1"), F.DeathEvents, 1);
	TestEqual(TEXT("evento de morte no inimigo 1"), F.EnemyDeaths, 1);
	return true;
}

// COM-10: encerrar/reabrir (nova sessao limpa), regressao U03-U06, sem efeito residual
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCom10Session, "AgeOfAether.Combat.COM10_NewSessionAndRegression",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCom10Session::RunTest(const FString&)
{
	FCombatFixture F1;
	if (!F1.Attacker || !F1.Enemy) { F1.End(); return false; }
	F1.ConfigAttacker(100, 60, 10, 5);
	F1.ConfigEnemy(16, 30, 10, 25); // skill causa 16 (letal)
	TestTrue(TEXT("sessao 1: skill"), F1.Attacker->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F1.Enemy, 5.0).bSuccess);
	TestTrue(TEXT("sessao 1: alvo morto"), F1.Enemy->IsDead());
	F1.End();

	// "reabrir": novo mundo/atores = nenhum estado residual
	FCombatFixture F2;
	if (!F2.Attacker || !F2.Enemy) { F2.End(); return false; }
	TestTrue(TEXT("sessao 2: atacante cheio 100/60"), F2.Attacker->GetAttributes()->GetCurrentHP() == 100 && F2.Attacker->GetAttributes()->GetCurrentMana() == 60);
	TestTrue(TEXT("sessao 2: recargas zeradas"), F2.Attacker->GetCombat()->IsSkillReady(FAoaSkillRegistry::BasicAttackId, 0.0) && F2.Attacker->GetCombat()->IsSkillReady(FAoaSkillRegistry::ArdosianStrikeId, 0.0));
	TestTrue(TEXT("sessao 2: alvo vivo e limpo"), !F2.Enemy->IsDead() && !F2.Enemy->bLootGenerated && F2.Enemy->GetAttributes()->GetCurrentHP() == 60);
	TestEqual(TEXT("sessao 2: revisao 0"), F2.Attacker->GetCombat()->GetRevision(), 0);

	// regressao U03-U06 no novo mundo: movimento/camera, inventario, equipar, loja
	TestTrue(TEXT("U03: spring arm/camera"), F2.Attacker->GetSpringArm() != nullptr && F2.Attacker->GetCamera() != nullptr);
	TestEqual(TEXT("U04: inventario 8x8 = 64 celulas"), F2.Attacker->GetInventory()->GetOccupiedCellCount(), 0);
	FGuid SwordId;
	TestTrue(TEXT("U04: add espada"), F2.Attacker->GetInventory()->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId).bSuccess);
	TestTrue(TEXT("U05: equipa espada"), F2.Attacker->GetEquipment()->TryEquip(F2.Attacker->GetInventory(), SwordId).bSuccess);
	TestEqual(TEXT("U05: ATQ 18 aplicado (evento de equipamento)"), F2.Attacker->GetAttributes()->GetEffectiveAttack(), 18);
	// U06: carteira/loja com novo componente
	F2.Attacker->GetWallet()->GrantInitial(300);
	UAoaMerchantComponent* M = NewObject<UAoaMerchantComponent>(GetTransientPackage());
	M->ConfigureEntry(TEXT("aoa.escudo.aco"), 90, 2, 45);
	TestTrue(TEXT("U06: compra escudo"), M->TryBuy(F2.Attacker->GetWallet(), F2.Attacker->GetInventory(), TEXT("aoa.escudo.aco"), 1).bSuccess);
	TestEqual(TEXT("U06: saldo 210"), F2.Attacker->GetWallet()->GetBalance(), (int64)210);
	F2.End();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
