#include "Items/AoaWalletComponent.h"

UAoaWalletComponent::UAoaWalletComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

void UAoaWalletComponent::GrantInitial(int64 Amount)
{
	if (Amount >= 0)
	{
		Balance = Amount;
		Commit();
	}
}

bool UAoaWalletComponent::TryDebit(int64 Amount)
{
	if (Amount < 0 || Amount > Balance) { return false; }
	Balance -= Amount;
	Commit();
	return true;
}

bool UAoaWalletComponent::TryCredit(int64 Amount)
{
	if (Amount <= 0 || Balance > TNumericLimits<int64>::Max() - Amount) { return false; }
	Balance += Amount;
	Commit();
	return true;
}

FAoaWalletBackup UAoaWalletComponent::BackupState() const
{
	FAoaWalletBackup B;
	B.Balance = Balance;
	B.Revision = Revision;
	return B;
}

void UAoaWalletComponent::RestoreState(const FAoaWalletBackup& Backup)
{
	Balance = Backup.Balance;
	Revision = Backup.Revision;
}

void UAoaWalletComponent::Commit()
{
	++Revision;
	OnWalletChanged.Broadcast(Balance);
}
