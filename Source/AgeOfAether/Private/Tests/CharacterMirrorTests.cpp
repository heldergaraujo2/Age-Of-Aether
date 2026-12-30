#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Network/AoaGameServerSubsystem.h"
#include "Network/AoaDataServerSubsystem.h"
#include "Network/AoaCharacterMirror.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCharacterMirrorTest, "AgeOfAether.Network.CharacterMirror",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAoaCharacterMirrorTest::RunTest(const FString&)
{
	// Somente estruturas em memoria. Nao abrir conexoes nem criar saves na maquina do jogador.
	UAoaGameServerSubsystem::FAccountRecord GS;
	UAoaGameServerSubsystem::FCharRecord From;
	GS.Account = TEXT("test");
	GS.ExtWarehouse = 1;
	From.Name = TEXT("TestHero");
	From.Level = 5;
	From.Class = 16;
	From.Map = 3;
	From.X = 8;
	From.Y = 9;
	From.Zen = 0;
	From.PKLevel = 3;
	From.ExtInventory = 2;
	UAoaDataServerSubsystem::FDataAccount DS;
	UAoaDataServerSubsystem::FDataCharacter To;
	To.Experience = 7777;
	To.LevelUpPoint = 3;
	To.Strength = 10;
	To.Mana = 38;
	To.MaxLife = 100;
	To.Shield = 22;
	To.Dir = 6;
	To.FruitAdd = 9;
	To.Money = 250;
	To.Inventory[19] = 42;
	To.Quest[0] = 1;
	To.Skill[179] = 2;
	To.Effect[415] = 3;

	TArray<uint8> Packet = UAoaGameServerSubsystem::BuildCharacterMirror(GS, From);
	if (!TestTrue(TEXT("espelho identificado"), AoaCharacterMirror::IsValidPacket(Packet.GetData(), Packet.Num()))) { return false; }
	TestFalse(TEXT("pacote truncado"), AoaCharacterMirror::IsValidPacket(Packet.GetData(), Packet.Num() - 1));
	UAoaDataServerSubsystem::ApplyCharacterFields(DS, To, Packet.GetData(), true, true);
	TestTrue(TEXT("XP e pontos preservados"), To.Experience == 7777 && To.LevelUpPoint == 3);
	TestTrue(TEXT("atributos e vitais preservados"), To.Strength == 10 && To.Mana == 38 && To.MaxLife == 100 && To.Shield == 22);
	TestTrue(TEXT("direcao e frutas preservadas"), To.Dir == 6 && To.FruitAdd == 9);
	TestTrue(TEXT("habilidades, efeitos e quest preservados"), To.Skill[179] == 2 && To.Effect[415] == 3 && To.Quest[0] == 1);
	TestTrue(TEXT("inventario ausente preservado"), To.Inventory[19] == 42);
	TestTrue(TEXT("Zen zero explicito e nivel"), To.Money == 0 && To.Level == 5 && To.Class == 16);
	TestTrue(TEXT("posicao e PK atualizados"), To.Map == 3 && To.X == 8 && To.Y == 9 && To.PKLevel == 3);
	TestTrue(TEXT("expansoes atualizadas"), To.ExtInventory == 2 && DS.ExtWarehouse == 1);

	From.EnsureInventory();
	From.Inventory.Last() = 7;
	From.Zen = 2000000000;
	Packet = UAoaGameServerSubsystem::BuildCharacterMirror(GS, From);
	UAoaDataServerSubsystem::ApplyCharacterFields(DS, To, Packet.GetData(), true, true);
	TestTrue(TEXT("inventario enviado substitui os bytes antigos"), To.Inventory == From.Inventory);
	TestTrue(TEXT("segundo envio preserva XP e atualiza Zen"), To.Experience == 7777 && To.Money == 2000000000);

	Packet[3] = 0x30;
	TestFalse(TEXT("save completo nao e espelho"), AoaCharacterMirror::IsValidPacket(Packet.GetData(), Packet.Num()));
	UAoaDataServerSubsystem::ApplyCharacterFields(DS, To, Packet.GetData(), true, false);
	TestTrue(TEXT("save completo aceita zeros explicitos"), To.Experience == 0 && To.Skill[179] == 0 && To.Effect[415] == 0);
	return true;
}
#endif
