#include "Network/AoaPacketCrypt.h"
#include "Misc/FileHelper.h"

namespace
{
	const uint32 SaveLoadXor[4] = { 0x3F08A79Bu, 0xE25CC287u, 0x93D27AB9u, 0x20DEA7BFu };
	const uint16 KeyHeader = 4370; // 0x1112
	const int32 KeyFileSize = 54;  // 6 (header) + 48 (ENCDEC_DATA)
}

// m_XorFilter de Season 6 (GAMESERVER_UPDATE >= 601) do PacketManager.cpp original
const uint8 FAoaPacketCrypt::XorFilter[32] = {
	0xAB, 0x11, 0xCD, 0xFE, 0x18, 0x23, 0xC5, 0xA3,
	0xCA, 0x33, 0xC1, 0xCC, 0x66, 0x67, 0x21, 0xF3,
	0x32, 0x12, 0x15, 0x35, 0x29, 0xFF, 0xFE, 0x1D,
	0x44, 0xEF, 0xCD, 0x41, 0x26, 0x3C, 0x4E, 0x4D
};

bool FAoaPacketCrypt::LoadKeyFile(const FString& Path, FKeyData& Out) const
{
	TArray<uint8> Bytes;
	if (!FFileHelper::LoadFileToArray(Bytes, *Path)) { return false; }
	if (Bytes.Num() != KeyFileSize) { return false; }
	uint16 Header = 0;
	uint32 SizeField = 0;
	FMemory::Memcpy(&Header, Bytes.GetData(), 2);
	FMemory::Memcpy(&SizeField, Bytes.GetData() + 2, 4);
	if (Header != KeyHeader || SizeField != static_cast<uint32>(KeyFileSize)) { return false; }
	uint32 Tables[12];
	FMemory::Memcpy(Tables, Bytes.GetData() + 6, 48);
	for (int32 n = 0; n < 4; ++n) { Out.Modulus[n] = SaveLoadXor[n] ^ Tables[n]; }
	for (int32 n = 0; n < 4; ++n) { Out.Key[n] = SaveLoadXor[n] ^ Tables[4 + n]; }
	for (int32 n = 0; n < 4; ++n) { Out.Xor[n] = SaveLoadXor[n] ^ Tables[8 + n]; }
	return true;
}

bool FAoaPacketCrypt::LoadKeys(const FString& EncryptionKeyFile, const FString& DecryptionKeyFile)
{
	bLoaded = false;
	if (!LoadKeyFile(EncryptionKeyFile, EncryptionKey)) { return false; }
	if (!LoadKeyFile(DecryptionKeyFile, DecryptionKey)) { return false; }
	for (int32 n = 0; n < 4; ++n)
	{
		if (EncryptionKey.Modulus[n] == 0 || DecryptionKey.Modulus[n] == 0) { return false; }
	}
	bLoaded = true;
	return true;
}

void FAoaPacketCrypt::Shift(uint8* Buff, int32 Size, int32 ShiftSize)
{
	if (ShiftSize == 0 || Size <= 0) { return; }
	if (ShiftSize > 0)
	{
		for (int32 n = Size - 1; n > 0; --n)
		{
			Buff[n] = static_cast<uint8>((Buff[n - 1] << (8 - ShiftSize)) | (Buff[n] >> ShiftSize));
		}
		Buff[0] >>= ShiftSize;
	}
	else
	{
		const int32 S = -ShiftSize;
		for (int32 n = 0; n < Size - 1; ++n)
		{
			Buff[n] = static_cast<uint8>((Buff[n + 1] >> (8 - S)) | (Buff[n] << S));
		}
		Buff[Size - 1] <<= S;
	}
}

int32 FAoaPacketCrypt::AddBits(uint8* Target, int32 TargetBitPos, const uint8* Source, int32 SourceBitPos, int32 Size) const
{
	const int32 SourceBitSize = SourceBitPos + Size;
	const int32 TempSize1 = GetByteOfBit(SourceBitSize - 1) + (1 - GetByteOfBit(SourceBitPos));
	uint8 Temp[8] = {0};
	FMemory::Memcpy(Temp, &Source[GetByteOfBit(SourceBitPos)], FMath::Min(TempSize1, 8));
	if ((SourceBitSize % 8) != 0)
	{
		Temp[TempSize1 - 1] &= static_cast<uint8>(0xFF << (8 - (SourceBitSize % 8)));
	}
	const int32 ShiftLeft = SourceBitPos % 8;
	const int32 ShiftRight = TargetBitPos % 8;
	Shift(Temp, TempSize1, -ShiftLeft);
	Shift(Temp, TempSize1 + 1, ShiftRight);
	const int32 TempSize2 = ((ShiftRight <= ShiftLeft) ? 0 : 1) + TempSize1;
	uint8* Tgt = &Target[GetByteOfBit(TargetBitPos)];
	for (int32 n = 0; n < TempSize2; ++n)
	{
		Tgt[n] |= Temp[n];
	}
	return TargetBitPos + Size;
}

int32 FAoaPacketCrypt::EncryptBlock(uint8* Target, const uint8* Source, int32 Size) const
{
	uint32 EncBuffer[4] = {0, 0, 0, 0};
	uint32 EncValue = 0;
	FMemory::Memset(Target, 0, 11);
	uint8 Src[8] = {0};
	FMemory::Memcpy(Src, Source, FMath::Clamp(Size, 0, 8));
	for (int32 n = 0; n < 4; ++n)
	{
		const uint16 Word = static_cast<uint16>(Src[n * 2] | (Src[n * 2 + 1] << 8));
		const uint32 Mixed = (EncryptionKey.Xor[n] ^ static_cast<uint32>(Word)) ^ EncValue;
		EncBuffer[n] = (Mixed * EncryptionKey.Key[n]) % EncryptionKey.Modulus[n];
		EncValue = static_cast<uint16>(EncBuffer[n]);
	}
	for (int32 n = 0; n < 3; ++n)
	{
		EncBuffer[n] = (EncBuffer[n] ^ EncryptionKey.Xor[n]) ^ static_cast<uint16>(EncBuffer[n + 1]);
	}
	int32 BitPos = 0;
	for (int32 n = 0; n < 4; ++n)
	{
		BitPos = AddBits(Target, BitPos, reinterpret_cast<const uint8*>(&EncBuffer[n]), 0, 16);
		BitPos = AddBits(Target, BitPos, reinterpret_cast<const uint8*>(&EncBuffer[n]), 22, 2);
	}
	uint8 CheckSum = 0xF8;
	for (int32 n = 0; n < 8; ++n) { CheckSum ^= Src[n]; }
	uint8 Tail[2];
	Tail[0] = static_cast<uint8>((CheckSum ^ static_cast<uint8>(Size)) ^ 0x3D);
	Tail[1] = CheckSum;
	return AddBits(Target, BitPos, Tail, 0, 16);
}

int32 FAoaPacketCrypt::DecryptBlock(uint8* Target, const uint8* Source) const
{
	uint32 DecBuffer[4] = {0, 0, 0, 0};
	uint8 Out[8] = {0};
	FMemory::Memset(Out, 0, 8);
	int32 BitPos = 0;
	for (int32 n = 0; n < 4; ++n)
	{
		AddBits(reinterpret_cast<uint8*>(&DecBuffer[n]), 0, Source, BitPos, 16);
		BitPos += 16;
		AddBits(reinterpret_cast<uint8*>(&DecBuffer[n]), 22, Source, BitPos, 2);
		BitPos += 2;
	}
	for (int32 n = 2; n >= 0; --n)
	{
		DecBuffer[n] = (DecBuffer[n] ^ DecryptionKey.Xor[n]) ^ static_cast<uint16>(DecBuffer[n + 1]);
	}
	uint32 Value = 0;
	for (int32 n = 0; n < 4; ++n)
	{
		const uint32 Prod = DecryptionKey.Key[n] * DecBuffer[n];
		const uint16 Word = static_cast<uint16>(((Prod % DecryptionKey.Modulus[n]) ^ DecryptionKey.Xor[n]) ^ Value);
		Out[n * 2] = static_cast<uint8>(Word & 0xFF);
		Out[n * 2 + 1] = static_cast<uint8>((Word >> 8) & 0xFF);
		Value = static_cast<uint16>(DecBuffer[n]);
	}
	uint32 SizeWord = 0;
	AddBits(reinterpret_cast<uint8*>(&SizeWord), 0, Source, BitPos, 16);
	uint8 D0 = static_cast<uint8>(SizeWord & 0xFF);
	const uint8 D1 = static_cast<uint8>((SizeWord >> 8) & 0xFF);
	D0 = static_cast<uint8>(D0 ^ D1 ^ 0x3D);
	uint8 CheckSum = 0xF8;
	for (int32 n = 0; n < 8; ++n) { CheckSum ^= Out[n]; }
	if (CheckSum != D1) { return -1; }
	FMemory::Memcpy(Target, Out, 8);
	return D0;
}

int32 FAoaPacketCrypt::Encrypt(const uint8* Source, int32 Size, TArray<uint8>& Out) const
{
	Out.Reset();
	if (!bLoaded || Size <= 0) { return -1; }
	const int32 Blocks = (Size + 7) / 8;
	const int32 OutSize = Blocks * 11;
	Out.SetNumZeroed(OutSize);
	for (int32 n = 0; n < Blocks; ++n)
	{
		const int32 Remaining = Size - n * 8;
		EncryptBlock(Out.GetData() + n * 11, Source + n * 8, FMath::Min(8, Remaining));
	}
	return OutSize;
}

int32 FAoaPacketCrypt::Decrypt(const uint8* Source, int32 Size, TArray<uint8>& Out) const
{
	Out.Reset();
	if (!bLoaded || Size <= 0 || (Size % 11) != 0) { return -1; }
	const int32 Blocks = Size / 11;
	Out.SetNumZeroed(Blocks * 8);
	int32 Result = 0;
	for (int32 n = 0; n < Blocks; ++n)
	{
		const int32 Got = DecryptBlock(Out.GetData() + n * 8, Source + n * 11);
		if (Got < 0) { Out.Reset(); return -1; }
		Result += Got;
	}
	Out.SetNum(FMath::Clamp(Result, 0, Blocks * 8));
	return Result;
}

void FAoaPacketCrypt::XorDecode(TArray<uint8>& Buff, int32 Start, int32 End) const
{
	for (int32 n = Start; n > End; --n)
	{
		Buff[n] = static_cast<uint8>(Buff[n] ^ Buff[n - 1] ^ XorFilter[n % 32]);
	}
}

void FAoaPacketCrypt::XorEncode(TArray<uint8>& Buff, int32 Start, int32 End) const
{
	// inversa de XorDecode (Start..End, descendo): sobe aplicando com o byte anterior ja codificado
	for (int32 n = End + 1; n <= Start; ++n)
	{
		Buff[n] = static_cast<uint8>(Buff[n] ^ Buff[n - 1] ^ XorFilter[n % 32]);
	}
}

bool FAoaPacketCrypt::DecodePacket(const uint8* Packet, int32 WireSize, TArray<uint8>& OutPlain, uint8& OutSerial) const
{
	OutPlain.Reset();
	OutSerial = 0;
	if (!bLoaded || WireSize < 5) { return false; }
	TArray<uint8> Dec;
	if (Packet[0] == 0xC3)
	{
		const int32 PlainLen = Decrypt(Packet + 2, WireSize - 2, Dec);
		if (PlainLen < 3) { return false; }
		OutSerial = Dec[0];
		const uint8 Head = Dec[1];
		const int32 PlainSize = PlainLen + 1;
		if (PlainSize > 255) { return false; }
		OutPlain.SetNumZeroed(PlainSize);
		OutPlain[0] = 0xC1;
		OutPlain[1] = static_cast<uint8>(PlainSize);
		OutPlain[2] = Head;
		for (int32 i = 3; i < PlainSize; ++i) { OutPlain[i] = Dec[i - 1]; }
		XorDecode(OutPlain, PlainSize - 1, 2);
		return true;
	}
	if (Packet[0] == 0xC4)
	{
		const int32 PlainLen = Decrypt(Packet + 3, WireSize - 3, Dec);
		if (PlainLen < 3) { return false; }
		OutSerial = Dec[0];
		const uint8 Head = Dec[1];
		const int32 PlainSize = PlainLen + 2;
		if (PlainSize > 65535) { return false; }
		OutPlain.SetNumZeroed(PlainSize);
		OutPlain[0] = 0xC2;
		OutPlain[1] = static_cast<uint8>((PlainSize >> 8) & 0xFF);
		OutPlain[2] = static_cast<uint8>(PlainSize & 0xFF);
		OutPlain[3] = Head;
		for (int32 i = 4; i < PlainSize; ++i) { OutPlain[i] = Dec[i - 2]; }
		XorDecode(OutPlain, PlainSize - 1, 3);
		return true;
	}
	return false;
}

bool FAoaPacketCrypt::EncodePacket(const TArray<uint8>& Plain, uint8 Serial, TArray<uint8>& OutWire) const
{
	OutWire.Reset();
	if (!bLoaded || Plain.Num() < 4) { return false; }
	if (Plain[0] == 0xC1)
	{
		const int32 Size = Plain[1];
		if (Size != Plain.Num() || Size < 4) { return false; }
		TArray<uint8> Xor = Plain;
		XorEncode(Xor, Size - 1, 2);
		TArray<uint8> Content;
		Content.SetNumZeroed(Size - 1);
		Content[0] = Serial;
		for (int32 i = 1; i < Size - 1; ++i) { Content[i] = Xor[i + 1]; }
		TArray<uint8> Cipher;
		const int32 CipherLen = Encrypt(Content.GetData(), Content.Num(), Cipher);
		if (CipherLen <= 0) { return false; }
		const int32 WireSize = CipherLen + 2;
		if (WireSize > 255) { return false; }
		OutWire.SetNumZeroed(WireSize);
		OutWire[0] = 0xC3;
		OutWire[1] = static_cast<uint8>(WireSize);
		FMemory::Memcpy(OutWire.GetData() + 2, Cipher.GetData(), CipherLen);
		return true;
	}
	if (Plain[0] == 0xC2)
	{
		const int32 Size = (static_cast<int32>(Plain[1]) << 8) | Plain[2];
		if (Size != Plain.Num() || Size < 5) { return false; }
		TArray<uint8> Xor = Plain;
		XorEncode(Xor, Size - 1, 3);
		TArray<uint8> Content;
		Content.SetNumZeroed(Size - 2);
		Content[0] = Serial;
		for (int32 i = 1; i < Size - 2; ++i) { Content[i] = Xor[i + 2]; }
		TArray<uint8> Cipher;
		const int32 CipherLen = Encrypt(Content.GetData(), Content.Num(), Cipher);
		if (CipherLen <= 0) { return false; }
		const int32 WireSize = CipherLen + 3;
		if (WireSize > 65535) { return false; }
		OutWire.SetNumZeroed(WireSize);
		OutWire[0] = 0xC4;
		OutWire[1] = static_cast<uint8>((WireSize >> 8) & 0xFF);
		OutWire[2] = static_cast<uint8>(WireSize & 0xFF);
		FMemory::Memcpy(OutWire.GetData() + 3, Cipher.GetData(), CipherLen);
		return true;
	}
	return false;
}

int32 FAoaPacketCrypt::CalcWireSize(int32 PlainSize, bool bWide)
{
	const int32 ContentLen = bWide ? (PlainSize - 2) : (PlainSize - 1);
	const int32 Blocks = (ContentLen + 7) / 8;
	return Blocks * 11 + (bWide ? 3 : 2);
}
