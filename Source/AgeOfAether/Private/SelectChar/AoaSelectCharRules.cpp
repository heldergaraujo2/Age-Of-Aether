#include "SelectChar/AoaSelectCharRules.h"
#include "SelectChar/AoaSelectCharTypes.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Network/AoaGameClientSubsystem.h"
#include "Progression/AoaProgressionComponent.h"
#include "Social/AoaSocialComponent.h"
#include "World/AoaOriginalMapLibrary.h"
#include "Character/AoaModularBody.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

FString FAoaSelectCharPreviewData::ResolvedSetId() const
{
	if (const FAoaModularBodyEntry* Entry = AoaModularBody::Resolve(Class, ClassTier)) { return Entry->SetId; }
	return FString();
}

int32 FAoaSelectCharPreviewData::ComputeVisualRevision() const
{
	// SC-01G: evolution with the same items must invalidate the preview (resolved set + raw tier).
	uint32 H = HashCombine(GetTypeHash(Slot), GetTypeHash(Class));
	H = HashCombine(H, GetTypeHash(ClassTier));
	H = HashCombine(H, GetTypeHash(ResolvedSetId()));
	H = HashCombine(H, GetTypeHash(Level));
	H = HashCombine(H, GetTypeHash(Map));
	H = HashCombine(H, GetTypeHash(Name));
	for (const FAoaSelectCharItemData& It : Items)
	{
		H = HashCombine(H, GetTypeHash(It.Row));
		H = HashCombine(H, GetTypeHash(It.ItemId));
		H = HashCombine(H, GetTypeHash(It.DefinitionId));
		H = HashCombine(H, GetTypeHash(It.Enhancement.UpgradeLevel));
		H = HashCombine(H, GetTypeHash(It.Enhancement.Luck));
		H = HashCombine(H, GetTypeHash(It.Enhancement.AddOption));
		H = HashCombine(H, GetTypeHash(It.Enhancement.Excellent));
		H = HashCombine(H, GetTypeHash(It.Enhancement.SetOption));
	}
	return static_cast<int32>(H & 0x7FFFFFFFu);
}

FString FAoaSelectCharPresentationProfile::Summary() const
{
	static const TCHAR* HandNames[] = { TEXT("Unarmed"), TEXT("RightHandWeapon"), TEXT("LeftHandWeapon"), TEXT("DualWeapons"), TEXT("TwoHanded"), TEXT("ShieldOnly"), TEXT("WeaponAndShield") };
	static const TCHAR* FamilyNames[] = { TEXT("None"), TEXT("Sword"), TEXT("Axe"), TEXT("Mace"), TEXT("Spear"), TEXT("Bow"), TEXT("Crossbow"), TEXT("Staff"), TEXT("Scythe"), TEXT("Fist"), TEXT("Unknown") };
	return FString::Printf(TEXT("hands=%s family=%s weapons=%d shields=%d twoHanded=%d shield=%d right=%s left=%s wings=%d dragonWings=%d canFly=%d dragonArmor=%d showcase=%s showcase2=%s departFly=%s departGround=%s err=%s"),
		HandNames[static_cast<int32>(Hands)], FamilyNames[static_cast<int32>(Family)], WeaponCount, ShieldCount, bTwoHanded ? 1 : 0, bHasShield ? 1 : 0,
		RightItem.bPresent ? *RightItem.DefinitionId : TEXT("-"), LeftItem.bPresent ? *LeftItem.DefinitionId : TEXT("-"),
		bHasWings ? 1 : 0, bDragonWings ? 1 : 0, bCanFly ? 1 : 0, bHasAnyDragonArmor ? 1 : 0,
		*ShowcaseClip, ShowcaseSecondaryClip.IsEmpty() ? TEXT("-") : *ShowcaseSecondaryClip, *DepartFlyClip, *DepartGroundClip,
		ResolutionError.IsEmpty() ? TEXT("-") : *ResolutionError);
}

namespace
{
	const FAoaItemDefinition* ResolveItemDef(const FAoaSelectCharItemData& It)
	{
		if (!It.DefinitionId.IsEmpty())
		{
			if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(FName(*It.DefinitionId))) { return Def; }
		}
		if (It.ItemId > 0)
		{
			if (const FAoaItemDefinition* Def = FAoaItemRegistry::FindByMuId(It.ItemId)) { return Def; }
		}
		return nullptr;
	}

	FString ToLowerName(const FAoaItemDefinition& Def)
	{
		return Def.DisplayName.ToString().ToLower();
	}

	EAoaSelectCharWeaponFamily ResolveFamily(const FAoaItemDefinition& Def, int32 ItemId, bool& bOutTwoHanded)
	{
		bOutTwoHanded = false;
		const FString Name = ToLowerName(Def);
		EAoaSelectCharWeaponFamily Fam = EAoaSelectCharWeaponFamily::Unknown;
		// Original MU item sections: 0 sword, 1 axe, 2 mace, 3 spear, 4 bow, 5 staff (mu id = section*512 + index).
		const int32 Section = (ItemId > 0 && ItemId < 60000) ? (ItemId / 512) : -1;
		if (Section >= 0 && Section <= 5)
		{
			switch (Section)
			{
			case 0: Fam = EAoaSelectCharWeaponFamily::Sword; break;
			case 1: Fam = EAoaSelectCharWeaponFamily::Axe; break;
			case 2: Fam = EAoaSelectCharWeaponFamily::Mace; break;
			case 3: Fam = EAoaSelectCharWeaponFamily::Spear; break;
			case 4: Fam = EAoaSelectCharWeaponFamily::Bow; break;
			case 5: Fam = EAoaSelectCharWeaponFamily::Staff; break;
			default: break;
			}
		}
		if (Fam == EAoaSelectCharWeaponFamily::Unknown)
		{
			switch (Def.PreviewCategory)
			{
			case EAoaItemPreviewCategory::Axe: Fam = EAoaSelectCharWeaponFamily::Axe; break;
			case EAoaItemPreviewCategory::Spear: Fam = EAoaSelectCharWeaponFamily::Spear; break;
			case EAoaItemPreviewCategory::Sword: Fam = EAoaSelectCharWeaponFamily::Sword; break;
			default: break;
			}
		}
		if (Fam == EAoaSelectCharWeaponFamily::Unknown)
		{
			if (Name.Contains(TEXT("crossbow"))) { Fam = EAoaSelectCharWeaponFamily::Crossbow; }
			else if (Name.Contains(TEXT("bow"))) { Fam = EAoaSelectCharWeaponFamily::Bow; }
			else if (Name.Contains(TEXT("spear")) || Name.Contains(TEXT("lance"))) { Fam = EAoaSelectCharWeaponFamily::Spear; }
			else if (Name.Contains(TEXT("scythe"))) { Fam = EAoaSelectCharWeaponFamily::Scythe; }
			else if (Name.Contains(TEXT("staff")) || Name.Contains(TEXT("wand")) || Name.Contains(TEXT("scepter")) || Name.Contains(TEXT("book"))) { Fam = EAoaSelectCharWeaponFamily::Staff; }
			else if (Name.Contains(TEXT("axe"))) { Fam = EAoaSelectCharWeaponFamily::Axe; }
			else if (Name.Contains(TEXT("mace")) || Name.Contains(TEXT("hammer"))) { Fam = EAoaSelectCharWeaponFamily::Mace; }
			else if (Name.Contains(TEXT("fist")) || Name.Contains(TEXT("knuckle")) || Name.Contains(TEXT("claw"))) { Fam = EAoaSelectCharWeaponFamily::Fist; }
			else if (Name.Contains(TEXT("sword")) || Name.Contains(TEXT("blade")) || Name.Contains(TEXT("kris"))) { Fam = EAoaSelectCharWeaponFamily::Sword; }
		}
		switch (Fam)
		{
		case EAoaSelectCharWeaponFamily::Spear:
		case EAoaSelectCharWeaponFamily::Bow:
		case EAoaSelectCharWeaponFamily::Crossbow:
		case EAoaSelectCharWeaponFamily::Staff:
		case EAoaSelectCharWeaponFamily::Scythe:
			bOutTwoHanded = true;
			break;
		case EAoaSelectCharWeaponFamily::Sword:
		case EAoaSelectCharWeaponFamily::Axe:
		case EAoaSelectCharWeaponFamily::Mace:
			bOutTwoHanded = Def.HeightCells >= 4 || Name.Contains(TEXT("two hand")) || Name.Contains(TEXT("two-hand")) || Name.Contains(TEXT("twohand")) || Name.Contains(TEXT("great sword")) || Name.Contains(TEXT("great axe"));
			break;
		default:
			bOutTwoHanded = false;
			break;
		}
		return Fam;
	}

	FString DefaultWeaponMesh() { return TEXT("/Game/AgeOfAether/Equipment/Sword01/Sword01.Sword01"); }
	FString ResolveHandMesh(const FAoaItemDefinition& Def, bool bShield)
	{
		FString Path = Def.AppearanceAsset;
		if (Path.IsEmpty())
		{
			// Same fallback already used by AAoaCharacter::RefreshEquipmentVisuals for original items without
			// a dedicated appearance asset: the slot's default visual mesh (not an invented item).
			Path = bShield ? TEXT("/Game/AgeOfAether/Equipment/Shield01/Shield01.Shield01") : DefaultWeaponMesh();
		}
		return Path;
	}
}

namespace AoaSelectCharRules
{
	FString MakeCharacterId(int32 Slot)
	{
		return Slot >= 0 ? FString::Printf(TEXT("slot:%d"), Slot) : FString();
	}

	bool ParseCharacterId(const FString& CharacterId, int32& OutSlot)
	{
		OutSlot = -1;
		if (!CharacterId.StartsWith(TEXT("slot:"))) { return false; }
		const FString Tail = CharacterId.Mid(5);
		if (Tail.IsEmpty()) { return false; }
		for (TCHAR C : Tail) { if (!FChar::IsDigit(C)) { return false; } }
		OutSlot = FCString::Atoi(*Tail);
		return OutSlot >= 0 && OutSlot <= 7;
	}

	FString ClassDisplayName(int32 ServerClass)
	{
		switch (ServerClass)
		{
		case 0: return TEXT("Dark Wizard");
		case 1: return TEXT("Dark Knight");
		case 2: return TEXT("Fairy Elf");
		case 3: return TEXT("Magic Gladiator");
		case 4: return TEXT("Dark Lord");
		case 5: return TEXT("Summoner");
		case 6: return TEXT("Rage Fighter");
		default: return TEXT("Aventureiro");
		}
	}

	FLinearColor ClassAccentColor(int32 ServerClass)
	{
		switch (ServerClass)
		{
		case 0: return FLinearColor(0.35f, 0.62f, 1.00f, 1.f);
		case 1: return FLinearColor(0.95f, 0.36f, 0.30f, 1.f);
		case 2: return FLinearColor(0.40f, 0.88f, 0.52f, 1.f);
		case 3: return FLinearColor(0.78f, 0.48f, 1.00f, 1.f);
		case 4: return FLinearColor(1.00f, 0.72f, 0.30f, 1.f);
		case 5: return FLinearColor(0.95f, 0.45f, 0.75f, 1.f);
		case 6: return FLinearColor(0.96f, 0.55f, 0.25f, 1.f);
		default: return FLinearColor(1.f, 0.42f, 0.12f, 1.f);
		}
	}

	FString MapDisplayName(int32 Map)
	{
		switch (Map)
		{
		case 0: return TEXT("Lorencia");
		case 1: return TEXT("Dungeon");
		case 2: return TEXT("Devias");
		case 3: return TEXT("Noria");
		case 4: return TEXT("Lost Tower");
		case 5: return TEXT("Exile");
		case 6: return TEXT("Arena");
		case 7: return TEXT("Atlans");
		case 8: return TEXT("Tarkan");
		case 9: return TEXT("Devil Square");
		case 10: return TEXT("Icarus");
		default: return FString::Printf(TEXT("Mapa %d"), Map);
		}
	}

	FAoaSelectCharRosterValidation ValidateRoster(const TArray<FAoaSelectCharRosterEntry>& Entries, const TArray<FAoaSelectCharPreviewData>& Previews, int32 PageIndex, int32 MaxSlots, int32 PageSize)
	{
		FAoaSelectCharRosterValidation R;
		R.Count = Entries.Num();
		R.PageIndex = FMath::Max(0, PageIndex);
		R.PageCount = FMath::Max(1, FMath::DivideAndRoundUp(FMath::Max(1, Entries.Num()), FMath::Max(1, PageSize)));
		if (PageSize <= 0) { R.bValid = false; R.Error = TEXT("PageSize invalido"); return R; }
		if (Entries.Num() > MaxSlots) { R.bValid = false; R.Error = FString::Printf(TEXT("Contagem incompativel: %d personagens para %d vagas maximas"), Entries.Num(), MaxSlots); return R; }
		if (R.PageIndex >= R.PageCount) { R.PageIndex = FMath::Max(0, R.PageCount - 1); }
		TSet<int32> SeenSlots;
		TSet<FString> SeenNames;
		for (const FAoaSelectCharRosterEntry& E : Entries)
		{
			if (E.Slot < 0 || E.Slot >= MaxSlots) { R.bValid = false; R.Error = FString::Printf(TEXT("Vaga fora do intervalo: %d"), E.Slot); return R; }
			if (SeenSlots.Contains(E.Slot)) { R.bValid = false; R.Error = FString::Printf(TEXT("Indice de vaga repetido: %d"), E.Slot); return R; }
			SeenSlots.Add(E.Slot);
			const FString Key = E.Name.ToLower();
			if (Key.IsEmpty()) { R.bValid = false; R.Error = FString::Printf(TEXT("Personagem sem nome na vaga %d"), E.Slot); return R; }
			if (SeenNames.Contains(Key)) { R.bValid = false; R.Error = FString::Printf(TEXT("ID/nome duplicado: %s"), *E.Name); return R; }
			SeenNames.Add(Key);
		}
		TSet<int32> SeenPreviewSlots;
		for (const FAoaSelectCharPreviewData& P : Previews)
		{
			if (P.Slot < 0 || P.Slot >= MaxSlots) { R.bValid = false; R.Error = FString::Printf(TEXT("Preview com vaga fora do intervalo: %d"), P.Slot); return R; }
			if (SeenPreviewSlots.Contains(P.Slot)) { R.bValid = false; R.Error = FString::Printf(TEXT("Preview duplicado para a vaga %d"), P.Slot); return R; }
			SeenPreviewSlots.Add(P.Slot);
		}
		return R;
	}

	TArray<FAoaSelectCharSeatSlot> BuildSeatSlots(const TArray<FAoaSelectCharRosterEntry>& Entries, int32 PageIndex, int32 PageSize)
	{
		TArray<FAoaSelectCharSeatSlot> Seats;
		Seats.SetNum(FMath::Max(1, PageSize));
		for (int32 I = 0; I < Seats.Num(); ++I) { Seats[I].SeatIndex = I; Seats[I].SourceSlot = -1; Seats[I].CharacterId.Empty(); }
		TArray<FAoaSelectCharRosterEntry> Sorted = Entries;
		Sorted.Sort([](const FAoaSelectCharRosterEntry& A, const FAoaSelectCharRosterEntry& B) { return A.Slot < B.Slot; });
		// Native server slots are 0-based; accounts have at most 5 characters in the original DataServer. For
		// legacy accounts with more than five characters, extra pages expose slots 5..7 without losing any ID.
		if (Sorted.Num() <= PageSize)
		{
			// slots 0..4 map directly to visual seats 0..4, preserving holes (I, III and V => II and IV free)
			for (const FAoaSelectCharRosterEntry& E : Sorted)
			{
				if (E.Slot >= 0 && E.Slot < Seats.Num())
				{
					Seats[E.Slot].SourceSlot = E.Slot;
					Seats[E.Slot].CharacterId = MakeCharacterId(E.Slot);
				}
			}
		}
		else
		{
			const int32 Start = FMath::Max(0, PageIndex) * PageSize;
			for (int32 I = 0; I < PageSize && Start + I < Sorted.Num(); ++I)
			{
				Seats[I].SourceSlot = Sorted[Start + I].Slot;
				Seats[I].CharacterId = MakeCharacterId(Sorted[Start + I].Slot);
			}
		}
		return Seats;
	}

	bool FindPreviewForSlot(const TArray<FAoaSelectCharPreviewData>& Previews, int32 Slot, FAoaSelectCharPreviewData& Out)
	{
		for (const FAoaSelectCharPreviewData& P : Previews)
		{
			if (P.Slot == Slot) { Out = P; return true; }
		}
		return false;
	}

	FAoaSelectCharPresentationProfile ResolvePresentationProfile(const FAoaSelectCharPreviewData& Data)
	{
		return ResolvePresentationProfileFromItems(Data.Class, Data.Items);
	}

	FAoaSelectCharPresentationProfile ResolvePresentationProfileFromItems(int32 Class, const TArray<FAoaSelectCharItemData>& Items)
	{
		FAoaSelectCharPresentationProfile P;
		TArray<FAoaSelectCharItemData> Sorted = Items;
		Sorted.Sort([](const FAoaSelectCharItemData& A, const FAoaSelectCharItemData& B) { return A.Row < B.Row; });
		struct FWeaponCand { FAoaSelectCharItemData Item; const FAoaItemDefinition* Def; };
		TArray<FWeaponCand> Weapons;
		TArray<FWeaponCand> Shields;
		for (const FAoaSelectCharItemData& It : Sorted)
		{
			if (It.Row < 0 || It.Row > 11) { continue; } // only the 12 original equipment rows are projected
			const FAoaItemDefinition* Def = ResolveItemDef(It);
			if (!Def)
			{
				if (!P.bResolutionError)
				{
					P.bResolutionError = true;
					P.ResolutionError = FString::Printf(TEXT("definicao ausente: row=%d item=%d def=%s"), It.Row, It.ItemId, It.DefinitionId.IsEmpty() ? TEXT("(vazio)") : *It.DefinitionId);
				}
				continue;
			}
			switch (Def->EquipSlot)
			{
			case EAoaEquipmentSlot::Weapon: Weapons.Add({ It, Def }); break;
			case EAoaEquipmentSlot::Shield: Shields.Add({ It, Def }); break;
			case EAoaEquipmentSlot::Helm: if (!P.bHasHelm) { P.bHasHelm = true; P.HelmDefinitionId = Def->DefinitionId.ToString(); P.bDragonHelm = P.HelmDefinitionId.StartsWith(TEXT("aoa.dragon.")); } break;
			case EAoaEquipmentSlot::Armor: if (!P.bHasArmor) { P.bHasArmor = true; P.ArmorDefinitionId = Def->DefinitionId.ToString(); P.bDragonArmor = P.ArmorDefinitionId.StartsWith(TEXT("aoa.dragon.")); } break;
			case EAoaEquipmentSlot::Pants: if (!P.bHasPants) { P.bHasPants = true; P.PantsDefinitionId = Def->DefinitionId.ToString(); P.bDragonPants = P.PantsDefinitionId.StartsWith(TEXT("aoa.dragon.")); } break;
			case EAoaEquipmentSlot::Gloves: if (!P.bHasGloves) { P.bHasGloves = true; P.GlovesDefinitionId = Def->DefinitionId.ToString(); P.bDragonGloves = P.GlovesDefinitionId.StartsWith(TEXT("aoa.dragon.")); } break;
			case EAoaEquipmentSlot::Boots: if (!P.bHasBoots) { P.bHasBoots = true; P.BootsDefinitionId = Def->DefinitionId.ToString(); P.bDragonBoots = P.BootsDefinitionId.StartsWith(TEXT("aoa.dragon.")); } break;
			case EAoaEquipmentSlot::Wings:
				if (!P.bHasWings)
				{
					P.bHasWings = true; P.WingsDefinitionId = Def->DefinitionId.ToString();
					P.bDragonWings = P.WingsDefinitionId.StartsWith(TEXT("aoa.dragon.asas")) || Def->AppearanceAsset.Contains(TEXT("DragonWings"));
				}
				break;
			default: break;
			}
		}

		// Hand occupancy: allocate real weapon instances first (row 1 = left hand, otherwise right), then shield.
		Weapons.Sort([](const FWeaponCand& A, const FWeaponCand& B) { return A.Item.Row < B.Item.Row; });
		Shields.Sort([](const FWeaponCand& A, const FWeaponCand& B) { return A.Item.Row < B.Item.Row; });
		auto FillHand = [&P](int32 Hand, const FWeaponCand& Cand, bool bShield) -> bool
		{
			FAoaSelectCharHandItem& H = Hand == 0 ? P.RightItem : P.LeftItem;
			if (H.bPresent) { return false; }
			H.bPresent = true; H.bWeapon = !bShield; H.bShield = bShield; H.Row = Cand.Item.Row; H.ItemId = Cand.Item.ItemId;
			H.DefinitionId = Cand.Def->DefinitionId.ToString(); H.DisplayName = Cand.Def->DisplayName.ToString();
			H.MeshPath = ResolveHandMesh(*Cand.Def, bShield);
			return true;
		};
		for (const FWeaponCand& W : Weapons)
		{
			int32 Hand = W.Item.Row == 1 ? 1 : 0;
			if (P.RightItem.bPresent && P.LeftItem.bPresent)
			{
				if (!P.bResolutionError) { P.bResolutionError = true; P.ResolutionError = FString::Printf(TEXT("mais de duas armas equipadas (row=%d item=%d)"), W.Item.Row, W.Item.ItemId); }
				continue;
			}
			if (!FillHand(Hand, W, false)) { FillHand(1 - Hand, W, false); }
			++P.WeaponCount;
		}
		for (const FWeaponCand& S : Shields)
		{
			int32 Hand = S.Item.Row == 1 ? 1 : 0;
			if (P.RightItem.bPresent && P.LeftItem.bPresent)
			{
				if (!P.bResolutionError) { P.bResolutionError = true; P.ResolutionError = FString::Printf(TEXT("escudo sem mao livre (row=%d item=%d)"), S.Item.Row, S.Item.ItemId); }
				continue;
			}
			if (!FillHand(Hand, S, true)) { FillHand(1 - Hand, S, true); }
			++P.ShieldCount;
		}
		P.bHasShield = P.ShieldCount > 0;
		const FWeaponCand* Primary = Weapons.Num() > 0 ? &Weapons[0] : nullptr;
		if (Primary)
		{
			bool bTwo = false;
			P.Family = ResolveFamily(*Primary->Def, Primary->Item.ItemId, bTwo);
			P.bTwoHanded = bTwo;
			if (Weapons.Num() >= 2)
			{
				bool bTwo2 = false;
				ResolveFamily(*Weapons[1].Def, Weapons[1].Item.ItemId, bTwo2);
				P.bTwoHanded = P.bTwoHanded || bTwo2;
			}
		}
		if (P.WeaponCount == 0 && P.ShieldCount == 0) { P.Hands = EAoaSelectCharHands::Unarmed; }
		else if (P.WeaponCount == 0) { P.Hands = EAoaSelectCharHands::ShieldOnly; }
		else if (P.WeaponCount >= 2) { P.Hands = P.bTwoHanded ? EAoaSelectCharHands::TwoHanded : EAoaSelectCharHands::DualWeapons; }
		else if (P.bTwoHanded) { P.Hands = EAoaSelectCharHands::TwoHanded; }
		else if (P.bHasShield) { P.Hands = EAoaSelectCharHands::WeaponAndShield; }
		else if (P.RightItem.bWeapon) { P.Hands = EAoaSelectCharHands::RightHandWeapon; }
		else if (P.LeftItem.bWeapon) { P.Hands = EAoaSelectCharHands::LeftHandWeapon; }
		else { P.Hands = EAoaSelectCharHands::Unarmed; }

		P.bHasAnyDragonArmor = P.bDragonHelm || P.bDragonArmor || P.bDragonGloves || P.bDragonPants || P.bDragonBoots;
		// Only active equipped wings allow visual flight; no cape/back socket counts as wings.
		P.bCanFly = P.bHasWings;
		P.IdleClip = TEXT("PlayerHero_Act00");
		P.DepartFlyClip = TEXT("PlayerHero_Act034"); // PlayerAction.PlayerFly
		// Presentation gesture by equipment profile. With Dragon armor the approved package Idle (AN_Vigilia) is kept.
		if (P.bHasAnyDragonArmor)
		{
			P.ShowcaseClip = P.IdleClip; // actor maps this to AN_Vigilia; no non-approved Dragon gesture is fabricated
			P.ShowcaseSecondaryClip.Empty();
		}
		else
		{
			switch (P.Hands)
			{
			case EAoaSelectCharHands::Unarmed:
			case EAoaSelectCharHands::ShieldOnly: P.ShowcaseClip = TEXT("PlayerHero_Act218"); break; // PlayerSalute1
			case EAoaSelectCharHands::RightHandWeapon:
			case EAoaSelectCharHands::WeaponAndShield: P.ShowcaseClip = TEXT("PlayerHero_Act02"); break; // AttackSwordRight1 (curated raw 39)
			case EAoaSelectCharHands::LeftHandWeapon: P.ShowcaseClip = TEXT("PlayerHero_Act08"); break; // AttackSwordLeft1 (curated raw 41)
			case EAoaSelectCharHands::DualWeapons: P.ShowcaseClip = TEXT("PlayerHero_Act02"); P.ShowcaseSecondaryClip = TEXT("PlayerHero_Act08"); break;
			case EAoaSelectCharHands::TwoHanded:
				switch (P.Family)
				{
				case EAoaSelectCharWeaponFamily::Spear: P.ShowcaseClip = TEXT("PlayerHero_Act046"); break; // AttackSpear1
				case EAoaSelectCharWeaponFamily::Bow: P.ShowcaseClip = TEXT("PlayerHero_Act050"); break; // AttackBow
				case EAoaSelectCharWeaponFamily::Crossbow: P.ShowcaseClip = TEXT("PlayerHero_Act051"); break; // AttackCrossbow
				case EAoaSelectCharWeaponFamily::Staff: P.ShowcaseClip = TEXT("PlayerHero_Act148"); break; // SkillWeapon1
				case EAoaSelectCharWeaponFamily::Scythe: P.ShowcaseClip = TEXT("PlayerHero_Act047"); break; // AttackScythe1
				case EAoaSelectCharWeaponFamily::Fist: P.ShowcaseClip = TEXT("PlayerHero_Act038"); break; // AttackFist
				case EAoaSelectCharWeaponFamily::Sword:
				case EAoaSelectCharWeaponFamily::Axe:
				case EAoaSelectCharWeaponFamily::Mace: P.ShowcaseClip = TEXT("PlayerHero_Act14"); break; // AttackTwoHandSword1 (curated raw 43)
				default: P.ShowcaseClip = P.IdleClip; break; // unknown/inconsistent => neutral guard pose
				}
				break;
			default: P.ShowcaseClip = P.IdleClip; break;
			}
			if (P.Family == EAoaSelectCharWeaponFamily::Fist && P.Hands == EAoaSelectCharHands::RightHandWeapon)
			{
				P.ShowcaseClip = TEXT("PlayerHero_Act038");
			}
		}
		// Ground departure clip: native Age of Aether locomotion (no lift, no flight).
		// Curated assets Act00..Act17 cover the raw player.bmd actions that were consolidated into 2-digit names.
		if (P.Hands == EAoaSelectCharHands::Unarmed || P.Hands == EAoaSelectCharHands::ShieldOnly) { P.DepartGroundClip = TEXT("PlayerHero_Act025"); } // PlayerRun (raw 25)
		else if (P.Hands == EAoaSelectCharHands::TwoHanded) { P.DepartGroundClip = TEXT("PlayerHero_Act13"); } // PlayerRunTwoHandSword (curated raw 28)
		else if (P.Hands == EAoaSelectCharHands::DualWeapons) { P.DepartGroundClip = TEXT("PlayerHero_Act027"); } // PlayerRunTwoSword (raw 27)
		else { P.DepartGroundClip = TEXT("PlayerHero_Act06"); } // PlayerRunSword (curated raw 26)
		return P;
	}

	bool ApplyEnterInfoToPlayer(AAoaCharacter* Player, const FAoaClientEnterInfo& Info)
	{
		if (!Player) { return false; }
		// SC-01G: raw class must be validated before SetCharacterClassIndex (never coerce to DW/family 0).
		if (!AoaModularBody::IsValidClassIndex(Info.Class))
		{
			UE_LOG(LogTemp, Error, TEXT("AgeOfAether[SelectChar]: classe bruta invalida na entrada (%d); personagem nao sera montado com outra familia."), Info.Class);
			return false;
		}
		if (UAoaSocialComponent* Soc = Player->GetSocial())
		{
			if (!Info.Name.IsEmpty()) { Soc->SetPlayerName(Info.Name); }
		}
		if (UAoaProgressionComponent* Prog = Player->GetProgression())
		{
			Prog->RestoreProgress(FMath::Max(1, Info.Level), 0, 0);
			Player->RestoreCharacterLevel(Prog->GetLevel());
		}
		// Class + server-confirmed evolution tier are applied together before final assembly.
		Player->ApplyConfirmedClassIdentity(Info.Class, Info.ClassTier);
		Player->RestoreAssignedPoints(FAoaPrimaryAttrs());
		Player->RefreshMasterAttributes();
		if (UAoaWalletComponent* Wallet = Player->GetWallet())
		{
			const int64 Cur = Wallet->GetBalance();
			const int64 Target = FMath::Max<int64>(0, Info.Zen);
			if (Target > Cur) { Wallet->TryCredit(Target - Cur); }
			else if (Target < Cur) { Wallet->TryDebit(Cur - Target); }
		}
		FVector World;
		const bool bMapped = UAoaOriginalMapLibrary::MuTileToWorld(Info.Map, Info.X, Info.Y, World);
		if (bMapped)
		{
			float GroundZ = 320.f;
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaSelectCharEnterPos), false, Player);
			if (Player->GetWorld() && Player->GetWorld()->LineTraceSingleByChannel(Hit, FVector(World.X, World.Y, 4000.f), FVector(World.X, World.Y, -4000.f), ECC_Visibility, Params))
			{
				const float HalfH = Player->GetCapsuleComponent() ? Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
				GroundZ = Hit.ImpactPoint.Z + HalfH + 2.f;
			}
			World.Z = GroundZ;
			Player->SetActorLocation(World, false, nullptr, ETeleportType::TeleportPhysics);
			if (UCharacterMovementComponent* Move = Player->GetCharacterMovement()) { Move->StopMovementImmediately(); }
		}
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: personagem do GameServer aplicado nome=%s class=%d tier=%d level=%d zen=%lld mapa=%d tile=(%d,%d) mapped=%d world=(%.0f,%.0f,%.0f)"),
			*Info.Name, Info.Class, Player->GetConfirmedClassTier(), Info.Level, Info.Zen, Info.Map, Info.X, Info.Y, bMapped ? 1 : 0, Player->GetActorLocation().X, Player->GetActorLocation().Y, Player->GetActorLocation().Z);
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Modular]: entrada aplicada nome=%s %s"), *Info.Name, *Player->GetModularVisualSummary());
		return true;
	}
}
