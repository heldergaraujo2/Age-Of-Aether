#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "Loot/AoaLootEntity.h"

namespace AoaCombatVisibility
{
	// O proxy de clique do loot bloqueia Visibility. O item nao deve servir de cobertura.
	inline bool IsBlocked(UWorld& World, const FVector& Start, const FVector& End,
		const AActor* Attacker, const AActor* Target, FHitResult& Hit)
	{
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaCombatVisibility), false, Attacker);
		Params.AddIgnoredActor(Target);
		while (World.LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params))
		{
			AAoaLootEntity* Loot = Cast<AAoaLootEntity>(Hit.GetActor());
			if (!Loot) { return true; }
			Params.AddIgnoredActor(Loot);
		}
		return false;
	}
}
