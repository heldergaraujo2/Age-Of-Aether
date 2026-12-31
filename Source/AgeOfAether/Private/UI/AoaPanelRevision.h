#pragma once

#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"

namespace AoaPanelRevision
{
	inline bool Changed(FString& Previous, AAoaCharacter* Player, const FString& Extra = FString())
	{
		const auto* Inventory = Player ? Player->GetInventory() : nullptr;
		const auto* Wallet = Player ? Player->GetWallet() : nullptr;
		const FString Key = FString::Printf(TEXT("%d|%d|%lld|%d|%s"),
			Inventory ? Inventory->GetRevision() : -1, Inventory ? Inventory->GetRowCount() : -1,
			Wallet ? Wallet->GetBalance() : int64(-1), Player ? Player->GetCharacterLevel() : 0, *Extra);
		if (Previous == Key) { return false; }
		Previous = Key;
		return true;
	}
}
