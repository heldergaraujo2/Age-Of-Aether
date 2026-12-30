#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaOriginalEventDirector.generated.h"

class AActor;
class AAoaCharacter;
class AAoaEnemyActor;
class AAoaArenaPortalActor;

/** Definicao editavel de arena de evento (Config/AoaGameData/arenas.json + events.json + event_bags.json). */
USTRUCT(BlueprintType)
struct FAoaArenaDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Arena") FString EventFile;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") FString Name;
	/** "Kills" | "KillAndInteract" | "BossKill" */
	UPROPERTY(BlueprintReadOnly, Category = "Arena") FString Objective;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") FString ObjectiveLabel;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") int32 KillsRequired = 5;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") int32 WaveSize = 3;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") bool bInteractAfterKills = false;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") int32 BossMonsterId = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") TArray<int32> MonsterIds;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") int32 RewardBagId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") FString RewardBagName;
	UPROPERTY(BlueprintReadOnly, Category = "Arena") float ArenaRadiusCm = 700.f;
};

/**
 * Diretor de eventos, invasoes e arenas originais do MuServer S6:
 *  - Invasoes: spawns bInvasion de spawns.json (grupo 3) nos mapas existentes.
 *  - Eventos: agenda os 15 arquivos de events.json; InvasionManager.dat dispara a invasao.
 *  - Arenas (BloodCastle/DevilSquare/ChaosCastle/Crywolf/Kanturu/DoubleGoer/ImperialGuardian/
 *    IllusionTemple/Raklion/CastleDeep): portal clicavel + ondas de monstros originais +
 *    objetivos (abates / abates+interacao / chefe) + tempo de events.json + recompensa de event_bags.json.
 *  - EventItemBag: sorteio real (item mu.<id> + Zen).
 * Configuracao em Config/AoaGameData/runtime.json -> "events" e arenas.json (editavel).
 */
UCLASS()
class UAoaOriginalEventDirector : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bEnabled || ActiveEvent.Len() > 0 || InvasionActors.Num() > 0 || bArenaActive; }

	UFUNCTION(BlueprintCallable, Category = "Events|Original") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Events|Original") int32 StartInvasion(int32 Group = 3, float Density = 0.25f, int32 MaxSpawners = 4);
	UFUNCTION(BlueprintCallable, Category = "Events|Original") int32 ClearInvasion();
	UFUNCTION(BlueprintCallable, Category = "Events|Original") bool StartEvent(const FString& EventKey, float DurationSeconds = -1.f);
	UFUNCTION(BlueprintCallable, Category = "Events|Original") bool StopActiveEvent();
	UFUNCTION(BlueprintCallable, Category = "Events|Original") FString GetEventsList() const;
	UFUNCTION(BlueprintCallable, Category = "Events|Original") FString GetStatus() const;
	UFUNCTION(BlueprintCallable, Category = "Events|Original") FString GetInvasionReport() const { return InvasionReport; }
	UFUNCTION(BlueprintCallable, Category = "Events|Original") FString GetActiveEvent() const { return ActiveEvent; }
	UFUNCTION(BlueprintCallable, Category = "Events|Original") int32 GetActiveInvasionSpawners() const;
	UFUNCTION(BlueprintCallable, Category = "Events|Original") FString RollEventBagForCharacter(int32 BagId, AAoaCharacter* Player, int32 Seed = -1);

	// ---- Arenas de evento
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") FString GetArenasList() const;
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") FString GetArenaStatus() const;
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") FString GetLastArenaReport() const { return LastArenaReport; }
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") bool IsArenaActive() const { return bArenaActive; }
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") bool FindArenaDef(const FString& EventFile, FAoaArenaDef& Out) const;
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") int32 ParseEventTimeSeconds(const FString& EventFile, int32 DefaultSeconds = 300) const;
	/** Cria apenas o portal clicavel da arena perto do jogador. */
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") AAoaArenaPortalActor* SpawnArenaPortal(const FString& EventFile, AAoaCharacter* Player);
	/** Entrada pelo portal (ou reentrada): inicia a arena se nao estiver ativa. */
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") bool EnterArenaFromPortal(const FString& EventFile, AAoaCharacter* Player);
	/** Inicia a arena diretamente: centro no jogador, onda inicial, objetivo e recompensa. */
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") bool StartArena(const FString& EventFile, AAoaCharacter* Player, float DurationSeconds = -1.f);
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") bool TryInteractArenaObjective(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") void ClearArena();
	/** Helper de teste: aplica dano letal em ate Count inimigos da arena ativa. */
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") int32 DevKillArenaEnemies(int32 Count);

private:
	bool LoadRuntime();
	void TickSchedule();
	void TickArena(double Now);
	void NotifyPlayers(const FString& Message);
	void SpawnArenaWave();
	AAoaEnemyActor* SpawnArenaEnemy(int32 MonsterIndex);
	void DestroyArenaActors();
	void CompleteArena(AAoaCharacter* Player);
	AAoaCharacter* ResolveArenaPlayer() const;
	void LoadArenas();

	UPROPERTY()
	TArray<TObjectPtr<AActor>> InvasionActors;
	UPROPERTY()
	TArray<TObjectPtr<AActor>> ArenaActors;
	UPROPERTY()
	TArray<TObjectPtr<AAoaEnemyActor>> ArenaEnemies;

	TArray<FAoaArenaDef> Arenas;
	TArray<bool> ArenaEnemyCounted;
	TWeakObjectPtr<AAoaCharacter> ArenaPlayer;
	TWeakObjectPtr<AAoaArenaPortalActor> ArenaInteractMarker;

	TArray<FString> Rotation;
	int32 RotationIndex = 0;
	int32 InvasionGroup = 3;
	bool bEnabled = true;
	bool bAutoSchedule = false;
	bool bInvasionOnEventStart = true;
	bool bAnnounce = true;
	bool bInvasionOwnedByEvent = false;
	bool bArenaEnabled = true;
	bool bArenaRewardOnComplete = true;
	float ScheduleInterval = 60.f;
	float EventDuration = 120.f;
	float InvasionDensity = 0.25f;
	float ArenaDefaultDuration = 300.f;
	int32 MaxInvasionSpawners = 4;
	int32 CounterEventsStarted = 0;
	int32 CounterInvasionsStarted = 0;
	int32 CounterBagRolls = 0;
	int32 CounterArenasStarted = 0;
	int32 CounterArenasCompleted = 0;
	FString ActiveEvent;
	double ActiveEventStart = 0.0;
	double ActiveEventUntil = 0.0;
	double NextScheduleTime = 0.0;
	FString InvasionReport = TEXT("nenhuma invasao ativa");
	FString LastBagReport;

	// estado da arena ativa
	FString ActiveArenaFile;
	FString ArenaObjective;
	FString LastArenaReport = TEXT("nenhuma arena executada");
	FVector ArenaCenter = FVector::ZeroVector;
	FVector ArenaPortalLocation = FVector::ZeroVector;
	int32 ArenaKills = 0;
	int32 ArenaKillsRequired = 0;
	int32 ArenaWave = 0;
	bool bArenaActive = false;
	bool bArenaCompleted = false;
	bool bArenaInteractReady = false;
	bool bArenaInteractDone = false;
	double ArenaUntil = 0.0;
};
