// Testes Automation U13 - Performance runtime + camera pitch seguro + pacote completo de animacoes originais (U11)
#include "Misc/AutomationTest.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Character/AoaCharacter.h"
#include "Character/AoaVisualCatalog.h"
#include "Performance/AoaPerfSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Engine/SkeletalMesh.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaItemTypes.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"

namespace
{
	UWorld* MakeU13World(const FString& Name)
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
	void EndU13World(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU13Perf, "AgeOfAether.U13.Performance_AmostragemFPS",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU13Perf::RunTest(const FString&)
{
	UWorld* World = MakeU13World(TEXT("AoaU13PerfWorld"));
	if (!World) { return false; }
	UAoaPerfSubsystem* Perf = World->GetSubsystem<UAoaPerfSubsystem>();
	TestNotNull(TEXT("subsistema de performance"), Perf);
	if (!Perf) { EndU13World(World); return false; }
	Perf->SetRecordingEnabled(false);
	Perf->ResetSamples();
	for (int32 i = 0; i < 100; ++i) { Perf->RecordFrame(0.016f); }
	TestEqual(TEXT("100 amostras"), Perf->GetSampleCount(), 100);
	TestEqual(TEXT("total frames 100"), Perf->GetTotalFrames(), int64(100));
	TestTrue(TEXT("media ~16ms"), FMath::IsNearlyEqual(Perf->GetAverageFrameMs(), 16.0, 0.01));
	TestTrue(TEXT("FPS medio ~62.5"), FMath::IsNearlyEqual(Perf->GetAverageFPS(), 62.5, 0.1));
	TestTrue(TEXT("pior=melhor=16ms"), FMath::IsNearlyEqual(Perf->GetWorstFrameMs(), 16.0, 0.01) && FMath::IsNearlyEqual(Perf->GetBestFrameMs(), 16.0, 0.01));
	// janela movel de 120: adiciona 220 frames (incluindo 2 frames ruins de 50ms no inicio, que saem da janela depois)
	for (int32 i = 0; i < 220; ++i) { Perf->RecordFrame((i == 20 || i == 21) ? 0.05f : 0.02f); }
	TestEqual(TEXT("janela limitada a 120"), Perf->GetSampleCount(), UAoaPerfSubsystem::WindowSize);
	TestEqual(TEXT("total frames 320"), Perf->GetTotalFrames(), int64(320));
	TestTrue(TEXT("media da janela 20ms"), FMath::IsNearlyEqual(Perf->GetAverageFrameMs(), 20.0, 0.01));
	TestTrue(TEXT("melhor frame 20ms"), FMath::IsNearlyEqual(Perf->GetBestFrameMs(), 20.0, 0.01));
	TestTrue(TEXT("resumo contem campos"), Perf->FormatSummary().Contains(TEXT("avgFPS=50.0")) && Perf->FormatSummary().Contains(TEXT("worstMs=")));
	// 1% low com 120 amostras = pior 1 frame (20ms -> 50fps); com frame ruim 50ms -> 20fps
	Perf->ResetSamples(); Perf->RecordFrame(0.05f);
	for (int32 i = 0; i < 119; ++i) { Perf->RecordFrame(0.01f); }
	TestTrue(TEXT("1% low reflete pior frame"), Perf->GetOnePercentLowFPS() < Perf->GetAverageFPS());
	Perf->ResetSamples();
	TestEqual(TEXT("reset zera"), Perf->GetSampleCount(), 0);
	EndU13World(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU13Camera, "AgeOfAether.U13.Camera_PitchNuncaAbaixoDoPersonagem",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU13Camera::RunTest(const FString&)
{
	UWorld* World = MakeU13World(TEXT("AoaU13CamWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("personagem"), Char);
	if (!Char) { EndU13World(World); return false; }
	if (Char->GetCharacterMovement()) { Char->GetCharacterMovement()->SetComponentTickEnabled(false); }
	// correcao do bug de arrastar camera para baixo do terreno: limite superior de pitch e sempre negativo
	TestTrue(TEXT("limite superior de pitch negativo (camera acima do personagem)"), Char->GetCameraPitchUpperLimit() <= -2.f);
	TestTrue(TEXT("limite superior < 0 (nao permite camera abaixo do centro)"), Char->GetCameraPitchUpperLimit() < 0.f);
	TestTrue(TEXT("limite inferior preservado"), -Char->CameraPitchMax <= -40.f);
	TestTrue(TEXT("distancia padrao original 1700"), FMath::IsNearlyEqual(Char->CameraDistance, 1700.f));
	EndU13World(World);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU13AnimPack, "AgeOfAether.U11.PacoteCompletoAnimacoesOriginais",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU13AnimPack::RunTest(const FString&)
{
	// Cada amostra tem uma velocidade de referência própria. Não derive o esperado do asset.
	struct FSample { int32 Index; float PlaySpeed; };
	const FSample Samples[] = {
		{0, 1.00f}, {1, .28f}, {2, .28f}, {11, .28f}, {15, .38f}, {16, .38f}, {25, .34f},
		{34, .34f}, {38, .60f}, {46, .25f}, {62, .27f}, {63, .30f}, {64, .24f}, {66, .38f},
		{71, .25f}, {142, .24f}, {154, .50f}, {160, .25f}, {184, .69f}, {186, .32f},
		{218, 1.00f}, {283, .16f}
	};
	for (const FSample& Sample : Samples)
	{
		const FString Name = FString::Printf(TEXT("PlayerHero_Act%03d"), Sample.Index);
		TestEqual(TEXT("Nome da acao bruta"), AoaVisualCatalog::DefaultActionName(Sample.Index), Name);
		const FString Path = FString::Printf(TEXT("/Game/AgeOfAether/Characters/PlayerHero/%s.%s"), *Name, *Name);
		UAnimSequence* Anim = LoadObject<UAnimSequence>(nullptr, *Path);
		TestNotNull(*Name, Anim);
		if (Anim)
		{
			TestTrue(*FString::Printf(TEXT("%s duracao"), *Name), Anim->GetPlayLength() > 0.0f);
			TestTrue(*FString::Printf(TEXT("%s taxa base"), *Name),
				FMath::IsNearlyEqual(Anim->RateScale, 25.f * Sample.PlaySpeed / 30.f, 0.00001f));
		}
	}
	for (int32 ClassIndex = 0; ClassIndex < 7; ++ClassIndex)
	{
		const int32 Expected = (ClassIndex == 2 || ClassIndex == 5) ? 2 : 1;
		TestEqual(TEXT("Repouso da familia"), AoaVisualCatalog::NeutralIdleIndex(ClassIndex), Expected);
	}
	const int32 Original[] = { 4, 17, 39, 60, 141, 231, 26, 40, 41, 42, 61, 5, 18, 28, 43, 65, 44, 45 };
	for (int32 I = 0; I < static_cast<int32>(UE_ARRAY_COUNT(Original)); ++I)
	{
		const FString Name = FString::Printf(TEXT("PlayerHero_Act%02d"), I);
		TestEqual(TEXT("Alias da acao original"), AoaVisualCatalog::DefaultActionName(Original[I]), Name);
		const FString Path = FString::Printf(TEXT("/Game/AgeOfAether/Characters/PlayerHero/%s.%s"), *Name, *Name);
		TestNotNull(*Name, LoadObject<UAnimSequence>(nullptr, *Path));
	}
	return true;
}

namespace
{
	AStaticMeshActor* SpawnU13Cube(UWorld* World, const FVector& Loc, const FVector& Scale)
	{
		AStaticMeshActor* A = World ? World->SpawnActor<AStaticMeshActor>(Loc, FRotator::ZeroRotator) : nullptr;
		if (A)
		{
			A->SetMobility(EComponentMobility::Movable);
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"))) { A->GetStaticMeshComponent()->SetStaticMesh(Mesh); }
			A->SetActorScale3D(Scale);
		}
		return A;
	}
}

// U13-03: clique-para-mover contorna obstaculo (parede no caminho) e continua ate o destino
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU13ClickAvoid, "AgeOfAether.U13.Movimento_ContornaObstaculoNoClique",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU13ClickAvoid::RunTest(const FString&)
{
	UWorld* World = MakeU13World(TEXT("AoaU13ClickAvoidWorld"));
	if (!World) { return false; }
	SpawnU13Cube(World, FVector(0.f, 0.f, -50.f), FVector(300.f, 300.f, 1.f));
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!Char) { EndU13World(World); return false; }
	UCharacterMovementComponent* MC = Char->GetCharacterMovement();
	MC->bRunPhysicsWithNoController = true;
	MC->SetDefaultMovementMode();
	for (int32 i = 0; i < 10; ++i) { World->Tick(LEVELTICK_All, 0.05f); MC->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.05f); }
	const FVector Start = Char->GetActorLocation();
	// parede solida entre o personagem e o destino (caminho direto injetado atravessa a parede)
	SpawnU13Cube(World, FVector(Start.X + 260.f, Start.Y, 100.f), FVector(1.2f, 2.0f, 2.0f));
	const FVector Goal(Start.X + 620.f, Start.Y, Start.Z);
	TArray<FVector> Path; Path.Add(Start); Path.Add(Goal);
	Char->DevSetClickPath(Path);
	float MaxAbsY = 0.f;
	for (int32 i = 0; i < 240 && Char->IsClickMoving(); ++i)
	{
		World->Tick(LEVELTICK_All, 0.05f);
		MC->TickComponent(0.05f, LEVELTICK_All, nullptr);
		Char->Tick(0.05f);
		MaxAbsY = FMath::Max(MaxAbsY, FMath::Abs(Char->GetActorLocation().Y - Start.Y));
	}
	const FVector End = Char->GetActorLocation();
	TestTrue(*FString::Printf(TEXT("desviou lateralmente do obstaculo (max |Y|=%.0f)"), MaxAbsY), MaxAbsY > 110.f);
	TestTrue(*FString::Printf(TEXT("nao ficou travado e chegou ao destino (End=(%.0f,%.0f) Goal=(%.0f,%.0f))"), End.X, End.Y, Goal.X, Goal.Y), FVector::Dist2D(End, Goal) <= 60.f);
	TestFalse(TEXT("encerrou o movimento no destino"), Char->IsClickMoving());
	EndU13World(World);
	return true;
}


// U13-04: auditoria corpo base original (Class202) - corpo sem equipamento usa partes Class202 originais,
// equipamentos set102/armas/escudo/asas substituem cada parte sem sobreposicao e voltam ao desequipar.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaU13BodyBase, "AgeOfAether.U13.CorpoBase_OriginalClass202EquipDesequip",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaU13BodyBase::RunTest(const FString&)
{
	// 1) malhas Base do PlayerHero usam textura/material original Class202 (level_man01), nao mais o set 01
	for (const TCHAR* Tag : { TEXT("Helm"), TEXT("Armor"), TEXT("Glove"), TEXT("Pant"), TEXT("Boot") })
	{
		const FString Path = FString::Printf(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Base%s.PlayerHero_Base%s"), Tag, Tag);
		USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *Path);
		TestNotNull(*FString::Printf(TEXT("malha base %s carrega"), Tag), Mesh);
		if (!Mesh) { continue; }
		bool bHasClass202Mat = false; bool bHasOldSet01Mat = false;
		for (const FSkeletalMaterial& SM : Mesh->GetMaterials())
		{
			if (SM.MaterialInterface)
			{
				const FString Mp = SM.MaterialInterface->GetPathName();
				if (Mp.Contains(TEXT("M_AOA_Player_Base_level_man01"))) { bHasClass202Mat = true; }
				if (Mp.Contains(TEXT("M_AOA_Player_Base_hide")) || Mp.Contains(TEXT("M_AOA_Player_Base_upper")) || Mp.Contains(TEXT("M_AOA_Player_Base_head_02")) || Mp.Contains(TEXT("M_AOA_Player_Base_lower"))) { bHasOldSet01Mat = true; }
			}
		}
		TestTrue(*FString::Printf(TEXT("%s usa material original do corpo Class202"), Tag), bHasClass202Mat);
		TestFalse(*FString::Printf(TEXT("%s nao usa material do set 01 (armadura)"), Tag), bHasOldSet01Mat);
	}

	UWorld* World = MakeU13World(TEXT("AoaU13BodyWorld"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	if (!Char) { EndU13World(World); return false; }
	if (Char->GetCharacterMovement()) { Char->GetCharacterMovement()->SetComponentTickEnabled(false); }

	// 2) sem equipamentos: nenhuma peca de equipamento visivel e corpo base (CharacterMesh) visivel
	for (int32 S = 1; S <= 8; ++S)
	{
		TestFalse(*FString::Printf(TEXT("sem equipamento: slot %d oculto"), S), Char->IsEquipmentPieceVisible((EAoaEquipmentSlot)S));
	}
	TestTrue(TEXT("corpo base visivel sem equipamento"), Char->GetCharacterMesh() && Char->GetCharacterMesh()->IsVisible());

	// 3) equipa cada peca: substitui a parte correspondente sem sobreposicao
	struct FSlotDef { EAoaEquipmentSlot Slot; const TCHAR* Def; };
	const FSlotDef Defs[] = {
		{ EAoaEquipmentSlot::Helm, TEXT("aoa.set102.elmo") },
		{ EAoaEquipmentSlot::Armor, TEXT("aoa.set102.peitoral") },
		{ EAoaEquipmentSlot::Pants, TEXT("aoa.set102.calca") },
		{ EAoaEquipmentSlot::Gloves, TEXT("aoa.set102.luvas") },
		{ EAoaEquipmentSlot::Boots, TEXT("aoa.set102.botas") },
		{ EAoaEquipmentSlot::Wings, TEXT("aoa.set102.asas") },
		{ EAoaEquipmentSlot::Weapon, TEXT("aoa.orig.sword02") },
		{ EAoaEquipmentSlot::Shield, TEXT("aoa.orig.shield03") },
	};
	UAoaInventoryComponent* Inv = Char->GetInventory();
	UAoaEquipmentComponent* Eq = Char->GetEquipment();
	for (const FSlotDef& D : Defs)
	{
		FGuid Id;
		const FAoaInvResult AddR = Inv->TryAdd(D.Def, 1, -1, -1, Id);
		TestTrue(*FString::Printf(TEXT("add %s"), D.Def), AddR.bSuccess);
		if (D.Slot == EAoaEquipmentSlot::Wings)
		{
			// asas sao ligadas pelo mesmo fluxo de equipamento
			TestTrue(TEXT("equipa asas"), Eq->TryEquip(Inv, Id).bSuccess);
		}
		else
		{
			TestTrue(*FString::Printf(TEXT("equipa %s"), D.Def), Eq->TryEquip(Inv, Id).bSuccess);
		}
		TestTrue(*FString::Printf(TEXT("equipado: peca visivel slot %d"), (int32)D.Slot), Char->IsEquipmentPieceVisible(D.Slot));
	}
	// 4) armadura completa equipada: corpo base Armor oculto, sem sobreposicao
	TestFalse(TEXT("armadura equipada: corpo base nao sobrepoe"), Char->GetCharacterMesh()->IsVisible());
	for (int32 S = 1; S <= 8; ++S)
	{
		TestTrue(*FString::Printf(TEXT("armadura completa: slot %d visivel"), S), Char->IsEquipmentPieceVisible((EAoaEquipmentSlot)S));
	}

	// 5) desequipa cada peca uma a uma: volta a parte base original (ou oculta arma/asa) sem sobrepor
	for (const FSlotDef& D : Defs)
	{
		if (false) {}
		Char->DevUnequipSlot(D.Slot);
		TestFalse(*FString::Printf(TEXT("desequipado: slot %d oculto"), (int32)D.Slot), Char->IsEquipmentPieceVisible(D.Slot));
		if (D.Slot == EAoaEquipmentSlot::Armor)
		{
			TestTrue(TEXT("ao desequipar armadura o corpo base Class202 volta a aparecer"), Char->GetCharacterMesh()->IsVisible());
		}
	}
	for (int32 S = 1; S <= 8; ++S)
	{
		TestFalse(*FString::Printf(TEXT("final sem equipamento: slot %d oculto"), S), Char->IsEquipmentPieceVisible((EAoaEquipmentSlot)S));
	}
	EndU13World(World);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
