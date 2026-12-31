#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaOriginalQuestSubsystem.generated.h"

class AAoaCharacter;
class AAoaEnemyActor;
class FSocket;

UENUM(BlueprintType)
enum class EAoaOriginalQuestState : uint8
{
	Locked,
	Available,
	InProgress,
	Completed
};

USTRUCT(BlueprintType)
struct FAoaQuestItemChoice
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") FString Label;
};

USTRUCT(BlueprintType)
struct FAoaQuestKillObjective
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 MonsterId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") FString MonsterName;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 Required = 0;
};

USTRUCT(BlueprintType)
struct FAoaOriginalQuestInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 Index = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") FString Title;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") FString Description;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 OrigMinLevel = 150;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 MinLevel = 150;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 NpcMonsterId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") FString NpcName;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 PrereqQuest = -1;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 RequiredZen = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") TArray<FAoaQuestItemChoice> ItemChoices;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") TArray<FAoaQuestKillObjective> KillObjectives;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") int32 RewardPoints = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") bool bRewardChange1 = false;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") bool bRewardHero = false;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") bool bRewardCombo = false;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") bool bRewardChange2 = false;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") FString RewardsText;
	UPROPERTY(BlueprintReadOnly, Category = "Quest") EAoaOriginalQuestState State = EAoaOriginalQuestState::Locked;
};

/**
 * Quests originais (quests.json = Data/Quest/Quest.txt + QuestObjective.txt + QuestReward.txt):
 * cadeia de Marlon (indices 0..6) com objetivos reais:
 *  - Type 2 MONEY (Zen), Type 1 ITEM (item original mu.<id>, alternativas por classe), Type 4 MONSTER (abates).
 *  - Recompensas: POINT (Type 1), CHANGE1 (2), HERO (4), COMBO (8), CHANGE2 (16).
 * Estados: Locked -> Available -> InProgress -> Completed. Config em runtime.json -> "quests":
 * level_scale (1.0 = niveis originais 150..400), consume_zen (true), consume_items (true).
 */
UCLASS()
class UAoaOriginalQuestSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bPersistServer || Socket != nullptr; }

	/** Persistencia (UE-CP-077): arquivo local Saved/AoaSaves/quest_progress.json + DataServer (C1 34 QuestGet / C1 35 QuestSave). */
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString ResolveAccount(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString ResolveCharacter(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") bool SaveProgress(AAoaCharacter* Player = nullptr);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") bool LoadProgress(AAoaCharacter* Player = nullptr);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") void ClearMemoryOnly();
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") bool RequestServerLoad(AAoaCharacter* Player = nullptr);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString GetPersistenceSummary(AAoaCharacter* Player = nullptr) const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") void EncodeQuestBytes(TArray<uint8>& Out) const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") void DecodeQuestBytes(const TArray<uint8>& In);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString GetQuestBytesHex() const;

	UFUNCTION(BlueprintCallable, Category = "Quests|Original") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") int32 GetQuestCount() const { return Quests.Num(); }
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") TArray<FAoaOriginalQuestInfo> GetQuests() const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") bool GetQuest(int32 Index, FAoaOriginalQuestInfo& Out) const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString GetStatus() const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString GetProgressText(int32 Index, AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString AcceptQuest(int32 Index, AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString TurnInQuest(int32 Index, AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString PrepareQuestKit(int32 Index, AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString DevRegisterKill(int32 MonsterId, int32 Count = 1);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") void ResetProgress();
	/** Chamado por AAoaEnemyActor ao morrer: contabiliza abates para objetivos Type 4 (mu.monster.<id>). */
	void NotifyEnemyKilled(AAoaCharacter* Player, AAoaEnemyActor* Enemy);
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") int32 GetGrantedPoints() const { return GrantedPoints; }
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") int32 GetClassChangeTier() const { return ClassChangeTier; }
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") bool IsHero() const { return bHero; }
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") bool HasCombo() const { return bCombo; }
	UFUNCTION(BlueprintCallable, Category = "Quests|Original") FString GetLastResult() const { return LastResult; }

private:
	struct FQuestKill
	{
		int32 MonsterId = 0;
		FString MonsterName;
		int32 Required = 0;
	};
	struct FQuestData
	{
		int32 Index = 0;
		FString Title;
		FString Description;
		int32 OrigMinLevel = 150;
		int32 NpcMonsterId = 0;
		FString NpcName;
		int32 PrereqQuest = -1;
		int32 RequiredZen = 0;
		TArray<FAoaQuestItemChoice> ItemChoices;
		TArray<FQuestKill> KillObjectives;
		int32 RewardPoints = 0;
		bool bChange1 = false;
		bool bHero = false;
		bool bCombo = false;
		bool bChange2 = false;
		FString RewardsText;
	};
	enum class EState : uint8 { Locked = 0, Available = 1, InProgress = 2, Completed = 3 };

	void LoadRuntime();
	void LoadQuests();
	AAoaCharacter* ResolvePlayer(AAoaCharacter* InPlayer) const;
	int32 GetPlayerLevel(AAoaCharacter* Player) const;
	int32 ScaledMinLevel(int32 OrigMin) const;
	void RefreshStates(AAoaCharacter* Player);
	int32 FindQuestIndex(int32 Index) const;
	int32 CountItem(AAoaCharacter* Player, int32 MuItemId) const;
	bool HasAnyItem(AAoaCharacter* Player, const FQuestData& Q, int32& OutChoiceIdx) const;
	bool KillsSatisfied(const FQuestData& Q) const;
	int32 GetState(int32 Index) const { return States.IsValidIndex(Index) ? States[Index] : 0; }
	bool LoadStoreRecord(const FString& Account, const FString& Character);
	bool SaveStoreRecord(const FString& Account, const FString& Character) const;
	void PersistProgress(AAoaCharacter* Player);
	bool EnsureSocket();
	void CloseSocket();
	void PollSocket();
	bool SendPacket(const TArray<uint8>& Data);
	bool SendServerInfo();
	bool SendQuestGet(const FString& Account, const FString& Character);
	bool SendQuestSave(const FString& Account, const FString& Character);
	void HandleNetPacket(const uint8* P, int32 Size, uint8 Head);
	bool LoadExtStore();
	bool SaveExtStore() const;
	/** SC-01G: mirrors the server-confirmed class tier into the local GameServer projection (same process architecture). */
	void NotifyGameServerTier(AAoaCharacter* Player);

	FSocket* Socket = nullptr;
	TArray<uint8> NetBuffer;
	FString StoreFile;
	FString Host = TEXT("127.0.0.1");
	int32 Port = 55960;
	bool bPersistSave = true;
	bool bPersistServer = true;
	bool bServerRegistered = false;
	bool bServerDirty = false;
	bool bAwaitServerLoad = false;
	bool bServerLoadRequested = false;
	double NextConnectAttempt = 0.0;
	FString DefaultAccount = TEXT("teste");
	int32 CounterServerSaves = 0;
	int32 CounterServerLoads = 0;
	int32 CounterServerFails = 0;
	FString PersistLast = TEXT("nenhuma persistencia executada");

	TArray<FQuestData> Quests;
	TArray<int32> States; // paralelo a Quests
	TMap<int32, int32> KillsByMonster;
	float LevelScale = 1.0f;
	bool bConsumeZen = true;
	bool bConsumeItems = true;
	int32 GrantedPoints = 0;
	int32 ClassChangeTier = 0;
	bool bHero = false;
	bool bCombo = false;
	FString LastResult = TEXT("nenhuma acao de quest executada");
};
