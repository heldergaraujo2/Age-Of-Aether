// Testes Automation U09.1 - camera 3D confirmada (FollowCustom), movimentacao por clique (caminho real) e regras de input
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	UWorld* MakeU091World(const FString& Name)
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
	void EndU091World(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
	AStaticMeshActor* SpawnU091Cube(UWorld* World, const FVector& Loc, const FVector& Scale)
	{
		AStaticMeshActor* A = World->SpawnActor<AStaticMeshActor>(Loc, FRotator::ZeroRotator);
		if (A)
		{
			A->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
			A->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
			A->SetActorScale3D(Scale);
			A->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		}
		return A;
	}
}

// U091-01: camera F10 (1o toque livre, 2o confirma acompanhando com rotacao/offset relativos preservados); repeticao; F9
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU09101Camera, "AgeOfAether.U091.U09101_CameraFreeConfirmFollowAndF9",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU09101Camera::RunTest(const FString&)
{
	UWorld* World = MakeU091World(TEXT("AoaU091CamWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	UCameraComponent* Cam = Char ? Char->GetCamera() : nullptr;
	USpringArmComponent* Arm = Char ? Char->GetSpringArm() : nullptr;
	TestNotNull(TEXT("char"), Char); TestNotNull(TEXT("camera"), Cam); TestNotNull(TEXT("spring arm"), Arm);
	if (!Char || !Cam || !Arm) { EndU091World(World); return false; }

	TestTrue(TEXT("inicio Follow"), Char->GetCameraMode() == EAoaCameraMode::Follow);
	// F10 1o toque: livre
	Char->ToggleFreeCamera();
	TestTrue(TEXT("F10 1 -> FreeMove"), Char->GetCameraMode() == EAoaCameraMode::FreeMove);
	TestTrue(TEXT("camera desacoplada"), Cam->GetAttachParent() == nullptr);
	Char->DevMoveFreeCamera(FVector(120.f, -80.f, 170.f), FRotator(25.f, -35.f, 0.f));
	const FVector ChosenLoc = Char->GetFreeCameraLocation();
	const FRotator ChosenRot = Char->GetFreeCameraRotation();
	TestTrue(TEXT("camera livre posicionada"), FVector::Dist(Cam->GetComponentLocation(), ChosenLoc) < 0.5f);
	TestTrue(TEXT("rotacao livre alterada"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, ChosenRot.Yaw, 0.5f) && FMath::IsNearlyEqual(Cam->GetComponentRotation().Pitch, ChosenRot.Pitch, 0.5f));

	// F10 2o toque: confirma acompanhando
	Char->ToggleFreeCamera();
	TestTrue(TEXT("F10 2 -> FollowCustom"), Char->GetCameraMode() == EAoaCameraMode::FollowCustom);
	const FVector Offset = Char->GetCustomCameraOffset();
	TestTrue(TEXT("offset relativo = camera - personagem"), FVector::Dist(Offset, ChosenLoc - Char->GetActorLocation()) < 0.5f);
	TestTrue(TEXT("rotacao confirmada"), Char->GetCustomCameraRotation().Equals(ChosenRot, 0.5f));
	Char->Tick(0.05f);
	TestTrue(TEXT("camera no ponto escolhido"), FVector::Dist(Cam->GetComponentLocation(), ChosenLoc) < 1.0f);

	// move o personagem: a camera acompanha mantendo o mesmo offset/rotacao
	const FVector P0 = Char->GetActorLocation();
	Char->SetActorLocation(P0 + FVector(260.f, 140.f, 0.f));
	Char->Tick(0.05f);
	TestTrue(TEXT("acompanha translacao do personagem"), FVector::Dist(Cam->GetComponentLocation(), ChosenLoc + FVector(260.f, 140.f, 0.f)) < 1.5f);
	TestTrue(TEXT("rotacao preservada no movimento"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, ChosenRot.Yaw, 0.2f) && FMath::IsNearlyEqual(Cam->GetComponentRotation().Pitch, ChosenRot.Pitch, 0.2f));

	// personagem muda de direcao: rotacao da camera NAO muda
	Char->SetActorRotation(FRotator(0.f, Char->GetActorRotation().Yaw + 110.f, 0.f));
	Char->Tick(0.05f);
	TestTrue(TEXT("angulo preservado ao mudar direcao do personagem"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, ChosenRot.Yaw, 0.2f));

	// DevMoveFreeCamera ignorado em FollowCustom
	Char->DevMoveFreeCamera(FVector(500.f, 300.f, 0.f), FRotator(0.f, 70.f, 0.f));
	Char->Tick(0.05f);
	TestTrue(TEXT("FollowCustom ignora movimento livre"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, ChosenRot.Yaw, 0.2f) && FVector::Dist(Cam->GetComponentLocation() - Char->GetActorLocation(), Offset) < 2.0f);

	// repete ciclos F10: FollowCustom -> FreeMove (retoma da posicao atual) -> ajuste -> confirma com novos angulo/distancia
	FRotator PrevRot = ChosenRot;
	for (int32 Cycle = 0; Cycle < 3; ++Cycle)
	{
		const FVector PrevLoc = Cam->GetComponentLocation();
		Char->ToggleFreeCamera();
		TestTrue(FString::Printf(TEXT("ciclo %d: F10 -> FreeMove"), Cycle), Char->GetCameraMode() == EAoaCameraMode::FreeMove);
		TestTrue(FString::Printf(TEXT("ciclo %d: continua no ponto atual"), Cycle), FVector::Dist(Cam->GetComponentLocation(), PrevLoc) < 0.5f);
		Char->DevMoveFreeCamera(FVector(0.f, 60.f, 40.f), FRotator(-12.f, 28.f, 0.f));
		Char->ToggleFreeCamera();
		TestTrue(FString::Printf(TEXT("ciclo %d: F10 -> FollowCustom"), Cycle), Char->GetCameraMode() == EAoaCameraMode::FollowCustom);
		const FRotator NewRot = Char->GetCustomCameraRotation();
		TestFalse(FString::Printf(TEXT("ciclo %d: novo angulo aplicado"), Cycle), FMath::IsNearlyEqual(NewRot.Yaw, PrevRot.Yaw, 0.1f));
		const FVector CustomOffset = Char->GetCustomCameraOffset();
		Char->SetActorLocation(Char->GetActorLocation() + FVector(80.f, -70.f, 0.f));
		Char->Tick(0.05f);
		TestTrue(FString::Printf(TEXT("ciclo %d: mantem novo offset"), Cycle), FVector::Dist(Cam->GetComponentLocation() - Char->GetActorLocation(), CustomOffset) < 2.0f);
		TestTrue(FString::Printf(TEXT("ciclo %d: mantem nova rotacao"), Cycle), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, NewRot.Yaw, 0.2f) && FMath::IsNearlyEqual(Cam->GetComponentRotation().Pitch, NewRot.Pitch, 0.2f));
		PrevRot = NewRot;
	}

	// F9 restaura o padrao Follow
	Char->ReturnToFollowCamera();
	TestTrue(TEXT("F9 -> Follow"), Char->GetCameraMode() == EAoaCameraMode::Follow);
	TestTrue(TEXT("camera reacoplada ao spring arm"), Cam->GetAttachParent() == Arm);
	EndU091World(World);
	return true;
}

// U091-02 (U09.4): a camera confirmada NAO se aproxima do personagem perto de obstaculos (offset/rotacao fixos)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU09102CameraCollision, "AgeOfAether.U091.U09102_CameraFollowCustomCollision",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU09102CameraCollision::RunTest(const FString&)
{
	UWorld* World = MakeU091World(TEXT("AoaU091CamColWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("char"), Char);
	if (!Char) { EndU091World(World); return false; }
	UCameraComponent* Cam = Char->GetCamera();
	TestFalse(TEXT("spring arm padrao sem collision test (nao aproxima perto de objetos)"), Char->GetSpringArm() && Char->GetSpringArm()->bDoCollisionTest);
	Char->ToggleFreeCamera();
	// posiciona camera atras do personagem (offset exato -Y, +Z em relacao ao ator)
	const FVector DesiredRel(0.f, -450.f, 110.f);
	const FVector DeltaToDesired = (Char->GetActorLocation() + DesiredRel) - Char->GetFreeCameraLocation();
	const FRotator CurRot = Char->GetFreeCameraRotation();
	Char->DevMoveFreeCamera(DeltaToDesired, FRotator(0.f, -CurRot.Yaw, -CurRot.Pitch));
	const FVector ChosenRel = Char->GetFreeCameraLocation() - Char->GetActorLocation();
	TestTrue(TEXT("offset de teste aplicado"), FVector::Dist(ChosenRel, DesiredRel) < 0.5f);
	Char->ToggleFreeCamera();
	TestTrue(TEXT("FollowCustom"), Char->GetCameraMode() == EAoaCameraMode::FollowCustom);
	Char->Tick(0.05f);
	const FVector FullPos = Char->GetActorLocation() + ChosenRel;
	TestTrue(TEXT("sem obstaculo fica no offset exato"), FVector::Dist(Cam->GetComponentLocation(), FullPos) < 2.0f);

	// parede entre personagem e camera: offset e rotacao NAO mudam (sem zoom/approach involuntario)
	AStaticMeshActor* Wall = SpawnU091Cube(World, Char->GetActorLocation() + FVector(0.f, -220.f, 60.f), FVector(0.5f, 2.0f, 4.0f));
	TestNotNull(TEXT("parede"), Wall);
	for (int32 i = 0; i < 6; ++i) { Char->Tick(0.05f); }
	TestTrue(TEXT("camera mantem o offset exato mesmo com obstaculo entre ela e o personagem"), FVector::Dist(Cam->GetComponentLocation(), FullPos) < 2.0f);
	TestTrue(TEXT("camera nao se aproxima do personagem"), FVector::Dist(Cam->GetComponentLocation(), Char->GetActorLocation()) > FVector::Dist(FullPos, Char->GetActorLocation()) - 5.f);
	TestTrue(TEXT("rotacao mantida"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, Char->GetCustomCameraRotation().Yaw, 0.2f));

	// move o personagem ao lado da parede: camera continua acompanhando com offset constante
	const FVector P0 = Char->GetActorLocation();
	Char->SetActorLocation(P0 + FVector(0.f, -180.f, 0.f));
	Char->Tick(0.05f);
	TestTrue(TEXT("acompanha mantendo offset constante perto do obstaculo"), FVector::Dist(Cam->GetComponentLocation(), Char->GetActorLocation() + ChosenRel) < 2.0f);
	World->DestroyActor(Wall);
	EndU091World(World);
	return true;
}

// U091-03: movimentacao por clique - segue caminho real (sem teletransporte), para no destino, atualiza caminho, anima
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU09103ClickMove, "AgeOfAether.U091.U09103_ClickPathFollowStopInterrupt",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU09103ClickMove::RunTest(const FString&)
{
	UWorld* World = MakeU091World(TEXT("AoaU091MoveWorld"));
	if (!World) { return false; }
	// piso para o CharacterMovement (mundo transitorio nao tem piso)
	SpawnU091Cube(World, FVector(0.f, 0.f, -50.f), FVector(120.f, 120.f, 1.f));
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("char"), Char);
	if (!Char) { EndU091World(World); return false; }
	UCharacterMovementComponent* MC = Char->GetCharacterMovement();
	MC->bRunPhysicsWithNoController = true;
	MC->SetDefaultMovementMode();
	for (int32 i = 0; i < 10; ++i) { World->Tick(LEVELTICK_All, 0.05f); MC->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.05f); }
	const FVector Settled = Char->GetActorLocation();
	TestTrue(TEXT("personagem apoiado no piso transitorio"), Settled.Z > 80.f && Settled.Z < 120.f);

	// sem NavMesh no mundo transitorio: RequestMoveToLocation valida e recusa (nao teletransporta)
	const bool bNavMove = Char->RequestMoveToLocation(FVector(400.f, 0.f, Settled.Z), true);
	TestFalse(TEXT("sem NavMesh o pedido e recusado"), bNavMove);
	TestFalse(TEXT("nao entrou em movimento por clique"), Char->IsClickMoving());
	TestTrue(TEXT("posicao intacta apos recusa"), FVector::Dist2D(Char->GetActorLocation(), Settled) < 1.0f);

	// caminho real de 3 pontos (hook de teste injeta PathPoints): o seguidor usa AddMovementInput (sem teleporte)
	TArray<FVector> Path1;
	Path1.Add(Settled);
	Path1.Add(FVector(Settled.X, Settled.Y + 320.f, Settled.Z));
	Path1.Add(FVector(Settled.X + 260.f, Settled.Y + 320.f, Settled.Z));
	Char->DevSetClickPath(Path1);
	TestTrue(TEXT("em movimento por caminho"), Char->IsClickMoving());
	FVector Prev = Char->GetActorLocation();
	bool bMovedThroughInput = false, bSawMoveAnim = false, bSawRunClip = false;
	float MaxStep = 0.f;
	for (int32 i = 0; i < 120 && Char->IsClickMoving(); ++i)
	{
		World->Tick(LEVELTICK_All, 0.05f);
		MC->TickComponent(0.05f, LEVELTICK_All, nullptr);
		Char->Tick(0.05f);
		const FVector Now = Char->GetActorLocation();
		const float Step = FVector::Dist2D(Prev, Now);
		MaxStep = FMath::Max(MaxStep, Step);
		if (Step > 0.5f && Step < 40.f) { bMovedThroughInput = true; }
		if (Char->GetAnimState() == EAoaAnimState::Move) { bSawMoveAnim = true; }
		// Revisao 03: fora da safe zone sem arma usa corrida neutra (Act025); em safe zone, caminhada ereta (Act015/016).
		if (Char->GetCurrentClipName().Contains(TEXT("Act06")) || Char->GetCurrentClipName().Contains(TEXT("Act01")) ||
			Char->GetCurrentClipName().Contains(TEXT("Act025")) || Char->GetCurrentClipName().Contains(TEXT("Act015")) || Char->GetCurrentClipName().Contains(TEXT("Act016"))) { bSawRunClip = true; }
		Prev = Now;
	}
	const FVector End = Char->GetActorLocation();
	TestFalse(TEXT("parou ao alcancar o destino"), Char->IsClickMoving());
	TestTrue(TEXT("chegou ao destino final (caminho percorrido)"), FVector::Dist2D(End, FVector(Settled.X + 260.f, Settled.Y + 320.f, Settled.Z)) <= 45.f);
	TestTrue(TEXT("movimento por passos reais (nao teletransporte)"), bMovedThroughInput && MaxStep < 45.f);
	TestTrue(TEXT("transicao para animacao de movimento"), bSawMoveAnim && bSawRunClip);
	TestTrue(TEXT("parou no destino (velocidade ~0)"), Char->GetVelocity().Size2D() < 5.f);
	Char->Tick(0.05f);
	TestEqual(TEXT("volta a Idle apos parar"), (int32)Char->GetAnimState(), (int32)EAoaAnimState::Idle);
	// rotacao do personagem na direcao do movimento final (+X)
	const float Yaw = Char->GetActorRotation().Yaw;
	TestTrue(TEXT("personagem rotacionado na direcao do movimento"), FMath::Abs(FRotator::NormalizeAxis(Yaw)) < 25.f);

	// novo clique interrompe/atualiza o caminho: primeiro destino ao norte, depois destino a leste
	TArray<FVector> PathA;
	PathA.Add(End);
	PathA.Add(FVector(End.X, End.Y + 600.f, End.Z));
	Char->DevSetClickPath(PathA);
	for (int32 i = 0; i < 8; ++i) { World->Tick(LEVELTICK_All, 0.05f); MC->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.05f); }
	TestTrue(TEXT("em movimento para o primeiro destino"), Char->GetActorLocation().Y > End.Y + 10.f);
	TArray<FVector> PathB;
	PathB.Add(Char->GetActorLocation());
	PathB.Add(FVector(Char->GetActorLocation().X + 420.f, Char->GetActorLocation().Y, End.Z));
	Char->DevSetClickPath(PathB);
	TestTrue(TEXT("novo caminho ativo"), Char->IsClickMoving());
	for (int32 i = 0; i < 100 && Char->IsClickMoving(); ++i) { World->Tick(LEVELTICK_All, 0.05f); MC->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.05f); }
	const FVector End2 = Char->GetActorLocation();
	TestFalse(TEXT("parou no segundo destino"), Char->IsClickMoving());
	TestTrue(TEXT("seguiu para o novo destino (leste)"), FMath::Abs(End2.X - (End.X + 420.f)) <= 50.f);
	TestTrue(TEXT("nao continuou para o destino antigo"), End2.Y < End.Y + 160.f);
	EndU091World(World);
	return true;
}

// U091-04: WASD nao movimenta o personagem normal; em FreeMove WASD move apenas a camera livre; morto/freecam recusam clique
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU09104InputRules, "AgeOfAether.U091.U09104_WasdOnlyFreeCamAndClickRules",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU09104InputRules::RunTest(const FString&)
{
	UWorld* World = MakeU091World(TEXT("AoaU091InputWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("char"), Char);
	if (!Char) { EndU091World(World); return false; }
	UCameraComponent* Cam = Char->GetCamera();

	// Follow: WASD nao gera input de movimento do personagem
	Char->ConsumeMovementInputVector();
	Char->DebugMoveForward(1.f);
	Char->DebugMoveRight(1.f);
	TestTrue(TEXT("WASD ignorado no modo de jogo normal"), Char->ConsumeMovementInputVector().IsNearlyZero());

	// FreeMove: WASD move a camera livre e nao o personagem
	Char->ToggleFreeCamera();
	TestTrue(TEXT("FreeMove ativo"), Char->GetCameraMode() == EAoaCameraMode::FreeMove);
	const FVector CamBefore = Cam->GetComponentLocation();
	const FVector CharBefore = Char->GetActorLocation();
	Char->DebugMoveForward(1.f);
	Char->DebugMoveRight(0.5f);
	Char->Tick(0.1f);
	TestTrue(TEXT("WASD move a camera livre"), FVector::Dist(Cam->GetComponentLocation(), CamBefore) > 20.f);
	TestEqual(TEXT("personagem nao se move no modo camera livre"), FVector::Dist(Char->GetActorLocation(), CharBefore), 0.0);
	TestTrue(TEXT("WASD nao gera input no personagem durante FreeMove"), Char->ConsumeMovementInputVector().IsNearlyZero());

	// clique em FreeMove nao movimenta
	TArray<FVector> P; P.Add(Char->GetActorLocation()); P.Add(Char->GetActorLocation() + FVector(200.f, 0.f, 0.f));
	Char->DevSetClickPath(P);
	Char->Tick(0.05f);
	TestFalse(TEXT("clique/movimento cancelado no modo camera livre"), Char->IsClickMoving());

	// F10 confirma -> FollowCustom; F9 -> Follow
	Char->ToggleFreeCamera();
	TestTrue(TEXT("F10 confirma -> FollowCustom"), Char->GetCameraMode() == EAoaCameraMode::FollowCustom);
	Char->ReturnToFollowCamera();
	TestTrue(TEXT("F9 -> Follow"), Char->GetCameraMode() == EAoaCameraMode::Follow);

	// morto nao aceita RequestMoveToLocation
	Char->GetAttributes()->ApplyIncomingDamage(100000);
	TestTrue(TEXT("personagem morto"), Char->IsPlayerDead());
	TestFalse(TEXT("morto nao inicia caminhada"), Char->RequestMoveToLocation(FVector(100.f, 0.f, 100.f), false));
	TestFalse(TEXT("morto nao segue caminho"), Char->IsClickMoving());
	EndU091World(World);
	return true;
}

#endif
