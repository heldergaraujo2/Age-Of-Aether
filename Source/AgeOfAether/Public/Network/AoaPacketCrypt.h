#pragma once

#include "CoreMinimal.h"

/**
 * Reconstrucao do CPacketManager do GameServer original (SimpleModulus + Xor32, GAMESERVER_UPDATE=603 < 701).
 * Layout na rede (Season 6):
 *  - C3: [C3][wireSize][Encrypt(serial || head || xorPayload...)]  (wireSize = cipherLen + 2)
 *  - C4: [C4][hi(wireSize)][lo(wireSize)][Encrypt(serial || head || xorPayload...)] (wireSize = cipherLen + 3)
 * O payload (apos o head) e codificado com o XorFilter[32] de Season 6 (XorData/ExtractPacket do original).
 * Chaves: Enc2.dat (criptografia das respostas do servidor) e Dec1.dat (descriptografia das requisicoes),
 * header 0x1112 (4370), 54 bytes cada, valores XOR-ados com SaveLoadXor.
 */
class AGEOFAETHER_API FAoaPacketCrypt
{
public:
	bool LoadKeys(const FString& EncryptionKeyFile, const FString& DecryptionKeyFile);
	bool IsLoaded() const { return bLoaded; }

	int32 Encrypt(const uint8* Source, int32 Size, TArray<uint8>& Out) const;
	int32 Decrypt(const uint8* Source, int32 Size, TArray<uint8>& Out) const;

	/** Decodifica pacote C3/C4 (wire) -> pacote C1/C2 plaintext com XorData aplicado (como AddData+ExtractPacket). */
	bool DecodePacket(const uint8* Packet, int32 WireSize, TArray<uint8>& OutPlain, uint8& OutSerial) const;

	/** Codifica pacote C1/C2 (plaintext) -> pacote C3/C4 wire (XorEncode do payload + Encrypt + serial). */
	bool EncodePacket(const TArray<uint8>& Plain, uint8 Serial, TArray<uint8>& OutWire) const;

	/** Tamanho do wire C3/C4 para um pacote plaintext C1/C2 do tamanho informado. */
	static int32 CalcWireSize(int32 PlainSize, bool bWide);

private:
	struct FKeyData
	{
		uint32 Modulus[4] = {0, 0, 0, 0};
		uint32 Key[4] = {0, 0, 0, 0};
		uint32 Xor[4] = {0, 0, 0, 0};
	};

	bool LoadKeyFile(const FString& Path, FKeyData& Out) const;
	int32 EncryptBlock(uint8* Target, const uint8* Source, int32 Size) const;
	int32 DecryptBlock(uint8* Target, const uint8* Source) const;
	int32 AddBits(uint8* Target, int32 TargetBitPos, const uint8* Source, int32 SourceBitPos, int32 Size) const;
	static int32 GetByteOfBit(int32 Value) { return Value >> 3; }
	static void Shift(uint8* Buff, int32 Size, int32 ShiftSize);
	void XorDecode(TArray<uint8>& Buff, int32 Start, int32 End) const;
	void XorEncode(TArray<uint8>& Buff, int32 Start, int32 End) const;

	static const uint8 XorFilter[32];
	FKeyData EncryptionKey;
	FKeyData DecryptionKey;
	bool bLoaded = false;
};
