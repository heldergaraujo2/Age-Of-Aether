#pragma once

#include "CoreMinimal.h"

/**
 * Protocolo de sincronizacao de Guilda UE <-> DataServer (extensao UE; o DataServer S6 original persistia
 * guildas via stored procedures do GameServer/JoinServer, sem mensagens dedicadas no protocolo).
 * UE-CP-088: nomes de membro/campos de personagem ampliados para 16 chars e nome de guilda para 8 chars.
 * UE-CP-089: tipo/guerra/uniao/rival (extensao payload+660..701).
 * UE-CP-090: warScore LE32 (payload+702) e Mark[32] (payload+706..737) -> registro 742 B.
 *  - GuildGet:  C1 33 0x36 (index@4, account@6(11), name[16]@17)
 *            ->  C2 742 0x36 (payload em offset 4: index@4, account@6, name[16]@17, result@33,
 *                            guildName[9]@34, master[16]@43, memberCount@59, score int32@60,
 *                            notice[120]@64, members[20] x 24B @184, extensao @660)
 *  - GuildSave: C2 742 0x37 (mesmo layout; result@33 ignorado; guildName vazio ou memberCount 0 exclui)
 *            ->  C1 34 0x37 (index@4, account@6(11), name[16]@17, result@33)
 * Cada membro (24 bytes): name[16]@0, level LE32@16, rank@20 (0 member, 1 officer, 2 leader), online@21, pad 22..23.
 */
struct FAoaGuildMemberWire
{
	FString Name;
	int32 Level = 1;
	int32 Rank = 0;
	bool bOnline = false;
};

struct FAoaGuildRecordWire
{
	FString GuildName;
	FString Master;
	int32 Score = 0;
	FString Notice;
	TArray<FAoaGuildMemberWire> Members;
	// UE-CP-089: tipo/guerra/uniao/rival (extensao persistida no DataServer)
	int32 GuildType = 0;
	int32 GuildNumber = 0;
	int32 UnionId = 0;
	int32 RivalId = 0;
	int32 WarState = 0;
	int32 WarType = 0;
	FString UnionGuild;
	FString RivalGuild;
	// UE-CP-090: pontuacao de guerra (PlayScore) e marca da guilda (Mark[32] do 0x55/0x52/0x66)
	int32 WarScore = 0;
	TArray<uint8> Mark;
	void EnsureMark() { if (Mark.Num() != 32) { Mark.SetNumZeroed(32); } }
};

namespace AoaGuildWire
{
	static constexpr int32 MaxMembers = 20;
	static constexpr int32 MemberSize = 24;
	static constexpr int32 RecordTotal = 742;
	static constexpr int32 RecordPayloadEnd = 738;
	static constexpr int32 RecordOffset = 4;
	static constexpr int32 GetRequestSize = 33;
	static constexpr int32 SaveResponseSize = 34;

	inline void Put16(TArray<uint8>& D, int32 Off, uint16 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); }
	inline void Put32(TArray<uint8>& D, int32 Off, uint32 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); D[Off + 2] = static_cast<uint8>((V >> 16) & 0xFF); D[Off + 3] = static_cast<uint8>((V >> 24) & 0xFF); }
	inline uint16 Get16(const uint8* P) { return static_cast<uint16>(P[0] | (P[1] << 8)); }
	inline uint32 Get32(const uint8* P) { return static_cast<uint32>(P[0] | (P[1] << 8) | (P[2] << 16) | (P[3] << 24)); }

	/** Escreve ate MaxLen chars (sem forcar terminador; campos de tamanho fixo do protocolo). */
	inline void WriteFixed(TArray<uint8>& D, int32 Off, int32 MaxLen, const FString& S)
	{
		if (MaxLen <= 0) { return; }
		FTCHARToUTF8 Utf8(*S);
		const int32 Copy = FMath::Min<int32>(Utf8.Length(), MaxLen);
		if (Copy > 0) { FMemory::Memcpy(D.GetData() + Off, Utf8.Get(), Copy); }
	}

	inline FString ReadFixed(const uint8* P, int32 MaxLen)
	{
		int32 Len = 0;
		while (Len < MaxLen && P[Len] != 0) { ++Len; }
		FString Out;
		Out.Reserve(Len);
		for (int32 i = 0; i < Len; ++i) { Out.AppendChar(static_cast<TCHAR>(P[i])); }
		return Out;
	}

	/** Converte bytes em hex (minusculto, sem separador); Mark[32] -> 64 chars. */
	inline FString BytesHex(const TArray<uint8>& Bytes, int32 MaxBytes = 32)
	{
		FString Out;
		Out.Reserve(MaxBytes * 2);
		for (int32 i = 0; i < FMath::Min(Bytes.Num(), MaxBytes); ++i) { Out += FString::Printf(TEXT("%02x"), static_cast<int32>(Bytes[i])); }
		return Out;
	}

	/** Converte hex (ate 64 chars) em Mark[32] (zeros para o restante). */
	inline void HexToMark(const FString& Hex, TArray<uint8>& Out)
	{
		Out.SetNumZeroed(32);
		for (int32 i = 0; i < 32 && (i * 2 + 1) < Hex.Len(); ++i)
		{
			const FString ByteStr = Hex.Mid(i * 2, 2);
			Out[i] = static_cast<uint8>(FCString::Strtoi(*ByteStr, nullptr, 16) & 0xFF);
		}
	}

	inline void EncodeGetRequest(TArray<uint8>& Out, int32 Index, const FString& Account, const FString& Name)
	{
		Out.SetNumZeroed(GetRequestSize);
		Out[0] = 0xC1; Out[1] = static_cast<uint8>(GetRequestSize); Out[2] = 0x36;
		Put16(Out, 4, static_cast<uint16>(Index & 0xFFFF));
		WriteFixed(Out, 6, 11, Account);
		WriteFixed(Out, 17, 16, Name);
	}

	inline void WriteRecordPayload(TArray<uint8>& Out, int32 Index, const FString& Account, const FString& Name, uint8 Result, const FAoaGuildRecordWire* Rec)
	{
		Put16(Out, RecordOffset + 0, static_cast<uint16>(Index & 0xFFFF));
		WriteFixed(Out, RecordOffset + 2, 11, Account);
		WriteFixed(Out, RecordOffset + 13, 16, Name);
		Out[RecordOffset + 29] = Result;
		if (Rec)
		{
			WriteFixed(Out, RecordOffset + 30, 9, Rec->GuildName);
			WriteFixed(Out, RecordOffset + 39, 16, Rec->Master);
			const int32 Count = FMath::Min(Rec->Members.Num(), MaxMembers);
			Out[RecordOffset + 55] = static_cast<uint8>(Count);
			Put32(Out, RecordOffset + 56, static_cast<uint32>(FMath::Max(0, Rec->Score)));
			WriteFixed(Out, RecordOffset + 60, 120, Rec->Notice);
			for (int32 i = 0; i < Count; ++i)
			{
				const FAoaGuildMemberWire& M = Rec->Members[i];
				const int32 Off = RecordOffset + 180 + i * MemberSize;
				WriteFixed(Out, Off + 0, 16, M.Name);
				Put32(Out, Off + 16, static_cast<uint32>(FMath::Max(0, M.Level)));
				Out[Off + 20] = static_cast<uint8>(FMath::Clamp(M.Rank, 0, 2));
				Out[Off + 21] = M.bOnline ? 1 : 0;
			}
			// extensao UE-CP-089 (payload offsets 660..703)
			Put32(Out, RecordOffset + 660, static_cast<uint32>(Rec->GuildType));
			Put32(Out, RecordOffset + 664, static_cast<uint32>(Rec->GuildNumber));
			Put32(Out, RecordOffset + 668, static_cast<uint32>(Rec->UnionId));
			Put32(Out, RecordOffset + 672, static_cast<uint32>(Rec->RivalId));
			Put32(Out, RecordOffset + 676, static_cast<uint32>(Rec->WarState));
			Put32(Out, RecordOffset + 680, static_cast<uint32>(Rec->WarType));
			WriteFixed(Out, RecordOffset + 684, 9, Rec->UnionGuild);
			WriteFixed(Out, RecordOffset + 693, 9, Rec->RivalGuild);
			// extensao UE-CP-090 (payload offsets 702..737): warScore LE32 + Mark[32]
			Put32(Out, RecordOffset + 702, static_cast<uint32>(FMath::Max(0, Rec->WarScore)));
			for (int32 i = 0; i < 32; ++i)
			{
				Out[RecordOffset + 706 + i] = (i < Rec->Mark.Num()) ? Rec->Mark[i] : 0;
			}
		}
	}

	inline void EncodeGetResponse(TArray<uint8>& Out, int32 Index, const FString& Account, const FString& Name, uint8 Result, const FAoaGuildRecordWire* Rec)
	{
		Out.SetNumZeroed(RecordTotal);
		Out[0] = 0xC2; Out[1] = static_cast<uint8>((RecordTotal >> 8) & 0xFF); Out[2] = static_cast<uint8>(RecordTotal & 0xFF); Out[3] = 0x36;
		WriteRecordPayload(Out, Index, Account, Name, Result, Rec);
	}

	inline void EncodeSaveRequest(TArray<uint8>& Out, int32 Index, const FString& Account, const FString& Name, const FAoaGuildRecordWire& Rec)
	{
		Out.SetNumZeroed(RecordTotal);
		Out[0] = 0xC2; Out[1] = static_cast<uint8>((RecordTotal >> 8) & 0xFF); Out[2] = static_cast<uint8>(RecordTotal & 0xFF); Out[3] = 0x37;
		WriteRecordPayload(Out, Index, Account, Name, 1, &Rec);
	}

	inline void EncodeSaveResponse(TArray<uint8>& Out, int32 Index, const FString& Account, const FString& Name, uint8 Result)
	{
		Out.SetNumZeroed(SaveResponseSize);
		Out[0] = 0xC1; Out[1] = static_cast<uint8>(SaveResponseSize); Out[2] = 0x37;
		Put16(Out, 4, static_cast<uint16>(Index & 0xFFFF));
		WriteFixed(Out, 6, 11, Account);
		WriteFixed(Out, 17, 16, Name);
		Out[33] = Result;
	}

	inline bool DecodeRecord(const uint8* P, int32 Size, int32 Offset, FAoaGuildRecordWire& Out, int32* OutIndex = nullptr, FString* OutAccount = nullptr, FString* OutName = nullptr, uint8* OutResult = nullptr)
	{
		if (!P || Size < Offset + RecordPayloadEnd) { return false; }
		if (OutIndex) { *OutIndex = Get16(P + Offset + 0); }
		if (OutAccount) { *OutAccount = ReadFixed(P + Offset + 2, 11); }
		if (OutName) { *OutName = ReadFixed(P + Offset + 13, 16); }
		if (OutResult) { *OutResult = P[Offset + 29]; }
		Out = FAoaGuildRecordWire();
		Out.GuildName = ReadFixed(P + Offset + 30, 9);
		Out.Master = ReadFixed(P + Offset + 39, 16);
		const int32 Count = FMath::Min<int32>(P[Offset + 55], MaxMembers);
		Out.Score = static_cast<int32>(Get32(P + Offset + 56));
		Out.Notice = ReadFixed(P + Offset + 60, 120);
		for (int32 i = 0; i < Count; ++i)
		{
			const int32 Off = Offset + 180 + i * MemberSize;
			FAoaGuildMemberWire M;
			M.Name = ReadFixed(P + Off + 0, 16);
			M.Level = static_cast<int32>(Get32(P + Off + 16));
			M.Rank = P[Off + 20];
			M.bOnline = P[Off + 21] != 0;
			if (!M.Name.IsEmpty()) { Out.Members.Add(MoveTemp(M)); }
		}
		Out.GuildType = static_cast<int32>(Get32(P + Offset + 660));
		Out.GuildNumber = static_cast<int32>(Get32(P + Offset + 664));
		Out.UnionId = static_cast<int32>(Get32(P + Offset + 668));
		Out.RivalId = static_cast<int32>(Get32(P + Offset + 672));
		Out.WarState = static_cast<int32>(Get32(P + Offset + 676));
		Out.WarType = static_cast<int32>(Get32(P + Offset + 680));
		Out.UnionGuild = ReadFixed(P + Offset + 684, 9);
		Out.RivalGuild = ReadFixed(P + Offset + 693, 9);
		Out.WarScore = static_cast<int32>(Get32(P + Offset + 702));
		Out.Mark.SetNumZeroed(32);
		FMemory::Memcpy(Out.Mark.GetData(), P + Offset + 706, 32);
		return true;
	}
}
