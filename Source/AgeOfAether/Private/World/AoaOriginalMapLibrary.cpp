#include "World/AoaOriginalMapLibrary.h"

namespace
{
	struct FAoaOriginalMapDef
	{
		int32 Number;
		const TCHAR* Name;
		float CenterX;
		float CenterY;
	};

	// X201-Fronteiras: 23 regioes de 25.600 cm em grade 5x5, com o centro de Lorencia em (500000, 240000).
	// O numero MU classico e o indice w do pacote X201 menos 1 (Lorencia w1 -> MU 0 ... Tarkan w9 -> MU 8).
	// X cresce a leste e Y para sul; MuTileToWorld mantem (MuX-128)*100 e -(MuY-128)*100, compativel com X201.
	const FAoaOriginalMapDef GAoaOriginalMaps[] = {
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

	const FAoaOriginalMapDef* FindMap(int32 Number)
	{
		for (const FAoaOriginalMapDef& M : GAoaOriginalMaps)
		{
			if (M.Number == Number) { return &M; }
		}
		return nullptr;
	}
}

bool UAoaOriginalMapLibrary::GetOriginalMapCenter(int32 MuMapNumber, FVector& OutCenter, FString& OutName)
{
	if (const FAoaOriginalMapDef* M = FindMap(MuMapNumber))
	{
		OutCenter = FVector(M->CenterX, M->CenterY, 0.f);
		OutName = M->Name;
		return true;
	}
	return false;
}

bool UAoaOriginalMapLibrary::IsOriginalMapMapped(int32 MuMapNumber)
{
	return FindMap(MuMapNumber) != nullptr;
}

bool UAoaOriginalMapLibrary::MuTileToWorld(int32 MuMapNumber, int32 MuX, int32 MuY, FVector& OutWorld)
{
	const FAoaOriginalMapDef* M = FindMap(MuMapNumber);
	if (!M) { return false; }
	const int32 CX = FMath::Clamp(MuX, 0, 255);
	const int32 CY = FMath::Clamp(MuY, 0, 255);
	OutWorld = FVector(M->CenterX + (CX - 128) * 100.f, M->CenterY - (CY - 128) * 100.f, 0.f);
	return true;
}

bool UAoaOriginalMapLibrary::WorldToMuTile(int32 MuMapNumber, const FVector& World, int32& OutX, int32& OutY)
{
	const FAoaOriginalMapDef* M = FindMap(MuMapNumber);
	if (!M) { return false; }
	OutX = FMath::Clamp(FMath::RoundToInt((World.X - M->CenterX) / 100.f) + 128, 0, 255);
	OutY = FMath::Clamp(FMath::RoundToInt(-(World.Y - M->CenterY) / 100.f) + 128, 0, 255);
	return true;
}

int32 UAoaOriginalMapLibrary::FindMapAtWorld(const FVector& World)
{
	const float Half = 12800.f + 400.f; // footprint 25.600 cm + margem de 400 cm
	int32 Best = -1;
	float BestDistSq = TNumericLimits<float>::Max();
	for (const FAoaOriginalMapDef& M : GAoaOriginalMaps)
	{
		const float DX = World.X - M.CenterX;
		const float DY = World.Y - M.CenterY;
		if (FMath::Abs(DX) <= Half && FMath::Abs(DY) <= Half)
		{
			const float D2 = DX * DX + DY * DY;
			if (D2 < BestDistSq) { BestDistSq = D2; Best = M.Number; }
		}
	}
	return Best;
}

FString UAoaOriginalMapLibrary::DescribeMappedMaps()
{
	FString Out;
	for (const FAoaOriginalMapDef& M : GAoaOriginalMaps)
	{
		Out += FString::Printf(TEXT("[%d=%s center=(%.0f,%.0f)] "), M.Number, M.Name, M.CenterX, M.CenterY);
	}
	return Out;
}
