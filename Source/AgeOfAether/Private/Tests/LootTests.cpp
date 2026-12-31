// Testes Automation U08 — Loot, coleta, descarte e fluxo vertical (LOOT-01..LOOT-10)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Combat/AoaCombatFormulas.h"
#include "Combat/AoaEnemyActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Loot/AoaLootEntity.h"
#include "Loot/AoaLootManager.h"
#include "World/AoaMonsterSpawner.h"
#include "World/AoaMonsterDefinition.h"
#include "World/AoaMixTransaction.h"
#include "Progression/AoaProgressionComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace
{
	struct FLootFixture
	{
		UWorld* World = nullptr;
		AAoaCharacter* Player = nullptr;
		AAoaEnemyActor* Enemy = nullptr;
		AAoaLootManager* Manager = nullptr;
		FGuid OwnerId;

		FLootFixture()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AgeOfAetherLootWorld"));
			if (!World) { return; }
			FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
			Ctx.SetCurrentWorld(World);
			World->AddToRoot();
			World->InitializeActorsForPlay(FURL());
			World->GetWorldSettings()->NotifyBeginPlay();
			Manager = AAoaLootManager::EnsureForWorld(World);
			Player = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator);
			Enemy = World->SpawnActor<AAoaEnemyActor>(FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator);
			// Estes testes usam GenerateLootForEnemy explicitamente e um relogio sintetico.
			if (Manager) { Manager->bAutoCleanup = false; Manager->bAutoLootOnEnemyDeath = false; }
			OwnerId = Player ? Player->GetPlayerId() : FGuid::NewGuid();
			if (!OwnerId.IsValid()) { OwnerId = FGuid::NewGuid(); }
		}

		UAoaInventoryComponent* GetInv() const { return Player->GetInventory(); }

		AAoaEnemyActor* SpawnEnemy(const FVector& Loc, int32 HP = 1, int32 Def = 0, int32 Seed = 1337)
		{
			AAoaEnemyActor* E = World->SpawnActor<AAoaEnemyActor>(Loc, FRotator::ZeroRotator);
			if (E)
			{
				E->LootSeed = Seed;
				E->GetAttributes()->SetDefaultBaseAttributes(HP, 30, 10, Def, true);
			}
			return E;
		}

		void Kill(AAoaEnemyActor* E)
		{
			if (E) { E->GetAttributes()->ApplyIncomingDamage(100000); }
		}

		AAoaLootEntity* FindDef(AAoaEnemyActor* E, FName DefId) const
		{
			for (AAoaLootEntity* L : Manager->GetActiveLoot())
			{
				if (L && L->DefinitionId == DefId && FVector::Dist(L->GetActorLocation(), E->GetActorLocation()) < 150.f) { return L; }
			}
			return nullptr;
		}

		void FillInventory(UAoaInventoryComponent* In, int32 LeaveFreeCells = 0)
		{
			int32 Free = 64 - LeaveFreeCells;
			for (int32 Y = 0; Y < 8 && Free > 0; ++Y)
			{
				for (int32 X = 0; X < 8 && Free > 0; ++X)
				{
					if (!In->IsCellOccupied(X, Y)) { In->TryAdd(TEXT("aoa.frag.ardosia"), 1, X, Y); --Free; }
				}
			}
		}

		void ClearInventory(UAoaInventoryComponent* In)
		{
			const FAoaInventorySnapshot S = In->QuerySnapshot();
			for (const FAoaItemInstance& I : S.Items) { In->TryRemove(I.InstanceId, I.Quantity); }
		}

		void End()
		{
			if (!World) { return; }
			World->EndPlay(EEndPlayReason::Quit);
			World->RemoveFromRoot();
			World->DestroyWorld(false);
			GEngine->DestroyWorldContext(World);
			World = nullptr;
		}
	};
}

// LOOT-01: derrota valida produz loot uma vez (seed determina; morte repetida nao duplica)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot01Drop, "AgeOfAether.Loot.LOOT01_DeathProducesLootOnce",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot01Drop::RunTest(const FString&)
{
	// determinismo da tabela
	TArray<FName> D1, D2; TArray<int32> Q1, Q2;
	FAoaLootTableRegistry::RollWithSeed(1337, D1, Q1);
	FAoaLootTableRegistry::RollWithSeed(1337, D2, Q2);
	TestTrue(TEXT("mesma seed = mesmas definicoes"), D1 == D2);
	TestTrue(TEXT("mesma seed = mesmas quantidades"), Q1 == Q2);
	TestTrue(TEXT("reliquia garantida"), D1.Contains(FName(TEXT("aoa.reliquia.monstro"))));
	TestTrue(TEXT("quantidades >= 1"), Q1.Num() == D1.Num() && Q1.Num() > 0 && Q1[0] >= 1);

	FLootFixture F;
	if (!F.Player || !F.Enemy || !F.Manager) { F.End(); return false; }
	// inimigo vivo nao gera loot
	TestEqual(TEXT("vivo nao gera loot"), F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 10.0).Num(), 0);
	TestFalse(TEXT("flag nao marcada com vivo"), F.Enemy->bLootGenerated);

	F.Enemy->LootSeed = 1337;
	F.Kill(F.Enemy);
	TestTrue(TEXT("inimigo morto"), F.Enemy->IsDead());
	const TArray<AAoaLootEntity*> Spawned = F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 10.0);
	TestTrue(TEXT("loot gerado"), Spawned.Num() >= 1);
	TestTrue(TEXT("flag de loot marcada"), F.Enemy->bLootGenerated);
	TestEqual(TEXT("loot ativo = gerado"), F.Manager->GetActiveLootCount(), Spawned.Num());
	int32 RelicCount = 0; int32 RelicQty = 0;
	for (AAoaLootEntity* L : Spawned)
	{
		if (L && L->DefinitionId == FName(TEXT("aoa.reliquia.monstro"))) { ++RelicCount; RelicQty += L->Quantity; }
		TestTrue(TEXT("dono correto"), L && L->OwnerId == F.OwnerId);
		TestTrue(TEXT("expiracao = agora + lifetime"), L && FMath::IsNearlyEqual(L->ExpireAtSeconds, 130.0, 0.01));
	}
	TestTrue(TEXT("exatamente 1 reliquia"), RelicCount == 1 && RelicQty == 1);

	// morte/evento repetido: chamada de novo nao gera loot
	const TArray<AAoaLootEntity*> Again = F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 10.0);
	TestEqual(TEXT("repeticao nao gera loot"), Again.Num(), 0);
	TestEqual(TEXT("contagem ativa inalterada"), F.Manager->GetActiveLootCount(), Spawned.Num());
	F.Kill(F.Enemy); // dano em morto nao reemite morte
	TestEqual(TEXT("loot apos morte repetida inalterado"), F.Manager->GetActiveLootCount(), Spawned.Num());
	F.End();
	return true;
}

// LOOT-02: coleta valida transfere mesma instancia ou merge explicito
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot02Collect, "AgeOfAether.Loot.LOOT02_CollectTransfers",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot02Collect::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Enemy || !F.Manager) { F.End(); return false; }
	F.Enemy->LootSeed = 1337;
	F.Kill(F.Enemy);
	TArray<AAoaLootEntity*> Spawned = F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 10.0);
	AAoaLootEntity* Relic = F.FindDef(F.Enemy, TEXT("aoa.reliquia.monstro"));
	TestNotNull(TEXT("entidade reliquia"), Relic);
	if (!Relic) { F.End(); return false; }
	const FGuid LootId = Relic->LootId;
	const int32 RevBefore = F.GetInv()->GetRevision();
	const int32 ActiveBefore = F.Manager->GetActiveLootCount();
	const FAoaLootResult R = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 20.0);
	TestTrue(TEXT("coleta ok"), R.bSuccess);
	TestEqual(TEXT("LootId retornado"), R.LootId, LootId);
	TestEqual(TEXT("quantidade 1"), F.GetInv()->CountTotalQuantity(TEXT("aoa.reliquia.monstro")), 1);
	TestEqual(TEXT("instancia unica com ID retornado"), R.InstanceIds.Num(), 1);
	TestNotNull(TEXT("instancia no inventario"), F.GetInv()->FindById(R.InstanceIds[0]));
	TestTrue(TEXT("revisao incrementou"), F.GetInv()->GetRevision() == RevBefore + 1 && R.InventoryRevision == F.GetInv()->GetRevision());
	TestTrue(TEXT("entidade marcada coletada"), Relic->bCollected);
	TestEqual(TEXT("entidade removida do mundo ativo"), F.Manager->GetActiveLootCount(), ActiveBefore - 1);
	TestFalse(TEXT("nao esta mais na lista ativa"), F.Manager->GetActiveLoot().Contains(Relic));

	// merge explicito: duas unidades de frasco (pilha existente + loot) -> uma pilha com soma conservada
	UAoaInventoryComponent* Inv2 = NewObject<UAoaInventoryComponent>(GetTransientPackage());
	FGuid FId;
	Inv2->TryAdd(TEXT("aoa.frasco.resina"), 2, 0, 0, FId);
	const FAoaLootResult D = F.Manager->TryDiscard(Inv2, FId, 1, FVector(60.f, 0.f, 0.f), F.OwnerId, 30.0);
	TestTrue(TEXT("descarte para criar loot de frasco"), D.bSuccess);
	AAoaLootEntity* FlaskLoot = F.Manager->FindNearestActiveLoot(FVector(60.f, 0.f, 0.f));
	TestNotNull(TEXT("entidade frasco"), FlaskLoot);
	if (FlaskLoot)
	{
		TestEqual(TEXT("qtd restante na pilha apos descarte 1"), Inv2->FindById(FId) ? Inv2->FindById(FId)->Quantity : -1, 1);
		const FAoaLootResult C = F.Manager->TryCollect(FlaskLoot, Inv2, FVector(60.f, 0.f, 0.f), F.OwnerId, 31.0);
		TestTrue(TEXT("coleta frasco ok"), C.bSuccess);
		TestEqual(TEXT("merge explicito: soma conservada 1+1=2"), Inv2->CountTotalQuantity(TEXT("aoa.frasco.resina")), 2);
		TestEqual(TEXT("pilha unica reutilizada"), Inv2->GetInstanceCount(), 1);
		TestTrue(TEXT("mesmo InstanceId da pilha existente"), C.InstanceIds.Num() == 1 && C.InstanceIds[0] == FId);
	}
	F.End();
	return true;
}

// LOOT-03: inventario cheio/fragmentado; nenhum item perdido, entidade permanece
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot03Full, "AgeOfAether.Loot.LOOT03_FullInventoryKeepsEntity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot03Full::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Enemy || !F.Manager) { F.End(); return false; }
	F.Enemy->LootSeed = 1337;
	F.Kill(F.Enemy);
	F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 10.0);
	AAoaLootEntity* Relic = F.FindDef(F.Enemy, TEXT("aoa.reliquia.monstro"));
	TestNotNull(TEXT("reliquia no mundo"), Relic);
	if (!Relic) { F.End(); return false; }

	F.FillInventory(F.GetInv(), 0);
	TestEqual(TEXT("inventario cheio (64)"), F.GetInv()->GetOccupiedCellCount(), 64);
	const FAoaInventorySnapshot Snap = F.GetInv()->QuerySnapshot();
	const int32 Active = F.Manager->GetActiveLootCount();
	const FAoaLootResult R = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 20.0);
	TestFalse(TEXT("coleta falha com inventario cheio"), R.bSuccess);
	TestEqual(TEXT("InventoryFull"), (int32)R.Op, (int32)EAoaLootOp::InventoryFull);
	const FAoaInventorySnapshot SnapAfter = F.GetInv()->QuerySnapshot();
	TestTrue(TEXT("snapshot do inventario identico"), SnapAfter.Revision == Snap.Revision && SnapAfter.Items.Num() == Snap.Items.Num() && F.GetInv()->GetOccupiedCellCount() == 64);
	TestTrue(TEXT("entidade permanece no mundo"), F.Manager->GetActiveLootCount() == Active && F.Manager->GetActiveLoot().Contains(Relic) && !Relic->bCollected);

	// libera espaco e coleta: item nao foi perdido
	F.ClearInventory(F.GetInv());
	const FAoaLootResult R2 = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 21.0);
	TestTrue(TEXT("coleta apos liberar espaco"), R2.bSuccess);
	TestEqual(TEXT("reliquia recebida"), F.GetInv()->CountTotalQuantity(TEXT("aoa.reliquia.monstro")), 1);

	// fragmentado: so 1 celula livre, reliquia 2x1 nao cabe
	F.ClearInventory(F.GetInv());
	F.FillInventory(F.GetInv(), 1);
	TestEqual(TEXT("63 celulas ocupadas"), F.GetInv()->GetOccupiedCellCount(), 63);
	AAoaEnemyActor* Enemy2 = F.SpawnEnemy(FVector(150.f, 30.f, 0.f), 1, 0, 1337);
	F.Kill(Enemy2);
	TArray<AAoaLootEntity*> Spawned2 = F.Manager->GenerateLootForEnemy(Enemy2, F.OwnerId, 25.0);
	AAoaLootEntity* Relic2 = F.FindDef(Enemy2, TEXT("aoa.reliquia.monstro"));
	TestNotNull(TEXT("segunda reliquia"), Relic2);
	if (Relic2)
	{
		const FAoaInventorySnapshot SnapFrag = F.GetInv()->QuerySnapshot();
		const FAoaLootResult R3 = F.Manager->TryCollect(Relic2, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 26.0);
		TestFalse(TEXT("fragmentado rejeita 2x1"), R3.bSuccess);
		TestEqual(TEXT("InventoryFull (fragmentado)"), (int32)R3.Op, (int32)EAoaLootOp::InventoryFull);
		TestTrue(TEXT("snapshot identico e entidade intacta"), F.GetInv()->QuerySnapshot().Revision == SnapFrag.Revision && F.Manager->GetActiveLoot().Contains(Relic2) && !Relic2->bCollected);
	}
	F.End();
	return true;
}

// LOOT-04: fora de alcance / nao proprietario / expirado; rejeicao
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot04Rejections, "AgeOfAether.Loot.LOOT04_RangeOwnerExpiry",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot04Rejections::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Enemy || !F.Manager) { F.End(); return false; }
	F.Enemy->LootSeed = 1337;
	F.Kill(F.Enemy);
	F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 10.0);
	AAoaLootEntity* Relic = F.FindDef(F.Enemy, TEXT("aoa.reliquia.monstro"));
	TestNotNull(TEXT("reliquia"), Relic);
	if (!Relic) { F.End(); return false; }
	const FAoaInventorySnapshot Snap = F.GetInv()->QuerySnapshot();
	const int32 Active = F.Manager->GetActiveLootCount();

	const FAoaLootResult RFar = F.Manager->TryCollect(Relic, F.GetInv(), FVector(1000.f, 0.f, 0.f), F.OwnerId, 20.0);
	TestFalse(TEXT("fora de alcance"), RFar.bSuccess);
	TestEqual(TEXT("OutOfRange"), (int32)RFar.Op, (int32)EAoaLootOp::OutOfRange);
	const FAoaLootResult ROwner = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), FGuid::NewGuid(), 20.0);
	TestFalse(TEXT("nao proprietario"), ROwner.bSuccess);
	TestEqual(TEXT("NotOwner"), (int32)ROwner.Op, (int32)EAoaLootOp::NotOwner);
	const FAoaLootResult RExp = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, Relic->ExpireAtSeconds + 0.01);
	TestFalse(TEXT("expirado"), RExp.bSuccess);
	TestEqual(TEXT("Expired"), (int32)RExp.Op, (int32)EAoaLootOp::Expired);

	// entidade de outro gerenciador/nao registrada
	AAoaLootEntity* Stray = F.World->SpawnActor<AAoaLootEntity>(FVector(10.f, 0.f, 0.f), FRotator::ZeroRotator);
	const FAoaLootResult RStray = F.Manager->TryCollect(Stray, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 20.0);
	TestFalse(TEXT("entidade nao registrada"), RStray.bSuccess);
	TestEqual(TEXT("LootNotFound"), (int32)RStray.Op, (int32)EAoaLootOp::LootNotFound);
	Stray->Destroy();

	TestTrue(TEXT("rejeicoes nao mutam inventario"), F.GetInv()->QuerySnapshot().Revision == Snap.Revision && F.GetInv()->GetInstanceCount() == 0);
	TestTrue(TEXT("entidade intacta e ativa"), F.Manager->GetActiveLootCount() == Active && F.Manager->GetActiveLoot().Contains(Relic) && !Relic->bCollected);
	F.End();
	return true;
}

// LOOT-05: repetir morte/coleta/descarte e pedidos concorrentes; sem dupe
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot05Idempotency, "AgeOfAether.Loot.LOOT05_NoDuplication",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot05Idempotency::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Enemy || !F.Manager) { F.End(); return false; }
	F.Enemy->LootSeed = 1337;
	F.Kill(F.Enemy);
	F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 10.0);
	AAoaLootEntity* Relic = F.FindDef(F.Enemy, TEXT("aoa.reliquia.monstro"));
	TestNotNull(TEXT("reliquia"), Relic);
	if (!Relic) { F.End(); return false; }

	const FGuid OpC = FGuid::NewGuid();
	const FAoaLootResult R1 = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 20.0, OpC);
	TestTrue(TEXT("coleta 1 ok"), R1.bSuccess);
	const int32 ActiveAfter = F.Manager->GetActiveLootCount();
	const FAoaLootResult R2 = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 20.1, OpC);
	TestTrue(TEXT("replay idempotente ok"), R2.bSuccess);
	TestTrue(TEXT("replay sinalizado"), R2.Detail.Contains(TEXT("replay")));
	TestEqual(TEXT("sem duplicacao no inventario"), F.GetInv()->CountTotalQuantity(TEXT("aoa.reliquia.monstro")), 1);
	TestEqual(TEXT("ativo inalterado"), F.Manager->GetActiveLootCount(), ActiveAfter);
	const FAoaLootResult R3 = F.Manager->TryCollect(Relic, F.GetInv(), F.Player->GetActorLocation(), F.OwnerId, 20.2, FGuid::NewGuid());
	TestFalse(TEXT("segundo pedido concorrente com outro OpId rejeitado"), R3.bSuccess);
	TestEqual(TEXT("AlreadyCollected"), (int32)R3.Op, (int32)EAoaLootOp::AlreadyCollected);
	TestEqual(TEXT("continua 1 reliquia"), F.GetInv()->CountTotalQuantity(TEXT("aoa.reliquia.monstro")), 1);

	// descarte idempotente
	FGuid FragId;
	F.GetInv()->TryAdd(TEXT("aoa.frag.ardosia"), 5, 3, 3, FragId);
	const FGuid OpD = FGuid::NewGuid();
	const int32 ActiveBeforeDiscard = F.Manager->GetActiveLootCount();
	const FAoaLootResult D1 = F.Manager->TryDiscard(F.GetInv(), FragId, 2, FVector(40.f, 0.f, 0.f), F.OwnerId, 30.0, OpD);
	TestTrue(TEXT("descarte ok"), D1.bSuccess);
	TestEqual(TEXT("1 entidade criada"), F.Manager->GetActiveLootCount(), ActiveBeforeDiscard + 1);
	TestEqual(TEXT("qtd restante 3"), F.GetInv()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);
	const FAoaLootResult D2 = F.Manager->TryDiscard(F.GetInv(), FragId, 2, FVector(40.f, 0.f, 0.f), F.OwnerId, 30.1, OpD);
	TestTrue(TEXT("replay descarte ok"), D2.bSuccess);
	TestTrue(TEXT("replay sinalizado"), D2.Detail.Contains(TEXT("replay")));
	TestEqual(TEXT("nao criou segunda entidade"), F.Manager->GetActiveLootCount(), ActiveBeforeDiscard + 1);
	TestEqual(TEXT("nao removeu de novo"), F.GetInv()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);
	F.End();
	return true;
}

// LOOT-06: descartar item permitido: retira do inventario atomicamente e cria entidade uma vez
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot06Discard, "AgeOfAether.Loot.LOOT06_DiscardCreatesEntity",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot06Discard::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager) { F.End(); return false; }
	FGuid Id;
	TestTrue(TEXT("add 5 fragmentos"), F.GetInv()->TryAdd(TEXT("aoa.frag.ardosia"), 5, 0, 0, Id).bSuccess);
	const int32 RevBefore = F.GetInv()->GetRevision();
	const FVector DropLoc(55.f, 20.f, 0.f);
	const int32 ActiveBefore = F.Manager->GetActiveLootCount();
	const FAoaLootResult R = F.Manager->TryDiscard(F.GetInv(), Id, 2, DropLoc, F.OwnerId, 50.0);
	TestTrue(TEXT("descarte ok"), R.bSuccess);
	TestEqual(TEXT("inventario restante 3"), F.GetInv()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);
	TestEqual(TEXT("mesmo InstanceId com qty 3"), F.GetInv()->FindById(Id) ? F.GetInv()->FindById(Id)->Quantity : -1, 3);
	TestTrue(TEXT("revisao +1"), F.GetInv()->GetRevision() == RevBefore + 1 && R.InventoryRevision == F.GetInv()->GetRevision());
	TestEqual(TEXT("exatamente 1 entidade criada"), F.Manager->GetActiveLootCount(), ActiveBefore + 1);
	AAoaLootEntity* E = F.Manager->FindNearestActiveLoot(DropLoc);
	TestNotNull(TEXT("entidade no ponto de descarte"), E);
	if (E)
	{
		TestTrue(TEXT("LootId confere"), E->LootId == R.LootId && E->LootId.IsValid());
		TestEqual(TEXT("definicao"), E->DefinitionId, FName(TEXT("aoa.frag.ardosia")));
		TestEqual(TEXT("quantidade 2"), E->Quantity, 2);
		TestTrue(TEXT("marcada como descartada"), E->bDiscarded);
		TestTrue(TEXT("dono correto"), E->OwnerId == F.OwnerId);
		TestTrue(TEXT("expiracao 50+120"), FMath::IsNearlyEqual(E->ExpireAtSeconds, 170.0, 0.01));
		TestTrue(TEXT("posicao de descarte"), FVector::Dist(E->GetActorLocation(), DropLoc) < 1.f);
	}
	F.End();
	return true;
}

// LOOT-07: descartar item desconhecido/invalido/equipado/nao descartavel; snapshot preservado
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot07DiscardInvalid, "AgeOfAether.Loot.LOOT07_DiscardRejections",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot07DiscardInvalid::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager) { F.End(); return false; }
	FGuid FragId, ToolId, SwordId;
	F.GetInv()->TryAdd(TEXT("aoa.frag.ardosia"), 3, 0, 0, FragId);
	F.GetInv()->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 2, 0, ToolId);
	F.GetInv()->TryAdd(TEXT("aoa.espada.aco"), 1, 4, 0, SwordId);
	TestTrue(TEXT("equipa espada"), F.Player->GetEquipment()->TryEquip(F.GetInv(), SwordId).bSuccess);
	const FAoaInventorySnapshot Snap = F.GetInv()->QuerySnapshot();
	const int32 EquipRev = F.Player->GetEquipment()->GetRevision();
	const int32 Active = F.Manager->GetActiveLootCount();

	const FAoaLootResult R1 = F.Manager->TryDiscard(F.GetInv(), FGuid::NewGuid(), 1, FVector(30, 0, 0), F.OwnerId, 10.0);
	TestEqual(TEXT("desconhecido -> NotFound"), (int32)R1.Op, (int32)EAoaLootOp::NotFound);
	const FAoaLootResult R2 = F.Manager->TryDiscard(F.GetInv(), FragId, 0, FVector(30, 0, 0), F.OwnerId, 10.0);
	TestEqual(TEXT("qty 0 invalida"), (int32)R2.Op, (int32)EAoaLootOp::InvalidQuantity);
	const FAoaLootResult R3 = F.Manager->TryDiscard(F.GetInv(), FragId, 4, FVector(30, 0, 0), F.OwnerId, 10.0);
	TestEqual(TEXT("qty > possuida invalida"), (int32)R3.Op, (int32)EAoaLootOp::InvalidQuantity);
	const FAoaLootResult R4 = F.Manager->TryDiscard(F.GetInv(), FragId, -1, FVector(30, 0, 0), F.OwnerId, 10.0);
	TestEqual(TEXT("qty negativa invalida"), (int32)R4.Op, (int32)EAoaLootOp::InvalidQuantity);
	const FAoaLootResult R5 = F.Manager->TryDiscard(F.GetInv(), ToolId, 1, FVector(30, 0, 0), F.OwnerId, 10.0);
	TestEqual(TEXT("nao descartavel -> NotDiscardable"), (int32)R5.Op, (int32)EAoaLootOp::NotDiscardable);
	const FAoaLootResult R6 = F.Manager->TryDiscard(F.GetInv(), SwordId, 1, FVector(30, 0, 0), F.OwnerId, 10.0);
	TestEqual(TEXT("equipado (fora do inventario) -> NotFound"), (int32)R6.Op, (int32)EAoaLootOp::NotFound);

	const FAoaInventorySnapshot After = F.GetInv()->QuerySnapshot();
	TestTrue(TEXT("snapshot do inventario preservado"), After.Revision == Snap.Revision && After.Items.Num() == Snap.Items.Num() && After.Items.Num() == 2);
	TestTrue(TEXT("equipamento preservado"), F.Player->GetEquipment()->GetRevision() == EquipRev && F.Player->GetEquipment()->HasEquipped(EAoaEquipmentSlot::Weapon));
	TestEqual(TEXT("nenhuma entidade criada"), F.Manager->GetActiveLootCount(), Active);
	TestEqual(TEXT("quantidades preservadas"), F.GetInv()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);
	F.End();
	return true;
}

// LOOT-08: limpeza/expiracao nao apaga inventario nem referencias indevidas
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot08Cleanup, "AgeOfAether.Loot.LOOT08_ExpiryCleanupIsolated",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot08Cleanup::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager) { F.End(); return false; }
	FGuid FragId;
	F.GetInv()->TryAdd(TEXT("aoa.frag.ardosia"), 5, 0, 0, FragId);
	const FAoaLootResult D1 = F.Manager->TryDiscard(F.GetInv(), FragId, 1, FVector(30.f, 0.f, 0.f), F.OwnerId, 10.0); // expira 130
	const FAoaLootResult D2 = F.Manager->TryDiscard(F.GetInv(), FragId, 1, FVector(40.f, 0.f, 0.f), F.OwnerId, 100.0); // expira 220
	TestTrue(TEXT("dois descartes ok"), D1.bSuccess && D2.bSuccess);
	TestEqual(TEXT("2 entidades ativas"), F.Manager->GetActiveLootCount(), 2);
	const FAoaInventorySnapshot Snap = F.GetInv()->QuerySnapshot();
	TestEqual(TEXT("inventario com 3"), F.GetInv()->CountTotalQuantity(TEXT("aoa.frag.ardosia")), 3);

	const int32 Removed1 = F.Manager->CleanupExpired(150.0);
	TestEqual(TEXT("removeu apenas 1 expirada"), Removed1, 1);
	TestEqual(TEXT("1 entidade ativa restante"), F.Manager->GetActiveLootCount(), 1);
	TestTrue(TEXT("entidade restante e a posterior"), F.Manager->GetActiveLoot()[0] && F.Manager->GetActiveLoot()[0]->LootId == D2.LootId);
	TestTrue(TEXT("inventario intacto apos limpeza"), F.GetInv()->QuerySnapshot().Revision == Snap.Revision && F.GetInv()->CountTotalQuantity(TEXT("aoa.frag.ardosia")) == 3 && F.GetInv()->FindById(FragId) != nullptr);

	const int32 Removed2 = F.Manager->CleanupExpired(500.0);
	TestEqual(TEXT("removeu a segunda expirada"), Removed2, 1);
	TestEqual(TEXT("0 ativas"), F.Manager->GetActiveLootCount(), 0);
	TestTrue(TEXT("inventario intacto apos todas expirarem"), F.GetInv()->QuerySnapshot().Revision == Snap.Revision && F.GetInv()->GetInstanceCount() == 1 && F.GetInv()->FindById(FragId) != nullptr);
	F.End();
	return true;
}

// LOOT-09: representacao real/fallback e reinicio de sessao sem estado residual
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot09Repr, "AgeOfAether.Loot.LOOT09_RepresentationAndSessionReset",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot09Repr::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager) { F.End(); return false; }
	// item com malha real (Espada/Sword01) -> entidade usa malha real
	FGuid SwordId;
	F.GetInv()->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId);
	const FAoaLootResult D = F.Manager->TryDiscard(F.GetInv(), SwordId, 1, FVector(35.f, 0.f, 0.f), F.OwnerId, 10.0);
	TestTrue(TEXT("descarte espada ok"), D.bSuccess);
	AAoaLootEntity* SwordLoot = F.Manager->FindNearestActiveLoot(FVector(35.f, 0.f, 0.f));
	TestNotNull(TEXT("entidade espada"), SwordLoot);
	if (SwordLoot) { TestTrue(TEXT("entidade usa MALHA REAL Sword01"), SwordLoot->bUsingRealItemMesh); }

	// item sem malha elegivel no lote -> substituto temporario marcado
	AAoaEnemyActor* Enemy = F.SpawnEnemy(FVector(150.f, 0.f, 0.f), 1, 0, 1337);
	F.Kill(Enemy);
	F.Manager->GenerateLootForEnemy(Enemy, F.OwnerId, 20.0);
	AAoaLootEntity* Relic = F.FindDef(Enemy, TEXT("aoa.reliquia.monstro"));
	TestNotNull(TEXT("entidade reliquia"), Relic);
	if (Relic) { TestTrue(TEXT("reliquia usa MALHA REAL 3D (Item_AncientStatue, Consolidacao FASE 5)"), Relic->bUsingRealItemMesh); }

	// reinicio de sessao: novo gerenciador e novo inventario = sem loot/estado residual
	AAoaLootManager* Manager2 = F.World->SpawnActor<AAoaLootManager>(FVector(0.f, 500.f, 0.f), FRotator::ZeroRotator);
	UAoaInventoryComponent* FreshInv = NewObject<UAoaInventoryComponent>(GetTransientPackage());
	TestTrue(TEXT("sessao nova sem loot ativo"), Manager2 && Manager2->GetActiveLootCount() == 0);
	TestTrue(TEXT("sessao nova inventario vazio"), FreshInv->GetInstanceCount() == 0 && FreshInv->GetRevision() == 0);
	// determinismo repetido
	TArray<FName> A, B; TArray<int32> QA, QB;
	FAoaLootTableRegistry::RollWithSeed(77, A, QA);
	FAoaLootTableRegistry::RollWithSeed(77, B, QB);
	TestTrue(TEXT("seed 77 deterministica"), A == B && QA == QB);
	F.End();
	return true;
}

// LOOT-10: ciclo completo COM -> loot -> coleta -> equipar/vender -> comprar -> novo combate
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot10Cycle, "AgeOfAether.Loot.LOOT10_FullVerticalCycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot10Cycle::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Enemy || !F.Manager) { F.End(); return false; }
	UAoaInventoryComponent* Inv = F.GetInv();
	UAoaEquipmentComponent* Equip = F.Player->GetEquipment();
	UAoaAttributeComponent* Attr = F.Player->GetAttributes();
	UAoaWalletComponent* Wallet = F.Player->GetWallet();
	UAoaCombatComponent* Combat = F.Player->GetCombat();
	UAoaMerchantComponent* Merchant = NewObject<UAoaMerchantComponent>(GetTransientPackage());
	Merchant->ConfigureEntry(TEXT("aoa.escudo.aco"), 90, 2, 45);
	Merchant->ConfigureEntry(TEXT("aoa.reliquia.monstro"), 40, 0, 25);
	Merchant->ConfigureEntry(TEXT("aoa.frasco.resina"), 15, 10, 7);
	Merchant->ConfigureEntry(TEXT("aoa.espada.aco"), 120, 2, 60);
	Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 8, 20, 4);

	// kit de sessao (fixture do laboratorio)
	Wallet->GrantInitial(300);
	FGuid SwordId;
	TestTrue(TEXT("kit: espada"), Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId).bSuccess);
	TestTrue(TEXT("kit: 2 frascos"), Inv->TryAdd(TEXT("aoa.frasco.resina"), 2, 2, 0).bSuccess);
	TestTrue(TEXT("kit: ferramenta"), Inv->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 4, 0).bSuccess);

	// 1) COM: derrota inimigo 1 com ataque basico + habilidade (relogio controlado)
	F.Enemy->LootSeed = 1337;
	F.Enemy->GetAttributes()->SetDefaultBaseAttributes(20, 30, 10, 25, true);
	int32 EnemyDeaths = 0;
	F.Enemy->OnEnemyDied.AddLambda([&EnemyDeaths](AAoaEnemyActor*) { ++EnemyDeaths; });
	const FAoaCombatResult A1 = Combat->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, F.Enemy, 10.0);
	TestTrue(TEXT("1. basico ok"), A1.bSuccess && A1.FinalDamage == 8 && F.Enemy->GetAttributes()->GetCurrentHP() == 12);
	const FAoaCombatResult A2 = Combat->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, F.Enemy, 11.0);
	TestTrue(TEXT("1. habilidade letal"), A2.bSuccess && A2.bKilled && F.Enemy->IsDead() && EnemyDeaths == 1);
	TestEqual(TEXT("1. mana 45"), Attr->GetCurrentMana(), 45);

	// 2) LOOT: loot gerado uma vez; coleta da reliquia em alcance
	TArray<AAoaLootEntity*> Loot1 = F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 20.0);
	TestTrue(TEXT("2. loot gerado"), Loot1.Num() >= 1 && F.Manager->GenerateLootForEnemy(F.Enemy, F.OwnerId, 20.5).Num() == 0);
	AAoaLootEntity* Relic = F.FindDef(F.Enemy, TEXT("aoa.reliquia.monstro"));
	TestNotNull(TEXT("2. reliquia"), Relic);
	if (!Relic) { F.End(); return false; }
	const FAoaLootResult C1 = F.Manager->TryCollect(Relic, Inv, F.Player->GetActorLocation(), F.OwnerId, 21.0);
	TestTrue(TEXT("2. coleta ok"), C1.bSuccess && Inv->CountTotalQuantity(TEXT("aoa.reliquia.monstro")) == 1);

	// 3) VENDER reliquia ao comerciante (25 ouro)
	const FAoaInventorySnapshot Snap1 = Inv->QuerySnapshot();
	FGuid RelicId;
	for (const FAoaItemInstance& I : Snap1.Items) { if (I.DefinitionId == FName(TEXT("aoa.reliquia.monstro"))) { RelicId = I.InstanceId; } }
	TestTrue(TEXT("3. reliquia no inventario"), RelicId.IsValid());
	const FAoaTradeResult Sell = Merchant->TrySell(Wallet, Inv, Equip, RelicId, 1);
	TestTrue(TEXT("3. venda ok"), Sell.bSuccess && Sell.TotalCost == 25 && Wallet->GetBalance() == 325);
	TestEqual(TEXT("3. reliquia vendida"), Inv->CountTotalQuantity(TEXT("aoa.reliquia.monstro")), 0);

	// 4) EQUIPAR espada: aparencia real + atributos (ATQ 18) e desequipar conserva ID
	const FAoaEquipResult Eq1 = Equip->TryEquip(Inv, SwordId);
	TestTrue(TEXT("4. equipa espada"), Eq1.bSuccess && Equip->HasEquipped(EAoaEquipmentSlot::Weapon) && F.Player->GetWeaponVisual() != nullptr);
	TestEqual(TEXT("4. ATQ 18"), Attr->GetEffectiveAttack(), 18);
	const FAoaEquipResult Un1 = Equip->TryUnequip(Inv, EAoaEquipmentSlot::Weapon);
	TestTrue(TEXT("4. desequipa (mesmo ID)"), Un1.bSuccess && Inv->FindById(SwordId) != nullptr && F.Player->GetWeaponVisual() == nullptr);
	TestTrue(TEXT("4. reequipa"), Equip->TryEquip(Inv, SwordId).bSuccess && Attr->GetEffectiveAttack() == 18);

	// 5) COMPRAR escudo (90) do comerciante e equipar (DEF 9, MaxHP 115)
	const FAoaTradeResult Buy = Merchant->TryBuy(Wallet, Inv, TEXT("aoa.escudo.aco"), 1);
	TestTrue(TEXT("5. compra escudo ok"), Buy.bSuccess && Buy.TotalCost == 90 && Wallet->GetBalance() == 235 && Merchant->GetStock(TEXT("aoa.escudo.aco")) == 1);
	TestTrue(TEXT("5. escudo no inventario"), Inv->CountTotalQuantity(TEXT("aoa.escudo.aco")) == 1);
	const FAoaEquipResult Eq2 = Equip->TryEquip(Inv, Buy.ItemInstanceId);
	TestTrue(TEXT("5. equipa escudo"), Eq2.bSuccess && Equip->HasEquipped(EAoaEquipmentSlot::Shield) && F.Player->GetShieldVisual() != nullptr);
	TestTrue(TEXT("5. DEF 9 / MaxHP 115 / ATQ 18"), Attr->GetEffectiveDefense() == 9 && Attr->GetMaxHP() == 115 && Attr->GetEffectiveAttack() == 18);

	// 6) NOVO COMBATE contra inimigo 2 (equipado com espada+escudo)
	AAoaEnemyActor* Enemy2 = F.SpawnEnemy(FVector(120.f, -150.f, 0.f), 40, 10, 4242);
	int32 Enemy2Deaths = 0;
	Enemy2->OnEnemyDied.AddLambda([&Enemy2Deaths](AAoaEnemyActor*) { ++Enemy2Deaths; });
	const int32 ManaBefore = Attr->GetCurrentMana();
	const FAoaCombatResult B1 = Combat->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Enemy2, 30.0);
	TestTrue(TEXT("6. basico ok (ATQ 18 vs DEF 10)"), B1.bSuccess && B1.RawDamage == 18 && B1.FinalDamage == 16 && Enemy2->GetAttributes()->GetCurrentHP() == 24);
	const FAoaCombatResult B2 = Combat->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, Enemy2, 31.0);
	TestTrue(TEXT("6. habilidade letal ok"), B2.bSuccess && B2.bKilled && Enemy2->IsDead() && Enemy2Deaths == 1);
	TestEqual(TEXT("6. mana gasta 15"), Attr->GetCurrentMana(), ManaBefore - 15);
	TArray<AAoaLootEntity*> Loot2 = F.Manager->GenerateLootForEnemy(Enemy2, F.OwnerId, 32.0);
	TestTrue(TEXT("6. loot do segundo inimigo gerado"), Loot2.Num() >= 1 && F.Manager->GenerateLootForEnemy(Enemy2, F.OwnerId, 32.5).Num() == 0);

	AddInfo(TEXT("LOOT-10 resumo: saldo=235 ouro; ATQ=18 DEF=9 MaxHP=115; mana=") + FString::FromInt(Attr->GetCurrentMana()) + TEXT("/60; loot ativo=") + FString::FromInt(F.Manager->GetActiveLootCount()));
	AddInfo(FString::Printf(TEXT("LOOT-10 inventario final: %s"), *Inv->DebugDump().Replace(TEXT("\n"), TEXT(" | "))));
	F.End();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot11Credit, "AgeOfAether.Loot.LOOT11_KillingSource",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot11Credit::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager || !F.Enemy || !F.GetInv()) { F.End(); return false; }
	TestTrue(TEXT("reutiliza o gerenciador existente"), AAoaLootManager::EnsureForWorld(F.World) == F.Manager);
	F.Manager->bAutoLootOnEnemyDeath = true;
	AAoaCharacter* Killer = F.World->SpawnActor<AAoaCharacter>(FVector(600.f, 0.f, 0.f), FRotator::ZeroRotator);
	if (!Killer || !Killer->GetInventory()) { F.End(); return false; }

	// O primeiro personagem esta mais proximo, mas o segundo acertou o golpe letal.
	F.Enemy->GetAttributes()->ApplyIncomingDamage(100000, FAoaCombatParams(), Killer);
	TestTrue(TEXT("credito do golpe e do atacante"), F.Enemy->GetRewardPlayer() == Killer);
	const int32 Drops = F.Manager->GetActiveLootCount();
	TestTrue(TEXT("spawn e morte no mesmo frame geram loot"), Drops > 0);
	F.Enemy->OnEnemyDied.Broadcast(F.Enemy);
	TestEqual(TEXT("evento repetido nao duplica loot"), F.Manager->GetActiveLootCount(), Drops);
	if (Drops > 0)
	{
		AAoaLootEntity* Item = F.Manager->GetActiveLoot()[0].Get();
		TestTrue(TEXT("loot atribuido ao atacante"), Item->OwnerId == Killer->GetPlayerId());
		const FVector Here = Item->GetActorLocation();
		const double Now = F.World->GetTimeSeconds();
		TestNull(TEXT("F12 do outro jogador ignora o loot"), F.Manager->FindForCollection(Here, F.OwnerId, Now, *F.GetInv()));
		TestFalse(TEXT("dono vazio nao libera o loot"), F.Manager->TryCollect(Item, F.GetInv(), Here, FGuid(), Now).bSuccess);
		TestFalse(TEXT("inventario de outro dono nao pode receber"), F.Manager->TryCollect(Item, F.GetInv(), Here, Killer->GetPlayerId(), Now).bSuccess);
		Killer->SetActorLocation(Here);
		TestTrue(TEXT("dono recebe o item"), F.Manager->TryCollect(Item, Killer->GetInventory(), Here, Killer->GetPlayerId(), Now).bSuccess);
		F.Manager->CleanupExpired(Item->ExpireAtSeconds + 61.0);
		TestFalse(TEXT("ator coletado liberado depois da janela de replay"), IsValid(Item));
	}
	AAoaEnemyActor* Next = F.SpawnEnemy(FVector(0.f, 450.f, 0.f));
	if (!Next) { F.End(); return false; }
	Next->GetAttributes()->ApplyFinalDamageFrom(100000, F.Player);
	TestTrue(TEXT("dano direto tambem registra o autor"), Next->GetRewardPlayer() == F.Player);
	F.End();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot12Filter, "AgeOfAether.Loot.LOOT12_PickupFilter",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot12Filter::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager || !F.Enemy || !F.GetInv()) { F.End(); return false; }
	const FVector Here = F.Player->GetActorLocation();
	F.Kill(F.Enemy);
	const auto Foreign = F.Manager->GenerateLootForEnemy(F.Enemy, FGuid::NewGuid(), 1.0);
	AAoaEnemyActor* Other = F.SpawnEnemy(FVector(0.f, 400.f, 0.f));
	if (!Other || Foreign.Num() == 0) { F.End(); return false; }
	F.Kill(Other);
	const auto Own = F.Manager->GenerateLootForEnemy(Other, F.OwnerId, 2.0);
	if (Own.Num() == 0) { F.End(); return false; }
	for (AAoaLootEntity* E : Foreign) { E->SetActorLocation(Here); }
	for (AAoaLootEntity* E : Own) { E->SetActorLocation(Here + FVector(100.f, 0.f, 0.f)); }
	auto Find = [&](double Time) { return F.Manager->FindForCollection(Here, F.OwnerId, Time, *F.GetInv()); };
	TestTrue(TEXT("item alheio mais perto nao oculta o proprio"), Own.Contains(Find(3.0)));
	TestNull(TEXT("expirado ignorado antes da limpeza"), Find(Own[0]->ExpireAtSeconds));
	for (AAoaLootEntity* E : Own) { E->SetActorLocation(Here + FVector(1000.f, 0.f, 0.f)); }
	TestNull(TEXT("item fora de alcance ignorado"), Find(4.0));
	F.End();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot13Spawn, "AgeOfAether.Loot.LOOT13_RespawnLifecycle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot13Spawn::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager || !F.Player->GetProgression()) { F.End(); return false; }
	AAoaMonsterSpawner* Spawner = F.World->SpawnActor<AAoaMonsterSpawner>(FVector(800.f, 0.f, 0.f), FRotator::ZeroRotator);
	if (!Spawner) { F.End(); return false; }
	Spawner->MonsterDefinition = NewObject<UAoaMonsterDefinition>(Spawner);
	Spawner->MonsterDefinition->XP = 15;
	Spawner->Tags.AddUnique(TEXT("AoaOrigSpawn"));
	Spawner->SpawnSeed = 9876;
	Spawner->MaxAlive = 1;
	AAoaEnemyActor* First = Spawner->SpawnOne();
	if (!First) { F.End(); return false; }
	const int64 XP = F.Player->GetProgression()->GetTotalXP();
	First->GetAttributes()->ApplyFinalDamageFrom(100000, F.Player);
	const int64 Earned = F.Player->GetProgression()->GetTotalXP();
	TestTrue(TEXT("abatimento concede XP"), Earned > XP);
	First->OnEnemyDied.Broadcast(First);
	First->GrantRewardsOnce();
	TestEqual(TEXT("XP uma vez"), F.Player->GetProgression()->GetTotalXP(), Earned);
	TestEqual(TEXT("uma vaga de respawn"), Spawner->GetPendingRespawns(), 1);
	TestTrue(TEXT("cadaver agenda a propria remocao"), First->GetLifeSpan() > 0.f);
	AAoaEnemyActor* Second = Spawner->SpawnOne();
	if (!Second) { F.End(); return false; }
	TestTrue(TEXT("novo inimigo herda tag usada no warp"), Second->ActorHasTag(TEXT("AoaOrigSpawn")));
	TestTrue(TEXT("novo nascimento muda a seed do loot"), Second->LootSeed != First->LootSeed);
	F.End();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaLoot14Options, "AgeOfAether.Loot.LOOT14_EnhancedDrop",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaLoot14Options::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Manager || !F.GetInv()) { F.End(); return false; }
	FGuid Sword;
	FAoaItemEnhancement Mods;
	Mods.UpgradeLevel = 13;
	Mods.Luck = 1;
	Mods.Excellent = 3;
	Mods.EnsureSockets();
	Mods.SocketOptions[2] = 12;
	const FVector Here = F.Player->GetActorLocation();
	TestTrue(TEXT("adiciona espada +13"), F.GetInv()->TryAddEx(TEXT("aoa.espada.aco"), Mods, -1, -1, &Sword).bSuccess);
	const auto Drop = F.Manager->TryDiscard(F.GetInv(), Sword, 1, Here, F.OwnerId, 2.0);
	TestTrue(TEXT("descarta"), Drop.bSuccess);
	AAoaLootEntity* Entity = nullptr;
	for (AAoaLootEntity* Candidate : F.Manager->GetActiveLoot())
	{
		if (Candidate && Candidate->LootId == Drop.LootId) { Entity = Candidate; break; }
	}
	if (!Entity) { F.End(); return false; }
	const auto Pick = F.Manager->TryCollect(Entity, F.GetInv(), Here, F.OwnerId, 3.0);
	TestTrue(TEXT("coleta"), Pick.bSuccess);
	const auto* Item = Pick.InstanceIds.Num() == 1 ? F.GetInv()->FindById(Pick.InstanceIds[0]) : nullptr;
	TestTrue(TEXT("preserva opcoes e socket"), Item && Item->Enhancement.UpgradeLevel == 13 &&
		Item->Enhancement.Luck == 1 && Item->Enhancement.Excellent == 3 && Item->Enhancement.GetSocket(2) == 12);
	F.End();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaMixAtomic, "AgeOfAether.Economy.MixDraft",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaMixAtomic::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.GetInv() || !F.Player->GetWallet()) { F.End(); return false; }
	auto* Inv = F.GetInv();
	auto* Wallet = F.Player->GetWallet();
	TestTrue(TEXT("carteira"), Wallet->TryCredit(20));
	const int64 Start = Wallet->GetBalance();
	FGuid Piece;
	TestTrue(TEXT("ingrediente"), Inv->TryAdd(TEXT("aoa.frag.ardosia"), 1, 0, 0, Piece).bSuccess);
	auto* Draft = AoaMixTransaction::Draft(*Inv);
	TestTrue(TEXT("consome no rascunho"), Draft->TryRemove(Piece, 1).bSuccess);
	TestFalse(TEXT("recusa sem saldo"), AoaMixTransaction::Commit(*Inv, *Draft, Wallet, Start + 1));
	TestTrue(TEXT("inventario e saldo intactos"), Inv->FindById(Piece) && Wallet->GetBalance() == Start);
	TestTrue(TEXT("confirma"), AoaMixTransaction::Commit(*Inv, *Draft, Wallet, 20));
	TestTrue(TEXT("debita uma vez"), !Inv->FindById(Piece) && Wallet->GetBalance() == Start - 20);
	F.End();
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaAssignedStats, "AgeOfAether.Progression.AssignedStats",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaAssignedStats::RunTest(const FString&)
{
	FLootFixture F;
	if (!F.Player || !F.Player->GetAttributes()) { F.End(); return false; }
	F.Player->SetCharacterClassIndex(1);
	F.Player->RestoreCharacterLevel(1);
	TestFalse(TEXT("sem saldo"), F.Player->SpendLevelPoint(0));
	F.Player->RestoreCharacterLevel(2);
	const int32 Budget = F.Player->GetLevelPointBudget();
	const int32 Base = F.Player->GetEffectivePrimaryStats().Strength;
	TestFalse(TEXT("comando exclusivo de DL"), F.Player->SpendLevelPoint(4));
	for (int32 Index = 0; Index < Budget; ++Index) { TestTrue(TEXT("gasta um ponto"), F.Player->SpendLevelPoint(0)); }
	TestFalse(TEXT("nao excede saldo"), F.Player->SpendLevelPoint(1));
	TestEqual(TEXT("forca efetiva"), F.Player->GetEffectivePrimaryStats().Strength, Base + Budget);
	F.Player->SetCharacterClassIndex(6);
	TestEqual(TEXT("RF"), F.Player->GetCharacterClassCode(), FString(TEXT("RF")));
	TestEqual(TEXT("limpa ao mudar de classe"), F.Player->GetAvailableLevelPoints(), F.Player->GetLevelPointBudget());
	F.End();
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
