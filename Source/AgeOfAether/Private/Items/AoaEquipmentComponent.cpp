#include "Items/AoaEquipmentComponent.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "World/AoaItemEnhanceSubsystem.h"

UAoaEquipmentComponent::UAoaEquipmentComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UAoaEquipmentComponent::GetEquipped(EAoaEquipmentSlot Slot, FAoaEquippedEntry& OutEntry) const
{
	for (const FAoaEquippedEntry& E : Equipped)
	{
		if (E.Slot == Slot) { OutEntry = E; return true; }
	}
	return false;
}

bool UAoaEquipmentComponent::HasEquipped(EAoaEquipmentSlot Slot) const
{
	for (const FAoaEquippedEntry& E : Equipped)
	{
		if (E.Slot == Slot) { return true; }
	}
	return false;
}

FAoaAttrMods UAoaEquipmentComponent::GetTotalModifiers() const
{
	FAoaAttrMods Total;
	const UAoaItemEnhanceSubsystem* Enh = GetWorld() ? GetWorld()->GetSubsystem<UAoaItemEnhanceSubsystem>() : nullptr;
	for (const FAoaEquippedEntry& E : Equipped)
	{
		if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(E.DefinitionId))
		{
			if (Enh)
			{
				const FAoaAttrMods M = Enh->ComputeMods(*Def, E.Enhancement);
				Total.MaxHP += M.MaxHP;
				Total.MaxMana += M.MaxMana;
				Total.Attack += M.Attack;
				Total.Defense += M.Defense;
			}
			else
			{
				Total.MaxHP += Def->AttrMods.MaxHP;
				Total.MaxMana += Def->AttrMods.MaxMana;
				Total.Attack += Def->AttrMods.Attack;
				Total.Defense += Def->AttrMods.Defense;
			}
		}
	}
	return Total;
}

bool UAoaEquipmentComponent::TryReplayOp(const FGuid& OpId, const FString& Signature, FAoaEquipResult& OutResult)
{
	if (!OpId.IsValid()) { return false; }
	if (const FProcessedOp* Found = ProcessedOps.Find(OpId))
	{
		if (Found->Signature == Signature)
		{
			OutResult = Found->Result;
			OutResult.Detail += TEXT(" (replay idempotente)");
			return true;
		}
		OutResult = FAoaEquipResult::MakeError(EAoaEquipOp::DuplicateConflict, TEXT("OpId reutilizado com pedido diferente"));
		return true;
	}
	return false;
}

void UAoaEquipmentComponent::RecordOp(const FGuid& OpId, const FString& Signature, const FAoaEquipResult& Result)
{
	if (!OpId.IsValid()) { return; }
	FProcessedOp Entry;
	Entry.Result = Result;
	Entry.Signature = Signature;
	ProcessedOps.Add(OpId, Entry);
	OpOrder.Add(OpId);
	while (OpOrder.Num() > 64)
	{
		ProcessedOps.Remove(OpOrder[0]);
		OpOrder.RemoveAt(0);
	}
}

void UAoaEquipmentComponent::Commit()
{
	++Revision;
	OnEquipmentChanged.Broadcast();
}

void UAoaEquipmentComponent::ResetForLoad()
{
	Equipped.Empty();
	Commit();
}

void UAoaEquipmentComponent::RestoreEquippedEntries(const TArray<FAoaEquippedEntry>& InEntries, int32 InRevision)
{
	Equipped = InEntries;
	Revision = InRevision;
	OnEquipmentChanged.Broadcast();
}

FAoaEquipResult UAoaEquipmentComponent::TryEquip(UAoaInventoryComponent* Inventory, const FGuid& InstanceId, const FGuid& OpId, int32 ExpectedRevision)
{
	const FString Sig = FString::Printf(TEXT("Equip|%s"), *InstanceId.ToString());
	FAoaEquipResult Replay;
	if (TryReplayOp(OpId, Sig, Replay)) { return Replay; }

	if (!Inventory) { return FAoaEquipResult::MakeError(EAoaEquipOp::InvalidRequest, TEXT("inventario ausente")); }
	if (ExpectedRevision >= 0 && ExpectedRevision != Revision)
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::RevisionConflict, FString::Printf(TEXT("revisao esperada %d != atual %d"), ExpectedRevision, Revision));
	}

	const FAoaItemInstance* Found = Inventory->FindById(InstanceId);
	if (!Found)
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::ItemNotFound, TEXT("instancia inexistente no inventario"));
	}
	const FAoaItemInstance Item = *Found;
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Item.DefinitionId);
	if (!Def) { return FAoaEquipResult::MakeError(EAoaEquipOp::ItemNotFound, TEXT("definicao inexistente")); }
	if (Def->EquipSlot == EAoaEquipmentSlot::None)
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::NotEquippable, FString::Printf(TEXT("%s nao e equipavel"), *Def->DisplayName.ToString()));
	}
	if (Def->EquipSlot == EAoaEquipmentSlot::None || (int32)Def->EquipSlot > (int32)EAoaEquipmentSlot::Wings)
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::InvalidSlot, TEXT("slot invalido"));
	}
	if (OwnerLevel < Def->RequiredLevel)
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::RequirementNotMet, FString::Printf(TEXT("requisito de nivel %d (atual %d)"), Def->RequiredLevel, OwnerLevel));
	}
	// requisitos primarios do Item.txt (forca, destreza, vitalidade, energia, lideranca) contra os atributos
	// efetivos do personagem (base configurada + bonus da Arvore Master). Atores sem AAoaCharacter (testes
	// isolados do componente) validam apenas o nivel.
	if (const AAoaCharacter* OwnerChar = Cast<AAoaCharacter>(GetOwner()))
	{
		const FAoaPrimaryAttrs P = OwnerChar->GetEffectivePrimaryStats();
		if (Def->ReqStrength > 0 && P.Strength < Def->ReqStrength)
		{
			return FAoaEquipResult::MakeError(EAoaEquipOp::RequirementNotMet, FString::Printf(TEXT("requisito de forca %d (atual %d)"), Def->ReqStrength, P.Strength));
		}
		if (Def->ReqDexterity > 0 && P.Dexterity < Def->ReqDexterity)
		{
			return FAoaEquipResult::MakeError(EAoaEquipOp::RequirementNotMet, FString::Printf(TEXT("requisito de destreza %d (atual %d)"), Def->ReqDexterity, P.Dexterity));
		}
		if (Def->ReqVitality > 0 && P.Vitality < Def->ReqVitality)
		{
			return FAoaEquipResult::MakeError(EAoaEquipOp::RequirementNotMet, FString::Printf(TEXT("requisito de vitalidade %d (atual %d)"), Def->ReqVitality, P.Vitality));
		}
		if (Def->ReqEnergy > 0 && P.Energy < Def->ReqEnergy)
		{
			return FAoaEquipResult::MakeError(EAoaEquipOp::RequirementNotMet, FString::Printf(TEXT("requisito de energia %d (atual %d)"), Def->ReqEnergy, P.Energy));
		}
		if (Def->ReqLeadership > 0 && P.Leadership < Def->ReqLeadership)
		{
			return FAoaEquipResult::MakeError(EAoaEquipOp::RequirementNotMet, FString::Printf(TEXT("requisito de lideranca %d (atual %d)"), Def->ReqLeadership, P.Leadership));
		}
	}

	// item anterior no slot (troca): precisa caber no inventario antes do commit
	FAoaEquippedEntry Previous;
	const bool bHasPrevious = GetEquipped(Def->EquipSlot, Previous);

	// simula tudo antes de mutar
	FAoaInventoryStateBackup InvBackup = Inventory->BackupState();
	const TArray<FAoaEquippedEntry> EquipBackup = Equipped;

	if (bHasPrevious)
	{
		// Remove o novo primeiro na simulacao nao e necessario: apos remover o novo, o footprint dele libera celulas.
		// Para validar com precisao, simulamos removendo o novo e testando o anterior.
		// (componente transacional: usa backup/restore real em falha)
	}

	// executa remocao do novo item
	const FAoaInvResult RemoveRes = Inventory->TryRemove(InstanceId, Item.Quantity);
	if (!RemoveRes.bSuccess)
	{
		Inventory->RestoreState(InvBackup);
		return FAoaEquipResult::MakeError(EAoaEquipOp::InvalidRequest, RemoveRes.Detail);
	}

	bool bSwapOk = true;
	FString SwapWhy;
	if (bHasPrevious)
	{
		// devolve o item anterior ao inventario com o MESMO InstanceId
		const FAoaInvResult Ret = Inventory->TryAddWithIdEx(Previous.DefinitionId, Previous.Quantity, Previous.InstanceId, -1, -1, Previous.Enhancement);
		if (!Ret.bSuccess)
		{
			bSwapOk = false;
			SwapWhy = Ret.Detail;
			Inventory->RestoreState(InvBackup);
			Equipped = EquipBackup;
			return FAoaEquipResult::MakeError(EAoaEquipOp::InventoryFull, FString::Printf(TEXT("sem espaco para o item desequipado: %s"), *SwapWhy));
		}
		Equipped.RemoveAll([Def](const FAoaEquippedEntry& E) { return E.Slot == Def->EquipSlot; });
	}

	FAoaEquippedEntry NewEntry;
	NewEntry.InstanceId = Item.InstanceId;
	NewEntry.DefinitionId = Item.DefinitionId;
	NewEntry.Quantity = Item.Quantity;
	NewEntry.Slot = Def->EquipSlot;
	NewEntry.Enhancement = Item.Enhancement;
	Equipped.Add(NewEntry);

	Commit();
	FAoaEquipResult Result = FAoaEquipResult::MakeOk();
	Result.Slot = Def->EquipSlot;
	Result.Revision = Revision;
	RecordOp(OpId, Sig, Result);
	return Result;
}

FAoaEquipResult UAoaEquipmentComponent::TryUnequip(UAoaInventoryComponent* Inventory, EAoaEquipmentSlot Slot, const FGuid& OpId, int32 ExpectedRevision)
{
	const FString Sig = FString::Printf(TEXT("Unequip|%d"), (int32)Slot);
	FAoaEquipResult Replay;
	if (TryReplayOp(OpId, Sig, Replay)) { return Replay; }

	if (!Inventory) { return FAoaEquipResult::MakeError(EAoaEquipOp::InvalidRequest, TEXT("inventario ausente")); }
	if (Slot == EAoaEquipmentSlot::None || (int32)Slot > (int32)EAoaEquipmentSlot::Wings)
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::InvalidSlot, TEXT("slot invalido"));
	}
	if (ExpectedRevision >= 0 && ExpectedRevision != Revision)
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::RevisionConflict, FString::Printf(TEXT("revisao esperada %d != atual %d"), ExpectedRevision, Revision));
	}
	FAoaEquippedEntry Current;
	if (!GetEquipped(Slot, Current))
	{
		return FAoaEquipResult::MakeError(EAoaEquipOp::ItemNotFound, TEXT("slot vazio"));
	}

	FAoaInventoryStateBackup InvBackup = Inventory->BackupState();
	const TArray<FAoaEquippedEntry> EquipBackup = Equipped;

	const FAoaInvResult Ret = Inventory->TryAddWithIdEx(Current.DefinitionId, Current.Quantity, Current.InstanceId, -1, -1, Current.Enhancement);
	if (!Ret.bSuccess)
	{
		Inventory->RestoreState(InvBackup);
		Equipped = EquipBackup;
		return FAoaEquipResult::MakeError(EAoaEquipOp::InventoryFull, FString::Printf(TEXT("sem espaco no inventario: %s"), *Ret.Detail));
	}
	Equipped.RemoveAll([Slot](const FAoaEquippedEntry& E) { return E.Slot == Slot; });
	Commit();
	FAoaEquipResult Result = FAoaEquipResult::MakeOk();
	Result.Slot = Slot;
	Result.Revision = Revision;
	RecordOp(OpId, Sig, Result);
	return Result;
}

FString UAoaEquipmentComponent::DebugDump() const
{
	FString Out = FString::Printf(TEXT("equip rev=%d level=%d slots=%d\n"), Revision, OwnerLevel, Equipped.Num());
	for (const FAoaEquippedEntry& E : Equipped)
	{
		Out += FString::Printf(TEXT("  slot=%d def=%s qty=%d id=%s\n"), (int32)E.Slot, *E.DefinitionId.ToString(), E.Quantity, *E.InstanceId.ToString(EGuidFormats::DigitsWithHyphens));
	}
	return Out;
}
