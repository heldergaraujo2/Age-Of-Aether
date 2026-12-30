#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaEventSubsystem.generated.h"

class AAoaCharacter;
class AAoaEnemyActor;

/** U10 - Eventos: agenda/relogio deterministico, inscricao/elegibilidade, fases, objetivos,
 *  conclusao/falha, premiacao transacional/idempotente, cooldown e ranking de evento.
 *  Todo o estado e local/sessao (sem SQL/rede legado); os widgets apenas apresentam e solicitam. */

UENUM(BlueprintType)
enum class EAoaEventPhase : uint8
{
	Scheduled,
	Active,
	Ended
};

UENUM(BlueprintType)
enum class EAoaEventResultCode : uint8
{
	Ok,
	InvalidEvent,
	NotActive,
	NotScheduled,
	AlreadyEntered,
	NotEntered,
	LeftEvent,
	LevelTooLow,
	OnCooldown,
	PlayerDead,
	EventEnded,
	NotCompleted,
	AlreadyRewarded,
	RewardPending,
	InventoryFull,
	RewardFailed
};

USTRUCT(BlueprintType)
struct FAoaEventDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FName EventId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FString Description;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	bool bEnabled = true;

	/** Inicio da primeira ocorrencia em segundos do relogio do mundo. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	float FirstStartSeconds = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	float DurationSeconds = 180.f;

	/** Intervalo entre ocorrencias; 0 = ocorrencia unica. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	float RepeatIntervalSeconds = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	int32 MinLevel = 1;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	int32 ObjectiveKills = 5;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	int32 RewardGold = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FName RewardItemId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	int32 RewardItemQty = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	float CooldownSeconds = 120.f;

	/** Filtro opcional por MonsterId; vazio = conta qualquer monstro. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Event")
	FName TargetMonsterId;
};

USTRUCT(BlueprintType)
struct FAoaEventState
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FName EventId;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	EAoaEventPhase Phase = EAoaEventPhase::Scheduled;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 Occurrence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	double StartTime = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	double EndTime = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bParticipant = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bCompleted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bFailed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bWasLeft = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bRewardGranted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bRewardPending = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 Score = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	double EnteredAt = -1.0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	double CooldownUntil = -1.0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FString ResultDetail;
};

USTRUCT(BlueprintType)
struct FAoaEventActionResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	EAoaEventResultCode Code = EAoaEventResultCode::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FString Detail;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bCompleted = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	bool bRewardClaimed = false;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int64 RewardGold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FName RewardItemId;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 RewardItemQty = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FGuid ItemInstanceId;

	static FAoaEventActionResult MakeOk(const FString& InDetail) { FAoaEventActionResult R; R.bSuccess = true; R.Code = EAoaEventResultCode::Ok; R.Detail = InDetail; return R; }
	static FAoaEventActionResult MakeError(EAoaEventResultCode InCode, const FString& InDetail) { FAoaEventActionResult R; R.bSuccess = false; R.Code = InCode; R.Detail = InDetail; return R; }
};

USTRUCT(BlueprintType)
struct FAoaEventLeaderboardEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FName EventId;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FString Name;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 Kills = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 Score = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	double TimeSeconds = 0.0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 Occurrence = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 Rank = 0;
};

USTRUCT(BlueprintType)
struct FAoaPendingReward
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int64 Gold = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	FName ItemId;

	UPROPERTY(BlueprintReadOnly, Category = "Event")
	int32 ItemQty = 0;
};

DECLARE_MULTICAST_DELEGATE(FOnAoaEventChanged);

/** U12 ciclo 2: estado persistivel de eventos (cooldowns, leaderboard e recompensas pendentes). */
struct FAoaEventsPersistBackup
{
	TMap<FName, double> Cooldowns;
	TArray<FAoaEventLeaderboardEntry> Leaderboard;
	TMap<FName, FAoaPendingReward> PendingRewards;
};

UCLASS()
class UAoaEventSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	// ---------------------------------------------------------------- Catalogo / agenda
	/** Catalogo padrao U10 (2 eventos: invasao e cacada). */
	void ResetCatalogToDefaults();

	/** P-UE-46 (CP-046): registra as 38 instancias de evento do Mundo Aberto (7 templates/familias) na agenda. */
	int32 RegisterWorldEventInstances();

	/** P-UE-46 (CP-050): desativa os 2 eventos legados U10 em mapas-template de evento. */
	void DisableLegacyDefaultEvents();

	/** P-UE-46 (CP-050): forca uma instancia a ficar ATIVA agora por DurationSeconds (override de agenda). */
	bool ForceActivateEvent(FName EventId, float DurationSeconds, FString& OutError);

	/** P-UE-46 (CP-050): ativa a instancia selecionada via ?Instance= e inscreve o jogador automaticamente. */
	FAoaEventActionResult StartInstanceNow(AAoaCharacter* Player, FName EventId, float DurationSeconds = 1800.f);
	void ClearEvents();
	bool RegisterEvent(const FAoaEventDefinition& Def);
	TArray<FAoaEventDefinition> GetDefinitions() const { return Definitions; }
	const FAoaEventDefinition* FindDefinition(FName EventId) const;

	/** Relogio deterministico para testes (segundos). */
	void SetDebugTimeOverride(double Seconds) { DebugTimeOverride = Seconds; bScheduleDirty = true; }
	void ClearDebugTimeOverride() { DebugTimeOverride = -1.0; bScheduleDirty = true; }
	bool HasDebugTimeOverride() const { return DebugTimeOverride >= 0.0; }
	double GetNowSeconds() const;

	/** Recalcula fases/ocorrencias e dispara transicoes (chamado no Tick e antes de acoes). */
	void UpdateSchedule();

	TArray<FAoaEventState> GetEventStates();
	bool GetEventState(FName EventId, FAoaEventState& OutState);
	bool GetActiveEvent(FAoaEventState& OutState);
	bool HasActiveEvent();
	double GetCooldownRemaining(FName EventId) const;

	// ---------------------------------------------------------------- Participacao / objetivo / premiacao
	FAoaEventActionResult TryEnterEvent(AAoaCharacter* Player, FName EventId = NAME_None);
	FAoaEventActionResult TryLeaveEvent(AAoaCharacter* Player, FName EventId = NAME_None);
	FAoaEventActionResult ClaimReward(AAoaCharacter* Player, FName EventId = NAME_None);
	FAoaEventActionResult ClaimAllPendingRewards(AAoaCharacter* Player);

	/** Hook de combate: conta a morte do monstro para o participante do evento ativo. */
	void NotifyEnemyKilled(AAoaCharacter* Player, AAoaEnemyActor* Enemy);

	/** Custo/score por abate (100 por monstro) e conclusao. */
	int32 GetScorePerKill() const { return 100; }

	// ---------------------------------------------------------------- Ranking de evento
	TArray<FAoaEventLeaderboardEntry> GetLeaderboard(FName EventId = NAME_None, int32 MaxEntries = 10) const;

	/** Ultimo resultado/erro de acao (diagnostico e UI). */
	const FAoaEventActionResult& GetLastResult() const { return LastResult; }

	/** U12 ciclo 2: backup/restauracao de cooldowns, leaderboard e recompensas pendentes. */
	FAoaEventsPersistBackup BackupPersistState() const;
	void RestorePersistState(const TMap<FName, double>& InCooldowns, const TArray<FAoaEventLeaderboardEntry>& InLeaderboard, const TMap<FName, FAoaPendingReward>& InPending);

	FOnAoaEventChanged OnEventsChanged;

protected:
	TArray<FAoaEventDefinition> Definitions;
	TArray<FAoaEventState> States;
	TArray<FAoaEventLeaderboardEntry> Leaderboard;
	TMap<FName, double> Cooldowns;
	TMap<FName, FAoaPendingReward> PendingRewards;
	/** Janela ativa forcada por StartInstanceNow/ForceActivateEvent (instancia selecionada no mapa-template). */
	TMap<FName, double> ForcedStartTimes;
	TMap<FName, double> ForcedEndTimes;
	TWeakObjectPtr<AAoaCharacter> Participant;
	double DebugTimeOverride = -1.0;
	bool bScheduleDirty = true;
	FAoaEventActionResult LastResult;

	FAoaEventState* FindState(FName EventId);
	const FAoaEventState* FindState(FName EventId) const;
	FAoaEventState* FindActiveState();
	const FAoaEventDefinition* FindActiveDefinition(FAoaEventState** OutState = nullptr);
	int32 ComputeOccurrence(const FAoaEventDefinition& Def, double Now, EAoaEventPhase& OutPhase, double& OutStart, double& OutEnd) const;
	void ResetOccurrenceState(FAoaEventState& State);
	void CompleteActiveEvent(FAoaEventState& State, const FAoaEventDefinition& Def, AAoaCharacter* Player, const FString& Reason);
	void FailActiveEvent(FAoaEventState& State, const FAoaEventDefinition& Def, AAoaCharacter* Player, const FString& Reason);
	FAoaEventActionResult TryGrantReward(AAoaCharacter* Player, const FAoaEventDefinition& Def, bool bFromClaim);
	void RecordLeaderboard(FName EventId, const FString& Name, int32 Kills, int32 Score, double TimeSeconds, int32 Occurrence);
	void PostSystem(AAoaCharacter* Player, const FString& Message);
	void BroadcastChanged();
};
