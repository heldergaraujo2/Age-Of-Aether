#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AoaProgressionComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAoaLevelUp, int32 /*NewLevel*/);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnAoaXPChanged, int32 /*CurrentXPInLevel*/, int32 /*XPToNext*/);

/**
 * Progressao do personagem (U09): experiencia, nivel, XP para o proximo nivel e crescimento
 * configuravel de atributos. O componente apenas mantem o dominio numerico; a aplicacao dos
 * bonus de nivel nos atributos efetivos e feita pelo AAoaCharacter (base + nivel + equipamento).
 */
UCLASS(ClassGroup = (Progression), meta = (BlueprintSpawnableComponent))
class UAoaProgressionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	// Mesmo intervalo de inteiros exatos aceito pelo leitor de JSON local.
	static constexpr int64 MaxStoredXP = 9000000000000000LL;

	UAoaProgressionComponent();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 BaseXPToNext = 100;

	/** Crescimento do requisito por nivel: XP(L) = BaseXPToNext * (1 + (L-1)*XPPerLevelGrowth). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	float XPPerLevelGrowth = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 MaxLevel = 50;

	/** P-UE-45 (Mundo Aberto): usa a curva AoA 1-400 (XP_next(L)=100*L^2*(1+L/100)) e teto de 400. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	bool bUseAoA400 = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 HPPerLevel = 12;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 ManaPerLevel = 6;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 AttackPerLevel = 2;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Progression")
	int32 DefensePerLevel = 1;

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetLevel() const { return Level; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetCurrentXP() const { return XPInLevel; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int64 GetTotalXP() const { return TotalXP; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetXPToNext() const { return GetXPForLevel(Level); }

	/** XP necessario para sair do nivel informado (1-based). */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetXPForLevel(int32 InLevel) const;

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetBonusMaxHP() const { return (Level - 1) * HPPerLevel; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetBonusMaxMana() const { return (Level - 1) * ManaPerLevel; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetBonusAttack() const { return (Level - 1) * AttackPerLevel; }

	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 GetBonusDefense() const { return (Level - 1) * DefensePerLevel; }

	/** Adiciona XP; retorna quantos niveis foram ganhos (pode ser >1). Emite OnLevelUp por nivel. */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	int32 AddXP(int32 Amount);

	/** Restaura nivel 1 e XP zero (fixture de sessao nova). */
	UFUNCTION(BlueprintCallable, Category = "Progression")
	void ResetProgression();

	/** U12: restaura progresso persistido exatamente (sem disparar OnLevelUp). */
	void RestoreProgress(int32 InLevel, int32 InXPInLevel, int64 InTotalXP);

	FOnAoaLevelUp OnLevelUp;
	FOnAoaXPChanged OnXPChanged;

protected:
	int32 Level = 1;
	int32 XPInLevel = 0;
	int64 TotalXP = 0;
	int32 EffectiveLevelCap() const;
};
