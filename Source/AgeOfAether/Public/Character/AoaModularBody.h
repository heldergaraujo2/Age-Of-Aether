#pragma once

#include "CoreMinimal.h"

/**
 * PlayerHero modular bodies (ModularPH_02 package).
 * Catalogo unico (18 aparencias ativas) compartilhado pelo lobby (Select Char) e pelo mundo.
 * A conversao jogo -> pacote acontece somente na apresentacao:
 *   0 DW -> DW, 1 DK -> BK, 2 FE -> ELF, 3 MG -> MG, 4 DL -> DL, 5 SU -> SUMMONER, 6 RF -> RF.
 * MG, DL e RF seguem 01 -> 03 (nunca 02). BK, DW, ELF e SUMMONER seguem 01 -> 02 -> 03.
 * Todas as 90 pecas e os 18 Idles usam o Skeleton nativo PlayerHero_Skeleton.
 * O valor bruto do servidor (Class/ClassTier) nunca e alterado aqui.
 */
struct FAoaModularBodyEntry
{
	int32 ClassIndex = -1;
	FString Family;
	int32 Promotions = 0;
	int32 MeshNumber = 0;
	FString SetId;
	FString Folder;
	FString SkeletonPath;
	FString MaterialPath;
	FString TexturePath;
	FString IdlePath;
	FString RegionPaths[5]; // 0 Helm, 1 Armor, 2 Gloves, 3 Pants, 4 Boots
	FString IdleClipName;
};

namespace AoaModularBody
{
	enum ERegion : int32
	{
		Helm = 0,
		Armor = 1,
		Gloves = 2,
		Pants = 3,
		Boots = 4,
		RegionCount = 5
	};

	constexpr int32 ExpectedEntryCount = 18;
	constexpr int32 ExpectedPieceCount = 90;
	constexpr int32 ExpectedIdleCount = 18;
	constexpr int32 ExpectedTransitionCount = 11;

	/** Root folder of the ModularPH_02 import (/Game/AgeOfAether/Characters/ModularPH_02). */
	FString DestinationRoot();
	/** Native PlayerHero skeleton shared by every modular mesh and Idle. */
	FString NativeSkeletonAssetPath();

	bool IsValidClassIndex(int32 ClassIndex);
	/** Game codes in AAoaCharacter::ClassCodeFromIndex order: DW, DK, FE, MG, DL, SU, RF. */
	FString GameCode(int32 ClassIndex);
	/** Art package family: BK, DW, ELF, MG, DL, SUMMONER, RF. */
	FString FamilyForClass(int32 ClassIndex);
	bool IsSingleEvolution(int32 ClassIndex);
	/** Explicit payload table: false for invalid class/mesh combinations (also rejects MG_02/DL_02/RF_02). */
	bool IsValidMeshNumber(int32 ClassIndex, int32 MeshNumber);
	bool IsForbiddenIntermediateSet(const FString& SetId);
	/** Open-face helmet variant rule (face/head preserved, hair suppressed) from definition/display tokens. */
	bool IsOpenHelmItemName(const FString& DefinitionId, const FString& DisplayName);

	/**
	 * Translates the server-confirmed promotion value into completed promotions.
	 * In this local protocol Quest[7]/class_tier is a count written by the quest subsystem (0,1,2).
	 *   3-stage families: 0->0, 1->1, 2->2, 3->2 (final class code);
	 *   2-stage families (MG/DL/RF): 0->0, 1->1, 3->1 (third class code is the single promotion);
	 *   raw 2 in MG/DL/RF is an invalid count (no second promotion) and is rejected.
	 * Values outside 0..3 or invalid classes are rejected.
	 */
	bool NormalizePromotions(int32 ClassIndex, int32 RawState, int32& OutPromotions, FString* OutReason = nullptr);

	/** All 18 active appearances (15 for 3-stage + 6 for 2-stage families = 18; 90 pieces; 18 Idles). */
	const TArray<FAoaModularBodyEntry>& AllEntries();

	/** Resolves one appearance strictly from the explicit (family, normalized promotions) table. */
	const FAoaModularBodyEntry* Resolve(int32 ClassIndex, int32 RawConfirmedState, int32* OutPromotions = nullptr, FString* OutReason = nullptr);
	const FAoaModularBodyEntry* FindBySetId(const FString& SetId);

	/** Deterministic asset path helpers matching the import destination layout (Registro.json v2). */
	FString FamilyFolder(const FString& Family);
	FString SetFolder(const FString& Family, const FString& SetId);
	FString SkeletonAssetPath(const FString& Family, const FString& Stage1SetId);
	FString MaterialAssetPath(const FString& Family);
	FString TextureAssetPath(const FString& Family);
	FString PieceAssetPath(const FString& Family, int32 MeshNumber, const FString& SetId, int32 Region);
	FString IdleAssetPath(const FString& Family, const FString& SetId);

	/** Reversible validation switch (Aoa.ModularBodies cvar; -AoaLegacyBodyVisual forces legacy visuals). */
	bool IsModularVisualEnabled();
	void SetModularVisualEnabled(bool bEnabled);

	/** Test/dev hook: simulates a missing asset set (empty clears). Never triggered in normal gameplay. */
	bool IsResourceSimulatedMissing(const FString& SetId);
	void SetSimulatedMissingSetForTest(const FString& SetId);

	/** True when the Idle clip belongs to the resolved entry of that class/state (never a forbidden intermediate). */
	bool IsIdleAllowedFor(int32 ClassIndex, int32 RawConfirmedState, const FString& IdleClipName);

	int32 CountPieces(const TArray<FAoaModularBodyEntry>& Entries);
}
