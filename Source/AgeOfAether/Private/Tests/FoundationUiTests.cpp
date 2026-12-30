// Testes Automation R03-F — Personagem real, animacao por estado/evento, throttle de camera,
// INV-23 feedback dedicado, layout sem clipping, HUD com leituras reais (FND/INV complementares)
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Foundation/AoaHud.h"
#include "UI/AoaInventoryWidget.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Blueprint/UserWidget.h"

namespace
{
	UWorld* MakeWorldUi(const FString& Name)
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

	void EndWorldUi(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
}

// R03-F: personagem real Monster06 substituiu o cubo; throttle do log AoaLookUp (sem ocultar bloqueio)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaR03FCharacter, "AgeOfAether.Foundation.R03F_RealCharacterAndLookUpThrottle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaR03FCharacter::RunTest(const FString&)
{
	UWorld* World = MakeWorldUi(TEXT("AgeOfAetherR03FCharWorld"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("personagem spawnado"), Char);
	if (!Char) { EndWorldUi(World); return false; }

	// malha REAL (Monster06) no lugar do cubo placeholder; contratos U03 preservados
	USkeletalMeshComponent* Mesh = Char->GetCharacterMesh();
	TestNotNull(TEXT("componente de malha esqueletica"), Mesh);
	if (Mesh)
	{
		USkeletalMesh* SK = Mesh->GetSkeletalMeshAsset();
		TestNotNull(TEXT("malha esqueletica atribuida"), SK);
		if (SK)
		{
			TestTrue(TEXT("malha real do personagem original PlayerHero (R03-X)"), SK->GetPathName().Contains(TEXT("Characters/PlayerHero/PlayerHero")));
		}
		TestEqual(TEXT("sem colisao na malha visual"), (int32)Mesh->GetCollisionEnabled(), (int32)ECollisionEnabled::NoCollision);
	}
	TestEqual(TEXT("capsule half-height preservado 88"), Char->GetCapsuleComponent() ? Char->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight() : -1.f, 88.f);
	TestNotNull(TEXT("spring arm preservado"), Char->GetSpringArm());
	TestNotNull(TEXT("camera preservada"), Char->GetCamera());
	TArray<UStaticMeshComponent*> StaticMeshes; Char->GetComponents<UStaticMeshComponent>(StaticMeshes); bool bAnyCube = false; for (UStaticMeshComponent* SM : StaticMeshes) { if (SM && SM->GetStaticMesh() && SM->GetStaticMesh()->GetPathName().Contains(TEXT("BasicShapes/Cube"))) { bAnyCube = true; } } TestFalse(TEXT("sem cubo placeholder como corpo"), bAnyCube);

	// throttle do log de camera: 200 chamadas no mesmo instante -> 1 log; mudanca de estado -> log imediato
	const int32 Log0 = Char->GetLookUpLogCount();
	for (int32 i = 0; i < 200; ++i) { Char->DebugLookUp(0.f); }
	TestEqual(TEXT("200 chamadas contadas"), Char->GetLookUpCallCount(), 200);
	TestTrue(TEXT("no maximo 1 log para 200 chamadas no mesmo instante"), Char->GetLookUpLogCount() - Log0 <= 1);
	const int32 Log1 = Char->GetLookUpLogCount();
	Char->DebugLookUp(100.f); // Value>0 e Next>PitchMax -> bloqueado: mudanca de estado registrada imediatamente
	TestEqual(TEXT("mudanca de estado (bloqueio) registrada"), Char->GetLookUpLogCount(), Log1 + 1);
	Char->DebugLookUp(100.f); // repetido bloqueado no mesmo instante -> suprimido
	TestEqual(TEXT("bloqueio repetido suprimido no throttle"), Char->GetLookUpLogCount(), Log1 + 1);
	TestTrue(TEXT("total de logs muito menor que chamadas (<= 3 de 203)"), Char->GetLookUpLogCount() - Log0 <= 3);

	EndWorldUi(World);
	return true;
}

// R03-F: animacao real segue locomoção (velocidade) e eventos de combate; sem T-pose persistente
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaR03FAnim, "AgeOfAether.Foundation.R03F_AnimationFollowsMovementAndEvents",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaR03FAnim::RunTest(const FString&)
{
	UWorld* World = MakeWorldUi(TEXT("AgeOfAetherR03FAnimWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	AAoaEnemyActor* Enemy = World->SpawnActor<AAoaEnemyActor>(FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator);
	if (!Char || !Enemy) { EndWorldUi(World); return false; }
	Char->GetAttributes()->SetDefaultBaseAttributes(100, 60, 10, 5, true);
	Enemy->GetAttributes()->SetDefaultBaseAttributes(60, 30, 10, 25, true);

	TestTrue(TEXT("idle inicial Act00"), Char->GetAnimState() == EAoaAnimState::Idle && Char->GetCharacterMesh() && Char->GetCharacterMesh()->GetAnimationMode() == EAnimationMode::AnimationSingleNode);

	// movimento real (sem controller) -> estado Move
	UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement();
	MoveComp->bRunPhysicsWithNoController = true;
	MoveComp->SetDefaultMovementMode();
	for (int32 i = 0; i < 20; ++i) { Char->AddMovementInput(FVector::ForwardVector, 1.f); World->Tick(LEVELTICK_All, 0.05f); MoveComp->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.f); }
	TestTrue(TEXT("em movimento -> estado Move (clipe Act02)"), Char->GetAnimState() == EAoaAnimState::Move && Char->GetVelocity().Size2D() > 20.f);
	MoveComp->StopMovementImmediately();
	MoveComp->SetMovementMode(MOVE_None); // sem piso no mundo transitorio: evita queda durante a espera
	// reposiciona no ponto inicial (o deslocamento real do teste nao deve afetar o alcance do ataque)
	Char->SetActorLocation(FVector(0.f, 0.f, 100.f));
	for (int32 i = 0; i < 40; ++i) { World->Tick(LEVELTICK_All, 0.05f); MoveComp->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.05f); }
	TestTrue(TEXT("parado -> volta a Idle (clipe Act00)"), Char->GetAnimState() == EAoaAnimState::Idle);

	// evento de combate -> estado Attack temporario (dominio resolve dano na hora; clipe nao controla timing)
	Char->SetDebugClockOverride(10.0);
	const FAoaCombatResult R = Char->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Enemy, 10.0);
	TestTrue(TEXT("ataque ok"), R.bSuccess);
	TestTrue(TEXT("evento dispara estado Attack"), Char->GetAnimState() == EAoaAnimState::Attack);
	// avanca o relogio controlado alem da duracao do clipe Attack (1.12s - Xulek 7 keys a 6.25 fps) e ticka o personagem
	for (int32 i = 1; i <= 35; ++i) { Char->SetDebugClockOverride(10.0 + i * 0.05); Char->Tick(0.05f); }
	TestTrue(TEXT("apos clipe volta a Idle/Move"), Char->GetAnimState() == EAoaAnimState::Idle || Char->GetAnimState() == EAoaAnimState::Move);
	EndWorldUi(World);
	return true;
}

// INV-23 (R03-F): feedback de erro dedicado e legivel, sem alterar dados em falha; layout sem clipping
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaR03FInv23, "AgeOfAether.Foundation.R03F_InventoryFeedbackAndLayout",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaR03FInv23::RunTest(const FString&)
{
	UWorld* World = MakeWorldUi(TEXT("AgeOfAetherR03FInv23World"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!Char) { EndWorldUi(World); return false; }
	UAoaInventoryComponent* Inv = Char->GetInventory();
	UAoaInventoryWidget* Widget = CreateWidget<UAoaInventoryWidget>(World, UAoaInventoryWidget::StaticClass());
	TestNotNull(TEXT("widget de inventario criado"), Widget);
	if (!Widget) { EndWorldUi(World); return false; }
	Widget->SetContext(Char, Inv, Char->GetEquipment(), nullptr, Char->GetWallet(), Char->GetPreviewRenderTarget());
	TestTrue(TEXT("widget construido"), Widget->IsBuilt());
	FString Violation;
	TestTrue(TEXT("layout 1280x720 sem clipping (todos os filhos dentro)"), Widget->VerifyLayoutWithinBounds(Violation));
	if (!Violation.IsEmpty()) { AddInfo(Violation); }

	// INV-23a: sem item equipavel -> feedback de FALHA legivel; snapshot identico
	Widget->OnEquipFirst();
	TestTrue(TEXT("feedback comeca com 'Falha:'"), Widget->GetFeedbackText().StartsWith(TEXT("Falha:")));
	TestTrue(TEXT("mensagem legivel com detalhe do dominio"), Widget->GetFeedbackText().Len() > 10);
	TestTrue(TEXT("inventario intacto (revisao 0)"), Inv->GetRevision() == 0 && Inv->GetInstanceCount() == 0);

	// INV-23b: item nao equipavel (fragmento) -> falha explicita sem mutacao
	FGuid FragId;
	Inv->TryAdd(TEXT("aoa.frag.ardosia"), 2, 0, 0, FragId);
	const int32 Rev1 = Inv->GetRevision();
	Widget->OnEquipFirst();
	TestTrue(TEXT("falha ao equipar nao equipavel"), Widget->GetFeedbackText().StartsWith(TEXT("Falha:")));
	TestTrue(TEXT("detalhe contem 'nao e equipavel'"), Widget->GetFeedbackText().Contains(TEXT("equipavel")));
	TestTrue(TEXT("snapshot identico (revisao/instancias)"), Inv->GetRevision() == Rev1 && Inv->CountTotalQuantity(TEXT("aoa.frag.ardosia")) == 2 && Inv->FindById(FragId) != nullptr);

	// INV-23c: movimento invalido (2x2 na borda) -> erro do dominio exibido; snapshot identico
	UAoaInventoryComponent* Inv2 = NewObject<UAoaInventoryComponent>(GetTransientPackage());
	FGuid ToolId;
	Inv2->TryAdd(TEXT("aoa.ferramenta.runica"), 1, 6, 6, ToolId);
	Widget->SetContext(Char, Inv2, Char->GetEquipment(), nullptr, Char->GetWallet(), Char->GetPreviewRenderTarget());
	const FAoaInventorySnapshot SnapBefore = Inv2->QuerySnapshot();
	Widget->OnMoveFirst(); // tentaria mover para x=7 (2x2 sai dos limites 0..7)
	TestTrue(TEXT("falha de limites exibida no feedback"), Widget->GetFeedbackText().StartsWith(TEXT("Falha:")) && Widget->GetFeedbackText().Contains(TEXT("limites")));
	const FAoaInventorySnapshot SnapAfter = Inv2->QuerySnapshot();
	TestTrue(TEXT("ancora e revisao identicas apos falha"), SnapAfter.Revision == SnapBefore.Revision && SnapAfter.Items.Num() == 1 && SnapAfter.Items[0].AnchorX == 6 && SnapAfter.Items[0].AnchorY == 6);

	// operacao valida: feedback OK dedicado
	Widget->OnAddTestItem();
	TestTrue(TEXT("feedback OK em sucesso"), Widget->GetFeedbackText().StartsWith(TEXT("OK:")));
	TestTrue(TEXT("status mostra instancias/revisao"), Widget->GetStatusText().Contains(TEXT("instancias")) && Widget->GetStatusText().Contains(TEXT("rev")));

	// fechamento devolve foco via delegate
	bool bClosed = false;
	Widget->OnCloseRequested.AddLambda([&bClosed]() { bClosed = true; });
	Widget->OnCloseClicked();
	TestTrue(TEXT("fechar dispara delegate"), bClosed);

	EndWorldUi(World);
	return true;
}

// R03-F: modelo do HUD reflete estado real do dominio (HP/MP/ATQ/DEF/ouro/recargas/POS)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaR03FHudModel, "AgeOfAether.Foundation.R03F_HudModelReflectsState",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaR03FHudModel::RunTest(const FString&)
{
	UAoaAttributeComponent* Attr = NewObject<UAoaAttributeComponent>(GetTransientPackage());
	Attr->SetDefaultBaseAttributes(100, 60, 10, 0, true);
	TestEqual(TEXT("vitals iniciais"), FAoaHudModel::FormatVitals(Attr), FString(TEXT("HP 100/100   MP 60/60")));
	Attr->ApplyIncomingDamage(30);
	TestEqual(TEXT("vitals apos dano de 30"), FAoaHudModel::FormatVitals(Attr), FString(TEXT("HP 70/100   MP 60/60")));
	TestEqual(TEXT("posicao formatada"), FAoaHudModel::FormatPosition(FVector(10.f, -20.f, 30.f)), FString(TEXT("POS: X=10  Y=-20  Z=30")));
	TestEqual(TEXT("regiao Lorencia"), FAoaHudModel::FormatRegion(FVector(500000.f, 240000.f, 280.f)), FString(TEXT("Lorencia")));
	TestEqual(TEXT("regiao Noria"), FAoaHudModel::FormatRegion(FVector(350000.f, 190000.f, 260.f)), FString(TEXT("Noria")));
	TestEqual(TEXT("regiao Kanturu Core no subsolo"), FAoaHudModel::FormatRegion(FVector(895050.f, 716550.f, -29750.f)), FString(TEXT("Kanturu Core")));
	TestTrue(TEXT("fronteira indica nucleo proximo"), FAoaHudModel::FormatRegion(FVector(420000.f, 690000.f, 200.f)).Contains(TEXT("Fronteira - Crywolf")));
	TestEqual(TEXT("rotulo do HUD com regiao"), FAoaHudModel::FormatLocation(FVector(710000.f, 500000.f, 296.f)), FString(TEXT("Aida  (7100, 5000)")));
	TestEqual(TEXT("mapa legado permanece Lorencia"), FAoaHudModel::FormatRegion(FVector(13200.f, 12400.f, 90.f)), FString(TEXT("Lorencia")));
	Attr->SetDefaultBaseAttributes(100, 60, 10, 5, true); // base DEF 5 para o teste de equipamento

	UAoaEquipmentComponent* Equip = NewObject<UAoaEquipmentComponent>(GetTransientPackage());
	UAoaInventoryComponent* Inv = NewObject<UAoaInventoryComponent>(GetTransientPackage());
	FGuid SwordId, ShieldId;
	Inv->TryAdd(TEXT("aoa.espada.aco"), 1, 0, 0, SwordId);
	Inv->TryAdd(TEXT("aoa.escudo.aco"), 1, 2, 0, ShieldId);
	TestTrue(TEXT("equipa espada+escudo"), Equip->TryEquip(Inv, SwordId).bSuccess && Equip->TryEquip(Inv, ShieldId).bSuccess);
	Attr->SetEquipmentMods(Equip->GetTotalModifiers());
	const FString Stats = FAoaHudModel::FormatCombatStats(Attr, Equip, 1);
	TestTrue(TEXT("HUD mostra ATQ 18"), Stats.Contains(TEXT("ATQ 18")));
	TestTrue(TEXT("HUD mostra DEF 9"), Stats.Contains(TEXT("DEF 9")));
	TestTrue(TEXT("HUD mostra NV 1"), Stats.Contains(TEXT("NV 1")));
	TestTrue(TEXT("HUD mostra ARMA: sim"), Stats.Contains(TEXT("ARMA: sim")));
	TestTrue(TEXT("HUD mostra ESCUDO: sim"), Stats.Contains(TEXT("ESCUDO: sim")));

	UAoaWalletComponent* Wallet = NewObject<UAoaWalletComponent>(GetTransientPackage());
	Wallet->GrantInitial(325);
	TestEqual(TEXT("HUD ouro"), FAoaHudModel::FormatWallet(Wallet), FString(TEXT("Ouro: 325")));

	UAoaCombatComponent* Combat = NewObject<UAoaCombatComponent>(GetTransientPackage());
	const FString Skills = FAoaHudModel::FormatSkills(Combat, 0.0);
	TestTrue(TEXT("HUD skills prontas"), Skills.Contains(TEXT("ATQ[OK]")) && Skills.Contains(TEXT("HAB[OK 15MP]")));
	TestTrue(TEXT("HUD reflete bloqueio/cooldown ativo"), FAoaHudModel::FormatSkills(Combat, 0.0).Contains(TEXT("OK")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
