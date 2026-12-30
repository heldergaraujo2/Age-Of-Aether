#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaConnectServerSubsystem.generated.h"

class FSocket;
class FInternetAddr;

USTRUCT(BlueprintType)
struct FAoaConnectServerEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "ConnectServer") int32 ServerCode = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ConnectServer") FString ServerName;
	UPROPERTY(BlueprintReadOnly, Category = "ConnectServer") FString Address;
	UPROPERTY(BlueprintReadOnly, Category = "ConnectServer") int32 Port = 0;
	UPROPERTY(BlueprintReadOnly, Category = "ConnectServer") bool bShow = true;
	UPROPERTY(BlueprintReadOnly, Category = "ConnectServer") bool bOnline = false;
	UPROPERTY(BlueprintReadOnly, Category = "ConnectServer") int32 UserTotal = 0;
};

/**
 * ConnectServer reconstruido dentro do Unreal (protocolo do MuServerX603_OGOCX Season 6).
 * Escuta TCP (ConnectServerPortTCP=44405) e UDP (ConnectServerPortUDP=55557) e responde:
 *  - C1 05 F4 03 <ServerCode>  -> C1 16 F4 03 + endereco[16] + porta (WORD LE)
 *  - C1 04 F4 06 / F4 02       -> C2 <size> F4 06 <count> + [WORD code][BYTE total][BYTE type=0] *
 *  - ao conectar TCP           -> C1 04 00 01 (ServerInit)
 *  - GameServer live (C1 .. 01) e JoinServer live (C1 .. 02) atualizam estado/online.
 * Configuracoes: Config/AoaGameData/server.json (portas, ServerList) e runtime.json (enabled, auto_online...).
 */
UCLASS()
class UAoaConnectServerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bRunning; }

	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") bool StartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") void StopServer();
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") bool RestartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") bool IsRunning() const { return bRunning; }
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") FString GetStatus() const { return Status; }
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") FString GetServerListSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") FString GetCounters() const;
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") int32 GetPortUdp() const { return PortUdp; }
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") int32 GetPortTcp() const { return PortTcp; }
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") bool IsJoinServerOnline() const { return bJoinServerOnline; }
	UFUNCTION(BlueprintCallable, Category = "Network|ConnectServer") int32 GetOnlineServerCount() const;

private:
	struct FTcpClient
	{
		FSocket* Socket = nullptr;
		TArray<uint8> Buffer;
		double ConnectedAt = 0.0;
	};

	void LoadRuntimeConfig();
	void RefreshEntries();
	void PollUdp();
	void PollTcp();
	void ProcessBuffer(TArray<uint8>& Buffer, FSocket* TcpClient, TSharedPtr<FInternetAddr> UdpSender);
	void HandlePacket(const uint8* P, int32 Size, FSocket* TcpClient, const TSharedPtr<FInternetAddr>& UdpSender);
	void SendBytes(FSocket* TcpClient, const TSharedPtr<FInternetAddr>& UdpSender, const TArray<uint8>& Data);
	void CloseSockets();

	FSocket* UdpSocket = nullptr;
	FSocket* TcpListener = nullptr;
	TArray<FTcpClient> TcpClients;

	TArray<FAoaConnectServerEntry> Entries;
	FString Status = TEXT("parado");
	FString ListenIp = TEXT("0.0.0.0");
	int32 PortTcp = 44405;
	int32 PortUdp = 55557;
	bool bRunning = false;
	bool bJoinServerOnline = false;
	bool bAutoJoinOnline = true;
	bool bAutoGameOnline = true;
	bool bConfigEnabled = true;
	bool bLogPackets = false;

	// contadores
	int32 CounterUdpRecv = 0;
	int32 CounterTcpRecv = 0;
	int32 CounterServerInfo = 0;
	int32 CounterServerList = 0;
	int32 CounterLive = 0;
	int32 CounterSent = 0;
	int32 CounterServerInfoHit = 0;
	int32 CounterInvalid = 0;
};
