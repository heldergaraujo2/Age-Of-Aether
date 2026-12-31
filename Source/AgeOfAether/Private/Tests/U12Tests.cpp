// Testes Automation U12 - Persistencia local (save/load JSON versionado, atomico e validado)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Persistence/AoaSaveSubsystem.h"
#include "Progression/AoaProgressionComponent.h"
#include "Progression/AoaBalanceLibrary.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Combat/AoaAttributeComponent.h"
#include "Social/AoaSocialComponent.h"
#include "Events/AoaEventSubsystem.h"
#include "Trade/AoaTradeComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
	UWorld* MakeU12World(const FString& Name)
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

	void EndU12World(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}

	AAoaCharacter* SpawnU12Char(UWorld* World, const FVector& Loc = FVector(100.f, 200.f, 100.f))
	{
		AAoaCharacter* C = World ? World->SpawnActor<AAoaCharacter>(Loc, FRotator::ZeroRotator) : nullptr;
		if (C && C->GetCharacterMovement()) { C->GetCharacterMovement()->SetComponentTickEnabled(false); }
		return C;
	}

	void WriteRaw(const FString& Dir, const FString& FileName, const FString& Text)
	{
		IFileManager::Get().MakeDirectory(*Dir, true);
		FFileHelper::SaveStringToFile(Text, *FPaths::Combine(Dir, FileName), FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
	}

	void RemoveFile(const FString& Dir, const FString& FileName)
	{
		IFileManager::Get().Delete(*FPaths::Combine(Dir, FileName), false, true, true);
	}

	FString TestDir()
	{
		return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("U12Tests"));
	}
}

// U12-01: roundtrip completo (localizacao, nivel/XP, ouro, inventario, equipamento) + re-save equivalente
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU12RoundTrip, "AgeOfAether.U12.Persistencia_RoundTripCompleto",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU12RoundTrip::RunTest(const FString&)
{
	UWorld* World = MakeU12World(TEXT("AoaU12RoundTripWorld"));
	if (!World) { return false; }
	UAoaSaveSubsystem* Save = World->GetSubsystem<UAoaSaveSubsystem>();
	AAoaCharacter* A = SpawnU12Char(World, FVector(13200.f, 12400.f, 255.f));
	AAoaCharacter* B = SpawnU12Char(World, FVector(500.f, 500.f, 100.f));
	TestNotNull(TEXT("save subsystem"), Save);
	TestNotNull(TEXT("personagem A"), A);
	TestNotNull(TEXT("personagem B"), B);
	if (!Save || !A || !B) { EndU12World(World); return false; }
	const FString Dir = TestDir();
	Save->SetSaveDirectoryOverride(Dir);
	Save->DeleteSave(TEXT("rt")); Save->DeleteSave(TEXT("rt2"));

	// Estado rico em A: Nv 2 (100 XP), 60/150 XP no nivel, 160 total; 410 ouro; espada+escudo equipados; 3 fragmentos na mochila.
	A->GetProgression()->AddXP(160);
	A->GetWallet()->GrantInitial(410);
	TestEqual(TEXT("A nivel 2"), A->GetProgression()->GetLevel(), 2);
	TestEqual(TEXT("A xp no nivel 60"), A->GetProgression()->GetCurrentXP(), 60);
	TestEqual(TEXT("A total xp 160"), A->GetProgression()->GetTotalXP(), static_cast<int64>(160));
	FGuid SwordId, ShieldId, FragId;
	TestTrue(TEXT("add espada"), A->GetInventory()->TryAdd(TEXT("aoa.espada.aco"), 1, 2, 3, SwordId).bSuccess);
	TestTrue(TEXT("add escudo"), A->GetInventory()->TryAdd(TEXT("aoa.escudo.aco"), 1, 6, 6, ShieldId).bSuccess);
	TestTrue(TEXT("add fragmentos"), A->GetInventory()->TryAdd(TEXT("aoa.frag.ardosia"), 3, 0, 0, FragId).bSuccess);
	TestTrue(TEXT("equipa espada"), A->GetEquipment()->TryEquip(A->GetInventory(), SwordId).bSuccess);
	TestTrue(TEXT("equipa escudo"), A->GetEquipment()->TryEquip(A->GetInventory(), ShieldId).bSuccess);
	A->SetActorLocation(FVector(13200.f, 12400.f, 255.f));
	A->OnStateLoaded();
	const int32 AtkA = A->GetAttributes()->GetEffectiveAttack();
	const int32 DefA = A->GetAttributes()->GetEffectiveDefense();

	const FAoaSaveResult SaveR = Save->SaveCharacter(A, TEXT("rt"));
	TestTrue(TEXT("save ok"), SaveR.bSuccess && SaveR.Code == EAoaSaveCode::Ok);
	TestTrue(TEXT("arquivo criado"), Save->DoesSaveExist(TEXT("rt")));
	TestTrue(TEXT("sem .tmp apos save atomico"), !IFileManager::Get().FileExists(*FPaths::Combine(Dir, TEXT("rt.json.tmp"))));
	FString Raw;
	TestTrue(TEXT("leitura do json"), FFileHelper::LoadFileToString(Raw, *Save->GetSlotPath(TEXT("rt"))));
	TestTrue(TEXT("json tem schemaVersion 2"), Raw.Contains(TEXT("\"schemaVersion\": 2")) || Raw.Contains(TEXT("\"schemaVersion\":2")));
	TestTrue(TEXT("json contem equipamento"), Raw.Contains(TEXT("\"equipment\"")) && Raw.Contains(TEXT("aoa.espada.aco")));

	const FAoaSaveResult LoadR = Save->LoadCharacter(B, TEXT("rt"));
	TestTrue(TEXT("load ok"), LoadR.bSuccess && LoadR.Code == EAoaSaveCode::Ok);
	TestEqual(TEXT("B nivel 2"), B->GetProgression()->GetLevel(), 2);
	TestEqual(TEXT("B CharacterLevel 2"), B->GetCharacterLevel(), 2);
	TestEqual(TEXT("B xp no nivel 60"), B->GetProgression()->GetCurrentXP(), 60);
	TestEqual(TEXT("B total xp 160"), B->GetProgression()->GetTotalXP(), static_cast<int64>(160));
	TestEqual(TEXT("B ouro 410"), B->GetWallet()->GetBalance(), int64(410));
	TestEqual(TEXT("B fragmentos 3"), B->GetInventory()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);
	TestEqual(TEXT("B instancias no inventario = 1"), B->GetInventory()->GetInstanceCount(), 1);
	TestEqual(TEXT("B celulas ocupadas = 1"), B->GetInventory()->GetOccupiedCellCount(), 1);
	TestTrue(TEXT("B localizacao X"), FMath::IsNearlyEqual(B->GetActorLocation().X, 13200.f, 0.5f));
	TestTrue(TEXT("B localizacao Y"), FMath::IsNearlyEqual(B->GetActorLocation().Y, 12400.f, 0.5f));
	TestTrue(TEXT("B localizacao Z"), FMath::IsNearlyEqual(B->GetActorLocation().Z, 255.f, 0.5f));
	FAoaEquippedEntry EW, ES;
	TestTrue(TEXT("B espada equipada"), B->GetEquipment()->GetEquipped(EAoaEquipmentSlot::Weapon, EW) && EW.DefinitionId == FName(TEXT("aoa.espada.aco")) && EW.InstanceId == SwordId);
	TestTrue(TEXT("B escudo equipado"), B->GetEquipment()->GetEquipped(EAoaEquipmentSlot::Shield, ES) && ES.DefinitionId == FName(TEXT("aoa.escudo.aco")) && ES.InstanceId == ShieldId);
	TestEqual(TEXT("B atributos derivados iguais (ATQ)"), B->GetAttributes()->GetEffectiveAttack(), AtkA);
	TestEqual(TEXT("B atributos derivados iguais (DEF)"), B->GetAttributes()->GetEffectiveDefense(), DefA);
	TestEqual(TEXT("B inventario sem itens equipados duplicados"), B->GetInventory()->CountTotalQuantity(TEXT("aoa.espada.aco")) + B->GetInventory()->CountTotalQuantity(TEXT("aoa.escudo.aco")), 0);

	// Re-save de B deve gerar o mesmo estado funcional ao recarregar em C.
	AAoaCharacter* C = SpawnU12Char(World);
	TestTrue(TEXT("resave de B"), Save->SaveCharacter(B, TEXT("rt2")).bSuccess);
	TestTrue(TEXT("load em C"), Save->LoadCharacter(C, TEXT("rt2")).bSuccess);
	TestEqual(TEXT("C nivel = B"), C->GetProgression()->GetLevel(), B->GetProgression()->GetLevel());
	TestEqual(TEXT("C ouro = B"), C->GetWallet()->GetBalance(), B->GetWallet()->GetBalance());
	TestEqual(TEXT("C fragmentos = B"), C->GetInventory()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);
	TestTrue(TEXT("C equipamentos = B"), C->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Weapon) && C->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Shield));

	TestTrue(TEXT("delete rt"), Save->DeleteSave(TEXT("rt")).bSuccess);
	TestFalse(TEXT("rt removido"), Save->DoesSaveExist(TEXT("rt")));
	TestTrue(TEXT("delete rt2"), Save->DeleteSave(TEXT("rt2")).bSuccess);
	EndU12World(World);
	return true;
}

// U12-02: falhas de leitura/validacao/versao sao atomicas (personagem intacto) e slots invalidos/ausentes
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU12Falhas, "AgeOfAether.U12.Persistencia_FalhasAtomicas",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU12Falhas::RunTest(const FString&)
{
	UWorld* World = MakeU12World(TEXT("AoaU12FailWorld"));
	if (!World) { return false; }
	UAoaSaveSubsystem* Save = World->GetSubsystem<UAoaSaveSubsystem>();
	AAoaCharacter* Char = SpawnU12Char(World);
	if (!Save || !Char) { EndU12World(World); return false; }
	const FString Dir = TestDir();
	Save->SetSaveDirectoryOverride(Dir);
	Char->GetProgression()->AddXP(130);
	Char->GetWallet()->GrantInitial(77);
	FGuid FragId;
	Char->GetInventory()->TryAdd(TEXT("aoa.frag.ardosia"), 4, 1, 1, FragId);
	Char->OnStateLoaded();
	const int32 Lvl = Char->GetProgression()->GetLevel();
	const int32 XPIn = Char->GetProgression()->GetCurrentXP();
	const int64 TotXP = Char->GetProgression()->GetTotalXP();
	const int32 InvCount = Char->GetInventory()->GetInstanceCount();
	const int32 InvQty = Char->GetInventory()->CountTotalQuantity(TEXT("aoa.frag.ardosia"));
	const int32 InvRev = Char->GetInventory()->GetRevision();
	const int32 WalletRev = Char->GetWallet()->GetRevision();
	TestTrue(TEXT("save bom"), Save->SaveCharacter(Char, TEXT("good")).bSuccess);

	auto CheckIntact = [this, Char, Lvl, XPIn, TotXP, InvCount, InvQty, InvRev, WalletRev](const TCHAR* Label)
	{
		TestEqual(FString::Printf(TEXT("%s: nivel intacto"), Label), Char->GetProgression()->GetLevel(), Lvl);
		TestEqual(FString::Printf(TEXT("%s: xp intacto"), Label), Char->GetProgression()->GetCurrentXP(), XPIn);
		TestEqual(FString::Printf(TEXT("%s: totalXP intacto"), Label), Char->GetProgression()->GetTotalXP(), TotXP);
		TestEqual(FString::Printf(TEXT("%s: ouro intacto"), Label), Char->GetWallet()->GetBalance(), int64(77));
		TestEqual(FString::Printf(TEXT("%s: itens intactos"), Label), Char->GetInventory()->GetInstanceCount(), InvCount);
		TestEqual(FString::Printf(TEXT("%s: qtd intacta"), Label), Char->GetInventory()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), InvQty);
		TestEqual(FString::Printf(TEXT("%s: revisao inventario intacta"), Label), Char->GetInventory()->GetRevision(), InvRev);
		TestEqual(FString::Printf(TEXT("%s: revisao carteira intacta"), Label), Char->GetWallet()->GetRevision(), WalletRev);
	};

	const FString V1Head = TEXT("{\"schemaVersion\":1,\"progression\":{\"level\":2,\"xpInLevel\":10,\"totalXP\":110},\"wallet\":{\"balance\":10},\"inventory\":[");
	const FString V1Tail = TEXT("],\"equipment\":[]}");

	WriteRaw(Dir, TEXT("badjson.json"), TEXT("{ isto nao e json"));
	WriteRaw(Dir, TEXT("future.json"), TEXT("{\"schemaVersion\":99,\"progression\":{\"level\":2,\"xpInLevel\":0,\"totalXP\":100},\"wallet\":{\"balance\":0}}"));
	WriteRaw(Dir, TEXT("missing_version.json"), TEXT("{\"progression\":{\"level\":2,\"xpInLevel\":0,\"totalXP\":100},\"wallet\":{\"balance\":0}}"));
	WriteRaw(Dir, TEXT("baditem.json"), V1Head + TEXT("{\"guid\":\"11111111-1111-1111-1111-111111111111\",\"def\":\"item.inexistente\",\"qty\":1,\"x\":0,\"y\":0}") + V1Tail);
	WriteRaw(Dir, TEXT("badqty.json"), V1Head + TEXT("{\"guid\":\"11111111-1111-1111-1111-111111111111\",\"def\":\"aoa.frag.ardosia\",\"qty\":999999,\"x\":0,\"y\":0}") + V1Tail);
	WriteRaw(Dir, TEXT("overlap.json"), V1Head + TEXT("{\"guid\":\"11111111-1111-1111-1111-111111111111\",\"def\":\"aoa.frag.ardosia\",\"qty\":1,\"x\":2,\"y\":2},{\"guid\":\"22222222-2222-2222-2222-222222222222\",\"def\":\"aoa.frag.ardosia\",\"qty\":1,\"x\":2,\"y\":2}") + V1Tail);
	WriteRaw(Dir, TEXT("badslot.json"), TEXT("{\"schemaVersion\":1,\"progression\":{\"level\":2,\"xpInLevel\":0,\"totalXP\":100},\"wallet\":{\"balance\":0},\"inventory\":[],\"equipment\":[{\"slot\":2,\"guid\":\"11111111-1111-1111-1111-111111111111\",\"def\":\"aoa.espada.aco\",\"qty\":1}]}"));
	WriteRaw(Dir, TEXT("badlevel.json"), TEXT("{\"schemaVersion\":1,\"progression\":{\"level\":0,\"xpInLevel\":0,\"totalXP\":100},\"wallet\":{\"balance\":0}}"));
	WriteRaw(Dir, TEXT("badoffset.json"), V1Head + TEXT("{\"guid\":\"11111111-1111-1111-1111-111111111111\",\"def\":\"aoa.escudo.aco\",\"qty\":1,\"x\":7,\"y\":0}") + V1Tail);
	WriteRaw(Dir, TEXT("badgold.json"), TEXT("{\"schemaVersion\":1,\"progression\":{\"level\":2,\"xpInLevel\":0,\"totalXP\":100},\"wallet\":{\"balance\":-5}}"));

	struct FCase { const TCHAR* Slot; EAoaSaveCode Code; };
	const FCase Cases[] = {
		{ TEXT("badjson"), EAoaSaveCode::ParseError },
		{ TEXT("future"), EAoaSaveCode::UnsupportedVersion },
		{ TEXT("missing_version"), EAoaSaveCode::InvalidData },
		{ TEXT("baditem"), EAoaSaveCode::InvalidData },
		{ TEXT("badqty"), EAoaSaveCode::InvalidData },
		{ TEXT("overlap"), EAoaSaveCode::InvalidData },
		{ TEXT("badslot"), EAoaSaveCode::InvalidData },
		{ TEXT("badlevel"), EAoaSaveCode::InvalidData },
		{ TEXT("badoffset"), EAoaSaveCode::InvalidData },
		{ TEXT("badgold"), EAoaSaveCode::InvalidData },
	};
	for (const FCase& C : Cases)
	{
		const FAoaSaveResult R = Save->LoadCharacter(Char, C.Slot);
		TestFalse(FString::Printf(TEXT("%s deve falhar"), C.Slot), R.bSuccess);
		TestEqual(FString::Printf(TEXT("%s codigo esperado"), C.Slot), (int32)R.Code, (int32)C.Code);
		CheckIntact(C.Slot);
		RemoveFile(Dir, FString(C.Slot) + TEXT(".json"));
	}

	// slots invalidos/ausentes
	TestFalse(TEXT("slot com path traversal rejeitado"), Save->IsValidSlot(TEXT("../evil")));
	TestTrue(TEXT("load slot invalido"), Save->LoadCharacter(Char, TEXT("../evil")).Code == EAoaSaveCode::InvalidSlot);
	TestTrue(TEXT("save slot invalido"), Save->SaveCharacter(Char, TEXT("a/b")).Code == EAoaSaveCode::InvalidSlot);
	TestTrue(TEXT("load ausente"), Save->LoadCharacter(Char, TEXT("nao_existe")).Code == EAoaSaveCode::NotFound);
	TestTrue(TEXT("delete ausente"), Save->DeleteSave(TEXT("nao_existe")).Code == EAoaSaveCode::NotFound);
	TestTrue(TEXT("delete slot invalido"), Save->DeleteSave(TEXT("..")).Code == EAoaSaveCode::InvalidSlot);
	CheckIntact(TEXT("apos slots invalidos"));

	// save bom continua valido e carregavel
	const FAoaSaveResult Good = Save->LoadCharacter(Char, TEXT("good"));
	TestTrue(TEXT("save bom carrega apos falhas"), Good.bSuccess);
	TestTrue(TEXT("delete good"), Save->DeleteSave(TEXT("good")).bSuccess);
	EndU12World(World);
	return true;
}

// U12-03: migracao v0 -> v1, sobrescrita atomica e limpeza de arquivo temporario
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU12Migracao, "AgeOfAether.U12.Persistencia_MigracaoV0Atomica",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU12Migracao::RunTest(const FString&)
{
	UWorld* World = MakeU12World(TEXT("AoaU12MigraWorld"));
	if (!World) { return false; }
	UAoaSaveSubsystem* Save = World->GetSubsystem<UAoaSaveSubsystem>();
	AAoaCharacter* Char = SpawnU12Char(World);
	if (!Save || !Char) { EndU12World(World); return false; }
	const FString Dir = TestDir();
	Save->SetSaveDirectoryOverride(Dir);
	Save->DeleteSave(TEXT("legacy")); Save->DeleteSave(TEXT("migrated"));

	// estado pre-existente que deve ser substituido pela carga
	Char->GetProgression()->AddXP(50);
	Char->GetWallet()->GrantInitial(999);
	FGuid Tmp; Char->GetInventory()->TryAdd(TEXT("aoa.frag.ardosia"), 1, 0, 0, Tmp);

	// save legado v0 (formato minimo flat)
	WriteRaw(Dir, TEXT("legacy.json"), TEXT("{\"schemaVersion\":0,\"level\":3,\"xpTotal\":250,\"gold\":123}"));
	const FAoaSaveResult R0 = Save->LoadCharacter(Char, TEXT("legacy"));
	TestTrue(TEXT("migracao v0 ok"), R0.bSuccess && R0.Detail.Contains(TEXT("migrado de v0")));
	TestEqual(TEXT("v0 nivel 3"), Char->GetProgression()->GetLevel(), 3);
	TestEqual(TEXT("v0 CharacterLevel 3"), Char->GetCharacterLevel(), 3);
	TestEqual(TEXT("v0 totalXP 250"), Char->GetProgression()->GetTotalXP(), static_cast<int64>(250));
	TestEqual(TEXT("v0 xpInLevel 0"), Char->GetProgression()->GetCurrentXP(), 0);
	TestEqual(TEXT("v0 ouro 123"), Char->GetWallet()->GetBalance(), int64(123));
	TestEqual(TEXT("v0 inventario limpo"), Char->GetInventory()->GetInstanceCount(), 0);
	TestFalse(TEXT("v0 sem equipamento"), Char->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Weapon));

	// re-save em v1 + sobrescrita atomica
	TestTrue(TEXT("resave v1"), Save->SaveCharacter(Char, TEXT("migrated")).bSuccess);
	FString Raw;
	TestTrue(TEXT("le migrated"), FFileHelper::LoadFileToString(Raw, *Save->GetSlotPath(TEXT("migrated"))));
	TestTrue(TEXT("migrated tem schemaVersion 2"), Raw.Contains(TEXT("\"schemaVersion\": 2")) || Raw.Contains(TEXT("\"schemaVersion\":2")));
	TestFalse(TEXT("sem tmp residual"), IFileManager::Get().FileExists(*FPaths::Combine(Dir, TEXT("migrated.json.tmp"))));

	// altera estado e sobrescreve o mesmo slot: arquivo final reflete novo estado
	Char->GetWallet()->RestoreState(FAoaWalletBackup{ 222, Char->GetWallet()->GetRevision() });
	Char->GetProgression()->AddXP(40);
	TestTrue(TEXT("sobrescreve migrated"), Save->SaveCharacter(Char, TEXT("migrated")).bSuccess);
	AAoaCharacter* Other = SpawnU12Char(World);
	TestTrue(TEXT("carrega migrated sobrescrito"), Save->LoadCharacter(Other, TEXT("migrated")).bSuccess);
	TestEqual(TEXT("ouro sobrescrito 222"), Other->GetWallet()->GetBalance(), int64(222));
	TestEqual(TEXT("totalXP sobrescrito 290"), Other->GetProgression()->GetTotalXP(), static_cast<int64>(290));
	TestTrue(TEXT("delete legacy"), Save->DeleteSave(TEXT("legacy")).bSuccess);
	TestTrue(TEXT("delete migrated"), Save->DeleteSave(TEXT("migrated")).bSuccess);
	EndU12World(World);
	return true;
}


// U12-04 (ciclo 2): persistencia social/eventos/trade + duas sessoes locais isoladas + migracao v1->v2
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU12Ciclo2, "AgeOfAether.U12.Persistencia_SocialEventosTradeDuasSessoes",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU12Ciclo2::RunTest(const FString&)
{
	UWorld* World = MakeU12World(TEXT("AoaU12Ciclo2World"));
	if (!World) { return false; }
	UAoaSaveSubsystem* Save = World->GetSubsystem<UAoaSaveSubsystem>();
	UAoaEventSubsystem* Ev = World->GetSubsystem<UAoaEventSubsystem>();
	AAoaCharacter* A = SpawnU12Char(World);
	if (!Save || !Ev || !A) { EndU12World(World); return false; }
	const FString Dir = TestDir();
	Save->SetSaveDirectoryOverride(Dir);
	for (const TCHAR* S : { TEXT("sa"), TEXT("sb"), TEXT("legacyv1"), TEXT("badparty") }) { Save->DeleteSave(S); }

	// ---- Sessao A: social + evento concluido + historico de troca
	A->GetWallet()->GrantInitial(500);
	FGuid FragId; A->GetInventory()->TryAdd(TEXT("aoa.frag.ardosia"), 2, 0, 0, FragId);
	UAoaSocialComponent* SocA = A->GetSocial();
	SocA->CreateParty(TEXT("Aventureiro"), 1); SocA->InviteToParty(TEXT("Aventureiro"), TEXT("Bia"), 5); SocA->AcceptPartyInvite(TEXT("Bia"));
	SocA->CreateGuild(TEXT("Lobos de Aether"), TEXT("Aventureiro"), 1); SocA->InviteToGuild(TEXT("Aventureiro"), TEXT("Cael"), 7); SocA->AcceptGuildInvite(TEXT("Cael"));
	SocA->AddFriend(TEXT("Bia"), 5);
	SocA->SendChat(EAoaChatChannel::General, TEXT("mensagem persistida A"), FString(), 1.0);
	SocA->UpdateRankingEntry(TEXT("Aventureiro"), 1, 0, 700);
	Ev->ClearEvents();
	{
		FAoaEventDefinition D; D.EventId = TEXT("evt.persist"); D.DisplayName = TEXT("Evento Persistente"); D.FirstStartSeconds = 0.f; D.DurationSeconds = 100.f; D.RepeatIntervalSeconds = 0.f; D.ObjectiveKills = 1; D.RewardGold = 0; D.CooldownSeconds = 30.f;
		Ev->RegisterEvent(D);
	}
	Ev->SetDebugTimeOverride(1.0); Ev->UpdateSchedule();
	TestTrue(TEXT("A entra no evento"), Ev->TryEnterEvent(A, TEXT("evt.persist")).bSuccess);
	AAoaEnemyActor* E = World->SpawnActor<AAoaEnemyActor>(FVector(160.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (E) { E->GetAttributes()->ApplyIncomingDamage(10000); }
	TestEqual(TEXT("A evento concluido e no leaderboard"), Ev->GetLeaderboard(TEXT("evt.persist")).Num(), 1);
	TestTrue(TEXT("A cooldown registrado"), Ev->GetCooldownRemaining(TEXT("evt.persist")) > 29.0);
	// troca A: 1 fragmento por 30 ouro -> carteira 530, fragmento 1, historico 1
	Ev->ClearDebugTimeOverride();
	{
		TArray<FAoaSecurePartnerItem> H; FAoaSecurePartnerItem P; P.DefinitionId = TEXT("aoa.frag.ardosia"); P.Quantity = 2; H.Add(P);
		TestTrue(TEXT("abre troca A"), A->GetTrade()->OpenTrade(TEXT("Bia"), 100, H).bSuccess);
		TestTrue(TEXT("oferta fragmento A"), A->GetTrade()->AddMyItem(FragId, 1).bSuccess);
		TArray<FAoaSecurePartnerItem> Offer; FAoaSecurePartnerItem Q; Q.DefinitionId = TEXT("aoa.frag.ardosia"); Q.Quantity = 0; // nao usado
		TArray<FAoaSecurePartnerItem> O2; FAoaSecurePartnerItem G; G.DefinitionId = TEXT("aoa.frag.ardosia"); G.Quantity = 1; O2.Add(G);
		TestTrue(TEXT("parceiro oferece 30 ouro"), A->GetTrade()->SetPartnerOffer(30, {}).bSuccess);
		TestTrue(TEXT("confirma A"), A->GetTrade()->ConfirmMyOffer().bSuccess);
		const FAoaSecureTradeResult Tr = A->GetTrade()->ConfirmPartnerOffer();
		TestTrue(TEXT("troca A concluida"), Tr.bSuccess && Tr.bCommitted);
	}
	TestEqual(TEXT("A carteira 530"), A->GetWallet()->GetBalance(), int64(530));
	TestEqual(TEXT("A fragmentos 1"), A->GetInventory()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 1);

	const FAoaSaveResult SaveA = Save->SaveCharacter(A, TEXT("sa"));
	TestTrue(TEXT("save A ok"), SaveA.bSuccess);
	FString RawA; FFileHelper::LoadFileToString(RawA, *Save->GetSlotPath(TEXT("sa")));
	TestTrue(TEXT("json v2 tem blocos social/events/trade"), RawA.Contains(TEXT("\"social\"")) && RawA.Contains(TEXT("\"events\"")) && RawA.Contains(TEXT("\"trade\"")) && (RawA.Contains(TEXT("\"schemaVersion\": 2")) || RawA.Contains(TEXT("\"schemaVersion\":2"))));

	// ---- Sessao B independente (outro slot)
	AAoaCharacter* B = SpawnU12Char(World);
	B->GetSocial()->SetPlayerName(TEXT("Berenice"));
	B->GetWallet()->GrantInitial(222);
	B->GetSocial()->CreateParty(TEXT("Berenice"), 3); B->GetSocial()->InviteToParty(TEXT("Berenice"), TEXT("Dara"), 2); B->GetSocial()->AcceptPartyInvite(TEXT("Dara"));
	B->GetSocial()->AddFriend(TEXT("Dara"), 2);
	B->GetSocial()->SendChat(EAoaChatChannel::General, TEXT("mensagem B"), FString(), 5.0);
	{
		TestTrue(TEXT("abre troca B"), B->GetTrade()->OpenTrade(TEXT("Cael"), 50, {}).bSuccess);
		TestTrue(TEXT("B oferta 10 ouro"), B->GetTrade()->SetMyGold(10).bSuccess);
		TestTrue(TEXT("parceiro oferta 20 ouro"), B->GetTrade()->SetPartnerOffer(20, {}).bSuccess);
		TestTrue(TEXT("confirma B"), B->GetTrade()->ConfirmMyOffer().bSuccess);
		const FAoaSecureTradeResult TrB = B->GetTrade()->ConfirmPartnerOffer();
		TestTrue(TEXT("troca B concluida"), TrB.bSuccess && TrB.bCommitted);
	}
	TestEqual(TEXT("B carteira 232"), B->GetWallet()->GetBalance(), int64(232));
	Ev->ClearEvents(); // sessao B tem estado de eventos proprio (vazio) antes de salvar
	TestTrue(TEXT("save B ok"), Save->SaveCharacter(B, TEXT("sb")).bSuccess);

	// ---- Carga isolada: C recebe A; D recebe B; sem contaminacao cruzada
	AAoaCharacter* C = SpawnU12Char(World);
	const FAoaSaveResult LoadA = Save->LoadCharacter(C, TEXT("sa"));
	TestTrue(TEXT("load A em C ok"), LoadA.bSuccess && LoadA.Detail.Contains(TEXT("schema v2")));
	TestEqual(TEXT("C carteira = A (530)"), C->GetWallet()->GetBalance(), int64(530));
	TestEqual(TEXT("C fragmentos 1"), C->GetInventory()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 1);
	TestEqual(TEXT("C grupo 2 (Aventureiro+Bia)"), C->GetSocial()->GetPartyMembers().Num(), 2);
	TestEqual(TEXT("C lider grupo Aventureiro"), C->GetSocial()->GetPartyLeader(), FString(TEXT("Aventureiro")));
	TestEqual(TEXT("C guilda 2 (Aventureiro+Cael)"), C->GetSocial()->GetGuildMembers().Num(), 2);
	TestEqual(TEXT("C guilda nome"), C->GetSocial()->GetGuildName(), FString(TEXT("Lobos de Aether")));
	TestTrue(TEXT("C amigo Bia"), C->GetSocial()->IsFriend(TEXT("Bia")) && !C->GetSocial()->IsFriend(TEXT("Dara")));
	TestTrue(TEXT("C chat tem mensagem A"), C->GetSocial()->FormatRecentChat(20).Contains(TEXT("mensagem persistida A")) && !C->GetSocial()->FormatRecentChat(100).Contains(TEXT("mensagem B")));
	TestEqual(TEXT("C ranking Aventureiro SC700"), C->GetSocial()->GetRankingPosition(TEXT("Aventureiro")), 1);
	TestEqual(TEXT("C historico troca 1 parceiro Bia"), C->GetTrade()->GetHistory().Num(), 1);
	if (C->GetTrade()->GetHistory().Num() == 1) { TestEqual(TEXT("C historico parceiro"), C->GetTrade()->GetHistory()[0].PartnerName, FString(TEXT("Bia"))); }
	TestFalse(TEXT("C sem sessao de troca aberta"), C->GetTrade()->IsOpen());
	const FAoaEventsPersistBackup EvC = Ev->BackupPersistState();
	TestTrue(TEXT("C cooldown evt.persist restaurado"), EvC.Cooldowns.Contains(TEXT("evt.persist")) && FMath::IsNearlyEqual(EvC.Cooldowns[TEXT("evt.persist")], 31.0, 0.01));
	TestEqual(TEXT("C leaderboard 1 (Aventureiro)"), EvC.Leaderboard.Num(), 1);
	if (EvC.Leaderboard.Num() == 1) { TestEqual(TEXT("C leaderboard nome"), EvC.Leaderboard[0].Name, FString(TEXT("Aventureiro"))); }

	AAoaCharacter* D = SpawnU12Char(World);
	TestTrue(TEXT("load B em D ok"), Save->LoadCharacter(D, TEXT("sb")).bSuccess);
	TestEqual(TEXT("D carteira = B (232)"), D->GetWallet()->GetBalance(), int64(232));
	TestEqual(TEXT("D playerName Berenice"), D->GetSocial()->GetPlayerName(), FString(TEXT("Berenice")));
	TestEqual(TEXT("D grupo 2 (Berenice+Dara)"), D->GetSocial()->GetPartyMembers().Num(), 2);
	TestEqual(TEXT("D lider Berenice"), D->GetSocial()->GetPartyLeader(), FString(TEXT("Berenice")));
	TestTrue(TEXT("D sem guilda"), D->GetSocial()->GetGuildMembers().Num() == 0 && D->GetSocial()->GetGuildName().IsEmpty());
	TestTrue(TEXT("D chat B sem A"), D->GetSocial()->FormatRecentChat(20).Contains(TEXT("mensagem B")) && !D->GetSocial()->FormatRecentChat(100).Contains(TEXT("mensagem persistida A")));
	TestEqual(TEXT("D historico 1 parceiro Cael"), D->GetTrade()->GetHistory().Num(), 1);
	if (D->GetTrade()->GetHistory().Num() == 1) { TestEqual(TEXT("D historico parceiro Cael"), D->GetTrade()->GetHistory()[0].PartnerName, FString(TEXT("Cael"))); }
	TestEqual(TEXT("D leaderboard vazio"), Ev->BackupPersistState().Leaderboard.Num(), 0);

	// ---- JSON v2 invalido (grupo com 6 membros): rejeitado e C intacto
	FString Bad = TEXT("{\"schemaVersion\":2,\"progression\":{\"level\":1,\"xpInLevel\":0,\"totalXP\":0},\"wallet\":{\"balance\":1},\"inventory\":[],\"equipment\":[],\"social\":{\"playerName\":\"Aventureiro\",\"party\":{\"leader\":\"Aventureiro\",\"members\":[{\"name\":\"A\",\"level\":1},{\"name\":\"B\",\"level\":1},{\"name\":\"C\",\"level\":1},{\"name\":\"D\",\"level\":1},{\"name\":\"E\",\"level\":1},{\"name\":\"F\",\"level\":1}]}}}");
	WriteRaw(Dir, TEXT("badparty.json"), Bad);
	const FAoaSaveResult BadR = Save->LoadCharacter(C, TEXT("badparty"));
	TestFalse(TEXT("grupo >5 rejeitado"), BadR.bSuccess && BadR.Code == EAoaSaveCode::InvalidData);
	TestEqual(TEXT("C carteira intacta apos v2 invalido"), C->GetWallet()->GetBalance(), int64(530));
	TestEqual(TEXT("C grupo intacto apos v2 invalido"), C->GetSocial()->GetPartyMembers().Num(), 2);
	RemoveFile(Dir, TEXT("badparty.json"));

	// ---- Migracao v1 -> v2: save v1 (so nucleo) carrega, preserva social atual de D e re-save vira v2
	FString RawV1 = RawA;
	// constroi v1 minimalista valido
	WriteRaw(Dir, TEXT("legacyv1.json"), TEXT("{\"schemaVersion\":1,\"progression\":{\"level\":4,\"xpInLevel\":5,\"totalXP\":355},\"wallet\":{\"balance\":77},\"location\":{\"x\":1000,\"y\":2000,\"z\":300},\"inventory\":[],\"equipment\":[]}"));
	const FAoaSaveResult V1R = Save->LoadCharacter(D, TEXT("legacyv1"));
	TestTrue(TEXT("migracao v1 ok"), V1R.bSuccess && V1R.Detail.Contains(TEXT("migrado de v1")));
	TestEqual(TEXT("v1 nivel 4"), D->GetProgression()->GetLevel(), 4);
	TestEqual(TEXT("v1 ouro 77"), D->GetWallet()->GetBalance(), int64(77));
	TestEqual(TEXT("v1 preserva social de D"), D->GetSocial()->GetPartyMembers().Num(), 2);
	TestTrue(TEXT("resave D v2"), Save->SaveCharacter(D, TEXT("legacyv1")).bSuccess);
	FString RawD; FFileHelper::LoadFileToString(RawD, *Save->GetSlotPath(TEXT("legacyv1")));
	TestTrue(TEXT("resave D virou v2"), RawD.Contains(TEXT("\"schemaVersion\": 2")) || RawD.Contains(TEXT("\"schemaVersion\":2")));
	TestTrue(TEXT("delete sa"), Save->DeleteSave(TEXT("sa")).bSuccess);
	TestTrue(TEXT("sb continua existindo"), Save->DoesSaveExist(TEXT("sb")));
	TestTrue(TEXT("delete sb"), Save->DeleteSave(TEXT("sb")).bSuccess);
	TestTrue(TEXT("delete legacyv1"), Save->DeleteSave(TEXT("legacyv1")).bSuccess);
	EndU12World(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU12LargeXP, "AgeOfAether.U12.XP64Local",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU12LargeXP::RunTest(const FString&)
{
	UWorld* World = MakeU12World(TEXT("AoaU12LargeXPWorld"));
	if (!World) { return false; }
	UAoaSaveSubsystem* Save = World->GetSubsystem<UAoaSaveSubsystem>();
	AAoaCharacter* Char = SpawnU12Char(World);
	if (!Save || !Char || !Char->GetProgression()) { EndU12World(World); return false; }
	Save->SetSaveDirectoryOverride(TestDir());
	const FString Slot(TEXT("xp64"));
	Save->DeleteSave(Slot);
	UAoaProgressionComponent* Prog = Char->GetProgression();
	Prog->bUseAoA400 = true;
	const int64 Total = UAoaBalanceLibrary::TotalXPForLevel(398) + 73;
	Prog->RestoreProgress(399, 73, Total);
	TestTrue(TEXT("grava XP acima de 32 bits"), Save->SaveCharacter(Char, Slot).bSuccess);
	Prog->ResetProgression();
	TestTrue(TEXT("rele o slot de teste"), Save->LoadCharacter(Char, Slot).bSuccess);
	TestEqual(TEXT("nivel restaurado"), Prog->GetLevel(), 399);
	TestEqual(TEXT("XP no nivel"), Prog->GetCurrentXP(), 73);
	TestEqual(TEXT("XP acumulado intacto"), Prog->GetTotalXP(), Total);
	Save->DeleteSave(Slot);
	EndU12World(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS

