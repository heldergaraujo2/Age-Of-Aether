#pragma once

#include "CoreMinimal.h"

// Extensao interna GS -> DS. Mantem os deslocamentos do save completo C2 30, mas so
// escreve os campos representados no GameServer. Zero explicito e diferente de ausencia.
namespace AoaCharacterMirror
{
	constexpr uint8 Head = 0xE7;
	constexpr int32 PacketSize = 4748;
	constexpr int32 FlagsOffset = 31;
	constexpr uint8 HasInventory = 0x01;
	constexpr int32 InventoryBytes = 249 * 16;

	inline bool IsValidPacket(const uint8* P, int32 Size)
	{
		return P && Size == PacketSize && P[0] == 0xC2 && ((P[1] << 8) | P[2]) == Size
			&& P[3] == Head && (P[FlagsOffset] & ~HasInventory) == 0;
	}
}
