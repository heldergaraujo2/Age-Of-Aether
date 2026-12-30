// Testes Automation P-UE-43 (CP-051): macro-navegacao 200x200 das transicoes do Mundo Aberto
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "World/AoaWorldMacroNavLibrary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaWorldMacroNavTests, "AgeOfAether.World.MacroNav",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaWorldMacroNavTests::RunTest(const FString&)
{
	TestEqual(TEXT("39340 celulas caminhaveis no grid 200x200"), UAoaWorldMacroNavLibrary::CountWalkableCells(), 39340);
	TestTrue(TEXT("centro de Lorencia caminhavel"), UAoaWorldMacroNavLibrary::IsWalkablePosition(FVector(500000, 240000, 0)));
	TestTrue(TEXT("centro de Devias caminhavel"), UAoaWorldMacroNavLibrary::IsWalkablePosition(FVector(510000, 450000, 0)));
	TestFalse(TEXT("leito do rio 1 (595000,465000) bloqueado"), UAoaWorldMacroNavLibrary::IsWalkablePosition(FVector(595000, 465000, 0)));
	TestFalse(TEXT("leito do rio 1 inicio (300000,360000) bloqueado"), UAoaWorldMacroNavLibrary::IsWalkablePosition(FVector(300000, 360000, 0)));
	TestFalse(TEXT("leito do rio 2 (520000,800000) bloqueado"), UAoaWorldMacroNavLibrary::IsWalkablePosition(FVector(520000, 800000, 0)));
	TestFalse(TEXT("fora do mundo nao caminhavel"), UAoaWorldMacroNavLibrary::IsWalkableCell(-1, 0) || UAoaWorldMacroNavLibrary::IsWalkableCell(0, 200));
	TestTrue(TEXT("DescribeMacroNav contem 200x200 e 39340"), UAoaWorldMacroNavLibrary::DescribeMacroNav().Contains(TEXT("200x200")) && UAoaWorldMacroNavLibrary::DescribeMacroNav().Contains(TEXT("39340")));

	// Lorencia -> Devias (atravessa regiao do rio 1; rota macro deve ser encontrada e 100% caminhavel)
	const FVector Lorencia(500400, 239600, 320);
	const FVector Devias(510000, 450000, 320);
	TArray<FVector> Path;
	TestTrue(TEXT("rota macro Lorencia->Devias encontrada"), UAoaWorldMacroNavLibrary::FindMacroPath(Lorencia, Devias, Path));
	TestTrue(TEXT("rota Lorencia->Devias tem waypoints"), Path.Num() >= 2);
	if (Path.Num() >= 2)
	{
		TestTrue(TEXT("rota comeca em Lorencia"), FVector::Dist2D(Path[0], Lorencia) < 1.0);
		TestTrue(TEXT("rota termina em Devias"), FVector::Dist2D(Path.Last(), Devias) < 1.0);
		bool bAllWalkable = true;
		for (int32 i = 0; i + 1 < Path.Num(); ++i)
		{
			if (!UAoaWorldMacroNavLibrary::SegmentWalkable(Path[i], Path[i + 1])) { bAllWalkable = false; break; }
		}
		TestTrue(TEXT("todos os segmentos da rota sao caminhaveis"), bAllWalkable);
	}

	// Par cruzando o rio 1 fora de ponte: reta bloqueada, rota macro precisa contornar
	const FVector SouthOfRiver(565000, 465000, 300);
	const FVector NorthOfRiver(625000, 465000, 300);
	TestFalse(TEXT("reta cruzando o rio 1 e bloqueada"), UAoaWorldMacroNavLibrary::SegmentWalkable(SouthOfRiver, NorthOfRiver));
	TArray<FVector> RiverPath;
	TestTrue(TEXT("rota macro contornando o rio encontrada"), UAoaWorldMacroNavLibrary::FindMacroPath(SouthOfRiver, NorthOfRiver, RiverPath));
	TestTrue(TEXT("rota do rio usa mais de 2 pontos"), RiverPath.Num() > 2);
	if (RiverPath.Num() >= 2)
	{
		bool bAllWalkable = true;
		for (int32 i = 0; i + 1 < RiverPath.Num(); ++i)
		{
			if (!UAoaWorldMacroNavLibrary::SegmentWalkable(RiverPath[i], RiverPath[i + 1])) { bAllWalkable = false; break; }
		}
		TestTrue(TEXT("rota do rio evita agua em todos os segmentos"), bAllWalkable);
	}

	// Ponto curto de transicao (PIE CP-047)
	TArray<FVector> ShortPath;
	const FVector A(425000, 215000, 206), B(425800, 215000, 206);
	TestTrue(TEXT("rota curta de transicao encontrada"), UAoaWorldMacroNavLibrary::FindMacroPath(A, B, ShortPath));
	TestTrue(TEXT("rota curta com 2+ pontos"), ShortPath.Num() >= 2);
	// Destino em agua: A* ancora na celula caminhavel mais proxima e ainda retorna rota
	TArray<FVector> SnapPath;
	TestTrue(TEXT("rota com destino em agua ancora na margem"), UAoaWorldMacroNavLibrary::FindMacroPath(Lorencia, FVector(595000, 465000, 300), SnapPath));
	return true;
}

#endif
