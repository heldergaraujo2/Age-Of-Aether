#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "AoaMasterSkillSubsystem.generated.h"

class AAoaCharacter;

/** Efeitos de combate da Arvore Master (dano por skill Improved/Enhanced, criticos, reducoes). */
USTRUCT(BlueprintType)
struct FAoaMasterCombatEffects
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float CriticalDamageRate = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float DoubleDamageRate = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float ExcellentDamageRate = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float IgnoreDefenseRate = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float ReflectDamagePct = 0.f;
	// UE-CP-110: procs Enhanced (MasterSkillTree.h: 393 Ice Storm / 514 Fire Burst / 516 Earthquake)
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float IceStormEnhancedRate = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float FireBurstEnhancedRate = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float EarthquakeEnhancedRate = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float ManaCostReductionPct = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float CooldownReductionPct = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") float SkillDamageAllPct = 0.f;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") TMap<int32, float> SkillDamageBySkill;

	float GetSkillDamagePct(int32 MuSkillId) const
	{
		const float* P = SkillDamageBySkill.Find(MuSkillId);
		return SkillDamageAllPct + (P ? *P : 0.f);
	}
};

USTRUCT(BlueprintType)
struct FAoaMasterNodeInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 Id = 0;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 Group = 0;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 Rank = 0;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 MinLevel = 1;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 MaxLevel = 20;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 CostPoints = 1;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 ReqSkill1 = 0;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 ReqSkill2 = 0;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") int32 RelatedSkill = 0;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") bool bClassAllowed = true;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") FString FirstValue;
	UPROPERTY(BlueprintReadOnly, Category = "MasterTree") FString MaxValue;
};

/**
 * Arvore Master original (MasterSkillTree.txt -> Config/AoaGameData/master_skill_tree.json, 275 nos, 3 grupos).
 * Regras reconstruidas do CMasterSkillTree (MasterSkillTree.cpp):
 *  - custo por nivel = MinLevel pontos (MasterPoint -= MinLevel);
 *  - Rank > 1 exige um no aprendido do Rank-1 no mesmo grupo (CheckMasterRequireGroup);
 *  - RequireSkill1/2 exigem o no requisito aprendido >= 1;
 *  - classe precisa ser permitida no no (classes[classe] != 0);
 *  - MaxLevel = maxLevel do arquivo (20 ou 10);
 *  - pontos: runtime master_tree (starting_points + points_per_level * max(0, level - min_level) - gastos).
 * Persistencia: Saved/AoaSaves/master_tree.json (por conta + personagem).
 */
UCLASS()
class UAoaMasterSkillSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, Category = "MasterTree") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "MasterTree") bool LoadTree();
	UFUNCTION(BlueprintCallable, Category = "MasterTree") bool LoadStore();
	UFUNCTION(BlueprintCallable, Category = "MasterTree") bool SaveStore() const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") int32 GetNodeCount() const { return NodeOrder.Num(); }
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetClass() const { return ClassCode; }
	UFUNCTION(BlueprintCallable, Category = "MasterTree") bool SetClass(const FString& InClass);
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetLastResult() const { return LastResult; }
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString ResolveAccount(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString ResolveCharacter(AAoaCharacter* Player, const FString& CharacterName = FString()) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") bool GetNodeInfo(int32 NodeId, FAoaMasterNodeInfo& Out) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") TArray<int32> GetNodesByGroup(int32 Group) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") int32 GetLearnedLevel(const FString& Account, const FString& Character, int32 NodeId) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") int32 GetSpentPoints(const FString& Account, const FString& Character) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") int32 GetTotalPoints(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") int32 GetAvailablePoints(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetNodeStatusText(AAoaCharacter* Player, int32 NodeId) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetSummary(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetGroupSummary(AAoaCharacter* Player, int32 Group, int32 Page, int32 PerPage) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString LearnNode(AAoaCharacter* Player, int32 NodeId, const FString& CharacterName = FString());
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString UnlearnNode(AAoaCharacter* Player, int32 NodeId, const FString& CharacterName = FString());
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString ResetCharacter(AAoaCharacter* Player, const FString& CharacterName = FString());
	/** UE-CP-100: sincroniza a Arvore Master com o GameServer/DataServer (C2 F3 54 -> save C2 0D 30 no DataServer). */
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString SyncToServer(AAoaCharacter* Player);
	/** UE-CP-100: recarrega a Arvore Master local a partir do estado enviado pelo GameServer (F3 50 / F3 53). */
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString PullFromServer(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetServerStateText(AAoaCharacter* Player) const;

	/** Efeitos de atributo da Arvore Master (mapeamento S6 do MuServer -> FAoaAttrMods/FAoaPrimaryAttrs). */
	void ComputeAttributeEffects(AAoaCharacter* Player, FAoaAttrMods& OutMods, FAoaPrimaryAttrs& OutPrimary, FString* OutDetail = nullptr) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") void ApplyAttributeEffects(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetEffectsText(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FAoaPrimaryAttrs GetBasePrimaryConfig() const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") bool IsApplyAttributes() const { return bApplyAttributes; }
	UFUNCTION(BlueprintCallable, Category = "MasterTree") double GetEffectScale() const { return EffectScale; }

	/** Efeitos de combate (dano por skill, critico, reducoes) e condicionais por arma/asas/escudo. */
	void ComputeCombatEffects(AAoaCharacter* Player, FAoaMasterCombatEffects& Out) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") FString GetCombatEffectsText(AAoaCharacter* Player) const;
	UFUNCTION(BlueprintCallable, Category = "MasterTree") bool IsApplyCombatEffects() const { return bApplyCombatEffects; }
	UFUNCTION(BlueprintCallable, Category = "MasterTree") double GetCooldownReductionConfig() const { return CooldownReductionConfig; }

private:
	enum class EEffect : uint8
	{
		None,
		MaxHP,
		MaxMana,
		Attack,
		Defense,
		Strength,
		Dexterity,
		Vitality,
		Energy,
		Leadership,
		DefenseByLeadership,
		CriticalDamageRate,
		DoubleDamageRate,
		ExcellentDamageRate,
		IgnoreDefenseRate,
		ReflectDamage,
		IceStormEnhanced,
		FireBurstEnhanced,
		EarthquakeEnhanced,
		ManaCostReduction,
		CooldownReduction,
		WingDefense,
		WingDamage,
		ShieldDefense,
		WeaponDamageSword,
		WeaponDamageMace,
		WeaponDamageSpear,
		WeaponDamageStaff,
		WeaponDamageBow,
		SkillDamage
	};

	EEffect EffectCategoryForNode(int32 NodeId) const;
	static EEffect ParseEffectCategory(const FString& Name);
	struct FNode
	{
		int32 Id = 0;
		FString Name;
		int32 Group = 0;
		int32 Rank = 0;
		int32 MinLevel = 1;
		int32 MaxLevel = 20;
		int32 RelatedSkill = 0;
		int32 ReplaceSkill = 0;
		int32 ReqSkill1 = 0;
		int32 ReqSkill2 = 0;
		TMap<FString, int32> Classes;
		TArray<double> Values;
	};

	struct FRecord
	{
		FString Account;
		FString Character;
		TMap<int32, int32> Learned;
	};

	int32 FindRecord(const FString& Account, const FString& Character) const;
	FRecord& FindOrCreateRecord(const FString& Account, const FString& Character);
	const FNode* FindNode(int32 NodeId) const;
	bool CheckPrereqs(const FRecord* Rec, const FNode& Node, FString& OutWhy) const;

	TArray<FNode> Nodes;
	TArray<int32> NodeOrder;
	TArray<FRecord> Records;
	FString TreeFile;
	FString SkillsFile;
	FString StoreFile;
	FString LastResult = TEXT("nenhuma acao executada");
	FString ClassCode = TEXT("DK");
	FString DefaultAccount = TEXT("teste");
	int32 StartingPoints = 30;
	int32 PointsPerLevel = 1;
	int32 MinLevel = 0;
	bool bConfigEnabled = true;
	bool bApplyAttributes = true;
	bool bApplyCombatEffects = true;
	double EffectScale = 1.0;
	double CooldownReductionConfig = 0.0;
	FAoaPrimaryAttrs BasePrimaryConfig;
	TMap<int32, FString> EffectOverrides;
};
