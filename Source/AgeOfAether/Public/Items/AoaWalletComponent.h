#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AoaWalletComponent.generated.h"

DECLARE_MULTICAST_DELEGATE_OneParam(FOnAoaWalletChanged, int64 /*NewBalance*/);

struct FAoaWalletBackup
{
	int64 Balance = 0;
	int32 Revision = 0;
};

/** Carteira do jogador (U06): moeda propria do novo projeto, saldo inteiro >= 0, operacoes atomicas. */
UCLASS(ClassGroup = (Economy), meta = (BlueprintSpawnableComponent))
class UAoaWalletComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UAoaWalletComponent();

	UFUNCTION(BlueprintCallable, Category = "Economy")
	int64 GetBalance() const { return Balance; }

	UFUNCTION(BlueprintCallable, Category = "Economy")
	int32 GetRevision() const { return Revision; }

	/** Soma saldo inicial de fixture de teste (GameMode do laboratorio). */
	UFUNCTION(BlueprintCallable, Category = "Economy")
	void GrantInitial(int64 Amount);

	UFUNCTION(BlueprintCallable, Category = "Economy")
	bool CanAfford(int64 Cost) const { return Cost >= 0 && Balance >= Cost; }

	/** Debita somente se 0 <= Amount <= saldo; falha = sem mutacao. */
	bool TryDebit(int64 Amount);

	/** Credita somente Amount > 0 sem estourar int64. */
	bool TryCredit(int64 Amount);

	FAoaWalletBackup BackupState() const;
	void RestoreState(const FAoaWalletBackup& Backup);

	FOnAoaWalletChanged OnWalletChanged;

protected:
	int64 Balance = 0;
	int32 Revision = 0;
	void Commit();
};
