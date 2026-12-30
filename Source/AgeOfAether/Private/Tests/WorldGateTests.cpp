// Testes Automation P-UE-44 - gates de nivel/quest das 34 conexoes do mundo aberto
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "World/AoaWorldGate.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaWorldGateTests, "AgeOfAether.World.WorldGates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaWorldGateTests::RunTest(const FString&)
{
	TestEqual(TEXT("34 conexoes planejadas"), UAoaWorldGateLibrary::GetGateCount(), 34);

	// Nos por posicao (footprint dos 26 nucleos originais, Kanturu Core no subsolo, transicao fora de todos)
	TestEqual(TEXT("posicao Lorencia"), UAoaWorldGateLibrary::NodeAtPosition(FVector(500000.f, 240000.f, 280.f)), FName(TEXT("lorencia")));
	TestEqual(TEXT("posicao Devias"), UAoaWorldGateLibrary::NodeAtPosition(FVector(510000.f, 450000.f, 300.f)), FName(TEXT("devias")));
	TestEqual(TEXT("posicao Kanturu Remain"), UAoaWorldGateLibrary::NodeAtPosition(FVector(900000.f, 720000.f, 300.f)), FName(TEXT("kanturu_remain")));
	TestEqual(TEXT("posicao Kanturu Core no subsolo"), UAoaWorldGateLibrary::NodeAtPosition(FVector(895050.f, 716550.f, -29750.f)), FName(TEXT("kanturu_core")));
	TestEqual(TEXT("posicao em transicao"), UAoaWorldGateLibrary::NodeAtPosition(FVector(420000.f, 690000.f, 300.f)), FName());
	TestEqual(TEXT("posicao em mapa legado"), UAoaWorldGateLibrary::NodeAtPosition(FVector(13200.f, 12400.f, 90.f)), FName());

	// Conexoes abertas vs bloqueadas por nivel
	TArray<FName> NoUnlocks;
	FAoaWorldGateResult R = UAoaWorldGateLibrary::CheckConnection(TEXT("lorencia"), TEXT("noria"), 1, NoUnlocks);
	TestTrue(TEXT("Lorencia<->Noria aberto Nv.1"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("lorencia"), TEXT("devias"), 1, NoUnlocks);
	TestFalse(TEXT("Lorencia<->Devias bloqueado Nv.1"), R.bAllowed);
	TestEqual(TEXT("requisito Nv.36"), R.RequiredLevel, 36);
	TestTrue(TEXT("mensagem cita Nv.36"), R.Message.Contains(TEXT("Nv.36")));
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("lorencia"), TEXT("devias"), 36, NoUnlocks);
	TestTrue(TEXT("Lorencia<->Devias liberado Nv.36"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("devias"), TEXT("lorencia"), 35, NoUnlocks);
	TestFalse(TEXT("aresta e sem direcao (Devias->Lorencia Nv.35 bloqueia)"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("lorencia"), TEXT("arena"), 19, NoUnlocks);
	TestFalse(TEXT("Arena exige Nv.20"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("swamp"), TEXT("castle_siege"), 379, NoUnlocks);
	TestFalse(TEXT("Castle Siege exige Nv.380"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("kanturu_remain"), TEXT("kanturu_core"), 400, NoUnlocks);
	TestFalse(TEXT("Kanturu Core exige quest/evento"), R.bAllowed);
	TestTrue(TEXT("mensagem cita chave da quest"), R.Message.Contains(TEXT("quest.kanturu_core_portal")));

	// Quest/posse
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("barracks"), TEXT("refuge"), 400, NoUnlocks);
	TestFalse(TEXT("Refuge exige quest"), R.bAllowed);
	TArray<FName> WithRefuge;
	WithRefuge.Add(TEXT("quest.refuge_gate"));
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("barracks"), TEXT("refuge"), 400, WithRefuge);
	TestTrue(TEXT("Refuge liberado com a quest"), R.bAllowed);
	TArray<FName> WithCastle;
	WithCastle.Add(UAoaWorldGateLibrary::MakeEdgeKey(TEXT("castle_siege"), TEXT("land_of_trials")));
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("castle_siege"), TEXT("land_of_trials"), 400, WithCastle);
	TestTrue(TEXT("Land of Trials liberado pela chave da aresta"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("castle_siege"), TEXT("land_of_trials"), 400, NoUnlocks);
	TestFalse(TEXT("Land of Trials bloqueado sem posse do Cerco"), R.bAllowed);

	// Pares sem aresta direta nao bloqueiam
	R = UAoaWorldGateLibrary::CheckConnection(TEXT("lorencia"), TEXT("vulcanus"), 1, NoUnlocks);
	TestTrue(TEXT("par sem aresta direta nao bloqueia"), R.bAllowed);

	// CheckTravel: travessia direta entre nucleos; transicao/sem no permite
	const FVector Lorencia(500000.f, 240000.f, 280.f);
	const FVector Devias(510000.f, 450000.f, 300.f);
	// Ponto de transicao fora dos 26 nucleos (entre Lorencia e Dungeon, sem sobrepor o nucleo Dungeon em 505000,350000).
	const FVector Transicao(505000.f, 300000.f, 200.f);
	R = UAoaWorldGateLibrary::CheckTravel(Lorencia, Devias, 10, NoUnlocks);
	TestFalse(TEXT("CheckTravel Lorencia->Devias bloqueia Nv.10"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckTravel(Lorencia, Devias, 40, NoUnlocks);
	TestTrue(TEXT("CheckTravel Lorencia->Devias libera Nv.40"), R.bAllowed);
	R = UAoaWorldGateLibrary::CheckTravel(Lorencia, Transicao, 10, NoUnlocks);
	TestTrue(TEXT("CheckTravel para transicao e livre"), R.bAllowed);

	TestTrue(TEXT("DescribeGates lista conexoes"), UAoaWorldGateLibrary::DescribeGates().Contains(TEXT("gates=34")));
	return true;
}

#endif
