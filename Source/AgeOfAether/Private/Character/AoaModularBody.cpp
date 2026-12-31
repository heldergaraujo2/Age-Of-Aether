#include "Character/AoaModularBody.h"
#include "HAL/IConsoleManager.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
	TAutoConsoleVariable<int32> CVarModularBodies(
		TEXT("Aoa.ModularBodies"),
		1,
		TEXT("ModularPH_02: 1 = corpos modulares por classe/evolucao no lobby e no mundo; 0 = visual legado (PlayerHero)."),
		ECVF_Default);
	constexpr TCHAR kNativeSkeletonPath[] = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Skeleton.PlayerHero_Skeleton");
}

FString GSimulatedMissingModularSet;

namespace AoaModularBody
{
	FString DestinationRoot()
	{
		return TEXT("/Game/AgeOfAether/Characters/ModularPH_02");
	}

	FString NativeSkeletonAssetPath()
	{
		return kNativeSkeletonPath;
	}

	bool IsValidClassIndex(int32 ClassIndex)
	{
		return ClassIndex >= 0 && ClassIndex <= 6;
	}

	FString GameCode(int32 ClassIndex)
	{
		static const TCHAR* Codes[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
		return IsValidClassIndex(ClassIndex) ? FString(Codes[ClassIndex]) : FString();
	}

	FString FamilyForClass(int32 ClassIndex)
	{
		// Index 0 is Dark Wizard, index 1 is Dark Knight -> family BK (NOT index-order folders).
		static const TCHAR* Families[7] = { TEXT("DW"), TEXT("BK"), TEXT("ELF"), TEXT("MG"), TEXT("DL"), TEXT("SUMMONER"), TEXT("RF") };
		return IsValidClassIndex(ClassIndex) ? FString(Families[ClassIndex]) : FString();
	}

	bool IsSingleEvolution(int32 ClassIndex)
	{
		// MG (3), DL (4), RF (6): 01 -> 03 only; never a second evolution and never mesh 02.
		return ClassIndex == 3 || ClassIndex == 4 || ClassIndex == 6;
	}

	bool IsValidMeshNumber(int32 ClassIndex, int32 MeshNumber)
	{
		if (!IsValidClassIndex(ClassIndex)) { return false; }
		if (IsSingleEvolution(ClassIndex)) { return MeshNumber == 1 || MeshNumber == 3; }
		return MeshNumber == 1 || MeshNumber == 2 || MeshNumber == 3;
	}

	bool IsForbiddenIntermediateSet(const FString& SetId)
	{
		return SetId == TEXT("MG_02") || SetId == TEXT("DL_02") || SetId == TEXT("RF_02") ||
			SetId.Contains(TEXT("MG_02")) || SetId.Contains(TEXT("DL_02")) || SetId.Contains(TEXT("RF_02"));
	}

	bool IsOpenHelmItemName(const FString& DefinitionId, const FString& DisplayName)
	{
		const FString S = (DefinitionId + TEXT(" ") + DisplayName).ToLower();
		static const TCHAR* Tokens[] = { TEXT("aberto"), TEXT("aberta"), TEXT("open"), TEXT("diadema"), TEXT("tiara"), TEXT("circlet"), TEXT("bandana"), TEXT("cap "), TEXT("_cap"), TEXT("coroa") };
		for (const TCHAR* T : Tokens) { if (S.Contains(T)) { return true; } }
		return false;
	}

	bool NormalizePromotions(int32 ClassIndex, int32 RawState, int32& OutPromotions, FString* OutReason)
	{
		OutPromotions = 0;
		if (!IsValidClassIndex(ClassIndex))
		{
			if (OutReason) { *OutReason = FString::Printf(TEXT("classe invalida (%d)"), ClassIndex); }
			return false;
		}
		if (RawState < 0 || RawState > 3)
		{
			if (OutReason) { *OutReason = FString::Printf(TEXT("estado de promocao invalido (%d) classe=%s"), RawState, *GameCode(ClassIndex)); }
			return false;
		}
		if (IsSingleEvolution(ClassIndex))
		{
			// Quest[7] is a promotion count in the local protocol; 2 is not a valid count for a single-promotion family.
			// Raw 3 is accepted only as the server's final class code (third class = one completed promotion).
			if (RawState == 2)
			{
				if (OutReason) { *OutReason = FString::Printf(TEXT("classe %s tem apenas uma promocao; contagem 2 invalida"), *GameCode(ClassIndex)); }
				return false;
			}
			OutPromotions = RawState == 0 ? 0 : 1;
			return true;
		}
		OutPromotions = RawState >= 2 ? 2 : RawState; // count 2 = final; raw 3 = final class code
		return true;
	}

	FString FamilyFolder(const FString& Family)
	{
		return DestinationRoot() + TEXT("/") + Family;
	}

	FString SetFolder(const FString& Family, const FString& SetId)
	{
		return FamilyFolder(Family) + TEXT("/") + SetId;
	}

	FString SkeletonAssetPath(const FString& Family, const FString& Stage1SetId)
	{
		return NativeSkeletonAssetPath();
	}

	FString MaterialAssetPath(const FString& Family)
	{
		return FamilyFolder(Family) + TEXT("/M_PH_") + Family + TEXT(".M_PH_") + Family;
	}

	FString TextureAssetPath(const FString& Family)
	{
		return FamilyFolder(Family) + TEXT("/T_") + Family + TEXT("_D.T_") + Family + TEXT("_D");
	}

	FString PieceAssetPath(const FString& Family, int32 MeshNumber, const FString& SetId, int32 Region)
	{
		static const TCHAR* RegionNames[RegionCount] = { TEXT("Helm"), TEXT("Armor"), TEXT("Gloves"), TEXT("Pants"), TEXT("Boots") };
		if (Region < 0 || Region >= RegionCount || Family.IsEmpty() || SetId.IsEmpty()) { return FString(); }
		if (IsForbiddenIntermediateSet(SetId)) { return FString(); }
		const FString Name = FString::Printf(TEXT("SK_PH_%s_%s"), *SetId, RegionNames[Region]);
		return SetFolder(Family, SetId) + TEXT("/") + Name + TEXT(".") + Name;
	}

	FString IdleAssetPath(const FString& Family, const FString& SetId)
	{
		if (Family.IsEmpty() || SetId.IsEmpty() || IsForbiddenIntermediateSet(SetId)) { return FString(); }
		const FString Name = FString::Printf(TEXT("AN_PH_%s_Idle"), *SetId);
		return SetFolder(Family, SetId) + TEXT("/") + Name + TEXT(".") + Name;
	}

	const TArray<FAoaModularBodyEntry>& AllEntries()
	{
		static const TArray<FAoaModularBodyEntry> Entries = []()
		{
			struct FRow { int32 ClassIndex; int32 Promotions; int32 MeshNumber; const TCHAR* SetId; };
			// Explicit 18-row table. Mesh number is NEVER promotions+1 for single-evolution families.
			static const FRow Rows[] = {
				{ 0, 0, 1, TEXT("DW_01") }, { 0, 1, 2, TEXT("DW_02") }, { 0, 2, 3, TEXT("DW_03") },
				{ 1, 0, 1, TEXT("BK_01") }, { 1, 1, 2, TEXT("BK_02") }, { 1, 2, 3, TEXT("BK_03") },
				{ 2, 0, 1, TEXT("ELF_01") }, { 2, 1, 2, TEXT("ELF_02") }, { 2, 2, 3, TEXT("ELF_03") },
				{ 3, 0, 1, TEXT("MG_01") }, { 3, 1, 3, TEXT("MG_03") },
				{ 4, 0, 1, TEXT("DL_01") }, { 4, 1, 3, TEXT("DL_03") },
				{ 5, 0, 1, TEXT("SUMMONER_01") }, { 5, 1, 2, TEXT("SUMMONER_02") }, { 5, 2, 3, TEXT("SUMMONER_03") },
				{ 6, 0, 1, TEXT("RF_01") }, { 6, 1, 3, TEXT("RF_03") },
			};
			TArray<FAoaModularBodyEntry> Out;
			Out.Reserve(ExpectedEntryCount);
			for (const FRow& Row : Rows)
			{
				FAoaModularBodyEntry E;
				E.ClassIndex = Row.ClassIndex;
				E.Family = FamilyForClass(Row.ClassIndex);
				E.Promotions = Row.Promotions;
				E.MeshNumber = Row.MeshNumber;
				E.SetId = Row.SetId;
				E.Folder = SetFolder(E.Family, E.SetId);
				E.SkeletonPath = NativeSkeletonAssetPath();
				E.MaterialPath = MaterialAssetPath(E.Family);
				E.TexturePath = TextureAssetPath(E.Family);
				E.IdleClipName = FString::Printf(TEXT("AN_PH_%s_Idle"), *E.SetId);
				E.IdlePath = IdleAssetPath(E.Family, E.SetId);
				for (int32 R = 0; R < RegionCount; ++R) { E.RegionPaths[R] = PieceAssetPath(E.Family, E.MeshNumber, E.SetId, R); }
				Out.Add(MoveTemp(E));
			}
			return Out;
		}();
		return Entries;
	}

	const FAoaModularBodyEntry* Resolve(int32 ClassIndex, int32 RawConfirmedState, int32* OutPromotions, FString* OutReason)
	{
		int32 Promotions = 0;
		if (!NormalizePromotions(ClassIndex, RawConfirmedState, Promotions, OutReason))
		{
			if (OutPromotions) { *OutPromotions = 0; }
			return nullptr;
		}
		if (OutPromotions) { *OutPromotions = Promotions; }
		for (const FAoaModularBodyEntry& E : AllEntries())
		{
			if (E.ClassIndex == ClassIndex && E.Promotions == Promotions)
			{
				if (!IsValidMeshNumber(ClassIndex, E.MeshNumber) || IsForbiddenIntermediateSet(E.SetId))
				{
					if (OutReason) { *OutReason = FString::Printf(TEXT("aparencia intermediaria proibida %s"), *E.SetId); }
					return nullptr;
				}
				return &E;
			}
		}
		if (OutReason) { *OutReason = FString::Printf(TEXT("sem aparencia para classe=%d promocoes=%d"), ClassIndex, Promotions); }
		return nullptr;
	}

	const FAoaModularBodyEntry* FindBySetId(const FString& SetId)
	{
		if (IsForbiddenIntermediateSet(SetId)) { return nullptr; }
		for (const FAoaModularBodyEntry& E : AllEntries())
		{
			if (E.SetId == SetId) { return &E; }
		}
		return nullptr;
	}

	bool IsModularVisualEnabled()
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("AoaLegacyBodyVisual"))) { return false; }
		return CVarModularBodies.GetValueOnAnyThread() != 0;
	}

	void SetModularVisualEnabled(bool bEnabled)
	{
		CVarModularBodies->Set(bEnabled ? 1 : 0, ECVF_SetByCode);
	}

	bool IsResourceSimulatedMissing(const FString& SetId)
	{
		if (SetId.IsEmpty()) { return false; }
		// Test/dev hook: unset in normal gameplay.
		return !::GSimulatedMissingModularSet.IsEmpty() && ::GSimulatedMissingModularSet.Equals(SetId, ESearchCase::IgnoreCase);
	}

	void SetSimulatedMissingSetForTest(const FString& SetId)
	{
		::GSimulatedMissingModularSet = SetId;
	}

	bool IsIdleAllowedFor(int32 ClassIndex, int32 RawConfirmedState, const FString& IdleClipName)
	{
		const FAoaModularBodyEntry* E = Resolve(ClassIndex, RawConfirmedState);
		return E && E->IdleClipName.Equals(IdleClipName, ESearchCase::IgnoreCase);
	}

	int32 CountPieces(const TArray<FAoaModularBodyEntry>& Entries)
	{
		int32 Count = 0;
		for (const FAoaModularBodyEntry& E : Entries)
		{
			for (int32 R = 0; R < RegionCount; ++R) { if (!E.RegionPaths[R].IsEmpty()) { ++Count; } }
		}
		return Count;
	}
}
