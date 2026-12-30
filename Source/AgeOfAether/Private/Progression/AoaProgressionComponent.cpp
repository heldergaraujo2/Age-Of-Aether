#include "Progression/AoaProgressionComponent.h"
#include "Progression/AoaBalanceLibrary.h"

UAoaProgressionComponent::UAoaProgressionComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

int32 UAoaProgressionComponent::GetXPForLevel(int32 InLevel) const
{
	const int32 EffectiveMax = (bUseAoA400 && MaxLevel <= 50) ? UAoaBalanceLibrary::AoAMaxLevel : FMath::Max(1, MaxLevel);
	if (bUseAoA400)
	{
		// No teto (400) nao ha proximo nivel: XP para avancar = 0.
		const int32 EffCap = FMath::Max(1, MaxLevel);
		if (InLevel >= EffCap) { return 0; }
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
	TotalXP += Amount;
	XPInLevel += Amount;
	int32 LevelsGained = 0;
	const int32 EffectiveMax = (bUseAoA400 && MaxLevel <= 50) ? UAoaBalanceLibrary::AoAMaxLevel : FMath::Max(1, MaxLevel);
	while (Level < EffectiveMax && XPInLevel >= GetXPToNext())
	{
		XPInLevel -= GetXPToNext();
		++Level;
		++LevelsGained;
		OnLevelUp.Broadcast(Level);
	}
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

void UAoaProgressionComponent::RestoreProgress(int32 InLevel, int32 InXPInLevel, int32 InTotalXP)
{
	const int32 EffectiveMax = (bUseAoA400 && MaxLevel <= 50) ? UAoaBalanceLibrary::AoAMaxLevel : FMath::Max(1, MaxLevel);
	Level = FMath::Clamp(InLevel, 1, FMath::Max(1, EffectiveMax));
	XPInLevel = FMath::Max(0, InXPInLevel);
	TotalXP = FMath::Max(0, InTotalXP);
	OnXPChanged.Broadcast(XPInLevel, GetXPToNext());
}
