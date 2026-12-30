// Testes Automation C++ — Age of Aether (MISSAO_01_REV02 U02c)
// Prefixo estavel: AgeOfAether.Foundation.*
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"

// Contrato de grade 8x8 (mesma convencao usada pelo futuro inventario U04):
// coordenadas 0-based 0..7, index linear = y*8+x (0..63).
static bool AoaCellValid(int32 X, int32 Y)
{
	return X >= 0 && X < 8 && Y >= 0 && Y < 8;
}

static int32 AoaCellIndex(int32 X, int32 Y)
{
	return Y * 8 + X;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAgeOfAetherGridIndexTest, "AgeOfAether.Foundation.GridIndex",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAgeOfAetherGridIndexTest::RunTest(const FString& Parameters)
{
	// Mapeamento linear esperado
	TestEqual(TEXT("(0,0)->0"), AoaCellIndex(0, 0), 0);
	TestEqual(TEXT("(7,0)->7"), AoaCellIndex(7, 0), 7);
	TestEqual(TEXT("(0,7)->56"), AoaCellIndex(0, 7), 56);
	TestEqual(TEXT("(7,7)->63"), AoaCellIndex(7, 7), 63);

	// Validacao de faixa (proibe fora dos limites)
	TestTrue(TEXT("(0,0) valido"), AoaCellValid(0, 0));
	TestTrue(TEXT("(7,7) valido"), AoaCellValid(7, 7));
	TestFalse(TEXT("x=8 invalido"), AoaCellValid(8, 0));
	TestFalse(TEXT("y=-1 invalido"), AoaCellValid(0, -1));
	TestFalse(TEXT("x=-1 invalido"), AoaCellValid(-1, 0));

	// Unicidade: 64 celulas mapeiam para 64 indices distintos
	bool Seen[64] = {};
	bool Unique = true;
	for (int32 Y = 0; Y < 8; ++Y)
	{
		for (int32 X = 0; X < 8; ++X)
		{
			const int32 Idx = AoaCellIndex(X, Y);
			if (Idx < 0 || Idx > 63 || Seen[Idx]) { Unique = false; }
			Seen[Idx] = true;
		}
	}
	TestTrue(TEXT("64 indices unicos 0..63"), Unique);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAgeOfAetherWorldSpawnTest, "AgeOfAether.Foundation.WorldSpawn",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAgeOfAetherWorldSpawnTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AgeOfAetherTestWorld"));
	TestNotNull(TEXT("mundo de teste criado"), World);
	if (World == nullptr)
	{
		return false;
	}

	FWorldContext& WorldContext = GEngine->CreateNewWorldContext(EWorldType::Game);
	WorldContext.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	AActor* Actor = World->SpawnActor<AActor>(AActor::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	TestNotNull(TEXT("ator spawnado no mundo"), Actor);
	if (Actor != nullptr)
	{
		TestTrue(TEXT("ator e valido"), IsValid(Actor));
		TestTrue(TEXT("ator esta no mundo correto"), Actor->GetWorld() == World);
	}

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

// FND (U03): contrato do GameMode — pawn e HUD padrao do sandbox
#include "Foundation/AoaGameMode.h"
#include "Foundation/AoaHud.h"
#include "Character/AoaCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/CollisionProfile.h"
#include "Components/BoxComponent.h"
#include "GameFramework/WorldSettings.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAgeOfAetherGameModeContractTest, "AgeOfAether.Foundation.GameModeContract",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAgeOfAetherGameModeContractTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AgeOfAetherGMWorld"));
	TestNotNull(TEXT("mundo criado"), World);
	if (World == nullptr)
	{
		return false;
	}
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
	Ctx.SetCurrentWorld(World);
	World->InitializeActorsForPlay(FURL());

	AAoaGameMode* GM = World->SpawnActor<AAoaGameMode>(FVector::ZeroVector, FRotator::ZeroRotator);
	TestNotNull(TEXT("GameMode spawnado"), GM);
	if (GM != nullptr)
	{
		TestEqual(TEXT("pawn padrao e AAoaCharacter"), (UClass*)GM->DefaultPawnClass, (UClass*)AAoaCharacter::StaticClass());
		TestEqual(TEXT("HUD padrao e AAoaHud"), (UClass*)GM->HUDClass, (UClass*)AAoaHud::StaticClass());
	}

	// Pawn com contrato de camera/movimento
	AAoaCharacter* Pawn = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("pawn spawnado"), Pawn);
	if (Pawn != nullptr)
	{
		TestNotNull(TEXT("CharacterMovement presente"), Pawn->GetCharacterMovement());
		TestNotNull(TEXT("SpringArm presente"), Pawn->GetSpringArm());
		TestNotNull(TEXT("Camera presente"), Pawn->GetCamera());
		if (Pawn->GetSpringArm() != nullptr)
		{
			TestEqual(TEXT("distancia da camera igual ao parametro"), Pawn->GetSpringArm()->TargetArmLength, Pawn->CameraDistance);
			TestFalse(TEXT("U09.4: camera sem collision test (nao se aproxima do personagem perto de objetos)"), Pawn->GetSpringArm()->bDoCollisionTest);
		}
		TestEqual(TEXT("limite inferior de pitch"), Pawn->CameraPitchMin, -40.f);
		TestEqual(TEXT("limite superior de pitch"), Pawn->CameraPitchMax, 80.f);
		TestTrue(TEXT("velocidade de caminhada coerente"), Pawn->WalkSpeed > 0.f && Pawn->GetCharacterMovement()->MaxWalkSpeed == Pawn->WalkSpeed);
	}

	World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

// FND-02/03 (contrato): deslocamento responde a input e para ao retirar
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAgeOfAetherMovementTest, "AgeOfAether.Foundation.Movement",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FAgeOfAetherMovementTest::RunTest(const FString& Parameters)
{
	UWorld* World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("AgeOfAetherMoveWorld"));
	TestNotNull(TEXT("mundo criado"), World);
	if (World == nullptr)
	{
		return false;
	}
	FWorldContext& Ctx = GEngine->CreateNewWorldContext(EWorldType::Game);
	Ctx.SetCurrentWorld(World);
	World->AddToRoot(); // evita GC durante o teste (padrao do teste oficial da engine)
	World->InitializeActorsForPlay(FURL());
	// Despacho oficial de BeginPlay (padrao: AnimInstanceUninitializeTests.cpp da engine)
	World->GetWorldSettings()->NotifyBeginPlay();

	// Piso de teste via UBoxComponent (colisao primitiva confiavel, sem depender de
	// cooking de malha) — caixa 100m x 100m x 1m com topo em z=0
	AActor* Floor = World->SpawnActor<AActor>(FVector::ZeroVector, FRotator::ZeroRotator);
	TestNotNull(TEXT("piso spawnado"), Floor);
	if (Floor != nullptr)
	{
		UBoxComponent* Box = NewObject<UBoxComponent>(Floor, TEXT("FloorBox"));
		Floor->SetRootComponent(Box);
		Box->SetBoxExtent(FVector(5000.f, 5000.f, 50.f));
		Box->SetWorldLocation(FVector(0.f, 0.f, -50.f));
		Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
		Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Box->SetMobility(EComponentMobility::Static);
		Box->RegisterComponent();
		TestTrue(TEXT("piso com colisao ativa"), Box->GetCollisionEnabled() != ECollisionEnabled::NoCollision);
	}

	AAoaCharacter* Pawn = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("pawn spawnado"), Pawn);
	if (Pawn == nullptr)
	{
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
		return false;
	}

	AddInfo(FString::Printf(TEXT("begunPlay: world=%d pawn=%d floor=%d"),
		(int32)World->HasBegunPlay(), (int32)Pawn->HasActorBegunPlay(), (int32)Floor->HasActorBegunPlay()));
	UCharacterMovementComponent* MoveComp = Pawn->GetCharacterMovement();

	// Sem controller local (teste headless), o input so e aplicado em
	// ControlledCharacterMove se bRunPhysicsWithNoController=true (flag oficial da engine;
	// em PIE o pawn e localmente controlado e IsLocallyControlled() ja satisfaz).
	MoveComp->bRunPhysicsWithNoController = true;
	// Inicia a fisica de movimento (sem controller a engine nao chama isto em
	// PostInitializeComponents: bRunPhysicsWithNoController=false — causa raiz do modo None)
	MoveComp->SetDefaultMovementMode();

	// Assentar no piso (World->Tick + tick explicito do componente de movimento)
	for (int32 i = 0; i < 40; ++i)
	{
		World->Tick(LEVELTICK_All, 0.05f);
		MoveComp->TickComponent(0.05f, LEVELTICK_All, nullptr);
	}
	const FVector Start = Pawn->GetActorLocation();
	// Capsule default: half-height 88cm → centro repousa em ~z=88 sobre piso em z=0
	AddInfo(FString::Printf(TEXT("aposado: Z=%.1f mode=%d (esperado ~88/Walking=1)"), Start.Z, (int32)MoveComp->MovementMode));
	TestTrue(TEXT("pawn aposado no piso apos assentar"), Start.Z > 60.f && Start.Z < 110.f);

	Pawn->AddMovementInput(FVector::ForwardVector, 1.f);
	const FVector PendingAfterAdd = Pawn->GetPendingMovementInputVector();
	AddInfo(FString::Printf(TEXT("input pendente apos add: (%.2f,%.2f,%.2f)"), PendingAfterAdd.X, PendingAfterAdd.Y, PendingAfterAdd.Z));
	for (int32 i = 0; i < 20; ++i)
	{
		Pawn->AddMovementInput(FVector::ForwardVector, 1.f); // tecla segurada (input por tick)
		World->Tick(LEVELTICK_All, 0.05f);
		MoveComp->TickComponent(0.05f, LEVELTICK_All, nullptr);
	}
	const FVector AfterMove = Pawn->GetActorLocation();
	const FVector PendingAfterMove = Pawn->GetPendingMovementInputVector();
	AddInfo(FString::Printf(TEXT("movido: X %.1f -> %.1f (Z=%.1f, movementMode=%d)"), Start.X, AfterMove.X, AfterMove.Z, (int32)MoveComp->MovementMode));
	AddInfo(FString::Printf(TEXT("vel=(%.1f,%.1f,%.1f) pendAposLoop=(%.1f,%.1f,%.1f)"), MoveComp->Velocity.X, MoveComp->Velocity.Y, MoveComp->Velocity.Z, PendingAfterMove.X, PendingAfterMove.Y, PendingAfterMove.Z));
	TestTrue(TEXT("movimento com input deslocou para frente (X aumentou)"), AfterMove.X > Start.X + 10.f);

	// Sem input: apos amortecimento a posicao estabiliza (sem phantom input)
	Pawn->GetCharacterMovement()->StopMovementImmediately();
	const FVector StopA = Pawn->GetActorLocation();
	for (int32 i = 0; i < 30; ++i)
	{
		World->Tick(LEVELTICK_All, 0.05f);
		MoveComp->TickComponent(0.05f, LEVELTICK_All, nullptr);
	}
	const FVector StopB = Pawn->GetActorLocation();
	TestTrue(TEXT("sem input o deslocamento horizontal estabiliza"), FMath::Abs(StopB.X - StopA.X) < 5.f);

	World->EndPlay(EEndPlayReason::Quit); // par com NotifyBeginPlay
	World->RemoveFromRoot(); // pareamento do AddToRoot do teste
World->DestroyWorld(false);
	GEngine->DestroyWorldContext(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
