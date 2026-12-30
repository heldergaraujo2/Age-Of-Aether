#pragma once

#include "CoreMinimal.h"
#include "SelectChar/AoaSelectCharTypes.h"

class AAoaCharacter;
struct FAoaClientEnterInfo;

/** One real item attached to a hand in the presentation actor. */
struct FAoaSelectCharHandItem
{
	bool bPresent = false;
	bool bWeapon = false;
	bool bShield = false;
	int32 Row = -1;
	int32 ItemId = 0;
	FString DefinitionId;
	FString DisplayName;
	FString MeshPath;
};

enum class EAoaSelectCharHands : uint8
{
	Unarmed,
	RightHandWeapon,
	LeftHandWeapon,
	DualWeapons,
	TwoHanded,
	ShieldOnly,
	WeaponAndShield
};

enum class EAoaSelectCharWeaponFamily : uint8
{
	None,
	Sword,
	Axe,
	Mace,
	Spear,
	Bow,
	Crossbow,
	Staff,
	Scythe,
	Fist,
	Unknown
};

/**
 * Deterministic presentation profile derived from the effective equipment of one character.
 * It never depends on the seat index, class demo table or any color override.
 */
struct FAoaSelectCharPresentationProfile
{
	EAoaSelectCharHands Hands = EAoaSelectCharHands::Unarmed;
	EAoaSelectCharWeaponFamily Family = EAoaSelectCharWeaponFamily::None;
	FAoaSelectCharHandItem RightItem;
	FAoaSelectCharHandItem LeftItem;
	int32 WeaponCount = 0;
	int32 ShieldCount = 0;
	bool bTwoHanded = false;
	bool bHasShield = false;
	bool bHasWings = false;
	bool bDragonWings = false;
	bool bCanFly = false;
	bool bHasAnyDragonArmor = false;
	bool bDragonHelm = false;
	bool bDragonArmor = false;
	bool bDragonGloves = false;
	bool bDragonPants = false;
	bool bDragonBoots = false;
	bool bHasHelm = false;
	bool bHasArmor = false;
	bool bHasGloves = false;
	bool bHasPants = false;
	bool bHasBoots = false;
	FString HelmDefinitionId;
	FString ArmorDefinitionId;
	FString GlovesDefinitionId;
	FString PantsDefinitionId;
	FString BootsDefinitionId;
	FString WingsDefinitionId;
	// Clip choices (asset names in /Game/AgeOfAether/Characters/PlayerHero or DragonArmor/Retarget)
	FString IdleClip = TEXT("PlayerHero_Act00");
	FString ShowcaseClip = TEXT("PlayerHero_Act218");
	FString ShowcaseSecondaryClip;
	FString DepartFlyClip = TEXT("PlayerHero_Act034");
	FString DepartGroundClip = TEXT("PlayerHero_Act025");
	bool bResolutionError = false;
	FString ResolutionError;

	FString Summary() const;
};

/** Roster validation / pagination helpers (slots are 0-based from the GameServer F3 00 list). */
struct FAoaSelectCharRosterValidation
{
	bool bValid = true;
	FString Error;
	int32 Count = 0;
	int32 PageCount = 1;
	int32 PageIndex = 0;
};

struct FAoaSelectCharSeatSlot
{
	int32 SeatIndex = 0; // 0..4 visual pedestal
	int32 SourceSlot = -1; // 0..7 native server slot or -1 for an empty seat
	FString CharacterId; // reversible "slot:<SourceSlot>" or empty
};

namespace AoaSelectCharRules
{
	FString MakeCharacterId(int32 Slot);
	bool ParseCharacterId(const FString& CharacterId, int32& OutSlot);
	FString ClassDisplayName(int32 ServerClass);
	FLinearColor ClassAccentColor(int32 ServerClass);
	FString MapDisplayName(int32 Map);

	/** Validates account metadata and preview projections before indexing arrays. */
	FAoaSelectCharRosterValidation ValidateRoster(const TArray<FAoaSelectCharRosterEntry>& Entries, const TArray<FAoaSelectCharPreviewData>& Previews, int32 PageIndex, int32 MaxSlots = 8, int32 PageSize = 5);
	/** Maps up to five characters of the requested page to seats, preserving holes inside slot pages. */
	TArray<FAoaSelectCharSeatSlot> BuildSeatSlots(const TArray<FAoaSelectCharRosterEntry>& Entries, int32 PageIndex, int32 PageSize = 5);
	/** Finds the preview record for a native slot; false means "not received yet". */
	bool FindPreviewForSlot(const TArray<FAoaSelectCharPreviewData>& Previews, int32 Slot, FAoaSelectCharPreviewData& Out);

	/** Resolves the full presentation profile from real equipment rows. Pure/testable. */
	FAoaSelectCharPresentationProfile ResolvePresentationProfile(const FAoaSelectCharPreviewData& Data);
	/** Resolves hand occupancy from equipment rows (exposed for automated tests). */
	FAoaSelectCharPresentationProfile ResolvePresentationProfileFromItems(int32 Class, const TArray<FAoaSelectCharItemData>& Items);

	/** Applies the server-confirmed character data to the world pawn (same contract used by the legacy lobby). */
	bool ApplyEnterInfoToPlayer(AAoaCharacter* Player, const FAoaClientEnterInfo& Info);
}
