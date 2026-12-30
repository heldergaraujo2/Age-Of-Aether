#include "World/AoaWorldGate.h"

namespace
{
struct FAoaWorldGateNode
{
	FName Id;
	float X;
	float Y;
};

// Centros dos 26 nucleos originais (planejamento REV02, 1 km = 100.000 cm).
const FAoaWorldGateNode GAoaGateNodes[] = {
	{ TEXT("lorencia"), 500000.f, 240000.f },
	{ TEXT("noria"), 350000.f, 190000.f },
	{ TEXT("elbeland"), 660000.f, 230000.f },
	{ TEXT("loren_market"), 620000.f, 100000.f },
	{ TEXT("arena"), 380000.f, 100000.f },
	{ TEXT("devias"), 510000.f, 450000.f },
	{ TEXT("losttower"), 260000.f, 460000.f },
	{ TEXT("atlans"), 200000.f, 260000.f },
	{ TEXT("tarkan"), 120000.f, 500000.f },
	{ TEXT("vulcanus"), 100000.f, 780000.f },
	{ TEXT("aida"), 710000.f, 500000.f },
	{ TEXT("icarus"), 590000.f, 600000.f },
	{ TEXT("kanturu_ruins"), 820000.f, 610000.f },
	{ TEXT("kanturu_remain"), 900000.f, 720000.f },
	{ TEXT("karutan1"), 830000.f, 210000.f },
	{ TEXT("karutan2"), 930000.f, 120000.f },
	{ TEXT("crywolf"), 420000.f, 660000.f },
	{ TEXT("swamp"), 630000.f, 740000.f },
	{ TEXT("raklion1"), 660000.f, 820000.f },
	{ TEXT("raklion2"), 780000.f, 880000.f },
	{ TEXT("barracks"), 470000.f, 790000.f },
	{ TEXT("refuge"), 360000.f, 860000.f },
	{ TEXT("castle_siege"), 760000.f, 930000.f },
	{ TEXT("land_of_trials"), 880000.f, 950000.f },
	{ TEXT("dungeon"), 505000.f, 350000.f },
};

constexpr float GAoaGateCoreHalfExtent = 13200.f; // footprint 25.600 cm + margem 400 cm
constexpr float GAoaGateKanturuCoreZ = -15000.f;
constexpr float GAoaGateKanturuCoreX = 900000.f;
constexpr float GAoaGateKanturuCoreY = 720000.f;

bool IsNearKanturuCoreColumn(const FVector& Pos)
{
	return FMath::Abs(Pos.X - GAoaGateKanturuCoreX) <= GAoaGateCoreHalfExtent && FMath::Abs(Pos.Y - GAoaGateKanturuCoreY) <= GAoaGateCoreHalfExtent;
}
}

const TArray<FAoaWorldGateDef>& UAoaWorldGateLibrary::GetGateDefs()
{
	static const TArray<FAoaWorldGateDef> Defs = {
		// req "aberto"/"aberto (Nv.X+)" -> nivel minimo; "(PvP)"/"(portal)"/"(ponte aerea)"/"(evento/guild)"/"(portal do chefe)" -> nivel apenas
		{ TEXT("lorencia"), TEXT("noria"), 1, NAME_None, TEXT("Varzeas de Lorencia") },
		{ TEXT("lorencia"), TEXT("elbeland"), 1, NAME_None, TEXT("Bosque Leste") },
		{ TEXT("lorencia"), TEXT("devias"), 36, NAME_None, TEXT("Subida da Montanha") },
		{ TEXT("lorencia"), TEXT("loren_market"), 1, NAME_None, TEXT("Estrada do Mercado") },
		{ TEXT("lorencia"), TEXT("arena"), 20, NAME_None, TEXT("Alameda da Arena") },
		{ TEXT("lorencia"), TEXT("dungeon"), 38, NAME_None, TEXT("Escada sob Lorencia") },
		{ TEXT("noria"), TEXT("elbeland"), 10, NAME_None, TEXT("Trilha das Fadas") },
		{ TEXT("elbeland"), TEXT("loren_market"), 1, NAME_None, TEXT("Estrada do Mercado") },
		{ TEXT("loren_market"), TEXT("karutan1"), 236, NAME_None, TEXT("Estrada do Leste / Passo do Oceano") },
		{ TEXT("karutan1"), TEXT("karutan2"), 292, NAME_None, TEXT("Vale das Serpentes") },
		{ TEXT("noria"), TEXT("atlans"), 80, NAME_None, TEXT("Brejo de Noria") },
		{ TEXT("noria"), TEXT("losttower"), 86, NAME_None, TEXT("Subida da Torre") },
		{ TEXT("losttower"), TEXT("devias"), 86, NAME_None, TEXT("Trilha do Corvo") },
		{ TEXT("losttower"), TEXT("atlans"), 80, NAME_None, TEXT("Enseada Afundada") },
		{ TEXT("devias"), TEXT("dungeon"), 41, NAME_None, TEXT("Alcapao de Devias") },
		{ TEXT("devias"), TEXT("aida"), 192, NAME_None, TEXT("Passo Escarlate") },
		{ TEXT("devias"), TEXT("crywolf"), 278, NAME_None, TEXT("Estrada dos Pinheiros") },
		{ TEXT("atlans"), TEXT("tarkan"), 136, NAME_None, TEXT("Tunel das Mars") },
		{ TEXT("tarkan"), TEXT("vulcanus"), 222, NAME_None, TEXT("Fenda de Fogo") },
		{ TEXT("losttower"), TEXT("icarus"), 180, NAME_None, TEXT("Portal do Topo da Torre") },
		{ TEXT("aida"), TEXT("icarus"), 192, NAME_None, TEXT("Corrente de Ilhas") },
		{ TEXT("aida"), TEXT("kanturu_ruins"), 250, NAME_None, TEXT("Ruinas Exteriores") },
		{ TEXT("kanturu_ruins"), TEXT("kanturu_remain"), 318, NAME_None, TEXT("Portao da Refinaria") },
		{ TEXT("kanturu_remain"), TEXT("swamp"), 332, NAME_None, TEXT("Pantano dos Juncos") },
		{ TEXT("kanturu_remain"), TEXT("raklion1"), 358, NAME_None, TEXT("Geleira de Raklion") },
		{ TEXT("swamp"), TEXT("raklion1"), 358, NAME_None, TEXT("Passagem do Gelo") },
		{ TEXT("swamp"), TEXT("barracks"), 346, NAME_None, TEXT("Estrada das Forcas Sombrias") },
		{ TEXT("crywolf"), TEXT("barracks"), 346, NAME_None, TEXT("Portao de Balgass") },
		{ TEXT("crywolf"), TEXT("swamp"), 332, NAME_None, TEXT("Caminho do Pantano") },
		// "Nv.374 + quest"
		{ TEXT("barracks"), TEXT("refuge"), 374, TEXT("quest.refuge_gate"), TEXT("Portao de Refuge") },
		{ TEXT("raklion1"), TEXT("raklion2"), 386, NAME_None, TEXT("Portal de Selupan") },
		{ TEXT("swamp"), TEXT("castle_siege"), 380, NAME_None, TEXT("Portao do Cerco") },
		// "posse no Cerco": sem nivel, exige posse do Cerco
		{ TEXT("castle_siege"), TEXT("land_of_trials"), 0, TEXT("quest.castle_siege_ownership"), TEXT("Portao de Land of Trials") },
		// "Nv.366 (evento/quest)"
		{ TEXT("kanturu_remain"), TEXT("kanturu_core"), 366, TEXT("quest.kanturu_core_portal"), TEXT("Portal do Nucleo") },
	};
	return Defs;
}

int32 UAoaWorldGateLibrary::GetGateCount()
{
	return GetGateDefs().Num();
}

FName UAoaWorldGateLibrary::MakeEdgeKey(FName A, FName B)
{
	const FString SA = A.ToString();
	const FString SB = B.ToString();
	const FString Key = SA.Compare(SB, ESearchCase::IgnoreCase) <= 0 ? (SA + TEXT("|") + SB) : (SB + TEXT("|") + SA);
	return FName(*Key);
}

FName UAoaWorldGateLibrary::NodeAtPosition(const FVector& WorldPosition)
{
	// Mapas legados (L_Aether_Lorencia/U09) usam coordenadas locais junto a origem: sem gates do mundo aberto.
	if (FMath::Abs(WorldPosition.X) <= 30000.0 && FMath::Abs(WorldPosition.Y) <= 30000.0)
	{
		return NAME_None;
	}
	// Kanturu Core divide a coluna XY com Kanturu Remain (camada DL_Underground em z=-30.000).
	if (WorldPosition.Z < GAoaGateKanturuCoreZ)
	{
		return IsNearKanturuCoreColumn(WorldPosition) ? FName(TEXT("kanturu_core")) : NAME_None;
	}
	float BestD2 = TNumericLimits<float>::Max();
	const FAoaWorldGateNode* Best = nullptr;
	for (const FAoaWorldGateNode& N : GAoaGateNodes)
	{
		const float Dx = static_cast<float>(WorldPosition.X) - N.X;
		const float Dy = static_cast<float>(WorldPosition.Y) - N.Y;
		const float D2 = Dx * Dx + Dy * Dy;
		if (D2 < BestD2) { BestD2 = D2; Best = &N; }
	}
	if (!Best)
	{
		return NAME_None;
	}
	const bool bInside = FMath::Abs(WorldPosition.X - Best->X) <= GAoaGateCoreHalfExtent && FMath::Abs(WorldPosition.Y - Best->Y) <= GAoaGateCoreHalfExtent;
	return bInside ? Best->Id : NAME_None;
}

FAoaWorldGateResult UAoaWorldGateLibrary::CheckConnection(FName A, FName B, int32 PlayerLevel, const TArray<FName>& Unlocked)
{
	FAoaWorldGateResult Result;
	Result.bAllowed = true;
	if (A.IsNone() || B.IsNone() || A == B)
	{
		return Result;
	}
	const FAoaWorldGateDef* Found = nullptr;
	for (const FAoaWorldGateDef& Def : GetGateDefs())
	{
		if ((Def.A == A && Def.B == B) || (Def.A == B && Def.B == A))
		{
			Found = &Def;
			break;
		}
	}
	if (!Found)
	{
		// Sem aresta direta: a viagem passa por outros nucleos e nao e bloqueada aqui.
		return Result;
	}
	Result.RequiredLevel = Found->MinLevel;
	if (PlayerLevel < Found->MinLevel)
	{
		Result.bAllowed = false;
		Result.Message = FString::Printf(TEXT("Portao bloqueado: requer Nv.%d (%s)"), Found->MinLevel, *Found->Label);
		return Result;
	}
	if (!Found->UnlockId.IsNone())
	{
		const FName EdgeKey = MakeEdgeKey(Found->A, Found->B);
		const bool bUnlocked = Unlocked.Contains(Found->UnlockId) || Unlocked.Contains(EdgeKey);
		if (!bUnlocked)
		{
			Result.bAllowed = false;
			Result.Message = FString::Printf(TEXT("Portao bloqueado: requer %s (%s)"), *Found->UnlockId.ToString(), *Found->Label);
			return Result;
		}
	}
	return Result;
}

FAoaWorldGateResult UAoaWorldGateLibrary::CheckTravel(const FVector& From, const FVector& To, int32 PlayerLevel, const TArray<FName>& Unlocked)
{
	const FName NodeFrom = NodeAtPosition(From);
	const FName NodeTo = NodeAtPosition(To);
	const FAoaWorldGateResult Result = CheckConnection(NodeFrom, NodeTo, PlayerLevel, Unlocked);
	// Preenche o rotulo do portao na mensagem quando bloqueado (contexto para o HUD).
	if (!Result.bAllowed && !Result.Message.IsEmpty())
	{
		return Result;
	}
	return Result;
}

FString UAoaWorldGateLibrary::DescribeGates()
{
	FString Out;
	int32 Locked = 0;
	for (const FAoaWorldGateDef& Def : GetGateDefs())
	{
		const bool bHasReq = Def.MinLevel > 1 || !Def.UnlockId.IsNone();
		if (bHasReq) { ++Locked; }
		Out += FString::Printf(TEXT("%s<->%s Nv.%d%s%s\n"), *Def.A.ToString(), *Def.B.ToString(), Def.MinLevel,
			Def.UnlockId.IsNone() ? TEXT("") : TEXT(" + "), Def.UnlockId.IsNone() ? TEXT("") : *Def.UnlockId.ToString());
	}
	return FString::Printf(TEXT("gates=%d com_requisito=%d\n%s"), GetGateDefs().Num(), Locked, *Out);
}
