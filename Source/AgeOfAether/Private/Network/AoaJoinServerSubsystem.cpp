#include "Network/AoaJoinServerSubsystem.h"
#include "Data/AoaGameDataSubsystem.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "HAL/PlatformTime.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"
#include "SocketSubsystem.h"
#include "Sockets.h"
#include "Stats/Stats.h"

namespace
{
	TSharedPtr<FJsonObject> JsReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	bool JsBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, bool Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Default;
	}

	FString JsStr(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, const FString& Default = FString())
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::String) { return V->AsString(); }
		return Default;
	}

	double JsNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Default;
	}

	uint16 JsReadLE16(const uint8* P) { return static_cast<uint16>(P[0] | (P[1] << 8)); }
	uint32 JsReadLE32(const uint8* P) { return static_cast<uint32>(P[0] | (P[1] << 8) | (P[2] << 16) | (P[3] << 24)); }
	void JsPutLE16(TArray<uint8>& D, int32 Off, uint16 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); }
	void JsPutLE32(TArray<uint8>& D, int32 Off, uint32 V) { D[Off] = static_cast<uint8>(V & 0xFF); D[Off + 1] = static_cast<uint8>((V >> 8) & 0xFF); D[Off + 2] = static_cast<uint8>((V >> 16) & 0xFF); D[Off + 3] = static_cast<uint8>((V >> 24) & 0xFF); }

	FString JsReadFixed(const uint8* P, int32 MaxLen)
	{
		int32 Len = 0;
		while (Len < MaxLen && P[Len] != 0) { ++Len; }
		FString Out;
		Out.Reserve(Len);
		for (int32 i = 0; i < Len; ++i) { Out.AppendChar(static_cast<TCHAR>(P[i])); }
		return Out;
	}

	void JsWriteFixed(TArray<uint8>& D, int32 Off, int32 MaxLen, const FString& S)
	{
		FTCHARToUTF8 Utf8(*S);
		const int32 Copy = FMath::Min<int32>(Utf8.Length(), MaxLen);
		if (Copy > 0) { FMemory::Memcpy(D.GetData() + Off, Utf8.Get(), Copy); }
	}

	// Regra do JoinServer original: CheckTextSyntax + CheckString ("[a-zA-Z0-9_-]")
	bool JsValidAccount(const FString& S)
	{
		if (S.IsEmpty() || S.Len() > 10) { return false; }
		for (int32 i = 0; i < S.Len(); ++i)
		{
			const TCHAR C = S[i];
			const bool bOk = (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_' || C == '-';
			if (!bOk) { return false; }
		}
		return true;
	}
}

TStatId UAoaJoinServerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaJoinServerSubsystem, STATGROUP_Tickables);
}

void UAoaJoinServerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	AccountsFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("joinserver_accounts.json")));
}

void UAoaJoinServerSubsystem::Deinitialize()
{
	StopServer();
	Super::Deinitialize();
}

void UAoaJoinServerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	LoadRuntimeConfig();
	SeedAccountsIfMissing();
	ReloadAccounts();
	if (bConfigEnabled)
	{
		StartServer();
	}
}

void UAoaJoinServerSubsystem::LoadRuntimeConfig()
{
	bConfigEnabled = true;
	bAutoOnline = true;
	LiveInterval = 5.0;
	ConnectHost = TEXT("127.0.0.1");
	MaxAccounts = 25;
	bCaseSensitive = false;
	Port = 55970;
	ConnectUdpPort = 55557;
	bool bHostFromRuntime = false;
	bool bPortFromRuntime = false;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	if (const TSharedPtr<FJsonObject> Root = JsReadJson(Path))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("join_server"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> JS = V->AsObject();
			bConfigEnabled = JsBool(JS, TEXT("enabled"), true);
			bAutoOnline = JsBool(JS, TEXT("auto_online"), true);
			LiveInterval = FMath::Clamp(JsNum(JS, TEXT("live_interval_seconds"), 5.0), 0.25, 60.0);
			MaxAccounts = FMath::Clamp(static_cast<int32>(JsNum(JS, TEXT("max_accounts"), 25.0)), 1, 1000);
			bCaseSensitive = JsBool(JS, TEXT("case_sensitive"), false);
			const FString Host = JsStr(JS, TEXT("connect_host"), FString());
			if (!Host.IsEmpty()) { ConnectHost = Host; bHostFromRuntime = true; }
			const int32 UDP = static_cast<int32>(JsNum(JS, TEXT("connect_udp_port"), 0.0));
			if (UDP > 0 && UDP <= 65535) { ConnectUdpPort = UDP; }
			const int32 P = static_cast<int32>(JsNum(JS, TEXT("port"), 0.0));
			if (P > 0 && P <= 65535) { Port = P; bPortFromRuntime = true; }
		}
	}
	// porta/enderecos originais (server.json -> join_server JoinServerInfo e connect_server)
	if (const UWorld* W = GetWorld())
	{
		if (const UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>())
		{
			if (!GD->IsLoaded()) { const_cast<UAoaGameDataSubsystem*>(GD)->ReloadAll(); }
			const int32 CfgPort = FCString::Atoi(*GD->GetServerConfigValue(TEXT("join_server"), TEXT("JoinServerInfo"), TEXT("JoinServerPort"), TEXT("55970")));
			if (!bPortFromRuntime && CfgPort > 0 && CfgPort <= 65535) { Port = CfgPort; }
			const int32 CsUdp = FCString::Atoi(*GD->GetServerConfigValue(TEXT("connect_server"), TEXT("ConnectServerInfo"), TEXT("ConnectServerPortUDP"), TEXT("55557")));
			if (CsUdp > 0 && CsUdp <= 65535) { ConnectUdpPort = CsUdp; }
			const FString JsHost = GD->GetServerConfigValue(TEXT("join_server"), TEXT("JoinServerInfo"), TEXT("ConnectServerAddress"), TEXT("127.0.0.1"));
			if (!bHostFromRuntime && !JsHost.IsEmpty()) { ConnectHost = JsHost; }
		}
	}
}

void UAoaJoinServerSubsystem::SeedAccountsIfMissing()
{
	if (FPaths::FileExists(AccountsFile)) { return; }
	// semeia a partir das contas do GameServer (se existirem) ou com a conta padrao teste/teste
	Accounts.Reset();
	const FString GsFile = FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("gameserver_accounts.json"));
	if (const TSharedPtr<FJsonObject> Root = JsReadJson(GsFile))
	{
		const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("accounts"));
		if (Arr.IsValid() && Arr->Type == EJson::Array)
		{
			for (const TSharedPtr<FJsonValue>& AV : Arr->AsArray())
			{
				const TSharedPtr<FJsonObject> AO = AV.IsValid() ? AV->AsObject() : nullptr;
				if (!AO.IsValid()) { continue; }
				FAccountInfo Info;
				Info.Account = JsStr(AO, TEXT("account"));
				Info.Password = JsStr(AO, TEXT("password"));
				if (!Info.Account.IsEmpty()) { Accounts.Add(MoveTemp(Info)); }
			}
		}
	}
	if (Accounts.Num() == 0)
	{
		FAccountInfo Info;
		Info.Account = TEXT("teste");
		Info.Password = TEXT("teste");
		Accounts.Add(MoveTemp(Info));
	}
	for (int32 i = 0; i < Accounts.Num(); ++i)
	{
		Accounts[i].PersonalCode = FString::Printf(TEXT("11111111%06d"), 111111 + i);
	}
	SaveAccounts();
}

bool UAoaJoinServerSubsystem::ReloadAccounts()
{
	TSharedPtr<FJsonObject> Root = JsReadJson(AccountsFile);
	if (!Root.IsValid())
	{
		SeedAccountsIfMissing();
		Root = JsReadJson(AccountsFile);
		if (!Root.IsValid()) { return false; }
	}
	Accounts.Reset();
	const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("accounts"));
	if (Arr.IsValid() && Arr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& AV : Arr->AsArray())
		{
			const TSharedPtr<FJsonObject> AO = AV.IsValid() ? AV->AsObject() : nullptr;
			if (!AO.IsValid()) { continue; }
			FAccountInfo Info;
			Info.Account = JsStr(AO, TEXT("account"));
			Info.Password = JsStr(AO, TEXT("password"));
			const FString Code = JsStr(AO, TEXT("personal_code"), TEXT("11111111111111"));
			Info.PersonalCode = Code;
			Info.BlockCode = static_cast<int32>(JsNum(AO, TEXT("block_code"), 0.0));
			Info.AccountLevel = static_cast<int32>(JsNum(AO, TEXT("account_level"), 0.0));
			Info.ExpireTime = static_cast<int64>(JsNum(AO, TEXT("expire_time"), 0.0));
			if (!Info.Account.IsEmpty()) { Accounts.Add(MoveTemp(Info)); }
		}
	}
	return Accounts.Num() > 0;
}

bool UAoaJoinServerSubsystem::SaveAccounts() const
{
	if (AccountsFile.IsEmpty()) { return false; }
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FAccountInfo& A : Accounts)
	{
		TSharedRef<FJsonObject> AO = MakeShared<FJsonObject>();
		AO->SetStringField(TEXT("account"), A.Account);
		AO->SetStringField(TEXT("password"), A.Password);
		AO->SetStringField(TEXT("personal_code"), A.PersonalCode);
		AO->SetNumberField(TEXT("block_code"), A.BlockCode);
		AO->SetNumberField(TEXT("account_level"), A.AccountLevel);
		AO->SetNumberField(TEXT("expire_time"), static_cast<double>(A.ExpireTime));
		Arr.Add(MakeShared<FJsonValueObject>(AO));
	}
	Root->SetArrayField(TEXT("accounts"), Arr);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(Root, Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(AccountsFile), true);
	return FFileHelper::SaveStringToFile(Out, *AccountsFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

UAoaJoinServerSubsystem::FAccountInfo* UAoaJoinServerSubsystem::FindAccount(const FString& Account)
{
	const ESearchCase::Type Mode = bCaseSensitive ? ESearchCase::CaseSensitive : ESearchCase::IgnoreCase;
	for (FAccountInfo& A : Accounts) { if (A.Account.Equals(Account, Mode)) { return &A; } }
	return nullptr;
}

const UAoaJoinServerSubsystem::FAccountInfo* UAoaJoinServerSubsystem::FindAccount(const FString& Account) const
{
	const ESearchCase::Type Mode = bCaseSensitive ? ESearchCase::CaseSensitive : ESearchCase::IgnoreCase;
	for (const FAccountInfo& A : Accounts) { if (A.Account.Equals(Account, Mode)) { return &A; } }
	return nullptr;
}

int32 UAoaJoinServerSubsystem::FindSession(const FString& Account) const
{
	const ESearchCase::Type Mode = bCaseSensitive ? ESearchCase::CaseSensitive : ESearchCase::IgnoreCase;
	for (int32 i = 0; i < Sessions.Num(); ++i)
	{
		if (Sessions[i].Account.Equals(Account, Mode)) { return i; }
	}
	return -1;
}

UAoaJoinServerSubsystem::FTcpClient* UAoaJoinServerSubsystem::FindClientBySocket(FSocket* Socket)
{
	for (FTcpClient& C : Clients) { if (C.Socket == Socket) { return &C; } }
	return nullptr;
}

UAoaJoinServerSubsystem::FTcpClient* UAoaJoinServerSubsystem::FindClientByServerCode(int32 ServerCode)
{
	for (FTcpClient& C : Clients)
	{
		if (C.bServerRegistered && C.ServerCode == ServerCode) { return &C; }
	}
	return nullptr;
}

int32 UAoaJoinServerSubsystem::FindFreeUserIndex() const
{
	for (int32 idx = 0; idx < 65535; ++idx)
	{
		bool bUsed = false;
		for (const FAccountSession& S : Sessions) { if (S.UserIndex == idx) { bUsed = true; break; } }
		if (!bUsed) { return idx; }
	}
	return 0;
}

bool UAoaJoinServerSubsystem::StartServer()
{
	CloseSockets();
	LoadRuntimeConfig();
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub)
	{
		Status = TEXT("sem socket subsystem");
		bRunning = false;
		return false;
	}
	TSharedRef<FInternetAddr> TcpAddr = SockSub->CreateInternetAddr();
	TcpAddr->SetAnyAddress();
	TcpAddr->SetPort(Port);
	Listener = SockSub->CreateSocket(NAME_Stream, TEXT("AoaJoinServerTcp"), false);
	if (!Listener || !Listener->Bind(*TcpAddr) || !Listener->Listen(16))
	{
		Status = FString::Printf(TEXT("falha ao abrir TCP %d (porta em uso?)"), Port);
		CloseSockets();
		bRunning = false;
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[JoinServer]: %s"), *Status);
		return false;
	}
	Listener->SetNonBlocking(true);
	UdpSocket = SockSub->CreateSocket(NAME_DGram, TEXT("AoaJoinServerUdp"), false);
	if (UdpSocket) { UdpSocket->SetNonBlocking(true); }
	bRunning = true;
	NextLiveTime = 0.0;
	Status = FString::Printf(TEXT("online: TCP %d | accounts=%d max=%d | live->%s:%d (%s) | caseSensitive=%d"),
		Port, Accounts.Num(), MaxAccounts, *ConnectHost, ConnectUdpPort, bAutoOnline ? TEXT("auto") : TEXT("off"), bCaseSensitive ? 1 : 0);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[JoinServer]: iniciado (%s)"), *Status);
	return true;
}

void UAoaJoinServerSubsystem::StopServer()
{
	CloseSockets();
	bRunning = false;
	Status = TEXT("parado");
}

bool UAoaJoinServerSubsystem::RestartServer()
{
	StopServer();
	return StartServer();
}

void UAoaJoinServerSubsystem::ReloadConfig()
{
	LoadRuntimeConfig();
	ReloadAccounts();
	Status = FString::Printf(TEXT("config recarregada: TCP %d | accounts=%d max=%d | live->%s:%d | caseSensitive=%d"),
		Port, Accounts.Num(), MaxAccounts, *ConnectHost, ConnectUdpPort, bCaseSensitive ? 1 : 0);
}

void UAoaJoinServerSubsystem::CloseSockets()
{
	for (FTcpClient& C : Clients)
	{
		if (C.Socket)
		{
			C.Socket->Close();
			if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(C.Socket); }
			C.Socket = nullptr;
		}
	}
	Clients.Reset();
	Sessions.Reset();
	if (Listener)
	{
		Listener->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(Listener); }
		Listener = nullptr;
	}
	if (UdpSocket)
	{
		UdpSocket->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(UdpSocket); }
		UdpSocket = nullptr;
	}
}

void UAoaJoinServerSubsystem::RemoveClient(int32 Index)
{
	if (!Clients.IsValidIndex(Index)) { return; }
	FTcpClient& C = Clients[Index];
	FSocket* Sock = C.Socket;
	// remove sessoes de contas que pertenciam a este GameServer desconectado
	for (int32 i = Sessions.Num() - 1; i >= 0; --i)
	{
		if (Sessions[i].OwnerSocket == Sock) { Sessions.RemoveAt(i); }
	}
	if (C.Socket)
	{
		C.Socket->Close();
		if (ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)) { SockSub->DestroySocket(C.Socket); }
		C.Socket = nullptr;
	}
	Clients.RemoveAt(Index);
}

void UAoaJoinServerSubsystem::SendTo(FSocket* Socket, const TArray<uint8>& Data)
{
	if (!Socket || Data.Num() <= 0) { return; }
	int32 Sent = 0;
	Socket->Send(Data.GetData(), Data.Num(), Sent);
}

bool UAoaJoinServerSubsystem::EnsureLiveSocket()
{
	if (UdpSocket) { return true; }
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { return false; }
	UdpSocket = SockSub->CreateSocket(NAME_DGram, TEXT("AoaJoinServerUdp"), false);
	if (UdpSocket) { UdpSocket->SetNonBlocking(true); }
	return UdpSocket != nullptr;
}

bool UAoaJoinServerSubsystem::SendLivePacket()
{
	if (!bAutoOnline) { return false; }
	if (!EnsureLiveSocket()) { ++CounterLiveFailed; return false; }
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub) { ++CounterLiveFailed; return false; }
	TSharedRef<FInternetAddr> Addr = SockSub->CreateInternetAddr();
	bool bValid = false;
	Addr->SetIp(*ConnectHost, bValid);
	if (!bValid) { Addr->SetIp(TEXT("127.0.0.1"), bValid); }
	Addr->SetPort(ConnectUdpPort);
	// SDHP_JOIN_SERVER_LIVE_SEND: PBMSG_HEAD(0x02, size 8) + pad + DWORD QueueSize @4
	TArray<uint8> P;
	P.SetNumZeroed(8);
	P[0] = 0xC1; P[1] = 0x08; P[2] = 0x02;
	JsPutLE32(P, 4, 0);
	int32 Sent = 0;
	const bool bOk = UdpSocket->SendTo(P.GetData(), P.Num(), Sent, *Addr) && Sent == P.Num();
	if (bOk) { ++CounterLiveSent; } else { ++CounterLiveFailed; }
	return bOk;
}

bool UAoaJoinServerSubsystem::SendLiveNow()
{
	return SendLivePacket();
}

void UAoaJoinServerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning) { return; }
	PollClients();
	const double Now = FPlatformTime::Seconds();
	if (Now >= NextLiveTime)
	{
		NextLiveTime = Now + LiveInterval;
		SendLivePacket();
	}
}

void UAoaJoinServerSubsystem::PollClients()
{
	if (!Listener) { return; }
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	for (int32 i = 0; i < 8; ++i)
	{
		bool bHasPending = false;
		Listener->HasPendingConnection(bHasPending);
		if (!bHasPending) { break; }
		TSharedRef<FInternetAddr> Peer = SockSub->CreateInternetAddr();
		FSocket* Client = Listener->Accept(*Peer, TEXT("AoaJoinServerClient"));
		if (!Client) { break; }
		Client->SetNonBlocking(true);
		FTcpClient C;
		C.Socket = Client;
		C.ConnectedAt = FPlatformTime::Seconds();
		Clients.Add(MoveTemp(C));
	}
	const double Now = FPlatformTime::Seconds();
	for (int32 ci = Clients.Num() - 1; ci >= 0; --ci)
	{
		FTcpClient& C = Clients[ci];
		if (!C.Socket) { RemoveClient(ci); continue; }
		uint8 Buf[2048];
		bool bClosed = false;
		for (int32 k = 0; k < 16; ++k)
		{
			int32 BytesRead = 0;
			if (!C.Socket->Recv(Buf, sizeof(Buf), BytesRead))
			{
				if (C.Socket->GetConnectionState() != SCS_Connected) { bClosed = true; }
				break;
			}
			if (BytesRead <= 0) { break; }
			C.Buffer.Append(Buf, BytesRead);
			ProcessBuffer(C);
			if (bClosed) { break; }
		}
		if (bClosed || (Now - C.ConnectedAt) > 86400.0)
		{
			RemoveClient(ci);
		}
	}
}

void UAoaJoinServerSubsystem::ProcessBuffer(FTcpClient& Client)
{
	int32 Offset = 0;
	while (true)
	{
		const int32 Remaining = Client.Buffer.Num() - Offset;
		if (Remaining < 3) { break; }
		const uint8* P = Client.Buffer.GetData() + Offset;
		const uint8 Type = P[0];
		int32 Size = 0;
		uint8 Head = 0;
		if (Type == 0xC1 || Type == 0xC3)
		{
			Size = P[1];
			Head = P[2];
		}
		else if (Type == 0xC2 || Type == 0xC4)
		{
			if (Remaining < 4) { break; }
			Size = (static_cast<int32>(P[1]) << 8) | P[2];
			Head = P[3];
		}
		else
		{
			++CounterInvalid;
			Client.Buffer.RemoveAt(0, Client.Buffer.Num());
			return;
		}
		if (Size < 4 || Size > 4096)
		{
			++CounterInvalid;
			Client.Buffer.RemoveAt(0, Client.Buffer.Num());
			return;
		}
		if (Remaining < Size) { break; }
		HandlePacket(Client, P, Size, Head);
		Offset += Size;
	}
	if (Offset > 0) { Client.Buffer.RemoveAt(0, Offset); }
}

void UAoaJoinServerSubsystem::HandlePacket(FTcpClient& Client, const uint8* P, int32 Size, uint8 Head)
{
	++CounterFrames;
	const uint32 TickMs = static_cast<uint32>(FPlatformTime::Seconds() * 1000.0);
	switch (Head)
	{
	case 0x00: // ServerInfo
	{
		if (Size < 58) { ++CounterInvalid; return; }
		Client.ServerName = JsReadFixed(P + 6, 50);
		Client.ServerPort = JsReadLE16(P + 4);
		Client.ServerCode = JsReadLE16(P + 56);
		Client.bServerRegistered = true;
		++CounterServerInfo;
		// SDHP_SERVER_INFO_SEND: C1 08 00 <result=1> <ItemCount DWORD @4>
		TArray<uint8> R;
		R.SetNumZeroed(8);
		R[0] = 0xC1; R[1] = 0x08; R[2] = 0x00; R[3] = 1;
		JsPutLE32(R, 4, 0);
		SendTo(Client.Socket, R);
		break;
	}
	case 0x01: // ConnectAccount
	{
		if (Size < 44) { ++CounterInvalid; return; }
		const int32 Index = JsReadLE16(P + 4);
		const FString Account = JsReadFixed(P + 6, 11);
		const FString Password = JsReadFixed(P + 17, 11);
		const FString Ip = JsReadFixed(P + 28, 16);
		// SDHP_CONNECT_ACCOUNT_SEND: size 36, index@4, account@6, PersonalCode@17(14), result@31, BlockCode@32, AccountLevel@34
		TArray<uint8> R;
		R.SetNumZeroed(36);
		R[0] = 0xC1; R[1] = 0x24; R[2] = 0x01;
		JsPutLE16(R, 4, static_cast<uint16>(Index));
		JsWriteFixed(R, 6, 11, Account);
		uint8 Result = 1;
		const FAccountInfo* Info = nullptr;
		if (!JsValidAccount(Account))
		{
			Result = 2;
		}
		else
		{
			const int32 ExistingIdx = FindSession(Account);
			if (ExistingIdx >= 0)
			{
				Result = 3;
				++CounterAlreadyConnected;
				// JGAccountAlreadyConnectedSend (C1 30): index@4, account@6, size 18
				const FAccountSession& Old = Sessions[ExistingIdx];
				if (Old.OwnerSocket)
				{
					TArray<uint8> Notify;
					Notify.SetNumZeroed(18);
					Notify[0] = 0xC1; Notify[1] = 0x12; Notify[2] = 0x30;
					JsPutLE16(Notify, 4, static_cast<uint16>(Old.UserIndex));
					JsWriteFixed(Notify, 6, 11, Old.Account);
					SendTo(Old.OwnerSocket, Notify);
				}
			}
			else if (Sessions.Num() >= MaxAccounts)
			{
				Result = 4;
			}
			else
			{
				Info = FindAccount(Account);
				if (!Info) { Result = 2; }
				else if (!Info->Account.Equals(Account, bCaseSensitive ? ESearchCase::CaseSensitive : ESearchCase::IgnoreCase)) { Result = 2; }
				else if (!Info->Password.Equals(Password, ESearchCase::CaseSensitive)) { Result = 0; }
			}
		}
		R[31] = Result;
		if (Result == 1 && Info)
		{
			JsWriteFixed(R, 17, 14, Info->PersonalCode);
			R[32] = static_cast<uint8>(Info->BlockCode & 0xFF);
			JsPutLE16(R, 34, static_cast<uint16>(FMath::Clamp(Info->AccountLevel, 0, 65535)));
			FAccountSession S;
			S.Account = Account;
			S.IpAddress = Ip;
			S.UserIndex = Index;
			S.GameServerCode = Client.ServerCode;
			S.OwnerSocket = Client.Socket;
			Sessions.Add(MoveTemp(S));
			++CounterConnectOk;
		}
		else
		{
			++CounterConnectFail;
		}
		SendTo(Client.Socket, R);
		break;
	}
	case 0x02: // DisconnectAccount
	{
		if (Size < 34) { ++CounterInvalid; return; }
		const int32 Index = JsReadLE16(P + 4);
		const FString Account = JsReadFixed(P + 6, 11);
		TArray<uint8> R;
		R.SetNumZeroed(18);
		R[0] = 0xC1; R[1] = 0x12; R[2] = 0x02;
		JsPutLE16(R, 4, static_cast<uint16>(Index));
		JsWriteFixed(R, 6, 11, Account);
		uint8 Result = 0;
		const int32 Sidx = FindSession(Account);
		if (Sidx >= 0)
		{
			FAccountSession& S = Sessions[Sidx];
			const bool bMovingRecently = S.bMapServerMove && ((FPlatformTime::Seconds() - S.MapServerMoveTime) < 30.0);
			if (S.UserIndex == Index && S.GameServerCode == Client.ServerCode && !bMovingRecently)
			{
				Result = 1;
				++CounterDisconnects;
				Sessions.RemoveAt(Sidx);
			}
		}
		R[17] = Result;
		SendTo(Client.Socket, R);
		break;
	}
	case 0x03: // MapServerMove
	{
		if (Size < 36) { ++CounterInvalid; return; }
		const int32 Index = JsReadLE16(P + 4);
		const FString Account = JsReadFixed(P + 6, 11);
		const FString Name = JsReadFixed(P + 17, 11);
		const int32 GameServerCode = JsReadLE16(P + 28);
		const int32 NextServerCode = JsReadLE16(P + 30);
		const int32 Map = JsReadLE16(P + 32);
		const int32 X = P[34];
		const int32 Y = P[35];
		// SDHP_MAP_SERVER_MOVE_SEND: size 56, index@4, account@6, name@17, result@28, GS@30, Next@32, map@34, x@36, y@37, Auth1@40..Auth4@52
		TArray<uint8> R;
		R.SetNumZeroed(56);
		R[0] = 0xC1; R[1] = 0x38; R[2] = 0x03;
		JsPutLE16(R, 4, static_cast<uint16>(Index));
		JsWriteFixed(R, 6, 11, Account);
		JsWriteFixed(R, 17, 11, Name);
		uint8 Result = 0;
		const int32 Sidx = FindSession(Account);
		FTcpClient* NextClient = FindClientByServerCode(NextServerCode);
		if (Sidx >= 0 && NextClient)
		{
			FAccountSession& S = Sessions[Sidx];
			if (S.UserIndex == Index && S.GameServerCode == Client.ServerCode && !S.bMapServerMove && NextClient->CurUsers < NextClient->MaxUsers)
			{
				Result = 1;
				S.bMapServerMove = true;
				S.MapServerMoveTime = FPlatformTime::Seconds();
				S.LastServerCode = GameServerCode;
				S.NextServerCode = NextServerCode;
				S.Map = Map; S.X = X; S.Y = Y;
				S.AuthCode1 = TickMs;
				S.AuthCode2 = TickMs % 10000;
				S.AuthCode3 = TickMs % 777;
				S.AuthCode4 = TickMs % 8911;
				++CounterMoves;
			}
		}
		R[28] = Result;
		JsPutLE16(R, 30, static_cast<uint16>(GameServerCode));
		JsPutLE16(R, 32, static_cast<uint16>(NextServerCode));
		JsPutLE16(R, 34, static_cast<uint16>(Map));
		R[36] = static_cast<uint8>(X & 0xFF);
		R[37] = static_cast<uint8>(Y & 0xFF);
		if (Result == 1 && Sidx >= 0)
		{
			JsPutLE32(R, 40, Sessions[Sidx].AuthCode1);
			JsPutLE32(R, 44, Sessions[Sidx].AuthCode2);
			JsPutLE32(R, 48, Sessions[Sidx].AuthCode3);
			JsPutLE32(R, 52, Sessions[Sidx].AuthCode4);
		}
		SendTo(Client.Socket, R);
		break;
	}
	case 0x04: // MapServerMoveAuth
	{
		if (Size < 48) { ++CounterInvalid; return; }
		const int32 Index = JsReadLE16(P + 4);
		const FString Account = JsReadFixed(P + 6, 11);
		const FString Name = JsReadFixed(P + 17, 11);
		const uint32 A1 = JsReadLE32(P + 32), A2 = JsReadLE32(P + 36), A3 = JsReadLE32(P + 40), A4 = JsReadLE32(P + 44);
		// SDHP_MAP_SERVER_MOVE_AUTH_SEND: size 52, index@4, account@6, name@17, PersonalCode@28(14), result@42, Block@43, lastCode@44, map@46, x@48, y@49, level@50
		TArray<uint8> R;
		R.SetNumZeroed(52);
		R[0] = 0xC1; R[1] = 0x34; R[2] = 0x04;
		JsPutLE16(R, 4, static_cast<uint16>(Index));
		JsWriteFixed(R, 6, 11, Account);
		JsWriteFixed(R, 17, 11, Name);
		uint8 Result = 4;
		const int32 Sidx = FindSession(Account);
		if (Sidx >= 0)
		{
			FAccountSession& S = Sessions[Sidx];
			if (S.bMapServerMove && S.AuthCode1 == A1 && S.AuthCode2 == A2 && S.AuthCode3 == A3 && S.AuthCode4 == A4)
			{
				const FAccountInfo* Info = FindAccount(Account);
				if (!Info) { Result = 2; }
				else
				{
					Result = 1;
					JsWriteFixed(R, 28, 14, Info->PersonalCode);
					R[43] = static_cast<uint8>(Info->BlockCode & 0xFF);
					JsPutLE16(R, 44, static_cast<uint16>(FMath::Clamp(S.LastServerCode, 0, 65535)));
					JsPutLE16(R, 46, static_cast<uint16>(FMath::Clamp(S.Map, 0, 65535)));
					R[48] = static_cast<uint8>(S.X & 0xFF);
					R[49] = static_cast<uint8>(S.Y & 0xFF);
					JsPutLE16(R, 50, static_cast<uint16>(FMath::Clamp(Info->AccountLevel, 0, 65535)));
					S.UserIndex = Index;
					S.GameServerCode = Client.ServerCode;
					S.OwnerSocket = Client.Socket;
					S.bMapServerMove = false;
					S.MapServerMoveTime = 0.0;
					S.LastServerCode = -1; S.NextServerCode = -1;
					S.Map = 0; S.X = 0; S.Y = 0;
					S.AuthCode1 = S.AuthCode2 = S.AuthCode3 = S.AuthCode4 = 0;
					++CounterMoveAuths;
				}
			}
		}
		R[42] = Result;
		SendTo(Client.Socket, R);
		break;
	}
	case 0x05: // AccountLevel
	{
		if (Size < 18) { ++CounterInvalid; return; }
		const int32 Index = JsReadLE16(P + 4);
		const FString Account = JsReadFixed(P + 6, 11);
		if (FindSession(Account) < 0) { return; }
		const FAccountInfo* Info = FindAccount(Account);
		// SDHP_ACCOUNT_LEVEL_SEND: size 20, index@4, account@6, level@18
		TArray<uint8> R;
		R.SetNumZeroed(20);
		R[0] = 0xC1; R[1] = 0x14; R[2] = 0x05;
		JsPutLE16(R, 4, static_cast<uint16>(Index));
		JsWriteFixed(R, 6, 11, Account);
		JsPutLE16(R, 18, static_cast<uint16>(Info ? FMath::Clamp(Info->AccountLevel, 0, 65535) : 0));
		SendTo(Client.Socket, R);
		++CounterLevelQueries;
		break;
	}
	case 0x10: // MapServerMoveCancel
	{
		if (Size < 18) { ++CounterInvalid; return; }
		const FString Account = JsReadFixed(P + 6, 11);
		const int32 Sidx = FindSession(Account);
		if (Sidx >= 0)
		{
			FAccountSession& S = Sessions[Sidx];
			S.bMapServerMove = false;
			S.MapServerMoveTime = 0.0;
			S.LastServerCode = -1; S.NextServerCode = -1;
			S.Map = 0; S.X = 0; S.Y = 0;
			S.AuthCode1 = S.AuthCode2 = S.AuthCode3 = S.AuthCode4 = 0;
		}
		break;
	}
	case 0x11: // AccountLevelSave
	{
		if (Size < 24) { ++CounterInvalid; return; }
		const FString Account = JsReadFixed(P + 6, 11);
		const int32 Level = JsReadLE16(P + 18);
		const int64 Expire = JsReadLE32(P + 20);
		if (FAccountInfo* Info = FindAccount(Account))
		{
			Info->AccountLevel = Level;
			Info->ExpireTime = Expire;
			SaveAccounts();
			++CounterLevelSaves;
		}
		break;
	}
	case 0x20: // ServerUserInfo
	{
		if (Size < 8) { ++CounterInvalid; return; }
		Client.CurUsers = JsReadLE16(P + 4);
		Client.MaxUsers = JsReadLE16(P + 6);
		++CounterUserInfos;
		break;
	}
	case 0x30: // ExternalDisconnect
	{
		if (Size < 14) { ++CounterInvalid; return; }
		const FString Account = JsReadFixed(P + 3, 11);
		const int32 Sidx = FindSession(Account);
		if (Sidx >= 0)
		{
			const FAccountSession& S = Sessions[Sidx];
			if (S.OwnerSocket)
			{
				TArray<uint8> R;
				R.SetNumZeroed(18);
				R[0] = 0xC1; R[1] = 0x12; R[2] = 0x02;
				JsPutLE16(R, 4, static_cast<uint16>(S.UserIndex));
				JsWriteFixed(R, 6, 11, S.Account);
				R[17] = 0;
				SendTo(S.OwnerSocket, R);
				++CounterExternalDisconnects;
			}
		}
		break;
	}
	case 0x2F: // ServerMessage broadcast
	{
		if (Size < 136) { ++CounterInvalid; return; }
		TArray<uint8> R;
		R.SetNumZeroed(136);
		R[0] = 0xC1; R[1] = 0x88; R[2] = 0x2F;
		FMemory::Memcpy(R.GetData() + 4, P + 4, 4);
		FMemory::Memcpy(R.GetData() + 8, P + 8, 125);
		for (FTcpClient& Other : Clients)
		{
			if (&Other != &Client && Other.Socket && Other.bServerRegistered) { SendTo(Other.Socket, R); }
		}
		++CounterBroadcasts;
		break;
	}
	default:
		++CounterInvalid;
		break;
	}
}

FString UAoaJoinServerSubsystem::GetAccountsSummary() const
{
	FString Out = FString::Printf(TEXT("accounts=%d online=%d | "), Accounts.Num(), Sessions.Num());
	for (int32 i = 0; i < Accounts.Num() && i < 12; ++i)
	{
		const FAccountInfo& A = Accounts[i];
		Out += FString::Printf(TEXT("%s(lvl=%d block=%d code=%s); "), *A.Account, A.AccountLevel, A.BlockCode, *A.PersonalCode);
	}
	return Out;
}

FString UAoaJoinServerSubsystem::GetSessionSummary() const
{
	FString Out = FString::Printf(TEXT("sessions=%d | "), Sessions.Num());
	for (const FAccountSession& S : Sessions)
	{
		Out += FString::Printf(TEXT("[%s idx=%d gs=%d moving=%d map=%d x=%d y=%d ip=%s] "), *S.Account, S.UserIndex, S.GameServerCode, S.bMapServerMove ? 1 : 0, S.Map, S.X, S.Y, *S.IpAddress);
	}
	return Out;
}

FString UAoaJoinServerSubsystem::GetServerSummary() const
{
	FString Out = FString::Printf(TEXT("clients=%d | "), Clients.Num());
	for (const FTcpClient& C : Clients)
	{
		Out += FString::Printf(TEXT("[%s code=%d port=%d users=%d/%d registered=%d] "), *C.ServerName, C.ServerCode, C.ServerPort, C.CurUsers, C.MaxUsers, C.bServerRegistered ? 1 : 0);
	}
	return Out;
}

FString UAoaJoinServerSubsystem::GetCounters() const
{
	return FString::Printf(TEXT("frames=%d serverInfo=%d connectOk=%d connectFail=%d disconnects=%d already=%d externalDisc=%d moves=%d moveAuths=%d levelQ=%d levelSaves=%d userInfo=%d broadcasts=%d liveSent=%d liveFailed=%d invalid=%d clients=%d sessions=%d"),
		CounterFrames, CounterServerInfo, CounterConnectOk, CounterConnectFail, CounterDisconnects, CounterAlreadyConnected, CounterExternalDisconnects,
		CounterMoves, CounterMoveAuths, CounterLevelQueries, CounterLevelSaves, CounterUserInfos, CounterBroadcasts,
		CounterLiveSent, CounterLiveFailed, CounterInvalid, Clients.Num(), Sessions.Num());
}

FString UAoaJoinServerSubsystem::GetAccountSummary(const FString& Account) const
{
	if (const FAccountInfo* A = FindAccount(Account))
	{
		return FString::Printf(TEXT("account=%s password=%s personalCode=%s block=%d level=%d expire=%lld online=%d"),
			*A->Account, *A->Password, *A->PersonalCode, A->BlockCode, A->AccountLevel, A->ExpireTime, FindSession(Account) >= 0 ? 1 : 0);
	}
	return FString::Printf(TEXT("account=%s nao encontrado"), *Account);
}

bool UAoaJoinServerSubsystem::AddAccount(const FString& Account, const FString& Password, int32 AccountLevel)
{
	if (!JsValidAccount(Account) || Password.IsEmpty()) { return false; }
	if (FAccountInfo* Existing = FindAccount(Account))
	{
		Existing->Password = Password;
		Existing->AccountLevel = AccountLevel;
		SaveAccounts();
		return true;
	}
	FAccountInfo Info;
	Info.Account = Account;
	Info.Password = Password;
	Info.AccountLevel = AccountLevel;
	Info.PersonalCode = FString::Printf(TEXT("11111111%06d"), 111111 + Accounts.Num());
	Accounts.Add(MoveTemp(Info));
	SaveAccounts();
	return true;
}

bool UAoaJoinServerSubsystem::SetAccountLevel(const FString& Account, int32 AccountLevel)
{
	if (FAccountInfo* Info = FindAccount(Account))
	{
		Info->AccountLevel = AccountLevel;
		SaveAccounts();
		return true;
	}
	return false;
}
