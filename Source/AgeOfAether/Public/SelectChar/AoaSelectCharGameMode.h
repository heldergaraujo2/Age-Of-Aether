#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AoaSelectCharGameMode.generated.h"

/**
 * GameMode for the dedicated frontend level L_SelectChar_Astrarium.
 * No pawn, no combat HUD and no world gameplay; the single owner of the stage is
 * AAoaSelectCharPlayerController. Combat maps keep using AAoaGameMode unchanged.
 */
UCLASS()
class AAoaSelectCharGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AAoaSelectCharGameMode();
};
