#pragma once

#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"

// Simulacao sincrona no game thread. Os delegates da mochila real so recebem o resultado final.
namespace AoaMixTransaction
{
	inline UAoaInventoryComponent* Draft(const UAoaInventoryComponent& Source)
	{
		auto* Copy = NewObject<UAoaInventoryComponent>(GetTransientPackage());
		Copy->SetRows(Source.GetRowCount());
		Copy->RestoreState(Source.BackupState());
		return Copy;
	}

	inline bool Commit(UAoaInventoryComponent& Inventory, const UAoaInventoryComponent& DraftInventory,
		UAoaWalletComponent* Wallet, int64 Cost)
	{
		if (Cost < 0 || (Cost && (!Wallet || !Wallet->CanAfford(Cost)))) { return false; }
		const auto Before = Inventory.BackupState();
		const auto After = DraftInventory.BackupState();
		Inventory.RestoreState(After);
		if (Cost && !Wallet->TryDebit(Cost))
		{
			Inventory.RestoreState(Before);
			return false;
		}
		if (After.Revision != Before.Revision) { Inventory.OnInventoryChanged.Broadcast(); }
		return true;
	}
}
