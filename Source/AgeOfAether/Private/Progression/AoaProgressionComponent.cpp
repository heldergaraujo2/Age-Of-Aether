#include "Progression/AoaProgressionComponent.h"
#include "Progression/AoaBalanceLibrary.h"

UAoaProgressionComponent::UAoaProgressionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UAoaProgressionComponent::EffectiveLevelCap() const
{
	if (!bUseAoA400) { return FMath::Max(1, MaxLevel); }
	// 50 e o padrao legado do componente. Uma unica regra para custo, ganho e restauracao.
	return MaxLevel <= 50 ? UAoaBalanceLibrary::AoAMaxLevel : FMath::Min(MaxLevel, UAoaBalanceLibrary::AoAMaxLevel);
}

int32 UAoaProgressionComponent::GetXPForLevel(int32 InLevel) const
{
	const int32 EffectiveMax = EffectiveLevelCap();
	if (bUseAoA400)
	{
		// No teto (400) nao ha proximo nivel: XP para avancar = 0.
		if (InLevel >= EffectiveMax) { return 0; }
		const int32 SafeLevel = FMath::Clamp(InLevel, 1, UAoaBalanceLibrary::AoAMaxLevel);
		return FMath::Max(1, UAoaBalanceLibrary::PlayerXPForLevel(SafeLevel));
	}
	const int32 SafeLevel = FMath::Clamp(InLevel, 1, EffectiveMax);
	const double Value = static_cast<double>(BaseXPToNext) * (1.0 + static_cast<double>(SafeLevel - 1) * static_cast<double>(XPPerLevelGrowth));
	return FMath::Max(1, FMath::RoundToInt(Value));
}

int32 UAoaProgressionComponent::AddXP(int32 Amount)
{
	if (Amount <= 0) { return 0; }
	TotalXP = FMath::Min<int64>(MaxStoredXP, TotalXP + Amount);
	int64 Remaining = static_cast<int64>(XPInLevel) + Amount;
	int32 LevelsGained = 0;
	const int32 EffectiveMax = EffectiveLevelCap();
	while (Level < EffectiveMax)
	{
		const int32 Cost = GetXPToNext();
		if (Cost <= 0 || Remaining < Cost) { break; }
		Remaining -= Cost;
		++Level;
		++LevelsGained;
		XPInLevel = static_cast<int32>(FMath::Min<int64>(Remaining, MAX_int32));
		if (bUseAoA400 && Level >= EffectiveMax) { XPInLevel = 0; }
		OnLevelUp.Broadcast(Level);
	}
	XPInLevel = (bUseAoA400 && Level >= EffectiveMax) ? 0 : static_cast<int32>(FMath::Min<int64>(Remaining, MAX_int32));
	OnXPChanged.Broadcast(XPInLevel, GetXPToNext());
	return LevelsGained;
}

void UAoaProgressionComponent::ResetProgression()
{
	Level = 1;
	XPInLevel = 0;
	TotalXP = 0;
	OnXPChanged.Broadcast(XPInLevel, GetXPToNext());
}

void UAoaProgressionComponent::RestoreProgress(int32 InLevel, int32 InXPInLevel, int64 InTotalXP)
{
	const int32 EffectiveMax = EffectiveLevelCap();
	Level = FMath::Clamp(InLevel, 1, FMath::Max(1, EffectiveMax));
	XPInLevel = (bUseAoA400 && Level >= EffectiveMax) ? 0 : FMath::Max(0, InXPInLevel);
	TotalXP = FMath::Clamp<int64>(InTotalXP, 0, MaxStoredXP);
	OnXPChanged.Broadcast(XPInLevel, GetXPToNext());
}
