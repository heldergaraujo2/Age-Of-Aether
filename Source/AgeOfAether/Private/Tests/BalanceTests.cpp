// Testes Automation P-UE-45 - balanceamento AoA 1-400 (faixas F1-F10, XP polinomial, chefes, loot G1-G10)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Progression/AoaBalanceLibrary.h"
#include "Progression/AoaProgressionComponent.h"
#include "World/AoaMonsterDefinition.h"
#include "Combat/AoaEnemyActor.h"
#include "Combat/AoaAttributeComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "Loot/AoaLootManager.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaBalance400Tests, "AgeOfAether.Progression.AoaBalance400",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaBalance400Tests::RunTest(const FString&)
{
	// Faixas F1..F10 e graus G1..G10
	TestEqual(TEXT("faixa nivel 1 = F1"), UAoaBalanceLibrary::BandForLevel(1), 1);
	TestEqual(TEXT("faixa nivel 40 = F1"), UAoaBalanceLibrary::BandForLevel(40), 1);
	TestEqual(TEXT("faixa nivel 41 = F2"), UAoaBalanceLibrary::BandForLevel(41), 2);
	TestEqual(TEXT("faixa nivel 240 = F6"), UAoaBalanceLibrary::BandForLevel(240), 6);
	TestEqual(TEXT("faixa nivel 361 = F10"), UAoaBalanceLibrary::BandForLevel(361), 10);
	TestEqual(TEXT("faixa nivel 400 = F10"), UAoaBalanceLibrary::BandForLevel(400), 10);
	TestEqual(TEXT("grau de loot G6 no nivel 220"), UAoaBalanceLibrary::LootGradeForLevel(220), 6);

	// XP_next(L) = 100 * L^2 * (1 + L/100); total 1->400 = 8.573.380.000
	TestEqual(TEXT("XP_next(1) = 101"), UAoaBalanceLibrary::PlayerXPForLevel(1), 101);
	TestEqual(TEXT("XP_next(40) = 224000"), UAoaBalanceLibrary::PlayerXPForLevel(40), 224000);
	TestEqual(TEXT("XP_next(400) = 80000000"), UAoaBalanceLibrary::PlayerXPForLevel(400), 80000000);
	TestEqual(TEXT("XP_next(400) cap = 0 apos teto"), UAoaBalanceLibrary::PlayerXPForLevel(401), 0);
	TestEqual(TEXT("XP total 1->400 = 8.573.380.000"), UAoaBalanceLibrary::TotalXPForLevel(400), static_cast<int64>(8573380000LL));

	// Multiplicadores de faixa (inicio de cada faixa = tabela 3.1 do planejamento)
	TestTrue(TEXT("HP x1.0 em F1"), FMath::IsNearlyEqual(UAoaBalanceLibrary::HPMultiplier(1), 1.0f, 0.001f));
	TestTrue(TEXT("HP x6.55 em F5 (nivel 161)"), FMath::IsNearlyEqual(UAoaBalanceLibrary::HPMultiplier(161), 6.55f, 0.01f));
	TestTrue(TEXT("Dano x3.04 em F5"), FMath::IsNearlyEqual(UAoaBalanceLibrary::DamageMultiplier(161), 3.04f, 0.01f));
	TestTrue(TEXT("Defesa x2.44 em F5"), FMath::IsNearlyEqual(UAoaBalanceLibrary::DefenseMultiplier(161), 2.44f, 0.01f));
	TestTrue(TEXT("Chefe HP x30 em F10"), FMath::IsNearlyEqual(UAoaBalanceLibrary::BossHPMultiplier(361), 30.0f, 0.05f));
	TestTrue(TEXT("HP cresce com o nivel"), UAoaBalanceLibrary::HPMultiplier(400) > UAoaBalanceLibrary::HPMultiplier(200) && UAoaBalanceLibrary::HPMultiplier(200) > UAoaBalanceLibrary::HPMultiplier(80));

	// Atributos de monstro
	TestEqual(TEXT("MonsterMaxHP base nivel 1"), UAoaBalanceLibrary::MonsterMaxHP(45, 1, false), 45);
	TestEqual(TEXT("MonsterMaxHP nivel 161 (45*6.55)"), UAoaBalanceLibrary::MonsterMaxHP(45, 161, false), 295);
	TestEqual(TEXT("MonsterMaxHP chefe nivel 161 (45*6.55*8)"), UAoaBalanceLibrary::MonsterMaxHP(45, 161, true), 2358);
	TestEqual(TEXT("MonsterAttack nivel 161 (9*3.04)"), UAoaBalanceLibrary::MonsterAttack(9, 161), 27);
	TestEqual(TEXT("MonsterDefense nivel 161 (5*2.44)"), UAoaBalanceLibrary::MonsterDefense(5, 161), 12);

	// XP de abate: alvo de 28 abates normais por nivel; chefe 12x; elite 4x
	const int32 Normal161 = UAoaBalanceLibrary::MonsterKillXP(161, false, false);
	TestEqual(TEXT("XP normal nivel 161 = XP_next/28"), Normal161, static_cast<int32>(FMath::RoundToInt(static_cast<double>(UAoaBalanceLibrary::PlayerXPForLevel(161)) / 28.0)));
	TestEqual(TEXT("XP chefe = 12x normal"), UAoaBalanceLibrary::MonsterKillXP(161, true, false), Normal161 * 12);
	TestEqual(TEXT("XP elite = 4x normal"), UAoaBalanceLibrary::MonsterKillXP(161, false, true), Normal161 * 4);
	TestTrue(TEXT("XP de abate cresce com o nivel"), UAoaBalanceLibrary::MonsterKillXP(361, false, false) > UAoaBalanceLibrary::MonsterKillXP(161, false, false));

	// Ouro por abate: 8x nivel normal; 150x nivel chefe
	TestEqual(TEXT("ouro nivel 100 normal = 800"), UAoaBalanceLibrary::GoldForKill(100, false), static_cast<int64>(800));
	TestEqual(TEXT("ouro nivel 100 chefe = 15000"), UAoaBalanceLibrary::GoldForKill(100, true), static_cast<int64>(15000));

	// Progressao: modo AoA 400 usa a curva polinomial e teto 400
	UAoaProgressionComponent* Prog = NewObject<UAoaProgressionComponent>(GetTransientPackage());
	TestEqual(TEXT("modo legado XP(1)=100"), Prog->GetXPForLevel(1), 100);
	Prog->bUseAoA400 = true;
	TestEqual(TEXT("modo AoA XP(1)=101"), Prog->GetXPForLevel(1), 101);
	TestEqual(TEXT("modo AoA XP(40)=224000"), Prog->GetXPForLevel(40), 224000);
	TestEqual(TEXT("modo AoA sobe para nivel 2 com 101 XP"), Prog->AddXP(101), 1);
	TestEqual(TEXT("nivel 2 apos 101 XP"), Prog->GetLevel(), 2);
	Prog->MaxLevel = 50;
	Prog->RestoreProgress(50, 0, UAoaBalanceLibrary::TotalXPForLevel(49));
	TestEqual(TEXT("custo no 50 nao some no modo AoA"), Prog->GetXPToNext(), UAoaBalanceLibrary::PlayerXPForLevel(50));
	TestEqual(TEXT("um ponto nao pula do 50 ao 400"), Prog->AddXP(1), 0);
	Prog->ResetProgression();
	for (int32 L = 1; L < 400; ++L)
	{
		const int32 Gained = Prog->AddXP(UAoaBalanceLibrary::PlayerXPForLevel(L));
		if (Gained != 1 || Prog->GetLevel() != L + 1) { AddError(FString::Printf(TEXT("transicao invalida em %d"), L)); break; }
	}
	TestEqual(TEXT("total em 64 bits ate o 400"), Prog->GetTotalXP(), UAoaBalanceLibrary::TotalXPForLevel(399));
	TestEqual(TEXT("sem XP residual no teto"), Prog->GetCurrentXP(), 0);
	Prog->RestoreProgress(400, 0, 0);
	TestEqual(TEXT("teto 400 respeitado"), Prog->GetLevel(), 400);
	TestEqual(TEXT("XP para proximo no teto = 0"), Prog->GetXPToNext(), 0);

	// Monstro real (Hound) acima do teto legado usa o balanceamento AoA; nivel 3 legado permanece linear
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (World)
	{
		UAoaMonsterDefinition* Def = NewObject<UAoaMonsterDefinition>(GetTransientPackage());
		Def->Level = 1; Def->MaxHP = 45; Def->Attack = 9; Def->Defense = 5; Def->MaxMana = 30; Def->XP = 20;
		FActorSpawnParameters Sp;
		AAoaEnemyActor* Legacy = World->SpawnActor<AAoaEnemyActor>(AAoaEnemyActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator, Sp);
		if (Legacy)
		{
			Legacy->Definition = Def; Legacy->DefinitionLevelOverride = 3;
			Legacy->PostInitializeComponents();
			TestEqual(TEXT("legado nivel 3 HP 45*1.4=63"), Legacy->GetAttributes()->GetMaxHP(), 63);
			TestEqual(TEXT("legado nivel 3 XP 20*1.4=28"), Legacy->GetEffectiveXP(), 28);
		}
		AAoaEnemyActor* High = World->SpawnActor<AAoaEnemyActor>(AAoaEnemyActor::StaticClass(), FVector(200.f, 0.f, 0.f), FRotator::ZeroRotator, Sp);
		if (High)
		{
			High->Definition = Def; High->DefinitionLevelOverride = 161;
			High->PostInitializeComponents();
			TestEqual(TEXT("AoA nivel 161 HP 295"), High->GetAttributes()->GetMaxHP(), 295);
			TestEqual(TEXT("AoA nivel 161 grau de loot G5"), High->GetEffectiveLootGrade(), 5);
			TestEqual(TEXT("AoA nivel 161 XP normal"), High->GetEffectiveXP(), Normal161);
		}
		AAoaEnemyActor* Boss = World->SpawnActor<AAoaEnemyActor>(AAoaEnemyActor::StaticClass(), FVector(400.f, 0.f, 0.f), FRotator::ZeroRotator, Sp);
		if (Boss)
		{
			Boss->Definition = Def; Boss->DefinitionLevelOverride = 161; Boss->bBossOverride = true;
			Boss->PostInitializeComponents();
			TestEqual(TEXT("chefe nivel 161 HP 2358"), Boss->GetAttributes()->GetMaxHP(), 2358);
			TestEqual(TEXT("chefe nivel 161 XP 12x"), Boss->GetEffectiveXP(), Normal161 * 12);
			TestTrue(TEXT("chefe identificado"), Boss->IsBossEnemy());
		}
		World->DestroyWorld(false);
	}
	TestTrue(TEXT("DescribeBalance contem 1-400"), UAoaBalanceLibrary::DescribeBalance().Contains(TEXT("1-400")));

	// P-UE-45 (CP-045): curva de atributos-base do jogador por faixa (modo AoA 400)
	TestEqual(TEXT("jogador Lv1 HP 100"), UAoaBalanceLibrary::PlayerMaxHPForLevel(1), 100);
	TestEqual(TEXT("jogador Lv1 Mana 60"), UAoaBalanceLibrary::PlayerMaxManaForLevel(1), 60);
	TestEqual(TEXT("jogador Lv1 ATQ 10"), UAoaBalanceLibrary::PlayerAttackForLevel(1), 10);
	TestEqual(TEXT("jogador Lv1 DEF 5"), UAoaBalanceLibrary::PlayerDefenseForLevel(1), 5);
	TestEqual(TEXT("jogador Lv161 HP 655 (100*6.55)"), UAoaBalanceLibrary::PlayerMaxHPForLevel(161), 655);
	TestEqual(TEXT("jogador Lv161 ATQ 66"), UAoaBalanceLibrary::PlayerAttackForLevel(161), 66);
	TestEqual(TEXT("jogador Lv400 HP = 100*HPMult(400)"), UAoaBalanceLibrary::PlayerMaxHPForLevel(400), static_cast<int32>(FMath::RoundToInt(100.0 * UAoaBalanceLibrary::HPMultiplier(400))));
	TestEqual(TEXT("jogador Lv400 ATQ = 10*HPMult(400)"), UAoaBalanceLibrary::PlayerAttackForLevel(400), static_cast<int32>(FMath::RoundToInt(10.0 * UAoaBalanceLibrary::HPMultiplier(400))));
	TestTrue(TEXT("jogador Lv400 HP > 6800 e ATQ > 680"), UAoaBalanceLibrary::PlayerMaxHPForLevel(400) > 6800 && UAoaBalanceLibrary::PlayerAttackForLevel(400) > 680);
	TestTrue(TEXT("curva do jogador cresce por faixa"), UAoaBalanceLibrary::PlayerMaxHPForLevel(400) > UAoaBalanceLibrary::PlayerMaxHPForLevel(200)
		&& UAoaBalanceLibrary::PlayerAttackForLevel(200) > UAoaBalanceLibrary::PlayerAttackForLevel(80)
		&& UAoaBalanceLibrary::PlayerDefenseForLevel(400) > UAoaBalanceLibrary::PlayerDefenseForLevel(80)
		&& UAoaBalanceLibrary::PlayerMaxManaForLevel(400) > UAoaBalanceLibrary::PlayerMaxManaForLevel(80));

	// P-UE-45 (CP-045): catalogo G1..G10 (30 pecas) e rolagem de loot por grau
	int32 GradeItemsFound = 0;
	int32 PrevWeaponAtk = 0;
	for (int32 G = 1; G <= 10; ++G)
	{
		TArray<FName> Ids;
		UAoaBalanceLibrary::GradeItemIds(G, Ids);
		TestEqual(TEXT("grau tem 3 pecas"), Ids.Num(), 3);
		TestEqual(TEXT("nivel minimo do grau"), UAoaBalanceLibrary::GradeRequiredLevel(G), (G - 1) * 40 + 1);
		for (const FName& Id : Ids)
		{
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Id);
			if (TestNotNull(FString::Printf(TEXT("item do grau G%d existe (%s)"), G, *Id.ToString()), Def))
			{
				++GradeItemsFound;
				TestEqual(FString::Printf(TEXT("requisito de nivel G%d (%s)"), G, *Id.ToString()), Def->RequiredLevel, (G - 1) * 40 + 1);
				TestTrue(FString::Printf(TEXT("peca G%d equipavel (%s)"), G, *Id.ToString()), Def->IsEquippable() && Def->IsDimensionsValid());
			}
		}
		const FAoaItemDefinition* Weapon = FAoaItemRegistry::Find(FName(*FString::Printf(TEXT("aoa.g%d.arma"), G)));
		if (Weapon)
		{
			TestTrue(TEXT("ataque da arma cresce com o grau"), Weapon->AttrMods.Attack >= PrevWeaponAtk);
			PrevWeaponAtk = Weapon->AttrMods.Attack;
		}
	}
	TestEqual(TEXT("30 pecas G1..G10 no catalogo"), GradeItemsFound, 30);
	const FAoaItemDefinition* ArmaG10 = FAoaItemRegistry::Find(TEXT("aoa.g10.arma"));
	const FAoaItemDefinition* ArmaG1 = FAoaItemRegistry::Find(TEXT("aoa.g1.arma"));
	TestTrue(TEXT("arma G10 muito mais forte que G1"), ArmaG10 && ArmaG1 && ArmaG10->AttrMods.Attack > ArmaG1->AttrMods.Attack * 20);
	TArray<FName> GradeDefs1, GradeDefs2; TArray<int32> GradeQtys1, GradeQtys2;
	FAoaLootTableRegistry::RollForGrade(4242, 6, GradeDefs1, GradeQtys1);
	FAoaLootTableRegistry::RollForGrade(4242, 6, GradeDefs2, GradeQtys2);
	TestTrue(TEXT("loot por grau e deterministico"), GradeDefs1 == GradeDefs2 && GradeQtys1 == GradeQtys2);
	bool bHasG6Item = false;
	for (const FName& D : GradeDefs1) { if (D.ToString().StartsWith(TEXT("aoa.g6."))) { bHasG6Item = true; } }
	TestTrue(TEXT("loot por grau G6 inclui peca G6"), bHasG6Item && GradeDefs1.Num() >= 1);
	return true;
}

#endif
