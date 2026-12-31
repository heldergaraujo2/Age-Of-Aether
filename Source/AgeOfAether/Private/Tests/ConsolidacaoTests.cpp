// Testes Automation da MISSÃO COMPLEMENTAR (Consolidacao de personagem, animacoes, equipamentos e recursos 3D)
// Prefixo: AgeOfAether.Consolidacao.*
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Loot/AoaLootEntity.h"
#include "Loot/AoaLootManager.h"
#include "Animation/AnimSequence.h"
#include "Camera/CameraComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/WorldSettings.h"

namespace
{
	UWorld* MakeWorldCons(const FString& Name)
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

	void EndWorldCons(UWorld* World)
	{
		if (!World) { return; }
		World->EndPlay(EEndPlayReason::Quit);
		World->RemoveFromRoot();
		World->DestroyWorld(false);
		GEngine->DestroyWorldContext(World);
	}
}

// CONS-01: clipes originais de player.bmd carregados + pecas base/equipamento com leader pose + atributos
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCons01Character, "AgeOfAether.Consolidacao.CONS01_CharacterClipsAndEquipmentPieces",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCons01Character::RunTest(const FString&)
{
	UWorld* World = MakeWorldCons(TEXT("AgeOfAetherCons01World"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("personagem spawnado"), Char);
	if (!Char) { EndWorldCons(World); return false; }

	TestEqual(TEXT("18 clipes originais de player.bmd carregados"), Char->GetLoadedClipCount(), 18);
	USkeletalMeshComponent* Mesh = Char->GetCharacterMesh();
	TestNotNull(TEXT("CharacterMesh"), Mesh);
	if (Mesh && Mesh->GetSkeletalMeshAsset())
	{
		TestTrue(TEXT("torso base set 01 (PlayerHero_BaseArmor)"), Mesh->GetSkeletalMeshAsset()->GetPathName().Contains(TEXT("PlayerHero_BaseArmor")));
	}
	// estado inicial: pecas base visiveis, equipamento 102 oculto
	TestTrue(TEXT("torso base visivel inicialmente"), Char->GetCharacterMesh()->IsVisible());
	TestFalse(TEXT("equip helm oculto inicialmente"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Helm));
	TestFalse(TEXT("equip armor oculto inicialmente"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Armor));
	TestFalse(TEXT("asas ocultas inicialmente"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Wings));

	// equipa o conjunto 102 completo + espada/escudo/asas
	const TCHAR* Items[] = { TEXT("aoa.set102.elmo"), TEXT("aoa.set102.peitoral"), TEXT("aoa.set102.calca"), TEXT("aoa.set102.luvas"), TEXT("aoa.set102.botas"), TEXT("aoa.set102.asas"), TEXT("aoa.espada.aco"), TEXT("aoa.escudo.aco") };
	for (const TCHAR* Id : Items)
	{
		FGuid Inst;
		TestTrue(FString::Printf(TEXT("add %s"), Id), Char->GetInventory()->TryAdd(Id, 1, -1, -1, Inst).bSuccess);
		const FAoaEquipResult R = Char->GetEquipment()->TryEquip(Char->GetInventory(), Inst);
		TestTrue(FString::Printf(TEXT("equip %s"), Id), R.bSuccess);
	}
	TestTrue(TEXT("elmo 102 visivel"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Helm));
	TestTrue(TEXT("peitoral 102 visivel"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Armor));
	TestTrue(TEXT("calca 102 visivel"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Pants));
	TestTrue(TEXT("luvas 102 visivel"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Gloves));
	TestTrue(TEXT("botas 102 visivel"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Boots));
	TestTrue(TEXT("asas visiveis"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Wings));
	TestTrue(TEXT("arma visivel"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Weapon));
	TestTrue(TEXT("escudo visivel"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Shield));
	TestTrue(TEXT("arma ligada ao osso knife_gdf"), Char->GetWeaponVisual() && Char->GetWeaponVisual()->GetAttachSocketName() == FName(TEXT("knife_gdf")));
	TestTrue(TEXT("escudo ligado ao osso hand_bofdgne01"), Char->GetShieldVisual() && Char->GetShieldVisual()->GetAttachSocketName() == FName(TEXT("hand_bofdgne01")));
	TestTrue(TEXT("asas ligadas ao osso Bone05"), Char->GetWingVisual() && Char->GetWingVisual()->GetAttachSocketName() == FName(TEXT("Bone05")));
	// atributos derivados: base ATQ10 DEF5 HP100 + espada 8 + escudo 4/15 + set (2+8+4+2+2 def=18, hp 5+20+10+5+5=45) + asas 5/10/5
	TestEqual(TEXT("ATQ 10+8+5=23"), Char->GetAttributes()->GetEffectiveAttack(), 23);
	TestEqual(TEXT("DEF 5+4+18+5=32"), Char->GetAttributes()->GetEffectiveDefense(), 32);
	TestEqual(TEXT("HP max 100+15+45+10=170"), Char->GetAttributes()->GetMaxHP(), 170);

	// desequipa peitoral -> base torso volta; desequipa elmo -> base helm volta
	TestTrue(TEXT("desequipa peitoral"), Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Armor).bSuccess);
	TestFalse(TEXT("peitoral 102 oculto"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Armor));
	TestTrue(TEXT("torso base visivel novamente"), Char->GetCharacterMesh()->IsVisible());
	TestTrue(TEXT("desequipa elmo"), Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Helm).bSuccess);
	TestFalse(TEXT("elmo 102 oculto"), Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Helm));
	TestTrue(TEXT("desequipa asas"), Char->GetEquipment()->TryUnequip(Char->GetInventory(), EAoaEquipmentSlot::Wings).bSuccess);
	TestTrue(TEXT("asas removidas sem orfa"), Char->GetWingVisual() == nullptr && !Char->IsEquipmentPieceVisible(EAoaEquipmentSlot::Wings));

	EndWorldCons(World);
	return true;
}

// CONS-02: Monster06 ZXY->XYZ sem compensacao de pitch + NPC Breeder 3D + loot 3D real
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCons02MonsterNpcLoot, "AgeOfAether.Consolidacao.CONS02_MonsterNpcAndLoot3D",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCons02MonsterNpcLoot::RunTest(const FString&)
{
	UWorld* World = MakeWorldCons(TEXT("AgeOfAetherCons02World"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }

	AAoaEnemyActor* Enemy = World->SpawnActor<AAoaEnemyActor>(FVector(200.f, 0.f, 0.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("inimigo spawnado"), Enemy);
	if (Enemy)
	{
		USkeletalMeshComponent* EMesh = Enemy->GetMeshComponent();
		TestNotNull(TEXT("malha Monster06"), EMesh ? EMesh->GetSkeletalMeshAsset() : nullptr);
		if (EMesh && EMesh->GetSkeletalMeshAsset())
		{
			TestTrue(TEXT("caminho Monster06"), EMesh->GetSkeletalMeshAsset()->GetPathName().Contains(TEXT("Characters/Monster06/Monster06")));
			const FBoxSphereBounds B = EMesh->GetSkeletalMeshAsset()->GetBounds();
			TestTrue(TEXT("Monster06 em pe (extensao Z > X)"), B.BoxExtent.Z > B.BoxExtent.X);
			TestTrue(TEXT("Monster06 em pe (extensao Z > Y)"), B.BoxExtent.Z > B.BoxExtent.Y);
		}
		TestTrue(TEXT("sem compensacao de pitch (rot relativa zero)"), EMesh && EMesh->GetRelativeRotation().IsNearlyZero(0.01f));
		TestTrue(TEXT("idle Act00"), Enemy->GetCurrentClipName().Contains(TEXT("Act00")));
		Enemy->PlayHitFeedback();
		TestTrue(TEXT("hit Act05 (Shock original)"), Enemy->GetCurrentClipName().Contains(TEXT("Act05")));
		Enemy->PlayDeathFeedback();
		TestTrue(TEXT("morte Act06 (Die original)"), Enemy->GetCurrentClipName().Contains(TEXT("Act06")));
	}

	AAoaMerchantActor* Merchant = World->SpawnActor<AAoaMerchantActor>(FVector(-200.f, 0.f, 0.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("comerciante spawnado"), Merchant);
	if (Merchant)
	{
		USkeletalMeshComponent* NMesh = Merchant->GetBodyMesh();
		TestNotNull(TEXT("NPC Breeder 3D no comerciante"), NMesh ? NMesh->GetSkeletalMeshAsset() : nullptr);
		if (NMesh && NMesh->GetSkeletalMeshAsset())
		{
			TestTrue(TEXT("caminho NPC_Breeder"), NMesh->GetSkeletalMeshAsset()->GetPathName().Contains(TEXT("Characters/NPC_Breeder/NPC_Breeder")));
		}
		TestNotNull(TEXT("estoque do comerciante"), Merchant->GetMerchant());
		if (Merchant->GetMerchant())
		{
			TestTrue(TEXT("loja vende peitoral 102"), Merchant->GetMerchant()->GetStock(TEXT("aoa.set102.peitoral")) == -1);
			TestTrue(TEXT("loja vende asas 102"), Merchant->GetMerchant()->GetStock(TEXT("aoa.set102.asas")) == -1);
		}
	}

	// loot 3D real: reliquia -> Item_AncientStatue; frasco -> Item_Potion02; fragmento -> Item_Crystal
	AAoaLootManager* Manager = World->SpawnActor<AAoaLootManager>(FVector(0.f, 0.f, 0.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("loot manager"), Manager);
	if (Manager)
	{
		UAoaInventoryComponent* Inv = NewObject<UAoaInventoryComponent>(GetTransientPackage());
		FGuid RelicId;
		Inv->TryAdd(TEXT("aoa.reliquia.monstro"), 1, 0, 0, RelicId);
		const FAoaLootResult R = Manager->TryDiscard(Inv, RelicId, 1, FVector(60.f, 0.f, 0.f), FGuid::NewGuid(), 10.0);
		TestTrue(TEXT("descarte reliquia ok"), R.bSuccess);
		AAoaLootEntity* Ent = Manager->FindNearestActiveLoot(FVector(60.f, 0.f, 0.f));
		TestNotNull(TEXT("entidade loot"), Ent);
		if (Ent)
		{
			TestTrue(TEXT("loot usa malha 3D real"), Ent->bUsingRealItemMesh);
			TestTrue(TEXT("malha AncientStatue"), Ent->GetVisual() && Ent->GetVisual()->GetStaticMesh() && Ent->GetVisual()->GetStaticMesh()->GetPathName().Contains(TEXT("Items/Item_AncientStatue")));
		}
	}

	EndWorldCons(World);
	return true;
}

// CONS-03: locomocao Walk/Run + variantes de ataque + skill (clipes originais ligados a eventos)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCons03AnimEvents, "AgeOfAether.Consolidacao.CONS03_WalkRunAttackSkillClips",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCons03AnimEvents::RunTest(const FString&)
{
	UWorld* World = MakeWorldCons(TEXT("AgeOfAetherCons03World"));
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	AAoaEnemyActor* Enemy = World->SpawnActor<AAoaEnemyActor>(FVector(150.f, 0.f, 0.f), FRotator::ZeroRotator);
	if (!Char || !Enemy) { EndWorldCons(World); return false; }
	Char->GetAttributes()->SetDefaultBaseAttributes(100, 60, 10, 5, true);
	Enemy->GetAttributes()->SetDefaultBaseAttributes(500, 30, 10, 0, true);

	TestTrue(TEXT("idle inicial Act00"), Char->GetCurrentClipName().Contains(TEXT("Act00")));
	// modo caminhada: MaxWalkSpeed = WalkSpeed*0.5 e clipe Walk (Act01) em movimento
	Char->DevSetWalkMode(true);
	TestTrue(TEXT("walk mode ativa"), Char->IsWalkMode());
	TestEqual(TEXT("MaxWalkSpeed 200 no modo caminhada"), Char->GetCharacterMovement()->MaxWalkSpeed, Char->WalkSpeed * 0.5f);
	UCharacterMovementComponent* MoveComp = Char->GetCharacterMovement();
	MoveComp->bRunPhysicsWithNoController = true;
	MoveComp->SetDefaultMovementMode();
	for (int32 i = 0; i < 20; ++i) { Char->AddMovementInput(FVector::ForwardVector, 1.f); World->Tick(LEVELTICK_All, 0.05f); MoveComp->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.f); }
	TestTrue(TEXT("em movimento -> Move com clipe Walk Act01"), Char->GetAnimState() == EAoaAnimState::Move && Char->GetCurrentClipName().Contains(TEXT("Act01")));
	Char->DevSetWalkMode(false);
	TestTrue(TEXT("modo corrida -> clipe Run Act06"), Char->GetCurrentClipName().Contains(TEXT("Act06")));
	TestEqual(TEXT("MaxWalkSpeed 400 no modo corrida"), Char->GetCharacterMovement()->MaxWalkSpeed, Char->WalkSpeed);
	MoveComp->StopMovementImmediately();
	MoveComp->SetMovementMode(MOVE_None);
	Char->SetActorLocation(FVector(0.f, 0.f, 100.f));
	for (int32 i = 0; i < 40; ++i) { World->Tick(LEVELTICK_All, 0.05f); MoveComp->TickComponent(0.05f, LEVELTICK_All, nullptr); Char->Tick(0.05f); }
	TestTrue(TEXT("parado -> Idle Act00"), Char->GetAnimState() == EAoaAnimState::Idle && Char->GetCurrentClipName().Contains(TEXT("Act00")));

	// ataques basicos alternam entre os 4 clipes originais de espada (Act02/Act07/Act08/Act09)
	const TCHAR* Expected[4] = { TEXT("Act02"), TEXT("Act07"), TEXT("Act08"), TEXT("Act09") };
	double Now = 10.0;
	for (int32 i = 0; i < 4; ++i)
	{
		Char->SetDebugClockOverride(Now);
		const FAoaCombatResult R = Char->GetCombat()->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Enemy, Now);
		TestTrue(FString::Printf(TEXT("ataque %d ok"), i), R.bSuccess);
		TestTrue(FString::Printf(TEXT("ataque %d usa clipe %s"), i, Expected[i]), Char->GetCurrentClipName().Contains(Expected[i]));
		Now += 1.0;
		for (int32 k = 1; k <= 20; ++k) { Char->SetDebugClockOverride(Now + k * 0.05); Char->Tick(0.05f); }
		Now += 1.5;
	}
	// habilidade -> clipe de skill de espada (Act03)
	Char->SetDebugClockOverride(Now);
	const FAoaCombatResult RS = Char->GetCombat()->ExecuteAttack(FAoaSkillRegistry::ArdosianStrikeId, Enemy, Now);
	TestTrue(TEXT("skill ok"), RS.bSuccess);
	TestTrue(TEXT("skill usa clipe Act03 (PlayerAttackSkillSword1)"), Char->GetAnimState() == EAoaAnimState::Skill && Char->GetCurrentClipName().Contains(TEXT("Act03")));
	// morte (demo) -> Act05
	Char->DevPlayDeath();
	TestTrue(TEXT("death usa clipe Act05 (PlayerDie1)"), Char->GetAnimState() == EAoaAnimState::Death && Char->GetCurrentClipName().Contains(TEXT("Act05")));
	Char->DevResetAnim();
	TestTrue(TEXT("reset volta a Idle Act00"), Char->GetAnimState() == EAoaAnimState::Idle && Char->GetCurrentClipName().Contains(TEXT("Act00")));

	EndWorldCons(World);
	return true;
}

// CONS-04: camera 3D (U09.1): F10 1o toque = FreeMove (livre); F10 2o toque = FollowCustom (acompanha o personagem
// preservando rotacao + deslocamento relativo, sem ficar fixa no mundo); F10 seguinte = FreeMove; F9 = Follow padrao.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCons04FreeCamera, "AgeOfAether.Consolidacao.CONS04_FreeCameraToggle",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCons04FreeCamera::RunTest(const FString&)
{
	UWorld* World = MakeWorldCons(TEXT("AgeOfAetherCons04World"));
	TestNotNull(TEXT("mundo criado"), World);
	if (!World) { return false; }
	AAoaCharacter* Char = World->SpawnActor<AAoaCharacter>(FVector(0.f, 0.f, 100.f), FRotator::ZeroRotator);
	TestNotNull(TEXT("personagem spawnado"), Char);
	if (!Char) { EndWorldCons(World); return false; }
	UCameraComponent* Cam = Char->GetCamera();
	USpringArmComponent* Arm = Char->GetSpringArm();
	TestNotNull(TEXT("camera"), Cam);
	TestNotNull(TEXT("spring arm"), Arm);
	if (!Cam || !Arm) { EndWorldCons(World); return false; }

	TestTrue(TEXT("modo inicial Follow"), Char->GetCameraMode() == EAoaCameraMode::Follow);
	TestTrue(TEXT("camera acoplada ao spring arm"), Cam->GetAttachParent() == Arm);

	// F10 (1): camera livre, desacoplada do spring arm
	Char->ToggleFreeCamera();
	TestTrue(TEXT("F10 -> FreeMove"), Char->GetCameraMode() == EAoaCameraMode::FreeMove);
	TestTrue(TEXT("camera desacoplada"), Cam->GetAttachParent() == nullptr);
	const FVector StartLoc = Char->GetFreeCameraLocation();
	const FRotator StartRot = Char->GetFreeCameraRotation();
	Char->DevMoveFreeCamera(FVector(120.f, 60.f, 40.f), FRotator(0.f, -25.f, 20.f));
	TestTrue(TEXT("camera livre moveu"), FVector::Dist(Cam->GetComponentLocation(), StartLoc + FVector(120.f, 60.f, 40.f)) < 1.0f);
	TestTrue(TEXT("yaw da camera livre alterado"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, StartRot.Yaw - 25.f, 0.5f));

	// F10 (2): confirma o posicionamento -> camera ACOMPANHA o personagem preservando rotacao e offset relativo
	Char->ToggleFreeCamera();
	TestTrue(TEXT("F10 2o toque -> FollowCustom"), Char->GetCameraMode() == EAoaCameraMode::FollowCustom);
	const FVector ConfirmLoc = Cam->GetComponentLocation();
	const FRotator ConfirmRot = Cam->GetComponentRotation();
	const FVector Offset = Char->GetCustomCameraOffset();
	TestTrue(TEXT("offset relativo armazenado"), FVector::Dist(Offset, ConfirmLoc - Char->GetActorLocation()) < 0.5f);
	TestTrue(TEXT("rotacao da camera preservada"), FMath::IsNearlyEqual(ConfirmRot.Yaw, Char->GetCustomCameraRotation().Yaw, 0.1f) && FMath::IsNearlyEqual(ConfirmRot.Pitch, Char->GetCustomCameraRotation().Pitch, 0.1f));
	// move o personagem: camera deve transladar junto mantendo rotacao escolhida (nao fica fixa no mundo)
	const FVector CharLoc0 = Char->GetActorLocation();
	Char->SetActorLocation(CharLoc0 + FVector(250.f, 180.f, 0.f));
	Char->Tick(0.05f);
	TestTrue(TEXT("camera acompanha o deslocamento do personagem"), FVector::Dist(Cam->GetComponentLocation(), ConfirmLoc + FVector(250.f, 180.f, 0.f)) < 2.0f);
	TestTrue(TEXT("rotacao preservada apos mover"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, ConfirmRot.Yaw, 0.1f) && FMath::IsNearlyEqual(Cam->GetComponentRotation().Pitch, ConfirmRot.Pitch, 0.1f));
	// personagem muda de direcao (yaw): rotacao da camera nao muda
	Char->SetActorRotation(FRotator(0.f, Char->GetActorRotation().Yaw + 90.f, 0.f));
	Char->Tick(0.05f);
	TestTrue(TEXT("rotacao preservada quando o personagem muda de direcao"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, ConfirmRot.Yaw, 0.1f));
	// em FollowCustom DevMoveFreeCamera nao move a camera
	Char->DevMoveFreeCamera(FVector(500.f, 0.f, 0.f), FRotator(0.f, 90.f, 0.f));
	TestTrue(TEXT("FollowCustom nao aceita movimento livre"), FMath::IsNearlyEqual(Cam->GetComponentRotation().Yaw, ConfirmRot.Yaw, 0.1f));

	// F10 (3): proximo toque libera novamente para ajustes a partir da posicao atual
	const FVector CustomLoc = Cam->GetComponentLocation();
	Char->ToggleFreeCamera();
	TestTrue(TEXT("F10 -> FreeMove novamente"), Char->GetCameraMode() == EAoaCameraMode::FreeMove);
	TestTrue(TEXT("camera continua no ponto atual"), FVector::Dist(Cam->GetComponentLocation(), CustomLoc) < 0.5f);

	// F9: restaura o posicionamento padrao de acompanhamento
	Char->ReturnToFollowCamera();
	TestTrue(TEXT("F9 -> Follow"), Char->GetCameraMode() == EAoaCameraMode::Follow);
	TestTrue(TEXT("camera reacoplada ao spring arm"), Cam->GetAttachParent() == Arm);

	EndWorldCons(World);
	return true;
}

// CONS-05: RateScale dos clipes corrigido para o ritmo original do acervo (Xulek AnimationSpeed*PlaySpeed)
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FAoaCons05AnimRates, "AgeOfAether.Consolidacao.CONS05_AnimationPlaybackRates",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FAoaCons05AnimRates::RunTest(const FString&)
{
	struct FExpect { const TCHAR* Path; float Rate; };
	const FExpect Expected[] = {
		{TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act00.PlayerHero_Act00"), 0.2167f}, // Idle: 25*0.26/30
		{TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act01.PlayerHero_Act01"), 0.3167f}, // Walk: 25*0.38/30
		{TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act02.PlayerHero_Act02"), 0.2083f}, // Attack: 25*0.25/30
		{TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act03.PlayerHero_Act03"), 0.25f},   // Skill: 25*0.30/30
		{TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act04.PlayerHero_Act04"), 0.3333f}, // Hit: 25*0.40/30
		{TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act05.PlayerHero_Act05"), 0.375f},  // Death: 25*0.45/30
		{TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act06.PlayerHero_Act06"), 0.2833f}, // Run: 25*0.34/30
		{TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act00.Monster06AOA_Armature_Monster06_Act00"), 0.1f},   // Stop1: 6*(0.25*2)/30
		{TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act05.Monster06AOA_Armature_Monster06_Act05"), 0.2f},   // Shock: 6*(0.5*2)/30
		{TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act06.Monster06AOA_Armature_Monster06_Act06"), 0.22f},  // Die: 6*(0.55*2)/30
		{TEXT("/Game/AgeOfAether/Characters/NPC_Breeder/NPC_Breeder_Act00.NPC_Breeder_Act00"), 0.2f}, // NPC: 6/30
	};
	for (const FExpect& E : Expected)
	{
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, E.Path);
		TestNotNull(FString::Printf(TEXT("clipe %s"), E.Path), Clip);
		if (Clip)
		{
			TestTrue(FString::Printf(TEXT("%s rate %.4f ~ %.4f"), *Clip->GetName(), Clip->RateScale, E.Rate), FMath::IsNearlyEqual(Clip->RateScale, E.Rate, 0.01f));
		}
	}
	// duracoes efetivas resultantes (GetPlayLength/RateScale) - U09.3: com o quadro de fechamento/hold
	// os clipes tem N+1 chaves (N intervalos) e duracao = N_orig/(AnimationSpeed*PlaySpeed), igual ao Xulek.
	if (UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act00.PlayerHero_Act00")))
	{
		TestTrue(TEXT("Idle ~1.077s (7 keys a 6.5 chaves/s - Xulek)"), FMath::IsNearlyEqual(Idle->GetPlayLength() / Idle->RateScale, 1.077f, 0.08f));
	}
	if (UAnimSequence* Atk = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act02.PlayerHero_Act02")))
	{
		TestTrue(TEXT("Attack ~1.12s (7 keys a 6.25 chaves/s - Xulek)"), FMath::IsNearlyEqual(Atk->GetPlayLength() / Atk->RateScale, 1.12f, 0.08f));
	}
	if (UAnimSequence* Die = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act05.PlayerHero_Act05")))
	{
		TestTrue(TEXT("Death ~2.667s (30 keys a 11.25 chaves/s - Xulek)"), FMath::IsNearlyEqual(Die->GetPlayLength() / Die->RateScale, 2.667f, 0.15f));
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
