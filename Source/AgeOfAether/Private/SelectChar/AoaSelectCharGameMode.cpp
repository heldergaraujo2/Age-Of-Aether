#include "SelectChar/AoaSelectCharGameMode.h"
#include "SelectChar/AoaSelectCharPlayerController.h"

AAoaSelectCharGameMode::AAoaSelectCharGameMode()
{
	DefaultPawnClass = nullptr;
	HUDClass = AAstrariumHUD::StaticClass();
	PlayerControllerClass = AAoaSelectCharPlayerController::StaticClass();
	bStartPlayersAsSpectators = false;
}
