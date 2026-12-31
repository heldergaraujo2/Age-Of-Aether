#include "Network/AoaGameClientSubsystem.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemRowCodec.h"
#include "Social/AoaSocialComponent.h"
#include "World/AoaExpandedInventorySubsystem.h"
#include "World/AoaWarehouseSubsystem.h"

#include "Dom/JsonObject.h"
#include "Kismet/GameplayStatics.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Stats/Stats.h"

namespace
{
	void PutFixed(TArray<uint8>& A, int32 Off, int32 Len, const FString& S)
	{
		FTCHARToUTF8 Utf8(*S);
		const int32 CopyLen = FMath::Min<int32>(Utf8.Length(), Len - 1);
		if (CopyLen > 0) { FMemory::Memcpy(A.GetData() + Off, Utf8.Get(), CopyLen); }
	}

	FString ReadFixed(const uint8* P, int32 Len)
	{
		char Buf[64];
		const int32 N = FMath::Min(Len, 63);
		int32 Real = 0;
		while (Real < N && P[Real] != 0) { Buf[Real] = static_cast<char>(P[Real]); ++Real; }
		Buf[Real] = 0;
		return FString(ANSI_TO_TCHAR(Buf));
	}

	uint16 GetLE16(const uint8* P) { return static_cast<uint16>(P[0] | (P[1] << 8)); }
	uint32 GetLE32(const uint8* P) { return static_cast<uint32>(P[0] | (P[1] << 8) | (P[2] << 16) | (P[3] << 24)); }
}

TStatId UAoaGameClientSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaGameClientSubsystem, STATGROUP_Tickables);
}

void UAoaGameClientSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
}

void UAoaGameClientSubsystem::Deinitialize()
{
	Disconnect();
	Super::Deinitialize();
}

void UAoaGameClientSubsystem::LoadCryptoConfig()
{
	bClientEncryptRequested = true;
	bClientCheckSerial = true;
	bool bServerEnabled = true;
	const FString Dir = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"));
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *FPaths::Combine(Dir, TEXT("runtime.json"))))
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			const TSharedPtr<FJsonValue> PV = Root->TryGetField(TEXT("protocol_c3c4"));
			if (PV.IsValid() && PV->Type == EJson::Object)
			{
				const TSharedPtr<FJsonObject> PO = PV->AsObject();
				auto BoolField = [&PO](const TCHAR* Key, bool Def) -> bool
				{
					const TSharedPtr<FJsonValue> V = PO->TryGetField(Key);
					if (!V.IsValid()) { return Def; }
					if (V->Type == EJson::Boolean) { return V->AsBool(); }
					if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
					return Def;
				};
				bServerEnabled = BoolField(TEXT("enabled"), true);
				bClientEncryptRequested = BoolField(TEXT("client_enabled"), true);
				bClientCheckSerial = BoolField(TEXT("check_serial"), true);
			}
		}
	}
	const FString CryptoDir = FPaths::Combine(Dir, TEXT("crypto"));
	const bool bKeys = ClientCrypt.LoadKeys(FPaths::Combine(CryptoDir, TEXT("enc1.dat")), FPaths::Combine(CryptoDir, TEXT("dec2.dat")));
	bClientCryptoReady = bServerEnabled && bClientEncryptRequested && bKeys;
	CryptMode = bClientCryptoReady ? TEXT("C3/C4") : TEXT("plain");
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: crypto keys=%d requested=%d serverEnabled=%d mode=%s"), bKeys ? 1 : 0, bClientEncryptRequested ? 1 : 0, bServerEnabled ? 1 : 0, *CryptMode);
}

void UAoaGameClientSubsystem::ReloadCryptoConfig()
{
	LoadCryptoConfig();
}

FString UAoaGameClientSubsystem::GetCryptoStatus() const
{
	return FString::Printf(TEXT("crypto=%d mode=%s keys=%d encSent=%d encRecv=%d cryptFail=%d sendSerial=%u recvSerial=%u checkSerial=%d"),
		bClientCryptoReady ? 1 : 0, *CryptMode, ClientCrypt.IsLoaded() ? 1 : 0, CounterEncSent, CounterEncRecv, CounterCryptFail,
		static_cast<uint8>(ClientSendSerial + 1), static_cast<uint8>(ClientRecvSerial + 1), bClientCheckSerial ? 1 : 0);
}

bool UAoaGameClientSubsystem::EnsureConnected()
{
	if (Socket)
	{
		if (Socket->GetConnectionState() == SCS_Connected) { return true; }
		Disconnect();
	}
	LoadCryptoConfig();
	UWorld* W = GetWorld();
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!W || !SockSub) { LastError = TEXT("sem socket subsystem"); return false; }
	int32 Port = 55901;
	if (const UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>())
	{
		Port = FCString::Atoi(*GD->GetServerConfigValue(TEXT("game_server.common"), TEXT("GameServerInfo"), TEXT("ServerPort"), TEXT("55901")));
	}
	if (Port <= 0 || Port > 65535) { Port = 55901; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(TEXT("127.0.0.1"), bValid);
	Addr->SetPort(Port);
	FSocket* S = SockSub->CreateSocket(NAME_Stream, TEXT("AoaGameClient"), false);
	if (!S) { LastError = TEXT("falha ao criar socket"); return false; }
	S->SetNonBlocking(false);
	if (!S->Connect(*Addr))
	{
		S->Close();
		SockSub->DestroySocket(S);
		LastError = FString::Printf(TEXT("GameServer indisponivel em 127.0.0.1:%d"), Port);
		return false;
	}
	S->SetNonBlocking(true);
	Socket = S;
	RecvBuffer.Reset();
	ClientSendSerial = 0xFF;
	ClientRecvSerial = 0xFF;
	SessionState = 1;
	bSocketActive = true;
	bWantsTick = true;
	LastError.Empty();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: conectado ao GameServer 127.0.0.1:%d (%s)"), Port, *CryptMode);
	return true;
}

bool UAoaGameClientSubsystem::SendPacket(const TArray<uint8>& Data)
{
	if (!Socket) { return false; }
	TArray<uint8> Out = Data;
	if (bClientCryptoReady && ClientCrypt.IsLoaded() && Data.Num() >= 4 && (Data[0] == 0xC1 || Data[0] == 0xC2))
	{
		TArray<uint8> Wire;
		const uint8 Serial = static_cast<uint8>(ClientSendSerial + 1);
		if (ClientCrypt.EncodePacket(Data, Serial, Wire))
		{
			Out = MoveTemp(Wire);
			ClientSendSerial = Serial;
			++CounterEncSent;
		}
		else
		{
			++CounterCryptFail;
			LastError = TEXT("falha ao criptografar pacote C3/C4 - enviando plaintext");
		}
	}
	int32 Sent = 0;
	if (!Socket->Send(Out.GetData(), Out.Num(), Sent) || Sent != Out.Num())
	{
		LastError = TEXT("falha ao enviar pacote ao GameServer");
		return false;
	}
	++RequestsSent;
	LastActivityTime = FPlatformTime::Seconds();
	return true;
}

bool UAoaGameClientSubsystem::RequestLogin(const FString& Account, const FString& Password)
{
	if (!EnsureConnected()) { Emit(EAoaGameClientEvent::Login, -3); return false; }
	LoginResult = -1;
	CurrentAccount = Account;
	TArray<uint8> P;
	P.SetNumZeroed(44);
	P[0] = 0xC1; P[1] = 44; P[2] = 0xF1; P[3] = 0x01;
	PutFixed(P, 4, 20, Account);
	PutFixed(P, 24, 20, Password);
	PendingKind = 1;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCharList()
{
	if (!EnsureConnected()) { return false; }
	bHasCharList = false;
	TArray<uint8> P;
	P.Add(0xC1); P.Add(0x04); P.Add(0xF3); P.Add(0x00);
	PendingKind = 2;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCreateChar(int32 Slot, int32 Class, const FString& Name)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.SetNumZeroed(22);
	P[0] = 0xC1; P[1] = 22; P[2] = 0xF3; P[3] = 0x01;
	P[4] = static_cast<uint8>(Slot & 0xFF);
	P[5] = static_cast<uint8>(Class & 0xFF);
	PutFixed(P, 6, 16, Name);
	PendingKind = 3;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestDeleteChar(int32 Slot, const FString& Name)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.SetNumZeroed(21);
	P[0] = 0xC1; P[1] = 21; P[2] = 0xF3; P[3] = 0x02;
	P[4] = static_cast<uint8>(Slot & 0xFF);
	PutFixed(P, 5, 16, Name);
	PendingKind = 4;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestSelectChar(int32 Slot)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.SetNumZeroed(5);
	P[0] = 0xC1; P[1] = 5; P[2] = 0xF3; P[3] = 0x03;
	P[4] = static_cast<uint8>(Slot & 0xFF);
	PendingKind = 5;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestLogout()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.Add(0xC1); P.Add(0x04); P.Add(0xF3); P.Add(0x20);
	PendingKind = 6;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCharacterItems()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.Add(0xC1); P.Add(0x04); P.Add(0xF3); P.Add(0x31);
	PendingKind = 7;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCharacterPreviews()
{
	if (!EnsureConnected()) { return false; }
	CharacterPreviews.Reset();
	bHasCharacterPreviews = false;
	CharacterPreviewsResult = -1;
	TArray<uint8> P;
	P.Add(0xC1); P.Add(0x04); P.Add(0xF3); P.Add(0x32);
	PendingKind = 70;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestSyncEquipment(const TArray<uint8>& Rows192)
{
	// Client -> GameServer local loadout sync (extension F3 33): only when already authenticated in-game.
	// Never auto-connects from offline/local mode and never runs while applying the server stream.
	if (!Socket || !bSocketActive || SessionState < 2 || Rows192.Num() < 192) { return false; }
	TArray<uint8> P;
	P.SetNumZeroed(4 + 192);
	P[0] = 0xC1; P[1] = static_cast<uint8>(P.Num() & 0xFF); P[2] = 0xF3; P[3] = 0x33;
	FMemory::Memcpy(P.GetData() + 4, Rows192.GetData(), 192);
	PendingKind = 71;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestMove(int32 X, int32 Y)
{
	// SC-01: C1 08 F3 13 (PMSG_MOVE_SEND) - somente com sessao autenticada e personagem ja selecionado (estado 3).
	if (!Socket || !bSocketActive || SessionState < 3) { return false; }
	X = FMath::Clamp(X, 0, 255); Y = FMath::Clamp(Y, 0, 255);
	TArray<uint8> P;
	P.SetNumZeroed(8);
	P[0] = 0xC1; P[1] = 8; P[2] = 0xF3; P[3] = 0x13;
	P[4] = static_cast<uint8>(X & 0xFF); P[5] = static_cast<uint8>((X >> 8) & 0xFF);
	P[6] = static_cast<uint8>(Y & 0xFF); P[7] = static_cast<uint8>((Y >> 8) & 0xFF);
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildList()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.Add(0xC1); P.Add(0x04); P.Add(0x52); P.Add(0x00);
	bHasGuildList = false;
	PendingKind = 8;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildCreate(const FString& Name)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.SetNumZeroed(44); // PBMSG_HEAD(3) + btGuildType + GuildName[8] + Mark[32]
	P[0] = 0xC1; P[1] = 44; P[2] = 0x55; P[3] = 0; // guild type 0
	// nome ate 8 chars (sem forcar terminador: campo fixo GuildName[8])
	FTCHARToUTF8 Utf8(*Name.Left(8));
	const int32 Copy = FMath::Min<int32>(Utf8.Length(), 8);
	if (Copy > 0) { FMemory::Memcpy(P.GetData() + 4, Utf8.Get(), Copy); }
	// UE-CP-090: Mark[32]@12..43 (usa GuildCreateMark se definido por SetGuildCreateMark)
	if (GuildCreateMark.Num() == 32) { FMemory::Memcpy(P.GetData() + 12, GuildCreateMark.GetData(), 32); }
	PendingKind = 9;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildDelete()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P;
	P.SetNumZeroed(23); // PBMSG_HEAD(3) + name[10] + PersonalCode[10]
	P[0] = 0xC1; P[1] = 23; P[2] = 0x53; P[3] = 0;
	PendingKind = 10;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildInvite(int32 TargetIndex)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(5);
	P[0] = 0xC1; P[1] = 5; P[2] = 0x50;
	P[3] = static_cast<uint8>(TargetIndex & 0xFF); P[4] = static_cast<uint8>((TargetIndex >> 8) & 0xFF);
	PendingKind = 11;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildInviteAnswer(int32 RequesterIndex, bool bAccept)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(6);
	P[0] = 0xC1; P[1] = 6; P[2] = 0x51; P[3] = bAccept ? 1 : 0;
	P[4] = static_cast<uint8>(RequesterIndex & 0xFF); P[5] = static_cast<uint8>((RequesterIndex >> 8) & 0xFF);
	PendingKind = 12;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildMasterAnswer(bool bAccept)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0x54; P[3] = bAccept ? 1 : 0;
	bGuildManagerReady = false;
	PendingKind = 13;
	return SendPacket(P);
}

static bool AoaGuildSendAssignPacket(UAoaGameClientSubsystem* GC, uint8 Type, uint8 Status, const FString& Name)
{
	// C1 21 E1: type@3 | status@4 | name[16]@5..20
	TArray<uint8> P; P.SetNumZeroed(21);
	P[0] = 0xC1; P[1] = 21; P[2] = 0xE1; P[3] = Type; P[4] = Status;
	FTCHARToUTF8 Utf8(*Name.Left(16));
	const int32 Copy = FMath::Min<int32>(Utf8.Length(), 16);
	if (Copy > 0) { FMemory::Memcpy(P.GetData() + 5, Utf8.Get(), Copy); }
	return GC->SendGuildAssignRaw(P);
}

bool UAoaGameClientSubsystem::SendGuildAssignRaw(const TArray<uint8>& P)
{
	if (!EnsureConnected()) { return false; }
	PendingKind = 14;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildAssignStatus(const FString& Name, int32 Status)
{
	return AoaGuildSendAssignPacket(this, 1, static_cast<uint8>(FMath::Clamp(Status, 0, 255)), Name);
}

bool UAoaGameClientSubsystem::RequestGuildKick(const FString& Name)
{
	return AoaGuildSendAssignPacket(this, 2, 0, Name);
}

bool UAoaGameClientSubsystem::RequestGuildTransferLeader(const FString& Name)
{
	return AoaGuildSendAssignPacket(this, 3, 0, Name);
}

bool UAoaGameClientSubsystem::RequestGuildAssignType(int32 Type)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xE2; P[3] = static_cast<uint8>(FMath::Clamp(Type, 0, 255));
	PendingKind = 15;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildWar(const FString& TargetGuild, int32 Action)
{
	if (!EnsureConnected()) { return false; }
	// C1 0C 61 (PMSG_GUILDWARSEND): GuildName[8]@3 | Type@11 (0 declarar, 1 aceitar, 2 recusar, 3 encerrar)
	TArray<uint8> P; P.SetNumZeroed(12);
	P[0] = 0xC1; P[1] = 12; P[2] = 0x61; P[11] = static_cast<uint8>(FMath::Clamp(Action, 0, 255));
	FTCHARToUTF8 Utf8(*TargetGuild.Left(8));
	const int32 Copy = FMath::Min<int32>(Utf8.Length(), 8);
	if (Copy > 0) { FMemory::Memcpy(P.GetData() + 3, Utf8.Get(), Copy); }
	PendingKind = 16;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildViewport(int32 InGuildNumber)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(8);
	P[0] = 0xC1; P[1] = 8; P[2] = 0x66;
	P[4] = static_cast<uint8>(InGuildNumber & 0xFF); P[5] = static_cast<uint8>((InGuildNumber >> 8) & 0xFF);
	P[6] = static_cast<uint8>((InGuildNumber >> 16) & 0xFF); P[7] = static_cast<uint8>((InGuildNumber >> 24) & 0xFF);
	PendingKind = 17;
	return SendPacket(P);
}

FString UAoaGameClientSubsystem::GetGuildWarSummary() const
{
	return FString::Printf(TEXT("warState=%d warType=%d rival=%s rivalId=%d union=%s unionId=%d type=%d number=%d warResult=%d declare=%s/%d end=%s/%d score=%d/%d/%d"),
		WarState, WarType, *RivalGuild, RivalId, *UnionGuild, UnionId, GuildType, GuildNumber, WarResult,
		*WarDeclareGuild, WarDeclareType, *WarEndGuild, WarEndResult, WarScoreSelf, WarScoreOpp, WarScoreType);
}

FString UAoaGameClientSubsystem::GetGuildViewportSummary() const
{
	return FString::Printf(TEXT("viewport number=%d guild=%s type=%d union=%s mark=%s"), GuildViewportNumber, *GuildViewportGuild, GuildViewportType, *GuildViewportUnion, *AoaGuildWire::BytesHex(GuildViewportMark, 32));
}

bool UAoaGameClientSubsystem::RequestGuildRelation(int32 InRelationType, int32 InRequestType, int32 TargetGuildIndex)
{
	// C1 07 E5: RelationType@3 (1 uniao, 2 rival) | RequestType@4 (1 entrar, 2 desfazer) | TargetIndexH@5 | TargetIndexL@6
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(7);
	P[0] = 0xC1; P[1] = 7; P[2] = 0xE5; P[3] = static_cast<uint8>(InRelationType & 0xFF); P[4] = static_cast<uint8>(InRequestType & 0xFF);
	P[5] = static_cast<uint8>((TargetGuildIndex >> 8) & 0xFF); P[6] = static_cast<uint8>(TargetGuildIndex & 0xFF);
	PendingKind = 18;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildRelationAnswer(int32 InRelationType, int32 InRequestType, bool bAccept, int32 TargetGuildIndex)
{
	// C1 08 E6: RelationType@3 | RequestType@4 | Result@5 (1 aceitar/0 recusar) | TargetIndexH@6 | TargetIndexL@7
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(8);
	P[0] = 0xC1; P[1] = 8; P[2] = 0xE6; P[3] = static_cast<uint8>(InRelationType & 0xFF); P[4] = static_cast<uint8>(InRequestType & 0xFF);
	P[5] = bAccept ? 1 : 0;
	P[6] = static_cast<uint8>((TargetGuildIndex >> 8) & 0xFF); P[7] = static_cast<uint8>(TargetGuildIndex & 0xFF);
	bHasRelationRequest = false;
	PendingKind = 19;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildRelationByName(int32 InRelationType, int32 InRequestType, const FString& TargetGuildName)
{
	// UE-CP-116: C1 17 E5 (23 B): layout original rel@3 req@4 indexH@5=0 indexL@6=0 + extensao guildName[16]@7
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(23);
	P[0] = 0xC1; P[1] = 23; P[2] = 0xE5; P[3] = static_cast<uint8>(InRelationType & 0xFF); P[4] = static_cast<uint8>(InRequestType & 0xFF);
	P[5] = 0; P[6] = 0;
	PutFixed(P, 7, 16, TargetGuildName);
	RelationResult = -1;
	PendingRelationTargetGuild = TargetGuildName.Left(16);
	PendingKind = 18;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildUnionList()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xE9; P[3] = 0;
	UnionListResult = -1; UnionEntries.Reset();
	PendingKind = 20;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildKickUnion(const FString& InGuildName)
{
	// C1 0C EB 01: sub@3 | szTargetGuildName[8]@4..11
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(12);
	P[0] = 0xC1; P[1] = 12; P[2] = 0xEB; P[3] = 0x01;
	FTCHARToUTF8 Utf8(*InGuildName.Left(8));
	const int32 Copy = FMath::Min<int32>(Utf8.Length(), 8);
	if (Copy > 0) { FMemory::Memcpy(P.GetData() + 4, Utf8.Get(), Copy); }
	UnionKickResult = -1;
	PendingKind = 21;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGuildMarkUpdate(const TArray<uint8>& InMark)
{
	// C1 2C 55: btGuildType@3 | GuildName[8]@4 | Mark[32]@12
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(44);
	P[0] = 0xC1; P[1] = 44; P[2] = 0x55; P[3] = static_cast<uint8>(GuildType & 0xFF);
	FTCHARToUTF8 Utf8(*GuildName.Left(8));
	const int32 Copy = FMath::Min<int32>(Utf8.Length(), 8);
	if (Copy > 0) { FMemory::Memcpy(P.GetData() + 4, Utf8.Get(), Copy); }
	for (int32 i = 0; i < 32; ++i) { P[12 + i] = (i < InMark.Num()) ? InMark[i] : 0; }
	PendingKind = 9;
	return SendPacket(P);
}

void UAoaGameClientSubsystem::SetGuildCreateMark(const TArray<uint8>& InMark)
{
	GuildCreateMark.SetNumZeroed(32);
	for (int32 i = 0; i < 32 && i < InMark.Num(); ++i) { GuildCreateMark[i] = InMark[i]; }
}

FString UAoaGameClientSubsystem::GetGuildMarkHex() const
{
	return AoaGuildWire::BytesHex(GuildMark, 32);
}

FString UAoaGameClientSubsystem::GetGuildViewportMarkHex() const
{
	return AoaGuildWire::BytesHex(GuildViewportMark, 32);
}

FString UAoaGameClientSubsystem::GetGuildRelationSummary() const
{
	FString Entries;
	for (const FAoaClientUnionEntry& E : UnionEntries)
	{
		Entries += (Entries.IsEmpty() ? FString() : TEXT(",")) + FString::Printf(TEXT("%s:%d:%s"), *E.Guild, E.MemberNum, *AoaGuildWire::BytesHex(E.Mark, 32).Left(8));
	}
	return FString::Printf(TEXT("relation=%d/%d result=%d target=%d pending=%d reqGuild=%s guild=%s | kick=%d | unionList result=%d count=%d entries=%d rivalNum=%d unionNum=%d [%s]"),
		RelationType, RelationRequestType, RelationResult, RelationTargetIndex, bHasRelationRequest ? 1 : 0, *RelationRequesterGuild, *GuildName,
		UnionKickResult, UnionListResult, UnionListCount, UnionEntries.Num(), UnionRivalMemberNum, UnionMemberNum, *Entries);
}

FString UAoaGameClientSubsystem::GetUnionListSummary() const
{
	return GetGuildRelationSummary();
}

FString UAoaGameClientSubsystem::GetGuildSummary() const
{
	FString Members;
	for (const FAoaClientGuildMember& M : GuildMembers)
	{
		Members += (Members.IsEmpty() ? FString() : TEXT(", ")) + FString::Printf(TEXT("%s(lvl%d s%d r%d %s)"), *M.Name, M.Level, M.Status, M.Rank, M.bConnected ? TEXT("on") : TEXT("off"));
	}
	return FString::Printf(TEXT("guild=%s result=%d members=%d score=%d opResult=%d invite=%d mgr=%d assign=%d/%d type=%d/%d number=%d unionId=%d war=%d/%d warScore=%d rival=%s union=%s mark=%s | %s"),
		*GuildName, GuildResult, GuildMembers.Num(), GuildTotalScore, GuildOpResult, GuildInviteRequesterIndex, bGuildManagerReady ? 1 : 0, GuildAssignType, GuildAssignResult,
		GuildType, GuildTypeResult, GuildNumber, UnionId, WarState, WarType, GuildWarScore, *RivalGuild, *UnionGuild, *GetGuildMarkHex(), *Members);
}

bool UAoaGameClientSubsystem::RequestGensInsert(int32 InFamily)
{
	// C1 05 F8 01: GensFamily@4
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(5);
	P[0] = 0xC1; P[1] = 5; P[2] = 0xF8; P[3] = 0x01; P[4] = static_cast<uint8>(FMath::Clamp(InFamily, 0, 255));
	GensInsertResult = -1;
	PendingKind = 22;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGensDelete()
{
	// C1 04 F8 03
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xF8; P[3] = 0x03;
	GensDeleteResult = -1;
	PendingKind = 23;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGensReward()
{
	// C1 05 F8 09: GensFamily@4
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(5);
	P[0] = 0xC1; P[1] = 5; P[2] = 0xF8; P[3] = 0x09; P[4] = static_cast<uint8>(FMath::Clamp(GensFamily, 0, 255));
	GensRewardResult = -1;
	PendingKind = 24;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestGensMember()
{
	// C1 04 F8 0B
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xF8; P[3] = 0x0B;
	PendingKind = 25;
	return SendPacket(P);
}

FString UAoaGameClientSubsystem::GetGensSummary() const
{
	return FString::Printf(TEXT("gens family=%d rank=%d symbol=%d contribution=%d next=%d insert=%d delete=%d reward=%d viewport=%d moveDisabled=%d"), 
		GensFamily, GensRank, GensSymbol, GensContribution, GensNextContribution, GensInsertResult, GensDeleteResult, GensRewardResult, GensViewport.Num(), bGensMoveDisabled ? 1 : 0);
}

FString UAoaGameClientSubsystem::GetGensViewportSummary() const
{
	FString Out = FString::Printf(TEXT("viewport=%d moveDisabled=%d disableCount=%d ["), GensViewport.Num(), bGensMoveDisabled ? 1 : 0, GensDisableMoveCount);
	for (int32 i = 0; i < GensViewport.Num(); ++i)
	{
		const FAoaGensViewportEntry& E = GensViewport[i];
		if (i > 0) { Out += TEXT(";"); }
		Out += FString::Printf(TEXT("fam=%d idx=%d rank=%d sym=%d contrib=%d"), E.Family, E.Index, E.Rank, E.Symbol, E.Contribution);
	}
	Out += TEXT("]");
	return Out;
}

bool UAoaGameClientSubsystem::RequestNpcTalk(int32 NpcClass)
{
	// C1 05 30 index[2] (PMSG_NPC_TALK_RECV): no UE o campo index[2] carrega a classe do NPC (371/465/543/544)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(5);
	P[0] = 0xC1; P[1] = 5; P[2] = 0x30;
	P[3] = static_cast<uint8>(NpcClass & 0xFF);
	P[4] = static_cast<uint8>((NpcClass >> 8) & 0xFF);
	NpcTalkRequestedClass = NpcClass;
	NpcTalkKind = 0; bNpcTalkOpen = false; bNpcTalkPending = false; NpcTalkRewardResult = -1;
	NpcTalkShopResult = -1; ShopList.Reset();
	QuestWorldNpcClass = 0; QuestWorldContribution = 0;
	ServerCmdType = 0; ServerCmd1 = 0; ServerCmd2 = 0;
	PendingKind = 26;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestNpcTalkClose()
{
	// C1 03 31 (CGNpcTalkCloseRecv)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(3);
	P[0] = 0xC1; P[1] = 3; P[2] = 0x31;
	bNpcTalkOpen = false; bNpcTalkPending = false;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestLeoHelper()
{
	// C1 04 D0 09 (CGNpcLeoTheHelperRecv -> GameServer GDNpcLeoTheHelperSend C1 0E 00 ao DataServer)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xD0; P[3] = 0x09;
	bNpcTalkPending = true; NpcTalkRewardResult = -1;
	PendingKind = 27;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestSantaClaus()
{
	// C1 04 D0 10 (CGNpcSantaClausRecv -> GameServer GDNpcSantaClausSend C1 0E 01 ao DataServer)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xD0; P[3] = 0x10;
	bNpcTalkPending = true; NpcTalkRewardResult = -1;
	PendingKind = 28;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestNpcSnowman()
{
	// UE-CP-113: C1 04 D0 0A (CGNpcSnowmanRecv -> gObjMoveGate 22)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xD0; P[3] = 0x0A;
	PendingKind = 37;
	return SendPacket(P);
}

FString UAoaGameClientSubsystem::GetShopListSummary() const
{
	FString Out = FString::Printf(TEXT("shopItems=%d result=%d ["), ShopList.Num(), NpcTalkShopResult);
	for (int32 i = 0; i < ShopList.Num() && i < 50; ++i)
	{
		const FAoaShopListItem& S = ShopList[i];
		if (i > 0) { Out += TEXT(";"); }
		Out += FString::Printf(TEXT("slot=%d item=%d lv=%d skill=%d luck=%d opt=%d exc=0x%02X"), S.Slot, S.ItemId, S.Level, S.Skill, S.Luck, S.Option, S.Excellent);
	}
	if (ShopList.Num() > 50) { Out += FString::Printf(TEXT(";...(+%d)"), ShopList.Num() - 50); }
	Out += TEXT("]");
	return Out;
}

bool UAoaGameClientSubsystem::ConsumeServerTeleport(int32& OutMap, int32& OutX, int32& OutY)
{
	if (!bHasServerTeleport) { return false; }
	OutMap = ServerTeleportMap; OutX = ServerTeleportX; OutY = ServerTeleportY;
	bHasServerTeleport = false;
	return true;
}

bool UAoaGameClientSubsystem::ConsumeServerZen(int64& OutZen)
{
	if (!bHasServerZen) { return false; }
	OutZen = ServerZenValue;
	bHasServerZen = false;
	return true;
}

FString UAoaGameClientSubsystem::GetServerEventSummary() const
{
	return FString::Printf(TEXT("shopItems=%d shopResult=%d teleportCount=%d teleport=%d:%d,%d zen=%lld hasZen=%d"), ShopList.Num(), NpcTalkShopResult, ServerTeleportCount, ServerTeleportMap, ServerTeleportX, ServerTeleportY, ServerZenValue, bHasServerZen ? 1 : 0);
}

FString UAoaGameClientSubsystem::GetNpcTalkSummary() const
{
	return FString::Printf(TEXT("npctalk open=%d kind=%d class=%d qwClass=%d contribution=%d pending=%d reward=%d reqClass=%d cmd=%d/%d/%d shop=%d shopItems=%d tp=%d:%d,%d zen=%lld"),
		bNpcTalkOpen ? 1 : 0, NpcTalkKind, NpcTalkRequestedClass, QuestWorldNpcClass, QuestWorldContribution, bNpcTalkPending ? 1 : 0, NpcTalkRewardResult,
		NpcTalkRequestedClass, ServerCmdType, ServerCmd1, ServerCmd2, NpcTalkShopResult, ShopList.Num(), ServerTeleportMap, ServerTeleportX, ServerTeleportY, ServerZenValue);
}

bool UAoaGameClientSubsystem::RequestMasterStatePush(int32 InMasterLevel, int32 InMasterPoint, int64 InMasterExperience, const TArray<int32>& NodeIds, const TArray<int32>& Levels)
{
	// C2 F3 54 (extensao UE, wide): MasterLevel@5(4), MasterPoint@9(4), MasterExperience@13(8 LE), count@21(2), entries@23 (nodeId LE16 + level u8)
	if (!EnsureConnected()) { return false; }
	const int32 Count = FMath::Min(FMath::Min(NodeIds.Num(), Levels.Num()), 120);
	const int32 Total = 23 + Count * 3;
	TArray<uint8> P; P.SetNumZeroed(Total);
	P[0] = 0xC2; P[1] = static_cast<uint8>((Total >> 8) & 0xFF); P[2] = static_cast<uint8>(Total & 0xFF); P[3] = 0xF3; P[4] = 0x54;
	auto Put32 = [&P](int32 Off, uint32 V) { P[Off] = V & 0xFF; P[Off + 1] = (V >> 8) & 0xFF; P[Off + 2] = (V >> 16) & 0xFF; P[Off + 3] = (V >> 24) & 0xFF; };
	Put32(5, static_cast<uint32>(FMath::Max(0, InMasterLevel)));
	Put32(9, static_cast<uint32>(FMath::Max(0, InMasterPoint)));
	uint64 Exp = static_cast<uint64>(FMath::Max<int64>(0, InMasterExperience));
	for (int32 i = 0; i < 8; ++i) { P[13 + i] = static_cast<uint8>((Exp >> (i * 8)) & 0xFF); }
	P[21] = static_cast<uint8>(Count & 0xFF); P[22] = static_cast<uint8>((Count >> 8) & 0xFF);
	for (int32 i = 0; i < Count; ++i)
	{
		const int32 Node = FMath::Clamp(NodeIds[i], 0, 65535);
		P[23 + i * 3] = static_cast<uint8>(Node & 0xFF);
		P[23 + i * 3 + 1] = static_cast<uint8>((Node >> 8) & 0xFF);
		P[23 + i * 3 + 2] = static_cast<uint8>(FMath::Clamp(Levels[i], 0, 255));
	}
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCashShopSync(int64 WCoinC, int64 WCoinP, int64 GoblinPoint, const TArray<FAoaCashSyncItem>& Items)
{
	// C2 F3 55 (extensao UE, wide): WCoinC@5(8 LE), WCoinP@13(8 LE), GoblinPoint@21(8 LE), count@29(2), entries@31 (21 B: Base(4), Main(4), Package(4), Coin(double), ProductType(1))
	if (!EnsureConnected()) { return false; }
	const int32 Count = FMath::Clamp(Items.Num(), 0, 512);
	const int32 Total = 31 + Count * 21;
	TArray<uint8> P; P.SetNumZeroed(Total);
	P[0] = 0xC2; P[1] = static_cast<uint8>((Total >> 8) & 0xFF); P[2] = static_cast<uint8>(Total & 0xFF); P[3] = 0xF3; P[4] = 0x55;
	auto Put64 = [&P](int32 Off, uint64 V) { for (int32 i = 0; i < 8; ++i) { P[Off + i] = static_cast<uint8>((V >> (i * 8)) & 0xFF); } };
	auto Put32 = [&P](int32 Off, uint32 V) { P[Off] = V & 0xFF; P[Off + 1] = (V >> 8) & 0xFF; P[Off + 2] = (V >> 16) & 0xFF; P[Off + 3] = (V >> 24) & 0xFF; };
	Put64(5, static_cast<uint64>(FMath::Max<int64>(0, WCoinC)));
	Put64(13, static_cast<uint64>(FMath::Max<int64>(0, WCoinP)));
	Put64(21, static_cast<uint64>(FMath::Max<int64>(0, GoblinPoint)));
	P[29] = static_cast<uint8>(Count & 0xFF); P[30] = static_cast<uint8>((Count >> 8) & 0xFF);
	for (int32 i = 0; i < Count; ++i)
	{
		uint8* E = P.GetData() + 31 + i * 21;
		const uint32 B = static_cast<uint32>(FMath::Max(0, Items[i].Base));
		const uint32 M = static_cast<uint32>(FMath::Max(0, Items[i].Main));
		const uint32 Pk = static_cast<uint32>(FMath::Max(0, Items[i].Package));
		E[0] = B & 0xFF; E[1] = (B >> 8) & 0xFF; E[2] = (B >> 16) & 0xFF; E[3] = (B >> 24) & 0xFF;
		E[4] = M & 0xFF; E[5] = (M >> 8) & 0xFF; E[6] = (M >> 16) & 0xFF; E[7] = (M >> 24) & 0xFF;
		E[8] = Pk & 0xFF; E[9] = (Pk >> 8) & 0xFF; E[10] = (Pk >> 16) & 0xFF; E[11] = (Pk >> 24) & 0xFF;
		const double Coin = Items[i].Coin;
		FMemory::Memcpy(E + 12, &Coin, 8);
		E[20] = static_cast<uint8>(FMath::Clamp(Items[i].ProductType, 0, 255));
	}
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCashPoint()
{
	// C1 04 D2 00 (CCashShop::CGCashShopPointRecv)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xD2; P[3] = 0x00;
	PendingKind = 41;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCashOpen(bool bClose)
{
	// C1 05 D2 02 OpenType (0 = abrir, 1 = fechar)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(5);
	P[0] = 0xC1; P[1] = 5; P[2] = 0xD2; P[3] = 0x02; P[4] = bClose ? 1 : 0;
	CashOpenResult = -1;
	PendingKind = 42;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCashBuy(int32 PackageMainIndex, int32 Category, int32 ProductMainIndex, int32 ItemIndex, int32 CoinIndex, int32 MileageFlag)
{
	// C1 17 D2 03 (23 B): PackageMainIndex@4, Category@8, ProductMainIndex@12, ItemIndex@16(2), CoinIndex@18, MileageFlag@22
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(23);
	P[0] = 0xC1; P[1] = 23; P[2] = 0xD2; P[3] = 0x03;
	auto Put32 = [&P](int32 Off, uint32 V) { P[Off] = V & 0xFF; P[Off + 1] = (V >> 8) & 0xFF; P[Off + 2] = (V >> 16) & 0xFF; P[Off + 3] = (V >> 24) & 0xFF; };
	Put32(4, static_cast<uint32>(FMath::Max(0, PackageMainIndex)));
	Put32(8, static_cast<uint32>(FMath::Max(0, Category)));
	Put32(12, static_cast<uint32>(FMath::Max(0, ProductMainIndex)));
	P[16] = static_cast<uint8>(ItemIndex & 0xFF); P[17] = static_cast<uint8>((ItemIndex >> 8) & 0xFF);
	Put32(18, static_cast<uint32>(FMath::Max(0, CoinIndex)));
	P[22] = static_cast<uint8>(FMath::Clamp(MileageFlag, 0, 255));
	CashBuyResult = -1;
	PendingKind = 43;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCashGift(int32 PackageMainIndex, int32 Category, int32 ProductMainIndex, int32 SaleZone, int32 ItemIndex, int32 CoinIndex, int32 MileageFlag, const FString& GiftName, const FString& GiftText)
{
	// C1 EE D2 04 (238 B): PackageMainIndex@4, Category@8, ProductMainIndex@12, SaleZone@16, ItemIndex@20(2), CoinIndex@22, MileageFlag@26, GiftName[11]@27, GiftText[200]@38
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(238);
	P[0] = 0xC1; P[1] = 238; P[2] = 0xD2; P[3] = 0x04;
	auto Put32 = [&P](int32 Off, uint32 V) { P[Off] = V & 0xFF; P[Off + 1] = (V >> 8) & 0xFF; P[Off + 2] = (V >> 16) & 0xFF; P[Off + 3] = (V >> 24) & 0xFF; };
	Put32(4, static_cast<uint32>(FMath::Max(0, PackageMainIndex)));
	Put32(8, static_cast<uint32>(FMath::Max(0, Category)));
	Put32(12, static_cast<uint32>(FMath::Max(0, ProductMainIndex)));
	Put32(16, static_cast<uint32>(FMath::Max(0, SaleZone)));
	P[20] = static_cast<uint8>(ItemIndex & 0xFF); P[21] = static_cast<uint8>((ItemIndex >> 8) & 0xFF);
	Put32(22, static_cast<uint32>(FMath::Max(0, CoinIndex)));
	P[26] = static_cast<uint8>(FMath::Clamp(MileageFlag, 0, 255));
	{
		FTCHARToUTF8 U(*GiftName); const int32 C = FMath::Min<int32>(U.Length(), 10); if (C > 0) { FMemory::Memcpy(P.GetData() + 27, U.Get(), C); }
	}
	{
		FTCHARToUTF8 U(*GiftText); const int32 C = FMath::Min<int32>(U.Length(), 199); if (C > 0) { FMemory::Memcpy(P.GetData() + 38, U.Get(), C); }
	}
	CashGiftResult = -1;
	PendingKind = 44;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCashItemList(int32 InventoryPage, int32 InventoryType)
{
	// C1 09 D2 05: InventoryPage@4(4), InventoryType@8(1)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(9);
	P[0] = 0xC1; P[1] = 9; P[2] = 0xD2; P[3] = 0x05;
	const uint32 Pg = static_cast<uint32>(FMath::Max(0, InventoryPage));
	P[4] = Pg & 0xFF; P[5] = (Pg >> 8) & 0xFF; P[6] = (Pg >> 16) & 0xFF; P[7] = (Pg >> 24) & 0xFF;
	P[8] = static_cast<uint8>(FMath::Clamp(InventoryType, 0, 255));
	CashItems.Reset();
	CashItemCount = 0; CashPageCount = 0; CashCurPage = 0; CashMaxPage = 0;
	PendingKind = 45;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCashItemUse(int32 BaseItemCode, int32 MainItemCode, int32 ItemIndex, int32 ProductType)
{
	// C1 0F D2 0B (15 B): BaseItemCode@4, MainItemCode@8, ItemIndex@12(2), ProductType@14
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(15);
	P[0] = 0xC1; P[1] = 15; P[2] = 0xD2; P[3] = 0x0B;
	auto Put32 = [&P](int32 Off, uint32 V) { P[Off] = V & 0xFF; P[Off + 1] = (V >> 8) & 0xFF; P[Off + 2] = (V >> 16) & 0xFF; P[Off + 3] = (V >> 24) & 0xFF; };
	Put32(4, static_cast<uint32>(FMath::Max(0, BaseItemCode)));
	Put32(8, static_cast<uint32>(FMath::Max(0, MainItemCode)));
	P[12] = static_cast<uint8>(ItemIndex & 0xFF); P[13] = static_cast<uint8>((ItemIndex >> 8) & 0xFF);
	P[14] = static_cast<uint8>(FMath::Clamp(ProductType, 0, 255));
	CashUseResult = -1;
	PendingKind = 46;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestShopBuy(int32 Slot)
{
	// C1 04 32 slot (PMSG_ITEM_BUY_RECV)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0x32; P[3] = static_cast<uint8>(FMath::Clamp(Slot, 0, 255));
	ShopBuyResult = -1;
	PendingKind = 47;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestShopSell(int32 Slot)
{
	// C1 04 33 slot (PMSG_ITEM_SELL_RECV)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0x33; P[3] = static_cast<uint8>(FMath::Clamp(Slot, 0, 255));
	ShopSellResult = -1;
	PendingKind = 48;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeState()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4); P[0] = 0xC1; P[1] = 4; P[2] = 0xB2; P[3] = 0x00;
	CastleSiegeResult = -1; PendingKind = 50;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeRegister()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4); P[0] = 0xC1; P[1] = 4; P[2] = 0xB2; P[3] = 0x01;
	CastleRegResult = -1; PendingKind = 51;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeGiveUp(bool bGiveUp)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(5); P[0] = 0xC1; P[1] = 5; P[2] = 0xB2; P[3] = 0x02; P[4] = bGiveUp ? 1 : 0;
	PendingKind = 52;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeGuildRegInfo()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4); P[0] = 0xC1; P[1] = 4; P[2] = 0xB2; P[3] = 0x03;
	CastleRegInfoResult = -1; PendingKind = 53;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeRegMark(int32 ItemPos)
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(5); P[0] = 0xC1; P[1] = 5; P[2] = 0xB2; P[3] = 0x04; P[4] = static_cast<uint8>(FMath::Clamp(ItemPos, 0, 255));
	CastleRegMarkResult = -1; PendingKind = 54;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeTaxInfo()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4); P[0] = 0xC1; P[1] = 4; P[2] = 0xB2; P[3] = 0x08;
	CastleTaxResult = -1; PendingKind = 55;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeTaxChange(int32 TaxType, int32 Rate)
{
	// C1 09 B2 09: btTaxType@4, btTaxRate1..4@5..8 (big-endian, igual MAKE_NUMBERDW original)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(9); P[0] = 0xC1; P[1] = 9; P[2] = 0xB2; P[3] = 0x09; P[4] = static_cast<uint8>(FMath::Clamp(TaxType, 0, 255));
	const uint32 Rv = static_cast<uint32>(FMath::Max(0, Rate));
	P[5] = static_cast<uint8>((Rv >> 24) & 0xFF); P[6] = static_cast<uint8>((Rv >> 16) & 0xFF);
	P[7] = static_cast<uint8>((Rv >> 8) & 0xFF); P[8] = static_cast<uint8>(Rv & 0xFF);
	CastleTaxChangeResult = -1; PendingKind = 56;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeMoneyDraw(int64 Amount)
{
	// C1 08 B2 10: btMoney1..4@4..7 (LE32, igual MAKE_NUMBERDW original)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(8); P[0] = 0xC1; P[1] = 8; P[2] = 0xB2; P[3] = 0x10;
	const uint32 V = static_cast<uint32>(FMath::Clamp<int64>(Amount, 0, 0xFFFFFFFFLL));
	P[4] = static_cast<uint8>(V & 0xFF); P[5] = static_cast<uint8>((V >> 8) & 0xFF);
	P[6] = static_cast<uint8>((V >> 16) & 0xFF); P[7] = static_cast<uint8>((V >> 24) & 0xFF);
	CastleDrawResult = -1; PendingKind = 57;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeOwnerMark()
{
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4); P[0] = 0xC1; P[1] = 4; P[2] = 0xB9; P[3] = 0x02;
	PendingKind = 58;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeNpcBuy(int32 NpcNumber, int32 NpcIndex)
{
	// C1 0C B2 05 (PMSG_REQ_NPCBUY): iNpcNumber LE32@4, iNpcIndex LE32@8
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(12); P[0] = 0xC1; P[1] = 12; P[2] = 0xB2; P[3] = 0x05;
	const uint32 Nv = static_cast<uint32>(NpcNumber); const uint32 Iv = static_cast<uint32>(NpcIndex);
	P[4] = static_cast<uint8>(Nv & 0xFF); P[5] = static_cast<uint8>((Nv >> 8) & 0xFF); P[6] = static_cast<uint8>((Nv >> 16) & 0xFF); P[7] = static_cast<uint8>((Nv >> 24) & 0xFF);
	P[8] = static_cast<uint8>(Iv & 0xFF); P[9] = static_cast<uint8>((Iv >> 8) & 0xFF); P[10] = static_cast<uint8>((Iv >> 16) & 0xFF); P[11] = static_cast<uint8>((Iv >> 24) & 0xFF);
	CastleNpcBuyResult = -1; PendingKind = 60;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeNpcRepair(int32 NpcNumber, int32 NpcIndex)
{
	// C1 0C B2 06 (PMSG_REQ_NPCREPAIR): iNpcNumber LE32@4, iNpcIndex LE32@8
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(12); P[0] = 0xC1; P[1] = 12; P[2] = 0xB2; P[3] = 0x06;
	const uint32 Nv = static_cast<uint32>(NpcNumber); const uint32 Iv = static_cast<uint32>(NpcIndex);
	P[4] = static_cast<uint8>(Nv & 0xFF); P[5] = static_cast<uint8>((Nv >> 8) & 0xFF); P[6] = static_cast<uint8>((Nv >> 16) & 0xFF); P[7] = static_cast<uint8>((Nv >> 24) & 0xFF);
	P[8] = static_cast<uint8>(Iv & 0xFF); P[9] = static_cast<uint8>((Iv >> 8) & 0xFF); P[10] = static_cast<uint8>((Iv >> 16) & 0xFF); P[11] = static_cast<uint8>((Iv >> 24) & 0xFF);
	CastleNpcRepairResult = -1; PendingKind = 61;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeNpcUpgrade(int32 NpcNumber, int32 NpcIndex, int32 UpType, int32 UpValue)
{
	// C1 14 B2 07 (PMSG_REQ_NPCUPGRADE): number@4, index@8, upType@12, upValue@16
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(20); P[0] = 0xC1; P[1] = 20; P[2] = 0xB2; P[3] = 0x07;
	auto Put = [&P](int32 Off, int32 V) { const uint32 Uv = static_cast<uint32>(V); P[Off] = static_cast<uint8>(Uv & 0xFF); P[Off + 1] = static_cast<uint8>((Uv >> 8) & 0xFF); P[Off + 2] = static_cast<uint8>((Uv >> 16) & 0xFF); P[Off + 3] = static_cast<uint8>((Uv >> 24) & 0xFF); };
	Put(4, NpcNumber); Put(8, NpcIndex); Put(12, UpType); Put(16, UpValue);
	CastleNpcUpgradeResult = -1; PendingKind = 62;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeNpcDbList(int32 MonsterCode)
{
	// C1 04 B3 (PMSG_REQ_NPCDBLIST): btMonsterCode@3 (1 = gate 277, 2 = statue 283)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4); P[0] = 0xC1; P[1] = 4; P[2] = 0xB3; P[3] = static_cast<uint8>(MonsterCode & 0xFF);
	CastleNpcListResult = -1; CastleNpcList.Reset(); PendingKind = 63;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeRegGuildList()
{
	// C1 03 B4 (PMSG_REQ_CSREGGUILDLIST): PBMSG_HEAD apenas
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(3); P[0] = 0xC1; P[1] = 3; P[2] = 0xB4;
	CastleRegListResult = -1; CastleRegList.Reset(); PendingKind = 64;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeAttackGuildList()
{
	// C1 03 B5 (PMSG_REQ_CSATTKGUILDLIST): PBMSG_HEAD apenas
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(3); P[0] = 0xC1; P[1] = 3; P[2] = 0xB5;
	CastleAttackListResult = -1; CastleAttackList.Reset(); PendingKind = 65;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestCastleSiegeGateOperate(int32 Operate, int32 Index1, int32 Index2)
{
	// C1 07 B2 12 (PMSG_REQ_CSGATEOPERATE): btOperate@4, btIndex1@5, btIndex2@6
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(7); P[0] = 0xC1; P[1] = 7; P[2] = 0xB2; P[3] = 0x12;
	P[4] = static_cast<uint8>(Operate & 0xFF); P[5] = static_cast<uint8>(Index1 & 0xFF); P[6] = static_cast<uint8>(Index2 & 0xFF);
	CastleGateResult = -1; PendingKind = 66;
	return SendPacket(P);
}

static FString AoaJoinList(const TArray<FString>& List, int32 MaxItems)
{
	FString Out;
	for (int32 i = 0; i < List.Num() && i < MaxItems; ++i) { if (i > 0) { Out += TEXT(";"); } Out += List[i]; }
	if (List.Num() > MaxItems) { Out += FString::Printf(TEXT(";+%d"), List.Num() - MaxItems); }
	return Out;
}

FString UAoaGameClientSubsystem::GetCastleSiegeSummary() const
{
	FString MarkHex; for (int32 i = 0; i < CastleOwnerMark.Num(); ++i) { MarkHex += FString::Printf(TEXT("%02x"), static_cast<int32>(CastleOwnerMark[i])); }
	FString Base = FString::Printf(TEXT("castle result=%d state=%d left=%d owner=%s master=%s start=%04d-%02d-%02d %02d:%02d end=%04d-%02d-%02d siegeStart=%04d-%02d-%02d | reg=%d giveupRes=%d guild=%s reginfo=%d marks=%d giveUp=%d rank=%d regmark=%d | tax=%d chaos=%d store=%d money=%lld taxchg=%d type=%d rate=%d draw=%d drawMoney=%lld | ownermark=%s msgs=%d"),
		CastleSiegeResult, CastleSiegeState, CastleSiegeLeftSec, *CastleOwnerGuild, *CastleOwnerGuildMaster,
		CastleStartDate[0], CastleStartDate[1], CastleStartDate[2], CastleStartDate[3], CastleStartDate[4],
		CastleEndDate[0], CastleEndDate[1], CastleEndDate[2],
		CastleSiegeStartDate[0], CastleSiegeStartDate[1], CastleSiegeStartDate[2],
		CastleRegResult, CastleGiveUpResult, *CastleRegGuild, CastleRegInfoResult, CastleRegMarks, CastleGiveUp, CastleRegRank, CastleRegMarkResult,
		CastleTaxResult, CastleTaxChaos, CastleTaxStore, CastleMoney, CastleTaxChangeResult, CastleTaxType, CastleTaxRate, CastleDrawResult, CastleDrawMoney,
		MarkHex.IsEmpty() ? TEXT("-") : *MarkHex.Left(64), CastleMsgCount);
	const FString NpcText = AoaJoinList(CastleNpcList, 8);
	const FString RegText = AoaJoinList(CastleRegList, 8);
	const FString AtkText = AoaJoinList(CastleAttackList, 8);
	return Base + FString::Printf(TEXT(" | npcbuy=%d(%d:%d) npcrepair=%d(%d:%d hp=%d/%d) npcupgrade=%d(%d:%d t=%d v=%d) gate=%d(op=%d idx=%d) | npclist=%d[%s] reglist=%d[%s] attacklist=%d[%s]"),
		CastleNpcBuyResult, CastleNpcBuyNumber, CastleNpcBuyIndex,
		CastleNpcRepairResult, CastleNpcRepairNumber, CastleNpcRepairIndex, CastleNpcRepairHp, CastleNpcRepairMaxHp,
		CastleNpcUpgradeResult, CastleNpcUpgradeNumber, CastleNpcUpgradeIndex, CastleNpcUpgradeType, CastleNpcUpgradeValue,
		CastleGateResult, CastleGateOperate, CastleGateIndex,
		CastleNpcListResult, *NpcText, CastleRegListResult, *RegText, CastleAttackListResult, *AtkText);
}

FString UAoaGameClientSubsystem::GetShopTradeSummary() const
{
	return FString::Printf(TEXT("shoptrade buy=%d item=%d lv=%d opt=%d exc=0x%02X sell=%d money=%d count=%d"), ShopBuyResult, ShopBoughtItemId, ShopBoughtLevel, ShopBoughtOption, ShopBoughtExcellent, ShopSellResult, ShopLastMoney, ShopTradeCount);
}

FString UAoaGameClientSubsystem::GetCashShopSummary() const
{
	FString ItemsText;
	for (int32 i = 0; i < CashItems.Num() && i < 12; ++i) { if (i > 0) { ItemsText += TEXT("; "); } ItemsText += CashItems[i]; }
	FString PeriodicText;
	for (int32 i = 0; i < CashPeriodicList.Num() && i < 12; ++i) { if (i > 0) { PeriodicText += TEXT("; "); } PeriodicText += CashPeriodicList[i]; }
	return FString::Printf(TEXT("cashshop init=%d point=%d open=%d buy=%d gift=%d use=%d listCount=%d items=%d page=%d/%d script=%d.%d.%d banner=%d.%d.%d periodicCount=%d periodic=[%s] items=[%s]"),
		CashInitCount, CashPointResult, CashOpenResult, CashBuyResult, CashGiftResult, CashUseResult, CashCurPage, CashItemCount, CashCurPage, CashMaxPage,
		CashScriptVersion[0], CashScriptVersion[1], CashScriptVersion[2], CashBannerVersion[0], CashBannerVersion[1], CashBannerVersion[2],
		CashPeriodicCount, *PeriodicText, *ItemsText);
}

FString UAoaGameClientSubsystem::GetMasterStateSummary() const
{
	FString List;
	for (int32 i = 0; i < MasterSkillNodeIds.Num() && i < MasterSkillLevels.Num(); ++i) { List += FString::Printf(TEXT("%d:%d "), MasterSkillNodeIds[i], MasterSkillLevels[i]); }
	return FString::Printf(TEXT("master has=%d level=%d maxLevel=%d point=%d experience=%lld levelUps=%d skills=%d lastType=%d lastFlag=%d | %s"), bHasMasterState ? 1 : 0, MasterLevel, MasterMaxLevel, MasterPoints, MasterExperience, MasterLevelUpCount, MasterSkillNodeIds.Num(), MasterSkillResultType, MasterSkillResultFlag, *List);
}

bool UAoaGameClientSubsystem::RequestMasterLearn(int32 NodeId)
{
	// UE-CP-112: C1 08 F3 52 (PMSG_MASTER_SKILL_RECV): MasterSkill LE16@4, MasterEmpty LE16@6
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(8);
	P[0] = 0xC1; P[1] = 8; P[2] = 0xF3; P[3] = 0x52;
	P[4] = static_cast<uint8>(NodeId & 0xFF); P[5] = static_cast<uint8>((NodeId >> 8) & 0xFF);
	P[6] = 0; P[7] = 0;
	MasterSkillResultType = -1; MasterSkillResultFlag = -1;
	PendingKind = 35;
	return SendPacket(P);
}

FString UAoaGameClientSubsystem::GetCashWalletSummary() const
{
	return FString::Printf(TEXT("cashwallet has=%d result=%d wcoin_c=%lld wcoin_p=%lld goblin=%lld"), bHasCashWallet ? 1 : 0, CashPointResult, CashWCoinC, CashWCoinP, CashGoblinPoint);
}

bool UAoaGameClientSubsystem::RequestDuelStart(int32 TargetIndex, const FString& TargetName)
{
	// C1 10 AA 01 (PMSG_DUEL_START_RECV): index[2]@4, name[10]@6
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(16);
	P[0] = 0xC1; P[1] = 16; P[2] = 0xAA; P[3] = 0x01;
	P[4] = static_cast<uint8>(TargetIndex & 0xFF); P[5] = static_cast<uint8>((TargetIndex >> 8) & 0xFF);
	FTCHARToUTF8 Utf8(*TargetName);
	const int32 Copy = FMath::Min<int32>(Utf8.Length(), 10);
	if (Copy > 0) { FMemory::Memcpy(P.GetData() + 6, Utf8.Get(), Copy); }
	DuelStartResult = -1; DuelEndResult = -1;
	PendingKind = 29;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestDuelAnswer(bool bAccept, int32 TargetIndex, const FString& TargetName)
{
	// C1 11 AA 02 (PMSG_DUEL_OK_RECV): flag@4, index[2]@5, name[10]@7
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(17);
	P[0] = 0xC1; P[1] = 17; P[2] = 0xAA; P[3] = 0x02;
	P[4] = bAccept ? 1 : 0;
	P[5] = static_cast<uint8>(TargetIndex & 0xFF); P[6] = static_cast<uint8>((TargetIndex >> 8) & 0xFF);
	FTCHARToUTF8 Utf8(*TargetName);
	const int32 Copy = FMath::Min<int32>(Utf8.Length(), 10);
	if (Copy > 0) { FMemory::Memcpy(P.GetData() + 7, Utf8.Get(), Copy); }
	bDuelInvited = false;
	PendingKind = 30;
	return SendPacket(P);
}

bool UAoaGameClientSubsystem::RequestDuelEnd()
{
	// C1 04 AA 03 (CGDuelEndRecv)
	if (!EnsureConnected()) { return false; }
	TArray<uint8> P; P.SetNumZeroed(4);
	P[0] = 0xC1; P[1] = 4; P[2] = 0xAA; P[3] = 0x03;
	return SendPacket(P);
}

FString UAoaGameClientSubsystem::GetPkDuelSummary() const
{
	return FString::Printf(TEXT("pk level=%d index=%d | duel invited=%d inviteIdx=%d inviteName=%s active=%d otherIdx=%d otherName=%s startRes=%d endRes=%d scoreIdx1=%d scoreIdx2=%d score1=%d score2=%d winner=%s loser=%s round=%d"),
		PkLevel, PkIndex, bDuelInvited ? 1 : 0, DuelInviteIndex, *DuelInviteName, bDuelActive ? 1 : 0, DuelOtherIndex, *DuelOtherName,
		DuelStartResult, DuelEndResult, DuelScoreIdx1, DuelScoreIdx2, DuelScore1, DuelScore2, *DuelWinner, *DuelLoser, DuelRoundFlag);
}

FString UAoaGameClientSubsystem::GetCharacterItemsSummary() const
{
	FString Out = FString::Printf(TEXT("items=%d slot=%d extInventory=%d extWarehouse=%d applied=%d equipped=%d failed=%d | "),
		CharacterItems.Num(), LastItemsSlot, ServerExtInventory, ServerExtWarehouse, LastItemsApplied, LastItemsEquipped, LastItemsFailed);
	for (const FAoaClientItemInfo& It : CharacterItems)
	{
		Out += FString::Printf(TEXT("[slot=%d mu.%d %s x%d%s] "), It.Slot, It.ItemId, *It.Name, It.Quantity,
			It.EnhancementText.IsEmpty() ? TEXT("") : *FString::Printf(TEXT(" [%s]"), *It.EnhancementText));
	}
	return Out;
}

void UAoaGameClientSubsystem::ApplyStreamedCharacterItemsToPlayer()
{
	UWorld* W = GetWorld();
	AAoaCharacter* Player = W ? Cast<AAoaCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0)) : nullptr;
	if (!W || !Player) { return; }
	if (UAoaExpandedInventorySubsystem* Ex = W->GetSubsystem<UAoaExpandedInventorySubsystem>())
	{
		Ex->ApplyServerExt(Player, ServerExtInventory, FString());
	}
	if (UAoaWarehouseSubsystem* Wh = W->GetSubsystem<UAoaWarehouseSubsystem>())
	{
		Wh->ApplyServerExtWarehouse(Wh->ResolveAccount(Player), ServerExtWarehouse);
	}
	UAoaInventoryComponent* Inv = Player->GetInventory();
	if (!Inv) { return; }
	UAoaEquipmentComponent* Eq = Player->GetEquipment();
	// Do not echo partial equipment rows back to the server while the authoritative stream is still being applied.
	Player->SetSuppressEquipmentSync(true);
	if (Eq) { Eq->ResetForLoad(); }
	Inv->ResetForLoad();
	int32 Added = 0, Equipped = 0, Failed = 0;
	for (const FAoaClientItemInfo& It : CharacterItems)
	{
		// Astrario/CP-122: built-in UE definitions (e.g. aoa.dragon.*) carry a synthetic MuItemId and must
		// resolve through the real catalog by MuItemId, not only through the mu.<id> original naming.
		const FAoaItemDefinition* Def = FAoaItemRegistry::FindByMuId(It.ItemId);
		if (!Def && !It.DefinitionId.IsEmpty()) { Def = FAoaItemRegistry::Find(FName(*It.DefinitionId)); }
		const FName DefId = Def ? Def->DefinitionId : FAoaItemRegistry::OriginalDefinitionId(It.ItemId);
		if (!Def) { ++Failed; continue; }
		FGuid OutId;
		FAoaInvResult R;
		if (Def->IsStackable()) { R = Inv->TryAdd(DefId, FMath::Max(1, It.Quantity), -1, -1, OutId); }
		else { R = Inv->TryAddEx(DefId, It.Enhancement, -1, -1, &OutId); }
		if (!R.bSuccess) { ++Failed; continue; }
		++Added;
		// linhas 0..11 do inventario original sao slots de equipamento (0 arma, 1 escudo, 2 elmo, 3 armadura,
		// 4 calca, 5 luvas, 6 botas, 7 asas, 8..11 acessorios): equipa no slot de dominio compativel
		if (It.Slot >= 0 && It.Slot < 12 && Eq && Def->EquipSlot != EAoaEquipmentSlot::None && !Eq->HasEquipped(Def->EquipSlot))
		{
			const FAoaEquipResult EqR = Eq->TryEquip(Inv, OutId);
			if (EqR.bSuccess) { ++Equipped; }
		}
	}
	LastItemsApplied = Added;
	LastItemsEquipped = Equipped;
	LastItemsFailed = Failed;
	Player->SetSuppressEquipmentSync(false);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: stream aplicado items=%d added=%d equipped=%d failed=%d extInventory=%d extWarehouse=%d rows=%d"), CharacterItems.Num(), Added, Equipped, Failed, ServerExtInventory, ServerExtWarehouse, Inv->GetRowCount());
}

void UAoaGameClientSubsystem::DevDropSocketKeepObject()
{
	// SC-01 (dev/teste): forca a queda do socket TCP sem chamar Disconnect/HandleClientEvent;
	// o proximo Tick/PollSocket detecta GetConnectionState()!=SCS_Connected e segue o caminho real de Disconnected.
	if (Socket) { Socket->Close(); }
}

void UAoaGameClientSubsystem::Disconnect()
{
	if (Socket)
	{
		Socket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(Socket);
		Socket = nullptr;
	}
	bSocketActive = false;
	bWantsTick = false;
	RecvBuffer.Reset();
	SessionState = 0;
	CharacterItems.Reset();
	CharacterPreviews.Reset();
	bHasCharacterPreviews = false;
	CharacterPreviewsResult = -1;
	ServerExtInventory = 0;
	ServerExtWarehouse = 0;
	bHasCharacterItems = false;
	LastItemsSlot = -1;
	LastItemsEquipped = 0;
	GuildMembers.Reset();
	GuildName.Empty();
	GuildTotalScore = 0;
	GuildResult = -1;
	GuildOpResult = -1;
	GuildInviteRequesterIndex = -1;
	bHasGuildInviteRequest = false;
	bGuildManagerReady = false;
	GuildAssignResult = -1;
	bHasGuildList = false;
	GuildType = 0;
	GuildTypeResult = -1;
	GuildNumber = 0;
	UnionId = 0;
	RivalId = 0;
	WarState = 0;
	WarType = 0;
	UnionGuild.Empty();
	RivalGuild.Empty();
	WarResult = -1;
	WarDeclareGuild.Empty();
	WarDeclareType = 0;
	WarEndGuild.Empty();
	WarEndResult = -1;
	WarScoreSelf = 0;
	WarScoreOpp = 0;
	WarScoreType = 0;
	GuildViewportNumber = 0;
	GuildViewportType = 0;
	GuildViewportGuild.Empty();
	GuildViewportUnion.Empty();
	GuildViewportMark.Reset();
	GuildMark.Reset();
	GuildWarScore = 0;
	RelationType = 0;
	RelationRequestType = 0;
	RelationResult = -1;
	RelationTargetIndex = 0;
	bHasRelationRequest = false;
	RelationRequesterGuild.Empty();
	PendingRelationTargetGuild.Empty();
	UnionEntries.Reset();
	UnionListResult = -1;
	UnionListCount = 0;
	UnionRivalMemberNum = 0;
	UnionMemberNum = 0;
	UnionKickResult = -1;
	GensFamily = 0;
	GensRank = 0;
	GensSymbol = 0;
	GensContribution = 0;
	GensNextContribution = 0;
	GensInsertResult = -1;
	GensDeleteResult = -1;
	GensRewardResult = -1;
	GensViewport.Reset();
	bGensMoveDisabled = false;
	GensDisableMoveCount = 0;
	NpcTalkKind = 0;
	bNpcTalkOpen = false;
	bNpcTalkPending = false;
	NpcTalkRewardResult = -1;
	NpcTalkShopResult = -1;
	NpcTalkRequestedClass = 0;
	ShopList.Reset();
	bHasServerTeleport = false; ServerTeleportMap = -1; ServerTeleportX = 0; ServerTeleportY = 0; ServerTeleportCount = 0;
	bHasServerZen = false; ServerZenValue = 0;
	QuestWorldNpcClass = 0;
	QuestWorldContribution = 0;
	ServerCmdType = 0;
	ServerCmd1 = 0;
	ServerCmd2 = 0;
	bHasMasterState = false;
	MasterLevel = 0;
	MasterPoints = 0;
	MasterMaxLevel = 0;
	MasterLevelUpCount = 0;
	MasterSkillResultType = -1;
	MasterSkillResultFlag = -1;
	MasterExperience = 0;
	MasterSkillNodeIds.Reset();
	MasterSkillLevels.Reset();
	bHasCashWallet = false;
	CashWCoinC = 0;
	CashWCoinP = 0;
	CashGoblinPoint = 0;
	CashPointResult = -1;
	CashInitCount = 0; CashOpenResult = -1; CashBuyResult = -1; CashGiftResult = -1; CashUseResult = -1;
	CashItemCount = 0; CashPageCount = 0; CashCurPage = 0; CashMaxPage = 0;
	CashScriptVersion[0] = 0; CashScriptVersion[1] = 0; CashScriptVersion[2] = 0;
	CashBannerVersion[0] = 0; CashBannerVersion[1] = 0; CashBannerVersion[2] = 0;
	CashPeriodicCount = 0; CashItems.Reset(); CashPeriodicList.Reset();
	ShopBuyResult = -1; ShopSellResult = -1; ShopBoughtItemId = 0; ShopBoughtLevel = 0; ShopBoughtOption = 0; ShopBoughtExcellent = 0; ShopLastMoney = 0; ShopTradeCount = 0;
	CastleSiegeResult = -1; CastleSiegeState = -1; CastleSiegeLeftSec = 0; CastleOwnerGuild.Empty(); CastleOwnerGuildMaster.Empty();
	for (int32 i = 0; i < 5; ++i) { CastleStartDate[i] = 0; CastleEndDate[i] = 0; CastleSiegeStartDate[i] = 0; }
	CastleRegResult = -1; CastleGiveUpResult = -1; CastleRegGuild.Empty(); CastleRegInfoResult = -1; CastleRegMarks = 0; CastleGiveUp = 0; CastleRegRank = 0; CastleRegMarkResult = -1;
	CastleTaxResult = -1; CastleTaxChaos = 0; CastleTaxStore = 0; CastleMoney = 0; CastleTaxChangeResult = -1; CastleTaxType = 0; CastleTaxRate = 0;
	CastleDrawResult = -1; CastleDrawMoney = 0; CastleOwnerMark.Reset(); CastleMsgCount = 0;
	CastleNpcBuyResult = -1; CastleNpcBuyNumber = 0; CastleNpcBuyIndex = 0;
	CastleNpcRepairResult = -1; CastleNpcRepairNumber = 0; CastleNpcRepairIndex = 0; CastleNpcRepairHp = 0; CastleNpcRepairMaxHp = 0;
	CastleNpcUpgradeResult = -1; CastleNpcUpgradeNumber = 0; CastleNpcUpgradeIndex = 0; CastleNpcUpgradeType = 0; CastleNpcUpgradeValue = 0;
	CastleNpcListResult = -1; CastleNpcList.Reset();
	CastleGateResult = -1; CastleGateOperate = 0; CastleGateIndex = 0;
	CastleRegListResult = -1; CastleRegList.Reset();
	CastleAttackListResult = -1; CastleAttackList.Reset();
	PkIndex = 0;
	PkLevel = 0;
	bDuelInvited = false;
	DuelInviteIndex = 0;
	DuelInviteName.Empty();
	bDuelActive = false;
	DuelOtherIndex = 0;
	DuelOtherName.Empty();
	DuelStartResult = -1;
	DuelEndResult = -1;
	DuelScoreIdx1 = 0;
	DuelScoreIdx2 = 0;
	DuelScore1 = 0;
	DuelScore2 = 0;
	DuelWinner.Empty();
	DuelLoser.Empty();
	DuelRoundFlag = -1;
	LastAutoSyncSentGuild.Empty();
}

FString UAoaGameClientSubsystem::GetStatus() const
{
	return FString::Printf(TEXT("connected=%d session=%d account=%s chars=%d loginResult=%d lastResult=%d sent=%d recv=%d error=%s crypto=%d mode=%s encSent=%d encRecv=%d cryptFail=%d items=%d extInventory=%d extWarehouse=%d applied=%d equipped=%d guild=%s guildMembers=%d guildScore=%d guildOp=%d guildInvite=%d guildMgr=%d guildAssign=%d/%d gens=%d/%d/%d/%d/%d gensRes=%d/%d/%d npctalk=%d/%d/%d/%d master=%d/%d/%d/%d cash=%lld/%lld/%lld pk=%d duel=%d/%d/%d/%d"),
		Socket ? 1 : 0, SessionState, *CurrentAccount, Characters.Num(), LoginResult, LastResult, RequestsSent, ResponsesReceived, *LastError,
		bClientCryptoReady ? 1 : 0, *CryptMode, CounterEncSent, CounterEncRecv, CounterCryptFail,
		CharacterItems.Num(), ServerExtInventory, ServerExtWarehouse, LastItemsApplied, LastItemsEquipped,
		*GuildName, GuildMembers.Num(), GuildTotalScore, GuildOpResult, GuildInviteRequesterIndex, bGuildManagerReady ? 1 : 0, GuildAssignType, GuildAssignResult,
		GensFamily, GensRank, GensSymbol, GensContribution, GensNextContribution, GensInsertResult, GensDeleteResult, GensRewardResult,
		bNpcTalkOpen ? 1 : 0, NpcTalkKind, NpcTalkRewardResult, bNpcTalkPending ? 1 : 0,
		bHasMasterState ? 1 : 0, MasterLevel, MasterPoints, MasterSkillNodeIds.Num(), CashWCoinC, CashWCoinP, CashGoblinPoint,
		PkLevel, bDuelInvited ? 1 : 0, bDuelActive ? 1 : 0, DuelScore1, DuelScore2);
}

void UAoaGameClientSubsystem::Emit(EAoaGameClientEvent Ev, int32 Result)
{
	OnEvent.Broadcast(Ev, Result);
}

void UAoaGameClientSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!Socket) { return; }
	PollSocket();
	UpdateGuildAutoSync();
}

void UAoaGameClientSubsystem::UpdateGuildAutoSync()
{
	// UE-CP-089: sincronizacao automatica Social -> GameServer (sem comando manual)
	if (!bGuildAutoSyncEnabled || SessionState != 3 || !Socket) { return; }
	const double Now = FPlatformTime::Seconds();
	if (Now < NextGuildAutoSyncTime) { return; }
	UWorld* W = GetWorld();
	if (!W) { return; }
	AAoaCharacter* Player = Cast<AAoaCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0));
	if (!Player) { return; }
	UAoaSocialComponent* Social = Player->GetSocial();
	if (!Social) { return; }
	const FString LocalGuild = Social->GetGuildName();
	if (!LocalGuild.IsEmpty())
	{
		// Social tem guilda local diferente da guilda do servidor: envia criacao/atualizacao
		if (!LocalGuild.Equals(GuildName, ESearchCase::IgnoreCase) && !LocalGuild.Equals(LastAutoSyncSentGuild, ESearchCase::IgnoreCase))
		{
			if (RequestGuildCreate(LocalGuild))
			{
				LastAutoSyncSentGuild = LocalGuild;
				NextGuildAutoSyncTime = Now + 1.5;
			}
		}
		else if (LocalGuild.Equals(GuildName, ESearchCase::IgnoreCase))
		{
			LastAutoSyncSentGuild.Empty();
		}
	}
	else
	{
		// Social sem guilda e servidor ainda com guilda: envia disband
		if (!GuildName.IsEmpty() && LastAutoSyncSentGuild != TEXT("__delete__"))
		{
			if (RequestGuildDelete())
			{
				LastAutoSyncSentGuild = TEXT("__delete__");
				NextGuildAutoSyncTime = Now + 1.5;
			}
		}
		else if (GuildName.IsEmpty())
		{
			LastAutoSyncSentGuild.Empty();
		}
	}
}

void UAoaGameClientSubsystem::PollSocket()
{
	uint8 Buf[2048];
	for (int32 k = 0; k < 16; ++k)
	{
		int32 BytesRead = 0;
		if (!Socket->Recv(Buf, sizeof(Buf), BytesRead))
		{
			if (Socket->GetConnectionState() != SCS_Connected)
			{
				LastError = TEXT("conexao com GameServer encerrada");
				Disconnect();
				Emit(EAoaGameClientEvent::Disconnected, -1);
			}
			break;
		}
		if (BytesRead <= 0) { break; }
		RecvBuffer.Append(Buf, BytesRead);
	}
	ProcessBuffer();
}

void UAoaGameClientSubsystem::ProcessBuffer()
{
	int32 Offset = 0;
	while (true)
	{
		const int32 Remaining = RecvBuffer.Num() - Offset;
		if (Remaining < 3) { break; }
		const uint8* P = RecvBuffer.GetData() + Offset;
		const uint8 Type = P[0];
		int32 Size = 0;
		if (Type == 0xC1 || Type == 0xC3) { Size = P[1]; }
		else if (Type == 0xC2 || Type == 0xC4)
		{
			if (Remaining < 4) { break; }
			Size = (static_cast<int32>(P[1]) << 8) | P[2];
		}
		else { RecvBuffer.Reset(); return; }
		if (Size < 3 || Size > 16384) { RecvBuffer.Reset(); return; }
		if (Remaining < Size) { break; }
		if (Type == 0xC3 || Type == 0xC4)
		{
			if (!bClientCryptoReady || !ClientCrypt.IsLoaded())
			{
				++CounterCryptFail;
				LastError = TEXT("pacote C3/C4 recebido sem chaves do cliente");
				RecvBuffer.Reset();
				return;
			}
			TArray<uint8> Plain;
			uint8 Serial = 0;
			if (!ClientCrypt.DecodePacket(P, Size, Plain, Serial))
			{
				++CounterCryptFail;
				RecvBuffer.Reset();
				return;
			}
			if (bClientCheckSerial && static_cast<uint8>(ClientRecvSerial + 1) != Serial)
			{
				++CounterCryptFail;
				LastError = FString::Printf(TEXT("serial C3/C4 recebido invalido (%u)"), static_cast<unsigned>(Serial));
				RecvBuffer.Reset();
				return;
			}
			ClientRecvSerial = Serial;
			++CounterEncRecv;
			HandleFrame(Plain.GetData(), Plain.Num());
		}
		else
		{
			HandleFrame(P, Size);
		}
		Offset += Size;
	}
	if (Offset > 0) { RecvBuffer.RemoveAt(0, Offset); }
}

void UAoaGameClientSubsystem::HandleFrame(const uint8* P, int32 Size)
{
	++ResponsesReceived;
	if (Size < 4) { return; }
	const bool bWide = (P[0] == 0xC2 || P[0] == 0xC4);
	const int32 H = bWide ? 3 : 2;
	if (Size < H + 2) { return; }
	const uint8 Head = P[H];
	const uint8 Sub = P[H + 1];
	if (Head == 0xF1 && Sub == 0x01)
	{
		LoginResult = Size >= 5 ? P[4] : 1;
		if (LoginResult == 0) { SessionState = 2; }
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: login account=%s result=%d"), *CurrentAccount, LoginResult);
		Emit(EAoaGameClientEvent::Login, LoginResult);
		return;
	}
	// UE-CP-115: loja de NPC original (C1 32 compra: result + ItemInfo[12]; C1 33 venda: result + money LE32)
	if (!bWide && Head == 0x32 && Size >= 16)
	{
		ShopBuyResult = P[3];
		if (ShopBuyResult != 0xFF)
		{
			const uint8* B = P + 4;
			ShopBoughtItemId = static_cast<int32>(B[0]) | (static_cast<int32>(B[3] & 0x80) << 1) | (static_cast<int32>(B[5] & 0xF0) << 5);
			ShopBoughtLevel = (B[1] >> 3) & 0x0F;
			ShopBoughtOption = static_cast<int32>(B[1] & 0x03) | ((B[3] & 0x40) ? 4 : 0);
			ShopBoughtExcellent = static_cast<int32>(B[3] & 0x3F);
		}
		++ShopTradeCount;
		LastResult = ShopBuyResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: shop buy result=%d item=%d lv=%d opt=%d exc=0x%02X"), ShopBuyResult, ShopBoughtItemId, ShopBoughtLevel, ShopBoughtOption, ShopBoughtExcellent);
		Emit(EAoaGameClientEvent::NpcTalk, 0x32);
		return;
	}
	if (!bWide && Head == 0x33 && Size >= 8)
	{
		ShopSellResult = P[3];
		ShopLastMoney = static_cast<int32>(GetLE32(P + 4));
		++ShopTradeCount;
		LastResult = ShopSellResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: shop sell result=%d money=%d"), ShopSellResult, ShopLastMoney);
		Emit(EAoaGameClientEvent::NpcTalk, 0x33);
		return;
	}
	// UE-CP-118: Castle Siege listas (C2 B3 NPC DB list / C2 B4 guildas registradas / C2 B5 guildas atacantes)
	if (bWide && Head == 0xB3 && Size >= 12)
	{
		CastleNpcListResult = P[4];
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 8)), 0, 200);
		CastleNpcList.Reset();
		for (int32 i = 0; i < N && Size >= 12 + (i + 1) * 28; ++i)
		{
			const uint8* E = P + 12 + i * 28;
			CastleNpcList.Add(FString::Printf(TEXT("%d:%d:df=%d:rg=%d:maxhp=%d:hp=%d:x=%d:y=%d:live=%d"),
				static_cast<int32>(GetLE32(E + 0)), static_cast<int32>(GetLE32(E + 4)), static_cast<int32>(GetLE32(E + 8)), static_cast<int32>(GetLE32(E + 12)),
				static_cast<int32>(GetLE32(E + 16)), static_cast<int32>(GetLE32(E + 20)), static_cast<int32>(E[24]), static_cast<int32>(E[25]), static_cast<int32>(E[26])));
		}
		++CastleMsgCount; LastResult = CastleNpcListResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle npclist result=%d count=%d first=%s"), CastleNpcListResult, CastleNpcList.Num(), CastleNpcList.Num() > 0 ? *CastleNpcList[0] : TEXT("-"));
		Emit(EAoaGameClientEvent::Guild, 0xAF);
		return;
	}
	if (bWide && Head == 0xB4 && Size >= 12)
	{
		CastleRegListResult = P[4];
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 8)), 0, 100);
		CastleRegList.Reset();
		for (int32 i = 0; i < N && Size >= 12 + (i + 1) * 14; ++i)
		{
			const uint8* E = P + 12 + i * 14;
			const uint32 M = (static_cast<uint32>(E[8]) << 24) | (static_cast<uint32>(E[9]) << 16) | (static_cast<uint32>(E[10]) << 8) | static_cast<uint32>(E[11]);
			CastleRegList.Add(FString::Printf(TEXT("%s:marks=%u:giveup=%d:seq=%d"), *ReadFixed(E, 8), M, static_cast<int32>(E[12]), static_cast<int32>(E[13])));
		}
		++CastleMsgCount; LastResult = CastleRegListResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle reglist result=%d count=%d first=%s"), CastleRegListResult, CastleRegList.Num(), CastleRegList.Num() > 0 ? *CastleRegList[0] : TEXT("-"));
		Emit(EAoaGameClientEvent::Guild, 0xB0);
		return;
	}
	if (bWide && Head == 0xB5 && Size >= 12)
	{
		CastleAttackListResult = P[4];
		const int32 N = FMath::Clamp(static_cast<int32>(GetLE32(P + 8)), 0, 100);
		CastleAttackList.Reset();
		for (int32 i = 0; i < N && Size >= 12 + (i + 1) * 16; ++i)
		{
			const uint8* E = P + 12 + i * 16;
			CastleAttackList.Add(FString::Printf(TEXT("%s:side=%d:inv=%d:score=%d"), *ReadFixed(E + 2, 8), static_cast<int32>(E[0]), static_cast<int32>(E[1]), static_cast<int32>(GetLE32(E + 12))));
		}
		++CastleMsgCount; LastResult = CastleAttackListResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle attacklist result=%d count=%d first=%s"), CastleAttackListResult, CastleAttackList.Num(), CastleAttackList.Num() > 0 ? *CastleAttackList[0] : TEXT("-"));
		Emit(EAoaGameClientEvent::Guild, 0xB1);
		return;
	}
	// UE-CP-117: Castle Siege (B2:00..04/08/09/10 e B9:02)
	if (!bWide && Head == 0xB2 && Size >= 5)
	{
		auto ReadDate = [&P](int32 Off, int32* Out)
		{
			Out[0] = (static_cast<int32>(P[Off]) << 8) | P[Off + 1];
			Out[1] = P[Off + 2]; Out[2] = P[Off + 3]; Out[3] = P[Off + 4]; Out[4] = P[Off + 5];
		};
		auto ReadLE64 = [&P](int32 Off) -> int64
		{
			uint64 V = 0; for (int32 i = 7; i >= 0; --i) { V = (V << 8) | static_cast<uint64>(P[Off + i]); }
			return static_cast<int64>(V);
		};
		if (Sub == 0x00 && Size >= 46)
		{
			CastleSiegeResult = P[4]; CastleSiegeState = static_cast<int8>(P[5]);
			ReadDate(6, CastleStartDate); ReadDate(12, CastleEndDate); ReadDate(18, CastleSiegeStartDate);
			CastleOwnerGuild = ReadFixed(P + 24, 8); CastleOwnerGuildMaster = ReadFixed(P + 32, 10);
			CastleSiegeLeftSec = (static_cast<int32>(P[42]) << 24) | (static_cast<int32>(P[43]) << 16) | (static_cast<int32>(P[44]) << 8) | static_cast<int32>(P[45]);
			++CastleMsgCount; LastResult = CastleSiegeResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle state result=%d state=%d left=%d owner=%s master=%s"), CastleSiegeResult, CastleSiegeState, CastleSiegeLeftSec, *CastleOwnerGuild, *CastleOwnerGuildMaster);
			Emit(EAoaGameClientEvent::Guild, 0xA0);
			return;
		}
		if (Sub == 0x01 && Size >= 13)
		{
			CastleRegResult = P[4]; CastleRegGuild = ReadFixed(P + 5, 8); ++CastleMsgCount; LastResult = CastleRegResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle register result=%d guild=%s"), CastleRegResult, *CastleRegGuild);
			Emit(EAoaGameClientEvent::Guild, 0xA1);
			return;
		}
		if (Sub == 0x02 && Size >= 14)
		{
			CastleGiveUpResult = P[4]; CastleGiveUp = P[5]; CastleRegGuild = ReadFixed(P + 6, 8); ++CastleMsgCount; LastResult = CastleGiveUpResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle giveup result=%d giveUp=%d guild=%s"), CastleGiveUpResult, CastleGiveUp, *CastleRegGuild);
			Emit(EAoaGameClientEvent::Guild, 0xA2);
			return;
		}
		if (Sub == 0x03 && Size >= 19)
		{
			CastleRegInfoResult = P[4]; CastleRegGuild = ReadFixed(P + 5, 8); CastleRegMarks = static_cast<int32>(GetLE32(P + 13)); CastleGiveUp = P[17]; CastleRegRank = P[18];
			++CastleMsgCount; LastResult = CastleRegInfoResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle reginfo result=%d guild=%s marks=%d giveUp=%d rank=%d"), CastleRegInfoResult, *CastleRegGuild, CastleRegMarks, CastleGiveUp, CastleRegRank);
			Emit(EAoaGameClientEvent::Guild, 0xA3);
			return;
		}
		if (Sub == 0x04 && Size >= 17)
		{
			CastleRegMarkResult = P[4]; CastleRegGuild = ReadFixed(P + 5, 8); CastleRegMarks = static_cast<int32>(GetLE32(P + 13));
			++CastleMsgCount; LastResult = CastleRegMarkResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle regmark result=%d guild=%s marks=%d"), CastleRegMarkResult, *CastleRegGuild, CastleRegMarks);
			Emit(EAoaGameClientEvent::Guild, 0xA4);
			return;
		}
		if (Sub == 0x05 && Size >= 16)
		{
			CastleNpcBuyResult = P[4]; CastleNpcBuyNumber = static_cast<int32>(GetLE32(P + 8)); CastleNpcBuyIndex = static_cast<int32>(GetLE32(P + 12));
			++CastleMsgCount; LastResult = CastleNpcBuyResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle npcbuy result=%d number=%d index=%d"), CastleNpcBuyResult, CastleNpcBuyNumber, CastleNpcBuyIndex);
			Emit(EAoaGameClientEvent::Guild, 0xAB);
			return;
		}
		if (Sub == 0x06 && Size >= 24)
		{
			CastleNpcRepairResult = P[4]; CastleNpcRepairNumber = static_cast<int32>(GetLE32(P + 8)); CastleNpcRepairIndex = static_cast<int32>(GetLE32(P + 12));
			CastleNpcRepairHp = static_cast<int32>(GetLE32(P + 16)); CastleNpcRepairMaxHp = static_cast<int32>(GetLE32(P + 20));
			++CastleMsgCount; LastResult = CastleNpcRepairResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle npcrepair result=%d number=%d index=%d hp=%d maxhp=%d"), CastleNpcRepairResult, CastleNpcRepairNumber, CastleNpcRepairIndex, CastleNpcRepairHp, CastleNpcRepairMaxHp);
			Emit(EAoaGameClientEvent::Guild, 0xAC);
			return;
		}
		if (Sub == 0x07 && Size >= 24)
		{
			CastleNpcUpgradeResult = P[4]; CastleNpcUpgradeNumber = static_cast<int32>(GetLE32(P + 8)); CastleNpcUpgradeIndex = static_cast<int32>(GetLE32(P + 12));
			CastleNpcUpgradeType = static_cast<int32>(GetLE32(P + 16)); CastleNpcUpgradeValue = static_cast<int32>(GetLE32(P + 20));
			++CastleMsgCount; LastResult = CastleNpcUpgradeResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle npcupgrade result=%d number=%d index=%d type=%d value=%d"), CastleNpcUpgradeResult, CastleNpcUpgradeNumber, CastleNpcUpgradeIndex, CastleNpcUpgradeType, CastleNpcUpgradeValue);
			Emit(EAoaGameClientEvent::Guild, 0xAD);
			return;
		}
		if (Sub == 0x12 && Size >= 8)
		{
			CastleGateResult = P[4]; CastleGateOperate = P[5]; CastleGateIndex = (static_cast<int32>(P[6]) << 8) | static_cast<int32>(P[7]);
			++CastleMsgCount; LastResult = CastleGateResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle gate result=%d operate=%d index=%d"), CastleGateResult, CastleGateOperate, CastleGateIndex);
			Emit(EAoaGameClientEvent::Guild, 0xAE);
			return;
		}
		if (Sub == 0x08 && Size >= 15)
		{
			CastleTaxResult = P[4]; CastleTaxChaos = P[5]; CastleTaxStore = P[6]; CastleMoney = ReadLE64(7);
			++CastleMsgCount; LastResult = CastleTaxResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle taxinfo result=%d chaos=%d store=%d money=%lld"), CastleTaxResult, CastleTaxChaos, CastleTaxStore, CastleMoney);
			Emit(EAoaGameClientEvent::Guild, 0xA8);
			return;
		}
		if (Sub == 0x09 && Size >= 10)
		{
			CastleTaxChangeResult = P[4]; CastleTaxType = P[5];
			CastleTaxRate = (static_cast<int32>(P[6]) << 24) | (static_cast<int32>(P[7]) << 16) | (static_cast<int32>(P[8]) << 8) | static_cast<int32>(P[9]);
			++CastleMsgCount; LastResult = CastleTaxChangeResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle taxchange result=%d type=%d rate=%d"), CastleTaxChangeResult, CastleTaxType, CastleTaxRate);
			Emit(EAoaGameClientEvent::Guild, 0xA9);
			return;
		}
		if (Sub == 0x10 && Size >= 13)
		{
			CastleDrawResult = P[4]; CastleDrawMoney = ReadLE64(5); ++CastleMsgCount; LastResult = CastleDrawResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle drawout result=%d money=%lld"), CastleDrawResult, CastleDrawMoney);
			Emit(EAoaGameClientEvent::Guild, 0xAA);
			return;
		}
		return;
	}
	if (!bWide && Head == 0xB9 && Size >= 4 && Sub == 0x02 && Size >= 36)
	{
		CastleOwnerMark.Reset();
		CastleOwnerMark.Append(P + 4, 32);
		++CastleMsgCount; LastResult = 0;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: castle ownermark bytes=32"));
		Emit(EAoaGameClientEvent::Guild, 0xB9);
		return;
	}
	// ---- protocolo de guilda (heads top-level originais do MU S6 + nome 16 chars)
	if (Head == 0x50)
	{
		// C1 05 50: pedido de entrada recebido pelo mestre (index[2]@3..4 = GuildIndex do requisitante)
		if (Size >= 5)
		{
			GuildInviteRequesterIndex = static_cast<int32>(P[3] | (P[4] << 8));
			bHasGuildInviteRequest = true;
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild join request from index=%d"), GuildInviteRequesterIndex);
			Emit(EAoaGameClientEvent::Guild, 0);
		}
		return;
	}
	if (Head == 0x51)
	{
		// C1 04 51: result@3 (1 aceito na guilda, 0 recusado/erro)
		GuildOpResult = Size >= 4 ? P[3] : 1;
		LastResult = GuildOpResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild result=%d"), GuildOpResult);
		Emit(EAoaGameClientEvent::Guild, GuildOpResult);
		return;
	}
	if (Head == 0x52)
	{
		if (!bWide) { return; }
		GuildMembers.Reset();
		GuildResult = Size >= 5 ? P[4] : 0;
		const int32 Count = Size >= 6 ? P[5] : 0;
		GuildTotalScore = Size >= 12 ? static_cast<int32>(GetLE32(P + 8)) : 0;
		for (int32 i = 0; i < Count; ++i)
		{
			const int32 O = 56 + i * 24;
			if (O + 24 > Size) { break; }
			FAoaClientGuildMember M;
			M.Name = ReadFixed(P + O, 16);
			M.Number = P[O + 16];
			M.bConnected = P[O + 17] != 0;
			M.Status = P[O + 18];
			M.Rank = M.Status >= 128 ? 2 : (M.Status >= 32 ? 1 : 0);
			M.Level = static_cast<int32>(GetLE32(P + O + 20));
			if (!M.Name.IsEmpty()) { GuildMembers.Add(MoveTemp(M)); }
		}
		GuildName.Empty();
		const int32 ExtOff = 56 + Count * 24;
		if (ExtOff + 9 <= Size) { GuildName = ReadFixed(P + ExtOff, 9); }
		// UE-CP-089: extensao guildType/guildNumber/unionId/rivalId/warState/warType/unionGuild[9]/rivalGuild[9]
		if (ExtOff + 9 + 42 <= Size)
		{
			const int32 E = ExtOff + 9;
			GuildType = static_cast<int32>(GetLE32(P + E + 0));
			GuildNumber = static_cast<int32>(GetLE32(P + E + 4));
			UnionId = static_cast<int32>(GetLE32(P + E + 8));
			RivalId = static_cast<int32>(GetLE32(P + E + 12));
			WarState = static_cast<int32>(GetLE32(P + E + 16));
			WarType = static_cast<int32>(GetLE32(P + E + 20));
			UnionGuild = ReadFixed(P + E + 24, 9);
			RivalGuild = ReadFixed(P + E + 33, 9);
		}
		// UE-CP-090: extensao warScore LE32 @+42 e Mark[32] @+46 (total 78 B)
		if (ExtOff + 9 + 78 <= Size)
		{
			const int32 E = ExtOff + 9;
			GuildWarScore = static_cast<int32>(GetLE32(P + E + 42));
			GuildMark.SetNumZeroed(32);
			FMemory::Memcpy(GuildMark.GetData(), P + E + 46, 32);
		}
		else
		{
			GuildWarScore = 0;
			GuildMark.Reset();
		}
		if (GuildResult != 1) { GuildWarScore = 0; GuildMark.Reset(); }
		bHasGuildList = true;
		LastResult = GuildResult;
		// sincronizacao automatica com o SocialComponent local (UE-CP-088)
		if (UWorld* W = GetWorld())
		{
			if (AAoaCharacter* Player = Cast<AAoaCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0)))
			{
				if (UAoaSocialComponent* Social = Player->GetSocial())
				{
					FAoaGuildRecordWire Rec;
					Rec.GuildName = GuildName;
					Rec.Score = GuildTotalScore;
					for (const FAoaClientGuildMember& M : GuildMembers)
					{
						FAoaGuildMemberWire W2; W2.Name = M.Name; W2.Level = M.Level; W2.Rank = M.Rank; W2.bOnline = M.bConnected;
						if (M.Rank >= 2 && Rec.Master.IsEmpty()) { Rec.Master = M.Name; }
						Rec.Members.Add(MoveTemp(W2));
					}
					if (GuildResult != 1 || Rec.GuildName.IsEmpty() || Rec.Members.Num() == 0)
					{
						Rec.GuildName.Empty(); Rec.Members.Empty();
					}
					else
					{
						// UE-CP-102: propaga marca 8x8 e relacao (uniao/rival) recebidas no 0x52 para o Social local/HUD
						Rec.GuildType = GuildType; Rec.GuildNumber = GuildNumber; Rec.UnionId = UnionId; Rec.RivalId = RivalId;
						Rec.WarState = WarState; Rec.WarType = WarType; Rec.UnionGuild = UnionGuild; Rec.RivalGuild = RivalGuild;
						Rec.WarScore = GuildWarScore; Rec.Mark = GuildMark;
					}
					Social->ApplyGuildSyncRecord(Rec);
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild list result=%d guild=%s members=%d score=%d"), GuildResult, *GuildName, GuildMembers.Num(), GuildTotalScore);
		Emit(EAoaGameClientEvent::Guild, GuildResult);
		return;
	}
	if (Head == 0x53)
	{
		// C1 04 53: result@3 (0 ok)
		GuildOpResult = Size >= 4 ? P[3] : 1;
		LastResult = GuildOpResult;
		if (GuildOpResult == 0)
		{
			GuildMembers.Reset(); GuildName.Empty(); GuildTotalScore = 0; GuildResult = 0;
			GuildMark.Reset(); GuildWarScore = 0; UnionId = 0; UnionGuild.Empty(); RivalId = 0; RivalGuild.Empty(); WarState = 0; WarType = 0;
			if (UWorld* W = GetWorld())
			{
				if (AAoaCharacter* Player = Cast<AAoaCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0)))
				{
					if (UAoaSocialComponent* Social = Player->GetSocial()) { FAoaGuildRecordWire Empty; Social->ApplyGuildSyncRecord(Empty); }
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild delete result=%d"), GuildOpResult);
		Emit(EAoaGameClientEvent::Guild, GuildOpResult);
		return;
	}
	if (Head == 0x54)
	{
		// C1 04 54: resposta do mestre a solicitacao de criacao (apenas eco/estado)
		GuildOpResult = Size >= 4 ? P[3] : 1;
		Emit(EAoaGameClientEvent::Guild, GuildOpResult);
		return;
	}
	if (Head == 0x55)
	{
		// C1 04 55: GuildMasterManagerRun (servidor autoriza o envio de 0x55 GuildMasterInfoSave)
		bGuildManagerReady = true;
		LastResult = 0;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild master manager ready"));
		Emit(EAoaGameClientEvent::Guild, 0);
		return;
	}
	if (Head == 0x56)
	{
		// C1 05 56: result@3 (0 ok) | guildType@4
		GuildOpResult = Size >= 4 ? P[3] : 1;
		LastResult = GuildOpResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild create result=%d type=%d"), GuildOpResult, Size >= 5 ? P[4] : 0);
		Emit(EAoaGameClientEvent::Guild, GuildOpResult);
		return;
	}
	if (Head == 0xE1)
	{
		// C1 21 E1: type@3 | result@4 | name[16]@5..20
		if (Size >= 21)
		{
			GuildAssignType = P[3];
			GuildAssignResult = P[4];
			GuildAssignTarget = ReadFixed(P + 5, 16);
			LastResult = GuildAssignResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild assign type=%d result=%d target=%s"), GuildAssignType, GuildAssignResult, *GuildAssignTarget);
			Emit(EAoaGameClientEvent::Guild, GuildAssignResult);
		}
		return;
	}
	if (Head == 0xE2)
	{
		// C1 05 E2: btGuildType@3 | btResult@4
		if (Size >= 5)
		{
			GuildTypeResult = P[4];
			if (GuildTypeResult == 0) { GuildType = P[3]; }
			LastResult = GuildTypeResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild type=%d result=%d"), P[3], GuildTypeResult);
			Emit(EAoaGameClientEvent::Guild, GuildTypeResult);
		}
		return;
	}
	if (Head == 0x60)
	{
		// C1 04 60: resultado de requisicao de guerra / aceite/recusa
		if (Size >= 4)
		{
			WarResult = P[3]; GuildOpResult = WarResult; LastResult = WarResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild war result=%d"), WarResult);
			Emit(EAoaGameClientEvent::Guild, WarResult);
		}
		return;
	}
	if (Head == 0x62)
	{
		// C1 13 62 (PMSG_GUILDWAR_DECLARE): GuildName[8]@3..10 | Type@11 | TeamCode@12
		if (Size >= 13)
		{
			WarDeclareGuild = ReadFixed(P + 3, 8);
			WarDeclareType = P[11];
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild war declare from=%s type=%d team=%d"), *WarDeclareGuild, WarDeclareType, P[12]);
			Emit(EAoaGameClientEvent::Guild, 0);
		}
		return;
	}
	if (Head == 0x63)
	{
		// C1 12 63 (PMSG_GUILD_WAR_END_SEND): result@3 | GuildName[8]@4..11
		if (Size >= 12)
		{
			WarEndResult = P[3];
			WarEndGuild = ReadFixed(P + 4, 8);
			LastResult = WarEndResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild war end result=%d guild=%s"), WarEndResult, *WarEndGuild);
			Emit(EAoaGameClientEvent::Guild, WarEndResult);
		}
		return;
	}
	if (Head == 0x64)
	{
		// C1 06 64 (PMSG_GUILD_WAR_SCORE_SEND): score[2]@3..4 | type@5
		if (Size >= 6)
		{
			WarScoreSelf = P[3]; WarScoreOpp = P[4]; WarScoreType = P[5];
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild war score %d x %d type=%d"), WarScoreSelf, WarScoreOpp, WarScoreType);
			Emit(EAoaGameClientEvent::Guild, 0);
		}
		return;
	}
	if (Head == 0x66)
	{
		// C1 60 66 (PMSG_ANS_GUILDVIEWPORT): GuildNumber@4 | type@8 | UnionName[8]@9..16 | GuildName[8]@17..24 | Mark[32]@25..56
		if (Size >= 57)
		{
			GuildViewportNumber = static_cast<int32>(GetLE32(P + 4));
			GuildViewportType = P[8];
			GuildViewportUnion = ReadFixed(P + 9, 8);
			GuildViewportGuild = ReadFixed(P + 17, 8);
			GuildViewportMark.SetNumZeroed(32);
			FMemory::Memcpy(GuildViewportMark.GetData(), P + 25, 32);
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild viewport number=%d guild=%s type=%d union=%s mark=%s"), GuildViewportNumber, *GuildViewportGuild, GuildViewportType, *GuildViewportUnion, *GetGuildViewportMarkHex());
			Emit(EAoaGameClientEvent::Guild, 0);
		}
		return;
	}
	if (Head == 0xE5)
	{
		// C1 07 E5 (PMSG_RELATIONSHIP_JOIN_BREAKOFF_REQ): RelationType@3 | RequestType@4 | TargetIndexH@5 | TargetIndexL@6
		// UE-CP-116: extensao opcional guildName[16]@7 quando o pedido foi resolvido por nome (Size >= 23)
		if (!bWide && Size >= 7)
		{
			RelationType = P[3]; RelationRequestType = P[4];
			RelationTargetIndex = (P[5] << 8) | P[6];
			RelationRequesterGuild = (Size >= 23) ? ReadFixed(P + 7, 16) : FString();
			PendingRelationTargetGuild = RelationRequesterGuild;
			bHasRelationRequest = true;
			LastResult = 0;
			// registra pendencia local no Social (janela Guild mostra "pendentes")
			if (RelationRequestType == 1 && !RelationRequesterGuild.IsEmpty())
			{
				if (AAoaCharacter* Player = Cast<AAoaCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0)))
				{
					if (UAoaSocialComponent* Social = Player->GetSocial())
					{
						if (!RelationRequesterGuild.Equals(Social->GetGuildName(), ESearchCase::IgnoreCase))
						{
							Social->ProposeGuildAlliance(Social->GetPlayerName(), RelationRequesterGuild, 0);
						}
					}
				}
			}
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild relation request relation=%d request=%d from=%d requesterGuild=%s"), RelationType, RelationRequestType, RelationTargetIndex, *RelationRequesterGuild);
			Emit(EAoaGameClientEvent::Guild, 0);
		}
		return;
	}
	if (Head == 0xE6)
	{
		// C1 08 E6 (PMSG_RELATIONSHIP_JOIN_BREAKOFF_ANS): RelationType@3 | RequestType@4 | Result@5 | TargetIndexH@6 | TargetIndexL@7
		if (!bWide && Size >= 8)
		{
			RelationType = P[3]; RelationRequestType = P[4]; RelationResult = P[5];
			RelationTargetIndex = (P[6] << 8) | P[7];
			const bool bHadPending = bHasRelationRequest;
			const FString OtherGuild = PendingRelationTargetGuild;
			// UE-CP-116: sincroniza o Social local (janela Guild) com o resultado do handshake E5/E6
			if (AAoaCharacter* Player = Cast<AAoaCharacter>(UGameplayStatics::GetPlayerCharacter(GetWorld(), 0)))
			{
				if (UAoaSocialComponent* Social = Player->GetSocial())
				{
					const FString Me = Social->GetPlayerName();
					if (RelationResult == 0 && !OtherGuild.IsEmpty() && !OtherGuild.Equals(Social->GetGuildName(), ESearchCase::IgnoreCase))
					{
						if (RelationRequestType == 1 && RelationType == 1)
						{
							Social->ProposeGuildAlliance(Me, OtherGuild, 0);
							Social->AnswerGuildAlliance(Me, true);
						}
						else if (RelationRequestType == 1 && RelationType == 2)
						{
							Social->DeclareGuildRival(Me, OtherGuild, 0);
						}
						else if (RelationRequestType == 2)
						{
							Social->RemoveGuildRelation(Me, OtherGuild);
						}
					}
					else if (RelationResult != 0 && (bHadPending || !RelationRequesterGuild.IsEmpty()))
					{
						Social->AnswerGuildAlliance(Me, false);
					}
				}
			}
			if (RelationResult == 0 || bHadPending) { bHasRelationRequest = false; }
			if (RelationResult != 0) { RelationRequesterGuild.Empty(); }
			PendingRelationTargetGuild.Empty();
			LastResult = RelationResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: guild relation ans relation=%d request=%d result=%d target=%d otherGuild=%s"), RelationType, RelationRequestType, RelationResult, RelationTargetIndex, *OtherGuild);
			Emit(EAoaGameClientEvent::Guild, RelationResult);
		}
		return;
	}
	if (Head == 0xE9 && bWide)
	{
		// C2 0xE9 (PMSG_UNIONLIST_COUNT 8 B + N x PMSG_UNIONLIST 41 B + 8 B padding): count@4, result@5, rivalMemberNum@6, unionMemberNum@7
		if (Size >= 8)
		{
			UnionListCount = P[4]; UnionListResult = P[5]; UnionRivalMemberNum = P[6]; UnionMemberNum = P[7];
			UnionEntries.Reset();
			for (int32 i = 0; i < UnionListCount; ++i)
			{
				const int32 O = 8 + i * 41;
				if (O + 41 > Size) { break; }
				FAoaClientUnionEntry E;
				E.MemberNum = P[O];
				E.Mark.SetNumZeroed(32);
				FMemory::Memcpy(E.Mark.GetData(), P + O + 1, 32);
				E.Guild = ReadFixed(P + O + 33, 8);
				if (!E.Guild.IsEmpty()) { UnionEntries.Add(MoveTemp(E)); }
			}
			LastResult = UnionListResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: union list result=%d count=%d entries=%d"), UnionListResult, UnionListCount, UnionEntries.Num());
			Emit(EAoaGameClientEvent::Guild, UnionListResult);
		}
		return;
	}
	if (Head == 0xEB)
	{
		// C1 08 EB 01 (PMSG_KICKOUT_UNIONMEMBER_RESULT): result@4, requestType@5, relationType@6
		if (!bWide && Size >= 7 && P[3] == 0x01)
		{
			UnionKickResult = P[4];
			RelationRequestType = P[5]; RelationType = P[6];
			LastResult = UnionKickResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: union kick result=%d"), UnionKickResult);
			Emit(EAoaGameClientEvent::Guild, UnionKickResult);
		}
		return;
	}
	// UE-CP-101: duelo original (C1 AA 01/02/03/04/0C/0D)
	if (!bWide && Head == 0xAA)
	{
		if (Sub == 0x01 && Size >= 17)
		{
			DuelStartResult = P[4];
			DuelOtherIndex = static_cast<int32>(P[5] | (P[6] << 8));
			DuelOtherName = ReadFixed(P + 7, 10);
			if (DuelStartResult == 0) { bDuelActive = true; bDuelInvited = false; }
			else { bDuelActive = false; }
			LastResult = DuelStartResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: duel start result=0x%02X other=%d(%s)"), DuelStartResult, DuelOtherIndex, *DuelOtherName);
			Emit(EAoaGameClientEvent::Duel, DuelStartResult);
			return;
		}
		if (Sub == 0x02 && Size >= 16)
		{
			DuelInviteIndex = static_cast<int32>(P[4] | (P[5] << 8));
			DuelInviteName = ReadFixed(P + 6, 10);
			bDuelInvited = true;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: duel invite from %d(%s)"), DuelInviteIndex, *DuelInviteName);
			Emit(EAoaGameClientEvent::Duel, 0);
			return;
		}
		if (Sub == 0x03 && Size >= 5)
		{
			DuelEndResult = P[4];
			bDuelActive = false;
			LastResult = DuelEndResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: duel end result=%d"), DuelEndResult);
			Emit(EAoaGameClientEvent::Duel, DuelEndResult);
			return;
		}
		if (Sub == 0x04 && Size >= 10)
		{
			DuelScoreIdx1 = static_cast<int32>(P[4] | (P[5] << 8));
			DuelScoreIdx2 = static_cast<int32>(P[6] | (P[7] << 8));
			DuelScore1 = P[8];
			DuelScore2 = P[9];
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: duel score %d=%d %d=%d"), DuelScoreIdx1, DuelScore1, DuelScoreIdx2, DuelScore2);
			Emit(EAoaGameClientEvent::Duel, DuelScore1);
			return;
		}
		if (Sub == 0x0C && Size >= 24)
		{
			DuelWinner = ReadFixed(P + 4, 10);
			DuelLoser = ReadFixed(P + 14, 10);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: duel win winner=%s loser=%s"), *DuelWinner, *DuelLoser);
			Emit(EAoaGameClientEvent::Duel, 0);
			return;
		}
		if (Sub == 0x0D && Size >= 5)
		{
			DuelRoundFlag = P[4];
			Emit(EAoaGameClientEvent::Duel, DuelRoundFlag);
			return;
		}
		return;
	}
	// UE-CP-114: Cash Shop original C1 D2 00/02/03/04/06/0B/0C/0D/0E/11/12/15
	if (!bWide && Head == 0xD2 && Size >= 4 && Sub != 0x01)
	{
		if (Sub == 0x00)
		{
			++CashInitCount;
			Emit(EAoaGameClientEvent::CashShop, 0);
			return;
		}
		if (Sub == 0x02 && Size >= 5) { CashOpenResult = P[4]; LastResult = CashOpenResult; Emit(EAoaGameClientEvent::CashShop, 2); return; }
		if (Sub == 0x03 && Size >= 5) { CashBuyResult = P[4]; LastResult = CashBuyResult; UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: cashshop buy result=%d"), CashBuyResult); Emit(EAoaGameClientEvent::CashShop, 3); return; }
		if (Sub == 0x04 && Size >= 5) { CashGiftResult = P[4]; LastResult = CashGiftResult; UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: cashshop gift result=%d"), CashGiftResult); Emit(EAoaGameClientEvent::CashShop, 4); return; }
		if (Sub == 0x06 && Size >= 12)
		{
			CashItemCount = static_cast<int32>(P[4] | (P[5] << 8));
			CashPageCount = static_cast<int32>(P[6] | (P[7] << 8));
			CashCurPage = static_cast<int32>(P[8] | (P[9] << 8));
			CashMaxPage = static_cast<int32>(P[10] | (P[11] << 8));
			CashItems.Reset();
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: cashshop item num count=%d pageCount=%d page=%d/%d"), CashItemCount, CashPageCount, CashCurPage, CashMaxPage);
			Emit(EAoaGameClientEvent::CashShop, 6);
			return;
		}
		if (Sub == 0x0B && Size >= 5) { CashUseResult = P[4]; LastResult = CashUseResult; UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: cashshop use result=%d"), CashUseResult); Emit(EAoaGameClientEvent::CashShop, 0x0B); return; }
		if (Sub == 0x0C && Size >= 10)
		{
			CashScriptVersion[0] = P[4] | (P[5] << 8); CashScriptVersion[1] = P[6] | (P[7] << 8); CashScriptVersion[2] = P[8] | (P[9] << 8);
			Emit(EAoaGameClientEvent::CashShop, 0x0C);
			return;
		}
		if (Sub == 0x15 && Size >= 10)
		{
			CashBannerVersion[0] = P[4] | (P[5] << 8); CashBannerVersion[1] = P[6] | (P[7] << 8); CashBannerVersion[2] = P[8] | (P[9] << 8);
			Emit(EAoaGameClientEvent::CashShop, 0x15);
			return;
		}
		if (Sub == 0x0D && Size >= 33)
		{
			double Coin = 0.0; FMemory::Memcpy(&Coin, P + 24, 8);
			CashItems.Add(FString::Printf(TEXT("type=83 code=%u/%u pkg=%u base=%u main=%u coin=%.2f ptype=%d"), GetLE32(P + 4), GetLE32(P + 8), GetLE32(P + 12), GetLE32(P + 16), GetLE32(P + 20), Coin, static_cast<int32>(P[32])));
			LastResult = 0;
			Emit(EAoaGameClientEvent::CashShop, 0x0D);
			return;
		}
		if (Sub == 0x0E && Size >= 244)
		{
			double Coin = 0.0; FMemory::Memcpy(&Coin, P + 24, 8);
			CashItems.Add(FString::Printf(TEXT("type=71 code=%u/%u pkg=%u base=%u main=%u coin=%.2f ptype=%d giftName=%s giftText=%s"), GetLE32(P + 4), GetLE32(P + 8), GetLE32(P + 12), GetLE32(P + 16), GetLE32(P + 20), Coin, static_cast<int32>(P[32]), *ReadFixed(P + 33, 11), *ReadFixed(P + 44, 200).Left(40)));
			LastResult = 0;
			Emit(EAoaGameClientEvent::CashShop, 0x0E);
			return;
		}
		if (Sub == 0x11 && Size >= 5) { CashPeriodicCount = P[4]; CashPeriodicList.Reset(); Emit(EAoaGameClientEvent::CashShop, 0x11); return; }
		if (Sub == 0x12 && Size >= 12)
		{
			CashPeriodicList.Add(FString::Printf(TEXT("index=%d slot=%d time=%u"), static_cast<int32>(P[4] | (P[5] << 8)), static_cast<int32>(P[6] | (P[7] << 8)), GetLE32(P + 8)));
			Emit(EAoaGameClientEvent::CashShop, 0x12);
			return;
		}
	}
	// UE-CP-100: CashShop pontos (C1 2D D2 01 PMSG_CASH_SHOP_POINT_SEND: result@4, double WCoinC[2]@5, double WCoinP[2]@21, double GoblinPoint@37)
	if (!bWide && Head == 0xD2 && Size >= 45 && Sub == 0x01)
	{
		CashPointResult = P[4];
		double WC0 = 0.0, WC1 = 0.0, WP0 = 0.0, WP1 = 0.0, GP = 0.0;
		FMemory::Memcpy(&WC0, P + 5, 8); FMemory::Memcpy(&WC1, P + 13, 8);
		FMemory::Memcpy(&WP0, P + 21, 8); FMemory::Memcpy(&WP1, P + 29, 8);
		FMemory::Memcpy(&GP, P + 37, 8);
		CashWCoinC = static_cast<int64>(FMath::RoundToDouble(WC0));
		CashWCoinP = static_cast<int64>(FMath::RoundToDouble(WP0));
		CashGoblinPoint = static_cast<int64>(FMath::RoundToDouble(GP));
		bHasCashWallet = CashPointResult == 0;
		LastResult = CashPointResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: cashshop wallet result=%d wcoin_c=%.0f wcoin_p=%.0f goblin=%.0f"), CashPointResult, WC0, WP0, GP);
		Emit(EAoaGameClientEvent::CashShop, CashPointResult);
		return;
	}
	// UE-CP-113: C2 31 (PMSG_SHOP_ITEM_LIST_SEND): type@4, count@5, entradas 13 B (slot + ItemInfo[12])
	if (bWide && Head == 0x31 && Size >= 6)
	{
		const int32 Count = P[5];
		ShopList.Reset();
		for (int32 i = 0; i < Count; ++i)
		{
			const int32 O = 6 + i * 13;
			if (O + 13 > Size) { break; }
			const uint8* B = P + O + 1;
			FAoaShopListItem S;
			S.Slot = P[O];
			const int32 Idx = static_cast<int32>(B[0]) | (static_cast<int32>(B[3] & 0x80) << 1) | (static_cast<int32>(B[5] & 0xF0) << 5);
			S.ItemId = Idx;
			S.Level = (B[1] >> 3) & 0x0F;
			S.Skill = (B[1] & 0x80) ? 1 : 0;
			S.Luck = (B[1] & 0x04) ? 1 : 0;
			S.Option = static_cast<int32>(B[1] & 0x03) | ((B[3] & 0x40) ? 4 : 0);
			S.Excellent = static_cast<int32>(B[3] & 0x3F);
			ShopList.Add(S);
		}
		LastResult = 0;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: shop list count=%d"), ShopList.Num());
		Emit(EAoaGameClientEvent::NpcTalk, 31);
		return;
	}
	// UE-CP-099: NpcTalk - C1 0B 30 (PMSG_NPC_TALK_SEND result/level[7]) e C1 0A F9 01 (PMSG_QUEST_WORLD_NPC_TALK_SEND: mordomos Gens)
	if (!bWide && Head == 0x30 && Size >= 5)
	{
		NpcTalkShopResult = P[3];
		LastResult = NpcTalkShopResult;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: npctalk shop talk result=%d"), NpcTalkShopResult);
		Emit(EAoaGameClientEvent::NpcTalk, NpcTalkShopResult);
		return;
	}
	if (!bWide && Head == 0xF9 && Size >= 10 && Sub == 0x01)
	{
		QuestWorldNpcClass = static_cast<int32>(P[4] | (P[5] << 8));
		QuestWorldContribution = static_cast<int32>(GetLE32(P + 6));
		NpcTalkKind = 3;
		bNpcTalkOpen = true;
		bNpcTalkPending = false;
		NpcTalkRewardResult = -1;
		LastResult = 0;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: npctalk quest world (mordomo Gens) class=%d contribution=%d"), QuestWorldNpcClass, QuestWorldContribution);
		Emit(EAoaGameClientEvent::NpcTalk, 0);
		return;
	}
	if (Head == 0xF8)
	{
		// UE-CP-097: Gens (PSBMSG 0xF8) - 02 insert result, 04 delete result, 07 member, 0A reward result
		if (Sub == 0x02 && Size >= 6)
		{
			GensInsertResult = P[4];
			if (GensInsertResult == 0) { GensFamily = P[5]; }
			LastResult = GensInsertResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: gens insert result=%d family=%d"), GensInsertResult, GensFamily);
			Emit(EAoaGameClientEvent::Gens, GensInsertResult);
		}
		else if (Sub == 0x04 && Size >= 5)
		{
			GensDeleteResult = P[4];
			if (GensDeleteResult == 0) { GensFamily = 0; GensRank = 0; GensSymbol = 0; GensContribution = 0; GensNextContribution = 0; }
			LastResult = GensDeleteResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: gens delete result=%d"), GensDeleteResult);
			Emit(EAoaGameClientEvent::Gens, GensDeleteResult);
		}
		else if (Sub == 0x07 && Size >= 24)
		{
			GensFamily = static_cast<int32>(GetLE32(P + 4));
			GensRank = static_cast<int32>(GetLE32(P + 8));
			GensSymbol = static_cast<int32>(GetLE32(P + 12));
			GensContribution = static_cast<int32>(GetLE32(P + 16));
			GensNextContribution = static_cast<int32>(GetLE32(P + 20));
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: gens member family=%d rank=%d symbol=%d contribution=%d next=%d"), GensFamily, GensRank, GensSymbol, GensContribution, GensNextContribution);
			Emit(EAoaGameClientEvent::Gens, 0);
		}
		else if (Sub == 0x0A && Size >= 5)
		{
			GensRewardResult = P[4];
			LastResult = GensRewardResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: gens reward result=%d"), GensRewardResult);
			Emit(EAoaGameClientEvent::Gens, GensRewardResult);
		}
		else if (Sub == 0x05 && Size >= 6)
		{
			// UE-CP-111: C2 <size> F8 05 count [family(1) indexHB(1) indexLB(1) pad(1) rank(4) symbol(4) contribution(4)] * count
			const int32 Count = P[5];
			int32 Changed = 0;
			for (int32 i = 0; i < Count; ++i)
			{
				const int32 O = 6 + i * 16;
				if (O + 16 > Size) { break; }
				const int32 Fam = P[O];
				const int32 Idx = (static_cast<int32>(P[O + 1]) << 8) | P[O + 2];
				const int32 Rank = static_cast<int32>(GetLE32(P + O + 4));
				const int32 Sym = static_cast<int32>(GetLE32(P + O + 8));
				const int32 Contrib = static_cast<int32>(GetLE32(P + O + 12));
				int32 Found = INDEX_NONE;
				for (int32 k = 0; k < GensViewport.Num(); ++k) { if (GensViewport[k].Index == Idx) { Found = k; break; } }
				if (Fam == 0)
				{
					if (Found != INDEX_NONE) { GensViewport.RemoveAt(Found); ++Changed; }
				}
				else
				{
					FAoaGensViewportEntry E;
					E.Family = Fam; E.Index = Idx; E.Rank = Rank; E.Symbol = Sym; E.Contribution = Contrib;
					if (Found != INDEX_NONE) { GensViewport[Found] = E; } else { GensViewport.Add(E); }
					++Changed;
				}
			}
			LastResult = GensViewport.Num();
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: gens viewport count=%d changed=%d total=%d"), Count, Changed, GensViewport.Num());
			Emit(EAoaGameClientEvent::Gens, 5);
		}
		else if (Sub == 0x08 && Size >= 4)
		{
			bGensMoveDisabled = true;
			++GensDisableMoveCount;
			LastResult = 8;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: gens disable move (0xF8:08) count=%d"), GensDisableMoveCount);
			Emit(EAoaGameClientEvent::Gens, 8);
		}
		return;
	}
	if (Head == 0xF3)
	{
		// UE-CP-101: C1 07 F3 08 (PMSG_PK_LEVEL_SEND: index[2]@4, PKLevel@6)
		if (Sub == 0x08 && Size >= 7)
		{
			PkIndex = static_cast<int32>(P[4] | (P[5] << 8));
			PkLevel = P[6];
			LastResult = PkLevel;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: pk level=%d index=%d"), PkLevel, PkIndex);
			Emit(EAoaGameClientEvent::Pk, PkLevel);
			return;
		}
		// UE-CP-100: C1 30 F3 50 (PMSG_MASTER_INFO_SEND: MasterLevel@4 LE16, Experience[8]@6 big-endian, NextExperience[8]@14, MasterPoint@22 LE16, ...)
		if (Sub == 0x50 && Size >= 24)
		{
			MasterLevel = static_cast<int32>(P[4] | (P[5] << 8));
			uint64 Exp = 0;
			for (int32 i = 0; i < 8; ++i) { Exp = (Exp << 8) | static_cast<uint64>(P[6 + i]); }
			MasterExperience = static_cast<int64>(Exp);
			MasterPoints = static_cast<int32>(P[22] | (P[23] << 8));
			bHasMasterState = true;
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: master info level=%d point=%d experience=%lld"), MasterLevel, MasterPoints, MasterExperience);
			Emit(EAoaGameClientEvent::Master, 0);
			return;
		}
		// UE-CP-112: C1 34 F3 51 (PMSG_MASTER_LEVEL_UP_SEND, 52 B): MasterLevel@4, MinMasterLevel@6, MasterPoint@8, MaxMasterLevel@10, ViewMax*@20..32, ViewMasterExperience LE64@36, Next@44
		if (Sub == 0x51 && Size >= 52)
		{
			MasterLevel = static_cast<int32>(P[4] | (P[5] << 8));
			MasterPoints = static_cast<int32>(P[8] | (P[9] << 8));
			MasterMaxLevel = static_cast<int32>(P[10] | (P[11] << 8));
			uint64 Exp = 0;
			for (int32 i = 0; i < 8; ++i) { Exp |= static_cast<uint64>(P[36 + i]) << (i * 8); }
			MasterExperience = static_cast<int64>(Exp);
			++MasterLevelUpCount;
			bHasMasterState = true;
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: master level up level=%d max=%d point=%d experience=%lld"), MasterLevel, MasterMaxLevel, MasterPoints, MasterExperience);
			Emit(EAoaGameClientEvent::Master, 51);
			return;
		}
		// UE-CP-112: C1 08 F3 52 (PMSG_MASTER_SKILL_SEND): type@4, flag@5, MasterPoint LE16@6
		if (Sub == 0x52 && Size >= 8)
		{
			MasterSkillResultType = P[4];
			MasterSkillResultFlag = P[5];
			MasterPoints = static_cast<int32>(P[6] | (P[7] << 8));
			bHasMasterState = true;
			LastResult = MasterSkillResultFlag == 0 ? 0 : 1;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: master skill result type=%d flag=%d point=%d"), MasterSkillResultType, MasterSkillResultFlag, MasterPoints);
			Emit(EAoaGameClientEvent::Master, 52);
			return;
		}
		// UE-CP-100: C2 F3 53 (PMSG_MASTER_SKILL_LIST_SEND: count LE32@5 + entradas UE 12 B: nodeId LE16, level+1 u8, pad, MainValue float, NextValue float)
		if (Sub == 0x53 && bWide && Size >= 9)
		{
			const int32 Count = static_cast<int32>(P[5] | (P[6] << 8) | (P[7] << 16) | (P[8] << 24));
			MasterSkillNodeIds.Reset();
			MasterSkillLevels.Reset();
			for (int32 i = 0; i < Count; ++i)
			{
				const int32 O = 9 + i * 12;
				if (O + 12 > Size) { break; }
				const int32 NodeId = static_cast<int32>(P[O] | (P[O + 1] << 8));
				const int32 Level = FMath::Max(0, static_cast<int32>(P[O + 2]) - 1);
				if (NodeId <= 0 || NodeId >= 0xFFFF) { continue; }
				MasterSkillNodeIds.Add(NodeId);
				MasterSkillLevels.Add(Level);
			}
			bHasMasterState = true;
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: master skill list count=%d"), MasterSkillNodeIds.Num());
			Emit(EAoaGameClientEvent::Master, MasterSkillNodeIds.Num());
			return;
		}
		// UE-CP-113: C2 00 0A F3 56 teleporte do servidor (Snowman D0 0A -> gate 22): map@5, x LE16@6, y LE16@8
		if (Sub == 0x56 && bWide && Size >= 10)
		{
			ServerTeleportMap = static_cast<int32>(P[5]);
			ServerTeleportX = static_cast<int32>(P[6] | (P[7] << 8));
			ServerTeleportY = static_cast<int32>(P[8] | (P[9] << 8));
			bHasServerTeleport = true;
			++ServerTeleportCount;
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: server teleport map=%d x=%d y=%d"), ServerTeleportMap, ServerTeleportX, ServerTeleportY);
			Emit(EAoaGameClientEvent::NpcTalk, 56);
			return;
		}
		// UE-CP-113: C2 00 0D F3 57 Zen do servidor (LE64@5)
		if (Sub == 0x57 && bWide && Size >= 13)
		{
			uint64 Z = 0;
			for (int32 i = 0; i < 8; ++i) { Z |= static_cast<uint64>(P[5 + i]) << (i * 8); }
			ServerZenValue = static_cast<int64>(Z);
			bHasServerZen = true;
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: server zen=%lld"), ServerZenValue);
			Emit(EAoaGameClientEvent::NpcTalk, 57);
			return;
		}
		// UE-CP-099: C1 07 F3 40 (PMSG_SERVER_COMMAND_SEND type/cmd1/cmd2) - Leo 15/1/0 abre, 15/0/0 ja recebido; Santa 16/0/0 abre, 16/2/0 ja recebido; 4 = UE falha (inventario cheio)
		if (Sub == 0x40 && Size >= 7)
		{
			ServerCmdType = P[4]; ServerCmd1 = P[5]; ServerCmd2 = P[6];
			if (ServerCmdType == 15)
			{
				NpcTalkKind = 1;
				if (ServerCmd1 == 1) { bNpcTalkOpen = true; bNpcTalkPending = false; NpcTalkRewardResult = -1; }
				else if (ServerCmd1 == 0) { bNpcTalkPending = false; NpcTalkRewardResult = 1; }
				else if (ServerCmd1 == 4) { bNpcTalkPending = false; NpcTalkRewardResult = 3; }
			}
			else if (ServerCmdType == 16)
			{
				NpcTalkKind = 2;
				if (ServerCmd1 == 0) { bNpcTalkOpen = true; bNpcTalkPending = false; NpcTalkRewardResult = -1; }
				else if (ServerCmd1 == 2) { bNpcTalkPending = false; NpcTalkRewardResult = 1; }
				else if (ServerCmd1 == 4) { bNpcTalkPending = false; NpcTalkRewardResult = 3; }
			}
			else if (ServerCmdType == 17)
			{
				// UE-CP-113: NpcSnowman -> GCServerCommandSend(idx,17,0,0)
				NpcTalkKind = 4;
				bNpcTalkOpen = true; bNpcTalkPending = false; NpcTalkRewardResult = -1;
			}
			LastResult = 0;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: server command type=%d cmd1=%d cmd2=%d -> npctalk kind=%d open=%d reward=%d"), ServerCmdType, ServerCmd1, ServerCmd2, NpcTalkKind, bNpcTalkOpen ? 1 : 0, NpcTalkRewardResult);
			Emit(EAoaGameClientEvent::NpcTalk, ServerCmdType);
			return;
		}
		if (Sub == 0x00)
		{
			Characters.Reset();
			if (!bWide)
			{
				LastResult = Size >= 5 ? P[4] : 1;
				bHasCharList = true;
				Emit(EAoaGameClientEvent::CharList, LastResult);
				return;
			}
			if (Size >= 6)
			{
				const int32 Count = P[5];
				for (int32 i = 0; i < Count; ++i)
				{
					const int32 O = 6 + i * 29;
					if (O + 29 > Size) { break; }
					FAoaClientCharacterInfo C;
					C.Slot = P[O + 0];
					C.Class = P[O + 1];
					C.Level = GetLE16(P + O + 2);
					C.Map = P[O + 4];
					C.X = GetLE16(P + O + 5);
					C.Y = GetLE16(P + O + 7);
					C.Zen = static_cast<int64>(GetLE32(P + O + 9));
					C.Name = ReadFixed(P + O + 13, 16);
					Characters.Add(MoveTemp(C));
				}
				// SC-01G: optional tail extension (old readers ignore it):
				// [0x54 'T'][version=1][extCount] + extCount * [slot(1) classTier(1)]
				const int32 Tail = 6 + Count * 29;
				if (Size >= Tail + 3 && P[Tail] == 0x54 && P[Tail + 1] == 1)
				{
					const int32 ExtCount = P[Tail + 2];
					for (int32 E = 0; E < ExtCount; ++E)
					{
						const int32 EO = Tail + 3 + E * 2;
						if (EO + 2 > Size) { break; }
						const int32 Slot = P[EO];
						const int32 Tier = P[EO + 1];
						for (FAoaClientCharacterInfo& C : Characters) { if (C.Slot == Slot) { C.ClassTier = Tier; break; } }
					}
				}
			}
			LastResult = 0;
			bHasCharList = true;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: lista de personagens count=%d"), Characters.Num());
			Emit(EAoaGameClientEvent::CharList, 0);
			return;
		}
		if (Sub == 0x01)
		{
			LastResult = Size >= 5 ? P[4] : 1;
			Emit(EAoaGameClientEvent::CreateChar, LastResult);
			return;
		}
		if (Sub == 0x02)
		{
			LastResult = Size >= 5 ? P[4] : 1;
			Emit(EAoaGameClientEvent::DeleteChar, LastResult);
			return;
		}
		if (Sub == 0x03)
		{
			EnterInfo = FAoaClientEnterInfo();
			if (Size >= 34)
			{
				EnterInfo.Result = P[4];
				EnterInfo.Slot = P[5];
				EnterInfo.Map = P[6];
				EnterInfo.X = GetLE16(P + 7);
				EnterInfo.Y = GetLE16(P + 9);
				EnterInfo.Level = GetLE16(P + 11);
				EnterInfo.Zen = static_cast<int64>(GetLE32(P + 13));
				EnterInfo.Class = P[17];
				EnterInfo.ClassTier = Size >= 35 ? static_cast<int32>(P[34]) : 0; // SC-01G: optional trailing confirmed tier
				EnterInfo.Name = ReadFixed(P + 18, 16);
				if (EnterInfo.Result == 0) { SessionState = 3; }
			}
			else if (Size >= 5)
			{
				EnterInfo.Result = P[4];
			}
			LastResult = EnterInfo.Result;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: select slot result=%d name=%s map=%d x=%d y=%d level=%d zen=%lld"),
				EnterInfo.Result, *EnterInfo.Name, EnterInfo.Map, EnterInfo.X, EnterInfo.Y, EnterInfo.Level, EnterInfo.Zen);
			Emit(EAoaGameClientEvent::SelectChar, LastResult);
			return;
		}
		if (Sub == 0x13 && Size >= 8)
		{
			// SC-01: ack de movimento do GameServer (C1 08 F3 13): tile aceito X@4 Y@6.
			LastMoveAckX = GetLE16(P + 4);
			LastMoveAckY = GetLE16(P + 6);
			++MoveAckCount;
			LastMoveAck = FString::Printf(TEXT("x=%d y=%d acks=%d"), LastMoveAckX, LastMoveAckY, MoveAckCount);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: movimento aceito pelo GameServer x=%d y=%d (acks=%d)"), LastMoveAckX, LastMoveAckY, MoveAckCount);
			return;
		}
		if (Sub == 0x12 && Size >= 20)
		{
			const FString Sender = ReadFixed(P + 4, 16);
			const int32 TextLen = Size - 20;
			FString Text;
			if (TextLen > 0)
			{
				TArray<uint8> Tmp;
				Tmp.Append(P + 20, TextLen);
				Tmp.Add(0);
				Text = FString(UTF8_TO_TCHAR(reinterpret_cast<const char*>(Tmp.GetData())));
			}
			RecentChat.Add(FString::Printf(TEXT("%s: %s"), *Sender, *Text));
			if (RecentChat.Num() > 8) { RecentChat.RemoveAt(0); }
			return;
		}
		if (Sub == 0x20)
		{
			LastResult = Size >= 5 ? P[4] : 1;
			if (LastResult == 0) { SessionState = 2; }
			Emit(EAoaGameClientEvent::Logout, LastResult);
			return;
		}
		if (Sub == 0x31 && Size >= 11)
		{
			// F3 0x31 CharacterItems: result@5, slot@6, extInventory@7..8, extWarehouse@9..10, inventario 249x16 @11
			CharacterItems.Reset();
			const int32 Result = P[5];
			LastItemsSlot = P[6];
			ServerExtInventory = static_cast<int32>(P[7] | (P[8] << 8));
			ServerExtWarehouse = static_cast<int32>(P[9] | (P[10] << 8));
			int32 ItemCount = 0;
			if (Result == 0)
			{
				for (int32 S = 0; S < 249; ++S)
				{
					const int32 Off = 11 + S * 16;
					if (Off + 16 > Size) { break; }
					const uint8* Rec = P + Off;
					if (AoaItemRow::IsEmpty(Rec)) { continue; }
					FAoaClientItemInfo Info;
					Info.Slot = S;
					Info.ItemId = static_cast<int32>(Rec[0] | (Rec[1] << 8));
					Info.Quantity = Rec[2] == 0 ? 1 : Rec[2];
					AoaItemRow::Decode(Rec, Info.Enhancement);
					const FAoaItemDefinition* Def = FAoaItemRegistry::FindByMuId(Info.ItemId);
					Info.DefinitionId = (Def ? Def->DefinitionId : FAoaItemRegistry::OriginalDefinitionId(Info.ItemId)).ToString();
					Info.Name = Def ? Def->DisplayName.ToString() : FString::Printf(TEXT("Item %d"), Info.ItemId);
					Info.EnhancementText = AoaItemRow::EnhancementText(Info.Enhancement);
					CharacterItems.Add(MoveTemp(Info));
					++ItemCount;
				}
				bHasCharacterItems = true;
				ApplyStreamedCharacterItemsToPlayer();
			}
			if (bNpcTalkPending && Result == 0)
			{
				// UE-CP-099: stream de itens recebido apos pedido Leo/Santa = presente entregue no inventario
				bNpcTalkPending = false;
				NpcTalkRewardResult = 0;
				UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: npctalk recompensa entregue (stream F3 31 items=%d)"), ItemCount);
				Emit(EAoaGameClientEvent::NpcTalk, 0);
			}
			LastResult = Result;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: stream de itens result=%d slot=%d items=%d extInventory=%d extWarehouse=%d applied=%d failed=%d"),
				Result, LastItemsSlot, ItemCount, ServerExtInventory, ServerExtWarehouse, LastItemsApplied, LastItemsFailed);
			Emit(EAoaGameClientEvent::CharacterItems, ItemCount);
			return;
		}
		if (Sub == 0x32 && Size >= 7)
		{
			// F3 0x32 CharacterPreviews (extensao UE): [5] result | [6] charCount | entradas:
			// slot(1) class(1) level(2) map(1) x(1) y(1) name[16] itemCount(1) + itemCount * [row(1) + rawRow(16)]
			CharacterPreviews.Reset();
			CharacterPreviewsResult = P[5];
			const int32 Count = FMath::Clamp<int32>(P[6], 0, 8);
			int32 Off = 7;
			if (CharacterPreviewsResult == 0)
			{
				for (int32 C = 0; C < Count; ++C)
				{
					if (Off + 24 > Size) { break; }
					FAoaSelectCharPreviewData Prev;
					Prev.Slot = P[Off + 0];
					Prev.Class = P[Off + 1];
					Prev.Level = GetLE16(P + Off + 2);
					Prev.Map = P[Off + 4];
					Prev.X = P[Off + 5];
					Prev.Y = P[Off + 6];
					Prev.Name = ReadFixed(P + Off + 7, 16);
					const int32 ItemCount = FMath::Clamp<int32>(P[Off + 23], 0, 12);
					Off += 24;
					for (int32 I = 0; I < ItemCount; ++I)
					{
						if (Off + 17 > Size) { break; }
						const int32 RowIndex = P[Off];
						const uint8* Raw = P + Off + 1;
						Off += 17;
						if (AoaItemRow::IsEmpty(Raw)) { continue; }
						FAoaSelectCharItemData It;
						It.Row = RowIndex;
						It.ItemId = static_cast<int32>(Raw[0] | (Raw[1] << 8));
						AoaItemRow::Decode(Raw, It.Enhancement);
						const FAoaItemDefinition* Def = FAoaItemRegistry::FindByMuId(It.ItemId);
						It.DefinitionId = Def ? Def->DefinitionId.ToString() : FAoaItemRegistry::OriginalDefinitionId(It.ItemId).ToString();
						It.Name = Def ? Def->DisplayName.ToString() : FString::Printf(TEXT("Item %d"), It.ItemId);
						Prev.Items.Add(MoveTemp(It));
					}
					CharacterPreviews.Add(MoveTemp(Prev));
				}
				// SC-01G: optional tail extension after the entry list (old readers ignore trailing bytes):
				// [0x54 'T'][version=1][extCount] + extCount * [slot(1) classTier(1)]
				if (Off + 3 <= Size && P[Off] == 0x54 && P[Off + 1] == 1)
				{
					const int32 ExtCount = P[Off + 2];
					Off += 3;
					for (int32 E = 0; E < ExtCount; ++E)
					{
						if (Off + 2 > Size) { break; }
						const int32 Slot = P[Off];
						const int32 Tier = P[Off + 1];
						Off += 2;
						for (FAoaSelectCharPreviewData& Prev : CharacterPreviews) { if (Prev.Slot == Slot) { Prev.ClassTier = Tier; break; } }
					}
				}
			}
			bHasCharacterPreviews = true;
			LastResult = CharacterPreviewsResult;
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameClient]: previews result=%d count=%d"), CharacterPreviewsResult, CharacterPreviews.Num());
			Emit(EAoaGameClientEvent::CharacterPreviews, CharacterPreviewsResult);
			return;
		}
	}
}
