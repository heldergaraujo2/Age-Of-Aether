// Testes Automation U05 — Equipamentos, atributos, aparencia real e preview (EQ-01..EQ-10)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Combat/AoaAttributeComponent.h"
#include "Character/AoaCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Blueprint/UserWidget.h"
#include "UI/AoaInventoryWidget.h"

namespace
{
	UAoaInventoryComponent* NewInvEq() { return NewObject<UAoaInventoryComponent>(GetTransientPackage()); }
	UAoaEquipmentComponent* NewEquipEq() { return NewObject<UAoaEquipmentComponent>(GetTransientPackage()); }

	void FullSyncAttrs(UAoaAttributeComponent* Attr, const UAoaEquipmentComponent* Equip)
	{
		Attr->SetEquipmentMods(Equip->GetTotalModifiers());
	}

	UWorld* MakeWorldEq(const FString& Name)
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

	void EndWorldEq(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
}

// EQ-01: equipar item elegivel do inventario; slot e ID unicos; celula liberada
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq01Equip, "AgeOfAether.Equipment.EQ01_EquipEligible",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq01Equip::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	FGuid SwordId;
	TestTrue(TEXT("add espada"), Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 2, 1, SwordId).bSuccess);
	TestEqual(TEXT("3 celulas ocupadas (1x3)"), Inv->GetOccupiedCellCount(), 3);
	const FAoaEquipResult R = Eq->TryEquip(Inv, SwordId);
	TestTrue(TEXT("equip ok"), R.bSuccess);
	TestEqual(TEXT("slot Weapon"), (int32)R.Slot, (int32)EAoaEquipmentSlot::Weapon);
	FAoaEquippedEntry E;
	TestTrue(TEXT("slot weapon ocupado"), Eq->GetEquipped(EAoaEquipmentSlot::Weapon, E));
	TestTrue(TEXT("ID unico preservado"), E.InstanceId == SwordId && E.DefinitionId == FName(TEXT("aoa.espada.aco")) && E.Quantity == 1);
	TestEqual(TEXT("celulas liberadas"), Inv->GetOccupiedCellCount(), 0);
	TestEqual(TEXT("instancia saiu do inventario"), Inv->GetInstanceCount(), 0);
	TestTrue(TEXT("revisao incrementou"), Eq->GetRevision() == 1 && Inv->GetRevision() == 2);
	return true;
}

// EQ-02: desequipar para espaco valido; ID e quantidade preservados
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq02Unequip, "AgeOfAether.Equipment.EQ02_UnequipPreservesId",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq02Unequip::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	FGuid Id;
	Inv->TryAdd(TEXT("aoa.espada.aco"), 1, -1, -1, Id);
	TestTrue(TEXT("equip"), Eq->TryEquip(Inv, Id).bSuccess);
	const FAoaEquipResult R = Eq->TryUnequip(Inv, EAoaEquipmentSlot::Weapon);
	TestTrue(TEXT("unequip ok"), R.bSuccess);
	TestFalse(TEXT("slot vazio"), Eq->HasEquipped(EAoaEquipmentSlot::Weapon));
	const FAoaItemInstance* Found = Inv->FindById(Id);
	TestNotNull(TEXT("mesmo InstanceId devolvido"), Found);
	if (Found)
	{
		TestEqual(TEXT("definicao"), Found->DefinitionId, FName(TEXT("aoa.espada.aco")));
		TestEqual(TEXT("quantidade preservada"), Found->Quantity, 1);
	}
	TestEqual(TEXT("footprint 1x3 ocupado"), Inv->GetOccupiedCellCount(), 3);
	return true;
}

// EQ-03: trocar item ocupado atomicamente; anterior retorna ao inventario e novo ocupa slot
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq03Swap, "AgeOfAether.Equipment.EQ03_AtomicSwap",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq03Swap::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	Eq->SetOwnerLevel(10);
	FGuid A, B;
	Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, A);
	Inv->TryAdd(TEXT("aoa.espada.mestre"), 1, 2, 0, B);
	TestTrue(TEXT("equip A"), Eq->TryEquip(Inv, A).bSuccess);
	const int32 RevBefore = Eq->GetRevision();
	const FAoaEquipResult R = Eq->TryEquip(Inv, B);
	TestTrue(TEXT("swap ok"), R.bSuccess);
	FAoaEquippedEntry E;
	TestTrue(TEXT("slot ocupado"), Eq->GetEquipped(EAoaEquipmentSlot::Weapon, E));
	TestTrue(TEXT("novo item B no slot"), E.InstanceId == B && E.DefinitionId == FName(TEXT("aoa.espada.mestre")));
	TestNull(TEXT("B saiu do inventario"), Inv->FindById(B));
	TestNotNull(TEXT("A retornou ao inventario"), Inv->FindById(A));
	TestEqual(TEXT("A com quantidade 1"), Inv->FindById(A) ? Inv->FindById(A)->Quantity : -1, 1);
	TestEqual(TEXT("revisao +1"), Eq->GetRevision(), RevBefore + 1);
	TestEqual(TEXT("1 item no inventario"), Inv->GetInstanceCount(), 1);
	TestEqual(TEXT("3 celulas ocupadas"), Inv->GetOccupiedCellCount(), 3);
	return true;
}

// EQ-04: inventario cheio / footprint inadequado; falha explicita, snapshot identico
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq04Full, "AgeOfAether.Equipment.EQ04_FullOrFragmentFailNoMutation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq04Full::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	FGuid ShieldId;
	Inv->TryAdd(TEXT("aoa.escudo.aco"), 1, 0, 0, ShieldId);
	TestTrue(TEXT("equip shield"), Eq->TryEquip(Inv, ShieldId).bSuccess);
	// preenche todas as celulas restantes com fragmentos 1x1
	for (int32 Y = 0; Y < 8; ++Y)
	{
		for (int32 X = 0; X < 8; ++X)
		{
			if (!Inv->IsCellOccupied(X, Y))
			{
				TestTrue(TEXT("fill"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, X, Y).bSuccess);
			}
		}
	}
	TestEqual(TEXT("64 celulas ocupadas"), Inv->GetOccupiedCellCount(), 64);
	const FAoaInventorySnapshot SnapBefore = Inv->QuerySnapshot();
	const int32 EqRevBefore = Eq->GetRevision();
	const FAoaEquipResult R = Eq->TryUnequip(Inv, EAoaEquipmentSlot::Shield);
	TestFalse(TEXT("unequip falha com inventario cheio"), R.bSuccess);
	TestEqual(TEXT("erro InventoryFull"), (int32)R.Op, (int32)EAoaEquipOp::InventoryFull);
	const FAoaInventorySnapshot SnapAfter = Inv->QuerySnapshot();
	TestEqual(TEXT("revisao do inventario identica"), SnapAfter.Revision, SnapBefore.Revision);
	TestEqual(TEXT("instancias identicas"), SnapAfter.Items.Num(), SnapBefore.Items.Num());
	TestEqual(TEXT("64 celulas intactas"), Inv->GetOccupiedCellCount(), 64);
	TestEqual(TEXT("revisao do equipamento identica"), Eq->GetRevision(), EqRevBefore);
	TestTrue(TEXT("escudo continua equipado"), Eq->HasEquipped(EAoaEquipmentSlot::Shield));

	// footprint inadequado: 2x2 nao cabe em espacos fragmentados
	UAoaInventoryComponent* Frag = NewInvEq();
	for (int32 Y = 0; Y < 8; ++Y)
	{
		for (int32 X = 0; X < 8; ++X)
		{
			if (!(X == 3 && Y >= 4)) { Frag->TryAdd(TEXT("aoa.frag.ardosia"), 1, X, Y); }
		}
	}
	FString Why;
	TestFalse(TEXT("2x3/2x2 nao cabe fragmentado"), Frag->CanAddInstance(TEXT("aoa.escudo.aco"), Why));
	TestFalse(TEXT("add 2x2 rejeitado"), Frag->TryAdd(TEXT("aoa.escudo.aco"), 1).bSuccess);
	return true;
}

// EQ-05: slot invalido, requisito insuficiente, nao equipavel, ID inexistente; nenhuma mutacao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq05Invalid, "AgeOfAether.Equipment.EQ05_InvalidCasesNoMutation",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq05Invalid::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	Eq->SetOwnerLevel(1);
	FGuid MasterId, FragId;
	Inv->TryAdd(TEXT("aoa.espada.mestre"), 1, 0, 0, MasterId);
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, 4, 4, FragId);
	const int32 InvRev = Inv->GetRevision();
	const int32 EqRev = Eq->GetRevision();

	const FAoaEquipResult R1 = Eq->TryEquip(Inv, MasterId);
	TestFalse(TEXT("requisito insuficiente"), R1.bSuccess);
	TestEqual(TEXT("RequirementNotMet"), (int32)R1.Op, (int32)EAoaEquipOp::RequirementNotMet);
	const FAoaEquipResult R2 = Eq->TryEquip(Inv, FragId);
	TestFalse(TEXT("nao equipavel"), R2.bSuccess);
	TestEqual(TEXT("NotEquippable"), (int32)R2.Op, (int32)EAoaEquipOp::NotEquippable);
	const FAoaEquipResult R3 = Eq->TryEquip(Inv, FGuid::NewGuid());
	TestFalse(TEXT("ID inexistente"), R3.bSuccess);
	TestEqual(TEXT("ItemNotFound"), (int32)R3.Op, (int32)EAoaEquipOp::ItemNotFound);
	const FAoaEquipResult R4 = Eq->TryUnequip(Inv, EAoaEquipmentSlot::None);
	TestFalse(TEXT("slot invalido"), R4.bSuccess);
	TestEqual(TEXT("InvalidSlot"), (int32)R4.Op, (int32)EAoaEquipOp::InvalidSlot);
	const FAoaEquipResult R5 = Eq->TryUnequip(Inv, EAoaEquipmentSlot::Weapon);
	TestFalse(TEXT("slot vazio"), R5.bSuccess);
	TestEqual(TEXT("ItemNotFound (slot vazio)"), (int32)R5.Op, (int32)EAoaEquipOp::ItemNotFound);

	TestEqual(TEXT("inventario intacto"), Inv->GetRevision(), InvRev);
	TestEqual(TEXT("equipamento intacto"), Eq->GetRevision(), EqRev);
	TestEqual(TEXT("2 instancias no inventario"), Inv->GetInstanceCount(), 2);
	TestEqual(TEXT("5 celulas ocupadas (1x3 + 1x1)"), Inv->GetOccupiedCellCount(), 4);
	return true;
}

// EQ-06: atributos derivados corretos apos equipar/desequipar/trocar, sem multiplicacao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq06Attributes, "AgeOfAether.Equipment.EQ06_DerivedAttributesNoStacking",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq06Attributes::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	UAoaAttributeComponent* Attr = NewObject<UAoaAttributeComponent>(GetTransientPackage());
	Attr->SetDefaultBaseAttributes(100, 60, 10, 5, true);
	Eq->SetOwnerLevel(10);
	FGuid SwordId, ShieldId;
	Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId);
	Inv->TryAdd(TEXT("aoa.escudo.aco"), 1, 2, 0, ShieldId);

	TestTrue(TEXT("base"), Attr->GetEffectiveAttack() == 10 && Attr->GetEffectiveDefense() == 5 && Attr->GetMaxHP() == 100);
	TestTrue(TEXT("equip espada"), Eq->TryEquip(Inv, SwordId).bSuccess);
	FullSyncAttrs(Attr, Eq);
	TestEqual(TEXT("ATQ 10+8"), Attr->GetEffectiveAttack(), 18);
	TestEqual(TEXT("DEF 5"), Attr->GetEffectiveDefense(), 5);
	TestEqual(TEXT("HP 100"), Attr->GetMaxHP(), 100);

	TestTrue(TEXT("equip escudo"), Eq->TryEquip(Inv, ShieldId).bSuccess);
	FullSyncAttrs(Attr, Eq);
	TestTrue(TEXT("ATQ 18 DEF 9 HP 115"), Attr->GetEffectiveAttack() == 18 && Attr->GetEffectiveDefense() == 9 && Attr->GetMaxHP() == 115);
	Attr->Heal(1000);
	TestEqual(TEXT("HP atual clampado em 115"), Attr->GetCurrentHP(), 115);

	// ciclos repetidos nao acumulam bonus
	for (int32 i = 0; i < 5; ++i)
	{
		TestTrue(TEXT("desequip espada"), Eq->TryUnequip(Inv, EAoaEquipmentSlot::Weapon).bSuccess);
		FullSyncAttrs(Attr, Eq);
		TestEqual(TEXT("sem espada ATQ 10"), Attr->GetEffectiveAttack(), 10);
		FAoaInventorySnapshot S = Inv->QuerySnapshot();
		FGuid SId;
		for (const FAoaItemInstance& I : S.Items) { if (I.DefinitionId == FName(TEXT("aoa.espada.aco"))) { SId = I.InstanceId; } }
		TestTrue(TEXT("reequip espada"), Eq->TryEquip(Inv, SId).bSuccess);
		FullSyncAttrs(Attr, Eq);
		TestEqual(TEXT("ATQ 18 (sem acumular)"), Attr->GetEffectiveAttack(), 18);
	}
	// remover escudo reduz MaxHP e faz clamp da vida atual
	TestTrue(TEXT("desequip escudo"), Eq->TryUnequip(Inv, EAoaEquipmentSlot::Shield).bSuccess);
	FullSyncAttrs(Attr, Eq);
	TestEqual(TEXT("MaxHP 100"), Attr->GetMaxHP(), 100);
	TestEqual(TEXT("HP atual clampado em 100"), Attr->GetCurrentHP(), 100);
	TestEqual(TEXT("DEF 5"), Attr->GetEffectiveDefense(), 5);
	return true;
}

// EQ-07: repeticao, no-op e conflito de revisao definidos; sem duplicacao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq07Ops, "AgeOfAether.Equipment.EQ07_IdempotencyAndRevision",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq07Ops::RunTest(const FString&)
{
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	FGuid SwordId;
	Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId);
	const FGuid OpA = FGuid::NewGuid();
	const FAoaEquipResult R1 = Eq->TryEquip(Inv, SwordId, OpA);
	TestTrue(TEXT("primeira execucao ok"), R1.bSuccess);
	const int32 Rev1 = Eq->GetRevision();
	const FAoaEquipResult R2 = Eq->TryEquip(Inv, SwordId, OpA);
	TestTrue(TEXT("replay idempotente ok"), R2.bSuccess);
	TestTrue(TEXT("replay sinalizado"), R2.Detail.Contains(TEXT("replay")));
	TestEqual(TEXT("revisao nao mudou no replay"), Eq->GetRevision(), Rev1);
	TestEqual(TEXT("inventario continua vazio"), Inv->GetInstanceCount(), 0);
	TestEqual(TEXT("1 item equipado"), Eq->DebugDump().Contains(TEXT("slots=1")) ? 1 : 0, 1);

	const FAoaEquipResult R3 = Eq->TryUnequip(Inv, EAoaEquipmentSlot::Weapon, OpA);
	TestFalse(TEXT("mesmo OpId com operacao diferente = conflito"), R3.bSuccess);
	TestEqual(TEXT("DuplicateConflict"), (int32)R3.Op, (int32)EAoaEquipOp::DuplicateConflict);
	TestTrue(TEXT("nada mudou no conflito"), Eq->GetRevision() == Rev1 && Inv->GetInstanceCount() == 0);

	const FAoaEquipResult R4 = Eq->TryUnequip(Inv, EAoaEquipmentSlot::Weapon, FGuid::NewGuid(), 99);
	TestFalse(TEXT("revisao esperada errada"), R4.bSuccess);
	TestEqual(TEXT("RevisionConflict"), (int32)R4.Op, (int32)EAoaEquipOp::RevisionConflict);
	TestTrue(TEXT("arma continua equipada"), Eq->HasEquipped(EAoaEquipmentSlot::Weapon));

	const FAoaEquipResult R5 = Eq->TryUnequip(Inv, EAoaEquipmentSlot::Weapon, FGuid::NewGuid(), Rev1);
	TestTrue(TEXT("unequip com revisao correta"), R5.bSuccess);
	TestEqual(TEXT("inventario com 1 item (sem duplicacao)"), Inv->GetInstanceCount(), 1);
	TestNotNull(TEXT("ID original preservado"), Inv->FindById(SwordId));
	return true;
}

// EQ-08: aparencia real de equipamento autorizado acompanha estado; remove sem orfaos
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq08Appearance, "AgeOfAether.Equipment.EQ08_RealAppearanceAndNoOrphans",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq08Appearance::RunTest(const FString&)
{
	UWorld* World = MakeWorldEq(TEXT("AgeOfAetherEq08World"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("personagem spawnado"), Char);
	if (!Char) { EndWorldEq(World); return false; }

	TestNull(TEXT("sem arma visual inicial"), Char->GetWeaponVisual());
	TestEqual(TEXT("ATQ base 10"), Char->GetAttributes()->GetEffectiveAttack(), 10);
	FGuid SwordId;
	TestTrue(TEXT("add espada"), Char->GetInventory()->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId).bSuccess);
	const FAoaEquipResult R = Char->GetEquipment()->TryEquip(Char->GetInventory(), SwordId);
	TestTrue(TEXT("equip ok"), R.bSuccess);
	UStaticMeshComponent* WeaponVis = Char->GetWeaponVisual();
	TestNotNull(TEXT("aparencia da arma criada"), WeaponVis);
	if (WeaponVis && WeaponVis->GetStaticMesh())
	{
		TestTrue(TEXT("malha real Sword01"), WeaponVis->GetStaticMesh()->GetPathName().Contains(TEXT("Equipment/Sword01/Sword01")));
		TestEqual(TEXT("sem colisao (nao e ator interativo)"), (int32)WeaponVis->GetCollisionEnabled(), (int32)ECollisionEnabled::NoCollision);
	}
	TestEqual(TEXT("ATQ 18 apos equipar"), Char->GetAttributes()->GetEffectiveAttack(), 18);

	FGuid ShieldId;
	Char->GetInventory()->TryAdd(TEXT("aoa.escudo.aco"), 1, 3, 0, ShieldId);
	TestTrue(TEXT("equip escudo"), Char->GetEquipment()->TryEquip(Char->GetInventory(), ShieldId).bSuccess);
	TestNotNull(TEXT("aparencia escudo criada"), Char->GetShieldVisual());
	if (Char->GetShieldVisual() && Char->GetShieldVisual()->GetStaticMesh())
	{
		TestTrue(TEXT("malha real Shield01"), Char->GetShieldVisual()->GetStaticMesh()->GetPathName().Contains(TEXT("Equipment/Shield01/Shield01")));
	}
	TestTrue(TEXT("ATQ 18 DEF 9 HP 115"), Char->GetAttributes()->GetEffectiveAttack() == 18 && Char->GetAttributes()->GetEffectiveDefense() == 9 && Char->GetAttributes()->GetMaxHP() == 115);

	TestTrue(TEXT("desequip arma"), Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Weapon).bSuccess);
	TestNull(TEXT("aparencia removida sem orfa"), Char->GetWeaponVisual());
	TestEqual(TEXT("ATQ volta a 10"), Char->GetAttributes()->GetEffectiveAttack(), 10);
	TestTrue(TEXT("escudo permanece"), Char->GetShieldVisual() != nullptr && Char->GetAttributes()->GetEffectiveDefense() == 9);

	// sem personagem duplicado no mundo
	int32 CharCount = 0;
	for (TActorIterator<AAoaCharacter> It(World); It; ++It) { ++CharCount; }
	TestEqual(TEXT("apenas 1 personagem no mundo"), CharCount, 1);

	EndWorldEq(World);
	return true;
}

// EQ-09: preview frontal reflete troca/remocao, nao duplica personagem; UI ligada ao estado
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq09Preview, "AgeOfAether.Equipment.EQ09_PreviewAndUi",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq09Preview::RunTest(const FString&)
{
	UWorld* World = MakeWorldEq(TEXT("AgeOfAetherEq09World"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!Char) { EndWorldEq(World); return false; }
	TestTrue(TEXT("SceneCapture+RenderTarget validos"), Char->IsPreviewCaptureValid());
	TestNotNull(TEXT("RenderTarget do preview"), Char->GetPreviewRenderTarget());
	if (Char->GetPreviewRenderTarget())
	{
		TestEqual(TEXT("RT 256x256"), (int32)Char->GetPreviewRenderTarget()->SizeX, 256);
		TestEqual(TEXT("RT altura 256"), (int32)Char->GetPreviewRenderTarget()->SizeY, 256);
	}

	UAoaInventoryWidget* Widget = CreateWidget<UAoaInventoryWidget>(World, UAoaInventoryWidget::StaticClass());
	TestNotNull(TEXT("widget criado"), Widget);
	if (Widget)
	{
		Widget->SetContext(Char, Char->GetInventory(), Char->GetEquipment(), nullptr, Char->GetWallet(), Char->GetPreviewRenderTarget());
		TestTrue(TEXT("widget construido"), Widget->IsBuilt());
		FString Violation;
		TestTrue(TEXT("layout dentro do design 1280x720"), Widget->VerifyLayoutWithinBounds(Violation));
		if (!Violation.IsEmpty()) { AddInfo(Violation); }

		FGuid SwordId;
		Char->GetInventory()->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId);
		const FAoaInventoryStateBackup InvB = Char->GetInventory()->BackupState();
		Widget->OnEquipFirst();
		TestTrue(TEXT("feedback de sucesso"), Widget->GetFeedbackText().StartsWith(TEXT("OK:")));
		TestTrue(TEXT("preview/UI com arma equipada"), Char->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Weapon) && Char->GetWeaponVisual() != nullptr);
		const FAoaInventorySnapshot AfterEquip = Char->GetInventory()->QuerySnapshot();
		TestEqual(TEXT("item saiu do inventario"), AfterEquip.Items.Num(), 0);
		Widget->OnUnequipWeapon();
		TestTrue(TEXT("feedback de sucesso ao desequipar"), Widget->GetFeedbackText().StartsWith(TEXT("OK:")));
		TestNull(TEXT("sem orfa apos remocao"), Char->GetWeaponVisual());
		const FAoaInventorySnapshot AfterUnequip = Char->GetInventory()->QuerySnapshot();
		TestEqual(TEXT("item voltou (mesma instancia)"), AfterUnequip.Items.Num(), 1);
		TestTrue(TEXT("mesmo ID apos desequipar"), AfterUnequip.Items.Num() == 1 && AfterUnequip.Items[0].InstanceId == SwordId);

		bool bCloseFired = false;
		Widget->OnCloseRequested.AddLambda([&bCloseFired]() { bCloseFired = true; });
		Widget->OnCloseClicked();
		TestTrue(TEXT("fechar dispara delegate de retorno de foco"), bCloseFired);
	}
	int32 CharCount = 0;
	for (TActorIterator<AAoaCharacter> It(World); It; ++It) { ++CharCount; }
	TestEqual(TEXT("preview nao cria personagem duplicado no mundo"), CharCount, 1);

	EndWorldEq(World);
	return true;
}

// EQ-10: nova sessao (estado limpo) e regressao U04 (contratos 8x8 preservados)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaEq10NewSession, "AgeOfAether.Equipment.EQ10_NewSessionAndU04Regression",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaEq10NewSession::RunTest(const FString&)
{
	// nova sessao: componentes novos = estado limpo
	UAoaInventoryComponent* Inv = NewInvEq();
	UAoaEquipmentComponent* Eq = NewEquipEq();
	TestTrue(TEXT("sessao nova: equipamento vazio"), Eq->DebugDump().Contains(TEXT("slots=0")) && Eq->GetRevision() == 0);
	TestEqual(TEXT("sessao nova: inventario vazio"), Inv->GetInstanceCount(), 0);

	// regressao U04: 64 celulas, merge parcial rejeitado, indice negativo invalido, split com sobra
	FGuid A, B;
	TestTrue(TEXT("add pilha 5"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 5, 0, 0, A).bSuccess);
	TestTrue(TEXT("add pilha 18"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 18, 1, 0, B).bSuccess);
	const FAoaInvResult Merge = Inv->TryMerge(A, B);
	TestFalse(TEXT("merge parcial rejeitado"), Merge.bSuccess);
	TestEqual(TEXT("StackOverflow"), (int32)Merge.Op, (int32)EAoaInvOp::StackOverflow);
	TestFalse(TEXT("indice negativo invalido"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, -1, 0).bSuccess);
	FGuid NewId;
	TestTrue(TEXT("split com sobra ok"), Inv->TrySplit(B, 8, NewId).bSuccess);
	TestEqual(TEXT("soma conservada (5+18)"), Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 23);
	TestTrue(TEXT("TryAddWithId preserva ID"), Inv->TryAddWithId(TEXT("aoa.escudo.aco"), 1, FGuid(1, 2, 3, 4)).bSuccess);
	TestFalse(TEXT("TryAddWithId rejeita ID duplicado"), Inv->TryAddWithId(TEXT("aoa.frag.ardosia"), 1, FGuid(1, 2, 3, 4)).bSuccess);
	TArray<FGuid> Ids;
	const FAoaInvResult AddQty = Inv->TryAddQuantity(TEXT("aoa.frag.ardosia"), 30, Ids);
	TestTrue(TEXT("TryAddQuantity ok"), AddQty.bSuccess);
	TestEqual(TEXT("total apos lote 5+18+30"), Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 53);
	TestTrue(TEXT("64 celulas respeitadas"), Inv->GetOccupiedCellCount() <= 64);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
