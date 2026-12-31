#pragma once

#include "CoreMinimal.h"
#include "Items/AoaItemTypes.h"
#include "AoaSelectCharTypes.generated.h"

/** One real equipment row streamed by the server (original MU inventory rows 0..11). */
USTRUCT(BlueprintType)
struct FAoaSelectCharItemData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Row = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") FString DefinitionId;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") FAoaItemEnhancement Enhancement;
};

/** Metadata of one account character, kept in the native 0-based server slot space. */
USTRUCT(BlueprintType)
struct FAoaSelectCharRosterEntry
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Class = 0;
	/** Raw server-confirmed evolution state (DataServer Quest[7] / class_tier); never inferred from level/items. */
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 ClassTier = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Level = 1;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Map = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 X = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Y = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int64 Zen = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") FString Name;
};

/**
 * Lean visual projection of one character returned by the GameServer (F3 0x32 extension).
 * Items contains only occupied original equipment rows 0..11. Empty rows are omitted, which means
 * confirmed empty, whereas a missing preview record means "not loaded yet" (never unarmed).
 */
USTRUCT(BlueprintType)
struct FAoaSelectCharPreviewData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Slot = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Class = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 ClassTier = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Level = 1;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Map = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 X = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Y = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") TArray<FAoaSelectCharItemData> Items;

	/** Resolved active set ID (e.g. BK_02) for the confirmed class/tier; empty if invalid/unknown. */
	FString ResolvedSetId() const;

	bool HasItemInRow(int32 Row) const
	{
		for (const FAoaSelectCharItemData& It : Items) { if (It.Row == Row) { return true; } }
		return false;
	}
	int32 ComputeVisualRevision() const;
};

UENUM(BlueprintType)
enum class EAoaSelectCharFlowPhase : uint8
{
	Idle,
	LoadingList,
	Ready,
	Empty,
	Error,
	Authorizing,
	Departing
};

/** Stable single-use entry authorization captured at confirmation and carried across the level travel. */
USTRUCT(BlueprintType)
struct FAoaSelectCharEntryTicket
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Slot = -1;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") FString CharacterId;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 Generation = 0;
	UPROPERTY(BlueprintReadOnly, Category = "SelectChar") int32 RequestId = 0;
};
