#include "Progression/AoaBalanceLibrary.h"

namespace
{
// Tabela 3.1 do planejamento REV02 (multiplicadores no inicio de cada faixa F1..F10).
const float GAoaBalHP[10] = { 1.0f, 1.6f, 2.56f, 4.1f, 6.55f, 10.49f, 16.78f, 26.84f, 42.95f, 68.72f };
const float GAoaBalDamage[10] = { 1.0f, 1.32f, 1.74f, 2.3f, 3.04f, 4.01f, 5.29f, 6.99f, 9.22f, 12.17f };
const float GAoaBalDefense[10] = { 1.0f, 1.25f, 1.56f, 1.95f, 2.44f, 3.05f, 3.81f, 4.77f, 5.96f, 7.45f };
const float GAoaBalBossHP[10] = { 1.0f, 4.0f, 5.0f, 6.0f, 8.0f, 10.0f, 12.0f, 15.0f, 20.0f, 30.0f };

float BandLerp(const float* Tbl, int32 Level)
{
	const int32 L = FMath::Clamp(Level, 1, UAoaBalanceLibrary::AoAMaxLevel);
	const int32 BandIdx = (L - 1) / UAoaBalanceLibrary::AoABandSize; // 0..9
	const float T = static_cast<float>((L - 1) % UAoaBalanceLibrary::AoABandSize) / static_cast<float>(UAoaBalanceLibrary::AoABandSize);
	const float Cur = Tbl[BandIdx];
	const float Next = BandIdx < 9 ? Tbl[BandIdx + 1] : Tbl[9] * (Tbl[9] / Tbl[8]);
	return Cur * FMath::Pow(Next / Cur, T);
}
}

int32 UAoaBalanceLibrary::BandForLevel(int32 Level)
{
	const int32 L = FMath::Clamp(Level, 1, AoAMaxLevel);
	return (L - 1) / AoABandSize + 1;
}

int32 UAoaBalanceLibrary::LootGradeForLevel(int32 Level)
{
	return BandForLevel(Level);
}

int32 UAoaBalanceLibrary::PlayerXPForLevel(int32 Level)
{
	// Formula valida para 1..400 (XP_next(400)=80.000.000); acima do teto = 0.
	if (Level > AoAMaxLevel) { return 0; }
	if (Level < 1) { return 0; }
	const double L = static_cast<double>(Level);
	return FMath::RoundToInt(100.0 * L * L * (1.0 + L / 100.0));
}

int64 UAoaBalanceLibrary::TotalXPForLevel(int32 Level)
{
	const int32 Cap = FMath::Clamp(Level, 0, AoAMaxLevel);
	int64 Total = 0;
	for (int32 L = 1; L <= Cap; ++L)
	{
		// soma de 1..400 = 8.573.380.000 (inclui XP_next(400) como no planejamento)
		const double D = static_cast<double>(L);
		Total += FMath::RoundToInt(100.0 * D * D * (1.0 + D / 100.0));
	}
	return Total;
}

float UAoaBalanceLibrary::HPMultiplier(int32 Level) { return BandLerp(GAoaBalHP, Level); }
float UAoaBalanceLibrary::DamageMultiplier(int32 Level) { return BandLerp(GAoaBalDamage, Level); }
float UAoaBalanceLibrary::DefenseMultiplier(int32 Level) { return BandLerp(GAoaBalDefense, Level); }
float UAoaBalanceLibrary::BossHPMultiplier(int32 Level) { return BandLerp(GAoaBalBossHP, Level); }

int32 UAoaBalanceLibrary::MonsterMaxHP(int32 BaseHP, int32 Level, bool bBoss)
{
	const double Value = static_cast<double>(FMath::Max(1, BaseHP)) * static_cast<double>(HPMultiplier(Level)) * (bBoss ? static_cast<double>(BossHPMultiplier(Level)) : 1.0);
	return FMath::Max(1, FMath::RoundToInt(Value));
}

int32 UAoaBalanceLibrary::MonsterAttack(int32 BaseAttack, int32 Level)
{
	return FMath::Max(0, FMath::RoundToInt(static_cast<double>(FMath::Max(0, BaseAttack)) * static_cast<double>(DamageMultiplier(Level))));
}

int32 UAoaBalanceLibrary::MonsterDefense(int32 BaseDefense, int32 Level)
{
	return FMath::Max(0, FMath::RoundToInt(static_cast<double>(FMath::Max(0, BaseDefense)) * static_cast<double>(DefenseMultiplier(Level))));
}

int32 UAoaBalanceLibrary::MonsterKillXP(int32 Level, bool bBoss, bool bElite)
{
	const int32 XPNext = PlayerXPForLevel(FMath::Clamp(Level, 1, AoAMaxLevel - 1));
	const int32 Normal = FMath::Max(1, FMath::RoundToInt(static_cast<double>(XPNext) / 28.0));
	if (bBoss) { return Normal * 12; }
	if (bElite) { return Normal * 4; }
	return Normal;
}

int64 UAoaBalanceLibrary::GoldForKill(int32 Level, bool bBoss)
{
	const int64 L = static_cast<int64>(FMath::Clamp(Level, 1, AoAMaxLevel));
	return bBoss ? 150 * L : 8 * L;
}

int32 UAoaBalanceLibrary::PlayerMaxHPForLevel(int32 Level)
{
	return FMath::Max(1, FMath::RoundToInt(100.0 * static_cast<double>(HPMultiplier(Level))));
}

int32 UAoaBalanceLibrary::PlayerMaxManaForLevel(int32 Level)
{
	const double HpMul = static_cast<double>(HPMultiplier(Level));
	return FMath::Max(1, FMath::RoundToInt(60.0 * (1.0 + 0.5 * (HpMul - 1.0))));
}

int32 UAoaBalanceLibrary::PlayerAttackForLevel(int32 Level)
{
	return FMath::Max(1, FMath::RoundToInt(10.0 * static_cast<double>(HPMultiplier(Level))));
}

int32 UAoaBalanceLibrary::PlayerDefenseForLevel(int32 Level)
{
	const int32 Band = BandForLevel(Level);
	const double Value = 5.0 * static_cast<double>(DefenseMultiplier(Level)) * (1.0 + 0.25 * static_cast<double>(Band - 1));
	return FMath::Max(1, FMath::RoundToInt(Value));
}

int32 UAoaBalanceLibrary::GradeRequiredLevel(int32 Grade)
{
	const int32 G = FMath::Clamp(Grade, 1, AoABandCount);
	return (G - 1) * AoABandSize + 1;
}

void UAoaBalanceLibrary::GradeItemIds(int32 Grade, TArray<FName>& OutIds)
{
	OutIds.Reset();
	const int32 G = FMath::Clamp(Grade, 1, AoABandCount);
	OutIds.Add(FName(*FString::Printf(TEXT("aoa.g%d.arma"), G)));
	OutIds.Add(FName(*FString::Printf(TEXT("aoa.g%d.armadura"), G)));
	OutIds.Add(FName(*FString::Printf(TEXT("aoa.g%d.acessorio"), G)));
}

FString UAoaBalanceLibrary::DescribeBalance()
{
	return FString::Printf(TEXT("AoA 1-400: 10 faixas de 40 niveis; XP_next(L)=round(100*L^2*(1+L/100)); total 1->400=%lld; F1 HP x1.0 ate F10 HP x%.2f (chefe x%.0f); 28 abates/nivel; chefe 12x, elite 4x; ouro 8x/150x nivel; jogador Lv1 HP%d ATQ%d DEF%d -> Lv400 HP%d ATQ%d DEF%d; catalogo G1-G10 (30 pecas)"),
		TotalXPForLevel(AoAMaxLevel), GAoaBalHP[9], GAoaBalBossHP[9],
		PlayerMaxHPForLevel(1), PlayerAttackForLevel(1), PlayerDefenseForLevel(1),
		PlayerMaxHPForLevel(400), PlayerAttackForLevel(400), PlayerDefenseForLevel(400));
}
