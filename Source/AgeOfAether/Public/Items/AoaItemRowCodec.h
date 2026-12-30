#pragma once

#include "CoreMinimal.h"
#include "Items/AoaItemTypes.h"

/**
 * Codec do registro de 16 bytes por celula usado pelo inventario do DataServer (249 x 16) e pelo
 * armazem (240 x 16). Mantem o layout original [0..1]=ItemIndex LE, [2]=quantidade e [7..9] livres
 * para o icone/empty-check do DataServer, e estende os bytes restantes com o aprimoramento (UE-CP-080):
 *   [3]  UpgradeLevel (0..15; tambem era o "nivel" do armazem)
 *   [4]  flags: bit0 Luck, bits1..3 AddOption, bit4 380, bit5 Skill, bit7 marcador de formato (0x80)
 *   [5]  HarmonyOption ((optionIndex << 4) | optionLevel)
 *   [6]  SocketOptions[0]
 *   [7]  livre (icone/empty-check do DataServer)
 *   [8]  SetOption (m_SetOption, 0..255)               (UE-CP-093; 0 no formato v1)
 *   [9]  Excellent (m_NewOption, bits 0..5 = 0..63)    (UE-CP-093; 0 no formato v1)
 *   [10] SocketOptions[1]  [11] SocketOptions[2]  [12] SocketOptions[3]  [13] SocketOptions[4]
 *   [14] SocketBonus (255 = nenhum)
 *   [15] versao do formato (2; v1 sem skill/excellent/set e lido como zeros nesses campos)
 * Linhas vazias: 0xFF... (formato original) ou 16 zeros (inventarios recem-criados no DataServer).
 * Linhas antigas sem o marcador sao lidas como legado ([3] vira UpgradeLevel, sem sockets/harmony).
 */
namespace AoaItemRow
{
	inline bool IsEmpty(const uint8* Rec)
	{
		if (Rec[0] == 0xFF && Rec[1] == 0xFF) { return true; }
		bool bAllZero = true;
		for (int32 i = 0; i < 16; ++i) { if (Rec[i] != 0) { bAllZero = false; break; } }
		return bAllZero;
	}

	inline void Clear(uint8* Rec)
	{
		FMemory::Memset(Rec, 0xFF, 16);
	}

	inline void Encode(uint8* Rec, int32 ItemId, int32 Quantity, const FAoaItemEnhancement& Enh)
	{
		FMemory::Memset(Rec, 0, 16);
		Rec[0] = static_cast<uint8>(ItemId & 0xFF);
		Rec[1] = static_cast<uint8>((ItemId >> 8) & 0xFF);
		Rec[2] = static_cast<uint8>(FMath::Clamp(Quantity, 1, 255));
		Rec[3] = static_cast<uint8>(FMath::Clamp(Enh.UpgradeLevel, 0, 15));
		const uint8 Flags = static_cast<uint8>((Enh.Luck ? 1 : 0) | ((FMath::Clamp(Enh.AddOption, 0, 7) & 0x07) << 1) | ((Enh.ItemOptionEx & 0x80) ? 0x10 : 0) | ((Enh.Skill != 0) ? 0x20 : 0));
		Rec[4] = static_cast<uint8>(0x80 | Flags);
		Rec[5] = static_cast<uint8>(Enh.HarmonyOption & 0xFF);
		Rec[6] = Enh.GetSocket(0);
		Rec[8] = static_cast<uint8>(Enh.SetOption & 0xFF);
		Rec[9] = static_cast<uint8>(Enh.Excellent & 0x3F);
		Rec[10] = Enh.GetSocket(1);
		Rec[11] = Enh.GetSocket(2);
		Rec[12] = Enh.GetSocket(3);
		Rec[13] = Enh.GetSocket(4);
		Rec[14] = static_cast<uint8>(Enh.SocketBonus & 0xFF);
		Rec[15] = 2;
	}

	inline bool Decode(const uint8* Rec, FAoaItemEnhancement& Out)
	{
		Out = FAoaItemEnhancement();
		if (IsEmpty(Rec)) { return false; }
		Out.UpgradeLevel = (Rec[3] <= 15) ? Rec[3] : 0;
		if (Rec[15] == 1 || Rec[15] == 2 || (Rec[4] & 0x80) != 0)
		{
			Out.Luck = Rec[4] & 1;
			Out.AddOption = (Rec[4] >> 1) & 7;
			Out.ItemOptionEx = (Rec[4] & 0x10) ? 0x80 : 0;
			Out.Skill = (Rec[4] & 0x20) ? 1 : 0;
			Out.SetOption = Rec[8];
			Out.Excellent = Rec[9] & 0x3F;
			Out.HarmonyOption = Rec[5];
			Out.SocketOptions.Reset();
			Out.SocketOptions.Add(Rec[6]);
			Out.SocketOptions.Add(Rec[10]);
			Out.SocketOptions.Add(Rec[11]);
			Out.SocketOptions.Add(Rec[12]);
			Out.SocketOptions.Add(Rec[13]);
			Out.SocketBonus = Rec[14];
		}
		else
		{
			Out.SocketBonus = 255;
		}
		return true;
	}

	inline FString EnhancementText(const FAoaItemEnhancement& E)
	{
		FString Out;
		if (E.UpgradeLevel > 0) { Out += FString::Printf(TEXT("+%d"), E.UpgradeLevel); }
		if (E.Luck > 0) { Out += Out.IsEmpty() ? TEXT("Luck") : TEXT(" Luck"); }
		if (E.AddOption > 0) { Out += FString::Printf(TEXT("%sAddOpt+%d"), Out.IsEmpty() ? TEXT("") : TEXT(" "), E.AddOption); }
		if (E.Skill != 0) { Out += Out.IsEmpty() ? TEXT("Skill") : TEXT(" Skill"); }
		if (E.Excellent != 0) { Out += FString::Printf(TEXT("%sExc=0x%x"), Out.IsEmpty() ? TEXT("") : TEXT(" "), E.ExcellentBits()); }
		if (E.SetOption != 0) { Out += FString::Printf(TEXT("%sSet=%d"), Out.IsEmpty() ? TEXT("") : TEXT(" "), E.SetOption); }
		if (E.HarmonyOption != 0) { Out += FString::Printf(TEXT("%sHarmony#%d.%d"), Out.IsEmpty() ? TEXT("") : TEXT(" "), E.HarmonyIndex(), E.HarmonyLevel()); }
		if (E.Is380()) { Out += Out.IsEmpty() ? TEXT("380") : TEXT(" 380"); }
		int32 Active = 0;
		for (int32 i = 0; i < 5; ++i) { const uint8 S = E.GetSocket(i); if (S != 0xFF && S != 0xFE) { ++Active; } }
		if (Active > 0) { Out += FString::Printf(TEXT("%sSockets=%d"), Out.IsEmpty() ? TEXT("") : TEXT(" "), Active); }
		return Out;
	}
}
