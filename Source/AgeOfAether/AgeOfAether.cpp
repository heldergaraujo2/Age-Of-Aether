#include "AgeOfAether.h"

IMPLEMENT_PRIMARY_GAME_MODULE(FAgeOfAetherModule, AgeOfAether, "AgeOfAether");

void FAgeOfAetherModule::StartupModule()
{
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether: modulo runtime iniciado"));
}

void FAgeOfAetherModule::ShutdownModule()
{
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether: modulo runtime encerrado"));
}
