#pragma once

#include "CoreMinimal.h"

/**
 * UE-CP-095: marca de guilda original (Mark[32] do 0x55/0x52/0x66/DataServer) como bitmap 8x8 de 16 cores (4 bits/pixel).
 * Layout do wire (32 bytes): linha r (0..7), 4 bytes por linha; byte = r*4 + (x/2);
 * nibble baixo = pixel x par, nibble alto = pixel x impar; valor 0..15 = indice da paleta.
 */
namespace AoaGuildMark
{
	static constexpr int32 GridSize = 8;
	static constexpr int32 PixelCount = 64;
	static constexpr int32 ByteCount = 32;

	/** Paleta classica de 16 cores da marca de guilda (0 = fundo escuro). */
	inline FLinearColor PaletteColor(int32 Index)
	{
		switch (Index & 0x0F)
		{
		case 0: return FLinearColor(0.035f, 0.035f, 0.045f, 1.f); // fundo/preto
		case 1: return FLinearColor(0.95f, 0.95f, 0.95f, 1.f);   // branco
		case 2: return FLinearColor(0.86f, 0.14f, 0.14f, 1.f);   // vermelho
		case 3: return FLinearColor(0.95f, 0.55f, 0.10f, 1.f);   // laranja
		case 4: return FLinearColor(0.96f, 0.86f, 0.15f, 1.f);   // amarelo
		case 5: return FLinearColor(0.24f, 0.80f, 0.25f, 1.f);   // verde
		case 6: return FLinearColor(0.15f, 0.76f, 0.76f, 1.f);   // ciano
		case 7: return FLinearColor(0.20f, 0.40f, 0.95f, 1.f);   // azul
		case 8: return FLinearColor(0.60f, 0.25f, 0.90f, 1.f);   // roxo
		case 9: return FLinearColor(0.95f, 0.45f, 0.75f, 1.f);   // rosa
		case 10: return FLinearColor(0.55f, 0.35f, 0.20f, 1.f);  // marrom
		case 11: return FLinearColor(0.40f, 0.62f, 0.16f, 1.f);  // oliva
		case 12: return FLinearColor(0.58f, 0.58f, 0.68f, 1.f);  // cinza
		case 13: return FLinearColor(0.90f, 0.72f, 0.56f, 1.f);  // bege
		case 14: return FLinearColor(0.30f, 0.65f, 0.95f, 1.f);  // azul claro
		default: return FLinearColor(0.16f, 0.16f, 0.20f, 1.f);  // cinza escuro
		}
	}

	/** Decodifica Mark[32] em 64 pixels (0..15) em ordem linha*8+coluna. */
	inline TArray<uint8> DecodePixels(const TArray<uint8>& Mark)
	{
		TArray<uint8> Pixels; Pixels.Init(0, PixelCount);
		for (int32 i = 0; i < PixelCount; ++i)
		{
			const int32 r = i / GridSize, x = i % GridSize;
			const int32 ByteIdx = r * 4 + (x / 2);
			if (ByteIdx < Mark.Num())
			{
				const uint8 B = Mark[ByteIdx];
				Pixels[i] = static_cast<uint8>(((x % 2) == 0) ? (B & 0x0F) : ((B >> 4) & 0x0F));
			}
		}
		return Pixels;
	}

	/** Codifica 64 pixels (0..15) no Mark[32] do wire. */
	inline TArray<uint8> EncodeBytes(const TArray<uint8>& Pixels)
	{
		TArray<uint8> Out; Out.Init(0, ByteCount);
		for (int32 i = 0; i < PixelCount && i < Pixels.Num(); ++i)
		{
			const int32 r = i / GridSize, x = i % GridSize;
			const int32 ByteIdx = r * 4 + (x / 2);
			const uint8 P = static_cast<uint8>(Pixels[i] & 0x0F);
			if ((x % 2) == 0) { Out[ByteIdx] = static_cast<uint8>((Out[ByteIdx] & 0xF0) | P); }
			else { Out[ByteIdx] = static_cast<uint8>((Out[ByteIdx] & 0x0F) | (P << 4)); }
		}
		return Out;
	}

	/** Espelha a metade esquerda na direita (mantem a esquerda). */
	inline void MirrorHorizontal(TArray<uint8>& Pixels)
	{
		if (Pixels.Num() != PixelCount) { Pixels.Init(0, PixelCount); }
		for (int32 y = 0; y < GridSize; ++y)
		{
			for (int32 x = 0; x < GridSize / 2; ++x)
			{
				Pixels[y * GridSize + (GridSize - 1 - x)] = Pixels[y * GridSize + x];
			}
		}
	}

	/** Espelha a metade superior na inferior (mantem a superior). */
	inline void MirrorVertical(TArray<uint8>& Pixels)
	{
		if (Pixels.Num() != PixelCount) { Pixels.Init(0, PixelCount); }
		for (int32 y = 0; y < GridSize / 2; ++y)
		{
			for (int32 x = 0; x < GridSize; ++x)
			{
				Pixels[(GridSize - 1 - y) * GridSize + x] = Pixels[y * GridSize + x];
			}
		}
	}

	inline void Clear(TArray<uint8>& Pixels) { Pixels.Init(0, PixelCount); }
	inline void Fill(TArray<uint8>& Pixels, int32 Color) { Pixels.Init(static_cast<uint8>(Color & 0x0F), PixelCount); }

	inline int32 CountPainted(const TArray<uint8>& Pixels)
	{
		int32 N = 0;
		for (uint8 P : Pixels) { if ((P & 0x0F) != 0) { ++N; } }
		return N;
	}

	/** Hex dos pixels (64 digitos 0..f, linha*8+coluna) para debugar/testes. */
	inline FString PixelsHex(const TArray<uint8>& Pixels)
	{
		static const TCHAR* HexDigits = TEXT("0123456789abcdef");
		FString Out;
		Out.Reserve(PixelCount);
		for (int32 i = 0; i < PixelCount; ++i) { Out.AppendChar(HexDigits[static_cast<int32>((i < Pixels.Num() ? Pixels[i] : 0) & 0x0F)]); }
		return Out;
	}

	inline FString BytesHex(const TArray<uint8>& Bytes)
	{
		FString Out;
		Out.Reserve(ByteCount * 2);
		for (int32 i = 0; i < Bytes.Num() && i < ByteCount; ++i) { Out += FString::Printf(TEXT("%02x"), static_cast<int32>(Bytes[i])); }
		return Out;
	}
}
