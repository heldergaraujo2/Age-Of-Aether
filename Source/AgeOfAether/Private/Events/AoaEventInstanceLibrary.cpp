#include "Events/AoaEventInstanceLibrary.h"

const TArray<FAoaEventTemplateDef>& UAoaEventInstanceLibrary::GetTemplates()
{
	static const TArray<FAoaEventTemplateDef> Templates = [] {
		TArray<FAoaEventTemplateDef> T;
		{ FAoaEventTemplateDef D; D.TemplateId = TEXT("DS"); D.DisplayName = TEXT("Devil Square"); D.Family = EAoaEventFamily::DevilSquare; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DS"); D.Description = TEXT("Arena demoniaca fechada"); T.Add(D); }
		{ FAoaEventTemplateDef D; D.TemplateId = TEXT("BC"); D.DisplayName = TEXT("Blood Castle"); D.Family = EAoaEventFamily::BloodCastle; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Description = TEXT("Castelo/cripta de sangue"); T.Add(D); }
		{ FAoaEventTemplateDef D; D.TemplateId = TEXT("CC"); D.DisplayName = TEXT("Chaos Castle"); D.Family = EAoaEventFamily::ChaosCastle; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Description = TEXT("Torre do caos"); T.Add(D); }
		{ FAoaEventTemplateDef D; D.TemplateId = TEXT("Kalima"); D.DisplayName = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Description = TEXT("Labirinto de outro mundo"); T.Add(D); }
		{ FAoaEventTemplateDef D; D.TemplateId = TEXT("IT"); D.DisplayName = TEXT("Illusion Temple"); D.Family = EAoaEventFamily::IllusionTemple; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IT"); D.Description = TEXT("Templo das ilusoes"); T.Add(D); }
		{ FAoaEventTemplateDef D; D.TemplateId = TEXT("DG"); D.DisplayName = TEXT("Double Goer"); D.Family = EAoaEventFamily::DoubleGoer; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DG"); D.Description = TEXT("Instancia espelhada"); T.Add(D); }
		{ FAoaEventTemplateDef D; D.TemplateId = TEXT("IG"); D.DisplayName = TEXT("Imperial Guardian"); D.Family = EAoaEventFamily::ImperialGuardian; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IG"); D.Description = TEXT("Fortaleza instanciada"); T.Add(D); }
		return T;
	}();
	return Templates;
}

const TArray<FAoaEventInstanceDef>& UAoaEventInstanceLibrary::GetInstances()
{
	static const TArray<FAoaEventInstanceDef> Instances = [] {
		TArray<FAoaEventInstanceDef> I;
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.ds.1_4"); D.TemplateId = TEXT("DS"); D.Family = EAoaEventFamily::DevilSquare; D.DisplayName = TEXT("Devil Square 1-4 (mapa 9)"); D.OriginalId = TEXT("E03"); D.OriginalMapId = 9; D.MinLevel = 45; D.MaxLevel = 200; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DS"); D.Biome = TEXT("Arena demoniaca fechada"); D.RewardNote = TEXT("Tabela DevilSquare.dat escalada por faixa; XP/Zen crescentes"); D.AccessNote = TEXT("Convite/olho do diabo; instncia World10"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.ds.5_7"); D.TemplateId = TEXT("DS"); D.Family = EAoaEventFamily::DevilSquare; D.DisplayName = TEXT("Devil Square 5-7 (mapa 32)"); D.OriginalId = TEXT("E04"); D.OriginalMapId = 32; D.MinLevel = 205; D.MaxLevel = 400; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DS"); D.Biome = TEXT("Arena demoniaca fechada"); D.RewardNote = TEXT("Tabela DevilSquare.dat escalada; XP/Zen de topo"); D.AccessNote = TEXT("Convite/olho do diabo; instncia sem World33"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.1"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 1"); D.OriginalId = TEXT("E05"); D.OriginalMapId = 11; D.MinLevel = 50; D.MaxLevel = 80; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Exp/Zen da tabela BloodCastle.dat (nvel 0) reescalados"); D.AccessNote = TEXT("Convite de BC; instncia World12"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.2"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 2"); D.OriginalId = TEXT("E06"); D.OriginalMapId = 12; D.MinLevel = 85; D.MaxLevel = 115; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Tabela BloodCastle.dat (nvel 1)"); D.AccessNote = TEXT("Convite de BC; instncia sem World13"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.3"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 3"); D.OriginalId = TEXT("E07"); D.OriginalMapId = 13; D.MinLevel = 120; D.MaxLevel = 150; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Tabela BloodCastle.dat (nvel 2)"); D.AccessNote = TEXT("Convite de BC; instncia sem World14"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.4"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 4"); D.OriginalId = TEXT("E08"); D.OriginalMapId = 14; D.MinLevel = 155; D.MaxLevel = 185; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Tabela BloodCastle.dat (nvel 3)"); D.AccessNote = TEXT("Convite de BC; instncia sem World15"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.5"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 5"); D.OriginalId = TEXT("E09"); D.OriginalMapId = 15; D.MinLevel = 190; D.MaxLevel = 220; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Tabela BloodCastle.dat (nvel 4)"); D.AccessNote = TEXT("Convite de BC; instncia sem World16"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.6"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 6"); D.OriginalId = TEXT("E10"); D.OriginalMapId = 16; D.MinLevel = 225; D.MaxLevel = 260; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Tabela BloodCastle.dat (nvel 5)"); D.AccessNote = TEXT("Convite de BC; instncia sem World17"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.7"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 7"); D.OriginalId = TEXT("E11"); D.OriginalMapId = 17; D.MinLevel = 270; D.MaxLevel = 310; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Tabela BloodCastle.dat (nvel 6)"); D.AccessNote = TEXT("Convite de BC; instncia sem World18"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.bc.8"); D.TemplateId = TEXT("BC"); D.Family = EAoaEventFamily::BloodCastle; D.DisplayName = TEXT("Blood Castle 8 (Master)"); D.OriginalId = TEXT("E12"); D.OriginalMapId = 52; D.MinLevel = 320; D.MaxLevel = 400; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_BC"); D.Biome = TEXT("Castelo/cripta de sangue"); D.RewardNote = TEXT("Tabela BloodCastle.dat (nvel 7) + loot master"); D.AccessNote = TEXT("Convite de BC; instncia sem World53"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.cc.1"); D.TemplateId = TEXT("CC"); D.Family = EAoaEventFamily::ChaosCastle; D.DisplayName = TEXT("Chaos Castle 1"); D.OriginalId = TEXT("E13"); D.OriginalMapId = 18; D.MinLevel = 45; D.MaxLevel = 80; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Biome = TEXT("Torre do caos"); D.RewardNote = TEXT("Tabela ChaosCastle.dat (nvel 0) reescalada"); D.AccessNote = TEXT("Bilhete/inscrio; instncia World19"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.cc.2"); D.TemplateId = TEXT("CC"); D.Family = EAoaEventFamily::ChaosCastle; D.DisplayName = TEXT("Chaos Castle 2"); D.OriginalId = TEXT("E14"); D.OriginalMapId = 19; D.MinLevel = 85; D.MaxLevel = 120; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Biome = TEXT("Torre do caos"); D.RewardNote = TEXT("Tabela ChaosCastle.dat (nvel 1)"); D.AccessNote = TEXT("Bilhete/inscrio; instncia sem World20"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.cc.3"); D.TemplateId = TEXT("CC"); D.Family = EAoaEventFamily::ChaosCastle; D.DisplayName = TEXT("Chaos Castle 3"); D.OriginalId = TEXT("E15"); D.OriginalMapId = 20; D.MinLevel = 125; D.MaxLevel = 160; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Biome = TEXT("Torre do caos"); D.RewardNote = TEXT("Tabela ChaosCastle.dat (nvel 2)"); D.AccessNote = TEXT("Bilhete/inscrio; instncia sem World21"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.cc.4"); D.TemplateId = TEXT("CC"); D.Family = EAoaEventFamily::ChaosCastle; D.DisplayName = TEXT("Chaos Castle 4"); D.OriginalId = TEXT("E16"); D.OriginalMapId = 21; D.MinLevel = 165; D.MaxLevel = 200; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Biome = TEXT("Torre do caos"); D.RewardNote = TEXT("Tabela ChaosCastle.dat (nvel 3)"); D.AccessNote = TEXT("Bilhete/inscrio; instncia sem World22"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.cc.5"); D.TemplateId = TEXT("CC"); D.Family = EAoaEventFamily::ChaosCastle; D.DisplayName = TEXT("Chaos Castle 5"); D.OriginalId = TEXT("E17"); D.OriginalMapId = 22; D.MinLevel = 205; D.MaxLevel = 245; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Biome = TEXT("Torre do caos"); D.RewardNote = TEXT("Tabela ChaosCastle.dat (nvel 4)"); D.AccessNote = TEXT("Bilhete/inscrio; instncia sem World23"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.cc.6"); D.TemplateId = TEXT("CC"); D.Family = EAoaEventFamily::ChaosCastle; D.DisplayName = TEXT("Chaos Castle 6"); D.OriginalId = TEXT("E18"); D.OriginalMapId = 23; D.MinLevel = 250; D.MaxLevel = 300; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Biome = TEXT("Torre do caos"); D.RewardNote = TEXT("Tabela ChaosCastle.dat (nvel 5)"); D.AccessNote = TEXT("Bilhete/inscrio; instncia sem World24"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.cc.7"); D.TemplateId = TEXT("CC"); D.Family = EAoaEventFamily::ChaosCastle; D.DisplayName = TEXT("Chaos Castle 7"); D.OriginalId = TEXT("E19"); D.OriginalMapId = 53; D.MinLevel = 330; D.MaxLevel = 400; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_CC"); D.Biome = TEXT("Torre do caos"); D.RewardNote = TEXT("Tabela ChaosCastle.dat (nvel 6) + recompensa master"); D.AccessNote = TEXT("Bilhete/inscrio; instncia sem World54"); D.UnlockKey = TEXT("quest.castle_siege_ownership"); I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.kalima.1"); D.TemplateId = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.DisplayName = TEXT("Kalima 1"); D.OriginalId = TEXT("E20"); D.OriginalMapId = 24; D.MinLevel = 50; D.MaxLevel = 80; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Biome = TEXT("Labirinto de outro mundo"); D.RewardNote = TEXT("Chefe Illusion of Kundun (faixa 1); loot de joias"); D.AccessNote = TEXT("Convite de Kalima; instncia World25"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.kalima.2"); D.TemplateId = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.DisplayName = TEXT("Kalima 2"); D.OriginalId = TEXT("E21"); D.OriginalMapId = 25; D.MinLevel = 85; D.MaxLevel = 115; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Biome = TEXT("Labirinto de outro mundo"); D.RewardNote = TEXT("Chefe Illusion of Kundun (faixa 2)"); D.AccessNote = TEXT("Convite de Kalima; instncia sem World26"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.kalima.3"); D.TemplateId = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.DisplayName = TEXT("Kalima 3"); D.OriginalId = TEXT("E22"); D.OriginalMapId = 26; D.MinLevel = 120; D.MaxLevel = 150; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Biome = TEXT("Labirinto de outro mundo"); D.RewardNote = TEXT("Chefe Illusion of Kundun (faixa 3)"); D.AccessNote = TEXT("Convite de Kalima; instncia sem World27"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.kalima.4"); D.TemplateId = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.DisplayName = TEXT("Kalima 4"); D.OriginalId = TEXT("E23"); D.OriginalMapId = 27; D.MinLevel = 155; D.MaxLevel = 190; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Biome = TEXT("Labirinto de outro mundo"); D.RewardNote = TEXT("Chefe Illusion of Kundun (faixa 4)"); D.AccessNote = TEXT("Convite de Kalima; instncia sem World28"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.kalima.5"); D.TemplateId = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.DisplayName = TEXT("Kalima 5"); D.OriginalId = TEXT("E24"); D.OriginalMapId = 28; D.MinLevel = 195; D.MaxLevel = 235; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Biome = TEXT("Labirinto de outro mundo"); D.RewardNote = TEXT("Chefe Illusion of Kundun (faixa 5)"); D.AccessNote = TEXT("Convite de Kalima; instncia sem World29"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.kalima.6"); D.TemplateId = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.DisplayName = TEXT("Kalima 6"); D.OriginalId = TEXT("E25"); D.OriginalMapId = 29; D.MinLevel = 240; D.MaxLevel = 290; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Biome = TEXT("Labirinto de outro mundo"); D.RewardNote = TEXT("Chefe Illusion of Kundun (faixa 6)"); D.AccessNote = TEXT("Convite de Kalima; instncia sem World30"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.kalima.7"); D.TemplateId = TEXT("Kalima"); D.Family = EAoaEventFamily::Kalima; D.DisplayName = TEXT("Kalima 7"); D.OriginalId = TEXT("E26"); D.OriginalMapId = 36; D.MinLevel = 320; D.MaxLevel = 400; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_Kalima"); D.Biome = TEXT("Labirinto de outro mundo"); D.RewardNote = TEXT("Chefe Kundun (faixa 7/master)"); D.AccessNote = TEXT("Convite de Kalima; instncia sem World37"); D.UnlockKey = TEXT("quest.kanturu_core_portal"); I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.it.1"); D.TemplateId = TEXT("IT"); D.Family = EAoaEventFamily::IllusionTemple; D.DisplayName = TEXT("Illusion Temple 1"); D.OriginalId = TEXT("E27"); D.OriginalMapId = 45; D.MinLevel = 85; D.MaxLevel = 115; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IT"); D.Biome = TEXT("Templo das ilusoes"); D.RewardNote = TEXT("Tabela IllusionTemple.dat (nvel 0) reescalada"); D.AccessNote = TEXT("Inscrio/evento; instncia sem World46"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.it.2"); D.TemplateId = TEXT("IT"); D.Family = EAoaEventFamily::IllusionTemple; D.DisplayName = TEXT("Illusion Temple 2"); D.OriginalId = TEXT("E28"); D.OriginalMapId = 46; D.MinLevel = 120; D.MaxLevel = 150; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IT"); D.Biome = TEXT("Templo das ilusoes"); D.RewardNote = TEXT("Tabela IllusionTemple.dat (nvel 1)"); D.AccessNote = TEXT("Inscrio/evento; instncia World47"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.it.3"); D.TemplateId = TEXT("IT"); D.Family = EAoaEventFamily::IllusionTemple; D.DisplayName = TEXT("Illusion Temple 3"); D.OriginalId = TEXT("E29"); D.OriginalMapId = 47; D.MinLevel = 155; D.MaxLevel = 185; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IT"); D.Biome = TEXT("Templo das ilusoes"); D.RewardNote = TEXT("Tabela IllusionTemple.dat (nvel 2)"); D.AccessNote = TEXT("Inscrio/evento; instncia sem World48"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.it.4"); D.TemplateId = TEXT("IT"); D.Family = EAoaEventFamily::IllusionTemple; D.DisplayName = TEXT("Illusion Temple 4"); D.OriginalId = TEXT("E30"); D.OriginalMapId = 48; D.MinLevel = 190; D.MaxLevel = 220; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IT"); D.Biome = TEXT("Templo das ilusoes"); D.RewardNote = TEXT("Tabela IllusionTemple.dat (nvel 3)"); D.AccessNote = TEXT("Inscrio/evento; instncia sem World49"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.it.5"); D.TemplateId = TEXT("IT"); D.Family = EAoaEventFamily::IllusionTemple; D.DisplayName = TEXT("Illusion Temple 5"); D.OriginalId = TEXT("E31"); D.OriginalMapId = 49; D.MinLevel = 225; D.MaxLevel = 270; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IT"); D.Biome = TEXT("Templo das ilusoes"); D.RewardNote = TEXT("Tabela IllusionTemple.dat (nvel 4)"); D.AccessNote = TEXT("Inscrio/evento; instncia sem World50"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.it.6"); D.TemplateId = TEXT("IT"); D.Family = EAoaEventFamily::IllusionTemple; D.DisplayName = TEXT("Illusion Temple 6"); D.OriginalId = TEXT("E32"); D.OriginalMapId = 50; D.MinLevel = 320; D.MaxLevel = 400; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IT"); D.Biome = TEXT("Templo das ilusoes"); D.RewardNote = TEXT("Tabela IllusionTemple.dat (nvel 5) + recompensa master"); D.AccessNote = TEXT("Inscrio/evento; instncia sem World51"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.dg.1"); D.TemplateId = TEXT("DG"); D.Family = EAoaEventFamily::DoubleGoer; D.DisplayName = TEXT("Double Goer 1"); D.OriginalId = TEXT("E33"); D.OriginalMapId = 65; D.MinLevel = 60; D.MaxLevel = 120; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DG"); D.Biome = TEXT("Instancia espelhada"); D.RewardNote = TEXT("Escalonamento DoubleGoer.dat adaptado a 4 faixas (60-400)"); D.AccessNote = TEXT("Evento/NPC (World66)"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.dg.2"); D.TemplateId = TEXT("DG"); D.Family = EAoaEventFamily::DoubleGoer; D.DisplayName = TEXT("Double Goer 2"); D.OriginalId = TEXT("E34"); D.OriginalMapId = 66; D.MinLevel = 121; D.MaxLevel = 200; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DG"); D.Biome = TEXT("Instancia espelhada"); D.RewardNote = TEXT("Escalonamento DoubleGoer.dat (faixa 2)"); D.AccessNote = TEXT("Evento/NPC (World67)"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.dg.3"); D.TemplateId = TEXT("DG"); D.Family = EAoaEventFamily::DoubleGoer; D.DisplayName = TEXT("Double Goer 3"); D.OriginalId = TEXT("E35"); D.OriginalMapId = 67; D.MinLevel = 201; D.MaxLevel = 300; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DG"); D.Biome = TEXT("Instancia espelhada"); D.RewardNote = TEXT("Escalonamento DoubleGoer.dat (faixa 3)"); D.AccessNote = TEXT("Evento/NPC (World68)"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.dg.4"); D.TemplateId = TEXT("DG"); D.Family = EAoaEventFamily::DoubleGoer; D.DisplayName = TEXT("Double Goer 4"); D.OriginalId = TEXT("E36"); D.OriginalMapId = 68; D.MinLevel = 301; D.MaxLevel = 400; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_DG"); D.Biome = TEXT("Instancia espelhada"); D.RewardNote = TEXT("Escalonamento DoubleGoer.dat (faixa 4/master)"); D.AccessNote = TEXT("Evento/NPC (World69)"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.ig.1"); D.TemplateId = TEXT("IG"); D.Family = EAoaEventFamily::ImperialGuardian; D.DisplayName = TEXT("Imperial Guardian 1"); D.OriginalId = TEXT("E37"); D.OriginalMapId = 69; D.MinLevel = 60; D.MaxLevel = 120; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IG"); D.Biome = TEXT("Fortaleza instanciada"); D.RewardNote = TEXT("Escalonamento ImperialGuardian.dat em 4 faixas (60-400)"); D.AccessNote = TEXT("Evento/NPC (World70)"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.ig.2"); D.TemplateId = TEXT("IG"); D.Family = EAoaEventFamily::ImperialGuardian; D.DisplayName = TEXT("Imperial Guardian 2"); D.OriginalId = TEXT("E38"); D.OriginalMapId = 70; D.MinLevel = 121; D.MaxLevel = 200; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IG"); D.Biome = TEXT("Fortaleza instanciada"); D.RewardNote = TEXT("Escalonamento ImperialGuardian.dat (faixa 2)"); D.AccessNote = TEXT("Evento/NPC (World71)"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.ig.3"); D.TemplateId = TEXT("IG"); D.Family = EAoaEventFamily::ImperialGuardian; D.DisplayName = TEXT("Imperial Guardian 3"); D.OriginalId = TEXT("E39"); D.OriginalMapId = 71; D.MinLevel = 201; D.MaxLevel = 300; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IG"); D.Biome = TEXT("Fortaleza instanciada"); D.RewardNote = TEXT("Escalonamento ImperialGuardian.dat (faixa 3)"); D.AccessNote = TEXT("Evento/NPC (World72)"); D.UnlockKey = NAME_None; I.Add(D); }
		{ FAoaEventInstanceDef D; D.InstanceId = TEXT("evt.ig.4"); D.TemplateId = TEXT("IG"); D.Family = EAoaEventFamily::ImperialGuardian; D.DisplayName = TEXT("Imperial Guardian 4"); D.OriginalId = TEXT("E40"); D.OriginalMapId = 72; D.MinLevel = 301; D.MaxLevel = 400; D.MapPath = TEXT("/Game/AgeOfAether/Events/L_AoA_Event_IG"); D.Biome = TEXT("Fortaleza instanciada"); D.RewardNote = TEXT("Escalonamento ImperialGuardian.dat (faixa 4/master)"); D.AccessNote = TEXT("Evento/NPC (World73)"); D.UnlockKey = TEXT("quest.refuge_gate"); I.Add(D); }
		return I;
	}();
	return Instances;
}

int32 UAoaEventInstanceLibrary::GetTemplateCount() { return GetTemplates().Num(); }
int32 UAoaEventInstanceLibrary::GetInstanceCount() { return GetInstances().Num(); }

const FAoaEventTemplateDef* UAoaEventInstanceLibrary::FindTemplate(FName TemplateId)
{
	for (const FAoaEventTemplateDef& D : GetTemplates()) { if (D.TemplateId == TemplateId) { return &D; } }
	return nullptr;
}

const FAoaEventInstanceDef* UAoaEventInstanceLibrary::FindInstance(FName InstanceId)
{
	for (const FAoaEventInstanceDef& D : GetInstances()) { if (D.InstanceId == InstanceId) { return &D; } }
	return nullptr;
}

TArray<FAoaEventInstanceDef> UAoaEventInstanceLibrary::GetInstancesForLevel(int32 Level)
{
	TArray<FAoaEventInstanceDef> Out;
	for (const FAoaEventInstanceDef& D : GetInstances()) { if (Level >= D.MinLevel && Level <= D.MaxLevel) { Out.Add(D); } }
	return Out;
}

FString UAoaEventInstanceLibrary::TemplateMapPath(EAoaEventFamily Family)
{
	for (const FAoaEventTemplateDef& D : GetTemplates()) { if (D.Family == Family) { return D.MapPath; } }
	return FString();
}

FName UAoaEventInstanceLibrary::UnlockKeyForInstance(FName InstanceId)
{
	const FAoaEventInstanceDef* D = FindInstance(InstanceId);
	return D ? D->UnlockKey : NAME_None;
}

FString UAoaEventInstanceLibrary::DescribeCatalog()
{
	return FString::Printf(TEXT("Instancias de evento AoA: %d templates (DS, BC, CC, Kalima, IT, DG, IG) para %d instancias (E03..E40); chaves de gate: kalima7=%s ig4=%s cc7=%s"), GetTemplateCount(), GetInstanceCount(), *UnlockKeyForInstance(TEXT("evt.kalima.7")).ToString(), *UnlockKeyForInstance(TEXT("evt.ig.4")).ToString(), *UnlockKeyForInstance(TEXT("evt.cc.7")).ToString());
}

FAoaEventEncounterPlan UAoaEventInstanceLibrary::BuildEncounterPlan(FName InstanceId)
{
	FAoaEventEncounterPlan Plan;
	const FAoaEventInstanceDef* Inst = FindInstance(InstanceId);
	if (!Inst) { return Plan; }
	Plan.InstanceId = Inst->InstanceId;
	Plan.TemplateId = Inst->TemplateId;
	const int32 MidLevel = FMath::Clamp((Inst->MinLevel + Inst->MaxLevel) / 2, 1, 400);
	auto AddSpawn = [&Plan](float X, float Y, bool bBoss, int32 MaxAlive, int32 LevelBonus, float Respawn)
	{
		FAoaEventEncounterSpawnSpec S;
		S.Offset = FVector2D(X, Y); S.bBoss = bBoss; S.MaxAlive = MaxAlive; S.LevelBonus = LevelBonus; S.RespawnSeconds = Respawn;
		Plan.Spawners.Add(S);
		if (bBoss) { ++Plan.BossSpawners; } else { ++Plan.NormalSpawners; }
	};
	const FString Tpl = Inst->TemplateId.ToString();
	if (Tpl == TEXT("DS"))
	{
		// Devil Square: arena aberta com 4 spawners nos cantos + chefe ao sul.
		Plan.Pattern = TEXT("DS:4cantos+1chefe");
		Plan.BossTitle = TEXT("Senhor de Devil Square");
		Plan.NormalMonsterAsset = MidLevel <= 80 ? TEXT("DA_Hound") : (MidLevel <= 220 ? TEXT("DA_HellSpider") : TEXT("DA_Giant"));
		AddSpawn(-3000.f, -2000.f, false, 2, 0, 12.f); AddSpawn(3000.f, -2000.f, false, 2, 0, 12.f);
		AddSpawn(-3000.f, 2000.f, false, 2, 0, 12.f); AddSpawn(3000.f, 2000.f, false, 2, 0, 12.f);
		AddSpawn(0.f, -3700.f, true, 1, 5, 60.f);
	}
	else if (Tpl == TEXT("BC"))
	{
		// Blood Castle: 2 guardas de elite (HellSpider) + Rei mais forte (+10 niveis).
		Plan.Pattern = TEXT("BC:2elite+1rei");
		Plan.BossTitle = TEXT("Rei do Castelo de Sangue");
		Plan.NormalMonsterAsset = MidLevel <= 220 ? TEXT("DA_HellSpider") : TEXT("DA_Giant");
		AddSpawn(-2300.f, 0.f, false, 3, 2, 12.f); AddSpawn(2300.f, 0.f, false, 3, 2, 12.f);
		AddSpawn(0.f, 3100.f, true, 1, 10, 60.f);
	}
	else if (Tpl == TEXT("CC"))
	{
		// Chaos Castle: 4 spawners em cruz + chefe ao sul (sem spawner no centro/PlayerStart).
		Plan.Pattern = TEXT("CC:cruz4+1chefe");
		Plan.BossTitle = TEXT("Guardiao do Caos");
		Plan.NormalMonsterAsset = MidLevel <= 120 ? TEXT("DA_Hound") : (MidLevel <= 260 ? TEXT("DA_HellSpider") : TEXT("DA_Giant"));
		AddSpawn(-3000.f, 0.f, false, 2, 0, 12.f); AddSpawn(3000.f, 0.f, false, 2, 0, 12.f);
		AddSpawn(0.f, 2800.f, false, 2, 0, 12.f); AddSpawn(0.f, -2000.f, false, 2, 0, 12.f);
		AddSpawn(0.f, -4200.f, true, 1, 5, 60.f);
	}
	else if (Tpl == TEXT("IT"))
	{
		// Illusion Temple: par espelhado de guardas + guardiao (+8 niveis).
		Plan.Pattern = TEXT("IT:par_espelhado+1guardiao");
		Plan.BossTitle = TEXT("Guardiao do Templo das Ilusoes");
		Plan.NormalMonsterAsset = MidLevel <= 220 ? TEXT("DA_HellSpider") : TEXT("DA_Giant");
		AddSpawn(-2600.f, -2000.f, false, 3, 1, 12.f); AddSpawn(2600.f, 2000.f, false, 3, 1, 12.f);
		AddSpawn(0.f, -3500.f, true, 1, 8, 60.f);
	}
	else if (Tpl == TEXT("DG"))
	{
		// Double Goer: 4 spawners espelhados em X + chefe.
		Plan.Pattern = TEXT("DG:espelho_x4+1chefe");
		Plan.BossTitle = TEXT("Sosia Espelhado");
		Plan.NormalMonsterAsset = MidLevel <= 80 ? TEXT("DA_Hound") : (MidLevel <= 220 ? TEXT("DA_HellSpider") : TEXT("DA_Giant"));
		AddSpawn(-3000.f, 0.f, false, 2, 0, 12.f); AddSpawn(3000.f, 0.f, false, 2, 0, 12.f);
		AddSpawn(-3000.f, 2600.f, false, 2, 0, 12.f); AddSpawn(3000.f, 2600.f, false, 2, 0, 12.f);
		AddSpawn(0.f, -3600.f, true, 1, 6, 60.f);
	}
	else if (Tpl == TEXT("IG"))
	{
		// Imperial Guardian: guarda imperial (Giant) + 2 chefes (Guarda Real + Guardiao Imperial, +10/+12).
		Plan.Pattern = TEXT("IG:3guardas+2chefes");
		Plan.BossTitle = TEXT("Guardiao Imperial");
		Plan.NormalMonsterAsset = TEXT("DA_Giant");
		AddSpawn(-3000.f, -2200.f, false, 2, 0, 12.f); AddSpawn(3000.f, -2200.f, false, 2, 0, 12.f);
		AddSpawn(0.f, 2800.f, false, 2, 0, 12.f);
		AddSpawn(-1700.f, -3800.f, true, 1, 10, 60.f); AddSpawn(1700.f, -3800.f, true, 1, 12, 60.f);
	}
	else // Kalima
	{
		Plan.Pattern = TEXT("Kalima:3normais+1chefe");
		Plan.BossTitle = TEXT("Ilusao de Kundun");
		Plan.NormalMonsterAsset = MidLevel <= 80 ? TEXT("DA_Hound") : (MidLevel <= 220 ? TEXT("DA_HellSpider") : TEXT("DA_Giant"));
		AddSpawn(-2600.f, -1800.f, false, 2, 0, 12.f); AddSpawn(2600.f, -1800.f, false, 2, 0, 12.f);
		AddSpawn(0.f, 2600.f, false, 2, 0, 12.f);
		AddSpawn(0.f, -3200.f, true, 1, 5, 60.f);
	}
	Plan.Signature = FString::Printf(TEXT("%s [%dN+%dB] normal=%s chefe=%s(%s) nivelMedio=%d"),
		*Plan.Pattern, Plan.NormalSpawners, Plan.BossSpawners, *Plan.NormalMonsterAsset, *Plan.BossMonsterAsset, *Plan.BossTitle, MidLevel);
	return Plan;
}

FString UAoaEventInstanceLibrary::DescribeEncounterPlan(FName InstanceId)
{
	const FAoaEventEncounterPlan Plan = BuildEncounterPlan(InstanceId);
	if (Plan.Spawners.Num() == 0) { return FString(TEXT("Encontro indisponivel")); }
	FString Out = Plan.Signature + TEXT(" offsets=");
	for (int32 i = 0; i < Plan.Spawners.Num(); ++i)
	{
		const FAoaEventEncounterSpawnSpec& S = Plan.Spawners[i];
		Out += FString::Printf(TEXT("%s(%.0f,%.0f%s)"), i > 0 ? TEXT(",") : TEXT(""), S.Offset.X, S.Offset.Y, S.bBoss ? TEXT("B") : TEXT("N"));
	}
	return Out;
}
