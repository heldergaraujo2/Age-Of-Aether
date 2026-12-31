// X201-Fronteiras: map library conversion for the 23 ground regions (MU map number = X201 w - 1).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "World/AoaOriginalMapLibrary.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaX201MapLibraryTest, "AgeOfAether.World.X201MapLibrary",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaX201MapLibraryTest::RunTest(const FString&)
{
	struct FRow { int32 Map; const TCHAR* Name; float X; float Y; };
	static const FRow Rows[] = {
		{ 0, TEXT("Lorencia"), 500000.f, 240000.f },
		{ 1, TEXT("Dungeon"), 474400.f, 214400.f },
		{ 2, TEXT("Devias"), 500000.f, 214400.f },
		{ 3, TEXT("Noria"), 474400.f, 240000.f },
		{ 4, TEXT("Lost Tower"), 525600.f, 214400.f },
		{ 5, TEXT("World6"), 474400.f, 291200.f },
		{ 6, TEXT("Arena"), 500000.f, 265600.f },
		{ 7, TEXT("Atlans"), 525600.f, 240000.f },
		{ 8, TEXT("Tarkan"), 551200.f, 240000.f },
		{ 9, TEXT("Devil Square"), 474400.f, 265600.f },
		{ 10, TEXT("Icarus"), 551200.f, 214400.f },
		{ 11, TEXT("Blood Castle"), 500000.f, 188800.f },
		{ 18, TEXT("Chaos Castle"), 525600.f, 291200.f },
		{ 24, TEXT("Kalima"), 525600.f, 265600.f },
		{ 30, TEXT("Valley of Loren"), 448800.f, 240000.f },
		{ 31, TEXT("Land of Trials"), 448800.f, 265600.f },
		{ 33, TEXT("Aida"), 448800.f, 214400.f },
		{ 34, TEXT("Crywolf"), 474400.f, 188800.f },
		{ 37, TEXT("Kanturu Ruinas"), 551200.f, 265600.f },
		{ 38, TEXT("Kanturu Reliquias"), 500000.f, 291200.f },
		{ 39, TEXT("Kanturu Camara"), 551200.f, 188800.f },
		{ 54, TEXT("World55"), 448800.f, 188800.f },
		{ 55, TEXT("World56"), 525600.f, 188800.f },
	};
	for (const FRow& R : Rows)
	{
		TestTrue(FString::Printf(TEXT("mapa %d mapeado"), R.Map), UAoaOriginalMapLibrary::IsOriginalMapMapped(R.Map));
		FVector Center; FString Name;
		if (TestTrue(FString::Printf(TEXT("centro mapa %d"), R.Map), UAoaOriginalMapLibrary::GetOriginalMapCenter(R.Map, Center, Name)))
		{
			TestTrue(FString::Printf(TEXT("centro X mapa %d"), R.Map), FMath::IsNearlyEqual(Center.X, R.X, 1.f));
			TestTrue(FString::Printf(TEXT("centro Y mapa %d"), R.Map), FMath::IsNearlyEqual(Center.Y, R.Y, 1.f));
			TestEqual(FString::Printf(TEXT("nome mapa %d"), R.Map), Name, FString(R.Name));
		}
		TestEqual(FString::Printf(TEXT("FindMapAtWorld centro %d"), R.Map), UAoaOriginalMapLibrary::FindMapAtWorld(FVector(R.X, R.Y, 165.f)), R.Map);
		FVector Tile; int32 TX = -1, TY = -1;
		TestTrue(FString::Printf(TEXT("tile 128,128 mapa %d"), R.Map), UAoaOriginalMapLibrary::MuTileToWorld(R.Map, 128, 128, Tile));
		TestTrue(FString::Printf(TEXT("tile128 X mapa %d"), R.Map), FMath::IsNearlyEqual(Tile.X, R.X, 0.5f) && FMath::IsNearlyEqual(Tile.Y, R.Y, 0.5f));
		TestTrue(FString::Printf(TEXT("roundtrip mapa %d"), R.Map), UAoaOriginalMapLibrary::WorldToMuTile(R.Map, FVector(R.X, R.Y, 0.f), TX, TY) && TX == 128 && TY == 128);
	}
	TestFalse(TEXT("mapa inexistente -1"), UAoaOriginalMapLibrary::IsOriginalMapMapped(-1));
	TestFalse(TEXT("mapa inexistente 12"), UAoaOriginalMapLibrary::IsOriginalMapMapped(12));
	TestFalse(TEXT("mapa inexistente 99"), UAoaOriginalMapLibrary::IsOriginalMapMapped(99));
	// Lorencia tile (132,132) -> world (500400,239600) (spawn historico preservado).
	FVector Lorencia;
	TestTrue(TEXT("Lorencia tile 132,132"), UAoaOriginalMapLibrary::MuTileToWorld(0, 132, 132, Lorencia));
	TestTrue(TEXT("Lorencia tile X"), FMath::IsNearlyEqual(Lorencia.X, 500400.f, 0.5f));
	TestTrue(TEXT("Lorencia tile Y"), FMath::IsNearlyEqual(Lorencia.Y, 239600.f, 0.5f));
	TestEqual(TEXT("Lorencia encontrada"), UAoaOriginalMapLibrary::FindMapAtWorld(Lorencia), 0);
	// Tarkan agora e a regiao w9 (MU 8) em (551200,240000).
	FVector Tarkan; int32 MX = -1, MY = -1;
	TestTrue(TEXT("Tarkan tile"), UAoaOriginalMapLibrary::MuTileToWorld(8, 140, 120, Tarkan));
	TestTrue(TEXT("Tarkan world X"), FMath::IsNearlyEqual(Tarkan.X, 552400.f, 0.5f));
	TestTrue(TEXT("Tarkan world Y"), FMath::IsNearlyEqual(Tarkan.Y, 240800.f, 0.5f));
	TestEqual(TEXT("Tarkan mapa"), UAoaOriginalMapLibrary::FindMapAtWorld(Tarkan), 8);
	TestTrue(TEXT("Tarkan roundtrip"), UAoaOriginalMapLibrary::WorldToMuTile(8, Tarkan, MX, MY) && MX == 140 && MY == 120);
	// Fora da grade: -1.
	TestEqual(TEXT("fora da grade"), UAoaOriginalMapLibrary::FindMapAtWorld(FVector(0.f, 0.f, 0.f)), -1);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
