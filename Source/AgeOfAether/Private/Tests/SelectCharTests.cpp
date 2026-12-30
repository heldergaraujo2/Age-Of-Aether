#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"
#include "SelectChar/AoaSelectCharRules.h"
#include "SelectChar/AoaSelectCharTypes.h"
#include "SelectChar/AoaSelectCharFlowSubsystem.h"
#include "AstrariumStage.h"
#include "Engine/GameInstance.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace
{
	FAoaSelectCharItemData MakeItem(int32 Row, int32 ItemId, const TCHAR* DefId, int32 Level = 0)
	{
		FAoaSelectCharItemData It;
		It.Row = Row; It.ItemId = ItemId; It.DefinitionId = DefId; It.Name = DefId;
		It.Enhancement.UpgradeLevel = Level;
		return It;
	}

	FAoaSelectCharRosterEntry MakeEntry(int32 Slot, const TCHAR* Name, int32 Class = 1, int32 Level = 1, int32 Map = 0)
	{
		FAoaSelectCharRosterEntry E;
		E.Slot = Slot; E.Name = Name; E.Class = Class; E.Level = Level; E.Map = Map;
		return E;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaSelectCharEquipmentProfileTest, "AgeOfAether.SelectChar.EquipmentProfile",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAoaSelectCharEquipmentProfileTest::RunTest(const FString& Parameters)
{
	// ---- empty hands, confirmed empty equipment (no error, unarmed salute, cannot fly)
	{
		const FAoaSelectCharPresentationProfile P = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, {});
		TestFalse(TEXT("empty no resolution error"), P.bResolutionError);
		TestEqual(TEXT("unarmed hands"), static_cast<int32>(P.Hands), static_cast<int32>(EAoaSelectCharHands::Unarmed));
		TestEqual(TEXT("unarmed showcase is salute"), P.ShowcaseClip, FString(TEXT("PlayerHero_Act218")));
		TestFalse(TEXT("unarmed no shield"), P.bHasShield);
		TestFalse(TEXT("unarmed no wings"), P.bHasWings);
		TestFalse(TEXT("unarmed cannot fly"), P.bCanFly);
		TestEqual(TEXT("unarmed no hand visuals"), P.RightItem.bPresent ? 1 : 0, 0);
	}
	// ---- weapon only right hand
	{
		TArray<FAoaSelectCharItemData> Items = { MakeItem(0, 0, TEXT("mu.0")) };
		const FAoaSelectCharPresentationProfile P = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, Items);
		TestFalse(TEXT("right no error"), P.bResolutionError);
		TestEqual(TEXT("right hands"), static_cast<int32>(P.Hands), static_cast<int32>(EAoaSelectCharHands::RightHandWeapon));
		TestTrue(TEXT("right weapon visible"), P.RightItem.bPresent && P.RightItem.bWeapon);
		TestFalse(TEXT("right left empty"), P.LeftItem.bPresent);
		TestEqual(TEXT("right showcase clip"), P.ShowcaseClip, FString(TEXT("PlayerHero_Act02")));
	}
	// ---- weapon only left hand
	{
		TArray<FAoaSelectCharItemData> Items = { MakeItem(1, 0, TEXT("mu.0")) };
		const FAoaSelectCharPresentationProfile P = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, Items);
		TestEqual(TEXT("left hands"), static_cast<int32>(P.Hands), static_cast<int32>(EAoaSelectCharHands::LeftHandWeapon));
		TestTrue(TEXT("left weapon visible"), P.LeftItem.bPresent && P.LeftItem.bWeapon);
		TestFalse(TEXT("left right empty"), P.RightItem.bPresent);
		TestEqual(TEXT("left showcase clip"), P.ShowcaseClip, FString(TEXT("PlayerHero_Act08")));
	}
	// ---- two different weapons and two equal weapons (both instances remain real)
	{
		TArray<FAoaSelectCharItemData> Different = { MakeItem(0, 0, TEXT("mu.0")), MakeItem(1, 1, TEXT("mu.1")) };
		const FAoaSelectCharPresentationProfile P = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, Different);
		TestEqual(TEXT("dual different hands"), static_cast<int32>(P.Hands), static_cast<int32>(EAoaSelectCharHands::DualWeapons));
		TestEqual(TEXT("dual weapon count"), P.WeaponCount, 2);
		TestTrue(TEXT("dual right present"), P.RightItem.bPresent);
		TestTrue(TEXT("dual left present"), P.LeftItem.bPresent);
		TestNotEqual(TEXT("dual different definitions"), P.RightItem.DefinitionId, P.LeftItem.DefinitionId);
		TestEqual(TEXT("dual showcase primary"), P.ShowcaseClip, FString(TEXT("PlayerHero_Act02")));
		TestEqual(TEXT("dual showcase secondary"), P.ShowcaseSecondaryClip, FString(TEXT("PlayerHero_Act08")));
		TArray<FAoaSelectCharItemData> Equal = { MakeItem(0, 0, TEXT("mu.0")), MakeItem(1, 0, TEXT("mu.0")) };
		const FAoaSelectCharPresentationProfile Same = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, Equal);
		TestEqual(TEXT("dual equal hands"), static_cast<int32>(Same.Hands), static_cast<int32>(EAoaSelectCharHands::DualWeapons));
		TestEqual(TEXT("dual equal count"), Same.WeaponCount, 2);
		TestEqual(TEXT("dual equal definitions"), Same.RightItem.DefinitionId, Same.LeftItem.DefinitionId);
	}
	// ---- shield only, then weapon + shield
	{
		const FAoaSelectCharItemData Shield = MakeItem(1, 61032, TEXT("aoa.escudo.aco")); // built-in synthetic Mu id
		const FAoaSelectCharPresentationProfile OnlyShield = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, { Shield });
		TestEqual(TEXT("shield only hands"), static_cast<int32>(OnlyShield.Hands), static_cast<int32>(EAoaSelectCharHands::ShieldOnly));
		TestTrue(TEXT("shield only left shield"), OnlyShield.LeftItem.bPresent && OnlyShield.LeftItem.bShield);
		TestFalse(TEXT("shield only no right weapon"), OnlyShield.RightItem.bPresent);
		TestEqual(TEXT("shield only salute with free hand"), OnlyShield.ShowcaseClip, FString(TEXT("PlayerHero_Act218")));
		const FAoaSelectCharItemData Sword = MakeItem(0, 61031, TEXT("aoa.espada.aco"));
		const FAoaSelectCharPresentationProfile WithShield = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, { Sword, Shield });
		TestEqual(TEXT("weapon+shield hands"), static_cast<int32>(WithShield.Hands), static_cast<int32>(EAoaSelectCharHands::WeaponAndShield));
		TestTrue(TEXT("weapon+shield right weapon"), WithShield.RightItem.bPresent && WithShield.RightItem.bWeapon);
		TestTrue(TEXT("weapon+shield left shield"), WithShield.LeftItem.bPresent && WithShield.LeftItem.bShield);
		TestEqual(TEXT("weapon+shield no invented sword"), WithShield.WeaponCount, 1);
	}
	// ---- two-handed weapon (Dragon Lance = spear section 3) -> single piece, two-handed gesture
	{
		const FAoaSelectCharItemData Lance = MakeItem(0, 1538, TEXT("mu.1538"));
		const FAoaSelectCharPresentationProfile P = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, { Lance });
		TestTrue(TEXT("twohanded flag"), P.bTwoHanded);
		TestEqual(TEXT("twohanded hands"), static_cast<int32>(P.Hands), static_cast<int32>(EAoaSelectCharHands::TwoHanded));
		TestEqual(TEXT("twohanded single weapon"), P.WeaponCount, 1);
		TestEqual(TEXT("twohanded spear gesture"), P.ShowcaseClip, FString(TEXT("PlayerHero_Act046")));
		TestEqual(TEXT("twohanded ground run"), P.DepartGroundClip, FString(TEXT("PlayerHero_Act13")));
	}
	// ---- wings: normal Wing02 and Dragon wings, with and without weapon (salute preserved + opens wings)
	{
		const FAoaSelectCharItemData Wing = MakeItem(7, 61016, TEXT("aoa.set102.asas"));
		const FAoaSelectCharPresentationProfile UnarmedWinged = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, { Wing });
		TestTrue(TEXT("normal wing present"), UnarmedWinged.bHasWings);
		TestFalse(TEXT("normal wing not dragon"), UnarmedWinged.bDragonWings);
		TestTrue(TEXT("normal wing can fly"), UnarmedWinged.bCanFly);
		TestEqual(TEXT("winged unarmed still salutes"), UnarmedWinged.ShowcaseClip, FString(TEXT("PlayerHero_Act218")));
		const FAoaSelectCharItemData DragonWings = MakeItem(7, 61006, TEXT("aoa.dragon.asas"));
		const FAoaSelectCharPresentationProfile DragonWinged = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, { DragonWings, MakeItem(0, 61031, TEXT("aoa.espada.aco")) });
		TestTrue(TEXT("dragon wings present"), DragonWinged.bHasWings && DragonWinged.bDragonWings);
		TestTrue(TEXT("dragon wings can fly"), DragonWinged.bCanFly);
		TestEqual(TEXT("dragon wing mesh path"), DragonWinged.RightItem.MeshPath, FString(TEXT("/Game/AgeOfAether/Equipment/Sword01/Sword01.Sword01")));
	}
	// ---- Dragon armor set + dragon wings: approved Idle only for show, original locomotion for depart
	{
		TArray<FAoaSelectCharItemData> Items = {
			MakeItem(0, 61031, TEXT("aoa.espada.aco")),
			MakeItem(2, 61001, TEXT("aoa.dragon.elmo")), MakeItem(3, 61002, TEXT("aoa.dragon.peitoral")),
			MakeItem(4, 61003, TEXT("aoa.dragon.calca")), MakeItem(5, 61004, TEXT("aoa.dragon.luvas")),
			MakeItem(6, 61005, TEXT("aoa.dragon.botas")), MakeItem(7, 61006, TEXT("aoa.dragon.asas"))
		};
		const FAoaSelectCharPresentationProfile P = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, Items);
		TestFalse(TEXT("dragon set no error"), P.bResolutionError);
		TestTrue(TEXT("dragon any armor"), P.bHasAnyDragonArmor);
		TestTrue(TEXT("dragon helm"), P.bDragonHelm); TestTrue(TEXT("dragon armor"), P.bDragonArmor); TestTrue(TEXT("dragon pants"), P.bDragonPants);
		TestTrue(TEXT("dragon gloves"), P.bDragonGloves); TestTrue(TEXT("dragon boots"), P.bDragonBoots); TestTrue(TEXT("dragon wings"), P.bDragonWings);
		TestEqual(TEXT("dragon showcase stays approved idle"), P.ShowcaseClip, P.IdleClip);
		TestTrue(TEXT("dragon can fly with wings"), P.bCanFly);
		// With the one-handed sword the native ground locomotion is RunSword (curated raw 26); the Dragon
		// skeleton always plays the original Age of Aether Run retargeted (AN_Dragon_RunOriginal) for both.
		TestEqual(TEXT("dragon depart ground uses original run retargeted"), P.DepartGroundClip, FString(TEXT("PlayerHero_Act06")));
	}
	// ---- missing item definition: signaled, never substituted by an invented/default item
	{
		const FAoaSelectCharItemData Missing = MakeItem(0, 65533, TEXT("aoa.nao.existe"));
		const FAoaSelectCharPresentationProfile P = AoaSelectCharRules::ResolvePresentationProfileFromItems(1, { Missing });
		TestTrue(TEXT("missing definition flagged"), P.bResolutionError);
		TestTrue(TEXT("missing definition detail"), P.ResolutionError.Contains(TEXT("definicao ausente")));
		TestFalse(TEXT("missing definition does not equip a substitute hand item"), P.RightItem.bPresent);
		TestEqual(TEXT("missing definition keeps neutral pose"), static_cast<int32>(P.Hands), static_cast<int32>(EAoaSelectCharHands::Unarmed));
	}
	// ---- synthetic Mu ids of built-in definitions are unique and resolvable through the real catalog
	{
		const FAoaItemDefinition* DragonArmor = FAoaItemRegistry::Find(TEXT("aoa.dragon.peitoral"));
		const FAoaItemDefinition* DragonWings = FAoaItemRegistry::Find(TEXT("aoa.dragon.asas"));
		TestTrue(TEXT("dragon armor exists"), DragonArmor != nullptr);
		TestTrue(TEXT("dragon wings exists"), DragonWings != nullptr);
		if (DragonArmor && DragonWings)
		{
			TestTrue(TEXT("dragon armor synthetic id range"), DragonArmor->MuItemId >= 61000 && DragonArmor->MuItemId < 62000);
			TestTrue(TEXT("dragon wings synthetic id range"), DragonWings->MuItemId >= 61000 && DragonWings->MuItemId < 62000);
			TestTrue(TEXT("FindByMuId resolves dragon armor"), FAoaItemRegistry::FindByMuId(DragonArmor->MuItemId) == DragonArmor);
			TestTrue(TEXT("FindByMuId resolves dragon wings"), FAoaItemRegistry::FindByMuId(DragonWings->MuItemId) == DragonWings);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaSelectCharRosterTest, "AgeOfAether.SelectChar.RosterMapping",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAoaSelectCharRosterTest::RunTest(const FString& Parameters)
{
	// ---- CharacterId reversible mapping (0-based native server slot)
	for (int32 Slot = 0; Slot <= 7; ++Slot)
	{
		const FString Id = AoaSelectCharRules::MakeCharacterId(Slot);
		int32 Parsed = -1;
		TestTrue(TEXT("parse valid id"), AoaSelectCharRules::ParseCharacterId(Id, Parsed));
		TestEqual(TEXT("roundtrip slot"), Parsed, Slot);
	}
	int32 Bad = 0;
	TestFalse(TEXT("parse invalid id"), AoaSelectCharRules::ParseCharacterId(TEXT("slot:-1"), Bad));
	TestFalse(TEXT("parse invalid id letters"), AoaSelectCharRules::ParseCharacterId(TEXT("slot:x"), Bad));
	TestFalse(TEXT("parse invalid id range"), AoaSelectCharRules::ParseCharacterId(TEXT("slot:8"), Bad));

	// ---- empty account is valid, page 1, zero occupied seats
	{
		const FAoaSelectCharRosterValidation V = AoaSelectCharRules::ValidateRoster({}, {}, 0, 8, 5);
		TestTrue(TEXT("empty roster valid"), V.bValid);
		TestEqual(TEXT("empty page count"), V.PageCount, 1);
		const TArray<FAoaSelectCharSeatSlot> Seats = AoaSelectCharRules::BuildSeatSlots({}, 0, 5);
		TestEqual(TEXT("empty 5 seats"), Seats.Num(), 5);
		for (const FAoaSelectCharSeatSlot& S : Seats) { TestTrue(TEXT("empty seat has no id"), S.CharacterId.IsEmpty()); TestEqual(TEXT("empty seat source -1"), S.SourceSlot, -1); }
	}
	// ---- validation rejects duplicates / out of range / count mismatch / empty names
	{
		TArray<FAoaSelectCharRosterEntry> DupSlot = { MakeEntry(0, TEXT("A")), MakeEntry(0, TEXT("B")) };
		TestFalse(TEXT("dup slot invalid"), AoaSelectCharRules::ValidateRoster(DupSlot, {}, 0).bValid);
		TArray<FAoaSelectCharRosterEntry> OutRange = { MakeEntry(8, TEXT("A")) };
		TestFalse(TEXT("out of range invalid"), AoaSelectCharRules::ValidateRoster(OutRange, {}, 0).bValid);
		TArray<FAoaSelectCharRosterEntry> DupName = { MakeEntry(0, TEXT("Same")), MakeEntry(1, TEXT("same")) };
		TestFalse(TEXT("dup name invalid"), AoaSelectCharRules::ValidateRoster(DupName, {}, 0).bValid);
		TArray<FAoaSelectCharRosterEntry> NoName = { MakeEntry(0, TEXT("")) };
		TestFalse(TEXT("empty name invalid"), AoaSelectCharRules::ValidateRoster(NoName, {}, 0).bValid);
		TArray<FAoaSelectCharRosterEntry> TooMany;
		for (int32 I = 0; I < 9; ++I) { TooMany.Add(MakeEntry(I % 8, *FString::Printf(TEXT("C%d"), I))); }
		TestFalse(TEXT("too many invalid"), AoaSelectCharRules::ValidateRoster(TooMany, {}, 0, 8, 5).bValid);
		FAoaSelectCharPreviewData P1; P1.Slot = 0; FAoaSelectCharPreviewData P2; P2.Slot = 0;
		TestFalse(TEXT("dup preview slot invalid"), AoaSelectCharRules::ValidateRoster({ MakeEntry(0, TEXT("A")) }, { P1, P2 }, 0).bValid);
	}
	// ---- five slots preserve visual holes: only I, III and V occupied => II and IV free, V selects exact ID
	{
		TArray<FAoaSelectCharRosterEntry> Three = { MakeEntry(0, TEXT("Um"), 1, 10), MakeEntry(2, TEXT("Tres"), 0, 20), MakeEntry(4, TEXT("Cinco"), 2, 30) };
		const FAoaSelectCharRosterValidation V = AoaSelectCharRules::ValidateRoster(Three, {}, 0, 8, 5);
		TestTrue(TEXT("three valid"), V.bValid);
		TestEqual(TEXT("three one page"), V.PageCount, 1);
		const TArray<FAoaSelectCharSeatSlot> Seats = AoaSelectCharRules::BuildSeatSlots(Three, 0, 5);
		TestEqual(TEXT("seat0 occupied"), Seats[0].SourceSlot, 0);
		TestEqual(TEXT("seat1 free"), Seats[1].SourceSlot, -1);
		TestEqual(TEXT("seat2 occupied"), Seats[2].SourceSlot, 2);
		TestEqual(TEXT("seat3 free"), Seats[3].SourceSlot, -1);
		TestEqual(TEXT("seat4 occupied"), Seats[4].SourceSlot, 4);
		TestEqual(TEXT("seat4 id is native slot 4"), Seats[4].CharacterId, FString(TEXT("slot:4")));
		TestEqual(TEXT("seat2 id is native slot 2"), Seats[2].CharacterId, FString(TEXT("slot:2")));
	}
	// ---- legacy account with more than five characters is paginated (max five per page) without losing IDs
	{
		TArray<FAoaSelectCharRosterEntry> Six;
		for (int32 I = 0; I < 6; ++I) { Six.Add(MakeEntry(I, *FString::Printf(TEXT("H%d"), I))); }
		const FAoaSelectCharRosterValidation V = AoaSelectCharRules::ValidateRoster(Six, {}, 0, 8, 5);
		TestTrue(TEXT("six valid"), V.bValid);
		TestEqual(TEXT("six pages"), V.PageCount, 2);
		const TArray<FAoaSelectCharSeatSlot> Page0 = AoaSelectCharRules::BuildSeatSlots(Six, 0, 5);
		const TArray<FAoaSelectCharSeatSlot> Page1 = AoaSelectCharRules::BuildSeatSlots(Six, 1, 5);
		TestEqual(TEXT("page0 first id"), Page0[0].CharacterId, FString(TEXT("slot:0")));
		TestEqual(TEXT("page0 fifth id"), Page0[4].CharacterId, FString(TEXT("slot:4")));
		TestEqual(TEXT("page1 first id"), Page1[0].CharacterId, FString(TEXT("slot:5")));
		TestTrue(TEXT("page1 rest free"), Page1[1].CharacterId.IsEmpty() && Page1[4].CharacterId.IsEmpty());
	}
	// ---- missing preview record is "not loaded", never "unarmed confirmed"
	{
		FAoaSelectCharPreviewData Out;
		TestFalse(TEXT("missing preview is not found"), AoaSelectCharRules::FindPreviewForSlot({}, 0, Out));
		FAoaSelectCharPreviewData Empty; Empty.Slot = 0;
		TestTrue(TEXT("empty equipment preview still exists"), AoaSelectCharRules::FindPreviewForSlot({ Empty }, 0, Out));
		TestEqual(TEXT("confirmed empty preview has zero items"), Out.Items.Num(), 0);
	}
	// ---- configured visual revision changes when equipment changes (affected seat updates only)
	{
		FAoaSelectCharPreviewData A; A.Slot = 0; A.Name = TEXT("A"); A.Class = 1; A.Level = 1; A.Map = 0;
		FAoaSelectCharPreviewData B = A;
		TestEqual(TEXT("same data same revision"), A.ComputeVisualRevision(), B.ComputeVisualRevision());
		B.Items.Add(MakeItem(0, 0, TEXT("mu.0")));
		TestNotEqual(TEXT("equipment change changes revision"), A.ComputeVisualRevision(), B.ComputeVisualRevision());
	}
	// ---- production plugin defaults: no demonstration fallback enabled
	{
		const AAstrariumStage* CDO = GetDefault<AAstrariumStage>();
		TestTrue(TEXT("stage CDO exists"), CDO != nullptr);
		if (CDO)
		{
			TestFalse(TEXT("UseDemoWhenEmpty default false"), CDO->UseDemoWhenEmpty);
			TestFalse(TEXT("EnableInputPolling default false"), CDO->EnableInputPolling);
			TestFalse(TEXT("ShowOverlay default false"), CDO->ShowOverlay);
			TestFalse(TEXT("DemoMode always false"), CDO->DemoMode());
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaSelectCharFlowTest, "AgeOfAether.SelectChar.FlowAuthorization",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FAoaSelectCharFlowTest::RunTest(const FString& Parameters)
{
	UGameInstance* GI = NewObject<UGameInstance>(GetTransientPackage());
	UAoaSelectCharFlowSubsystem* Flow = GI ? NewObject<UAoaSelectCharFlowSubsystem>(GI) : nullptr;
	TestTrue(TEXT("flow created"), Flow != nullptr);
	if (!Flow) { return false; }
	Flow->BeginAccountSession(TEXT("teste"), TEXT("teste"));
	const int32 Gen1 = Flow->GetGeneration();
	TestTrue(TEXT("has session"), Flow->HasAccountSession());
	TestEqual(TEXT("initial phase loading"), static_cast<int32>(Flow->GetFlowPhase()), static_cast<int32>(EAoaSelectCharFlowPhase::LoadingList));

	// preview projection cache: confirmed empty != absent
	FAoaSelectCharPreviewData Prev; Prev.Slot = 0; Prev.Name = TEXT("Aventureiro"); Prev.Class = 1; Prev.Level = 1;
	Flow->SetPreviewDataById(TEXT("slot:0"), Prev);
	FAoaSelectCharPreviewData OutPrev;
	TestTrue(TEXT("preview found after set"), Flow->GetPreviewDataById(TEXT("slot:0"), OutPrev));
	TestTrue(TEXT("confirmed empty preview has no items"), OutPrev.Items.Num() == 0);
	TestFalse(TEXT("missing preview id is absent"), Flow->GetPreviewDataById(TEXT("slot:1"), OutPrev));

	// entry authorization requires server authorization AND visual cover, consumed once
	const int32 Req1 = Flow->NextRequestId();
	Flow->BeginAuthorization(Gen1, Req1, 0, TEXT("Aventureiro"), TEXT("slot:0"));
	FAoaSelectCharEntryTicket Ticket;
	TestFalse(TEXT("cannot consume before auth"), Flow->TryConsumeAuthorizedEntry(Gen1, Req1, Ticket));
	TestTrue(TEXT("authorize current request"), Flow->AuthorizeEntry(Gen1, Req1));
	TestFalse(TEXT("cannot consume before visual cover"), Flow->TryConsumeAuthorizedEntry(Gen1, Req1, Ticket));
	TestTrue(TEXT("mark cover"), Flow->MarkVisualCoverComplete(Gen1, Req1));
	TestTrue(TEXT("consume once"), Flow->TryConsumeAuthorizedEntry(Gen1, Req1, Ticket));
	TestEqual(TEXT("ticket slot"), Ticket.Slot, 0);
	TestEqual(TEXT("ticket name"), Ticket.Name, FString(TEXT("Aventureiro")));
	TestEqual(TEXT("ticket id"), Ticket.CharacterId, FString(TEXT("slot:0")));
	TestFalse(TEXT("cannot consume twice"), Flow->TryConsumeAuthorizedEntry(Gen1, Req1, Ticket));

	// world entry ticket consumed once
	Flow->MarkWorldEntryPending(Ticket);
	FAoaSelectCharEntryTicket WorldTicket;
	TestTrue(TEXT("world pending true"), Flow->HasWorldEntryPending());
	TestTrue(TEXT("consume world ticket once"), Flow->ConsumeWorldEntryPending(WorldTicket));
	TestEqual(TEXT("world ticket slot/name preserved"), WorldTicket.Slot, 0);
	TestFalse(TEXT("world ticket consumed only once"), Flow->ConsumeWorldEntryPending(WorldTicket));
	TestFalse(TEXT("world pending cleared"), Flow->HasWorldEntryPending());

	// rejection blocks authorization/consumption and can be retried with a new request
	const int32 Req2 = Flow->NextRequestId();
	Flow->BeginAuthorization(Gen1, Req2, 0, TEXT("Aventureiro"), TEXT("slot:0"));
	Flow->RejectEntry(Gen1, Req2, 1);
	TestTrue(TEXT("entry marked rejected"), Flow->IsEntryRejected());
	TestFalse(TEXT("rejected cannot be authorized"), Flow->AuthorizeEntry(Gen1, Req2));
	TestFalse(TEXT("rejected cannot consume"), Flow->MarkVisualCoverComplete(Gen1, Req2));
	Flow->CancelAuthorization(Gen1, Req2);
	const int32 Req3 = Flow->NextRequestId();
	Flow->BeginAuthorization(Gen1, Req3, 0, TEXT("Aventureiro"), TEXT("slot:0"));
	TestTrue(TEXT("retry authorize"), Flow->AuthorizeEntry(Gen1, Req3));
	TestTrue(TEXT("retry cover"), Flow->MarkVisualCoverComplete(Gen1, Req3));
	TestTrue(TEXT("retry consume"), Flow->TryConsumeAuthorizedEntry(Gen1, Req3, Ticket));

	// stale generation/callback is ignored (late response after account switch)
	const int32 ReqStale = Flow->NextRequestId();
	Flow->BeginAuthorization(Gen1, ReqStale, 0, TEXT("Aventureiro"), TEXT("slot:0"));
	Flow->BeginAccountSession(TEXT("hellder"), TEXT("hellder"));
	const int32 Gen2 = Flow->GetGeneration();
	TestNotEqual(TEXT("account switch increments generation"), Gen2, Gen1);
	TestFalse(TEXT("stale authorize ignored"), Flow->AuthorizeEntry(Gen1, ReqStale));
	TestFalse(TEXT("stale consume ignored"), Flow->TryConsumeAuthorizedEntry(Gen1, ReqStale, Ticket));
	TestFalse(TEXT("preview cache cleared on account switch"), Flow->GetPreviewDataById(TEXT("slot:0"), OutPrev));
	TestFalse(TEXT("stale current-generation check"), Flow->IsCurrentGeneration(Gen1));

	// account clearing on logout
	Flow->ClearSession();
	TestFalse(TEXT("session cleared"), Flow->HasAccountSession());
	TestTrue(TEXT("clear increments generation"), Flow->GetGeneration() > Gen2);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
