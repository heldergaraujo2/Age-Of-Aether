#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaJoinServerSubsystem.generated.h"

class FSocket;

/**
 * JoinServer reconstruido dentro do Unreal (protocolo do SOURCE/MuServer/JoinServer Season 6, TCP 55970).
 * Camada de contas/autenticacao entre GameServer e o mundo:
 *  - C1:00 ServerInfo -> C1:00 result=1 ItemCount=0
 *  - C1:01 ConnectAccount (index, account, password, ip) -> C1:01 (PersonalCode[14], result 0/1/2/3/4, BlockCode, AccountLevel)
 *  - C1:02 DisconnectAccount -> C1:02 result 0/1
 *  - C1:03 MapServerMove -> C1:03 result + AuthCode1..4
 *  - C1:04 MapServerMoveAuth -> C1:04 result 1/2/4 + PersonalCode/BlockCode/LastServerCode/map/x/y/AccountLevel
 *  - C1:05 AccountLevel -> C1:05 AccountLevel
 *  - C1:10 MapServerMoveCancel (sem resposta)
 *  - C1:11 AccountLevelSave (grava no store)
 *  - C1:20 ServerUserInfo (cur/max usuarios do GameServer)
 *  - C1:30 ExternalDisconnect -> envia C1:02 result=0 ao GameServer dono da conta
 *  - C1:2F ServerMessage -> broadcast C1:2F
 * UDP live para o ConnectServer: C1 08 02 00 <QueueSize DWORD> (marca JoinServer online).
 * Os layouts seguem o empacotamento MSVC padrao dos structs SDHP_* do JoinServer original (nao packed).
 * Contas persistidas em Saved/AoaSaves/joinserver_accounts.json (semeada de gameserver_accounts.json).
 * Configuracao: Config/AoaGameData/server.json (join_server) + runtime.json -> "join_server".
 */
UCLASS()
class UAoaJoinServerSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bRunning; }

	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool StartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") void StopServer();
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool RestartServer();
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool ReloadAccounts();
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool SaveAccounts() const;
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool IsRunning() const { return bRunning; }
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") int32 GetPort() const { return Port; }
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") FString GetStatus() const { return Status; }
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") FString GetAccountsSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") FString GetSessionSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") FString GetServerSummary() const;
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") FString GetCounters() const;
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") FString GetAccountSummary(const FString& Account) const;
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool AddAccount(const FString& Account, const FString& Password, int32 AccountLevel);
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool SetAccountLevel(const FString& Account, int32 AccountLevel);
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") int32 GetOnlineAccountCount() const { return Sessions.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Network|JoinServer") bool SendLiveNow();

private:
	struct FAccountInfo
	{
		FString Account;
		FString Password;
		FString PersonalCode = TEXT("11111111111111");
		int32 BlockCode = 0;
		int32 AccountLevel = 0;
		int64 ExpireTime = 0;
	};

	struct FAccountSession
	{
		FString Account;
		FString IpAddress;
		int32 UserIndex = 0;
		int32 GameServerCode = 0;
		FSocket* OwnerSocket = nullptr;
		bool bMapServerMove = false;
		double MapServerMoveTime = 0.0;
		int32 LastServerCode = -1;
		int32 NextServerCode = -1;
		int32 Map = 0;
		int32 X = 0;
		int32 Y = 0;
		uint32 AuthCode1 = 0;
		uint32 AuthCode2 = 0;
		uint32 AuthCode3 = 0;
		uint32 AuthCode4 = 0;
	};

	struct FTcpClient
	{
		FSocket* Socket = nullptr;
		TArray<uint8> Buffer;
		double ConnectedAt = 0.0;
		FString ServerName;
		int32 ServerPort = 0;
		int32 ServerCode = -1;
		int32 CurUsers = 0;
		int32 MaxUsers = 0;
		bool bServerRegistered = false;
	};

	void LoadRuntimeConfig();
	void SeedAccountsIfMissing();
	void PollClients();
	void ProcessBuffer(FTcpClient& Client);
	void HandlePacket(FTcpClient& Client, const uint8* P, int32 Size, uint8 Head);
	void RemoveClient(int32 Index);
	void CloseSockets();
	void SendTo(FSocket* Socket, const TArray<uint8>& Data);
	void SendFramework(FSocket* Socket, uint8 Head, int32 Size, const TArray<uint8>& Payload);
	FAccountInfo* FindAccount(const FString& Account);
	const FAccountInfo* FindAccount(const FString& Account) const;
	int32 FindSession(const FString& Account) const;
	FTcpClient* FindClientBySocket(FSocket* Socket);
	FTcpClient* FindClientByServerCode(int32 ServerCode);
	bool EnsureLiveSocket();
	bool SendLivePacket();
	int32 FindFreeUserIndex() const;

	FSocket* Listener = nullptr;
	FSocket* UdpSocket = nullptr;
	TArray<FTcpClient> Clients;
	TArray<FAccountInfo> Accounts;
	TArray<FAccountSession> Sessions;

	FString AccountsFile;
	FString Status = TEXT("parado");
	int32 Port = 55970;
	int32 ConnectUdpPort = 55557;
	FString ConnectHost = TEXT("127.0.0.1");
	int32 MaxAccounts = 25;
	double LiveInterval = 5.0;
	bool bConfigEnabled = true;
	bool bAutoOnline = true;
	bool bCaseSensitive = false;
	bool bRunning = false;
	double NextLiveTime = 0.0;

	// contadores
	int32 CounterFrames = 0;
	int32 CounterServerInfo = 0;
	int32 CounterConnectOk = 0;
	int32 CounterConnectFail = 0;
	int32 CounterDisconnects = 0;
	int32 CounterMoves = 0;
	int32 CounterMoveAuths = 0;
	int32 CounterLevelQueries = 0;
	int32 CounterLevelSaves = 0;
	int32 CounterUserInfos = 0;
	int32 CounterBroadcasts = 0;
	int32 CounterAlreadyConnected = 0;
	int32 CounterExternalDisconnects = 0;
	int32 CounterLiveSent = 0;
	int32 CounterLiveFailed = 0;
	int32 CounterInvalid = 0;
};
