#include "Network/AoaConnectServerSubsystem.h"
#include "Data/AoaGameDataSubsystem.h"

#include "Dom/JsonObject.h"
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
	bool ReadJson(const FString& Path, TSharedPtr<FJsonObject>& Out)
	{
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return false; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		return FJsonSerializer::Deserialize(Reader, Out) && Out.IsValid();
	}

	bool JsonBool(const TSharedPtr<FJsonObject>& O, const FString& Key, bool Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Default;
	}

	FString JsonString(const TSharedPtr<FJsonObject>& O, const FString& Key, const FString& Default)
	{
		if (!O.IsValid()) { return Default; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Default; }
		if (V->Type == EJson::String) { return V->AsString(); }
		return Default;
	}

	uint16 ReadLE16(const uint8* P) { return static_cast<uint16>(P[0] | (P[1] << 8)); }
	uint32 ReadLE32(const uint8* P) { return static_cast<uint32>(P[0] | (P[1] << 8) | (P[2] << 16) | (P[3] << 24)); }
}

TStatId UAoaConnectServerSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaConnectServerSubsystem, STATGROUP_Tickables);
}

void UAoaConnectServerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	PortTcp = 44405;
	PortUdp = 55557;
}

void UAoaConnectServerSubsystem::Deinitialize()
{
	StopServer();
	Super::Deinitialize();
}

void UAoaConnectServerSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	LoadRuntimeConfig();
	if (bConfigEnabled)
	{
		StartServer();
	}
}

void UAoaConnectServerSubsystem::LoadRuntimeConfig()
{
	bConfigEnabled = true;
	bAutoGameOnline = true;
	bAutoJoinOnline = true;
	ListenIp = TEXT("0.0.0.0");
	bLogPackets = false;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	TSharedPtr<FJsonObject> Root;
	if (ReadJson(Path, Root))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("connect_server"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> CS = V->AsObject();
			bConfigEnabled = JsonBool(CS, TEXT("enabled"), true);
			bAutoGameOnline = JsonBool(CS, TEXT("auto_game_servers_online"), true);
			bAutoJoinOnline = JsonBool(CS, TEXT("auto_join_server_online"), true);
			bLogPackets = JsonBool(CS, TEXT("log_packets"), false);
			const FString Ip = JsonString(CS, TEXT("listen_ip"), TEXT("0.0.0.0"));
			if (!Ip.IsEmpty()) { ListenIp = Ip; }
		}
	}
	// portas e lista de servidores vem de server.json (via camada de dados)
	if (const UWorld* W = GetWorld())
	{
		if (const UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>())
		{
			if (!GD->IsLoaded()) { const_cast<UAoaGameDataSubsystem*>(GD)->ReloadAll(); }
			PortTcp = FCString::Atoi(*GD->GetServerConfigValue(TEXT("connect_server"), TEXT("ConnectServerInfo"), TEXT("ConnectServerPortTCP"), TEXT("44405")));
			PortUdp = FCString::Atoi(*GD->GetServerConfigValue(TEXT("connect_server"), TEXT("ConnectServerInfo"), TEXT("ConnectServerPortUDP"), TEXT("55557")));
			if (PortTcp <= 0 || PortTcp > 65535) { PortTcp = 44405; }
			if (PortUdp <= 0 || PortUdp > 65535) { PortUdp = 55557; }
		}
	}
}

void UAoaConnectServerSubsystem::RefreshEntries()
{
	Entries.Reset();
	bJoinServerOnline = false;
	if (const UWorld* W = GetWorld())
	{
		const UAoaGameDataSubsystem* GD = W->GetSubsystem<UAoaGameDataSubsystem>();
		if (GD)
		{
			for (const FAoaGameServerListEntry& S : GD->GetServerList())
			{
				FAoaConnectServerEntry E;
				E.ServerCode = S.ServerCode;
				E.ServerName = S.ServerName;
				E.Address = S.Address;
				E.Port = S.Port;
				E.bShow = S.bShow;
				E.bOnline = bAutoGameOnline;
				E.UserTotal = 0;
				Entries.Add(E);
			}
		}
	}
	bJoinServerOnline = bAutoJoinOnline;
}

bool UAoaConnectServerSubsystem::StartServer()
{
	CloseSockets();
	LoadRuntimeConfig();
	RefreshEntries();
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	if (!SockSub)
	{
		Status = TEXT("sem socket subsystem");
		bRunning = false;
		return false;
	}
	// resolve IP de escuta
	TSharedRef<FInternetAddr> BindAddr = SockSub->CreateInternetAddr();
	bool bValid = false;
	if (ListenIp.Equals(TEXT("0.0.0.0")) || ListenIp.IsEmpty())
	{
		BindAddr->SetAnyAddress();
		bValid = true;
	}
	else
	{
		BindAddr->SetIp(*ListenIp, bValid);
		if (!bValid) { BindAddr->SetAnyAddress(); bValid = true; }
	}
	// UDP
	BindAddr->SetPort(PortUdp);
	UdpSocket = SockSub->CreateSocket(NAME_DGram, TEXT("AoaConnectServerUdp"), false);
	if (!UdpSocket || !UdpSocket->Bind(*BindAddr))
	{
		Status = FString::Printf(TEXT("falha ao abrir UDP %d (porta em uso?)"), PortUdp);
		CloseSockets();
		bRunning = false;
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[ConnectServer]: %s"), *Status);
		return false;
	}
	UdpSocket->SetNonBlocking(true);
	UdpSocket->SetReuseAddr(true);
	// TCP
	TSharedRef<FInternetAddr> TcpAddr = SockSub->CreateInternetAddr();
	if (ListenIp.Equals(TEXT("0.0.0.0")) || ListenIp.IsEmpty()) { TcpAddr->SetAnyAddress(); }
	else { bool bOk = false; TcpAddr->SetIp(*ListenIp, bOk); if (!bOk) { TcpAddr->SetAnyAddress(); } }
	TcpAddr->SetPort(PortTcp);
	TcpListener = SockSub->CreateSocket(NAME_Stream, TEXT("AoaConnectServerTcp"), false);
	if (!TcpListener || !TcpListener->Bind(*TcpAddr) || !TcpListener->Listen(16))
	{
		Status = FString::Printf(TEXT("falha ao abrir TCP %d (porta em uso?)"), PortTcp);
		CloseSockets();
		bRunning = false;
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[ConnectServer]: %s"), *Status);
		return false;
	}
	TcpListener->SetNonBlocking(true);

	bRunning = true;
	Status = FString::Printf(TEXT("online: TCP %d / UDP %d | servers=%d | joinServer=%s | autoGame=%d autoJoin=%d"),
		PortTcp, PortUdp, Entries.Num(), bJoinServerOnline ? TEXT("online") : TEXT("offline"), bAutoGameOnline ? 1 : 0, bAutoJoinOnline ? 1 : 0);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ConnectServer]: iniciado (%s)"), *Status);
	return true;
}

void UAoaConnectServerSubsystem::CloseSockets()
{
	for (FTcpClient& C : TcpClients)
	{
		if (C.Socket)
		{
			C.Socket->Close();
			ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(C.Socket);
			C.Socket = nullptr;
		}
	}
	TcpClients.Reset();
	if (TcpListener)
	{
		TcpListener->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(TcpListener);
		TcpListener = nullptr;
	}
	if (UdpSocket)
	{
		UdpSocket->Close();
		ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(UdpSocket);
		UdpSocket = nullptr;
	}
}

void UAoaConnectServerSubsystem::StopServer()
{
	const bool bWasRunning = bRunning;
	CloseSockets();
	bRunning = false;
	if (bWasRunning) { Status = TEXT("parado"); UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ConnectServer]: parado")); }
}

bool UAoaConnectServerSubsystem::RestartServer()
{
	StopServer();
	return StartServer();
}

void UAoaConnectServerSubsystem::ReloadConfig()
{
	const int32 OldTcp = PortTcp, OldUdp = PortUdp;
	LoadRuntimeConfig();
	RefreshEntries();
	if (bRunning && (OldTcp != PortTcp || OldUdp != PortUdp))
	{
		RestartServer();
	}
	else if (!bRunning && bConfigEnabled)
	{
		StartServer();
	}
	else if (bRunning)
	{
		Status = FString::Printf(TEXT("online: TCP %d / UDP %d | servers=%d | joinServer=%s | autoGame=%d autoJoin=%d (config recarregada)"),
			PortTcp, PortUdp, Entries.Num(), bJoinServerOnline ? TEXT("online") : TEXT("offline"), bAutoGameOnline ? 1 : 0, bAutoJoinOnline ? 1 : 0);
	}
}

FString UAoaConnectServerSubsystem::GetServerListSummary() const
{
	FString Out = FString::Printf(TEXT("running=%d joinServer=%d servers=%d | "), bRunning ? 1 : 0, bJoinServerOnline ? 1 : 0, Entries.Num());
	for (const FAoaConnectServerEntry& E : Entries)
	{
		Out += FString::Printf(TEXT("[code=%d name=%s addr=%s:%d show=%d online=%d users=%d] "), E.ServerCode, *E.ServerName, *E.Address, E.Port, E.bShow ? 1 : 0, E.bOnline ? 1 : 0, E.UserTotal);
	}
	return Out;
}

FString UAoaConnectServerSubsystem::GetCounters() const
{
	return FString::Printf(TEXT("udpRecv=%d tcpRecv=%d serverInfo=%d (hit=%d) serverList=%d live=%d sent=%d invalid=%d clients=%d"),
		CounterUdpRecv, CounterTcpRecv, CounterServerInfo, CounterServerInfoHit, CounterServerList, CounterLive, CounterSent, CounterInvalid, TcpClients.Num());
}

int32 UAoaConnectServerSubsystem::GetOnlineServerCount() const
{
	int32 N = 0;
	for (const FAoaConnectServerEntry& E : Entries) { if (E.bShow && E.bOnline) { ++N; } }
	return N;
}

void UAoaConnectServerSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!bRunning) { return; }
	PollUdp();
	PollTcp();
}

void UAoaConnectServerSubsystem::PollUdp()
{
	if (!UdpSocket) { return; }
	uint8 Buf[2048];
	for (int32 i = 0; i < 64; ++i)
	{
		ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
		TSharedRef<FInternetAddr> Sender = SockSub->CreateInternetAddr();
		int32 BytesRead = 0;
		if (!UdpSocket->RecvFrom(Buf, sizeof(Buf), BytesRead, *Sender) || BytesRead <= 0)
		{
			break;
		}
		++CounterUdpRecv;
		TArray<uint8> Data;
		Data.Append(Buf, BytesRead);
		ProcessBuffer(Data, nullptr, Sender);
	}
}

void UAoaConnectServerSubsystem::PollTcp()
{
	if (!TcpListener) { return; }
	// aceita novas conexoes
	ISocketSubsystem* SockSub = ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM);
	for (int32 i = 0; i < 8; ++i)
	{
		bool bHasPending = false;
		TcpListener->HasPendingConnection(bHasPending);
		if (!bHasPending) { break; }
		TSharedRef<FInternetAddr> PeerAddr = SockSub->CreateInternetAddr();
		FSocket* Client = TcpListener->Accept(*PeerAddr, TEXT("AoaConnectClient"));
		if (!Client) { break; }
		Client->SetNonBlocking(true);
		FTcpClient C;
		C.Socket = Client;
		C.ConnectedAt = FPlatformTime::Seconds();
		TcpClients.Add(MoveTemp(C));
		// ServerInitSend: C1 04 00 01
		TArray<uint8> Init;
		Init.Add(0xC1); Init.Add(0x04); Init.Add(0x00); Init.Add(0x01);
		SendBytes(Client, nullptr, Init);
	}
	// le dados dos clientes
	const double Now = FPlatformTime::Seconds();
	for (int32 ci = TcpClients.Num() - 1; ci >= 0; --ci)
	{
		FTcpClient& C = TcpClients[ci];
		if (!C.Socket) { TcpClients.RemoveAt(ci); continue; }
		uint8 Buf[2048];
		bool bClosed = false;
		for (int32 k = 0; k < 16; ++k)
		{
			int32 BytesRead = 0;
			if (!C.Socket->Recv(Buf, sizeof(Buf), BytesRead))
			{
				const ESocketConnectionState State = C.Socket->GetConnectionState();
				if (State != SCS_Connected) { bClosed = true; }
				break;
			}
			if (BytesRead <= 0) { break; }
			++CounterTcpRecv;
			C.Buffer.Append(Buf, BytesRead);
			ProcessBuffer(C.Buffer, C.Socket, nullptr);
		}
		if (bClosed || (Now - C.ConnectedAt) > 600.0)
		{
			C.Socket->Close();
			ISocketSubsystem::Get(PLATFORM_SOCKETSUBSYSTEM)->DestroySocket(C.Socket);
			C.Socket = nullptr;
			TcpClients.RemoveAt(ci);
		}
	}
}

void UAoaConnectServerSubsystem::ProcessBuffer(TArray<uint8>& Buffer, FSocket* TcpClient, TSharedPtr<FInternetAddr> UdpSender)
{
	int32 Offset = 0;
	while (true)
	{
		const int32 Remaining = Buffer.Num() - Offset;
		if (Remaining < 3) { break; }
		const uint8* P = Buffer.GetData() + Offset;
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
			Buffer.RemoveAt(0, Buffer.Num());
			return;
		}
		if (Size < 3 || Size > 4096)
		{
			++CounterInvalid;
			Buffer.RemoveAt(0, Buffer.Num());
			return;
		}
		if (Remaining < Size) { break; }
		HandlePacket(P, Size, TcpClient, UdpSender);
		Offset += Size;
	}
	if (Offset > 0) { Buffer.RemoveAt(0, Offset); }
}

void UAoaConnectServerSubsystem::SendBytes(FSocket* TcpClient, const TSharedPtr<FInternetAddr>& UdpSender, const TArray<uint8>& Data)
{
	int32 Sent = 0;
	if (TcpClient)
	{
		TcpClient->Send(Data.GetData(), Data.Num(), Sent);
	}
	else if (UdpSender.IsValid() && UdpSocket)
	{
		UdpSocket->SendTo(Data.GetData(), Data.Num(), Sent, *UdpSender);
	}
	if (Sent > 0) { ++CounterSent; }
}

void UAoaConnectServerSubsystem::HandlePacket(const uint8* P, int32 Size, FSocket* TcpClient, const TSharedPtr<FInternetAddr>& UdpSender)
{
	if (Size < 4) { return; }
	const uint8 Head = P[2];
	if (bLogPackets)
	{
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ConnectServer]: recv head=0x%02X size=%d"), Head, Size);
	}
	if (Head == 0xF4)
	{
		const uint8 Sub = P[3];
		if (Sub == 0x03 && Size >= 5)
		{
			++CounterServerInfo;
			const int32 Code = P[4];
			const FAoaConnectServerEntry* Found = nullptr;
			for (const FAoaConnectServerEntry& E : Entries) { if (E.ServerCode == Code) { Found = &E; break; } }
			if (!Found || !Found->bShow || !Found->bOnline || !bJoinServerOnline) { return; }
			++CounterServerInfoHit;
			TArray<uint8> R;
			R.SetNumZeroed(22);
			R[0] = 0xC1; R[1] = 0x16; R[2] = 0xF4; R[3] = 0x03;
			FTCHARToUTF8 AddrUtf8(*Found->Address);
			const int32 CopyLen = FMath::Min<int32>(AddrUtf8.Length(), 15);
			FMemory::Memcpy(R.GetData() + 4, AddrUtf8.Get(), CopyLen);
			R[20] = static_cast<uint8>(Found->Port & 0xFF);
			R[21] = static_cast<uint8>((Found->Port >> 8) & 0xFF);
			SendBytes(TcpClient, UdpSender, R);
			return;
		}
		if (Sub == 0x06 || Sub == 0x02)
		{
			++CounterServerList;
			TArray<const FAoaConnectServerEntry*> Visible;
			if (bJoinServerOnline)
			{
				for (const FAoaConnectServerEntry& E : Entries)
				{
					if (E.bShow && E.bOnline) { Visible.Add(&E); }
				}
			}
			const int32 Count = Visible.Num();
			const int32 TotalSize = 8 + 4 * Count;
			TArray<uint8> R;
			R.SetNumZeroed(TotalSize);
			R[0] = 0xC2;
			R[1] = static_cast<uint8>((TotalSize >> 8) & 0xFF);
			R[2] = static_cast<uint8>(TotalSize & 0xFF);
			R[3] = 0xF4;
			R[4] = 0x06;
			R[5] = static_cast<uint8>((Count >> 8) & 0xFF);
			R[6] = static_cast<uint8>(Count & 0xFF);
			for (int32 i = 0; i < Count; ++i)
			{
				const FAoaConnectServerEntry& E = *Visible[i];
				const int32 O = 8 + i * 4;
				R[O + 0] = static_cast<uint8>(E.ServerCode & 0xFF);
				R[O + 1] = static_cast<uint8>((E.ServerCode >> 8) & 0xFF);
				R[O + 2] = static_cast<uint8>(E.UserTotal & 0xFF);
				R[O + 3] = 0;
			}
			SendBytes(TcpClient, UdpSender, R);
			return;
		}
		return;
	}
	if (Head == 0x01 && Size >= 6)
	{
		// GameServer live: WORD ServerCode, BYTE UserTotal ...
		++CounterLive;
		const int32 Code = ReadLE16(P + 3);
		const int32 Users = P[5];
		for (FAoaConnectServerEntry& E : Entries)
		{
			if (E.ServerCode == Code) { E.bOnline = true; E.UserTotal = Users; break; }
		}
		return;
	}
	if (Head == 0x02 && Size >= 7)
	{
		// JoinServer live: DWORD QueueSize
		++CounterLive;
		(void)ReadLE32(P + 3);
		bJoinServerOnline = true;
		return;
	}
}
