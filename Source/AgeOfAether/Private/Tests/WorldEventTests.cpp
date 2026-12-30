// Testes Automation P-UE-46/P-UE-44 - 7 templates / 38 instancias de evento e chaves de gate (CP-046)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Events/AoaEventInstanceLibrary.h"
#include "Events/AoaEventSubsystem.h"
#include "World/AoaWorldGate.h"
#include "Character/AoaCharacter.h"
#include "Progression/AoaProgressionComponent.h"
#include "Engine/World.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaWorldEventInstancesTests, "AgeOfAether.World.EventInstances",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaWorldEventInstancesTests::RunTest(const FString&)
{
	// 7 templates e 38 instancias (REV02 eventos_e_instancias.csv, E03..E40)
	TestEqual(TEXT("7 templates de evento"), UAoaEventInstanceLibrary::GetTemplateCount(), 7);
	TestEqual(TEXT("38 instancias de evento"), UAoaEventInstanceLibrary::GetInstanceCount(), 38);

	const TArray<FAoaEventTemplateDef>& Templates = UAoaEventInstanceLibrary::GetTemplates();
	const TArray<FAoaEventInstanceDef>& Instances = UAoaEventInstanceLibrary::GetInstances();
	TestEqual(TEXT("templates DS/BC/CC/Kalima/IT/DG/IG"), Templates.Num(), 7);

	int32 CountByFamily[7] = { 0, 0, 0, 0, 0, 0, 0 };
	for (const FAoaEventInstanceDef& D : Instances)
	{
		TestTrue(FString::Printf(TEXT("instancia %s tem template"), *D.InstanceId.ToString()), D.TemplateId != NAME_None && UAoaEventInstanceLibrary::FindTemplate(D.TemplateId) != nullptr);
		TestTrue(FString::Printf(TEXT("instancia %s mapa do template"), *D.InstanceId.ToString()), D.MapPath.StartsWith(TEXT("/Game/AgeOfAether/Events/L_AoA_Event_")));
		TestTrue(FString::Printf(TEXT("instancia %s faixa de nivel valida"), *D.InstanceId.ToString()), D.MinLevel >= 1 && D.MaxLevel <= 400 && D.MinLevel <= D.MaxLevel);
		const int32 FamIdx = static_cast<int32>(D.Family);
		if (FamIdx >= 0 && FamIdx < 7) { ++CountByFamily[FamIdx]; }
		const FAoaEventTemplateDef* T = UAoaEventInstanceLibrary::FindTemplate(D.TemplateId);
		TestTrue(FString::Printf(TEXT("instancia %s usa mapa da familia"), *D.InstanceId.ToString()), T && T->Family == D.Family && D.MapPath == T->MapPath);
	}
	TestEqual(TEXT("Devil Square 2 grupos"), CountByFamily[0], 2);
	TestEqual(TEXT("Blood Castle 8"), CountByFamily[1], 8);
	TestEqual(TEXT("Chaos Castle 7"), CountByFamily[2], 7);
	TestEqual(TEXT("Kalima 7"), CountByFamily[3], 7);
	TestEqual(TEXT("Illusion Temple 6"), CountByFamily[4], 6);
	TestEqual(TEXT("Double Goer 4"), CountByFamily[5], 4);
	TestEqual(TEXT("Imperial Guardian 4"), CountByFamily[6], 4);

	// Filtro por nivel
	const TArray<FAoaEventInstanceDef> Lv100 = UAoaEventInstanceLibrary::GetInstancesForLevel(100);
	TestTrue(TEXT("há instancias para Nv.100"), Lv100.Num() > 0);
	for (const FAoaEventInstanceDef& D : Lv100)
	{
		TestTrue(FString::Printf(TEXT("%s cabe no Nv.100"), *D.InstanceId.ToString()), D.MinLevel <= 100 && 100 <= D.MaxLevel);
	}
	TestTrue(TEXT("Nv.100 nao inclui Kalima 7 (320-400)"), !Lv100.ContainsByPredicate([](const FAoaEventInstanceDef& D) { return D.InstanceId == FName(TEXT("evt.kalima.7")); }));

	// Chaves de gate (P-UE-44): 3 eventos desbloqueiam os 3 portoes com chave do mundo aberto
	const FName KeyKalima7 = UAoaEventInstanceLibrary::UnlockKeyForInstance(TEXT("evt.kalima.7"));
	const FName KeyIG4 = UAoaEventInstanceLibrary::UnlockKeyForInstance(TEXT("evt.ig.4"));
	const FName KeyCC7 = UAoaEventInstanceLibrary::UnlockKeyForInstance(TEXT("evt.cc.7"));
	TestEqual(TEXT("Kalima 7 -> portal do Nucleo"), KeyKalima7.ToString(), FString(TEXT("quest.kanturu_core_portal")));
	TestEqual(TEXT("Imperial Guardian 4 -> Portao de Refuge"), KeyIG4.ToString(), FString(TEXT("quest.refuge_gate")));
	TestEqual(TEXT("Chaos Castle 7 -> posse do Cerco"), KeyCC7.ToString(), FString(TEXT("quest.castle_siege_ownership")));
	TestTrue(TEXT("instancia comum nao desbloqueia gate"), UAoaEventInstanceLibrary::UnlockKeyForInstance(TEXT("evt.bc.1")).IsNone());
	bool bKeyKalimaInGates = false, bKeyIGInGates = false, bKeyCCInGates = false;
	for (const FAoaWorldGateDef& G : UAoaWorldGateLibrary::GetGateDefs())
	{
		if (G.UnlockId == KeyKalima7) { bKeyKalimaInGates = true; }
		if (G.UnlockId == KeyIG4) { bKeyIGInGates = true; }
		if (G.UnlockId == KeyCC7) { bKeyCCInGates = true; }
	}
	TestTrue(TEXT("chaves de evento existem nas conexoes do mundo"), bKeyKalimaInGates && bKeyIGInGates && bKeyCCInGates);
	TestTrue(TEXT("DescribeCatalog contem 7 templates e 38 instancias"), UAoaEventInstanceLibrary::DescribeCatalog().Contains(TEXT("7 templates")) && UAoaEventInstanceLibrary::DescribeCatalog().Contains(TEXT("38 instancias")));

	// Agenda: registro das 38 instancias no subsistema de eventos (2 padrão + 38 = 40)
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
	if (World)
	{
		UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>();
		if (TestNotNull(TEXT("subsistema de eventos"), Ev))
		{
			TestEqual(TEXT("catalogo padrao U10 tem 2 eventos"), Ev->GetDefinitions().Num(), 2);
			const int32 Added = Ev->RegisterWorldEventInstances();
			TestEqual(TEXT("38 instancias registradas"), Added, 38);
			TestEqual(TEXT("total 40 eventos na agenda"), Ev->GetDefinitions().Num(), 40);
			TestEqual(TEXT("registro repetido nao duplica"), Ev->RegisterWorldEventInstances(), 0);
			const FAoaEventDefinition* Kalima7 = Ev->FindDefinition(TEXT("evt.kalima.7"));
			TestTrue(TEXT("Kalima 7 na agenda"), Kalima7 != nullptr);
			if (Kalima7)
			{
				TestEqual(TEXT("Kalima 7 nivel minimo 320"), Kalima7->MinLevel, 320);
				TestTrue(TEXT("Kalima 7 recompensa peca G"), Kalima7->RewardItemId.ToString().StartsWith(TEXT("aoa.g")) && Kalima7->RewardItemQty == 1);
				TestTrue(TEXT("Kalima 7 objetivo de abates"), Kalima7->ObjectiveKills >= 6);
			}

			// P-UE-46 (CP-050): instancia forcada ativa + auto-inscricao (sem jogador retorna PlayerDead apos ativar)
			Ev->SetDebugTimeOverride(100.0);
			Ev->UpdateSchedule();
			FAoaEventState StateBefore;
			TestTrue(TEXT("estado do evento legado existe"), Ev->GetEventState(TEXT("event.invasion.lorencia"), StateBefore));
			TestTrue(TEXT("invasao legada ativa antes de desativar (t=100)"), StateBefore.Phase == EAoaEventPhase::Active);
			Ev->DisableLegacyDefaultEvents();
			TestTrue(TEXT("estado legado acessivel apos desativar"), Ev->GetEventState(TEXT("event.invasion.lorencia"), StateBefore));
			TestTrue(TEXT("invasao legada desativada no mapa-template"), StateBefore.Phase != EAoaEventPhase::Active);
			FString ForceWhy;
			TestFalse(TEXT("ForceActivateEvent recusa evento inexistente"), Ev->ForceActivateEvent(TEXT("evt.nao.existe"), 600.f, ForceWhy));
			TestTrue(TEXT("ForceActivateEvent aceita evt.bc.1"), Ev->ForceActivateEvent(TEXT("evt.bc.1"), 600.f, ForceWhy));
			FAoaEventState Forced;
			TestTrue(TEXT("estado de evt.bc.1 acessivel"), Ev->GetEventState(TEXT("evt.bc.1"), Forced));
			TestTrue(TEXT("evt.bc.1 fica ATIVO imediatamente (t=100)"), Forced.Phase == EAoaEventPhase::Active);
			Ev->UpdateSchedule();
			TestTrue(TEXT("evt.bc.1 continua ATIVO apos UpdateSchedule (janela forcada)"), Ev->GetEventState(TEXT("evt.bc.1"), Forced) && Forced.Phase == EAoaEventPhase::Active);
			FAoaEventState ActiveState;
			TestTrue(TEXT("evento ativo e evt.bc.1"), Ev->GetActiveEvent(ActiveState) && ActiveState.EventId == FName(TEXT("evt.bc.1")));
			const FAoaEventActionResult NoPlayer = Ev->StartInstanceNow(nullptr, TEXT("evt.bc.1"), 600.f);
			TestFalse(TEXT("StartInstanceNow sem jogador falha apos ativar"), NoPlayer.bSuccess);
			TestEqual(TEXT("codigo PlayerDead sem jogador"), static_cast<int32>(NoPlayer.Code), static_cast<int32>(EAoaEventResultCode::PlayerDead));

			// P-UE-46 (CP-050): com jogador de nivel suficiente (Nv.60), StartInstanceNow ativa e inscreve automaticamente
			AAoaCharacter* EvChar = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
			if (TestNotNull(TEXT("personagem de teste do evento"), EvChar))
			{
				if (UAoaProgressionComponent* EvProg = EvChar->GetProgression())
				{
					EvProg->bUseAoA400 = true;
					EvProg->MaxLevel = 400;
				}
				EvChar->RestoreCharacterLevel(60);
				TestEqual(TEXT("personagem de teste em Nv.60"), EvChar->GetCharacterLevel(), 60);
				const FAoaEventActionResult AutoRes = Ev->StartInstanceNow(EvChar, TEXT("evt.bc.1"), 1800.f);
				TestTrue(TEXT("StartInstanceNow inscreve o jogador automaticamente"), AutoRes.bSuccess);
				FAoaEventState AfterAuto;
				TestTrue(TEXT("estado de evt.bc.1 apos auto-inscricao"), Ev->GetEventState(TEXT("evt.bc.1"), AfterAuto));
				TestTrue(TEXT("jogador participante da instancia"), AfterAuto.bParticipant && AfterAuto.Phase == EAoaEventPhase::Active);
				TestTrue(TEXT("mensagem de inscricao na instancia"), AutoRes.Detail.Contains(TEXT("Inscrito")));
			}
			Ev->ClearDebugTimeOverride();
		}
		World->DestroyWorld(false);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEventEncounterPlansTests, "AgeOfAether.World.EventEncounterPlans",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEventEncounterPlansTests::RunTest(const FString&)
{
	struct FExpect { const TCHAR* Id; const TCHAR* Pattern; int32 Normals; int32 Bosses; const TCHAR* NormalAsset; int32 MaxBossBonus; };
	const FExpect Expected[] = {
		{ TEXT("evt.ds.1_4"), TEXT("DS:4cantos+1chefe"), 4, 1, TEXT("DA_HellSpider"), 5 },
		{ TEXT("evt.bc.1"), TEXT("BC:2elite+1rei"), 2, 1, TEXT("DA_HellSpider"), 10 },
		{ TEXT("evt.cc.1"), TEXT("CC:cruz4+1chefe"), 4, 1, TEXT("DA_Hound"), 5 },
		{ TEXT("evt.kalima.1"), TEXT("Kalima:3normais+1chefe"), 3, 1, TEXT("DA_Hound"), 5 },
		{ TEXT("evt.it.1"), TEXT("IT:par_espelhado+1guardiao"), 2, 1, TEXT("DA_HellSpider"), 8 },
		{ TEXT("evt.dg.1"), TEXT("DG:espelho_x4+1chefe"), 4, 1, TEXT("DA_HellSpider"), 6 },
		{ TEXT("evt.ig.1"), TEXT("IG:3guardas+2chefes"), 3, 2, TEXT("DA_Giant"), 12 },
	};
	for (const FExpect& E : Expected)
	{
		const FAoaEventEncounterPlan Plan = UAoaEventInstanceLibrary::BuildEncounterPlan(FName(E.Id));
		TestEqual(FString::Printf(TEXT("%s padrao"), E.Id), Plan.Pattern, FString(E.Pattern));
		TestEqual(FString::Printf(TEXT("%s normais"), E.Id), Plan.NormalSpawners, E.Normals);
		TestEqual(FString::Printf(TEXT("%s chefes"), E.Id), Plan.BossSpawners, E.Bosses);
		TestEqual(FString::Printf(TEXT("%s total spawners"), E.Id), Plan.Spawners.Num(), E.Normals + E.Bosses);
		TestEqual(FString::Printf(TEXT("%s monstro normal"), E.Id), Plan.NormalMonsterAsset, FString(E.NormalAsset));
		TestEqual(FString::Printf(TEXT("%s chefe DA_Giant"), E.Id), Plan.BossMonsterAsset, FString(TEXT("DA_Giant")));
		TestTrue(FString::Printf(TEXT("%s titulo do chefe"), E.Id), !Plan.BossTitle.IsEmpty());
		int32 MaxBonus = 0; bool bOffsetsOk = true; int32 BossCount = 0;
		for (const FAoaEventEncounterSpawnSpec& S : Plan.Spawners)
		{
			bOffsetsOk = bOffsetsOk && FMath::Abs(S.Offset.X) <= 5000.f && FMath::Abs(S.Offset.Y) <= 5000.f && S.MaxAlive >= 1 && S.RespawnSeconds > 0.f;
			if (S.bBoss) { ++BossCount; MaxBonus = FMath::Max(MaxBonus, S.LevelBonus); }
		}
		TestTrue(FString::Printf(TEXT("%s offsets/valores validos"), E.Id), bOffsetsOk);
		TestEqual(FString::Printf(TEXT("%s contagem de chefes nas specs"), E.Id), BossCount, E.Bosses);
		TestEqual(FString::Printf(TEXT("%s bonus maximo do chefe"), E.Id), MaxBonus, E.MaxBossBonus);
		TestTrue(FString::Printf(TEXT("%s descricao contem offsets"), E.Id), UAoaEventInstanceLibrary::DescribeEncounterPlan(FName(E.Id)).Contains(TEXT("offsets=")));
	}
	TestTrue(TEXT("familia BC tem chefe mais forte (+10) que Kalima (+5)"), UAoaEventInstanceLibrary::BuildEncounterPlan(TEXT("evt.bc.1")).Spawners.Last().LevelBonus >
		UAoaEventInstanceLibrary::BuildEncounterPlan(TEXT("evt.kalima.1")).Spawners.Last().LevelBonus);
	TestEqual(TEXT("instancia desconhecida nao gera plano"), UAoaEventInstanceLibrary::BuildEncounterPlan(TEXT("evt.nao.existe")).Spawners.Num(), 0);
	return true;
}

#endif
