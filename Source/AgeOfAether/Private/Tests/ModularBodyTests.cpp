// ModularPH_02 - PlayerHero modular bodies (18 appearances / 90 pieces / 18 Idles on PlayerHero_Skeleton).
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaModularBody.h"
#include "Character/AoaCharacter.h"
#include "SelectChar/AoaSelectCharTypes.h"
#include "SelectChar/AoaSelectCharRules.h"
#include "SelectChar/AoaSelectCharAssetCache.h"
#include "Animation/AnimSequence.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaItemTypes.h"

namespace
{
	UWorld* MakeWorldModular(const FString& Name)
	{
		UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, *Name);
		if (!World) { return nullptr; }
		FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
		Ctx.SetCurrentWorld(World);
		World->AddToRoot();
		World->InitializeActorsForPlay(FURL());
		World->GetWorldSettings()->NotifyBeginPlay();
		return World;
	}

	void EndWorldModular(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	struct FExpectedSet { int32 Class; int32 RawTier; const TCHAR* SetId; int32 Mesh; };
	const FExpectedSet GExpected[] = {
		{ 0, 0, TEXT("DW_01"), 1 }, { 0, 1, TEXT("DW_02"), 2 }, { 0, 2, TEXT("DW_03"), 3 },
		{ 1, 0, TEXT("BK_01"), 1 }, { 1, 1, TEXT("BK_02"), 2 }, { 1, 2, TEXT("BK_03"), 3 },
		{ 2, 0, TEXT("ELF_01"), 1 }, { 2, 1, TEXT("ELF_02"), 2 }, { 2, 2, TEXT("ELF_03"), 3 },
		{ 3, 0, TEXT("MG_01"), 1 }, { 3, 1, TEXT("MG_03"), 3 },
		{ 4, 0, TEXT("DL_01"), 1 }, { 4, 1, TEXT("DL_03"), 3 },
		{ 5, 0, TEXT("SUMMONER_01"), 1 }, { 5, 1, TEXT("SUMMONER_02"), 2 }, { 5, 2, TEXT("SUMMONER_03"), 3 },
		{ 6, 0, TEXT("RF_01"), 1 }, { 6, 1, TEXT("RF_03"), 3 },
	};
	const TCHAR* GRegionNames[AoaModularBody::RegionCount] = { TEXT("Helm"), TEXT("Armor"), TEXT("Gloves"), TEXT("Pants"), TEXT("Boots") };
	const TCHAR* GRegionFolders[AoaModularBody::RegionCount] = { TEXT("Helm"), TEXT("Armor"), TEXT("Gloves"), TEXT("Pants"), TEXT("Boots") };
	const EAoaEquipmentSlot GRegionSlots[AoaModularBody::RegionCount] = { EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Boots };
	const int32 GSet102MuIds[AoaModularBody::RegionCount] = { 61011, 61012, 61014, 61013, 61015 };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaModularCatalogTest, "AgeOfAether.ModularBody.Catalog18",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaModularCatalogTest::RunTest(const FString&)
{
	const TArray<FAoaModularBodyEntry>& Entries = AoaModularBody::AllEntries();
	TestEqual(TEXT("18 aparencias ativas"), Entries.Num(), AoaModularBody::ExpectedEntryCount);
	TestEqual(TEXT("90 pecas modulares"), AoaModularBody::CountPieces(Entries), AoaModularBody::ExpectedPieceCount);
	int32 IdleCount = 0;
	TSet<FString> UniqueIds;
	for (const FAoaModularBodyEntry& E : Entries)
	{
		UniqueIds.Add(E.SetId);
		if (!E.IdlePath.IsEmpty() && !E.IdleClipName.IsEmpty()) { ++IdleCount; }
		TestFalse(TEXT("nunca inclui conjunto intermediario proibido"), AoaModularBody::IsForbiddenIntermediateSet(E.SetId));
		TestTrue(TEXT("mesh number valido para a familia"), AoaModularBody::IsValidMeshNumber(E.ClassIndex, E.MeshNumber));
		TestTrue(TEXT("idle permitido para a entrada"), AoaModularBody::IsIdleAllowedFor(E.ClassIndex, E.Promotions, E.IdleClipName));
		TestEqual(TEXT("Idle AN_PH_<ID>_Idle"), E.IdleClipName, FString::Printf(TEXT("AN_PH_%s_Idle"), *E.SetId));
		TestEqual(TEXT("Skeleton nativo PlayerHero_Skeleton"), E.SkeletonPath, AoaModularBody::NativeSkeletonAssetPath());
		TestTrue(TEXT("Skeleton e o PlayerHero existente"), E.SkeletonPath.EndsWith(TEXT("/PlayerHero/PlayerHero_Skeleton.PlayerHero_Skeleton")));
		TestTrue(TEXT("pacote ModularPH_02"), E.Folder.StartsWith(TEXT("/Game/AgeOfAether/Characters/ModularPH_02/")) && E.Folder.Contains(FString::Printf(TEXT("/%s/%s"), *E.Family, *E.SetId)));
		TestTrue(TEXT("material da familia M_PH_"), E.MaterialPath.EndsWith(FString::Printf(TEXT("/%s/M_PH_%s.M_PH_%s"), *E.Family, *E.Family, *E.Family)));
		TestTrue(TEXT("texture da familia T_<F>_D"), E.TexturePath.EndsWith(FString::Printf(TEXT("/%s/T_%s_D.T_%s_D"), *E.Family, *E.Family, *E.Family)));
		for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
		{
			const FString ExpectedName = FString::Printf(TEXT("SK_PH_%s_%s"), *E.SetId, GRegionNames[R]);
			TestTrue(FString::Printf(TEXT("%s region %d path SK_PH"), *E.SetId, R), E.RegionPaths[R].Contains(ExpectedName));
			TestTrue(FString::Printf(TEXT("%s region %d folder"), *E.SetId, R), E.RegionPaths[R].StartsWith(FString::Printf(TEXT("/Game/AgeOfAether/Characters/ModularPH_02/%s/%s/"), *E.Family, *E.SetId)));
			TestFalse(TEXT("nenhum E2/E3 legado"), E.RegionPaths[R].Contains(TEXT("/E2/")) || E.RegionPaths[R].Contains(TEXT("/E3/")));
			if (AoaModularBody::IsSingleEvolution(E.ClassIndex)) { TestFalse(FString::Printf(TEXT("%s nunca 02"), *E.SetId), E.RegionPaths[R].Contains(TEXT("_02_")) || E.RegionPaths[R].Contains(TEXT("_02."))); }
		}
	}
	TestEqual(TEXT("18 Idles"), IdleCount, AoaModularBody::ExpectedIdleCount);
	TestEqual(TEXT("18 IDs exclusivos"), UniqueIds.Num(), AoaModularBody::ExpectedEntryCount);
	static const TCHAR* Codes[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	static const TCHAR* Families[7] = { TEXT("DW"), TEXT("BK"), TEXT("ELF"), TEXT("MG"), TEXT("DL"), TEXT("SUMMONER"), TEXT("RF") };
	for (int32 C = 0; C < 7; ++C)
	{
		TestEqual(TEXT("game code"), AoaModularBody::GameCode(C), FString(Codes[C]));
		TestEqual(TEXT("package family"), AoaModularBody::FamilyForClass(C), FString(Families[C]));
		TestTrue(TEXT("classe valida"), AoaModularBody::IsValidClassIndex(C));
	}
	TestFalse(TEXT("classe -1 invalida"), AoaModularBody::IsValidClassIndex(-1));
	TestFalse(TEXT("classe 7 invalida"), AoaModularBody::IsValidClassIndex(7));
	// Full matrix: class + confirmed promotion state -> explicit set/mesh.
	for (const FExpectedSet& X : GExpected)
	{
		int32 Promotions = -1; FString Reason;
		const FAoaModularBodyEntry* E = AoaModularBody::Resolve(X.Class, X.RawTier, &Promotions, &Reason);
		if (!TestNotNull(FString::Printf(TEXT("resolve %s"), X.SetId), E)) { continue; }
		TestEqual(FString::Printf(TEXT("set %s"), X.SetId), E->SetId, FString(X.SetId));
		TestEqual(FString::Printf(TEXT("mesh %s"), X.SetId), E->MeshNumber, X.Mesh);
		TestEqual(FString::Printf(TEXT("promotions %s"), X.SetId), Promotions, X.RawTier);
	}
	// 11 valid promotion transitions (including the three direct 01 -> 03 jumps).
	int32 Transitions = 0;
	static const int32 DoubleClasses[4] = { 0, 1, 2, 5 };
	for (int32 C : DoubleClasses)
	{
		for (int32 From = 0; From < 2; ++From)
		{
			const FAoaModularBodyEntry* A = AoaModularBody::Resolve(C, From);
			const FAoaModularBodyEntry* B = AoaModularBody::Resolve(C, From + 1);
			if (A && B && A->SetId != B->SetId) { ++Transitions; }
		}
		TestNotNull(TEXT("terceira classe existe"), AoaModularBody::Resolve(C, 2));
	}
	static const int32 SingleClasses[3] = { 3, 4, 6 };
	for (int32 C : SingleClasses)
	{
		const FAoaModularBodyEntry* A = AoaModularBody::Resolve(C, 0);
		const FAoaModularBodyEntry* B = AoaModularBody::Resolve(C, 1);
		TestNotNull(TEXT("01 existe"), A);
		TestNotNull(TEXT("03 existe"), B);
		if (A && B)
		{
			TestEqual(TEXT("salto direto 01 -> 03"), B->MeshNumber, 3);
			TestTrue(TEXT("transicao direta valida"), A->SetId != B->SetId);
			++Transitions;
		}
		// Local protocol is a promotion count: raw 2 is invalid for single-promotion families; raw 3 is final class code.
		int32 Out = -1; FString Reason;
		TestNull(TEXT("MG/DL/RF contagem 2 invalida"), AoaModularBody::Resolve(C, 2, &Out, &Reason));
		TestFalse(TEXT("motivo registrado para contagem 2"), Reason.IsEmpty());
		TestFalse(TEXT("malha 02 rejeitada para evolucao unica"), AoaModularBody::IsValidMeshNumber(C, 2));
		const FAoaModularBodyEntry* FinalCode = AoaModularBody::Resolve(C, 3);
		TestNotNull(TEXT("codigo final 3 aceito como uma promocao"), FinalCode);
		if (FinalCode) { TestEqual(TEXT("raw 3 -> malha 03"), FinalCode->MeshNumber, 3); }
	}
	TestEqual(TEXT("11 transicoes validas"), Transitions, AoaModularBody::ExpectedTransitionCount);
	// Multi-evolution classes: raw 2 = count 2 and raw 3 = final class code, both final mesh 03.
	for (int32 C : DoubleClasses)
	{
		for (int32 Raw : { 2, 3 })
		{
			const FAoaModularBodyEntry* E = AoaModularBody::Resolve(C, Raw);
			TestNotNull(TEXT("raw final double"), E);
			if (E) { TestEqual(TEXT("raw 2/3 -> malha 03"), E->MeshNumber, 3); }
		}
	}
	// Rejections: forbidden intermediates are never resolvable/allowed and never in the catalog.
	for (const TCHAR* Id : { TEXT("MG_02"), TEXT("DL_02"), TEXT("RF_02") })
	{
		TestNull(FString::Printf(TEXT("%s fora do catalogo"), Id), AoaModularBody::FindBySetId(Id));
		TestTrue(FString::Printf(TEXT("%s proibido"), Id), AoaModularBody::IsForbiddenIntermediateSet(Id));
		TestTrue(FString::Printf(TEXT("%s PieceAssetPath vazio"), Id), AoaModularBody::PieceAssetPath(TEXT("MG"), 2, Id, AoaModularBody::Helm).IsEmpty());
		TestTrue(FString::Printf(TEXT("%s IdleAssetPath vazio"), Id), AoaModularBody::IdleAssetPath(TEXT("MG"), Id).IsEmpty());
	}
	TestFalse(TEXT("BK_02 permitido"), AoaModularBody::IsForbiddenIntermediateSet(TEXT("BK_02")));
	TestFalse(TEXT("Idle MG_02 nunca permitido"), AoaModularBody::IsIdleAllowedFor(3, 0, TEXT("AN_PH_MG_02_Idle")));
	TestFalse(TEXT("Idle DL_02 nunca permitido"), AoaModularBody::IsIdleAllowedFor(4, 1, TEXT("AN_PH_DL_02_Idle")));
	TestFalse(TEXT("Idle RF_02 nunca permitido"), AoaModularBody::IsIdleAllowedFor(6, 0, TEXT("AN_PH_RF_02_Idle")));
	TestTrue(TEXT("Idle MG_03 permitido"), AoaModularBody::IsIdleAllowedFor(3, 1, TEXT("AN_PH_MG_03_Idle")));
	// Invalid class/tier rejected.
	TestNull(TEXT("classe invalida -1"), AoaModularBody::Resolve(-1, 0));
	TestNull(TEXT("classe invalida 7"), AoaModularBody::Resolve(7, 0));
	TestNull(TEXT("tier negativo"), AoaModularBody::Resolve(1, -1));
	TestNull(TEXT("tier 4 invalido"), AoaModularBody::Resolve(1, 4));
	int32 Out = -1;
	TestFalse(TEXT("normalizacao rejeita classe 9"), AoaModularBody::NormalizePromotions(9, 1, Out));
	TestFalse(TEXT("normalizacao rejeita raw 4"), AoaModularBody::NormalizePromotions(1, 4, Out));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaModularRosterTest, "AgeOfAether.ModularBody.RosterAndRevision",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaModularRosterTest::RunTest(const FString&)
{
	// Preview revision must change when the confirmed promotion changes with the same items.
	FAoaSelectCharPreviewData P;
	P.Slot = 1; P.Class = 1; P.Name = TEXT("Cavaleiro"); P.Level = 18;
	FAoaSelectCharItemData Sword; Sword.Row = 0; Sword.ItemId = 61031; Sword.DefinitionId = TEXT("aoa.espada.aco"); Sword.Name = TEXT("Espada");
	P.Items.Add(Sword);
	P.ClassTier = 0;
	const int32 Rev0 = P.ComputeVisualRevision();
	TestEqual(TEXT("set inicial BK_01"), P.ResolvedSetId(), FString(TEXT("BK_01")));
	P.ClassTier = 1;
	const int32 Rev1 = P.ComputeVisualRevision();
	TestNotEqual(TEXT("evolucao invalida previa mesmo com mesmos itens"), Rev1, Rev0);
	TestEqual(TEXT("set promovido BK_02"), P.ResolvedSetId(), FString(TEXT("BK_02")));
	P.ClassTier = 2;
	TestEqual(TEXT("set final BK_03"), P.ResolvedSetId(), FString(TEXT("BK_03")));
	// MG class never resolves mesh 02; count 2 is invalid (no forged family/stage).
	P.Class = 3; P.ClassTier = 0; TestEqual(TEXT("MG_01"), P.ResolvedSetId(), FString(TEXT("MG_01")));
	P.ClassTier = 1; TestEqual(TEXT("MG_03"), P.ResolvedSetId(), FString(TEXT("MG_03")));
	P.ClassTier = 2; TestTrue(TEXT("MG contagem 2 invalida sem set"), P.ResolvedSetId().IsEmpty());
	P.ClassTier = 3; TestEqual(TEXT("MG raw 3 = final MG_03"), P.ResolvedSetId(), FString(TEXT("MG_03")));
	P.Class = 4; P.ClassTier = 1; TestEqual(TEXT("DL_03"), P.ResolvedSetId(), FString(TEXT("DL_03")));
	P.Class = 6; P.ClassTier = 1; TestEqual(TEXT("RF_03"), P.ResolvedSetId(), FString(TEXT("RF_03")));
	P.Class = 2; P.ClassTier = 1; TestEqual(TEXT("ELF_02"), P.ResolvedSetId(), FString(TEXT("ELF_02")));
	P.Class = 5; P.ClassTier = 2; TestEqual(TEXT("SUMMONER_03"), P.ResolvedSetId(), FString(TEXT("SUMMONER_03")));
	P.Class = 0; P.ClassTier = 2; TestEqual(TEXT("DW_03"), P.ResolvedSetId(), FString(TEXT("DW_03")));
	// Invalid class/tier: no forged family.
	P.Class = -1; P.ClassTier = 0; TestTrue(TEXT("classe invalida sem set"), P.ResolvedSetId().IsEmpty());
	P.Class = 7; TestTrue(TEXT("classe 7 sem set"), P.ResolvedSetId().IsEmpty());
	P.Class = 1; P.ClassTier = 99; TestTrue(TEXT("tier invalido sem set"), P.ResolvedSetId().IsEmpty());
	// Two characters of the same class at different stages in the same roster.
	TArray<FAoaSelectCharRosterEntry> Roster;
	FAoaSelectCharRosterEntry A; A.Slot = 0; A.Name = TEXT("Um"); A.Class = 1; A.ClassTier = 0; A.Level = 10;
	FAoaSelectCharRosterEntry B; B.Slot = 4; B.Name = TEXT("Dois"); B.Class = 1; B.ClassTier = 2; B.Level = 10;
	Roster.Add(A); Roster.Add(B);
	const FAoaSelectCharRosterValidation V = AoaSelectCharRules::ValidateRoster(Roster, {}, 0, 8, 5);
	TestTrue(TEXT("roster valido"), V.bValid);
	const TArray<FAoaSelectCharSeatSlot> Seats = AoaSelectCharRules::BuildSeatSlots(Roster, 0, 5);
	TestEqual(TEXT("vaga 0 -> slot 0"), Seats[0].SourceSlot, 0);
	TestEqual(TEXT("vaga 4 -> slot 4"), Seats[4].SourceSlot, 4);
	TestEqual(TEXT("vaga 1 vazia"), Seats[1].SourceSlot, -1);
	TestEqual(TEXT("mesma classe estagios distintos"), AoaModularBody::Resolve(Roster[0].Class, Roster[0].ClassTier)->SetId + TEXT("/") + AoaModularBody::Resolve(Roster[1].Class, Roster[1].ClassTier)->SetId, FString(TEXT("BK_01/BK_03")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaModularAssetsTest, "AgeOfAether.ModularBody.AssetsAndExclusions",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaModularAssetsTest::RunTest(const FString&)
{
	USkeleton* NativeSkeleton = LoadObject<USkeleton>(nullptr, *AoaModularBody::NativeSkeletonAssetPath(), nullptr, LOAD_NoWarn);
	if (!TestNotNull(TEXT("PlayerHero_Skeleton nativo carregado"), NativeSkeleton))
	{
		AddError(AoaModularBody::NativeSkeletonAssetPath());
		return false;
	}
	TestEqual(TEXT("Skeleton nativo com 51 ossos"), NativeSkeleton->GetReferenceSkeleton().GetNum(), 51);
	TestEqual(TEXT("Skeleton nativo raiz AOA_Armature"), NativeSkeleton->GetReferenceSkeleton().GetBoneName(0).ToString(), FString(TEXT("AOA_Armature")));
	for (const FAoaModularBodyEntry& E : AoaModularBody::AllEntries())
	{
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *E.MaterialPath, nullptr, LOAD_NoWarn);
		TestNotNull(FString::Printf(TEXT("material %s"), *E.MaterialPath), Mat);
		UTexture2D* Tex = LoadObject<UTexture2D>(nullptr, *E.TexturePath, nullptr, LOAD_NoWarn);
		TestNotNull(FString::Printf(TEXT("texture %s"), *E.TexturePath), Tex);
		if (Tex) { TestTrue(TEXT("texture SRGB"), Tex->SRGB); }
		for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
		{
			USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *E.RegionPaths[R], nullptr, LOAD_NoWarn);
			if (!TestNotNull(FString::Printf(TEXT("malha %s"), *E.RegionPaths[R]), Mesh)) { continue; }
			const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
			TestEqual(FString::Printf(TEXT("%s %s 51 ossos"), *E.SetId, GRegionNames[R]), Ref.GetNum(), 51);
			TestEqual(FString::Printf(TEXT("%s %s raiz AOA_Armature"), *E.SetId, GRegionNames[R]), Ref.GetBoneName(0).ToString(), FString(TEXT("AOA_Armature")));
			TestTrue(FString::Printf(TEXT("%s %s usa PlayerHero_Skeleton"), *E.SetId, GRegionNames[R]), Mesh->GetSkeleton() == NativeSkeleton);
		}
		UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, *E.IdlePath, nullptr, LOAD_NoWarn);
		if (TestNotNull(FString::Printf(TEXT("idle %s"), *E.IdlePath), Idle))
		{
			TestTrue(FString::Printf(TEXT("%s idle 10s"), *E.SetId), FMath::IsNearlyEqual(Idle->GetPlayLength(), 10.0f, 0.05f));
			TestTrue(FString::Printf(TEXT("%s idle no PlayerHero_Skeleton"), *E.SetId), Idle->GetSkeleton() == NativeSkeleton);
			TestEqual(FString::Printf(TEXT("%s idle nome permitido"), *E.SetId), Idle->GetName(), E.IdleClipName);
			TestTrue(FString::Printf(TEXT("%s idle taxa 1"), *E.SetId), FMath::IsNearlyEqual(Idle->RateScale, 1.0f, 0.01f));
		}
	}
	// Old forbidden intermediate IDs must not exist in the active ModularPH_02 destination (archived only in the package/ZIP).
	static const TCHAR* Forbidden[] = {
		TEXT("/Game/AgeOfAether/Characters/ModularPH_02/MG/E2/SK_PH_MG_02_Helm.SK_PH_MG_02_Helm"),
		TEXT("/Game/AgeOfAether/Characters/ModularPH_02/DL/E2/SK_PH_DL_02_Helm.SK_PH_DL_02_Helm"),
		TEXT("/Game/AgeOfAether/Characters/ModularPH_02/RF/E2/SK_PH_RF_02_Helm.SK_PH_RF_02_Helm"),
		TEXT("/Game/AgeOfAether/Characters/ModularPH_02/MG/E2/AN_PH_MG_02_Idle.AN_PH_MG_02_Idle"),
		TEXT("/Game/AgeOfAether/Characters/ModularPH_02/DL/E2/AN_PH_DL_02_Idle.AN_PH_DL_02_Idle"),
		TEXT("/Game/AgeOfAether/Characters/ModularPH_02/RF/E2/AN_PH_RF_02_Idle.AN_PH_RF_02_Idle")
	};
	for (const TCHAR* Path : Forbidden)
	{
		TestNull(FString::Printf(TEXT("asset proibido ausente %s"), Path), LoadObject<UObject>(nullptr, Path, nullptr, LOAD_NoWarn));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaModularDelayedFinalTest, "AgeOfAether.ModularBody.DelayedFinalResource",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaModularDelayedFinalTest::RunTest(const FString&)
{
	// Simulate the final evolution resource (MG_03) arriving late: MG_02 must never be requested/shown/loaded.
	const FAoaModularBodyEntry* FinalEntry = AoaModularBody::Resolve(3, 1);
	if (!TestNotNull(TEXT("MG tier1 resolve MG_03"), FinalEntry)) { return false; }
	TestEqual(TEXT("set final MG_03"), FinalEntry->SetId, FString(TEXT("MG_03")));
	TestEqual(TEXT("Idle final AN_PH_MG_03_Idle"), FinalEntry->IdleClipName, FString(TEXT("AN_PH_MG_03_Idle")));
	TArray<FString> FinalPaths;
	FinalPaths.Add(FinalEntry->IdlePath);
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { FinalPaths.Add(FinalEntry->RegionPaths[R]); }
	for (const FString& P : FinalPaths)
	{
		TestFalse(TEXT("nenhum caminho final usa MG_02"), P.Contains(TEXT("MG_02")));
		TestTrue(TEXT("caminhos finais usam SK_PH_MG_03/AN_PH_MG_03"), P.Contains(TEXT("MG_03")) && P.Contains(TEXT("_PH_")));
	}
	UGameInstance* GI = NewObject<UGameInstance>(GetTransientPackage());
	GI->AddToRoot();
	UAoaSelectCharAssetCache* Cache = NewObject<UAoaSelectCharAssetCache>(GI);
	TestNotNull(TEXT("cache criado"), Cache);
	if (!Cache) { GI->RemoveFromRoot(); return false; }
	Cache->SetHoldAdditionalForTest(true);
	Cache->EnsureAdditionalPaths(FinalPaths);
	TestTrue(TEXT("lote final retido pendente"), Cache->HasPendingAdditional());
	TestFalse(TEXT("recurso final ainda nao carregado"), Cache->ArePathsLoaded(FinalPaths));
	const FAoaModularBodyEntry* During = AoaModularBody::Resolve(3, 1);
	TestEqual(TEXT("durante atraso continua MG_03"), During ? During->SetId : FString(), FString(TEXT("MG_03")));
	// Stale forbidden references passed to the cache are always rejected.
	const FString ForbiddenPath = TEXT("/Game/AgeOfAether/Characters/ModularPH_02/MG/MG_02/SK_PH_MG_02_Helm.SK_PH_MG_02_Helm");
	const FString ForbiddenIdle = TEXT("/Game/AgeOfAether/Characters/ModularPH_02/MG/MG_02/AN_PH_MG_02_Idle.AN_PH_MG_02_Idle");
	Cache->EnsureAdditionalPaths({ ForbiddenPath, ForbiddenIdle });
	TestFalse(TEXT("MG_02 nunca solicitado no cache"), Cache->IsPathRequested(ForbiddenPath) || Cache->IsPathRequested(ForbiddenIdle));
	TestFalse(TEXT("MG_02 nunca carregado no cache"), Cache->GetSkeletalMesh(ForbiddenPath) != nullptr);
	TestFalse(TEXT("MG_02 nao existe como asset"), LoadObject<UObject>(nullptr, *ForbiddenPath, nullptr, LOAD_NoWarn) != nullptr);
	// Release delayed final batch: only the final MG_03 resources become available.
	Cache->ReleaseHeldAdditionalForTest();
	TestFalse(TEXT("sem pendencias apos liberar"), Cache->HasPendingAdditional());
	TestTrue(TEXT("MG_03 carregado apos liberar"), Cache->ArePathsLoaded(FinalPaths));
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { TestNotNull(FString::Printf(TEXT("malha final %d carregada"), R), Cache->GetSkeletalMesh(FinalEntry->RegionPaths[R])); }
	TestNotNull(TEXT("Idle final carregado"), Cache->GetAnim(FinalEntry->IdlePath));
	// Open-face helmet classification helper.
	TestTrue(TEXT("elmo aberto classificado"), AoaModularBody::IsOpenHelmItemName(TEXT("aoa.elmo.aberto"), TEXT("Elmo Aberto")));
	TestTrue(TEXT("diadema classificado"), AoaModularBody::IsOpenHelmItemName(TEXT("mu.7001"), TEXT("Diadema de Prata")));
	TestFalse(TEXT("elmo fechado set102"), AoaModularBody::IsOpenHelmItemName(TEXT("aoa.set102.elmo"), TEXT("Elmo do Conjunto 102")));
	TestFalse(TEXT("elmo dragao fechado"), AoaModularBody::IsOpenHelmItemName(TEXT("aoa.dragon.elmo"), TEXT("Elmo de Dragao")));
	Cache->SetHoldAdditionalForTest(false);
	GI->RemoveFromRoot();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaModularWorldTest, "AgeOfAether.ModularBody.WorldIntegrationAndToggle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaModularWorldTest::RunTest(const FString&)
{
	const bool bPrevEnabled = AoaModularBody::IsModularVisualEnabled();
	AoaModularBody::SetModularVisualEnabled(true);
	UWorld* World = MakeWorldModular(TEXT("AgeOfAetherModularWorld"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { AoaModularBody::SetModularVisualEnabled(bPrevEnabled); return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("personagem spawnado"), Char);
	if (!Char) { EndWorldModular(World); AoaModularBody::SetModularVisualEnabled(bPrevEnabled); return false; }
	// Invalid raw class preserved (never coerced to DW).
	Char->SetCharacterClassIndex(2);
	Char->SetCharacterClassIndex(-5);
	TestEqual(TEXT("classe invalida nao coercao"), Char->GetCharacterClassIndex(), 2);
	Char->SetCharacterClassIndex(99);
	TestEqual(TEXT("classe invalida 99 nao coercao"), Char->GetCharacterClassIndex(), 2);
	// Initial DK -> BK_01; promotion 1 -> BK_02; promotion 2 -> BK_03; repeated event same ID.
	Char->ApplyConfirmedClassIdentity(1, 0);
	TestEqual(TEXT("DK inicial BK_01"), Char->GetResolvedModularSetId(), FString(TEXT("BK_01")));
	Char->SetConfirmedClassTier(1);
	TestEqual(TEXT("DK promovido BK_02"), Char->GetResolvedModularSetId(), FString(TEXT("BK_02")));
	const FString Sum1 = Char->GetModularVisualSummary();
	TestTrue(TEXT("resumo contem BK_02"), Sum1.Contains(TEXT("BK_02")));
	Char->SetConfirmedClassTier(1); // repeated same event must be idempotent
	TestEqual(TEXT("evento repetido mantem BK_02"), Char->GetResolvedModularSetId(), FString(TEXT("BK_02")));
	Char->SetConfirmedClassTier(2);
	TestEqual(TEXT("segunda promocao BK_03"), Char->GetResolvedModularSetId(), FString(TEXT("BK_03")));
	// MG single evolution: 01 -> 03, never 02; count 2 is invalid and ignored (keeps last confirmed).
	Char->ApplyConfirmedClassIdentity(3, 0);
	TestEqual(TEXT("MG inicial MG_01"), Char->GetResolvedModularSetId(), FString(TEXT("MG_01")));
	Char->SetConfirmedClassTier(1);
	TestEqual(TEXT("MG final MG_03"), Char->GetResolvedModularSetId(), FString(TEXT("MG_03")));
	Char->SetConfirmedClassTier(2);
	TestEqual(TEXT("MG contagem 2 invalida mantem MG_03"), Char->GetResolvedModularSetId(), FString(TEXT("MG_03")));
	TestEqual(TEXT("tier bruto mantido em 1"), Char->GetConfirmedClassTier(), 1);
	Char->SetConfirmedClassTier(9); // invalid tier ignored, keeps current
	TestEqual(TEXT("tier invalido ignorado"), Char->GetConfirmedClassTier(), 1);
	TestEqual(TEXT("set permanece MG_03"), Char->GetResolvedModularSetId(), FString(TEXT("MG_03")));
	// Invalid identity data must not switch family or forge a promotion.
	Char->ApplyConfirmedClassIdentity(3, 2);
	TestEqual(TEXT("identidade MG count2 rejeitada"), Char->GetResolvedModularSetId(), FString(TEXT("MG_03")));
	Char->ApplyConfirmedClassIdentity(4, 2);
	TestEqual(TEXT("identidade DL count2 nao troca familia"), Char->GetResolvedModularSetId(), FString(TEXT("MG_03")));
	// Every one of the 18 appearances resolves and builds 5 visible modular pieces on PlayerHero_Skeleton.
	int32 AppearancesBuilt = 0;
	for (const FAoaModularBodyEntry& E : AoaModularBody::AllEntries())
	{
		Char->ApplyConfirmedClassIdentity(E.ClassIndex, E.Promotions);
		TestEqual(FString::Printf(TEXT("ator resolve %s"), *E.SetId), Char->GetResolvedModularSetId(), E.SetId);
		Char->SetConfirmedClassTier(E.Promotions); // same state idempotent
		const FString S = Char->GetModularVisualSummary();
		TestTrue(FString::Printf(TEXT("%s ativo no ator"), *E.SetId), S.Contains(TEXT("active=1")));
		TestTrue(FString::Printf(TEXT("%s idle modular"), *E.SetId), S.Contains(E.IdleClipName));
		for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
		{
			TestTrue(FString::Printf(TEXT("%s regiao %s visivel SK_PH"), *E.SetId, GRegionNames[R]), S.Contains(FString::Printf(TEXT("%s=SK_PH_%s_%s+"), GRegionNames[R], *E.SetId, GRegionNames[R])));
		}
		++AppearancesBuilt;
	}
	TestEqual(TEXT("18 aparencias montadas no ator"), AppearancesBuilt, 18);
	// MG reference case with equipped gloves: promotion keeps gloves visible, updates all base refs + Idle, unequip restores MG_03 Gloves.
	{
		Char->ApplyConfirmedClassIdentity(3, 0); // MG_01
		const FAoaItemDefinition* GloveDef = FAoaItemRegistry::FindByMuId(61014);
		if (TestNotNull(TEXT("definicao luvas set102"), GloveDef))
		{
			FGuid Id;
			if (TestTrue(TEXT("add luvas"), Char->GetInventory()->TryAdd(GloveDef->DefinitionId, 1, 0, 0, Id).bSuccess) && TestTrue(TEXT("equipar luvas"), Char->GetEquipment()->TryEquip(Char->GetInventory(), Id).bSuccess))
			{
				Char->SetConfirmedClassTier(1); // MG_01 -> MG_03 with gloves equipped
				const FString Promoted = Char->GetModularVisualSummary();
				TestTrue(TEXT("MG promovido MG_03"), Promoted.Contains(TEXT("set=MG_03")) && Promoted.Contains(TEXT("idle=AN_PH_MG_03_Idle")));
				TestTrue(TEXT("luvas equipadas continuam visiveis/cobrindo Gloves"), Char->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Gloves) && Promoted.Contains(TEXT("Gloves=SK_PH_MG_03_Gloves-")));
				for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { if (R != AoaModularBody::Gloves) TestTrue(FString::Printf(TEXT("MG_03 base %s"), GRegionNames[R]), Promoted.Contains(FString::Printf(TEXT("%s=SK_PH_MG_03_%s+"), GRegionNames[R], GRegionNames[R]))); }
				Char->SetConfirmedClassTier(1); // repeated event must not advance/reset
				TestTrue(TEXT("evento repetido mantem MG_03 e luvas"), Char->GetModularVisualSummary().Contains(TEXT("set=MG_03")) && Char->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Gloves));
				Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Gloves);
				TestTrue(TEXT("desequipar restaura SK_PH_MG_03_Gloves"), Char->GetModularVisualSummary().Contains(TEXT("Gloves=SK_PH_MG_03_Gloves+")));
				Char->GetInventory()->TryRemove(Id, 1);
			}
		}
	}
	// DL/RF reference with gloves.
	for (int32 C : { 4, 6 })
	{
		Char->ApplyConfirmedClassIdentity(C, 0);
		const FAoaItemDefinition* GloveDef = FAoaItemRegistry::FindByMuId(61014);
		FGuid Id;
		if (GloveDef && Char->GetInventory()->TryAdd(GloveDef->DefinitionId, 1, -1, 0, Id).bSuccess && Char->GetEquipment()->TryEquip(Char->GetInventory(), Id).bSuccess)
		{
			Char->SetConfirmedClassTier(1);
			const FString S = Char->GetModularVisualSummary();
			const FString FinalId = AoaModularBody::Resolve(C, 1)->SetId;
			TestTrue(FString::Printf(TEXT("%s final com luvas equipadas"), *FinalId), S.Contains(FString::Printf(TEXT("set=%s"), *FinalId)) && S.Contains(TEXT("Gloves=SK_PH_")) && S.Contains(TEXT("Gloves-")) && S.Contains(FString::Printf(TEXT("idle=AN_PH_%s_Idle"), *FinalId)));
			Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Gloves);
			TestTrue(FString::Printf(TEXT("%s desequipar restaura %s Gloves"), *FinalId, *FinalId), Char->GetModularVisualSummary().Contains(FString::Printf(TEXT("Gloves=SK_PH_%s_Gloves+"), *FinalId)));
			Char->GetInventory()->TryRemove(Id, 1);
		}
	}
	// BK 01 -> 02 -> 03 with gloves equipped on second promotion.
	{
		Char->ApplyConfirmedClassIdentity(1, 0); // BK_01
		const FAoaItemDefinition* GloveDef = FAoaItemRegistry::FindByMuId(61014);
		FGuid Id;
		if (GloveDef && Char->GetInventory()->TryAdd(GloveDef->DefinitionId, 1, -1, 0, Id).bSuccess && Char->GetEquipment()->TryEquip(Char->GetInventory(), Id).bSuccess)
		{
			Char->SetConfirmedClassTier(1); // BK_02
			TestTrue(TEXT("BK_02 com luvas"), Char->GetModularVisualSummary().Contains(TEXT("set=BK_02")) && Char->GetModularVisualSummary().Contains(TEXT("Gloves=SK_PH_BK_02_Gloves-")));
			Char->SetConfirmedClassTier(2); // BK_03
			const FString S = Char->GetModularVisualSummary();
			TestTrue(TEXT("BK_03 com luvas na segunda promocao"), S.Contains(TEXT("set=BK_03")) && S.Contains(TEXT("idle=AN_PH_BK_03_Idle")) && S.Contains(TEXT("Gloves=SK_PH_BK_03_Gloves-")));
			Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Gloves);
			TestTrue(TEXT("retirar luvas mostra SK_PH_BK_03_Gloves"), Char->GetModularVisualSummary().Contains(TEXT("Gloves=SK_PH_BK_03_Gloves+")));
			Char->GetInventory()->TryRemove(Id, 1);
		}
	}
	// Dragon partial and full sets: covered regions hide only the modular base piece; removing restores it.
	{
		Char->ApplyConfirmedClassIdentity(1, 1); // BK_02
		const FAoaItemDefinition* DragonHelm = FAoaItemRegistry::FindByMuId(61001);
		const FAoaItemDefinition* DragonArmor = FAoaItemRegistry::FindByMuId(61002);
		FGuid HelmetId, ArmorId;
		if (DragonHelm && Char->GetInventory()->TryAdd(DragonHelm->DefinitionId, 1, -1, -1, HelmetId).bSuccess && Char->GetEquipment()->TryEquip(Char->GetInventory(), HelmetId).bSuccess)
		{
			const FString Partial = Char->GetModularVisualSummary();
			TestTrue(TEXT("Dragon parcial: elmo cobre Helm"), Partial.Contains(TEXT("Helm=SK_PH_BK_02_Helm-")));
			TestTrue(TEXT("Dragon parcial: restante BK_02 visivel"), Partial.Contains(TEXT("Armor=SK_PH_BK_02_Armor+")) && Partial.Contains(TEXT("Gloves=SK_PH_BK_02_Gloves+")));
			Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Helm);
			TestTrue(TEXT("Dragon removido restaura Helm BK_02"), Char->GetModularVisualSummary().Contains(TEXT("Helm=SK_PH_BK_02_Helm+")));
			Char->GetInventory()->TryRemove(HelmetId, 1);
		}
		if (DragonHelm && DragonArmor)
		{
			bool bFullOk = true;
			for (int32 M = 0; M < 5; ++M)
			{
				const FAoaItemDefinition* D = FAoaItemRegistry::FindByMuId(61001 + M);
				FGuid Id;
				if (!D || !Char->GetInventory()->TryAdd(D->DefinitionId, 1, -1, -1, Id).bSuccess || !Char->GetEquipment()->TryEquip(Char->GetInventory(), Id).bSuccess) { bFullOk = false; break; }
			}
			TestTrue(TEXT("Dragon completo equipado"), bFullOk);
			if (bFullOk)
			{
				const FString Full = Char->GetModularVisualSummary();
				for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { TestTrue(FString::Printf(TEXT("Dragon completo cobre %s"), GRegionNames[R]), Full.Contains(FString::Printf(TEXT("%s=SK_PH_BK_02_%s-"), GRegionNames[R], GRegionNames[R]))); }
				for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { Char->GetEquipment()->TryUnequip(Char->GetInventory(), GRegionSlots[R]); }
				TestTrue(TEXT("Dragon completo removido restaura BK_02"), Char->GetModularVisualSummary().Contains(TEXT("Armor=SK_PH_BK_02_Armor+")) && Char->GetModularVisualSummary().Contains(TEXT("Boots=SK_PH_BK_02_Boots+")));
			}
		}
	}
	// Armed/shield idle uses the native armed stance on PlayerHero_Skeleton; accessories stay on native bones.
	{
		Char->ApplyConfirmedClassIdentity(3, 1); // MG_03
		const FAoaItemDefinition* Sword = FAoaItemRegistry::Find(TEXT("aoa.espada.aco"));
		const FAoaItemDefinition* Shield = FAoaItemRegistry::Find(TEXT("aoa.escudo.aco"));
		FGuid SW, SH;
		const bool bSword = Sword && Char->GetInventory()->TryAdd(Sword->DefinitionId, 1, -1, -1, SW).bSuccess && Char->GetEquipment()->TryEquip(Char->GetInventory(), SW).bSuccess;
		const bool bShield = Shield && Char->GetInventory()->TryAdd(Shield->DefinitionId, 1, -1, -1, SH).bSuccess && Char->GetEquipment()->TryEquip(Char->GetInventory(), SH).bSuccess;
		TestTrue(TEXT("arma equipada"), bSword);
		Char->Tick(0.05f);
		const FString Armed = Char->GetModularVisualSummary();
		TestTrue(TEXT("Idle armado usa pose nativa do jogo"), Armed.Contains(TEXT("pose=armedNativeIdle")) && Armed.Contains(TEXT("idlePlaying=0")));
		TestTrue(TEXT("arma presa ao osso knife_gdf do PlayerHero_Skeleton"), Armed.Contains(TEXT("weapon=CharacterMesh:knife_gdf")));
		if (bShield) { TestTrue(TEXT("escudo preso ao osso hand_bofdgne01 do PlayerHero_Skeleton"), Armed.Contains(TEXT("shield=CharacterMesh:hand_bofdgne01"))); }
		Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Weapon);
		if (bShield) { Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Shield); }
		Char->Tick(0.05f);
		TestTrue(TEXT("sem arma volta ao Idle modular"), Char->GetModularVisualSummary().Contains(TEXT("pose=modularIdle")) && Char->GetModularVisualSummary().Contains(TEXT("idlePlaying=1")));
		const FAoaItemDefinition* WingsDef = FAoaItemRegistry::Find(TEXT("aoa.set102.asas"));
		FGuid WG;
		if (WingsDef && Char->GetInventory()->TryAdd(WingsDef->DefinitionId, 1, -1, -1, WG).bSuccess && Char->GetEquipment()->TryEquip(Char->GetInventory(), WG).bSuccess)
		{
			Char->Tick(0.05f);
			TestTrue(TEXT("asas presas ao osso Bone05 do PlayerHero_Skeleton"), Char->GetModularVisualSummary().Contains(TEXT("wings=CharacterMesh:Bone05")));
			Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Wings);
		}
		const FString OpenH = Char->DevSetOpenHelmPreview(true);
		TestTrue(TEXT("variante de elmo aberto ativa"), OpenH.Contains(TEXT("openHelm=1")));
		Char->DevSetOpenHelmPreview(false);
		Char->ApplyConfirmedClassIdentity(1, 1);
	}
	// Idle modular only in grounded unarmed idle; combat/death uses native pose; respawn restores Idle.
	Char->ApplyConfirmedClassIdentity(1, 1); // BK_02
	Char->Tick(0.05f);
	const FString IdleDiag = Char->GetModularVisualSummary();
	TestTrue(TEXT("Idle modular no estado parado"), IdleDiag.Contains(TEXT("pose=modularIdle")) && IdleDiag.Contains(TEXT("idlePlaying=1")));
	Char->DevPlayDeath();
	Char->Tick(0.05f);
	const FString DeathSum = Char->GetModularVisualSummary();
	TestTrue(TEXT("morte sai do Idle modular para pose nativa"), DeathSum.Contains(TEXT("pose=nativePose")) && DeathSum.Contains(TEXT("idlePlaying=0")));
	Char->RespawnPlayer();
	Char->Tick(0.05f);
	TestTrue(TEXT("respawn restaura Idle modular"), Char->GetModularVisualSummary().Contains(TEXT("pose=modularIdle")));
	// Legacy toggle: disabling modular visuals keeps legacy body path (reversible validation option).
	AoaModularBody::SetModularVisualEnabled(false);
	Char->SetConfirmedClassTier(0);
	const FString Legacy = Char->GetModularVisualSummary();
	TestTrue(TEXT("modo legado desativa corpo modular"), Legacy.Contains(TEXT("modular_enabled=0")) && Legacy.Contains(TEXT("active=0")));
	AoaModularBody::SetModularVisualEnabled(true);
	Char->SetConfirmedClassTier(1);
	TestTrue(TEXT("modo modular reativado"), Char->GetModularVisualSummary().Contains(TEXT("active=1")));
	EndWorldModular(World);
	AoaModularBody::SetModularVisualEnabled(bPrevEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaModularEquipmentMatrixTest, "AgeOfAether.ModularBody.EquipmentMatrix576",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaModularEquipmentMatrixTest::RunTest(const FString&)
{
	// 18 appearances x 32 base/Set102 region masks = 576 logical states. Only equipped regions hide their modular base.
	const bool bPrevEnabled = AoaModularBody::IsModularVisualEnabled();
	AoaModularBody::SetModularVisualEnabled(true);
	UWorld* World = MakeWorldModular(TEXT("AgeOfAetherModularMatrix"));
	AAoaCharacter* Char = World ? World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator) : nullptr;
	if (!TestNotNull(TEXT("mundo criado"), World) || !TestNotNull(TEXT("ator criado"), Char)) { EndWorldModular(World); AoaModularBody::SetModularVisualEnabled(bPrevEnabled); return false; }
	TMap<int32, FGuid> ItemIds;
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::FindByMuId(GSet102MuIds[R]);
		if (!TestNotNull(FString::Printf(TEXT("item set102 %d"), GSet102MuIds[R]), Def)) { continue; }
		FGuid Id;
		TestTrue(FString::Printf(TEXT("add set102 %d"), GSet102MuIds[R]), Char->GetInventory()->TryAdd(Def->DefinitionId, 1, -1, -1, Id).bSuccess);
		ItemIds.Add(R, Id);
	}
	int32 States = 0;
	for (const FAoaModularBodyEntry& E : AoaModularBody::AllEntries())
	{
		Char->ApplyConfirmedClassIdentity(E.ClassIndex, E.Promotions);
		int32 CurrentMask = 0;
		for (int32 Mask = 0; Mask < 32; ++Mask)
		{
			for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
			{
				const bool bWant = (Mask & (1 << R)) != 0;
				const bool bHas = (CurrentMask & (1 << R)) != 0;
				if (bWant != bHas && ItemIds.Contains(R))
				{
					if (bWant) { Char->GetEquipment()->TryEquip(Char->GetInventory(), ItemIds[R]); }
					else { Char->GetEquipment()->TryUnequip(Char->GetInventory(), GRegionSlots[R]); }
				}
			}
			CurrentMask = Mask;
			const FString S = Char->GetModularVisualSummary();
			for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
			{
				const bool bEquipped = (Mask & (1 << R)) != 0;
				const FString Base = FString::Printf(TEXT("%s=SK_PH_%s_%s"), GRegionNames[R], *E.SetId, GRegionNames[R]);
				TestTrue(FString::Printf(TEXT("%s mask=%d %s esperado %s"), *E.SetId, Mask, GRegionNames[R], bEquipped ? TEXT("oculto") : TEXT("base")), S.Contains(Base + (bEquipped ? TEXT("-") : TEXT("+"))));
			}
			++States;
		}
		for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { if (ItemIds.Contains(R)) Char->GetEquipment()->TryUnequip(Char->GetInventory(), GRegionSlots[R]); }
	}
	TestEqual(TEXT("576 estados logicos (18 x 32)"), States, 576);
	for (TPair<int32, FGuid>& Pair : ItemIds) { Char->GetInventory()->TryRemove(Pair.Value, 1); }
	EndWorldModular(World);
	AoaModularBody::SetModularVisualEnabled(bPrevEnabled);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaModularLastValidTest, "AgeOfAether.ModularBody.LastValidSetAndMissingPromotion",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaModularLastValidTest::RunTest(const FString&)
{
	// Missing/invalid promotion data and delayed final resources must preserve the last valid modular set of the
	// same character/family (never a forbidden intermediate, never legacy body under the modules).
	const bool bPrevEnabled = AoaModularBody::IsModularVisualEnabled();
	AoaModularBody::SetModularVisualEnabled(true);
	AoaModularBody::SetSimulatedMissingSetForTest(FString());
	UWorld* World = MakeWorldModular(TEXT("AgeOfAetherModularLastValid"));
	AAoaCharacter* Char = World ? World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator) : nullptr;
	if (!TestNotNull(TEXT("mundo criado"), World) || !TestNotNull(TEXT("ator criado"), Char))
	{
		EndWorldModular(World);
		AoaModularBody::SetModularVisualEnabled(bPrevEnabled);
		return false;
	}
	auto CountPoseables = [Char]()
	{
		TArray<UActorComponent*> Comps;
		Char->GetComponents(Comps);
		int32 Count = 0;
		for (UActorComponent* C : Comps) { if (Cast<UPoseableMeshComponent>(C)) { ++Count; } }
		return Count;
	};
	// Valid BK_01 -> BK_02 baseline with exactly 5 poseable followers.
	Char->ApplyConfirmedClassIdentity(1, 0);
	Char->SetConfirmedClassTier(1);
	TestEqual(TEXT("BK_02 baseline"), Char->GetResolvedModularSetId(), FString(TEXT("BK_02")));
	TestEqual(TEXT("5 poseables baseline"), CountPoseables(), 5);
	// Confirm final BK_03 but simulate its resources missing (delayed): keep BK_02 as last valid set.
	AoaModularBody::SetSimulatedMissingSetForTest(TEXT("BK_03"));
	Char->SetConfirmedClassTier(2);
	TestEqual(TEXT("tier final confirmado mantido"), Char->GetConfirmedClassTier(), 2);
	{
		const FString Kept = Char->GetModularVisualSummary();
		TestTrue(TEXT("mantem BK_02 ativo durante ausencia do BK_03"), Kept.Contains(TEXT("active=1")) && Kept.Contains(TEXT("set=BK_02")));
		TestTrue(TEXT("mantem Idle do ultimo conjunto valido"), Kept.Contains(TEXT("idle=AN_PH_BK_02_Idle")));
		for (int32 R = 0; R < AoaModularBody::RegionCount; ++R) { TestTrue(FString::Printf(TEXT("peca BK_02 %s preservada"), GRegionNames[R]), Kept.Contains(FString::Printf(TEXT("%s=SK_PH_BK_02_%s+"), GRegionNames[R], GRegionNames[R]))); }
		TestEqual(TEXT("sem componentes duplicados apos falha"), CountPoseables(), 5);
	}
	// Repeating the same confirmed event is idempotent and never downgrades or duplicates components.
	for (int32 N = 0; N < 3; ++N) { Char->SetConfirmedClassTier(2); }
	TestTrue(TEXT("evento repetido mantem BK_02 valido"), Char->GetModularVisualSummary().Contains(TEXT("set=BK_02")) && Char->GetModularVisualSummary().Contains(TEXT("active=1")));
	TestEqual(TEXT("5 poseables apos eventos repetidos"), CountPoseables(), 5);
	// Invalid/missing promotion value is rejected and keeps the last confirmed identity/set.
	TestNull(TEXT("Resolve rejeita promocao ausente (-1)"), AoaModularBody::Resolve(1, -1));
	Char->ApplyConfirmedClassIdentity(1, -1);
	TestEqual(TEXT("identidade com promocao ausente mantem tier confirmado 2"), Char->GetConfirmedClassTier(), 2);
	TestTrue(TEXT("identidade com promocao ausente mantem BK_02 exibido"), Char->GetModularVisualSummary().Contains(TEXT("set=BK_02")) && Char->GetModularVisualSummary().Contains(TEXT("active=1")));
	Char->SetConfirmedClassTier(-5);
	TestEqual(TEXT("tier ausente/negativo ignorado mantem tier 2"), Char->GetConfirmedClassTier(), 2);
	TestTrue(TEXT("set valido permanece apos valor ausente"), Char->GetModularVisualSummary().Contains(TEXT("set=BK_02")));
	// Different family must never inherit the previous family's last valid body.
	Char->ApplyConfirmedClassIdentity(5, 0); // SUMMONER_01
	TestEqual(TEXT("troca de familia aplica SUMMONER_01"), Char->GetResolvedModularSetId(), FString(TEXT("SUMMONER_01")));
	TestTrue(TEXT("SUMMONER_01 ativo"), Char->GetModularVisualSummary().Contains(TEXT("set=SUMMONER_01")) && Char->GetModularVisualSummary().Contains(TEXT("active=1")));
	TestEqual(TEXT("5 poseables apos troca de familia"), CountPoseables(), 5);
	// First activation with missing resource (no last valid): safe fallback, no forbidden/other-family body.
	AoaModularBody::SetSimulatedMissingSetForTest(TEXT("SUMMONER_02"));
	Char->SetConfirmedClassTier(1);
	{
		const FString Kept = Char->GetModularVisualSummary();
		TestTrue(TEXT("sem conjunto valido anterior mantem SUMMONER_01"), Kept.Contains(TEXT("active=1")) && Kept.Contains(TEXT("set=SUMMONER_01")) && Kept.Contains(TEXT("idle=AN_PH_SUMMONER_01_Idle")));
	}
	// Clear simulation: next refresh moves to the confirmed SUMMONER_02 without duplicate components.
	AoaModularBody::SetSimulatedMissingSetForTest(FString());
	Char->SetConfirmedClassTier(1);
	{
		const FString NewSet = Char->GetModularVisualSummary();
		TestTrue(TEXT("SUMMONER_02 aplicado apos recurso disponivel"), NewSet.Contains(TEXT("active=1")) && NewSet.Contains(TEXT("set=SUMMONER_02")) && NewSet.Contains(TEXT("idle=AN_PH_SUMMONER_02_Idle")));
		TestEqual(TEXT("5 poseables apos atualizacao final"), CountPoseables(), 5);
	}
	// Return to BK and clear simulation: final BK_03 loads normally.
	AoaModularBody::SetSimulatedMissingSetForTest(FString());
	Char->ApplyConfirmedClassIdentity(1, 2);
	TestTrue(TEXT("BK_03 carrega quando recurso disponivel"), Char->GetModularVisualSummary().Contains(TEXT("set=BK_03")) && Char->GetModularVisualSummary().Contains(TEXT("idle=AN_PH_BK_03_Idle")));
	TestEqual(TEXT("5 poseables final"), CountPoseables(), 5);
	// No synchronous repeated load / accumulation across repeated set swaps.
	for (int32 N = 0; N < 8; ++N)
	{
		Char->ApplyConfirmedClassIdentity(1, N % 2);
		Char->ApplyConfirmedClassIdentity(5, N % 2);
	}
	TestEqual(TEXT("sem acumulo de poseables apos 16 trocas"), CountPoseables(), 5);
	AoaModularBody::SetSimulatedMissingSetForTest(FString());
	EndWorldModular(World);
	AoaModularBody::SetModularVisualEnabled(bPrevEnabled);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
