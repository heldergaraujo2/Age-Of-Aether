#include "Character/AoaCharacter.h"

#include "Character/AoaVisualCatalog.h"
#include "Character/AoaModularBody.h"
#include "Animation/AnimSequence.h"
#include "Animation/AoaDragonBlendAnimInstance.h"
#include "Blueprint/UserWidget.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Progression/AoaProgressionComponent.h"
#include "Progression/AoaBalanceLibrary.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/SViewport.h"
#include "EngineUtils.h"
#include "Foundation/AoaGameMode.h"
#include "Foundation/AoaHud.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/SpringArmComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "Sound/SoundBase.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemPreviewSubsystem.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaEnemyActor.h"
#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "Loot/AoaLootEntity.h"
#include "Loot/AoaLootManager.h"
#include "UI/AoaInventoryWidget.h"
#include "UI/AoaClassicInventoryWidget.h"
#include "UI/AoaClassicMerchantWidget.h"
#include "UI/AoaClassicTradeWidget.h"
#include "UI/AoaMerchantWidget.h"
#include "UI/AoaEventWidget.h"
#include "UI/AoaEventInstanceWidget.h"
#include "World/AoaEventPortalActor.h"
#include "UI/AoaSocialWidget.h"
#include "UI/AoaTradeWidget.h"
#include "UI/AoaStatusWidget.h"
#include "UI/AoaClientCharacterWidget.h"
#include "UI/AoaClientFriendsWidget.h"
#include "UI/AoaClientMenuWidget.h"
#include "UI/AoaClientNpcDialogWidget.h"
#include "UI/AoaClientSocialWidgets.h"
#include "UI/AoaClientQuestSkillsWidgets.h"
#include "UI/AoaClassicShopWidget.h"
#include "UI/AoaClassicChaosMixWidget.h"
#include "UI/AoaClassicJewelsWidget.h"
#include "UI/AoaClassicWarpWidget.h"
#include "UI/AoaClassicQuestChainWidget.h"
#include "UI/AoaClassicCashShopWidget.h"
#include "UI/AoaClassicGensWidget.h"
#include "UI/AoaClassicNpcTalkWidget.h"
#include "UI/AoaClassicExpandedInventoryWidget.h"
#include "UI/AoaClassicWarehouseWidget.h"
#include "UI/AoaClassicMasterTreeWidget.h"
#include "UI/AoaClassicMinimapWidget.h"
#include "UI/AoaClassicConfigEditorWidget.h"
#include "World/AoaCashShopSubsystem.h"
#include "World/AoaExpandedInventorySubsystem.h"
#include "World/AoaWarehouseSubsystem.h"
#include "World/AoaMasterSkillSubsystem.h"
#include "Combat/AoaSkillEffectSubsystem.h"
#include "World/AoaChaosMixSubsystem.h"
#include "World/AoaItemEnhanceSubsystem.h"
#include "World/AoaOriginalWarpSubsystem.h"
#include "World/AoaOriginalQuestSubsystem.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Network/AoaConnectServerSubsystem.h"
#include "Network/AoaGameServerSubsystem.h"
#include "Network/AoaJoinServerSubsystem.h"
#include "Network/AoaDataServerSubsystem.h"
#include "Network/AoaGameClientSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaItemRowCodec.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "World/AoaMonsterSpawner.h"
#include "World/AoaMonsterDefinition.h"
#include "World/AoaOriginalMapLibrary.h"
#include "World/AoaOriginalSpawnDirector.h"
#include "World/AoaOriginalEventDirector.h"
#include "World/AoaArenaPortalActor.h"
#include "Combat/AoaEnemyActor.h"
#include "Combat/AoaAttributeComponent.h"
#include "Social/AoaSocialComponent.h"
#include "Trade/AoaTradeComponent.h"
#include "Events/AoaEventSubsystem.h"
#include "Persistence/AoaSaveSubsystem.h"
#include "Performance/AoaPerfSubsystem.h"
#include "VFX/AoaVfxEffect.h"
#include "ArcanaEffect.h"
#include "NavigationSystem.h"
#include "NavigationData.h"
#include "NavigationPath.h"
#include "TimerManager.h"
#include "World/AoaWorldGate.h"
#include "World/AoaWorldMacroNavLibrary.h"
#include "Framework/Application/SlateApplication.h"
#include "Components/Widget.h"
#include "Layout/Geometry.h"
#include "UObject/ConstructorHelpers.h"

AAoaCharacter::AAoaCharacter()
{
	PrimaryActorTick.bCanEverTick = true;

	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	// U09.1: movimentacao normal por clique (NavMesh) - o personagem gira na direcao do movimento;
	// a camera Follow usa o ControlRotation (mouse) e a FollowCustom preserva rotacao propria.
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.f, 540.f, 0.f);
	bUseControllerRotationYaw = false;

	// Personagem ORIGINAL (Consolidacao FASE 2/3): PlayerHero = corpo base set 01 + esqueleto/acoes
	// originais player.bmd (v12 decifrado via Xulek FileCryptor; 50 bones, 284 acoes). Pecas do conjunto
	// 102 (equipamento) sao SkeletalMeshes separados com leader pose (RefreshEquipmentVisuals).
	// No asset UE a frente da malha aponta -Y local -> yaw +90 alinha com o forward (+X) do ator.
	CharacterMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("CharacterMesh"));
	CharacterMesh->SetupAttachment(RootComponent);
	CharacterMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	CharacterMesh->SetRelativeLocation(MeshBaseOffset);
	// Consolidacao: malha player.bmd/set 102 tem frente +Y local -> yaw -90 alinha com o forward (+X) do ator
	// (verificado em PIE: com yaw +90 o personagem ficava de frente para a camera).
	CharacterMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshRef(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_BaseArmor.PlayerHero_BaseArmor"));
		if (MeshRef.Succeeded()) { CharacterMesh->SetSkeletalMeshAsset(MeshRef.Object); }
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act00(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act00.PlayerHero_Act00"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act01(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act01.PlayerHero_Act01"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act02(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act02.PlayerHero_Act02"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act03(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act03.PlayerHero_Act03"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act04(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act04.PlayerHero_Act04"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act05(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act05.PlayerHero_Act05"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act06(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act06.PlayerHero_Act06"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act07(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act07.PlayerHero_Act07"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act08(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act08.PlayerHero_Act08"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act09(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act09.PlayerHero_Act09"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act10(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act10.PlayerHero_Act10"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act11(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act11.PlayerHero_Act11"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act12(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act12.PlayerHero_Act12"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act13(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act13.PlayerHero_Act13"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act14(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act14.PlayerHero_Act14"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act15(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act15.PlayerHero_Act15"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act16(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act16.PlayerHero_Act16"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act17(TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_Act17.PlayerHero_Act17"));
		AnimIdle = Act00.Succeeded() ? Act00.Object : nullptr;   // Idle (PlayerStopSword 4)
		AnimWalk = Act01.Succeeded() ? Act01.Object : nullptr;   // Walk (PlayerWalkSword 17)
		AnimAttack = Act02.Succeeded() ? Act02.Object : nullptr; // Attack (PlayerAttackSwordRight1 39)
		AnimSkill = Act03.Succeeded() ? Act03.Object : nullptr;  // Skill (PlayerAttackSkillSword1 60)
		AnimHit = Act04.Succeeded() ? Act04.Object : nullptr;    // Hit (PlayerShock 141)
		AnimDeath = Act05.Succeeded() ? Act05.Object : nullptr;  // Death (PlayerDie1 231)
		AnimRun = Act06.Succeeded() ? Act06.Object : nullptr;    // Run (PlayerRunSword 26)
		AnimAttack2 = Act07.Succeeded() ? Act07.Object : nullptr;
		AnimAttack3 = Act08.Succeeded() ? Act08.Object : nullptr;
		AnimAttack4 = Act09.Succeeded() ? Act09.Object : nullptr;
		AnimSkill2 = Act10.Succeeded() ? Act10.Object : nullptr;
		AnimTwoHandIdle = Act11.Succeeded() ? Act11.Object : nullptr;
		AnimTwoHandWalk = Act12.Succeeded() ? Act12.Object : nullptr;
		AnimTwoHandRun = Act13.Succeeded() ? Act13.Object : nullptr;
		AnimTwoHandAttack = Act14.Succeeded() ? Act14.Object : nullptr;
		AnimTwoHandSkill = Act15.Succeeded() ? Act15.Object : nullptr;
		AnimTwoHandAttack2 = Act16.Succeeded() ? Act16.Object : nullptr;
		AnimTwoHandAttack3 = Act17.Succeeded() ? Act17.Object : nullptr;
		AnimMove = AnimRun; // compatibilidade: estado Move usa Run por padrao (Walk em modo caminhada)
	}

	// Preview frontal 3D (SceneCapture + RenderTarget): apenas o proprio personagem (ShowOnlyActors)
	PreviewCapture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("PreviewCapture"));
	PreviewCapture->SetupAttachment(RootComponent);
	PreviewCapture->bCaptureEveryFrame = false;
	PreviewCapture->bCaptureOnMovement = false;
	PreviewCapture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	PreviewCapture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	PreviewCapture->FOVAngle = 32.f;

	// Camera: spring arm SEM collision test (U09.4: a camera nunca se aproxima do personagem ao passar
	// perto de objetos/paredes; distancia e enquadramento ficam fixos) + clamp de pitch (contrato U03)
	SpringArm = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArm->SetupAttachment(RootComponent);
	SpringArm->TargetArmLength = CameraDistance;
	SpringArm->bUsePawnControlRotation = true;
	SpringArm->bDoCollisionTest = false;
	SpringArm->ProbeSize = 12.f;
	SpringArm->SocketOffset = FVector(0.f, 0.f, 0.f);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(SpringArm, USpringArmComponent::SocketName);
	Camera->FieldOfView = CameraFOV;
	Camera->bUsePawnControlRotation = false;

	// Dominio (U04-U08)
	Inventory = CreateDefaultSubobject<UAoaInventoryComponent>(TEXT("Inventory"));
	Equipment = CreateDefaultSubobject<UAoaEquipmentComponent>(TEXT("Equipment"));
	Attributes = CreateDefaultSubobject<UAoaAttributeComponent>(TEXT("Attributes"));
	Combat = CreateDefaultSubobject<UAoaCombatComponent>(TEXT("Combat"));
	Wallet = CreateDefaultSubobject<UAoaWalletComponent>(TEXT("Wallet"));
	Progression = CreateDefaultSubobject<UAoaProgressionComponent>(TEXT("Progression"));
	// U10: componentes locais de social/chat e troca segura
	Social = CreateDefaultSubobject<UAoaSocialComponent>(TEXT("Social"));
	Trade = CreateDefaultSubobject<UAoaTradeComponent>(TEXT("Trade"));
}

void AAoaCharacter::BeginPlay()
{
	Super::BeginPlay();

	PlayerId = FGuid::NewGuid();
	if (Progression)
	{
		Progression->ResetProgression();
		Progression->OnLevelUp.AddUObject(this, &AAoaCharacter::HandleLevelUp);
		CharacterLevel = Progression->GetLevel();
	}
	Equipment->SetOwnerLevel(CharacterLevel);
	if (Social) { Social->RefreshPlayerRanking(Social->GetPlayerName(), CharacterLevel, Progression ? Progression->GetCurrentXP() : 0); }
	ApplyLevelBaseAttributes(true);
	if (!bRespawnPointSet)
	{
		RespawnPoint = GetActorLocation();
		bRespawnPointSet = true;
	}

	Equipment->OnEquipmentChanged.AddUObject(this, &AAoaCharacter::HandleEquipmentChanged);
	Combat->OnAttackExecuted.AddUObject(this, &AAoaCharacter::HandleAttackExecuted);
	Combat->OnHitImpact.AddUObject(this, &AAoaCharacter::HandleHitImpact);
	Combat->OnDeathEvent.AddUObject(this, &AAoaCharacter::HandleDeathEvent);
	if (Attributes)
	{
		Attributes->OnDamaged.AddUObject(this, &AAoaCharacter::HandlePlayerDamaged);
		Attributes->OnDeath.AddUObject(this, &AAoaCharacter::HandlePlayerDeath);
	}

	// RenderTarget do preview (256x256 RGBA8) + captura inicial (somente com renderer disponivel)
	if (FApp::CanEverRender())
	{
		PreviewRenderTarget = NewObject<UTextureRenderTarget2D>(this, TEXT("AoaPreviewRT"));
		if (PreviewRenderTarget)
		{
			PreviewRenderTarget->RenderTargetFormat = RTF_RGBA8;
			PreviewRenderTarget->ClearColor = FLinearColor(0.04f, 0.04f, 0.05f, 0.f);
			PreviewRenderTarget->InitAutoFormat(256, 256);
			PreviewRenderTarget->UpdateResourceImmediate(true);
		}
		if (PreviewCapture && PreviewRenderTarget)
		{
			PreviewCapture->TextureTarget = PreviewRenderTarget;
		}
	}

	LoadFlightConfig();
	LoadGameplayConfig();
	EnsureSafeZonesLoaded();
	RefreshEquipmentVisuals();
	PlayAnimState(EAoaAnimState::Idle);
	UpdatePreviewCapture();
	// U09.2: camera padrao fiel ao cliente original (isometrica 3/4, distancia 1700, FOV 35 vertical).
	if (AController* C = GetController())
	{
		C->SetControlRotation(DefaultFollowRotation);
	}
	GetWorldTimerManager().SetTimerForNextTick(this, &AAoaCharacter::ApplyGameplayInputMode);
}

void AAoaCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AAoaCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"), this, &AAoaCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"), this, &AAoaCharacter::Turn);
	PlayerInputComponent->BindAxis(TEXT("LookUp"), this, &AAoaCharacter::LookUp);
	PlayerInputComponent->BindAction(TEXT("ToggleInventory"), IE_Pressed, this, &AAoaCharacter::ToggleInventory);
	PlayerInputComponent->BindAction(TEXT("DevAdd"), IE_Pressed, this, &AAoaCharacter::DevAdd);
	PlayerInputComponent->BindAction(TEXT("DevRemove"), IE_Pressed, this, &AAoaCharacter::DevRemove);
	PlayerInputComponent->BindAction(TEXT("DevSplit"), IE_Pressed, this, &AAoaCharacter::DevSplit);
	PlayerInputComponent->BindAction(TEXT("DevMerge"), IE_Pressed, this, &AAoaCharacter::DevMerge);
	PlayerInputComponent->BindAction(TEXT("DevMove"), IE_Pressed, this, &AAoaCharacter::DevMove);
	// Acoes de demonstracao do laboratorio (U05-U08)
	PlayerInputComponent->BindAction(TEXT("ToggleMerchant"), IE_Pressed, this, &AAoaCharacter::ToggleMerchant);
	PlayerInputComponent->BindAction(TEXT("DevEquip"), IE_Pressed, this, &AAoaCharacter::DevEquipFirst);
	PlayerInputComponent->BindAction(TEXT("DevUnequip"), IE_Pressed, this, &AAoaCharacter::DevUnequipWeapon);
	PlayerInputComponent->BindAction(TEXT("DevBuy"), IE_Pressed, this, &AAoaCharacter::DevBuyFirst);
	PlayerInputComponent->BindAction(TEXT("DevSell"), IE_Pressed, this, &AAoaCharacter::DevSellFirst);
	PlayerInputComponent->BindAction(TEXT("DevDiscard"), IE_Pressed, this, &AAoaCharacter::DevDiscardFirst);
	PlayerInputComponent->BindAction(TEXT("InteractCollect"), IE_Pressed, this, &AAoaCharacter::TryCollectNearestLoot);
	PlayerInputComponent->BindAction(TEXT("AttackBasic"), IE_Pressed, this, &AAoaCharacter::TryBasicAttackNearest);
	PlayerInputComponent->BindAction(TEXT("SkillPrimary"), IE_Pressed, this, &AAoaCharacter::TryUseSkillNearest);
	PlayerInputComponent->BindKey(EKeys::ThumbMouseButton, IE_Pressed, this, &AAoaCharacter::TryUseSkillNearest);
	PlayerInputComponent->BindKey(EKeys::MiddleMouseButton, IE_Pressed, this, &AAoaCharacter::TryUseSkillNearest);
	// UE-CP-121: Q/W/E/R pocoes (original) e 1..5 hotbar de skills (original)
	PlayerInputComponent->BindAction(TEXT("QuickPotionHP"), IE_Pressed, this, &AAoaCharacter::UseQuickPotionHP);
	PlayerInputComponent->BindAction(TEXT("QuickPotionMP"), IE_Pressed, this, &AAoaCharacter::UseQuickPotionMP);
	PlayerInputComponent->BindAction(TEXT("QuickPotionSD"), IE_Pressed, this, &AAoaCharacter::UseQuickPotionSD);
	PlayerInputComponent->BindAction(TEXT("QuickPotionOther"), IE_Pressed, this, &AAoaCharacter::UseQuickPotionOther);
	PlayerInputComponent->BindAction(TEXT("SkillSlot1"), IE_Pressed, this, &AAoaCharacter::SelectSkillSlot1);
	PlayerInputComponent->BindAction(TEXT("SkillSlot2"), IE_Pressed, this, &AAoaCharacter::SelectSkillSlot2);
	PlayerInputComponent->BindAction(TEXT("SkillSlot3"), IE_Pressed, this, &AAoaCharacter::SelectSkillSlot3);
	PlayerInputComponent->BindAction(TEXT("SkillSlot4"), IE_Pressed, this, &AAoaCharacter::SelectSkillSlot4);
	PlayerInputComponent->BindAction(TEXT("SkillSlot5"), IE_Pressed, this, &AAoaCharacter::SelectSkillSlot5);
	PlayerInputComponent->BindAction(TEXT("ToggleWalk"), IE_Pressed, this, &AAoaCharacter::ToggleWalkMode);
	// UE-CP-119: Asas de Dragao - Space sobe (voo), LeftShift desce
	PlayerInputComponent->BindAction(TEXT("FlyUp"), IE_Pressed, this, &AAoaCharacter::HandleFlyUpPressed);
	PlayerInputComponent->BindAction(TEXT("FlyUp"), IE_Released, this, &AAoaCharacter::HandleFlyUpReleased);
	PlayerInputComponent->BindAction(TEXT("FlyDown"), IE_Pressed, this, &AAoaCharacter::HandleFlyDownPressed);
	PlayerInputComponent->BindAction(TEXT("FlyDown"), IE_Released, this, &AAoaCharacter::HandleFlyDownReleased);
	// Camera livre (F10: 1o toque livre, 2o confirma acompanhando; F9 padrao; WASD/mouse/Space/C/roda na camera livre)
	PlayerInputComponent->BindAction(TEXT("ToggleFreeCamera"), IE_Pressed, this, &AAoaCharacter::ToggleFreeCamera);
	PlayerInputComponent->BindAction(TEXT("ReturnToFollowCamera"), IE_Pressed, this, &AAoaCharacter::ReturnToFollowCamera);
	PlayerInputComponent->BindAxis(TEXT("FreeCamUp"), this, &AAoaCharacter::MoveFreeCamUp);
	PlayerInputComponent->BindAxis(TEXT("FreeCamZoom"), this, &AAoaCharacter::MoveFreeCamZoom);
	// U09.1: clique esquerdo = movimentacao por NavMesh / interacao por tipo de alvo (terreno, monstro, NPC, loot, UI)
	PlayerInputComponent->BindAction(TEXT("ClickMoveOrInteract"), IE_Pressed, this, &AAoaCharacter::OnClickMoveOrInteract);
	// U10: paineis de Eventos (J), Social/Chat (K) e Troca (T)
	PlayerInputComponent->BindAction(TEXT("ToggleEventPanel"), IE_Pressed, this, &AAoaCharacter::ToggleEventPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleEventInstancePanel"), IE_Pressed, this, &AAoaCharacter::ToggleEventInstancePanel);
	PlayerInputComponent->BindAction(TEXT("ToggleSocialPanel"), IE_Pressed, this, &AAoaCharacter::ToggleSocialPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleTradePanel"), IE_Pressed, this, &AAoaCharacter::ToggleTradePanel);
	PlayerInputComponent->BindAction(TEXT("ToggleStatusPanel"), IE_Pressed, this, &AAoaCharacter::ToggleStatusPanel);
	// Cliente original OGOCX: C personagem/status, F My Friend, U menu, Esc opcoes
	PlayerInputComponent->BindAction(TEXT("ToggleCharacterPanel"), IE_Pressed, this, &AAoaCharacter::ToggleCharacterPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientFriends"), IE_Pressed, this, &AAoaCharacter::ToggleClientFriendsPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientMenu"), IE_Pressed, this, &AAoaCharacter::ToggleClientMenuPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientOptions"), IE_Pressed, this, &AAoaCharacter::OpenClientOptionsPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientParty"), IE_Pressed, this, &AAoaCharacter::ToggleClientPartyPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientGuild"), IE_Pressed, this, &AAoaCharacter::ToggleClientGuildPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientSkills"), IE_Pressed, this, &AAoaCharacter::ToggleClientSkillsPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientQuest"), IE_Pressed, this, &AAoaCharacter::ToggleClientQuestPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientCashShop"), IE_Pressed, this, &AAoaCharacter::ToggleClientCashShopPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientGens"), IE_Pressed, this, &AAoaCharacter::ToggleClientGensPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientChaosMix"), IE_Pressed, this, &AAoaCharacter::ToggleClientChaosMixPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientJewels"), IE_Pressed, this, &AAoaCharacter::ToggleClientJewelsPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientWarp"), IE_Pressed, this, &AAoaCharacter::ToggleClientWarpPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientQuestChain"), IE_Pressed, this, &AAoaCharacter::ToggleClientQuestChainPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientExpandedInventory"), IE_Pressed, this, &AAoaCharacter::ToggleClientExpandedInventoryPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientWarehouse"), IE_Pressed, this, &AAoaCharacter::ToggleClientWarehousePanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientMasterTree"), IE_Pressed, this, &AAoaCharacter::ToggleClientMasterTreePanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientMinimap"), IE_Pressed, this, &AAoaCharacter::ToggleClientMinimapPanel);
	PlayerInputComponent->BindAction(TEXT("ToggleClientConfigEditor"), IE_Pressed, this, &AAoaCharacter::ToggleClientConfigEditorPanel);
	// U12: save/load rapido local (F5/F6)
	PlayerInputComponent->BindAction(TEXT("QuickSaveGame"), IE_Pressed, this, &AAoaCharacter::QuickSaveAction);
	PlayerInputComponent->BindAction(TEXT("QuickLoadGame"), IE_Pressed, this, &AAoaCharacter::QuickLoadAction);
}

void AAoaCharacter::ToggleWalkMode()
{
	DevSetWalkMode(!bWalkMode);
	Notify(bWalkMode ? TEXT("Modo caminhada (Walk)") : TEXT("Modo corrida (Run)"), 1.5f);
}

void AAoaCharacter::MoveForward(float Value)
{
	// U09.1: WASD nao movimenta o personagem no modo normal; apenas a camera livre de desenvolvimento (F10).
	if (CameraMode == EAoaCameraMode::FreeMove && Value != 0.f)
	{
		FreeCamMoveInput.X += Value;
	}
}

void AAoaCharacter::MoveRight(float Value)
{
	if (CameraMode == EAoaCameraMode::FreeMove && Value != 0.f)
	{
		FreeCamMoveInput.Y += Value;
	}
}

void AAoaCharacter::MoveFreeCamUp(float Value)
{
	if (CameraMode == EAoaCameraMode::FreeMove && Value != 0.f)
	{
		FreeCamMoveInput.Z += Value;
	}
}

void AAoaCharacter::MoveFreeCamZoom(float Value)
{
	if (CameraMode == EAoaCameraMode::FreeMove && Value != 0.f && Camera)
	{
		// roda do mouse: aproxima/afasta a camera livre ao longo da direcao de visao (distancia do personagem)
		FreeCamLocation += FreeCamRotation.Vector() * Value * 55.f;
		Camera->SetWorldLocationAndRotation(FreeCamLocation, FreeCamRotation);
	}
}

void AAoaCharacter::Turn(float Value)
{
	if (CameraMode == EAoaCameraMode::FreeMove)
	{
		FreeCamRotation.Yaw += Value * FreeCamLookSensitivity;
		return;
	}
	if (CameraMode == EAoaCameraMode::FollowCustom) { return; } // posicionamento confirmado: rotacao preservada
	if (bPlayerDead) { return; }
	if (Value != 0.f)
	{
		AddControllerYawInput(Value);
	}
}

void AAoaCharacter::LookUp(float Value)
{
	if (CameraMode == EAoaCameraMode::FreeMove)
	{
		FreeCamRotation.Pitch = FMath::Clamp(FreeCamRotation.Pitch + Value * FreeCamLookSensitivity, -85.f, 85.f);
		return;
	}
	if (CameraMode == EAoaCameraMode::FollowCustom) { return; } // posicionamento confirmado: rotacao preservada
	if (bPlayerDead) { return; }
	++LookUpCallCount;
	// R03-X camera fix: ControlRotation.Pitch negativo = olhando para baixo (camera alta),
	// positivo = olhando para cima (camera baixa). O clamp anterior [-40,+80] deixava a camera
	// descer abaixo do personagem olhando de baixo para cima e travar em +80 (AddControllerPitchInput
	// ainda aplicava InputPitchScale=-2.5, divergindo do Next calculado). Faixa efetiva de uso:
	// CameraPitchMax (80) de inclinacao para baixo e metade de -CameraPitchMin (20) para cima.
	// U13 camera fix: o limite superior de pitch fica sempre negativo (camera acima do centro do personagem).
	// Antes era permitido pitch positivo (ate +20) e arrastar o mouse puxava a camera para baixo do terreno,
	// mostrando o mapa por baixo da terra. Faixa segura: -CameraPitchMax (alto) ate -2 (quase horizontal, acima do chao).
	const float EffMin = -CameraPitchMax;
	const float EffMax = GetCameraPitchUpperLimit();
	const float Current = GetControlRotation().Pitch;
	const float Next = Current + Value;
	const bool bAllow = (Value == 0.f) || (Value > 0.f && Next <= EffMax) || (Value < 0.f && Next >= EffMin);

	// R03-F: throttle do log repetido por Tick — registra somente mudanca de estado (permitido/bloqueado)
	// ou no maximo 1 resumo por segundo (sem ocultar falhas: o bloqueio e sempre registrado).
	const double Now = GetNowSeconds();
	const bool bStateChanged = (bAllow != bLastLookUpAllowed);
	if (bStateChanged || LookUpWindowStart < 0.0 || (Now - LookUpWindowStart) >= 1.0)
	{
		UE_LOG(LogTemp, Log, TEXT("AoaLookUp[%s]: calls=%d suppressed=%.0f Value=%.2f Current=%.2f Next=%.2f min=%.1f max=%.1f allow=%d"),
			bStateChanged ? TEXT("state") : TEXT("1s"), LookUpCallCount, LookUpSuppressed, Value, Current, Next, CameraPitchMin, CameraPitchMax, (int32)bAllow);
		++LookUpLogCount;
		LookUpWindowStart = Now;
		LookUpSuppressed = 0.0;
	}
	else
	{
		LookUpSuppressed += 1.0;
	}
	bLastLookUpAllowed = bAllow;

	if (Value != 0.f && bAllow)
	{
		if (AController* C = GetController())
		{
			FRotator R = C->GetControlRotation();
			R.Pitch = FMath::Clamp(R.Pitch + Value, EffMin, EffMax);
			C->SetControlRotation(R);
		}
	}
}

void AAoaCharacter::DebugLookUp(float Value)
{
	LookUp(Value);
}

void AAoaCharacter::DebugMoveForward(float Value)
{
	MoveForward(Value);
}

void AAoaCharacter::DebugMoveRight(float Value)
{
	MoveRight(Value);
}

double AAoaCharacter::GetNowSeconds() const
{
	if (DebugClockOverride >= 0.0) { return DebugClockOverride; }
	const UWorld* World = GetWorld();
	return World ? static_cast<double>(World->GetTimeSeconds()) : 0.0;
}

void AAoaCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// Mundo Aberto (P-UE-44): gates de nivel/quest das 34 conexoes (bloqueia a travessia direta entre nucleos).
	UpdateWorldGateTravel();

	// Morte/respawn (U09): apos o tempo de respawn, renasce no ponto seguro com HP/MP cheios.
	if (bPlayerDead)
	{
		if (RespawnAtTime >= 0.0 && GetNowSeconds() >= RespawnAtTime)
		{
			RespawnPlayer();
		}
		else
		{
			return;
		}
	}

	// UE-CP-113: aplica teleporte de NPC (Snowman D0 0A -> F3 56) e Zen do servidor (EnterInfo / F3 57) na carteira
	if (UWorld* ServerWorld = GetWorld())
	{
		if (UAoaGameClientSubsystem* GC = ServerWorld->GetSubsystem<UAoaGameClientSubsystem>())
		{
			int32 TMap = 0, TX = 0, TY = 0;
			if (GC->ConsumeServerTeleport(TMap, TX, TY))
			{
				FVector Dest;
				if (UAoaOriginalMapLibrary::MuTileToWorld(TMap, TX, TY, Dest))
				{
					float GroundZ = 320.f;
					FHitResult GroundHit;
					FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaServerTeleportGround), false, this);
					if (ServerWorld->LineTraceSingleByChannel(GroundHit, FVector(Dest.X, Dest.Y, 4000.f), FVector(Dest.X, Dest.Y, -4000.f), ECC_Visibility, Params))
					{
						const float HalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
						GroundZ = GroundHit.ImpactPoint.Z + HalfH + 2.f;
					}
					Dest.Z = GroundZ;
					if (UCharacterMovementComponent* Cmc = GetCharacterMovement()) { Cmc->StopMovementImmediately(); }
					SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
					SetRespawnPoint(Dest);
					Notify(FString::Printf(TEXT("Teleporte do NPC concluido: mapa %d (%d,%d)"), TMap, TX, TY), 3.5f);
				}
			}
			int64 TargetZen = 0;
			bool bApplyZen = GC->ConsumeServerZen(TargetZen);
			if (!bApplyZen && LastAppliedServerZen < 0 && GC->GetSessionState() == 3 && GC->GetEnterInfo().Result == 0)
			{
				TargetZen = GC->GetEnterInfo().Zen;
				bApplyZen = true;
			}
			if (bApplyZen && Wallet)
			{
				const int64 Cur = Wallet->GetBalance();
				const int64 Delta = TargetZen - Cur;
				if (Delta > 0) { Wallet->TryCredit(Delta); }
				else if (Delta < 0) { Wallet->TryDebit(FMath::Min(Cur, -Delta)); }
				LastAppliedServerZen = TargetZen;
			}
		}
	}

	// Pulso de luz da evolucao de nivel (feedback visual).
	if (LevelUpLight && GetWorld())
	{
		const double WNow = static_cast<double>(GetWorld()->GetTimeSeconds());
		const double Remaining = LevelUpLightEndTime - WNow;
		if (Remaining <= 0.0)
		{
			LevelUpLight->DestroyComponent();
			LevelUpLight = nullptr;
		}
		else
		{
			LevelUpLight->SetIntensity(LevelUpLightIntensity * FMath::Clamp(static_cast<float>(Remaining / 1.2), 0.f, 1.f));
		}
	}

	if (Controller && CameraMode == EAoaCameraMode::Follow)
	{
		// U13 camera fix: MESMA faixa do LookUp, incluindo o limite superior negativo (-2).
		// Antes este clamp do Tick usava +20 e desfazia o limite do LookUp, puxando a camera para
		// baixo do terreno (mostrava o mapa por baixo da terra ao clicar/arrastar).
		const float EffMin = -CameraPitchMax;
		const float EffMax = GetCameraPitchUpperLimit();
		FRotator R = Controller->GetControlRotation();
		const float ClampedPitch = FMath::Clamp(R.Pitch, EffMin, EffMax);
		if (!FMath::IsNearlyEqual(ClampedPitch, R.Pitch, 0.01f))
		{
			R.Pitch = ClampedPitch;
			Controller->SetControlRotation(R);
		}
	}

	// Camera livre (F10/U09.1): em FreeMove aplica WASD/mouse/Space/C/roda na camera desacoplada;
	// em FollowCustom a camera acompanha o personagem preservando offset relativo e rotacao escolhidos.
	if (CameraMode == EAoaCameraMode::FreeMove && Camera)
	{
		if (!FreeCamMoveInput.IsNearlyZero(1e-4f))
		{
			const FRotationMatrix Rot(FreeCamRotation);
			const FVector Fwd = FreeCamRotation.Vector();
			const FVector Right = Rot.GetUnitAxis(EAxis::Y);
			FreeCamLocation += (Fwd * FreeCamMoveInput.X + Right * FreeCamMoveInput.Y + FVector::UpVector * FreeCamMoveInput.Z) * FreeCamSpeed * DeltaSeconds;
			FreeCamMoveInput = FVector::ZeroVector;
		}
		Camera->SetWorldLocationAndRotation(FreeCamLocation, FreeCamRotation);
	}
	else if (CameraMode == EAoaCameraMode::FollowCustom)
	{
		ApplyFollowCustomCamera(DeltaSeconds);
	}

	// Movimentacao por clique (U09.1): segue o caminho NavMesh com movimento real (AddMovementInput)
	TickClickMovement(DeltaSeconds);
	// UE-CP-119: voo das asas de dragao (subir/descer/aterrissar) e animacao propria das asas
	UpdateFlight(DeltaSeconds);
	// UE-CP-121: area segura (Terrain.att bit SafeZone) + flutuacao com asas fora da area segura + velocidade original
	UpdateSafeZoneAndLocomotionSpeed(DeltaSeconds);
	SyncDragonWingsAnim();

	// ancora a malha ao capsule (root motion dos clipes nao desloca o personagem do capsule)
	if (CharacterMesh)
	{
		CharacterMesh->SetRelativeLocation(MeshBaseOffset + FVector(0.f, 0.f, CurrentWingHoverZ));
	}
	if (DragonWingsVisual && bDragonWingsEquipped)
	{
		const FVector WingsBaseLoc(MeshBaseOffset.X, 0.f, MeshBaseOffset.Z);
		DragonWingsVisual->SetRelativeLocation(WingsBaseLoc + DragonWingsOffset + FVector(0.f, 0.f, CurrentWingHoverZ));
	}
	if (bDragonAnyEquipped)
	{
		const FVector DragonRelLoc(MeshBaseOffset.X, 0.f, MeshBaseOffset.Z + CurrentWingHoverZ);
		for (USkeletalMeshComponent* Comp : DragonArmorVisuals) { if (Comp) { Comp->SetRelativeLocation(DragonRelLoc); } }
	}
	// UE-CP-121: limpa numeros de dano flutuantes expirados
	if (FloatingTexts.Num() > 0)
	{
		const double NowTxt = GetNowSeconds();
		FloatingTexts.RemoveAll([NowTxt](const FAoaFloatingText& F) { return NowTxt - F.StartTime >= F.Duration; });
	}

	// estado de locomoção vem do movimento real (velocidade), nao do clipe
	const bool bMoving = GetVelocity().Size2D() > 20.f || bPreviewForceMove;
	if (bTempAnimActive)
	{
		if (GetNowSeconds() >= TempAnimEndTime)
		{
			bTempAnimActive = false;
			PlayAnimState(bMoving ? EAoaAnimState::Move : EAoaAnimState::Idle);
		}
	}
	else if (AnimState == EAoaAnimState::Idle || AnimState == EAoaAnimState::Move)
	{
		const EAoaAnimState Desired = bMoving ? EAoaAnimState::Move : EAoaAnimState::Idle;
		if (Desired != AnimState)
		{
			PlayAnimState(Desired);
		}
		else if (AnimState == EAoaAnimState::Move && ((bUsingWalkClip != ((bWalkMode || bTownPose) && !bWingHoverMode && !bFlying)) || (bUsingWingFlyClip != (bWingHoverMode || bFlying))))
		{
			// troca Walk/Run/Fly quando o modo de locomocao/safe zone/asas muda em movimento
			PlayAnimState(EAoaAnimState::Move);
		}
		else if (AnimState == EAoaAnimState::Idle && bUsingWingFlyClip != (bWingHoverMode || bFlying))
		{
			PlayAnimState(EAoaAnimState::Idle);
		}
	}
	// SC-01G: modular body follows the final animation state of this frame (Idle/armed layer/retarget).
	UpdateModularBodyPose();
}

// ---------------------------------------------------------------- Camera livre (F10)
float AAoaCharacter::GetClipDuration(const UAnimSequence* Clip)
{
	if (!Clip) { return 0.3f; }
	// RateScale corrige os clipes de 30 fps para a velocidade original do acervo (Xulek AnimationSpeed*PlaySpeed).
	return static_cast<float>(Clip->GetPlayLength()) / FMath::Max(0.01f, Clip->RateScale);
}

void AAoaCharacter::ToggleFreeCamera()
{
	if (CameraMode == EAoaCameraMode::Follow)
	{
		// 1o toque F10: libera a camera para posicionamento 3D livre
		if (Camera)
		{
			FreeCamLocation = Camera->GetComponentLocation();
			FreeCamRotation = Camera->GetComponentRotation();
			FreeCamRotation.Roll = 0.f;
			Camera->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			Camera->bUsePawnControlRotation = false;
			Camera->SetWorldLocationAndRotation(FreeCamLocation, FreeCamRotation);
		}
		CameraMode = EAoaCameraMode::FreeMove;
		FreeCamMoveInput = FVector::ZeroVector;
		CancelClickMove(true);
		Notify(TEXT("Camera 3D livre: mouse gira, WASD/Space/C/roda posicionam | F10 confirma | F9 padrao"), 4.0f);
	}
	else if (CameraMode == EAoaCameraMode::FreeMove)
	{
		// 2o toque F10: confirma o posicionamento; a camera passa a ACOMPANHAR o personagem
		// preservando exatamente rotacao e deslocamento relativo escolhidos (nao fica fixa no mundo).
		FreeCamRotation.Roll = 0.f;
		CustomCamRotation = FreeCamRotation;
		CustomCamOffset = FreeCamLocation - GetActorLocation();
		CameraMode = EAoaCameraMode::FollowCustom;
		FreeCamMoveInput = FVector::ZeroVector;
		bCustomCamInitialized = false;
		bCustomCamColliding = false;
		if (Camera) { Camera->SetWorldLocationAndRotation(FreeCamLocation, CustomCamRotation); }
		Notify(TEXT("Camera confirmada: acompanhando com o angulo/posicao escolhidos | F10 ajusta | F9 padrao"), 4.0f);
	}
	else // FollowCustom -> FreeMove: libera novamente para ajustes a partir da posicao atual
	{
		if (Camera)
		{
			FreeCamLocation = Camera->GetComponentLocation();
			FreeCamRotation = CustomCamRotation;
			FreeCamRotation.Roll = 0.f;
		}
		CameraMode = EAoaCameraMode::FreeMove;
		FreeCamMoveInput = FVector::ZeroVector;
		CancelClickMove(true);
		Notify(TEXT("Camera 3D livre novamente: ajuste e pressione F10 para confirmar"), 3.5f);
	}
}

void AAoaCharacter::ReturnToFollowCamera()
{
	// F9: restaura o posicionamento padrao da camera de acompanhamento
	CameraMode = EAoaCameraMode::Follow;
	FreeCamMoveInput = FVector::ZeroVector;
	CustomCamOffset = FVector::ZeroVector;
	CustomCamRotation = FRotator::ZeroRotator;
	bCustomCamInitialized = false;
	if (Camera && SpringArm)
	{
		Camera->AttachToComponent(SpringArm, FAttachmentTransformRules::SnapToTargetNotIncludingScale, USpringArmComponent::SocketName);
		Camera->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		Camera->bUsePawnControlRotation = false;
		SpringArm->TargetArmLength = CameraDistance;
		SpringArm->SetRelativeRotation(FRotator::ZeroRotator);
	}
	if (AController* C = GetController())
	{
		C->SetControlRotation(DefaultFollowRotation);
	}
	Notify(TEXT("Camera padrao de acompanhamento restaurada (F9)"), 2.5f);
}

void AAoaCharacter::ApplyFollowCustomCamera(float DeltaSeconds, bool bSnap)
{
	if (!Camera) { return; }
	// U09.4: camera confirmada NUNCA se aproxima do personagem por causa de objetos/props/paredes.
	// Mantem sempre exatamente o offset e a rotacao escolhidos (sem sweep de colisao, sem zoom involuntario).
	const FVector Desired = GetActorLocation() + CustomCamOffset;
	CustomCamSafeLocation = Desired;
	bCustomCamInitialized = true;
	bCustomCamColliding = false;
	Camera->SetWorldLocationAndRotation(Desired, CustomCamRotation);
}

void AAoaCharacter::DevMoveFreeCamera(FVector Delta, FRotator DeltaRot)
{
	if (CameraMode != EAoaCameraMode::FreeMove) { return; }
	FreeCamLocation += Delta;
	FreeCamRotation.Yaw += DeltaRot.Yaw;
	FreeCamRotation.Pitch = FMath::Clamp(FreeCamRotation.Pitch + DeltaRot.Pitch, -85.f, 85.f);
	FreeCamRotation.Roll = 0.f;
	if (Camera) { Camera->SetWorldLocationAndRotation(FreeCamLocation, FreeCamRotation); }
}

// ---------------------------------------------------------------- Movimentacao por clique / UI (U09.1)
void AAoaCharacter::ApplyGameplayInputMode()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (IsAnyOverlayOpen()) { return; }
	PC->bShowMouseCursor = true;
	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);
}

bool AAoaCharacter::IsAnyOverlayOpen() const
{
	return (InventoryWidget && InventoryWidget->IsInViewport())
		|| (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())
		|| (MerchantWidget && MerchantWidget->IsInViewport())
		|| (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())
		|| (EventWidget && EventWidget->IsInViewport())
		|| (EventInstanceWidget && EventInstanceWidget->IsInViewport())
		|| (SocialWidget && SocialWidget->IsInViewport())
		|| (TradeWidget && TradeWidget->IsInViewport())
		|| (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())
		|| (StatusWidget && StatusWidget->IsInViewport())
		|| (ClientCharacterWidget && ClientCharacterWidget->IsInViewport())
		|| (ClientFriendsWidget && ClientFriendsWidget->IsInViewport())
		|| (ClientMenuWidget && ClientMenuWidget->IsInViewport())
		|| (NpcDialogWidget && NpcDialogWidget->IsInViewport());
}

void AAoaCharacter::PresentPanel(UUserWidget* Widget, int32 ZOrder)
{
	if (!Widget) { return; }
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport() && Widget != EventInstanceWidget)
	{
		EventInstanceWidget->RemoveFromParent();
	}
	Widget->AddToViewport(ZOrder);
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	PC->SetShowMouseCursor(true);
	FInputModeGameAndUI Mode;
	Mode.SetWidgetToFocus(Widget->TakeWidget());
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	Mode.SetHideCursorDuringCapture(false);
	PC->SetInputMode(Mode);
}

bool AAoaCharacter::IsPointerOverUi() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->bShowMouseCursor) { return false; }
	if (!FSlateApplication::IsInitialized()) { return false; }
	const FVector2D Cursor = FSlateApplication::Get().GetCursorPos();
	// UE-CP-119: botao "Voar Rapido" do HUD conta como UI (clique nele nao movimenta o personagem)
	if (AAoaHud* FlightHud = Cast<AAoaHud>(PC->GetHUD())) { if (FlightHud->IsPointerOverFlightButton()) { return true; } }
	auto OverWidget = [&Cursor](const UUserWidget* W) -> bool
	{
		if (!W || !W->IsInViewport()) { return false; }
		const FGeometry G = W->GetCachedGeometry();
		const FVector2D Local = G.AbsoluteToLocal(Cursor);
		const FVector2D Size = G.GetLocalSize();
		return Local.X >= 0.f && Local.Y >= 0.f && Local.X <= Size.X && Local.Y <= Size.Y;
	};
	return OverWidget(InventoryWidget) || OverWidget(ClassicInventoryWidget) || OverWidget(MerchantWidget) || OverWidget(ClassicMerchantWidget) || OverWidget(EventWidget) || OverWidget(EventInstanceWidget) || OverWidget(SocialWidget) || OverWidget(TradeWidget) || OverWidget(ClassicTradeWidget) || OverWidget(StatusWidget)
		|| OverWidget(ClientCharacterWidget) || OverWidget(ClientFriendsWidget) || OverWidget(ClientMenuWidget) || OverWidget(NpcDialogWidget);
}

bool AAoaCharacter::IsScreenPositionOverUi(float ScreenX, float ScreenY) const
{
	if (!FSlateApplication::IsInitialized()) { return false; }
	UWorld* World = GetWorld();
	if (!World) { return false; }
	UGameViewportClient* VP = World->GetGameViewport();
	if (!VP) { return false; }
	TSharedPtr<SViewport> ViewportWidget = VP->GetGameViewportWidget();
	if (!ViewportWidget.IsValid()) { return false; }
	const FGeometry ViewportGeom = ViewportWidget->GetCachedGeometry();
	const FVector2D Abs = ViewportGeom.LocalToAbsolute(FVector2D(ScreenX, ScreenY));
	// UE-CP-119: botao "Voar Rapido" do HUD
	if (APlayerController* PC2 = Cast<APlayerController>(GetController())) { if (AAoaHud* FlightHud = Cast<AAoaHud>(PC2->GetHUD())) { if (FlightHud->IsAbsolutePositionOverFlightButton(Abs)) { return true; } } }
	auto OverWidget = [&Abs](const UUserWidget* W) -> bool
	{
		if (!W || !W->IsInViewport()) { return false; }
		const FGeometry G = W->GetCachedGeometry();
		const FVector2D Local = G.AbsoluteToLocal(Abs);
		const FVector2D Size = G.GetLocalSize();
		return Local.X >= 0.f && Local.Y >= 0.f && Local.X <= Size.X && Local.Y <= Size.Y;
	};
	return OverWidget(InventoryWidget) || OverWidget(ClassicInventoryWidget) || OverWidget(MerchantWidget) || OverWidget(ClassicMerchantWidget) || OverWidget(EventWidget) || OverWidget(EventInstanceWidget) || OverWidget(SocialWidget) || OverWidget(TradeWidget) || OverWidget(ClassicTradeWidget) || OverWidget(StatusWidget)
		|| OverWidget(ClientCharacterWidget) || OverWidget(ClientFriendsWidget) || OverWidget(ClientMenuWidget) || OverWidget(NpcDialogWidget);
}

void AAoaCharacter::OnClickMoveOrInteract()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	float X = 0.f, Y = 0.f;
	if (!PC->GetMousePosition(X, Y)) { return; }
	ProcessClickAtScreenPosition(X, Y);
}

FString AAoaCharacter::DevClickAtScreenPosition(float ScreenX, float ScreenY)
{
	return ProcessClickAtScreenPosition(ScreenX, ScreenY);
}

FString AAoaCharacter::ProcessClickAtScreenPosition(float ScreenX, float ScreenY)
{
	if (bPlayerDead) { return TEXT("dead"); }
	if (IsPointerOverUi() || IsScreenPositionOverUi(ScreenX, ScreenY)) { return TEXT("ui"); }
	if (CameraMode == EAoaCameraMode::FreeMove) { return TEXT("free_camera"); }
	APlayerController* PC = Cast<APlayerController>(GetController());
	UWorld* World = GetWorld();
	if (!PC || !World) { return TEXT("no_controller"); }
	FVector Start, Dir;
	if (!PC->DeprojectScreenPositionToWorld(ScreenX, ScreenY, Start, Dir)) { return TEXT("deproject_failed"); }
	const FVector End = Start + Dir * 250000.f;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaClickTrace), true, this);

	// 1) Monstros: capsulas usam perfil Pawn (bloqueiam Pawn, ignoram Visibility) -> trace dedicado no canal Pawn.
	FHitResult PawnHit;
	if (World->LineTraceSingleByChannel(PawnHit, Start, End, ECC_Pawn, Params))
	{
		if (AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(PawnHit.GetActor()))
		{
			if (Enemy->GetAttributes() && Enemy->GetAttributes()->IsAlive())
			{
				CurrentTarget = Enemy;
				const double Dist = FVector::Dist(GetActorLocation(), Enemy->GetActorLocation());
				const FAoaSkillDef* Basic = Combat ? Combat->FindSkill(FAoaSkillRegistry::BasicAttackId) : nullptr;
				const float BasicRange = Basic ? Basic->RangeCm : 250.f;
				if (Dist <= static_cast<double>(BasicRange) + 0.01 && Combat)
				{
					const FAoaCombatResult R = Combat->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Enemy, GetNowSeconds());
					if (R.bSuccess) { LastCombatTime = GetNowSeconds(); }
					else { Notify(FString::Printf(TEXT("Alvo: %s (%s)"), *Enemy->GetEnemyDisplayName(), *R.Detail), 2.5f); }
				}
				else
				{
					Notify(FString::Printf(TEXT("Alvo selecionado: %s (Nv %d) - clique novamente quando estiver ao alcance"), *Enemy->GetEnemyDisplayName(), Enemy->GetEffectiveLevel()), 2.8f);
				}
				return TEXT("monster");
			}
		}
	}

	// 2) Objetos/NPC/loot/terreno: trace de visibilidade
	FHitResult VisHit;
	if (!World->LineTraceSingleByChannel(VisHit, Start, End, ECC_Visibility, Params)) { return TEXT("none"); }
	AActor* HitActor = VisHit.GetActor();
	if (!HitActor) { return TEXT("none"); }

	if (AAoaMerchantActor* Merchant = Cast<AAoaMerchantActor>(HitActor))
	{
		if (Merchant->IsNpcTalk())
		{
			// UE-CP-099: Leo (371), Papai Noel (465) e mordomos Gens (543/544) abrem o dialogo NpcTalk (C1 30)
			if (FVector::Dist2D(GetActorLocation(), Merchant->GetActorLocation()) <= 380.f)
			{
				OpenNpcTalkPanel(Merchant->NpcTalkClass);
				return TEXT("npc_talk");
			}
			Notify(TEXT("Aproxime-se do NPC para conversar"), 2.5f);
			return TEXT("npc_talk_far");
		}
		if (FVector::Dist2D(GetActorLocation(), Merchant->GetActorLocation()) <= 380.f)
		{
			if (Merchant->IsTeleporter())
			{
				Merchant->TeleportPlayer(this);
				return TEXT("npc_teleporter");
			}
			OpenNpcDialog(Merchant);
			return TEXT("npc");
		}
		Notify(Merchant->IsTeleporter() ? FString(TEXT("Aproxime-se do NPC para viajar")) : FString(TEXT("Aproxime-se do comerciante para negociar")), 2.5f);
		return Merchant->IsTeleporter() ? TEXT("npc_teleporter_far") : TEXT("npc_far");
	}

	if (AAoaEventPortalActor* EventPortal = Cast<AAoaEventPortalActor>(HitActor))
	{
		if (FVector::Dist2D(GetActorLocation(), EventPortal->GetActorLocation()) <= 480.f)
		{
			OpenEventInstancePanel(EventPortal);
			return TEXT("event_portal");
		}
		Notify(TEXT("Aproxime-se do portal de eventos para escolher uma instancia"), 2.5f);
		return TEXT("event_portal_far");
	}

	if (AAoaArenaPortalActor* ArenaPortal = Cast<AAoaArenaPortalActor>(HitActor))
	{
		if (FVector::Dist2D(GetActorLocation(), ArenaPortal->GetActorLocation()) <= 420.f)
		{
			if (UAoaOriginalEventDirector* EV = World->GetSubsystem<UAoaOriginalEventDirector>())
			{
				if (ArenaPortal->IsObjectiveMarker()) { EV->TryInteractArenaObjective(this); return TEXT("arena_objective"); }
				EV->EnterArenaFromPortal(ArenaPortal->GetArenaEventFile(), this);
				return TEXT("arena_portal");
			}
		}
		Notify(TEXT("Aproxime-se do portal da arena para entrar"), 2.5f);
		return TEXT("arena_portal_far");
	}

	if (AAoaLootEntity* Loot = Cast<AAoaLootEntity>(HitActor))
	{
		AAoaLootManager* Manager = nullptr;
		for (TActorIterator<AAoaLootManager> It(World); It; ++It) { Manager = *It; break; }
		if (Manager && Inventory)
		{
			const FString Summary = Loot->GetLootSummary();
			const FAoaLootResult R = Manager->TryCollect(Loot, Inventory, GetActorLocation(), PlayerId, GetNowSeconds());
			Notify(R.bSuccess ? FString::Printf(TEXT("Coletado: %s"), *Summary) : FString::Printf(TEXT("Coleta recusada: %s"), *R.Detail), 2.5f);
		}
		return TEXT("loot");
	}

	if (HitActor->ActorHasTag(TEXT("AoaGround")))
	{
		return RequestMoveToLocation(VisHit.ImpactPoint, true) ? TEXT("ground_move") : TEXT("ground_blocked");
	}
	Notify(TEXT("Clique em obstaculo: escolha uma area de terreno navegavel"), 2.2f);
	return TEXT("obstacle");
}

bool AAoaCharacter::RequestMoveToLocation(const FVector& WorldLocation, bool bProjectToNavMesh)
{
	if (bPlayerDead) { return false; }
	UWorld* World = GetWorld();
	if (!World) { return false; }
	if (CameraMode == EAoaCameraMode::FreeMove) { return false; }
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys)
	{
		Notify(TEXT("Navegacao indisponivel neste mapa"), 2.5f);
		return false;
	}
	const bool bWorldOpen = World->GetMapName().Contains(TEXT("WorldOpen"));
	auto StartDirectTransitionMove = [this](const FVector& DirectGoal, const TCHAR* Reason) -> bool
	{
		if (FVector::Dist2D(GetActorLocation(), DirectGoal) <= ClickAcceptanceRadius)
		{
			CancelClickMove(true);
			return true;
		}
		ClickPathPoints.Reset();
		TArray<FVector> MacroPath;
		if (UAoaWorldMacroNavLibrary::FindMacroPath(GetActorLocation(), DirectGoal, MacroPath) && MacroPath.Num() >= 2)
		{
			ClickPathPoints = MacroPath;
		}
		else
		{
			ClickPathPoints.Add(GetActorLocation());
			ClickPathPoints.Add(DirectGoal);
		}
		ClickDestination = DirectGoal;
		ClickPathIndex = 1;
		bClickDirectFallback = true;
		bClickMoving = true;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[AoA]: macro-navegacao %d pontos de (%.0f,%.0f) para (%.0f,%.0f)"), ClickPathPoints.Num(), GetActorLocation().X, GetActorLocation().Y, DirectGoal.X, DirectGoal.Y);
		ClickPrevLocation = GetActorLocation();
		bHasClickPrev = true;
		ClickAvoidSide = 0.f; ClickAvoidTimer = 0.f; ClickStuckTimer = 0.f; ClickRepathCooldown = 0.f; ClickRepathCount = 0;
		ClickStuckAnchor = GetActorLocation();
		Notify(FString::Printf(TEXT("%s: caminhando para (%.0f, %.0f)"), Reason, DirectGoal.X, DirectGoal.Y), 1.8f);
		return true;
	};
	FVector Goal = WorldLocation;
	if (bProjectToNavMesh)
	{
		FNavLocation Projected;
		const FVector Extent(180.f, 180.f, 400.f);
		if (!NavSys->ProjectPointToNavigation(WorldLocation, Projected, Extent))
		{
			// P-UE-43 (CP-047): nas transicoes do Mundo Aberto nao ha NavMesh continuo; segue direto com colisao/desvio.
			if (bWorldOpen) { return StartDirectTransitionMove(WorldLocation, TEXT("Transicao")); }
			Notify(TEXT("Destino invalido: fora do terreno navegavel"), 2.5f);
			return false;
		}
		Goal = Projected.Location;
	}
	UNavigationPath* Path = NavSys->FindPathToLocationSynchronously(this, GetActorLocation(), Goal, this);
	const bool bPathValid = Path && Path->IsValid() && Path->PathPoints.Num() > 0;
	const bool bPathReachesGoal = bPathValid && FVector::Dist2D(Path->PathPoints.Last(), Goal) <= 180.f;
	if (!bPathValid || (bWorldOpen && !bPathReachesGoal))
	{
		if (bWorldOpen) { return StartDirectTransitionMove(Goal, TEXT("Transicao")); }
		Notify(TEXT("Nenhum caminho navegavel ate o destino"), 2.5f);
		return false;
	}
	if (Path->PathPoints.Num() == 1 || FVector::Dist2D(GetActorLocation(), Goal) <= ClickAcceptanceRadius)
	{
		CancelClickMove(true);
		return true;
	}
	ClickPathPoints = Path->PathPoints;
	ClickDestination = Goal;
	ClickPathIndex = 1;
	bClickDirectFallback = false;
	// pontos iniciais dentro do raio de aceitacao sao pulados
	while (ClickPathIndex < ClickPathPoints.Num() - 1 && FVector::Dist2D(GetActorLocation(), ClickPathPoints[ClickPathIndex]) <= ClickAcceptanceRadius)
	{
		++ClickPathIndex;
	}
	bClickMoving = true;
	ClickPrevLocation = GetActorLocation();
	bHasClickPrev = true;
	ClickAvoidSide = 0.f; ClickAvoidTimer = 0.f; ClickStuckTimer = 0.f; ClickRepathCooldown = 0.f; ClickRepathCount = 0;
	ClickStuckAnchor = GetActorLocation();
	Notify(FString::Printf(TEXT("Caminhando para (%.0f, %.0f)"), Goal.X, Goal.Y), 1.6f);
	return true;
}

void AAoaCharacter::CancelClickMove(bool bStopMovement)
{
	bClickMoving = false;
	bClickDirectFallback = false;
	ClickPathPoints.Reset();
	ClickPathIndex = 0;
	bHasClickPrev = false;
	ClickAvoidSide = 0.f; ClickAvoidTimer = 0.f; ClickStuckTimer = 0.f; ClickRepathCooldown = 0.f; ClickRepathCount = 0;
	if (bStopMovement)
	{
		if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
		{
			MoveComp->StopMovementImmediately();
		}
	}
}

void AAoaCharacter::DevSetClickPath(const TArray<FVector>& Points)
{
	if (Points.Num() == 0)
	{
		CancelClickMove(true);
		return;
	}
	ClickPathPoints = Points;
	ClickDestination = Points.Last();
	ClickPathIndex = Points.Num() > 1 ? 1 : 0;
	bClickDirectFallback = false;
	ClickPrevLocation = GetActorLocation();
	bHasClickPrev = true;
	bClickMoving = true;
	ClickAvoidSide = 0.f; ClickAvoidTimer = 0.f; ClickStuckTimer = 0.f; ClickRepathCooldown = 0.f; ClickRepathCount = 0;
	ClickStuckAnchor = GetActorLocation();
}

float AAoaCharacter::SweepClickObstacle(const FVector& Dir, float Range, const FCollisionQueryParams& Params) const
{
	UWorld* World = GetWorld();
	if (!World) { return Range; }
	const UCapsuleComponent* Capsule = GetCapsuleComponent();
	const float Radius = FMath::Max(28.f, (Capsule ? Capsule->GetScaledCapsuleRadius() : 42.f) * 0.88f);
	const float HalfHeight = FMath::Max(55.f, (Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 88.f) * 0.78f);
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, 22.f);
	FHitResult Hit;
	if (World->SweepSingleByChannel(Hit, Start, Start + Dir.GetSafeNormal() * Range, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(Radius, HalfHeight), Params))
	{
		if (Hit.GetActor() && Hit.GetActor() != this)
		{
			return FVector::Dist2D(Hit.Location, Start);
		}
	}
	return Range;
}

bool AAoaCharacter::RebuildClickPathToDestination()
{
	UWorld* World = GetWorld();
	if (!World || ClickDestination.IsNearlyZero()) { return false; }
	// Fallback de transicao (fora do NavMesh): reconstroi a reta para o destino mantendo o desvio de obstaculos.
	if (bClickDirectFallback)
	{
		ClickPathPoints.Reset();
		TArray<FVector> MacroPath;
		if (UAoaWorldMacroNavLibrary::FindMacroPath(GetActorLocation(), ClickDestination, MacroPath) && MacroPath.Num() >= 2)
		{
			ClickPathPoints = MacroPath;
		}
		else
		{
			ClickPathPoints.Add(GetActorLocation());
			ClickPathPoints.Add(ClickDestination);
		}
		ClickPathIndex = 1;
		++ClickRepathCount;
		ClickStuckTimer = 0.f;
		ClickStuckAnchor = GetActorLocation();
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[AoA]: macro-navegacao repath #%d (%d pontos) em (%.0f,%.0f) ate (%.0f,%.0f)"), ClickRepathCount, ClickPathPoints.Num(), GetActorLocation().X, GetActorLocation().Y, ClickDestination.X, ClickDestination.Y);
		return true;
	}
	UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	if (!NavSys) { return false; }
	UNavigationPath* Path = NavSys->FindPathToLocationSynchronously(this, GetActorLocation(), ClickDestination, this);
	if (!Path || !Path->IsValid() || Path->PathPoints.Num() == 0) { return false; }
	if (Path->PathPoints.Num() > 1)
	{
		ClickPathPoints = Path->PathPoints;
		ClickPathIndex = 1;
		while (ClickPathIndex < ClickPathPoints.Num() - 1 && FVector::Dist2D(GetActorLocation(), ClickPathPoints[ClickPathIndex]) <= ClickAcceptanceRadius)
		{
			++ClickPathIndex;
		}
	}
	++ClickRepathCount;
	ClickStuckTimer = 0.f;
	ClickStuckAnchor = GetActorLocation();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U13]: repath de clique #%d (%d pontos) em (%.0f, %.0f) ate (%.0f, %.0f)"),
		ClickRepathCount, ClickPathPoints.Num(), GetActorLocation().X, GetActorLocation().Y, ClickDestination.X, ClickDestination.Y);
	return true;
}

FVector AAoaCharacter::ComputeClickSteerDirection(const FVector& BaseDir, float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World) { return BaseDir; }
	UCharacterMovementComponent* MoveComp = GetCharacterMovement();
	const float WalkSpeedNow = MoveComp ? MoveComp->MaxWalkSpeed : WalkSpeed;
	const FVector Loc = GetActorLocation();

	// 1) Deteccao de travamento: sem progresso real por 0.35s -> desvia para o lado e recalcula rota no NavMesh.
	if (FVector::Dist2D(Loc, ClickStuckAnchor) > 18.f)
	{
		ClickStuckAnchor = Loc;
		ClickStuckTimer = 0.f;
	}
	else
	{
		ClickStuckTimer += DeltaSeconds;
	}
	ClickRepathCooldown = FMath::Max(0.f, ClickRepathCooldown - DeltaSeconds);
	ClickAvoidTimer = FMath::Max(0.f, ClickAvoidTimer - DeltaSeconds);

	// 2) Sonda de obstaculos a frente (capsula do personagem) e escolhe lado com maior espaco livre.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaClickObstacleAvoid), false, this);
	Params.AddIgnoredActor(this);
	for (TActorIterator<APawn> It(World); It; ++It) { Params.AddIgnoredActor(*It); }
	const float LookAhead = FMath::Clamp(WalkSpeedNow * 0.32f, 120.f, 190.f);
	const float DirectClear = SweepClickObstacle(BaseDir, LookAhead, Params);
	if (DirectClear < LookAhead)
	{
		if (ClickAvoidTimer <= 0.f || ClickAvoidSide == 0.f)
		{
			const FVector LeftDir = BaseDir.RotateAngleAxis(-55.f, FVector::UpVector);
			const FVector RightDir = BaseDir.RotateAngleAxis(55.f, FVector::UpVector);
			float LeftClear = SweepClickObstacle(LeftDir, LookAhead, Params);
			float RightClear = SweepClickObstacle(RightDir, LookAhead, Params);
			if (LeftClear < 70.f && RightClear < 70.f)
			{
				LeftClear = FMath::Max(LeftClear, SweepClickObstacle(BaseDir.RotateAngleAxis(-95.f, FVector::UpVector), LookAhead, Params));
				RightClear = FMath::Max(RightClear, SweepClickObstacle(BaseDir.RotateAngleAxis(95.f, FVector::UpVector), LookAhead, Params));
			}
			ClickAvoidSide = (RightClear >= LeftClear) ? 1.f : -1.f;
		}
		ClickAvoidTimer = FMath::Max(ClickAvoidTimer, 0.40f);
	}
	if (ClickStuckTimer > 0.35f)
	{
		if (ClickAvoidSide == 0.f)
		{
			const float LeftClear = SweepClickObstacle(BaseDir.RotateAngleAxis(-65.f, FVector::UpVector), LookAhead, Params);
			const float RightClear = SweepClickObstacle(BaseDir.RotateAngleAxis(65.f, FVector::UpVector), LookAhead, Params);
			ClickAvoidSide = (RightClear >= LeftClear) ? 1.f : -1.f;
		}
		ClickAvoidTimer = FMath::Max(ClickAvoidTimer, 0.55f);
		if (ClickRepathCooldown <= 0.f && ClickRepathCount < 4)
		{
			RebuildClickPathToDestination();
			ClickRepathCooldown = 0.65f;
		}
		ClickStuckTimer = 0.f;
		ClickStuckAnchor = Loc;
	}

	// 3) Steering: mistura direcao ao ponto do caminho com vetor lateral enquanto o desvio estiver ativo.
	if (ClickAvoidTimer > 0.f && ClickAvoidSide != 0.f)
	{
		const FVector Side = FVector(-BaseDir.Y, BaseDir.X, 0.f).GetSafeNormal() * ClickAvoidSide;
		// se o lado escolhido tambem fechou, tenta o lado oposto
		const float SideClear = SweepClickObstacle(Side, 95.f, Params);
		if (SideClear < 45.f)
		{
			ClickAvoidSide = -ClickAvoidSide;
		}
		const FVector Steer = (BaseDir * 0.45f + Side * 0.90f).GetSafeNormal();
		return Steer;
	}
	return BaseDir;
}

void AAoaCharacter::TickClickMovement(float DeltaSeconds)
{
	if (!bClickMoving) { return; }
	if (bPlayerDead || CameraMode == EAoaCameraMode::FreeMove || !ClickPathPoints.IsValidIndex(ClickPathIndex))
	{
		CancelClickMove(true);
		return;
	}
	const FVector Loc = GetActorLocation();
	FVector Target = ClickPathPoints[ClickPathIndex];
	int32 Guard = 0;
	while (Guard++ < 8)
	{
		// Chegada por distancia OU por cruzamento do segmento percorrido no frame (robusto a passos grandes de dt:
		// evita atravessar o destino e voltar, o que causava giro de 180 graus ao parar).
		bool bReached = FVector::Dist2D(Loc, Target) <= ClickAcceptanceRadius;
		if (!bReached && bHasClickPrev)
		{
			const FVector2D P(ClickPrevLocation.X, ClickPrevLocation.Y);
			const FVector2D L(Loc.X, Loc.Y);
			const FVector2D T(Target.X, Target.Y);
			const FVector2D Seg = L - P;
			const float Len2 = Seg.SizeSquared();
			if (Len2 > 1.f)
			{
				const float Alpha = FMath::Clamp(FVector2D::DotProduct(T - P, Seg) / Len2, 0.f, 1.f);
				const FVector2D Closest = P + Seg * Alpha;
				if (FVector2D::DistSquared(Closest, T) <= ClickAcceptanceRadius * ClickAcceptanceRadius)
				{
					bReached = true;
				}
			}
		}
		if (!bReached) { break; }
		if (ClickPathIndex >= ClickPathPoints.Num() - 1)
		{
			// chegou ao destino final: para no ponto e volta a Idle
			CancelClickMove(true);
			return;
		}
		++ClickPathIndex;
		Target = ClickPathPoints[ClickPathIndex];
	}
	ClickPrevLocation = Loc;
	bHasClickPrev = true;
	FVector Dir = Target - Loc;
	Dir.Z = 0.f;
	if (Dir.SizeSquared() > 1.f)
	{
		const FVector BaseDir = Dir.GetSafeNormal();
		// U13: desvia de obstaculos (steering lateral + deteccao de travamento + repath NavMesh) e continua ate o destino.
		const FVector SteerDir = ComputeClickSteerDirection(BaseDir, DeltaSeconds);
		AddMovementInput(SteerDir, 1.f);
	}
}

// ---------------------------------------------------------------- Animacao (single-node, solucao equivalente ao AnimBP)
void AAoaCharacter::PlayClip(UAnimSequence* Clip, bool bLoop)
{
	if (!CharacterMesh || !Clip) { return; }
	CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	CharacterMesh->SetRelativeLocation(MeshBaseOffset + FVector(0.f, 0.f, CurrentWingHoverZ));
	CharacterMesh->PlayAnimation(Clip, bLoop);
	// U09.3: SingleNode aplica CombinedPlayRate = PlayRate * Sequence->RateScale. Manter PlayRate=1.0 para
	// usar o RateScale original do asset (duracao Xulek exata); SetPlayRate(RateScale) causava lentidao extrema.
	CharacterMesh->SetPlayRate(1.0f); // U09.3: SingleNode ja multiplica PlayRate * Sequence->RateScale; nao aplicar RateScale de novo
	CurrentClipName = Clip->GetName();
	// UE-CP-104: mantem as animacoes originais da armadura Dragon sincronizadas com o estado do jogador
	if (bDragonAnyEquipped) { SyncDragonAnimation(Clip, bLoop); }
}

void AAoaCharacter::PlayAnimState(EAoaAnimState NewState, bool bTemporary, float Duration)
{
	AnimState = NewState;
	bTempAnimActive = bTemporary;
	UAnimSequence* Clip = nullptr;
	bool bLoop = true;
	switch (NewState)
	{
	case EAoaAnimState::Idle:
		bUsingWingFlyClip = bWingHoverMode || bFlying;
		Clip = GetLocomotionClipFor(true);
		bLoop = true;
		break;
	case EAoaAnimState::Move:
		bUsingWalkClip = (bWalkMode || IsInSafeZone()) && !bWingHoverMode && !bFlying;
		bUsingWingFlyClip = bWingHoverMode || bFlying;
		Clip = GetLocomotionClipFor(false);
		bLoop = true;
		break;
	case EAoaAnimState::Attack: Clip = AnimAttack; bLoop = false; break;
	case EAoaAnimState::Skill: Clip = AnimSkill; bLoop = false; break;
	case EAoaAnimState::Hit: Clip = AnimHit; bLoop = false; break;
	case EAoaAnimState::Death: Clip = AnimDeath; bLoop = false; break;
	default: break;
	}
	if (bTemporary)
	{
		const float ClipLen = Clip ? GetClipDuration(Clip) : 0.3f;
		const float UseDuration = Duration > 0.f ? Duration : FMath::Max(0.25f, ClipLen);
		TempAnimEndTime = GetNowSeconds() + UseDuration;
	}
	PlayClip(Clip, bLoop);
}

int32 AAoaCharacter::GetLoadedClipCount() const
{
	int32 Count = 0;
	for (UAnimSequence* C : {AnimIdle, AnimWalk, AnimAttack, AnimSkill, AnimHit, AnimDeath, AnimRun, AnimAttack2, AnimAttack3, AnimAttack4,
		AnimSkill2, AnimTwoHandIdle, AnimTwoHandWalk, AnimTwoHandRun, AnimTwoHandAttack, AnimTwoHandSkill, AnimTwoHandAttack2, AnimTwoHandAttack3})
	{
		if (C) { ++Count; }
	}
	return Count;
}

void AAoaCharacter::DevSetWalkMode(bool bWalk)
{
	bWalkMode = bWalk;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->MaxWalkSpeed = bWalk ? WalkSpeed * 0.5f : WalkSpeed;
	}
	if (AnimState == EAoaAnimState::Move)
	{
		PlayAnimState(EAoaAnimState::Move);
	}
}

void AAoaCharacter::DevPlayDeath()
{
	PlayAnimState(EAoaAnimState::Death, false);
}

// ---------------------------------------------------------------- Progressao / morte / respawn (U09)
void AAoaCharacter::ApplyLevelBaseAttributes(bool bRefillVitals)
{
	if (!Attributes) { return; }
	// P-UE-45 (CP-045): no Mundo Aberto (modo AoA 400) os atributos-base seguem a curva por faixa F1..F10;
	// no modo legado (<=50 / mapas antigos) permanece exatamente a formula linear original.
	if (Progression && Progression->bUseAoA400)
	{
		const int32 L = CharacterLevel;
		Attributes->SetDefaultBaseAttributes(
			UAoaBalanceLibrary::PlayerMaxHPForLevel(L),
			UAoaBalanceLibrary::PlayerMaxManaForLevel(L),
			UAoaBalanceLibrary::PlayerAttackForLevel(L),
			UAoaBalanceLibrary::PlayerDefenseForLevel(L), bRefillVitals);
	}
	else
	{
		const int32 BonusHP = Progression ? Progression->GetBonusMaxHP() : 0;
		const int32 BonusMana = Progression ? Progression->GetBonusMaxMana() : 0;
		const int32 BonusAtk = Progression ? Progression->GetBonusAttack() : 0;
		const int32 BonusDef = Progression ? Progression->GetBonusDefense() : 0;
		Attributes->SetDefaultBaseAttributes(BaseMaxHP + BonusHP, BaseMaxMana + BonusMana, BaseAttack + BonusAtk, BaseDefense + BonusDef, bRefillVitals);
	}
	Attributes->SetEquipmentMods(Equipment ? Equipment->GetTotalModifiers() : FAoaAttrMods());
	RefreshMasterAttributes();
}

void AAoaCharacter::RefreshMasterAttributes()
{
	if (!Attributes) { return; }
	if (UWorld* W = GetWorld())
	{
		if (UAoaMasterSkillSubsystem* Mt = W->GetSubsystem<UAoaMasterSkillSubsystem>())
		{
			Mt->ApplyAttributeEffects(this);
		}
	}
}

int32 AAoaCharacter::GetLevelPointBudget() const
{
	const FString Code = GetCharacterClassCode();
	int32 PerLevel = (Code == TEXT("MG") || Code == TEXT("DL") || Code == TEXT("RF")) ? 7 : 5;
	if (GetWorld())
	{
		if (const auto* Config = GetWorld()->GetSubsystem<UAoaGameDataSubsystem>())
		{
			const FString Value = Config->GetServerConfigValue(TEXT("game_server.common"), TEXT("GameServerInfo"),
				Code + TEXT("LevelUpPoint"), FString::FromInt(PerLevel));
			if (Value.IsNumeric()) { PerLevel = FMath::Clamp(FCString::Atoi(*Value), 0, 100); }
		}
	}
	return (FMath::Clamp(CharacterLevel, 1, 1000) - 1) * PerLevel;
}

int32 AAoaCharacter::GetAvailableLevelPoints() const
{
	if (!Attributes) { return 0; }
	const auto& P = Attributes->GetAssignedPoints();
	return FMath::Max(0, GetLevelPointBudget() - P.Strength - P.Dexterity - P.Vitality - P.Energy - P.Leadership);
}

bool AAoaCharacter::RestoreAssignedPoints(const FAoaPrimaryAttrs& P)
{
	if (!Attributes || P.Strength < 0 || P.Dexterity < 0 || P.Vitality < 0 || P.Energy < 0 || P.Leadership < 0 ||
		(P.Leadership > 0 && GetCharacterClassCode() != TEXT("DL")) ||
		static_cast<int64>(P.Strength) + P.Dexterity + P.Vitality + P.Energy + P.Leadership > GetLevelPointBudget())
	{
		return false;
	}
	Attributes->SetAssignedPoints(P);
	return true;
}

bool AAoaCharacter::SpendLevelPoint(int32 Stat)
{
	if (!Attributes || GetAvailableLevelPoints() <= 0) { return false; }
	auto P = Attributes->GetAssignedPoints();
	switch (Stat)
	{
		case 0: ++P.Strength; break;
		case 1: ++P.Dexterity; break;
		case 2: ++P.Vitality; break;
		case 3: ++P.Energy; break;
		case 4: ++P.Leadership; break;
		default: return false;
	}
	return RestoreAssignedPoints(P);
}

FAoaPrimaryAttrs AAoaCharacter::GetEffectivePrimaryStats() const
{
	return Attributes ? Attributes->GetEffectivePrimary() : FAoaPrimaryAttrs();
}

FString AAoaCharacter::GetPrimaryStatsText() const
{
	const FAoaPrimaryAttrs P = GetEffectivePrimaryStats();
	const FAoaAttrSet E = Attributes ? Attributes->GetEffectiveAttributes() : FAoaAttrSet();
	const FAoaPrimaryAttrs B = Attributes ? Attributes->GetBasePrimary() : FAoaPrimaryAttrs();
	const FAoaPrimaryAttrs M = Attributes ? Attributes->GetMasterPrimary() : FAoaPrimaryAttrs();
	return FString::Printf(TEXT("str=%d(%d+%d) dex=%d(%d+%d) vit=%d(%d+%d) ene=%d(%d+%d) lead=%d(%d+%d) | atk=%d def=%d maxhp=%d maxmana=%d"),
		P.Strength, B.Strength, M.Strength, P.Dexterity, B.Dexterity, M.Dexterity, P.Vitality, B.Vitality, M.Vitality,
		P.Energy, B.Energy, M.Energy, P.Leadership, B.Leadership, M.Leadership, E.Attack, E.Defense, E.MaxHP, E.MaxMana);
}

void AAoaCharacter::GrantXP(int32 Amount)
{
	if (Amount <= 0 || !Progression) { return; }
	Notify(FString::Printf(TEXT("XP +%d"), Amount), 2.0f);
	Progression->AddXP(Amount);
	if (Social) { Social->RefreshPlayerRanking(Social->GetPlayerName(), CharacterLevel, Progression->GetCurrentXP()); }
}

void AAoaCharacter::HandleLevelUp(int32 NewLevel)
{
	CharacterLevel = NewLevel;
	if (Equipment) { Equipment->SetOwnerLevel(NewLevel); }
	if (Social) { Social->RefreshPlayerRanking(Social->GetPlayerName(), NewLevel, Progression ? Progression->GetCurrentXP() : 0); }
	// Sobe atributos base e restaura HP/MP aos novos maximos (feedback e recompensa de nivel).
	ApplyLevelBaseAttributes(true);
	SpawnLevelUpVisual();
	UpdatePreviewCapture();
	const int32 NewMaxHP = Attributes ? Attributes->GetMaxHP() : BaseMaxHP;
	Notify(FString::Printf(TEXT("SUBIU DE NIVEL! Nivel %d  (HP max %d  ATQ %d  DEF %d)"),
		NewLevel, NewMaxHP, Attributes ? Attributes->GetEffectiveAttack() : BaseAttack, Attributes ? Attributes->GetEffectiveDefense() : BaseDefense), 4.5f);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AAoaHud* Hud = Cast<AAoaHud>(PC->GetHUD()))
		{
			Hud->SetLevelUpMessage(NewLevel);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09]: LEVEL UP -> nivel %d (HP %d, ATQ %d, DEF %d, XP proximo %d)"),
		NewLevel, NewMaxHP, Attributes ? Attributes->GetEffectiveAttack() : 0, Attributes ? Attributes->GetEffectiveDefense() : 0, Progression ? Progression->GetXPToNext() : 0);
}

void AAoaCharacter::SpawnLevelUpVisual()
{
	if (!LevelUpLight)
	{
		LevelUpLight = NewObject<UPointLightComponent>(this, TEXT("AoaLevelUpLight"));
		LevelUpLight->SetMobility(EComponentMobility::Movable);
		LevelUpLight->SetupAttachment(RootComponent);
		LevelUpLight->SetRelativeLocation(FVector(0.f, 0.f, 110.f));
		LevelUpLight->SetAttenuationRadius(560.f);
		LevelUpLight->SetLightColor(FLinearColor(1.f, 0.82f, 0.35f));
		LevelUpLight->SetCastShadows(false);
		LevelUpLight->RegisterComponent();
	}
	LevelUpLightIntensity = 6000.f;
	LevelUpLight->SetIntensity(LevelUpLightIntensity);
	LevelUpLightEndTime = (GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0) + 1.6;
}

void AAoaCharacter::HandlePlayerDamaged(int32 Delta, int32 NewHP)
{
	if (Delta <= 0) { return; }
	LastDamageReceived = Delta;
	TotalDamageReceived += Delta;
	LastDamageTime = GetNowSeconds();
	LastCombatTime = LastDamageTime;
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09]: jogador recebeu dano -%d (HP %d)"), Delta, NewHP);
	// UE-CP-121: numero de dano vermelho sobre o jogador + animacao original PlayerShock (Hit) ao levar dano
	SpawnFloatingText(GetActorLocation() + FVector(0.f, 0.f, 200.f), FString::Printf(TEXT("%d"), Delta), FLinearColor(1.f, 0.24f, 0.20f, 1.f), 0.9, Delta >= FMath::Max(1, (Attributes ? Attributes->GetMaxHP() / 4 : 25)));
	if (!bPlayerDead && AnimState != EAoaAnimState::Death && AnimState != EAoaAnimState::Skill)
	{
		PlayAnimState(EAoaAnimState::Hit, true, 0.f);
	}
}

void AAoaCharacter::HandlePlayerDeath(UAoaAttributeComponent* Victim)
{
	if (bPlayerDead) { return; }
	bPlayerDead = true;
	CurrentTarget = nullptr;
	++DeathCount;
	CancelClickMove(true);
	const double Now = GetNowSeconds();
	RespawnAtTime = Now + FMath::Max(0.1f, PlayerRespawnSeconds);
	bTempAnimActive = false;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
	}
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { CloseEventInstancePanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	PlayAnimState(EAoaAnimState::Death, false);
	Notify(FString::Printf(TEXT("Voce foi derrotado! Renascendo na area segura em %.1fs"), PlayerRespawnSeconds), PlayerRespawnSeconds + 0.5f);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09]: jogador MORTO (death #%d) - respawn em %.1fs"), DeathCount, PlayerRespawnSeconds);
}

double AAoaCharacter::GetRespawnRemaining() const
{
	if (!bPlayerDead) { return 0.0; }
	return FMath::Max(0.0, RespawnAtTime - GetNowSeconds());
}

void AAoaCharacter::SetRespawnPoint(FVector Point)
{
	RespawnPoint = Point;
	bRespawnPointSet = true;
}

void AAoaCharacter::RespawnPlayer()
{
	if (Attributes) { Attributes->ReviveFull(); }
	bPlayerDead = false;
	RespawnAtTime = -1.0;
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->StopMovementImmediately();
	}
	SetActorLocation(RespawnPoint, false, nullptr, ETeleportType::TeleportPhysics);
	bTempAnimActive = false;
	PlayAnimState(EAoaAnimState::Idle);
	LastDamageReceived = 0;
	UpdatePreviewCapture();
	Notify(TEXT("Renascido na area segura"), 2.5f);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U09]: jogador renasceu em (%.0f, %.0f, %.0f) HP %d/%d"),
		RespawnPoint.X, RespawnPoint.Y, RespawnPoint.Z, Attributes ? Attributes->GetCurrentHP() : 0, Attributes ? Attributes->GetMaxHP() : 0);
}

AAoaEnemyActor* AAoaCharacter::GetCurrentTarget() const
{
	return IsValid(CurrentTarget) ? CurrentTarget.Get() : nullptr;
}

FString AAoaCharacter::GetCurrentTargetName() const
{
	const AAoaEnemyActor* T = GetCurrentTarget();
	if (!T) { return TEXT("(sem alvo)"); }
	return FString::Printf(TEXT("%s (Nv %d)"), *T->GetEnemyDisplayName(), T->GetEffectiveLevel());
}

int32 AAoaCharacter::GetCurrentTargetHP() const
{
	const AAoaEnemyActor* T = GetCurrentTarget();
	return (T && T->GetAttributes()) ? T->GetAttributes()->GetCurrentHP() : 0;
}

int32 AAoaCharacter::GetCurrentTargetMaxHP() const
{
	const AAoaEnemyActor* T = GetCurrentTarget();
	return (T && T->GetAttributes()) ? T->GetAttributes()->GetMaxHP() : 0;
}

bool AAoaCharacter::IsInCombat() const
{
	if (bPlayerDead) { return false; }
	const double Now = GetNowSeconds();
	if ((Now - LastCombatTime) <= 6.0) { return true; }
	const AAoaEnemyActor* T = GetCurrentTarget();
	return T && T->IsAggroActive();
}

void AAoaCharacter::GrantWorldStarterKit()
{
	// Mapa-mundo U09: o jogador comeca na area segura com moeda para comprar a primeira arma.
	Wallet->GrantInitial(400);
	FGuid Id;
	Inventory->TryAdd(TEXT("aoa.frasco.resina"), 1, -1, -1, Id);
	if (!bRespawnPointSet) { SetRespawnPoint(GetActorLocation()); }
	Notify(TEXT("Bem-vindo a Age of Aether! Compre uma arma no ferreiro e explore a estrada ao norte."), 5.0f);
}

void AAoaCharacter::DevResetAnim()
{
	bTempAnimActive = false;
	PlayAnimState(EAoaAnimState::Idle);
}

void AAoaCharacter::DevUnequipSlot(EAoaEquipmentSlot Slot)
{
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, Slot);
	Notify(R.bSuccess ? FString::Printf(TEXT("Desequipado slot %d"), (int32)Slot) : FString::Printf(TEXT("Falha ao desequipar: %s"), *R.Detail));
}

// ---------------------------------------------------------------- Equipamento / aparencia / preview
void AAoaCharacter::HandleEquipmentChanged()
{
	Attributes->SetEquipmentMods(Equipment->GetTotalModifiers());
	RefreshMasterAttributes();
	RefreshEquipmentVisuals();
	if (InventoryWidget) { InventoryWidget->RefreshFromModel(); }
	if (!bSuppressEquipmentSync) { SyncEquipmentToServer(); }
}

void AAoaCharacter::SyncEquipmentToServer()
{
	if (bSuppressEquipmentSync || !Equipment) { return; }
	UWorld* W = GetWorld();
	UAoaGameClientSubsystem* Client = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!Client || !Client->IsConnected() || Client->GetSessionState() < 2) { return; }
	TArray<uint8> Rows;
	Rows.Init(0xFF, 12 * 16);
	// Original MU equipment rows: 0 weapon, 1 shield, 2 helm, 3 armor, 4 pants, 5 gloves, 6 boots, 7 wings.
	static const EAoaEquipmentSlot RowSlots[8] = {
		EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield, EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor,
		EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots, EAoaEquipmentSlot::Wings };
	for (int32 Row = 0; Row < 8; ++Row)
	{
		FAoaEquippedEntry E;
		if (!Equipment->GetEquipped(RowSlots[Row], E)) { continue; }
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(E.DefinitionId);
		if (!Def || Def->MuItemId < 0 || Def->MuItemId > 65535) { continue; }
		AoaItemRow::Encode(Rows.GetData() + Row * 16, Def->MuItemId, 1, E.Enhancement);
	}
	if (Client->RequestSyncEquipment(Rows))
	{
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: loadout local sincronizado com o GameServer (12 linhas de equipamento)."));
	}
}

void AAoaCharacter::UpdateWeaponPose(bool bTown)
{
	// ModularPH_02 pieces share PlayerHero_Skeleton, so weapons/shields stay on the native PlayerHero bones
	// (knife_gdf / hand_bofdgne01 / Bone05) of the hidden CharacterMesh leader exactly as the legacy flow.
	if (!CharacterMesh) { return; }
	auto Place = [this, bTown](UStaticMeshComponent* Item, const TCHAR* Hand, bool bShield)
	{
		if (!Item) { return; }
		const FName Socket(bTown ? TEXT("Bone05") : Hand);
		Item->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, Socket);
		if (bTown)
		{
			Item->SetRelativeLocationAndRotation(bShield ? FVector(-7,0,2) : FVector(-11,-6,0),
				bShield ? FRotator(0,90,0) : FRotator(-32,90,0));
		}
		else { Item->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator); }
	};
	Place(SwordVisual, TEXT("knife_gdf"), false);
	Place(ShieldVisual, TEXT("hand_bofdgne01"), true);
}

void AAoaCharacter::RefreshEquipmentVisuals()
{
	// Pecas base (set 01) e de equipamento (set 102) como SkeletalMeshes separados que seguem o
	// esqueleto/animacao do CharacterMesh via LeaderPose (equivalente UE ao attachment rigido do Xulek).
	auto EnsurePiece = [this](USkeletalMeshComponent*& Comp, const TCHAR* Name, const TCHAR* MeshPath, bool bVisible, USkeletalMesh* Custom = nullptr)
	{
		if (!Comp)
		{
			Comp = NewObject<USkeletalMeshComponent>(this, Name);
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->RegisterComponent();
			Comp->AttachToComponent(CharacterMesh, FAttachmentTransformRules::KeepRelativeTransform);
			Comp->SetRelativeLocation(FVector::ZeroVector);
			Comp->SetRelativeRotation(FRotator::ZeroRotator);
			Comp->SetRelativeScale3D(FVector(1.f));
		}
		USkeletalMesh* Desired = Custom ? Custom : LoadObject<USkeletalMesh>(nullptr, MeshPath);
		if (Desired && Comp->GetSkeletalMeshAsset() != Desired)
		{
			Comp->SetLeaderPoseComponent(nullptr);
			Comp->EmptyOverrideMaterials();
			Comp->SetSkeletalMeshAsset(Desired);
			Comp->SetLeaderPoseComponent(CharacterMesh, true);
		}
		Comp->SetVisibility(bVisible && Desired, false);
	};
	const bool bHelm = Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Helm);
	const bool bArmor = Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Armor);
	const bool bPants = Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Pants);
	const bool bGloves = Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Gloves);
	const bool bBoots = Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Boots);
	const bool bWings = Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Wings);
	// UE-CP-104: armadura modular Dragon (5 itens aoa.dragon.*) usa meshes/anims proprias no esqueleto Dragon.
	auto IsDragonSlot = [this](EAoaEquipmentSlot Slot) -> bool
	{
		if (!Equipment) { return false; }
		FAoaEquippedEntry Eq;
		if (!Equipment->GetEquipped(Slot, Eq)) { return false; }
		return Eq.DefinitionId.ToString().StartsWith(TEXT("aoa.dragon."));
	};
	const bool bDragonHelm = IsDragonSlot(EAoaEquipmentSlot::Helm);
	const bool bDragonArmor = IsDragonSlot(EAoaEquipmentSlot::Armor);
	const bool bDragonGloves = IsDragonSlot(EAoaEquipmentSlot::Gloves);
	const bool bDragonPants = IsDragonSlot(EAoaEquipmentSlot::Pants);
	const bool bDragonBoots = IsDragonSlot(EAoaEquipmentSlot::Boots);
	// CharacterMesh exibe o torso base (set 01); oculto quando o peitoral 102 ou o peitoral Dragon esta equipado.
	USkeletalMesh* Torso = AoaVisualCatalog::Part(CharacterClassIndex, TEXT("Armor"), CharacterMesh);
	if (CharacterMesh)
	{
		CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		CharacterMesh->SetVisibility(!Torso && !bArmor && !bDragonArmor, false);
	}
	if (Torso) { EnsurePiece(ClassTorsoVisual, TEXT("AoaClassTorso"), TEXT(""), !bArmor && !bDragonArmor, Torso); }
	else if (ClassTorsoVisual) { ClassTorsoVisual->SetVisibility(false); }
	EnsurePiece(BaseHelmVisual, TEXT("AoaBaseHelm"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_BaseHelm.PlayerHero_BaseHelm"), !(bHelm || bDragonHelm), AoaVisualCatalog::Part(CharacterClassIndex, TEXT("Helm"), CharacterMesh));
	EnsurePiece(BaseGloveVisual, TEXT("AoaBaseGlove"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_BaseGlove.PlayerHero_BaseGlove"), !(bGloves || bDragonGloves), AoaVisualCatalog::Part(CharacterClassIndex, TEXT("Glove"), CharacterMesh));
	EnsurePiece(BasePantVisual, TEXT("AoaBasePant"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_BasePant.PlayerHero_BasePant"), !(bPants || bDragonPants), AoaVisualCatalog::Part(CharacterClassIndex, TEXT("Pant"), CharacterMesh));
	EnsurePiece(BaseBootVisual, TEXT("AoaBaseBoot"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_BaseBoot.PlayerHero_BaseBoot"), !(bBoots || bDragonBoots), AoaVisualCatalog::Part(CharacterClassIndex, TEXT("Boot"), CharacterMesh));
	EnsurePiece(EquipHelmVisual, TEXT("AoaEquipHelm"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipHelm.PlayerHero_EquipHelm"), bHelm && !bDragonHelm);
	EnsurePiece(EquipArmorVisual, TEXT("AoaEquipArmor"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipArmor.PlayerHero_EquipArmor"), bArmor && !bDragonArmor);
	EnsurePiece(EquipGloveVisual, TEXT("AoaEquipGlove"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipGlove.PlayerHero_EquipGlove"), bGloves && !bDragonGloves);
	EnsurePiece(EquipPantVisual, TEXT("AoaEquipPant"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipPant.PlayerHero_EquipPant"), bPants && !bDragonPants);
	EnsurePiece(EquipBootVisual, TEXT("AoaEquipBoot"), TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipBoot.PlayerHero_EquipBoot"), bBoots && !bDragonBoots);

	// Arma/escudo: StaticMeshes reais ligados aos ossos de mao do esqueleto player.bmd
	// (Xulek PlayerObject: knife_gdf=33 = mao direita / hand_bofdgne01=42 = mao esquerda; link identidade).
	auto ApplyWeapon = [this](UStaticMeshComponent*& Comp, EAoaEquipmentSlot Slot, const TCHAR* Name, const TCHAR* MeshPath, const TCHAR* BoneName)
	{
		if (Equipment && Equipment->HasEquipped(Slot))
		{
			if (!Comp)
			{
				Comp = NewObject<UStaticMeshComponent>(this, Name);
				Comp->SetMobility(EComponentMobility::Movable);
				Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Comp->RegisterComponent();
				Comp->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, BoneName);
				Comp->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
				Comp->SetRelativeScale3D(FVector(1.f));
			}
			// U11: usa a malha original do item equipado (AppearanceAsset); fallback = malha padrao do slot.
			const TCHAR* UsePath = MeshPath;
			if (Equipment)
			{
				FAoaEquippedEntry EqEntry;
				if (Equipment->GetEquipped(Slot, EqEntry))
				{
					if (const FAoaItemDefinition* EqDef = FAoaItemRegistry::Find(EqEntry.DefinitionId))
					{
						if (!EqDef->AppearanceAsset.IsEmpty()) { UsePath = *EqDef->AppearanceAsset; }
					}
				}
			}
			if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, UsePath)) { Comp->SetStaticMesh(Mesh); }
			Comp->SetVisibility(true);
		}
		else if (Comp)
		{
			// remocao sem mesh orfa: componente destruido ao desequipar
			Comp->DestroyComponent();
			Comp = nullptr;
		}
	};
	ApplyWeapon(SwordVisual, EAoaEquipmentSlot::Weapon, TEXT("AoaSwordVisual"),
		TEXT("/Game/AgeOfAether/Equipment/Sword01/Sword01.Sword01"), TEXT("knife_gdf"));
	ApplyWeapon(ShieldVisual, EAoaEquipmentSlot::Shield, TEXT("AoaShieldVisual"),
		TEXT("/Game/AgeOfAether/Equipment/Shield01/Shield01.Shield01"), TEXT("hand_bofdgne01"));

	const bool bDragonWings = IsDragonSlot(EAoaEquipmentSlot::Wings);
	UpdateWeaponPose(IsInSafeZone());
	FAoaEquippedEntry Entry;
	const FName DesiredWing = bWings && !bDragonWings && Equipment->GetEquipped(EAoaEquipmentSlot::Wings, Entry) ? Entry.DefinitionId : NAME_None;
	if (DesiredWing != MountedWingId || (!DesiredWing.IsNone() && !WingVisual && !StaticWingVisual))
	{
		if (WingVisual) { WingVisual->DestroyComponent(); WingVisual = nullptr; }
		if (StaticWingVisual) { StaticWingVisual->DestroyComponent(); StaticWingVisual = nullptr; }
		MountedWingId = DesiredWing;
		if (!DesiredWing.IsNone())
		{
			const auto Mounted = AoaVisualCatalog::AttachWings(this, CharacterMesh, DesiredWing);
			WingVisual = Mounted.Rig;
			StaticWingVisual = Mounted.Static;
		}
	}

	// UE-CP-119: Asas de Dragao (SK_Asas_Dragon + 8 animacoes proprias; mesmo espaco da armadura Dragon)
	if (bDragonWings)
	{
		if (!DragonWingsVisual)
		{
			DragonWingsVisual = NewObject<USkeletalMeshComponent>(this, TEXT("AoaDragonWingsVisual"));
			DragonWingsVisual->SetMobility(EComponentMobility::Movable);
			DragonWingsVisual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			DragonWingsVisual->RegisterComponent();
			DragonWingsVisual->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			if (USkeletalMesh* WM = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/AgeOfAether/Characters/DragonWings/SK_Asas_Dragon.SK_Asas_Dragon"))) { DragonWingsVisual->SetSkeletalMeshAsset(WM); }
			DragonWingsVisual->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			DragonWingsVisual->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			DragonWingsVisual->bEnableUpdateRateOptimizations = false;
			bDragonWingsWasEquipped = false;
		}
		const FVector WingsBaseLoc(MeshBaseOffset.X, 0.f, MeshBaseOffset.Z);
		DragonWingsVisual->SetRelativeLocation(WingsBaseLoc + DragonWingsOffset);
		DragonWingsVisual->SetRelativeRotation(FRotator(DragonWingsPitch, -90.f + DragonWingsYaw, DragonWingsRoll));
		DragonWingsVisual->SetRelativeScale3D(FVector(DragonWingsScale));
		DragonWingsVisual->SetVisibility(true, true);
		EnsureDragonWingsLoaded();
		bDragonWingsEquipped = true;
		if (!bDragonWingsWasEquipped)
		{
			bDragonWingsWasEquipped = true;
			PlayDragonWingsClip(0, false); // Abrir -> Vigilia
		}
	}
	else
	{
		if (DragonWingsVisual) { DragonWingsVisual->DestroyComponent(); DragonWingsVisual = nullptr; }
		DragonWingsAnims.Reset(); DragonWingsCurrentAnim = nullptr; DragonWingsCurrentClip.Empty();
		bDragonWingsEquipped = false; bDragonWingsWasEquipped = false;
	}
	// ---- UE-CP-104/106: armadura modular Dragon (5 pecas no esqueleto SK_Dragon_Skeleton)
	// SOMENTE o Idle AN_Vigilia vem do pacote Dragon; o resto usa os clipes ORIGINAIS do jogo retargetados.
	const bool bHadDragonAny = bDragonAnyEquipped;
	const bool bDragonAny = bDragonHelm || bDragonArmor || bDragonGloves || bDragonPants || bDragonBoots;
	bDragonPiecesEquipped[0] = bDragonHelm; bDragonPiecesEquipped[1] = bDragonArmor; bDragonPiecesEquipped[2] = bDragonGloves;
	bDragonPiecesEquipped[3] = bDragonPants; bDragonPiecesEquipped[4] = bDragonBoots;
	if (bDragonAny)
	{
		const TCHAR* DragonMeshPaths[5] = {
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Helm.SK_Dragon_Helm"),
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Armor.SK_Dragon_Armor"),
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Gloves.SK_Dragon_Gloves"),
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Pants.SK_Dragon_Pants"),
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Boots.SK_Dragon_Boots") };
		static const TCHAR* DragonMeshNames[5] = { TEXT("AoaDragonHelm"), TEXT("AoaDragonArmor"), TEXT("AoaDragonGloves"), TEXT("AoaDragonPants"), TEXT("AoaDragonBoots") };
		// O LEIA-ME da armadura: origem no chao, ~100 cm ate os chifres; escala 1.9 alinha com PlayerHero (~193 cm).
		const FVector DragonRelLoc(MeshBaseOffset.X, 0.f, MeshBaseOffset.Z);
		const FRotator DragonRelRot(0.f, -90.f, 0.f);
		const float DragonScale = 1.9f;
		const bool bFirstCreation = DragonArmorVisuals.Num() < 5;
		if (bFirstCreation) { DragonArmorVisuals.SetNum(5); }
		for (int32 i = 0; i < 5; ++i)
		{
			TObjectPtr<USkeletalMeshComponent>& SlotRef = DragonArmorVisuals[i];
			if (!SlotRef)
			{
				USkeletalMeshComponent* NewComp = NewObject<USkeletalMeshComponent>(this, DragonMeshNames[i]);
				NewComp->SetMobility(EComponentMobility::Movable);
				NewComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				NewComp->RegisterComponent();
				NewComp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
				if (USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, DragonMeshPaths[i])) { NewComp->SetSkeletalMeshAsset(M); }
				NewComp->SetRelativeLocation(DragonRelLoc);
				NewComp->SetRelativeRotation(DragonRelRot);
				NewComp->SetRelativeScale3D(FVector(DragonScale));
				if (i == 1)
				{
					// mestre (peitoral): instancia nativa de blend (AN_Vigilia <-> clipes originais retargeted)
					NewComp->SetAnimationMode(EAnimationMode::AnimationBlueprint);
					NewComp->SetAnimInstanceClass(UAoaDragonBlendAnimInstance::StaticClass());
				}
				else
				{
					NewComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				}
				NewComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				NewComp->bEnableUpdateRateOptimizations = false;
				SlotRef = NewComp;
			}
			SlotRef->SetVisibility(bDragonPiecesEquipped[i], true);
		}
		DragonMasterVisual = DragonArmorVisuals[1]; // peitoral e o componente principal (pose driver)
		if (bFirstCreation || !DragonAnimInstance)
		{
			DragonAnimInstance = Cast<UAoaDragonBlendAnimInstance>(DragonMasterVisual ? DragonMasterVisual->GetAnimInstance() : nullptr);
			if (!DragonAnimInstance && DragonMasterVisual)
			{
				DragonMasterVisual->InitAnim(true);
				DragonAnimInstance = Cast<UAoaDragonBlendAnimInstance>(DragonMasterVisual->GetAnimInstance());
			}
		}
		for (int32 i = 0; i < 5; ++i)
		{
			USkeletalMeshComponent* Comp = DragonArmorVisuals[i];
			if (!Comp) { continue; }
			if (i == 1) { Comp->SetLeaderPoseComponent(nullptr); }
			else { Comp->SetLeaderPoseComponent(DragonMasterVisual); }
		}
		// Idle = SOMENTE AN_Vigilia (pacote Dragon)
		if (!DragonIdleAnim)
		{
			DragonIdleAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/AgeOfAether/Characters/DragonArmor/AN_Vigilia.AN_Vigilia"));
		}
		// Todas as demais animacoes = clipes ORIGINAIS do jogo retargetados (PlayerHero_Act01..17) para SK_Dragon_Skeleton.
		if (DragonOriginalAnims.Num() < 18) { DragonOriginalAnims.SetNum(18); }
		static const TCHAR* DragonOrigPaths[18] = {
			nullptr, // 0 = Idle original do PlayerHero (nao usado com Dragon: Idle = AN_Vigilia)
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_WalkOriginal.AN_Dragon_WalkOriginal"), // 1 Walk
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_Attack1Original.AN_Dragon_Attack1Original"), // 2 Attack
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_Skill1Original.AN_Dragon_Skill1Original"), // 3 Skill
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_HitOriginal.AN_Dragon_HitOriginal"), // 4 Hit
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_DeathOriginal.AN_Dragon_DeathOriginal"), // 5 Death
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_RunOriginal.AN_Dragon_RunOriginal"), // 6 Run
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_Attack2Original.AN_Dragon_Attack2Original"), // 7 Attack2
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_Attack3Original.AN_Dragon_Attack3Original"), // 8 Attack3
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_Attack4Original.AN_Dragon_Attack4Original"), // 9 Attack4
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_Skill2Original.AN_Dragon_Skill2Original"), // 10 Skill2
			nullptr, // 11 TwoHandIdle -> AN_Vigilia
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_TwoHandWalkOriginal.AN_Dragon_TwoHandWalkOriginal"), // 12
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_TwoHandRunOriginal.AN_Dragon_TwoHandRunOriginal"), // 13
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_TwoHandAttack1Original.AN_Dragon_TwoHandAttack1Original"), // 14
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_TwoHandSkillOriginal.AN_Dragon_TwoHandSkillOriginal"), // 15
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_TwoHandAttack2Original.AN_Dragon_TwoHandAttack2Original"), // 16
			TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/AN_Dragon_TwoHandAttack3Original.AN_Dragon_TwoHandAttack3Original") }; // 17
		for (int32 i = 1; i < 18; ++i)
		{
			if (DragonOrigPaths[i] && !DragonOriginalAnims[i]) { DragonOriginalAnims[i] = LoadObject<UAnimSequence>(nullptr, DragonOrigPaths[i]); }
		}
		LoadDragonBlendTime();
		if (bFirstCreation || !DragonCurrentAnim) { DragonCurrentAnim = nullptr; DragonCurrentClipName.Empty(); }
		bDragonAnyEquipped = true;
		ApplyDragonDefaultAnimation();
	}
	else
	{
		bDragonAnyEquipped = false;
		for (USkeletalMeshComponent* Comp : DragonArmorVisuals)
		{
			if (Comp) { Comp->DestroyComponent(); }
		}
		DragonArmorVisuals.Reset();
		DragonMasterVisual = nullptr;
		DragonAnimInstance = nullptr;
		DragonCurrentAnim = nullptr;
		DragonCurrentClipName.Empty();
		// UE-CP-106: ao desequipar a Dragon, restaura a animacao ORIGINAL do personagem (Idle original ou estado atual)
		if (bHadDragonAny)
		{
			if (AnimState == EAoaAnimState::Idle) { bTempAnimActive = false; PlayClip(AnimIdle, true); }
			else if (AnimState == EAoaAnimState::Move) { PlayClip(bWalkMode ? (AnimWalk ? AnimWalk : AnimRun) : (AnimRun ? AnimRun : AnimWalk), true); }
		}
	}
	RefreshModularBodyVisuals();
	UpdatePreviewCapture();
}

void AAoaCharacter::DestroyModularVisuals()
{
	for (TObjectPtr<UPoseableMeshComponent>& P : ModularVisuals) { if (IsValid(P)) { P->DestroyComponent(); } }
	ModularVisuals.Reset();
	if (IsValid(ModularPoseDriver)) { ModularPoseDriver->DestroyComponent(); }
	ModularPoseDriver = nullptr;
	ModularIdleAsset = nullptr;
	ModularSetId.Empty();
	ModularIdleName.Empty();
	ModularClassIndex = -1;
	bModularActive = false;
	bModularIdlePlaying = false;
	bOpenHelmActive = false;
}

bool AAoaCharacter::IsModularArmedIdle() const
{
	return Equipment && (Equipment->HasEquipped(EAoaEquipmentSlot::Weapon) || Equipment->HasEquipped(EAoaEquipmentSlot::Shield));
}

bool AAoaCharacter::IsOpenHelmEquipped() const
{
	if (bForceOpenHelmForTest) { return true; }
	if (!Equipment) { return false; }
	FAoaEquippedEntry Eq;
	if (!Equipment->GetEquipped(EAoaEquipmentSlot::Helm, Eq)) { return false; }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Eq.DefinitionId);
	return AoaModularBody::IsOpenHelmItemName(Eq.DefinitionId.ToString(), Def ? Def->DisplayName.ToString() : FString());
}

void AAoaCharacter::AttachModularAccessories()
{
	// Keep the native PlayerHero bone attachments on the single hidden leader (CharacterMesh).
	// The modular pieces use the same skeleton, so knife_gdf/hand_bofdgne01/Bone05 are shared and no
	// second city transform is ever applied. Dragon pieces/wings keep their independent root flow.
	RestoreLegacyAccessories();
}

void AAoaCharacter::RestoreLegacyAccessories()
{
	if (!CharacterMesh) { return; }
	UpdateWeaponPose(IsInSafeZone());
	if (WingVisual) { WingVisual->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("Bone05"))); WingVisual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator); }
	if (StaticWingVisual) { StaticWingVisual->AttachToComponent(CharacterMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("Bone05"))); StaticWingVisual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator); }
}

void AAoaCharacter::SuppressModularHair()
{
	// Open-helm runtime variant: keeps face/head from ModularPH_02 Helm and hides only the native hair chain.
	// PlayerHero_Skeleton hair bones are Bip01-Ponytail1/Bip01-Ponytail11; old names are kept only as harmless fallback.
	static const TCHAR* HairBones[] = { TEXT("Bip01-Ponytail1"), TEXT("Bip01-Ponytail11"), TEXT("bip01-ponytail1"), TEXT("bip01-ponytail11"), TEXT("hair_01"), TEXT("hair_02"), TEXT("hair_03"), TEXT("hair_04") };
	for (UPoseableMeshComponent* P : ModularVisuals)
	{
		if (!P) { continue; }
		for (const TCHAR* H : HairBones)
		{
			const FName Bone(H);
			if (P->GetBoneIndex(Bone) == INDEX_NONE) { continue; }
			FTransform T = P->GetBoneTransformByName(Bone, EBoneSpaces::ComponentSpace);
			T.SetScale3D(FVector(0.001f));
			P->SetBoneTransformByName(Bone, T, EBoneSpaces::ComponentSpace);
		}
	}
}

void AAoaCharacter::RefreshModularBodyVisuals()
{
	const bool bWanted = AoaModularBody::IsModularVisualEnabled();
	if (!bWanted)
	{
		const bool bWasActive = bModularActive;
		DestroyModularVisuals();
		if (bWasActive) { RestoreLegacyAccessories(); }
		return; // legacy visibility computed above remains untouched
	}
	auto HideLegacyBody = [this]()
	{
		if (CharacterMesh)
		{
			CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			CharacterMesh->bEnableUpdateRateOptimizations = false;
			CharacterMesh->SetVisibility(false, false);
		}
		for (USkeletalMeshComponent* C : { BaseHelmVisual, BaseGloveVisual, BasePantVisual, BaseBootVisual }) { if (C) { C->SetVisibility(false, false); } }
		if (ClassTorsoVisual) { ClassTorsoVisual->SetVisibility(false, false); }
	};
	auto CanKeepLastValid = [this]()
	{
		return bModularActive && ModularVisuals.Num() == AoaModularBody::RegionCount && IsValid(ModularVisuals[0]) && ModularClassIndex == CharacterClassIndex;
	};
	auto KeepLastValid = [this, &HideLegacyBody](const FString& Why)
	{
		// Confirmed final form not available yet: keep the last valid set of the same character/family (never an
		// intermediate silhouette, never the legacy body under the modules) until the new resources load.
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: %s; mantendo ultimo conjunto valido %s (class=%d tier=%d)."), *Why, *ModularSetId, CharacterClassIndex, ConfirmedClassTier);
		HideLegacyBody();
		UpdateModularBodyPose();
	};
	FString Reason;
	const FAoaModularBodyEntry* Entry = AoaModularBody::Resolve(CharacterClassIndex, ConfirmedClassTier, nullptr, &Reason);
	if (!Entry)
	{
		if (CanKeepLastValid()) { KeepLastValid(FString::Printf(TEXT("dados de aparencia invalidos (%s)"), *Reason)); return; }
		DestroyModularVisuals();
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: aparencia invalida class=%d tier=%d reason=%s; nenhum corpo de outra familia sera exibido."), CharacterClassIndex, ConfirmedClassTier, *Reason);
		// Invalid class/tier: never keep another family's body visible.
		if (CharacterMesh) { CharacterMesh->SetVisibility(false, false); }
		for (USkeletalMeshComponent* C : { BaseHelmVisual, BaseGloveVisual, BasePantVisual, BaseBootVisual }) { if (C) { C->SetVisibility(false, false); } }
		if (ClassTorsoVisual) { ClassTorsoVisual->SetVisibility(false, false); }
		return;
	}
	USkeleton* NativeSkeleton = LoadObject<USkeleton>(nullptr, *Entry->SkeletonPath, nullptr, LOAD_NoWarn);
	USkeletalMesh* Meshes[AoaModularBody::RegionCount] = { nullptr, nullptr, nullptr, nullptr, nullptr };
	bool bAllLoaded = NativeSkeleton != nullptr && !AoaModularBody::IsResourceSimulatedMissing(Entry->SetId);
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
	{
		Meshes[R] = LoadObject<USkeletalMesh>(nullptr, *Entry->RegionPaths[R], nullptr, LOAD_NoWarn);
		if (!Meshes[R] || Meshes[R]->GetSkeleton() != NativeSkeleton) { bAllLoaded = false; Meshes[R] = nullptr; }
	}
	UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, *Entry->IdlePath, nullptr, LOAD_NoWarn);
	if (Idle && (!AoaModularBody::IsIdleAllowedFor(CharacterClassIndex, ConfirmedClassTier, Idle->GetName()) || Idle->GetSkeleton() != NativeSkeleton)) { Idle = nullptr; }
	if (!bAllLoaded || !Idle)
	{
		if (CanKeepLastValid()) { KeepLastValid(FString::Printf(TEXT("recursos ausentes/fora da tabela para %s"), *Entry->SetId)); return; }
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: recursos ausentes/fora da tabela para %s (class=%d tier=%d); mantendo base legada."), *Entry->SetId, CharacterClassIndex, ConfirmedClassTier);
		DestroyModularVisuals();
		return;
	}
	const bool bSameSet = bModularActive && ModularSetId == Entry->SetId && ModularVisuals.Num() == AoaModularBody::RegionCount && IsValid(ModularVisuals[0]);
	if (!bSameSet)
	{
		DestroyModularVisuals();
		bModularActive = true;
		ModularSetId = Entry->SetId;
		ModularIdleName = Entry->IdleClipName;
		ModularClassIndex = CharacterClassIndex;
		ModularIdleAsset = Idle;
		// Single PlayerHero pose evaluation: CharacterMesh (hidden leader) drives all 5 poseable regional followers.
		static const TCHAR* CompNames[AoaModularBody::RegionCount] = { TEXT("AoaModularHelm"), TEXT("AoaModularArmor"), TEXT("AoaModularGloves"), TEXT("AoaModularPants"), TEXT("AoaModularBoots") };
		ModularVisuals.SetNum(AoaModularBody::RegionCount);
		for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
		{
			UPoseableMeshComponent* Comp = NewObject<UPoseableMeshComponent>(this, CompNames[R]);
			Comp->SetMobility(EComponentMobility::Movable);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetGenerateOverlapEvents(false);
			Comp->SetCanEverAffectNavigation(false);
			Comp->RegisterComponent();
			Comp->AttachToComponent(RootComponent, FAttachmentTransformRules::KeepRelativeTransform);
			Comp->SetRelativeLocation(MeshBaseOffset);
			Comp->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
			Comp->SetRelativeScale3D(FVector(1.f));
			Comp->SetSkinnedAssetAndUpdate(Meshes[R], true);
			Comp->SetCastShadow(true);
			ModularVisuals[R] = Comp;
		}
		bModularIdlePlaying = false;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Modular]: corpo %s (class=%d tier=%d) aplicado idle=%s pecas=5 skeleton=PlayerHero_Skeleton"), *Entry->SetId, CharacterClassIndex, ConfirmedClassTier, *Entry->IdleClipName);
	}
	// Legacy body is never drawn under the 5 modular pieces; it remains ticking as the single pose driver and
	// native-skeleton anchor for weapons, shield, wings, Set 102 and Dragon.
	if (CharacterMesh)
	{
		CharacterMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		CharacterMesh->bEnableUpdateRateOptimizations = false;
		CharacterMesh->SetVisibility(false, false);
	}
	for (USkeletalMeshComponent* C : { BaseHelmVisual, BaseGloveVisual, BasePantVisual, BaseBootVisual }) { if (C) { C->SetVisibility(false, false); } }
	if (ClassTorsoVisual) { ClassTorsoVisual->SetVisibility(false, false); }
	// Per-region: compatible item appearance overrides ONLY its region; otherwise the resolved base piece shows.
	// Open-face helmets keep the modular Helm (face/head) visible and only suppress hair strands (runtime variant).
	bOpenHelmActive = IsOpenHelmEquipped();
	USkeletalMeshComponent* EquipComps[AoaModularBody::RegionCount] = { EquipHelmVisual, EquipArmorVisual, EquipGloveVisual, EquipPantVisual, EquipBootVisual };
	static const EAoaEquipmentSlot RegionSlots[AoaModularBody::RegionCount] = { EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Boots };
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
	{
		if (!ModularVisuals.IsValidIndex(R) || !ModularVisuals[R]) { continue; }
		const bool bEquipVisual = EquipComps[R] && EquipComps[R]->IsVisible() && EquipComps[R]->GetSkeletalMeshAsset() != nullptr;
		USkeletalMeshComponent* DragonComp = (DragonArmorVisuals.IsValidIndex(R) && bDragonAnyEquipped) ? DragonArmorVisuals[R].Get() : nullptr;
		const bool bDragonVisual = DragonComp && DragonComp->IsVisible() && DragonComp->GetSkeletalMeshAsset() != nullptr;
		const bool bOpenHelmRegion = (R == AoaModularBody::Helm && bOpenHelmActive);
		const bool bCovered = (bEquipVisual || bDragonVisual) && !bOpenHelmRegion;
		const bool bEquipped = Equipment && Equipment->HasEquipped(RegionSlots[R]);
		if (bEquipped && !bEquipVisual && !bDragonVisual)
		{
			UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: slot %s equipado sem aparencia compativel carregada; mantendo peca base %s."), *AoaModularBody::GameCode(CharacterClassIndex), *Entry->RegionPaths[R]);
		}
		ModularVisuals[R]->SetVisibility(!bCovered, false);
	}
	AttachModularAccessories();
	UpdateModularBodyPose();
}

bool AAoaCharacter::IsGroundIdleForModularIdle() const
{
	return AnimState == EAoaAnimState::Idle && !bTempAnimActive && !bUsingWingFlyClip && !bFlying && !bWingHoverMode && !bPlayerDead;
}

void AAoaCharacter::UpdateModularBodyPose()
{
	if (!bModularActive || ModularVisuals.Num() != AoaModularBody::RegionCount) { return; }
	const FVector Loc = MeshBaseOffset + FVector(0.f, 0.f, CurrentWingHoverZ);
	for (int32 R = 0; R < ModularVisuals.Num(); ++R) { if (ModularVisuals[R]) { ModularVisuals[R]->SetRelativeLocation(Loc); } }
	if (!CharacterMesh || !CharacterMesh->GetSkeletalMeshAsset()) { return; }

	const bool bGroundIdle = IsGroundIdleForModularIdle();
	const bool bArmedIdle = bGroundIdle && IsModularArmedIdle();
	// ModularPH_02 Idle is unarmed only. Armed/shield idle keeps the game's native armed Idle clip on the
	// same PlayerHero_Skeleton; Dragon partial/full also keeps the native clip to avoid two concurrent Idles
	// (the Dragon master continues its approved AN_Vigilia exception).
	const bool bModularIdleWanted = bGroundIdle && !bArmedIdle && !bDragonAnyEquipped && ModularIdleAsset != nullptr;
	if (bModularIdleWanted)
	{
		if (!bModularIdlePlaying || !CurrentClipName.Equals(ModularIdleAsset->GetName(), ESearchCase::IgnoreCase))
		{
			CharacterMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			CharacterMesh->SetRelativeLocation(Loc);
			CharacterMesh->PlayAnimation(ModularIdleAsset, true);
			CharacterMesh->SetPlayRate(1.0f);
			CurrentClipName = ModularIdleAsset->GetName();
			bModularIdlePlaying = true;
		}
	}
	else if (bModularIdlePlaying)
	{
		bModularIdlePlaying = false;
		const bool bOnModularClip = ModularIdleAsset && CurrentClipName.Equals(ModularIdleAsset->GetName(), ESearchCase::IgnoreCase);
		if (bOnModularClip && (bArmedIdle || bDragonAnyEquipped))
		{
			// Weapon/shield drawn or Dragon partial/full equipped while idle: never keep the modular unarmed
			// Idle running on the leader (avoids two concurrent Idles with AN_Vigilia on partial Dragon).
			if (UAnimSequence* NativeIdle = GetLocomotionClipFor(true)) { PlayClip(NativeIdle, true); }
		}
	}
	// Single pose evaluation: copy the leader's final pose (Idle, move, combat, skill, flight, death, Dragon
	// character clip) to all five regional meshes. New pieces use the same bones/bind pose as CharacterMesh.
	for (UPoseableMeshComponent* P : ModularVisuals)
	{
		if (P) { P->CopyPoseFromSkeletalComponent(CharacterMesh); }
	}
	if (bOpenHelmActive) { SuppressModularHair(); }
}

void AAoaCharacter::LoadDragonBlendTime()
{
	// UE-CP-106: tempo de crossfade configuravel em runtime.json -> game_server.dragon_armor_blend_time (0..0.6s)
	DragonBlendTime = 0.18f;
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	if (!FFileHelper::LoadFileToString(Text, *Path)) { return; }
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { return; }
	const TSharedPtr<FJsonValue> GV = Root->TryGetField(TEXT("game_server"));
	if (!GV.IsValid() || GV->Type != EJson::Object) { return; }
	const TSharedPtr<FJsonValue> BV = GV->AsObject()->TryGetField(TEXT("dragon_armor_blend_time"));
	if (!BV.IsValid()) { return; }
	double V = 0.18;
	if (BV->Type == EJson::Number) { V = BV->AsNumber(); }
	else if (BV->Type == EJson::String) { V = FCString::Atod(*BV->AsString()); }
	DragonBlendTime = FMath::Clamp(static_cast<float>(V), 0.0f, 0.6f);
}

void AAoaCharacter::SyncDragonAnimation(UAnimSequence* Clip, bool bLoop)
{
	if (!DragonMasterVisual || !DragonAnimInstance) { return; }
	// Idle (e TwoHandIdle/estados sem clipe) = SOMENTE AN_Vigilia (pacote Dragon).
	// Todo o resto = clipes ORIGINAIS do jogo retargetados para o esqueleto Dragon (PlayerHero_Act01..17).
	int32 OrigIdx = 0;
	if (Clip)
	{
		if (Clip == AnimWalk) { OrigIdx = 1; }
		else if (Clip == AnimAttack) { OrigIdx = 2; }
		else if (Clip == AnimSkill) { OrigIdx = 3; }
		else if (Clip == AnimHit) { OrigIdx = 4; }
		else if (Clip == AnimDeath) { OrigIdx = 5; }
		else if (Clip == AnimRun || Clip == AnimMove) { OrigIdx = 6; }
		else if (Clip == GetRawActClip(WingFlyActIndex)) { OrigIdx = 6; } // limitacao: Fly original ainda sem retarget para SK_Dragon; usa Run original retargeted
		else if (Clip == GetRawActClip(WingStopFlyActIndex)) { OrigIdx = 0; } // Idle = AN_Vigilia
		else if (Clip == AnimAttack2) { OrigIdx = 7; }
		else if (Clip == AnimAttack3) { OrigIdx = 8; }
		else if (Clip == AnimAttack4) { OrigIdx = 9; }
		else if (Clip == AnimSkill2) { OrigIdx = 10; }
		else if (Clip == AnimTwoHandWalk) { OrigIdx = 12; }
		else if (Clip == AnimTwoHandRun) { OrigIdx = 13; }
		else if (Clip == AnimTwoHandAttack) { OrigIdx = 14; }
		else if (Clip == AnimTwoHandSkill) { OrigIdx = 15; }
		else if (Clip == AnimTwoHandAttack2) { OrigIdx = 16; }
		else if (Clip == AnimTwoHandAttack3) { OrigIdx = 17; }
	}
	UAnimSequence* Want = nullptr;
	bool bWantLoop = true;
	if (OrigIdx > 0 && DragonOriginalAnims.IsValidIndex(OrigIdx) && DragonOriginalAnims[OrigIdx])
	{
		Want = DragonOriginalAnims[OrigIdx];
		bWantLoop = (OrigIdx == 1 || OrigIdx == 6 || OrigIdx == 12 || OrigIdx == 13); // walk/run/two-hand walk/run em loop
	}
	else
	{
		Want = DragonIdleAnim; // Idle = AN_Vigilia (loop)
		bWantLoop = true;
	}
	if (!Want) { return; }
	const FString WantName = Want->GetName();
	if (bWantLoop && DragonCurrentAnim == Want && DragonCurrentClipName == WantName) { return; } // loop ja em execucao
	DragonCurrentAnim = Want;
	DragonCurrentClipName = WantName;
	// transicao suave: o UAoaDragonBlendAnimInstance faz crossfade (smoothstep) da pose anterior para a nova
	DragonAnimInstance->PlayDragonSequence(Want, bWantLoop, DragonBlendTime, !bWantLoop);
}

void AAoaCharacter::ApplyDragonDefaultAnimation()
{
	if (!bDragonAnyEquipped) { return; }
	UAnimSequence* Clip = AnimIdle;
	bool bLoop = true;
	if (AnimState == EAoaAnimState::Move)
	{
		Clip = bWalkMode ? (AnimWalk ? AnimWalk : AnimRun) : (AnimRun ? AnimRun : AnimMove);
	}
	else if (AnimState == EAoaAnimState::Attack) { Clip = AnimAttack; bLoop = false; }
	else if (AnimState == EAoaAnimState::Skill) { Clip = AnimSkill; bLoop = false; }
	else if (AnimState == EAoaAnimState::Hit) { Clip = AnimHit; bLoop = false; }
	else if (AnimState == EAoaAnimState::Death) { Clip = AnimDeath; bLoop = false; }
	SyncDragonAnimation(Clip, bLoop);
}

FString AAoaCharacter::GetDragonArmorSummary() const
{
	auto Vis = [](const USkeletalMeshComponent* C) { return C && C->IsVisible(); };
	auto MeshName = [](const USkeletalMeshComponent* C) -> FString
	{
		const USkeletalMesh* M = C ? C->GetSkeletalMeshAsset() : nullptr;
		return M ? M->GetName() : FString(TEXT("none"));
	};
	static const TCHAR* Names[5] = { TEXT("helm"), TEXT("armor"), TEXT("gloves"), TEXT("pants"), TEXT("boots") };
	FString Pieces, Comps;
	for (int32 i = 0; i < 5; ++i)
	{
		Pieces += FString::Printf(TEXT("%s%s%d"), i == 0 ? TEXT("") : TEXT(","), Names[i], bDragonPiecesEquipped[i] ? 1 : 0);
		const USkeletalMeshComponent* C = DragonArmorVisuals.IsValidIndex(i) ? DragonArmorVisuals[i].Get() : nullptr;
		Comps += FString::Printf(TEXT("%s%s=%d:%s"), i == 0 ? TEXT("") : TEXT(" "), Names[i], Vis(C) ? 1 : 0, *MeshName(C));
	}
	const float AnimLen = DragonCurrentAnim ? static_cast<float>(DragonCurrentAnim->GetPlayLength()) : 0.f;
	const float AnimPos = DragonAnimInstance ? DragonAnimInstance->GetCurrentTime() : 0.f;
	const float AnimRate = DragonAnimInstance ? 1.f : 0.f;
	const bool bBlending = DragonAnimInstance && DragonAnimInstance->IsBlending();
	const float BlendAlpha = DragonAnimInstance ? DragonAnimInstance->GetBlendAlpha() : 1.f;
	int32 LoadedAnims = DragonIdleAnim ? 1 : 0;
	for (int32 i = 1; i < 18; ++i) { if (DragonOriginalAnims.IsValidIndex(i) && DragonOriginalAnims[i]) { ++LoadedAnims; } }
	const USkeletalMesh* MasterMesh = DragonMasterVisual ? DragonMasterVisual->GetSkeletalMeshAsset() : nullptr;
	const USkeleton* MasterSkel = MasterMesh ? MasterMesh->GetSkeleton() : nullptr;
	return FString::Printf(TEXT("dragon active=%d pieces=[%s] comps=[%s] master=%s skeleton=%s anim=%s animLen=%.2f animPos=%.3f rate=%.2f anims=%d scale=%.2f blend=%d blendAlpha=%.2f blendTime=%.2f animInstance=%d idle=%s originalClip=%s originalVisible=%d"),
		bDragonAnyEquipped ? 1 : 0, *Pieces, *Comps, MasterMesh ? *MasterMesh->GetName() : TEXT("none"),
		MasterSkel ? *MasterSkel->GetName() : TEXT("none"), DragonCurrentClipName.IsEmpty() ? TEXT("none") : *DragonCurrentClipName,
		AnimLen, AnimPos, AnimRate, LoadedAnims, DragonArmorVisuals.Num() > 0 ? 1.9f : 0.f,
		bBlending ? 1 : 0, BlendAlpha, DragonBlendTime, DragonAnimInstance ? 1 : 0,
		DragonIdleAnim ? *DragonIdleAnim->GetName() : TEXT("none"),
		CurrentClipName.IsEmpty() ? TEXT("none") : *CurrentClipName,
		(CharacterMesh && CharacterMesh->IsVisible()) ? 1 : 0);
}

FString AAoaCharacter::DevDragonCommand(const FString& Command)
{
	TArray<FString> Parts;
	Command.ParseIntoArrayWS(Parts);
	const FString Cmd = Parts.Num() > 0 ? Parts[0].ToLower() : FString();
	if (Cmd == TEXT("blend") && Parts.Num() > 1)
	{
		// UE-CP-106: ajuste de teste para o tempo de crossfade (0..0.6 s), equivale a game_server.dragon_armor_blend_time
		DragonBlendTime = FMath::Clamp(FCString::Atof(*Parts[1]), 0.0f, 0.6f);
		return FString::Printf(TEXT("dragoncmd=blend blendTime=%.2f | %s"), DragonBlendTime, *GetDragonArmorSummary());
	}
	if (Cmd == TEXT("idle"))
	{
		// hold temporario de 4 s para o teste observar o clipe sem o Tick voltar por velocidade real
		AnimState = EAoaAnimState::Idle; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimIdle, true);
	}
	else if (Cmd == TEXT("walk"))
	{
		bWalkMode = true; AnimState = EAoaAnimState::Move; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimWalk ? AnimWalk : AnimRun, true);
	}
	else if (Cmd == TEXT("run"))
	{
		bWalkMode = false; AnimState = EAoaAnimState::Move; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimRun ? AnimRun : AnimWalk, true);
	}
	else if (Cmd == TEXT("attack") || Cmd == TEXT("attack1"))
	{
		AnimState = EAoaAnimState::Attack; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimAttack, false);
	}
	else if (Cmd == TEXT("attack2"))
	{
		AnimState = EAoaAnimState::Attack; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimAttack2, false);
	}
	else if (Cmd == TEXT("attack3"))
	{
		AnimState = EAoaAnimState::Attack; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimAttack3, false);
	}
	else if (Cmd == TEXT("attack4"))
	{
		AnimState = EAoaAnimState::Attack; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimAttack4, false);
	}
	else if (Cmd == TEXT("skill") || Cmd == TEXT("skill1"))
	{
		AnimState = EAoaAnimState::Skill; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimSkill, false);
	}
	else if (Cmd == TEXT("skill2"))
	{
		AnimState = EAoaAnimState::Skill; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimSkill2, false);
	}
	else if (Cmd == TEXT("hit"))
	{
		AnimState = EAoaAnimState::Hit; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimHit, false);
	}
	else if (Cmd == TEXT("death"))
	{
		AnimState = EAoaAnimState::Death; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimDeath, false);
	}
	else if (Cmd == TEXT("thidle"))
	{
		AnimState = EAoaAnimState::Idle; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimTwoHandIdle ? AnimTwoHandIdle : AnimIdle, true);
	}
	else if (Cmd == TEXT("thwalk"))
	{
		bWalkMode = true; AnimState = EAoaAnimState::Move; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimTwoHandWalk ? AnimTwoHandWalk : AnimWalk, true);
	}
	else if (Cmd == TEXT("thrun"))
	{
		bWalkMode = false; AnimState = EAoaAnimState::Move; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimTwoHandRun ? AnimTwoHandRun : AnimRun, true);
	}
	else if (Cmd == TEXT("thattack") || Cmd == TEXT("thattack1"))
	{
		AnimState = EAoaAnimState::Attack; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimTwoHandAttack ? AnimTwoHandAttack : AnimAttack, false);
	}
	else if (Cmd == TEXT("thattack2"))
	{
		AnimState = EAoaAnimState::Attack; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimTwoHandAttack2 ? AnimTwoHandAttack2 : AnimAttack, false);
	}
	else if (Cmd == TEXT("thattack3"))
	{
		AnimState = EAoaAnimState::Attack; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimTwoHandAttack3 ? AnimTwoHandAttack3 : AnimAttack, false);
	}
	else if (Cmd == TEXT("thskill"))
	{
		AnimState = EAoaAnimState::Skill; bTempAnimActive = true; TempAnimEndTime = GetNowSeconds() + 4.0; PlayClip(AnimTwoHandSkill ? AnimTwoHandSkill : AnimSkill, false);
	}
	else if (Cmd == TEXT("reset"))
	{
		bWalkMode = false; bTempAnimActive = false; DevResetAnim();
	}
	return FString::Printf(TEXT("dragoncmd=%s animState=%d | %s"), *Cmd, (int32)AnimState, *GetDragonArmorSummary());
}

bool AAoaCharacter::IsEquipmentPieceVisible(EAoaEquipmentSlot Slot) const
{
	auto Vis = [](const UPrimitiveComponent* C) { return C && C->IsVisible(); };
	auto DragonVis = [this, &Vis](int32 Index) -> bool { return DragonArmorVisuals.IsValidIndex(Index) && Vis(DragonArmorVisuals[Index]); };
	switch (Slot)
	{
	case EAoaEquipmentSlot::Helm: return (bDragonPiecesEquipped[0] && DragonVis(0)) || (Vis(EquipHelmVisual) && !Vis(BaseHelmVisual));
	case EAoaEquipmentSlot::Armor: return (bDragonPiecesEquipped[1] && DragonVis(1)) || (Vis(EquipArmorVisual) && !Vis(CharacterMesh));
	case EAoaEquipmentSlot::Pants: return (bDragonPiecesEquipped[3] && DragonVis(3)) || (Vis(EquipPantVisual) && !Vis(BasePantVisual));
	case EAoaEquipmentSlot::Gloves: return (bDragonPiecesEquipped[2] && DragonVis(2)) || (Vis(EquipGloveVisual) && !Vis(BaseGloveVisual));
	case EAoaEquipmentSlot::Boots: return (bDragonPiecesEquipped[4] && DragonVis(4)) || (Vis(EquipBootVisual) && !Vis(BaseBootVisual));
	case EAoaEquipmentSlot::Wings: return Vis(WingVisual) || Vis(StaticWingVisual) || Vis(DragonWingsVisual);
	case EAoaEquipmentSlot::Weapon: return Vis(SwordVisual);
	case EAoaEquipmentSlot::Shield: return Vis(ShieldVisual);
	default: return false;
	}
}

// ---------------------------------------------------------------- UE-CP-119: Asas de Dragao (visual, voo e botao Voar Rapido)
void AAoaCharacter::EnsureDragonWingsLoaded()
{
	if (DragonWingsAnims.Num() >= 8 && DragonWingsAnims[6] && DragonWingsAnims[7]) { return; }
	static const TCHAR* Paths[8] = {
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Abrir.AN_Asas_Abrir"),
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Impulso.AN_Asas_Impulso"),
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Planar.AN_Asas_Planar"),
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Pouso.AN_Asas_Pouso"),
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Recolher.AN_Asas_Recolher"),
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Repouso.AN_Asas_Repouso"),
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Vigilia.AN_Asas_Vigilia"),
		TEXT("/Game/AgeOfAether/Characters/DragonWings/AN_Asas_Voo.AN_Asas_Voo") };
	if (DragonWingsAnims.Num() < 8) { DragonWingsAnims.SetNum(8); }
	for (int32 i = 0; i < 8; ++i) { if (!DragonWingsAnims[i]) { DragonWingsAnims[i] = LoadObject<UAnimSequence>(nullptr, Paths[i]); } }
}

void AAoaCharacter::PlayDragonWingsClip(int32 Index, bool bLoop)
{
	if (!DragonWingsVisual || !DragonWingsAnims.IsValidIndex(Index) || !DragonWingsAnims[Index]) { return; }
	DragonWingsCurrentAnim = DragonWingsAnims[Index];
	DragonWingsCurrentLoop = bLoop;
	DragonWingsCurrentClip = DragonWingsCurrentAnim->GetName();
	DragonWingsClipStart = GetNowSeconds();
	DragonWingsClipRate = FMath::Max(0.1f, DragonWingsAnimRate);
	DragonWingsVisual->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	DragonWingsVisual->SetPlayRate(1.0f);
	DragonWingsVisual->PlayAnimation(DragonWingsCurrentAnim, bLoop);
}

void AAoaCharacter::SyncDragonWingsAnim(bool bForce)
{
	if (!bDragonWingsEquipped || !DragonWingsVisual) { return; }
	EnsureDragonWingsLoaded();
	const double Now = GetNowSeconds();
	// clipes de saida/entrada (Abrir=0, Impulso=1, Pouso=3) avancam para o loop correspondente (Vigilia=6 / Voo=7)
	if (DragonWingsCurrentAnim && !DragonWingsCurrentLoop)
	{
		const float Len = static_cast<float>(DragonWingsCurrentAnim->GetPlayLength()) / FMath::Max(0.01f, DragonWingsCurrentAnim->RateScale);
		const double Played = (Now - DragonWingsClipStart) * static_cast<double>(DragonWingsClipRate);
		if (bForce || Played >= static_cast<double>(Len))
		{
			if (DragonWingsCurrentClip == TEXT("AN_Asas_Impulso")) { DragonWingsLoopState = 7; PlayDragonWingsClip(7, true); }
			else { DragonWingsLoopState = 6; PlayDragonWingsClip(6, true); }
		}
		return;
	}
	// loop: solo/area segura = Vigilia(6); voo normal/subindo = Voo(7); voo rapido (nivel >= 2) sem subir = Planar(2)
	// UE-CP-121: fora da area segura com asas (hover original) = Voo(7) em movimento / Planar(2) parado
	int32 Desired = 6;
	if (bFlying) { Desired = (FlightSpeedLevel >= 2 && !bFlyUpHeld) ? 2 : 7; }
	else if (bWingHoverMode) { Desired = (GetVelocity().Size2D() > 20.f) ? 7 : 2; }
	const UAnimSequence* Cur = DragonWingsAnims.IsValidIndex(Desired) ? DragonWingsAnims[Desired].Get() : nullptr;
	if (bForce || DragonWingsLoopState != Desired || DragonWingsCurrentAnim != Cur)
	{
		DragonWingsLoopState = Desired;
		PlayDragonWingsClip(Desired, true);
	}
}

void AAoaCharacter::LoadFlightConfig()
{
	bFlightConfigLoaded = true;
	bFlightCfgEnabled = true;
	FlightMaxAltitude = 8000.f;
	FlightSpeedLevels.Reset();
	DragonWingsOffset = FVector(0.f, 0.f, 137.f);
	DragonWingsPitch = 0.f; DragonWingsYaw = 0.f; DragonWingsRoll = 0.f;
	DragonWingsScale = 1.9f; DragonWingsAnimRate = 1.0f;
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	if (FFileHelper::LoadFileToString(Text, *Path))
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			const TSharedPtr<FJsonValue> FV = Root->TryGetField(TEXT("flight"));
			const TSharedPtr<FJsonObject> F = (FV.IsValid() && FV->Type == EJson::Object) ? FV->AsObject() : nullptr;
			if (F.IsValid())
			{
				const TSharedPtr<FJsonValue> En = F->TryGetField(TEXT("enabled"));
				if (En.IsValid() && En->Type == EJson::Boolean) { bFlightCfgEnabled = En->AsBool(); }
				const TSharedPtr<FJsonValue> Ma = F->TryGetField(TEXT("max_altitude"));
				if (Ma.IsValid() && Ma->Type == EJson::Number) { FlightMaxAltitude = FMath::Clamp(static_cast<float>(Ma->AsNumber()), 500.f, 100000.f); }
				const TSharedPtr<FJsonValue> SL = F->TryGetField(TEXT("speed_levels"));
				if (SL.IsValid() && SL->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& V : SL->AsArray())
					{
						if (V.IsValid() && V->Type == EJson::Number) { FlightSpeedLevels.Add(FMath::Clamp(static_cast<float>(V->AsNumber()), 100.f, 20000.f)); }
					}
				}
				const TSharedPtr<FJsonValue> DWV = F->TryGetField(TEXT("dragon_wings"));
				const TSharedPtr<FJsonObject> DW = (DWV.IsValid() && DWV->Type == EJson::Object) ? DWV->AsObject() : nullptr;
				if (DW.IsValid())
				{
					auto Num = [&DW](const TCHAR* K, float D) { const TSharedPtr<FJsonValue> V = DW->TryGetField(K); return (V.IsValid() && V->Type == EJson::Number) ? static_cast<float>(V->AsNumber()) : D; };
					DragonWingsOffset = FVector(Num(TEXT("offset_x"), 0.f), Num(TEXT("offset_y"), 0.f), Num(TEXT("offset_z"), 137.f));
					DragonWingsPitch = Num(TEXT("pitch"), 0.f); DragonWingsYaw = Num(TEXT("yaw"), 0.f); DragonWingsRoll = Num(TEXT("roll"), 0.f);
					DragonWingsScale = FMath::Clamp(Num(TEXT("scale"), 1.9f), 0.05f, 20.f);
					DragonWingsAnimRate = FMath::Clamp(Num(TEXT("anim_rate"), 1.f), 0.1f, 5.f);
				}
			}
		}
	}
	if (FlightSpeedLevels.Num() != 5) { FlightSpeedLevels = { 900.f, 1300.f, 1800.f, 2500.f, 3400.f }; }
	FlightSpeedLevel = FMath::Clamp(FlightSpeedLevel, 1, 5);
}

float AAoaCharacter::GetFlightSpeedForLevel(int32 Level) const
{
	if (FlightSpeedLevels.Num() == 5) { return FlightSpeedLevels[FMath::Clamp(Level, 1, 5) - 1]; }
	static const float Defaults[5] = { 900.f, 1300.f, 1800.f, 2500.f, 3400.f };
	return Defaults[FMath::Clamp(Level, 1, 5) - 1];
}

void AAoaCharacter::CycleFlightSpeedLevel()
{
	if (!bFlightEnabled && !bDragonWingsEquipped) { return; }
	// 5 velocidades: cada clique no botao "Voar Rapido" sobe um nivel (1 -> 2 -> 3 -> 4 -> 5 -> 1)
	FlightSpeedLevel = (FlightSpeedLevel % 5) + 1;
	if (bFlying) { if (UCharacterMovementComponent* M = GetCharacterMovement()) { M->MaxFlySpeed = GetFlightSpeed(); } }
	Notify(FString::Printf(TEXT("Voar Rapido: velocidade %d/5 (%.0f)"), FlightSpeedLevel, GetFlightSpeed()), 2.0f);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Flight]: botao Voar Rapido -> nivel=%d speed=%.0f flying=%d"), FlightSpeedLevel, GetFlightSpeed(), bFlying ? 1 : 0);
}

void AAoaCharacter::HandleFlyUpPressed() { bFlyUpHeld = true; }
void AAoaCharacter::HandleFlyUpReleased() { bFlyUpHeld = false; }
void AAoaCharacter::HandleFlyDownPressed() { bFlyDownHeld = true; }
void AAoaCharacter::HandleFlyDownReleased() { bFlyDownHeld = false; }

void AAoaCharacter::SetFlying(bool bNewFlying)
{
	if (bFlying == bNewFlying) { return; }
	UCharacterMovementComponent* Move = GetCharacterMovement();
	bFlying = bNewFlying;
	if (bFlying)
	{
		FlightBaseGroundZ = GetActorLocation().Z;
		if (UWorld* World = GetWorld())
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaFlightGround), false, this);
			const FVector Loc = GetActorLocation();
			if (World->LineTraceSingleByChannel(Hit, Loc + FVector(0.f, 0.f, 50.f), Loc - FVector(0.f, 0.f, 6000.f), ECC_Visibility, Params)) { FlightBaseGroundZ = Hit.ImpactPoint.Z; }
		}
		if (Move)
		{
			Move->SetMovementMode(MOVE_Flying);
			Move->MaxFlySpeed = GetFlightSpeed();
			Move->BrakingDecelerationFlying = 1600.f;
			Move->MaxAcceleration = FMath::Max(Move->MaxAcceleration, 3600.f);
		}
		if (bDragonWingsEquipped) { PlayDragonWingsClip(1, false); } // Impulso -> Voo
		Notify(FString::Printf(TEXT("Asas de Dragao: decolou (voo nivel %d/5, %.0f)"), FlightSpeedLevel, GetFlightSpeed()), 2.2f);
	}
	else
	{
		if (Move)
		{
			Move->SetMovementMode(MOVE_Walking);
			Move->MaxWalkSpeed = bWalkMode ? WalkSpeed * 0.5f : WalkSpeed;
			Move->Velocity.Z = FMath::Min(0.f, Move->Velocity.Z);
		}
		if (bDragonWingsEquipped) { PlayDragonWingsClip(3, false); } // Pouso -> Vigilia
	}
}

void AAoaCharacter::UpdateFlight(float DeltaSeconds)
{
	if (!bFlightConfigLoaded) { LoadFlightConfig(); }
	const bool bEnabledNow = bDragonWingsEquipped && bFlightCfgEnabled && !bPlayerDead && !IsInSafeZone();
	if (bFlightEnabled != bEnabledNow)
	{
		bFlightEnabled = bEnabledNow;
		if (!bFlightEnabled)
		{
			bFlyUpHeld = false; bFlyDownHeld = false;
			if (bFlying) { SetFlying(false); }
		}
	}
	if (!bFlightEnabled) { return; }
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move) { return; }
	const FVector Loc = GetActorLocation();
	const bool bWantUp = bFlyUpHeld && !bPlayerDead;
	const bool bWantDown = bFlyDownHeld && !bPlayerDead;
	if (!bFlying && bWantUp) { SetFlying(true); }
	if (bFlying)
	{
		Move->MaxFlySpeed = GetFlightSpeed();
		if (bWantUp && Loc.Z < FlightBaseGroundZ + FlightMaxAltitude) { AddMovementInput(FVector::UpVector, 1.f); }
		if (bWantDown)
		{
			AddMovementInput(FVector::DownVector, 1.f);
			if (UWorld* World = GetWorld())
			{
				FHitResult Hit;
				FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaFlightLand), false, this);
				const float HalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.f;
				if (World->LineTraceSingleByChannel(Hit, Loc, Loc - FVector(0.f, 0.f, 420.f), ECC_Visibility, Params))
				{
					if ((Loc.Z - HalfH) <= Hit.ImpactPoint.Z + 14.f) { SetFlying(false); }
				}
			}
		}
		if (Loc.Z > FlightBaseGroundZ + FlightMaxAltitude + 200.f && Move->Velocity.Z > 0.f) { Move->Velocity.Z = 0.f; }
	}
}

FString AAoaCharacter::GetFlightSummary() const
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	const FVector Loc = GetActorLocation();
	const float Alt = bFlying ? (Loc.Z - FlightBaseGroundZ) : 0.f;
	float ClipLen = 0.f, ClipPos = 0.f;
	if (DragonWingsCurrentAnim)
	{
		ClipLen = static_cast<float>(DragonWingsCurrentAnim->GetPlayLength()) / FMath::Max(0.01f, DragonWingsCurrentAnim->RateScale);
		const double T = (GetNowSeconds() - DragonWingsClipStart) * static_cast<double>(DragonWingsClipRate);
		ClipPos = static_cast<float>(FMath::Fmod(T, static_cast<double>(FMath::Max(0.01f, ClipLen))));
	}
	const USkeletalMesh* WM = DragonWingsVisual ? DragonWingsVisual->GetSkeletalMeshAsset() : nullptr;
	const bool bVis = DragonWingsVisual && DragonWingsVisual->IsVisible();
	int32 Mode = -1;
	if (Move) { Mode = (Move->MovementMode == MOVE_Flying) ? 5 : ((Move->MovementMode == MOVE_Walking) ? 1 : 2); }
	FString Hud = TEXT("hud=null");
	if (APlayerController* PC = Cast<APlayerController>(GetController())) { if (AAoaHud* H = Cast<AAoaHud>(PC->GetHUD())) { Hud = H->GetFlightButtonSummary(); } }
	return FString::Printf(TEXT("flight wing=%d enabled=%d flying=%d level=%d speed=%.0f maxfly=%.0f mode=%d velZ=%.1f z=%.1f groundZ=%.1f altitude=%.1f up=%d down=%d maxAlt=%.0f | wings active=%d comp=%d mesh=%s vis=%d clip=%s loop=%d len=%.2f pos=%.2f rate=%.2f anims=%d offset=(%.1f,%.1f,%.1f) rot=(%.1f,%.1f,%.1f) scale=%.2f | %s"),
		bDragonWingsEquipped ? 1 : 0, bFlightEnabled ? 1 : 0, bFlying ? 1 : 0, FlightSpeedLevel, GetFlightSpeed(), Move ? Move->MaxFlySpeed : 0.f, Mode,
		Move ? Move->Velocity.Z : 0.f, Loc.Z, FlightBaseGroundZ, Alt, bFlyUpHeld ? 1 : 0, bFlyDownHeld ? 1 : 0, FlightMaxAltitude,
		bDragonWingsEquipped ? 1 : 0, DragonWingsVisual ? 1 : 0, WM ? *WM->GetName() : TEXT("none"), bVis ? 1 : 0,
		DragonWingsCurrentClip.IsEmpty() ? TEXT("-") : *DragonWingsCurrentClip, DragonWingsCurrentLoop ? 1 : 0, ClipLen, ClipPos, DragonWingsClipRate, DragonWingsAnims.Num(),
		DragonWingsOffset.X, DragonWingsOffset.Y, DragonWingsOffset.Z, DragonWingsPitch, DragonWingsYaw, DragonWingsRoll, DragonWingsScale, *Hud);
}

FString AAoaCharacter::DevFlightCommand(const FString& Command)
{
	TArray<FString> T; Command.TrimStartAndEnd().ParseIntoArray(T, TEXT(" "), true);
	const FString Cmd = T.Num() > 0 ? T[0].ToLower() : FString();
	if (Cmd == TEXT("up")) { bFlyUpHeld = true; return FString::Printf(TEXT("flightcmd=up | %s"), *GetFlightSummary()); }
	if (Cmd == TEXT("up_off")) { bFlyUpHeld = false; return FString::Printf(TEXT("flightcmd=up_off | %s"), *GetFlightSummary()); }
	if (Cmd == TEXT("down")) { bFlyDownHeld = true; return FString::Printf(TEXT("flightcmd=down | %s"), *GetFlightSummary()); }
	if (Cmd == TEXT("down_off")) { bFlyDownHeld = false; return FString::Printf(TEXT("flightcmd=down_off | %s"), *GetFlightSummary()); }
	if (Cmd == TEXT("fast")) { CycleFlightSpeedLevel(); return FString::Printf(TEXT("flightcmd=fast level=%d speed=%.0f | %s"), FlightSpeedLevel, GetFlightSpeed(), *GetFlightSummary()); }
	if (Cmd == TEXT("land")) { bFlyUpHeld = false; bFlyDownHeld = false; SetFlying(false); return FString::Printf(TEXT("flightcmd=land | %s"), *GetFlightSummary()); }
	if (Cmd == TEXT("hud")) { return GetFlightSummary(); }
	if (Cmd == TEXT("hudpress"))
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		AAoaHud* H = PC ? Cast<AAoaHud>(PC->GetHUD()) : nullptr;
		const bool bOk = H ? H->PressFlightButton() : false;
		return FString::Printf(TEXT("flightcmd=hudpress pressed=%d | %s"), bOk ? 1 : 0, *GetFlightSummary());
	}
	if (Cmd == TEXT("center"))
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		AAoaHud* H = PC ? Cast<AAoaHud>(PC->GetHUD()) : nullptr;
		FVector2D P(0.f, 0.f);
		const bool bOk = H ? H->GetFlightButtonScreenCenter(P) : false;
		return FString::Printf(TEXT("flightcmd=center ok=%d x=%.1f y=%.1f | %s"), bOk ? 1 : 0, P.X, P.Y, *GetFlightSummary());
	}
	if (Cmd == TEXT("wings") && T.Num() >= 8)
	{
		// ajuste em runtime: wings <offset_x> <offset_y> <offset_z> <pitch> <yaw> <roll> <scale>
		DragonWingsOffset = FVector(FCString::Atof(*T[1]), FCString::Atof(*T[2]), FCString::Atof(*T[3]));
		DragonWingsPitch = FCString::Atof(*T[4]); DragonWingsYaw = FCString::Atof(*T[5]); DragonWingsRoll = FCString::Atof(*T[6]);
		DragonWingsScale = FCString::Atof(*T[7]);
		RefreshEquipmentVisuals();
		return FString::Printf(TEXT("flightcmd=wings | %s"), *GetFlightSummary());
	}
	return GetFlightSummary();
}

// ================================================================ UE-CP-121: jogabilidade original (safe zone, asas flutuando, pocoes, hotbar 1..5, dano flutuante, animacoes)
namespace
{
	enum class EAoaPotionKind : uint8 { None, Hp, Mp, Sd, Compound, Antidote };

	struct FAoaPotionInfo
	{
		EAoaPotionKind Kind = EAoaPotionKind::None;
		int32 HpPct = 0;
		int32 MpPct = 0;
		int32 SdPct = 0;
	};

	// Mapeia MuItemId (secao 14 * 512 + index) para o efeito original (GameServer ObjectManager.cpp CharacterUsePotion).
	FAoaPotionInfo AoaResolvePotion(const FAoaItemDefinition* Def, const int32* Pct)
	{
		FAoaPotionInfo R;
		if (!Def) { return R; }
		if (Def->DefinitionId == FName(TEXT("aoa.frasco.resina")))
		{
			R.Kind = EAoaPotionKind::Hp; R.HpPct = Pct[1]; return R;
		}
		if (Def->MuItemId < 14 * 512 || Def->MuItemId >= 15 * 512) { return R; }
		switch (Def->MuItemId - 14 * 512)
		{
		case 0: R.Kind = EAoaPotionKind::Hp; R.HpPct = Pct[0]; break;
		case 1: R.Kind = EAoaPotionKind::Hp; R.HpPct = Pct[1]; break;
		case 2: R.Kind = EAoaPotionKind::Hp; R.HpPct = Pct[2]; break;
		case 3: R.Kind = EAoaPotionKind::Hp; R.HpPct = Pct[3]; break;
		case 4: R.Kind = EAoaPotionKind::Mp; R.MpPct = Pct[4]; break;
		case 5: R.Kind = EAoaPotionKind::Mp; R.MpPct = Pct[5]; break;
		case 6: R.Kind = EAoaPotionKind::Mp; R.MpPct = Pct[6]; break;
		case 8: R.Kind = EAoaPotionKind::Antidote; break;
		case 35: R.Kind = EAoaPotionKind::Sd; R.SdPct = Pct[7]; break;
		case 36: R.Kind = EAoaPotionKind::Sd; R.SdPct = Pct[8]; break;
		case 37: R.Kind = EAoaPotionKind::Sd; R.SdPct = Pct[9]; break;
		case 38: R.Kind = EAoaPotionKind::Compound; R.HpPct = Pct[10]; R.SdPct = Pct[11]; break;
		case 39: R.Kind = EAoaPotionKind::Compound; R.HpPct = Pct[12]; R.SdPct = Pct[13]; break;
		case 40: R.Kind = EAoaPotionKind::Compound; R.HpPct = Pct[14]; R.SdPct = Pct[15]; break;
		case 70: R.Kind = EAoaPotionKind::Hp; R.HpPct = Pct[16]; break;
		case 71: R.Kind = EAoaPotionKind::Mp; R.MpPct = Pct[17]; break;
		case 133: R.Kind = EAoaPotionKind::Sd; R.SdPct = Pct[18]; break;
		default: break;
		}
		return R;
	}

	bool AoaPotionMatchesSlot(EAoaPotionKind Kind, int32 SlotIndex)
	{
		switch (SlotIndex)
		{
		case 0: return Kind == EAoaPotionKind::Hp;
		case 1: return Kind == EAoaPotionKind::Mp;
		case 2: return Kind == EAoaPotionKind::Compound || Kind == EAoaPotionKind::Sd;
		case 3: return Kind == EAoaPotionKind::Antidote;
		default: return false;
		}
	}

	const TCHAR* AoaPotionIconForKind(EAoaPotionKind Kind)
	{
		if (Kind == EAoaPotionKind::Hp) { return TEXT("hp"); }
		if (Kind == EAoaPotionKind::Mp) { return TEXT("mp"); }
		return TEXT("other");
	}
}

void AAoaCharacter::LoadGameplayConfig()
{
	bGameplayCfgLoaded = true;
	bWingHoverEnabled = true; bWingHoverSafeZoneGrounded = true;
	WingFlyActIndex = 34; WingStopFlyActIndex = 11;
	SafeZoneSpeed = 300.f; NormalRunSpeed = FMath::Max(100.f, WalkSpeed); WingFlySpeed = 440.f; WingHoverZOffset = 38.f; WingHoverLerp = 8.f;
	PotionCooldownSeconds = 0.4;
	// defaults iguais a GameServerInfo - Common.dat (Potion Settings)
	const int32 PotionDefaults[24] = { 10, 20, 30, 40, 20, 30, 40, 25, 35, 45, 10, 5, 25, 10, 45, 20, 100, 100, 65, 0, 0, 0, 0, 0 };
	for (int32 i = 0; i < 24; ++i) { PotionPct[i] = PotionDefaults[i]; }
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	if (!FFileHelper::LoadFileToString(Text, *Path)) { return; }
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { return; }
	auto BoolF = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K, bool D) { if (!O.IsValid()) return D; const TSharedPtr<FJsonValue> V = O->TryGetField(K); if (!V.IsValid()) return D; if (V->Type == EJson::Boolean) return V->AsBool(); if (V->Type == EJson::Number) return V->AsNumber() != 0.0; return D; };
	auto NumF = [](const TSharedPtr<FJsonObject>& O, const TCHAR* K, double D) { if (!O.IsValid()) return D; const TSharedPtr<FJsonValue> V = O->TryGetField(K); if (!V.IsValid()) return D; if (V->Type == EJson::Number) return V->AsNumber(); if (V->Type == EJson::String) return FCString::Atod(*V->AsString()); return D; };
	const TSharedPtr<FJsonValue> WHV = Root->TryGetField(TEXT("wing_hover"));
	const TSharedPtr<FJsonObject> WH = (WHV.IsValid() && WHV->Type == EJson::Object) ? WHV->AsObject() : nullptr;
	if (WH.IsValid())
	{
		bWingHoverEnabled = BoolF(WH, TEXT("enabled"), true);
		bWingHoverSafeZoneGrounded = BoolF(WH, TEXT("safe_zone_grounded"), true);
		SafeZoneSpeed = FMath::Clamp(static_cast<float>(NumF(WH, TEXT("safe_zone_speed"), SafeZoneSpeed)), 50.f, 2000.f);
		NormalRunSpeed = FMath::Clamp(static_cast<float>(NumF(WH, TEXT("run_speed"), NormalRunSpeed)), 50.f, 2000.f);
		WingFlySpeed = FMath::Clamp(static_cast<float>(NumF(WH, TEXT("wing_fly_speed"), WingFlySpeed)), 50.f, 4000.f);
		const float ConfigHeight = static_cast<float>(NumF(WH, TEXT("hover_z_cm"), 38.0));
		WingHoverZOffset = ConfigHeight > 0.f ? FMath::Clamp(ConfigHeight, 1.f, 300.f) : 38.f;
		WingHoverLerp = FMath::Clamp(static_cast<float>(NumF(WH, TEXT("hover_transition_speed"), 8.0)), 0.5f, 60.f);
		auto GetAct = [&WH](const TCHAR* Key, int32 D) { const TSharedPtr<FJsonValue> V = WH->TryGetField(Key); if (V.IsValid() && V->Type == EJson::String) { const FString S = V->AsString(); int32 Idx = INDEX_NONE; if (S.FindLastChar(TEXT('_'), Idx) && S.Len() - Idx <= 4) { return FCString::Atoi(*S.Mid(Idx + 1)); } } return D; };
		WingFlyActIndex = FMath::Clamp(GetAct(TEXT("fly_anim"), 34), 0, 283);
		WingStopFlyActIndex = FMath::Clamp(GetAct(TEXT("stop_fly_anim"), 11), 0, 283);
	}
	const TSharedPtr<FJsonValue> PV = Root->TryGetField(TEXT("potions"));
	const TSharedPtr<FJsonObject> PO = (PV.IsValid() && PV->Type == EJson::Object) ? PV->AsObject() : nullptr;
	if (PO.IsValid())
	{
		PotionCooldownSeconds = FMath::Clamp(NumF(PO, TEXT("cooldown_seconds"), 0.4), 0.0, 5.0);
		static const TCHAR* Keys[19] = { TEXT("apple_hp_pct"), TEXT("small_hp_pct"), TEXT("hp_pct"), TEXT("large_hp_pct"), TEXT("small_mp_pct"), TEXT("mp_pct"), TEXT("large_mp_pct"), TEXT("small_sd_pct"), TEXT("sd_pct"), TEXT("large_sd_pct"), TEXT("small_compound_hp_pct"), TEXT("small_compound_sd_pct"), TEXT("compound_hp_pct"), TEXT("compound_sd_pct"), TEXT("large_compound_hp_pct"), TEXT("large_compound_sd_pct"), TEXT("elite_hp_pct"), TEXT("elite_mp_pct"), TEXT("elite_sd_pct") };
		for (int32 i = 0; i < 19; ++i) { PotionPct[i] = FMath::Clamp(FMath::RoundToInt(NumF(PO, Keys[i], PotionPct[i])), 0, 200); }
	}
}

void AAoaCharacter::EnsureSafeZonesLoaded() const
{
	if (bSafeZoneLoaded) { return; }
	bSafeZoneLoaded = true;
	SafeZoneTileSet.Reset();
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("safe_zones.json"));
	if (FFileHelper::LoadFileToString(Text, *Path))
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			const TSharedPtr<FJsonValue> MapsV = Root->TryGetField(TEXT("maps"));
			const TSharedPtr<FJsonObject> Maps = (MapsV.IsValid() && MapsV->Type == EJson::Object) ? MapsV->AsObject() : nullptr;
			if (Maps.IsValid())
			{
				for (const auto& Pair : Maps->Values)
				{
					const int32 MapNum = FCString::Atoi(*Pair.Key);
					const TSharedPtr<FJsonObject> MapObj = (Pair.Value.IsValid() && Pair.Value->Type == EJson::Object) ? Pair.Value->AsObject() : nullptr;
					const TSharedPtr<FJsonValue> RowsV = MapObj.IsValid() ? MapObj->TryGetField(TEXT("rows")) : nullptr;
					if (!RowsV.IsValid() || RowsV->Type != EJson::Array) { continue; }
					for (const TSharedPtr<FJsonValue>& RowV : RowsV->AsArray())
					{
						if (!RowV.IsValid() || RowV->Type != EJson::Array) { continue; }
						const TArray<TSharedPtr<FJsonValue>>& Row = RowV->AsArray();
						if (Row.Num() < 2 || !Row[0].IsValid() || !Row[1].IsValid() || Row[1]->Type != EJson::Array) { continue; }
						const int32 Y = FMath::RoundToInt(Row[0]->AsNumber());
						for (const TSharedPtr<FJsonValue>& RunV : Row[1]->AsArray())
						{
							if (!RunV.IsValid() || RunV->Type != EJson::Array) { continue; }
							const TArray<TSharedPtr<FJsonValue>>& Run = RunV->AsArray();
							if (Run.Num() < 2 || !Run[0].IsValid() || !Run[1].IsValid()) { continue; }
							const int32 X0 = FMath::RoundToInt(Run[0]->AsNumber());
							const int32 X1 = FMath::RoundToInt(Run[1]->AsNumber());
							for (int32 X = X0; X <= X1; ++X)
							{
								SafeZoneTileSet.Add((static_cast<uint32>(MapNum) << 16) | (static_cast<uint32>(Y & 0xFF) << 8) | static_cast<uint32>(X & 0xFF));
							}
						}
					}
				}
			}
		}
	}
	if (SafeZoneTileSet.Num() == 0)
	{
		// fallback Lorencia (game_server.pk_safe_zones original)
		for (int32 Y = 108; Y <= 142; ++Y) { for (int32 X = 120; X <= 150; ++X) { SafeZoneTileSet.Add((static_cast<uint32>(Y & 0xFF) << 8) | static_cast<uint32>(X & 0xFF)); } }
	}
}

bool AAoaCharacter::IsMuTileSafeZone(int32 Map, int32 X, int32 Y) const
{
	EnsureSafeZonesLoaded();
	return SafeZoneTileSet.Contains((static_cast<uint32>(Map) << 16) | (static_cast<uint32>(Y & 0xFF) << 8) | static_cast<uint32>(X & 0xFF));
}

bool AAoaCharacter::IsInSafeZone() const
{
	EnsureSafeZonesLoaded();
	const FVector Loc = GetActorLocation();
	const int32 Map = UAoaOriginalMapLibrary::FindMapAtWorld(Loc);
	if (Map < 0) { return false; }
	int32 MX = 0, MY = 0;
	if (!UAoaOriginalMapLibrary::WorldToMuTile(Map, Loc, MX, MY)) { return false; }
	return IsMuTileSafeZone(Map, MX, MY);
}

bool AAoaCharacter::HasWingsEquipped() const
{
	return Equipment && Equipment->HasEquipped(EAoaEquipmentSlot::Wings);
}

void AAoaCharacter::UpdateSafeZoneAndLocomotionSpeed(float DeltaSeconds)
{
	if (!bGameplayCfgLoaded) { LoadGameplayConfig(); }
	const bool bSafe = IsInSafeZone();
	const bool bChangedTown = bTownPose != bSafe;
	bTownPose = bSafe;
	if (bChangedTown) { UpdateWeaponPose(bSafe); }
	const bool bHoverNow = bWingHoverEnabled && HasWingsEquipped() && !bFlying && !bPlayerDead && (!bSafe || !bWingHoverSafeZoneGrounded);
	if (bHoverNow != bWingHoverMode)
	{
		bWingHoverMode = bHoverNow;
		if (bWingHoverMode && !bFlying && bDragonWingsEquipped) { PlayDragonWingsClip(1, false); } // Impulso -> Voo/Planar
		else if (!bWingHoverMode && bPrevWingHoverForAnim && !bFlying && bDragonWingsEquipped) { PlayDragonWingsClip(3, false); } // Pouso -> Vigilia
	}
	bPrevWingHoverForAnim = bWingHoverMode;
	if (bChangedTown && !bPlayerDead && !bTempAnimActive && (AnimState == EAoaAnimState::Idle || AnimState == EAoaAnimState::Move))
	{
		PlayAnimState(GetVelocity().Size2D() > 20.f ? EAoaAnimState::Move : EAoaAnimState::Idle);
	}
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move && !bFlying)
	{
		float TargetSpeed = NormalRunSpeed;
		if (bWingHoverMode) { TargetSpeed = WingFlySpeed; }
		else if (bSafe) { TargetSpeed = SafeZoneSpeed; }
		else { TargetSpeed = bWalkMode ? NormalRunSpeed * 0.5f : NormalRunSpeed; }
		Move->MaxWalkSpeed = TargetSpeed;
	}
	const float TargetZ = (bWingHoverMode && !bFlying) ? WingHoverZOffset : 0.f;
	CurrentWingHoverZ = FMath::FInterpTo(CurrentWingHoverZ, TargetZ, DeltaSeconds, FMath::Max(0.1f, WingHoverLerp));
}

UAnimSequence* AAoaCharacter::GetRawActClip(int32 ActIndex)
{
	if (ActIndex < 0) { return nullptr; }
	if (TObjectPtr<UAnimSequence>* Found = RawActClips.Find(ActIndex)) { return Found->Get(); }
	UAnimSequence* Clip = AoaVisualCatalog::Action(ActIndex, CharacterMesh);
	RawActClips.Add(ActIndex, Clip);
	return Clip;
}

UAnimSequence* AAoaCharacter::GetLocomotionClipFor(bool bIdle)
{
	const bool bFemale = CharacterClassIndex == 2 || CharacterClassIndex == 5;
	const bool bSafe = IsInSafeZone();
	if (!bSafe && (bWingHoverMode || bFlying))
	{
		if (auto* Fly = GetRawActClip(bIdle ? WingStopFlyActIndex : WingFlyActIndex)) { return Fly; }
	}
	if (bSafe || !Equipment || !Equipment->HasEquipped(EAoaEquipmentSlot::Weapon))
	{
		const int32 Neutral = bIdle ? AoaVisualCatalog::NeutralIdleIndex(CharacterClassIndex)
			: ((bSafe || bWalkMode) ? (bFemale ? 16 : 15) : 25);
		if (auto* Preferred = GetRawActClip(Neutral)) { return Preferred; }
		if (bFemale && Neutral != 25)
		{
			if (auto* Common = GetRawActClip(bIdle ? 1 : 15)) { return Common; }
		}
	}
	if (bIdle) { return AnimIdle; }
	return (bWalkMode || bSafe) ? (AnimWalk ? AnimWalk : AnimRun) : (AnimRun ? AnimRun : AnimMove);
}

UAnimSequence* AAoaCharacter::PickSkillAnim(const FAoaSkillDef* Def)
{
	// Acoes originais de skill do player.bmd (Xulek PlayerAction): 60..65 espada, 146/147 maos, 148/149 arma,
	// 150 elf, 151 teleporte, 152 flash, 153 inferno, 154 hell, 160 chain lightning, 168 drain, 172 summon,
	// 183 gigantic storm, 184 flame strike, 185 lightning shock.
	if (!Def) { return AnimSkill ? AnimSkill : AnimSkill2; }
	const FString Explicit = AoaVisualCatalog::Path(TEXT("skill.") + Def->SkillId.ToString());
	if (!Explicit.IsEmpty() && CharacterMesh && CharacterMesh->GetSkeletalMeshAsset())
	{
		auto* Specific = LoadObject<UAnimSequence>(nullptr, *Explicit, nullptr, LOAD_NoWarn);
		if (Specific && Specific->GetSkeleton() == CharacterMesh->GetSkeletalMeshAsset()->GetSkeleton())
		{
			LastSkillAnimName = Specific->GetName();
			return Specific;
		}
	}
	const FString N = Def->DisplayName.ToString().ToLower();
	auto TryActs = [this](std::initializer_list<int32> Acts) -> UAnimSequence* { for (int32 A : Acts) { if (UAnimSequence* C = GetRawActClip(A)) { return C; } } return nullptr; };
	UAnimSequence* Pick = nullptr;
	const int32 Cls = CharacterClassIndex;
	if (N.Contains(TEXT("heal")) || N.Contains(TEXT("recover")) || N.Contains(TEXT("greater defense")) || N.Contains(TEXT("greater damage")) || N.Contains(TEXT("greater life")) || N.Contains(TEXT("swell"))) { Pick = TryActs({ 150, 60 }); }
	else if (N.Contains(TEXT("teleport"))) { Pick = TryActs({ 151, 60 }); }
	else if (N.Contains(TEXT("summon"))) { Pick = TryActs({ 172, 150, 60 }); }
	else if (N.Contains(TEXT("chain lightning")) || N.Contains(TEXT("lightning orb"))) { Pick = TryActs({ 160, 61 }); }
	else if (N.Contains(TEXT("drain")) || N.Contains(TEXT("evil spirit")) || N.Contains(TEXT("death curse"))) { Pick = TryActs({ 168, 153, 60 }); }
	else if (N.Contains(TEXT("flame strike")) || N.Contains(TEXT("flamestrike"))) { Pick = TryActs({ 184, 154, 61 }); }
	else if (N.Contains(TEXT("hell fire")) || N.Contains(TEXT("hellfire")) || N.Contains(TEXT("inferno"))) { Pick = TryActs({ 154, 153, 61 }); }
	else if (N.Contains(TEXT("lightning shock")) || N.Contains(TEXT("lightning"))) { Pick = TryActs({ 185, 152, 61 }); }
	else if (N.Contains(TEXT("storm")) || N.Contains(TEXT("nova")) || N.Contains(TEXT("gigantic"))) { Pick = TryActs({ 183, 61 }); }
	else if (Cls == 1 || Cls == 6 || Cls == 4 || N.Contains(TEXT("slash")) || N.Contains(TEXT("strike")) || N.Contains(TEXT("blow")) || N.Contains(TEXT("stab")) || N.Contains(TEXT("wave")) || N.Contains(TEXT("twist")))
	{
		const uint32 PickIdx = static_cast<uint32>(GetTypeHash(Def->SkillId)) % 4u;
		Pick = TryActs({ 60 + static_cast<int32>(PickIdx), 60, 61 });
	}
	else { Pick = TryActs({ 146, 148, 152, 60, 61 }); }
	if (!Pick) { Pick = AnimSkill ? AnimSkill : AnimSkill2; }
	LastSkillAnimName = Pick ? Pick->GetName() : FString();
	return Pick;
}

void AAoaCharacter::SpawnFloatingText(const FVector& WorldLoc, const FString& Text, const FLinearColor& Color, double Duration, bool bCritical)
{
	if (Text.IsEmpty() || Duration <= 0.0) { return; }
	FAoaFloatingText F;
	F.WorldLoc = WorldLoc; F.Text = Text; F.Color = Color; F.StartTime = GetNowSeconds(); F.Duration = Duration; F.bCritical = bCritical;
	F.Seed = static_cast<float>(static_cast<uint32>(GetTypeHash(Text)) ^ (static_cast<uint32>(FloatingTextSpawnedCount) * 2654435761u)) * 0.0001f;
	FloatingTexts.Add(F);
	if (FloatingTexts.Num() > 32) { FloatingTexts.RemoveAt(0, FloatingTexts.Num() - 32); }
	++FloatingTextSpawnedCount;
	LastFloatingText = Text;
}

int32 AAoaCharacter::GetPotionSlotCountAndIcon(int32 SlotIndex, FString& OutIconName) const
{
	OutIconName = TEXT("none");
	if (!Inventory) { return 0; }
	int32 Count = 0; bool bIconSet = false;
	const int32 PctSrc[24] = { PotionPct[0], PotionPct[1], PotionPct[2], PotionPct[3], PotionPct[4], PotionPct[5], PotionPct[6], PotionPct[7], PotionPct[8], PotionPct[9], PotionPct[10], PotionPct[11], PotionPct[12], PotionPct[13], PotionPct[14], PotionPct[15], PotionPct[16], PotionPct[17], PotionPct[18], 0, 0, 0, 0, 0 };
	for (const FAoaItemInstance& Inst : Inventory->QuerySnapshot().Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (!Def) { continue; }
		const FAoaPotionInfo P = AoaResolvePotion(Def, PctSrc);
		if (P.Kind == EAoaPotionKind::None) { continue; }
		if (AoaPotionMatchesSlot(P.Kind, SlotIndex))
		{
			Count += FMath::Max(1, Inst.Quantity);
			if (!bIconSet) { OutIconName = AoaPotionIconForKind(P.Kind); bIconSet = true; }
		}
	}
	return Count;
}

FString AAoaCharacter::TryUsePotionSlot(int32 SlotIndex)
{
	if (bPlayerDead) { LastItemUseMessage = TEXT("Voce esta morto."); return TEXT("potion=0 detail=morto"); }
	if (!Inventory) { return TEXT("potion=0 detail=sem_inventario"); }
	if (!bGameplayCfgLoaded) { LoadGameplayConfig(); }
	const double NowP = GetNowSeconds();
	if (NowP < NextPotionUseTime) { LastItemUseMessage = TEXT("Aguarde para usar outra pocao."); return FString::Printf(TEXT("potion=0 detail=cooldown rem=%.2f"), NextPotionUseTime - NowP); }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	FGuid TargetId; bool bFound = false;
	const int32 PctSrc[24] = { PotionPct[0], PotionPct[1], PotionPct[2], PotionPct[3], PotionPct[4], PotionPct[5], PotionPct[6], PotionPct[7], PotionPct[8], PotionPct[9], PotionPct[10], PotionPct[11], PotionPct[12], PotionPct[13], PotionPct[14], PotionPct[15], PotionPct[16], PotionPct[17], PotionPct[18], 0, 0, 0, 0, 0 };
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		const FAoaPotionInfo P = AoaResolvePotion(Def, PctSrc);
		if (P.Kind == EAoaPotionKind::None) { continue; }
		if (AoaPotionMatchesSlot(P.Kind, SlotIndex)) { TargetId = Inst.InstanceId; bFound = true; break; }
	}
	if (!bFound)
	{
		static const TCHAR* Names[4] = { TEXT("HP (Q)"), TEXT("MP (W)"), TEXT("composta/SD (E)"), TEXT("antidoto (R)") };
		LastItemUseMessage = FString::Printf(TEXT("Sem pocao de %s no inventario."), Names[FMath::Clamp(SlotIndex, 0, 3)]);
		Notify(LastItemUseMessage, 2.2f);
		return FString::Printf(TEXT("potion=0 slot=%d detail=sem_pocao"), SlotIndex);
	}
	const FString Result = UseInventoryItem(TargetId);
	return FString::Printf(TEXT("potion slot=%d %s"), SlotIndex, *Result);
}

FName AAoaCharacter::GetSkillSlot(int32 SlotIndex) const
{
	return (SlotIndex >= 0 && SlotIndex < 5) ? SkillSlots[SlotIndex] : NAME_None;
}

bool AAoaCharacter::AssignSkillSlot(int32 SlotIndex, FName SkillId)
{
	if (SlotIndex < 0 || SlotIndex >= 5) { return false; }
	if (SkillId.IsNone() || !FAoaSkillRegistry::Find(SkillId)) { return false; }
	SkillSlots[SlotIndex] = SkillId;
	const FAoaSkillDef* Def = FAoaSkillRegistry::Find(SkillId);
	Notify(FString::Printf(TEXT("Skill atribuida ao slot %d: %s"), SlotIndex + 1, Def ? *Def->DisplayName.ToString() : *SkillId.ToString()), 2.2f);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Hotbar]: assign slot=%d skill=%s"), SlotIndex + 1, *SkillId.ToString());
	return true;
}

bool AAoaCharacter::SelectSkillSlot(int32 SlotIndex)
{
	if (SlotIndex < 0 || SlotIndex >= 5) { return false; }
	const FName Id = SkillSlots[SlotIndex];
	if (Id.IsNone())
	{
		Notify(FString::Printf(TEXT("Slot %d vazio - abra Skills (S), selecione a magia e clique em %d para atribuir."), SlotIndex + 1, SlotIndex + 1), 3.0f);
		return false;
	}
	SelectedSkillId = Id;
	ActiveSkillSlot = SlotIndex;
	const FAoaSkillDef* Def = FAoaSkillRegistry::Find(Id);
	Notify(FString::Printf(TEXT("Skill %d: %s (botao direito usa)"), SlotIndex + 1, Def ? *Def->DisplayName.ToString() : *Id.ToString()), 1.8f);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Hotbar]: select slot=%d skill=%s"), SlotIndex + 1, *Id.ToString());
	return true;
}

FString AAoaCharacter::GetQuickSlotSummary() const
{
	FString Out;
	static const TCHAR* Keys[4] = { TEXT("Q"), TEXT("W"), TEXT("E"), TEXT("R") };
	for (int32 i = 0; i < 4; ++i)
	{
		FString Icon; const int32 N = GetPotionSlotCountAndIcon(i, Icon);
		Out += FString::Printf(TEXT("%s=%d(%s) "), Keys[i], N, *Icon);
	}
	Out += TEXT("| skills:");
	for (int32 i = 0; i < 5; ++i) { Out += FString::Printf(TEXT(" %d=%s%s"), i + 1, SkillSlots[i].IsNone() ? TEXT("-") : *SkillSlots[i].ToString(), i == ActiveSkillSlot ? TEXT("*") : TEXT("")); }
	Out += FString::Printf(TEXT(" | selected=%s active=%d"), SelectedSkillId.IsNone() ? TEXT("-") : *SelectedSkillId.ToString(), ActiveSkillSlot + 1);
	return Out;
}

FString AAoaCharacter::GetFloatingTextSummary() const
{
	return FString::Printf(TEXT("spawned=%d active=%d last=%s"), FloatingTextSpawnedCount, FloatingTexts.Num(), LastFloatingText.IsEmpty() ? TEXT("-") : *LastFloatingText);
}

FString AAoaCharacter::GetAnimationSummary()
{
	const UAnimSequence* FlyClip = RawActClips.Find(WingFlyActIndex) ? RawActClips.Find(WingFlyActIndex)->Get() : nullptr;
	const UAnimSequence* StopFlyClip = RawActClips.Find(WingStopFlyActIndex) ? RawActClips.Find(WingStopFlyActIndex)->Get() : nullptr;
	return FString::Printf(TEXT("clip=%s state=%d temp=%d loaded=%d usingFlyClip=%d wingHover=%d safe=%d activeSlot=%d selected=%s lastSkill=%s flyAct=%d(%s) stopFlyAct=%d(%s) rawCached=%d"),
		CurrentClipName.IsEmpty() ? TEXT("-") : *CurrentClipName, (int32)AnimState, bTempAnimActive ? 1 : 0, GetLoadedClipCount(), bUsingWingFlyClip ? 1 : 0, bWingHoverMode ? 1 : 0, IsInSafeZone() ? 1 : 0,
		ActiveSkillSlot + 1, SelectedSkillId.IsNone() ? TEXT("-") : *SelectedSkillId.ToString(), LastSkillAnimName.IsEmpty() ? TEXT("-") : *LastSkillAnimName,
		WingFlyActIndex, FlyClip ? *FlyClip->GetName() : TEXT("-"), WingStopFlyActIndex, StopFlyClip ? *StopFlyClip->GetName() : TEXT("-"), RawActClips.Num());
}

FString AAoaCharacter::GetSafeZoneSummary() const
{
	const FVector Loc = GetActorLocation();
	const int32 Map = UAoaOriginalMapLibrary::FindMapAtWorld(Loc);
	int32 MX = -1, MY = -1;
	if (Map >= 0) { UAoaOriginalMapLibrary::WorldToMuTile(Map, Loc, MX, MY); }
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	return FString::Printf(TEXT("safe=%d map=%d tile=(%d,%d) loc=(%.0f,%.0f,%.0f) wings=%d hover=%d flying=%d hoverZ=%.1f speed=%.0f maxWalk=%.0f clip=%s usingFlyClip=%d"),
		IsInSafeZone() ? 1 : 0, Map, MX, MY, Loc.X, Loc.Y, Loc.Z, HasWingsEquipped() ? 1 : 0, bWingHoverMode ? 1 : 0, bFlying ? 1 : 0, CurrentWingHoverZ,
		Move ? Move->Velocity.Size2D() : 0.f, Move ? Move->MaxWalkSpeed : 0.f, CurrentClipName.IsEmpty() ? TEXT("-") : *CurrentClipName, bUsingWingFlyClip ? 1 : 0);
}

FString AAoaCharacter::GetPlayabilitySummary() const
{
	return FString::Printf(TEXT("safe=%d hover=%d anims[%s] floats[%s] quick[%s]"), IsInSafeZone() ? 1 : 0, bWingHoverMode ? 1 : 0, *const_cast<AAoaCharacter*>(this)->GetAnimationSummary(), *GetFloatingTextSummary(), *GetQuickSlotSummary());
}

void AAoaCharacter::DevSpawnFloatingText(const FString& Text, float Duration, float OffsetZ, bool bRed)
{
	SpawnFloatingText(GetActorLocation() + FVector(0.f, 0.f, OffsetZ), Text, bRed ? FLinearColor(1.f, 0.24f, 0.20f, 1.f) : FLinearColor(1.f, 0.72f, 0.22f, 1.f), FMath::Max(0.2f, Duration), true);
}

FString AAoaCharacter::DevPlayabilityCommand(const FString& Command)
{
	TArray<FString> T; Command.TrimStartAndEnd().ParseIntoArray(T, TEXT(" "), true);
	const FString Cmd = T.Num() > 0 ? T[0].ToLower() : FString();
	if (Cmd == TEXT("status")) { return GetPlayabilitySummary(); }
	if (Cmd == TEXT("safe")) { return GetSafeZoneSummary(); }
	if (Cmd == TEXT("anims")) { return GetAnimationSummary(); }
	if (Cmd == TEXT("floats")) { return GetFloatingTextSummary(); }
	if (Cmd == TEXT("potions")) { return GetQuickSlotSummary(); }
	if (Cmd == TEXT("potion") && T.Num() > 1) { return TryUsePotionSlot(FCString::Atoi(*T[1])); }
	if (Cmd == TEXT("hp")) { return TryUsePotionSlot(0); }
	if (Cmd == TEXT("mp")) { return TryUsePotionSlot(1); }
	if (Cmd == TEXT("assign") && T.Num() > 2)
	{
		const int32 Slot = FCString::Atoi(*T[1]) - 1;
		FString Id = T[2]; if (Id.IsNumeric()) { Id = FString::Printf(TEXT("mu.%s"), *T[2]); }
		return FString::Printf(TEXT("assign ok=%d | %s"), AssignSkillSlot(Slot, FName(*Id)) ? 1 : 0, *GetQuickSlotSummary());
	}
	if (Cmd == TEXT("slot") && T.Num() > 1) { return FString::Printf(TEXT("select ok=%d | %s"), SelectSkillSlot(FCString::Atoi(*T[1]) - 1) ? 1 : 0, *GetQuickSlotSummary()); }
	if (Cmd == TEXT("castslot") && T.Num() > 1) { const bool bOk = SelectSkillSlot(FCString::Atoi(*T[1]) - 1); TryUseSkillNearest(); return FString::Printf(TEXT("castslot ok=%d | %s | %s"), bOk ? 1 : 0, *GetQuickSlotSummary(), *GetFloatingTextSummary()); }
	if (Cmd == TEXT("float") && T.Num() > 1) { const float Dur = T.Num() > 2 ? FCString::Atof(*T[2]) : 3.0f; const float Z = T.Num() > 3 ? FCString::Atof(*T[3]) : 170.f; const bool bRed = T.Num() > 4 && FCString::Atoi(*T[4]) != 0; DevSpawnFloatingText(T[1], Dur, Z, bRed); return GetFloatingTextSummary(); }
	if (Cmd == TEXT("damage") && T.Num() > 1)
	{
		const int32 Dmg = FMath::Max(1, FCString::Atoi(*T[1]));
		if (Attributes) { Attributes->ApplyIncomingDamage(Dmg, FAoaCombatParams()); }
		return FString::Printf(TEXT("damage=%d | %s | %s"), Dmg, *GetFloatingTextSummary(), *const_cast<AAoaCharacter*>(this)->GetAnimationSummary());
	}
	if (Cmd == TEXT("teleport") && T.Num() > 3)
	{
		const int32 Map = FCString::Atoi(*T[1]); const int32 MX = FCString::Atoi(*T[2]); const int32 MY = FCString::Atoi(*T[3]);
		FVector Dest;
		if (!UAoaOriginalMapLibrary::MuTileToWorld(Map, MX, MY, Dest)) { return TEXT("teleport=0 invalid_map"); }
		float GroundZ = 300.f;
		if (UWorld* WW = GetWorld())
		{
			FHitResult Hit; FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaPlayabilityTp), false, this);
			if (WW->LineTraceSingleByChannel(Hit, FVector(Dest.X, Dest.Y, 4000.f), FVector(Dest.X, Dest.Y, -4000.f), ECC_Visibility, Params))
			{
				const float HalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
				GroundZ = Hit.ImpactPoint.Z + HalfH + 2.f;
			}
		}
		Dest.Z = GroundZ;
		CancelClickMove(true);
		if (UCharacterMovementComponent* Cmc = GetCharacterMovement()) { Cmc->StopMovementImmediately(); }
		SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
		return FString::Printf(TEXT("teleport=1 | %s"), *GetSafeZoneSummary());
	}
	if (Cmd == TEXT("reload")) { bGameplayCfgLoaded = false; bSafeZoneLoaded = false; LoadGameplayConfig(); EnsureSafeZonesLoaded(); return FString(TEXT("reload=ok | ")) + GetSafeZoneSummary(); }
	return GetPlayabilitySummary();
}

// ---------------------------------------------------------------- UE-CP-119: Arcana VFX (271 efeitos por classe/nome)
void AAoaCharacter::EnsureArcanaMapLoaded()
{
	if (bArcanaMapLoaded) { return; }
	bArcanaMapLoaded = true;
	for (int32 c = 0; c < 7; ++c) { ArcanaByClass[c].Reset(); }
	FString Text;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("arcana_vfx.json"));
	if (!FFileHelper::LoadFileToString(Text, *Path)) { UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[ArcanaVfx]: arcana_vfx.json ausente (%s)"), *Path); return; }
	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { return; }
	auto NumOr = [&Root](const TCHAR* K, float D) { const TSharedPtr<FJsonValue> V = Root->TryGetField(K); return (V.IsValid() && V->Type == EJson::Number) ? static_cast<float>(V->AsNumber()) : D; };
	ArcanaSizeMultiplier = FMath::Clamp(NumOr(TEXT("size_multiplier"), 1.0f), 0.1f, 5.0f);
	ArcanaBrightness = FMath::Clamp(NumOr(TEXT("brightness"), 1.0f), 0.1f, 3.0f);
	ArcanaPlaybackSpeed = FMath::Clamp(NumOr(TEXT("playback_speed"), 1.0f), 0.1f, 5.0f);
	ArcanaQuality = FMath::Clamp(static_cast<int32>(NumOr(TEXT("quality"), 2.0f)), 0, 2);
	const TSharedPtr<FJsonValue> ByV = Root->TryGetField(TEXT("by_class"));
	const TSharedPtr<FJsonObject> By = (ByV.IsValid() && ByV->Type == EJson::Object) ? ByV->AsObject() : nullptr;
	if (!By.IsValid()) { return; }
	static const TCHAR* Codes[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	int32 Total = 0;
	for (int32 c = 0; c < 7; ++c)
	{
		const TSharedPtr<FJsonValue> CV = By->TryGetField(Codes[c]);
		const TSharedPtr<FJsonObject> CO = (CV.IsValid() && CV->Type == EJson::Object) ? CV->AsObject() : nullptr;
		if (!CO.IsValid()) { continue; }
		for (const auto& Pair : CO->Values)
		{
			if (Pair.Value.IsValid() && Pair.Value->Type == EJson::String)
			{
				ArcanaByClass[c].Add(FString(Pair.Key).ToLower(), Pair.Value->AsString());
				++Total;
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ArcanaVfx]: arcana_vfx.json carregado entries=%d (%s=%d %s=%d %s=%d %s=%d %s=%d %s=%d %s=%d)"),
		Total, Codes[0], ArcanaByClass[0].Num(), Codes[1], ArcanaByClass[1].Num(), Codes[2], ArcanaByClass[2].Num(), Codes[3], ArcanaByClass[3].Num(),
		Codes[4], ArcanaByClass[4].Num(), Codes[5], ArcanaByClass[5].Num(), Codes[6], ArcanaByClass[6].Num());
}

FName AAoaCharacter::FindArcanaKeyForSkill(int32 ClassIndex, const FString& DisplayName) const
{
	if (ClassIndex < 0 || ClassIndex >= 7) { return NAME_None; }
	const FString Key = DisplayName.TrimStartAndEnd().ToLower();
	const FString* Found = ArcanaByClass[ClassIndex].Find(Key);
	return Found ? FName(**Found) : NAME_None;
}

bool AAoaCharacter::SpawnArcanaEffectByKey(const FString& Key, const FVector& CasterGround, const FRotator& Rot, const FVector& Destination, bool bUseDestination)
{
	UWorld* World = GetWorld();
	if (!World || Key.IsEmpty()) { return false; }
	static TWeakObjectPtr<UMaterialInterface> CachedMat;
	UMaterialInterface* Mat = CachedMat.Get();
	if (!Mat) { Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArcanaFX/M_ArcanaSpatial.M_ArcanaSpatial")); CachedMat = Mat; }
	const FTransform SpawnTf(Rot, CasterGround);
	AArcanaEffect* Fx = World->SpawnActorDeferred<AArcanaEffect>(AArcanaEffect::StaticClass(), SpawnTf);
	if (!Fx) { return false; }
	Fx->SkillKey = FName(*Key);
	Fx->EffectMaterial = Mat;
	Fx->bUseDestination = bUseDestination;
	Fx->Destination = Destination;
	Fx->SizeMultiplier = ArcanaSizeMultiplier;
	Fx->Brightness = ArcanaBrightness;
	Fx->PlaybackSpeed = ArcanaPlaybackSpeed;
	Fx->Quality = ArcanaQuality;
	Fx->bRepeat = false;
	Fx->bDestroyOnFinish = true;
	Fx->CullDistanceCm = 6500.f;
	UGameplayStatics::FinishSpawningActor(Fx, SpawnTf);
	return true;
}

bool AAoaCharacter::SpawnArcanaEffectForSkill(const FAoaSkillDef& Skill, AActor* Target)
{
	EnsureArcanaMapLoaded();
	const FName Key = FindArcanaKeyForSkill(CharacterClassIndex, Skill.DisplayName.ToString());
	if (Key.IsNone()) { return false; }
	UWorld* World = GetWorld();
	if (!World) { return false; }
	const FVector Loc = GetActorLocation();
	auto GroundZAt = [World, this](const FVector& P, const AActor* Ignore) -> float
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaArcanaGround), false, Ignore ? Ignore : this);
		if (Ignore) { Params.AddIgnoredActor(Ignore); }
		if (World->LineTraceSingleByChannel(Hit, P + FVector(0.f, 0.f, 100.f), P - FVector(0.f, 0.f, 6000.f), ECC_Visibility, Params)) { return Hit.ImpactPoint.Z; }
		const float HalfH = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 88.f;
		return P.Z - HalfH;
	};
	const float CasterZ = GroundZAt(Loc, this);
	const FVector CasterGround(Loc.X, Loc.Y, CasterZ);
	FVector DestGround = CasterGround + GetActorForwardVector() * 430.f;
	FRotator Rot = GetActorRotation(); Rot.Pitch = 0.f; Rot.Roll = 0.f;
	if (Target)
	{
		const FVector TL = Target->GetActorLocation();
		const float TZ = GroundZAt(TL, Target);
		DestGround = FVector(TL.X, TL.Y, TZ);
		const FVector Dir = DestGround - CasterGround;
		if (!Dir.IsNearlyZero(1.f)) { Rot = FRotator(0.f, Dir.Rotation().Yaw, 0.f); }
	}
	const bool bOk = SpawnArcanaEffectByKey(Key.ToString(), CasterGround, Rot, DestGround, Target != nullptr);
	if (bOk)
	{
		++ArcanaSpawnCount;
		ArcanaLastKey = Key.ToString();
		ArcanaLastSkill = Skill.DisplayName.ToString();
		ArcanaLastClass = CharacterClassIndex;
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ArcanaVfx]: skill=%s class=%s arcana=%s spawned=1 total=%d"), *Skill.DisplayName.ToString(), *ClassCodeFromIndex(CharacterClassIndex), *Key.ToString(), ArcanaSpawnCount);
	}
	return bOk;
}

FString AAoaCharacter::GetArcanaVfxSummary() const
{
	const_cast<AAoaCharacter*>(this)->EnsureArcanaMapLoaded();
	static const TCHAR* Codes[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	int32 Total = 0; FString Per;
	for (int32 c = 0; c < 7; ++c) { Total += ArcanaByClass[c].Num(); Per += FString::Printf(TEXT("%s%s=%d"), c == 0 ? TEXT("") : TEXT(" "), Codes[c], ArcanaByClass[c].Num()); }
	const bool bMat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ArcanaFX/M_ArcanaSpatial.M_ArcanaSpatial")) != nullptr;
	return FString::Printf(TEXT("arcana loaded=%d total=%d [%s] class=%s spawned=%d lastKey=%s lastSkill=%s size=%.2f brightness=%.2f speed=%.2f quality=%d material=%d"),
		bArcanaMapLoaded ? 1 : 0, Total, *Per, *ClassCodeFromIndex(CharacterClassIndex), ArcanaSpawnCount,
		ArcanaLastKey.IsEmpty() ? TEXT("-") : *ArcanaLastKey, ArcanaLastSkill.IsEmpty() ? TEXT("-") : *ArcanaLastSkill,
		ArcanaSizeMultiplier, ArcanaBrightness, ArcanaPlaybackSpeed, ArcanaQuality, bMat ? 1 : 0);
}

FString AAoaCharacter::DevArcanaCommand(const FString& Command)
{
	EnsureArcanaMapLoaded();
	TArray<FString> T; Command.TrimStartAndEnd().ParseIntoArray(T, TEXT(" "), true);
	const FString Cmd = T.Num() > 0 ? T[0].ToLower() : FString();
	if (Cmd == TEXT("reload")) { bArcanaMapLoaded = false; EnsureArcanaMapLoaded(); return GetArcanaVfxSummary(); }
	if (Cmd == TEXT("find") && T.Num() > 2)
	{
		const int32 CI = ClassIndexFromCode(T[1]);
		FString SkillName;
		for (int32 i = 2; i < T.Num(); ++i) { if (i > 2) { SkillName += TEXT(" "); } SkillName += T[i]; }
		const FName Key = FindArcanaKeyForSkill(CI, SkillName);
		return FString::Printf(TEXT("arcana find class=%s skill=%s key=%s"), *ClassCodeFromIndex(FMath::Clamp(CI, 0, 6)), *SkillName, Key.IsNone() ? TEXT("none") : *Key.ToString());
	}
	if (Cmd == TEXT("keys") && T.Num() > 1)
	{
		const int32 CI = ClassIndexFromCode(T[1]);
		int32 N = 0; FString Out;
		if (CI >= 0)
		{
			for (const TPair<FString, FString>& P : ArcanaByClass[CI]) { if (N < 12) { Out += FString::Printf(TEXT("%s%s=>%s"), N == 0 ? TEXT("") : TEXT("; "), *P.Key, *P.Value); } ++N; }
		}
		return FString::Printf(TEXT("arcana keys class=%s count=%d sample=[%s]"), *ClassCodeFromIndex(FMath::Clamp(CI, 0, 6)), N, *Out);
	}
	if (Cmd == TEXT("spawn") && T.Num() > 1)
	{
		const FString Key = T[1];
		const float Dist = T.Num() > 2 ? FCString::Atof(*T[2]) : 430.f;
		const FVector Loc = GetActorLocation();
		FVector Ground(Loc.X, Loc.Y, Loc.Z - 88.f);
		if (UWorld* W = GetWorld())
		{
			FHitResult Hit; FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaArcanaDevGround), false, this);
			if (W->LineTraceSingleByChannel(Hit, Loc + FVector(0.f, 0.f, 100.f), Loc - FVector(0.f, 0.f, 6000.f), ECC_Visibility, Params)) { Ground.Z = Hit.ImpactPoint.Z; }
		}
		const FVector Fwd = GetActorForwardVector();
		const FVector Dest = Ground + FVector(Fwd.X, Fwd.Y, 0.f).GetSafeNormal() * Dist;
		const bool bOk = SpawnArcanaEffectByKey(Key, Ground, FRotator(0.f, GetActorRotation().Yaw, 0.f), Dest, true);
		if (bOk) { ++ArcanaSpawnCount; ArcanaLastKey = Key; ArcanaLastSkill = TEXT("(dev)"); ArcanaLastClass = CharacterClassIndex; }
		return FString::Printf(TEXT("arcana spawn ok=%d key=%s duration=%.2f dist=%.0f | %s"), bOk ? 1 : 0, *Key, AArcanaEffect::DurationSeconds(FName(*Key)), Dist, *GetArcanaVfxSummary());
	}
	if (Cmd == TEXT("last"))
	{
		return FString::Printf(TEXT("arcana lastKey=%s lastSkill=%s spawned=%d"), ArcanaLastKey.IsEmpty() ? TEXT("-") : *ArcanaLastKey, ArcanaLastSkill.IsEmpty() ? TEXT("-") : *ArcanaLastSkill, ArcanaSpawnCount);
	}
	return GetArcanaVfxSummary();
}

void AAoaCharacter::UpdatePreviewCapture()
{
	if (!FApp::CanEverRender()) { return; }
	if (!PreviewCapture || !PreviewRenderTarget) { return; }
	const FVector Target = GetActorLocation() + FVector(0.f, 0.f, 95.f);
	const FVector CamPos = Target + GetActorForwardVector() * 360.f + FVector(0.f, 0.f, 30.f);
	PreviewCapture->SetWorldLocationAndRotation(CamPos, (Target - CamPos).Rotation(), false);
	PreviewCapture->ShowOnlyActors.Reset();
	PreviewCapture->ShowOnlyActors.Add(this);
	PreviewCapture->CaptureScene();
}

bool AAoaCharacter::IsPreviewCaptureValid() const
{
	return PreviewCapture != nullptr && PreviewRenderTarget != nullptr;
}

// ---------------------------------------------------------------- Combate (eventos -> apresentacao)
void AAoaCharacter::HandleAttackExecuted(const FAoaCombatResult& Result)
{
	LastCombatTime = GetNowSeconds();
	const bool bSkill = !Result.SkillId.IsEqual(FAoaSkillRegistry::BasicAttackId);
	if (bSkill)
	{
		// UE-CP-121: acao original de skill do player.bmd (Xulek PlayerAction 60..65/146..154/160/168/172/183..185)
		const FAoaSkillDef* Def = Combat ? Combat->FindSkill(Result.SkillId) : FAoaSkillRegistry::Find(Result.SkillId);
		UAnimSequence* SkillClip = PickSkillAnim(Def);
		if (!SkillClip) { SkillClip = AnimSkill; }
		AnimState = EAoaAnimState::Skill;
		bTempAnimActive = true;
		bUsingWingFlyClip = false;
		const float ClipLen = SkillClip ? GetClipDuration(SkillClip) : 0.3f;
		TempAnimEndTime = GetNowSeconds() + FMath::Max(0.25f, ClipLen);
		PlayClip(SkillClip, false);
		return;
	}
	// Ataque basico: sequencia original do cliente (Xulek GetGroundAttackAction): Right1 -> Left1 -> Right2 -> Left2.
	UAnimSequence* Clips[4] = { AnimAttack, AnimAttack3, AnimAttack2, AnimAttack4 };
	UAnimSequence* Clip = Clips[AttackVariant % 4];
	AttackVariant = (AttackVariant + 1) % 4;
	AnimState = EAoaAnimState::Attack;
	bTempAnimActive = true;
	bUsingWingFlyClip = false;
	const float ClipLen = Clip ? GetClipDuration(Clip) : 0.3f;
	TempAnimEndTime = GetNowSeconds() + FMath::Max(0.25f, ClipLen);
	PlayClip(Clip, false);
}

void AAoaCharacter::HandleHitImpact(AActor* Target, const FAoaCombatResult& Result)
{
	// Feedback de impacto: som autorizado de teste (SW_Aoa_TestHit, R03-P) + toast/log
	if (UWorld* World = GetWorld())
	{
		if (USoundBase* HitSound = LoadObject<USoundBase>(nullptr, TEXT("/Game/AgeOfAether/Audio/SW_Aoa_TestHit.SW_Aoa_TestHit")))
		{
			UGameplayStatics::PlaySoundAtLocation(World, HitSound, Target ? Target->GetActorLocation() : GetActorLocation(), 0.6f);
		}
	}
	if (AAoaEnemyActor* Enemy = Cast<AAoaEnemyActor>(Target))
	{
		CurrentTarget = Enemy;
		LastDamageDealt = Result.FinalDamage;
		TotalDamageDealt += Result.FinalDamage;
		LastDamageTime = GetNowSeconds();
		LastCombatTime = LastDamageTime;
		Notify(FString::Printf(TEXT("IMPACTO em %s: -%d HP%s"), *Enemy->GetEnemyDisplayName(), Result.FinalDamage, Result.bKilled ? TEXT(" (MORTO)") : TEXT("")), 2.5f);
		// UE-CP-121: numero de dano flutuante sobre o alvo (estilo cliente original; critico/excelente/duplo maiores)
		const bool bCrit = Result.bMasterCritical || Result.bMasterDoubleDamage || Result.bMasterExcellentDamage;
		const FLinearColor DmgCol = bCrit ? FLinearColor(0.35f, 0.86f, 1.0f, 1.f) : FLinearColor(1.0f, 0.72f, 0.22f, 1.f);
		FString DmgStr = FString::Printf(TEXT("%d"), Result.FinalDamage);
		if (Result.bMasterDoubleDamage) { DmgStr += TEXT("!!"); }
		else if (Result.bMasterExcellentDamage) { DmgStr += TEXT("!"); }
		const FVector HeadLoc = Enemy->GetActorLocation() + FVector(0.f, 0.f, 165.f);
		SpawnFloatingText(HeadLoc, DmgStr, DmgCol, bCrit ? 1.02 : 0.82, bCrit);
		if (Result.bKilled)
		{
			SpawnFloatingText(HeadLoc + FVector(0.f, 0.f, 26.f), TEXT("MORTO"), FLinearColor(1.0f, 0.92f, 0.55f, 1.f), 1.15, true);
		}
	}
	// VFX real do acervo (Consolidacao FASE 6): Effect/FlameStrike.bmd v12 -> FlameStrike_Act00 no impacto da habilidade.
	const bool bSkill = !Result.SkillId.IsEqual(FAoaSkillRegistry::BasicAttackId);
	if (bSkill && Target)
	{
		// UE-CP-119: efeito ArcanaFX da magia (arcana_vfx.json: classe + nome da skill -> chave Arcana)
		const FAoaSkillDef* ArcSkill = Combat ? Combat->FindSkill(Result.SkillId) : FAoaSkillRegistry::Find(Result.SkillId);
		const bool bArcanaDone = ArcSkill ? SpawnArcanaEffectForSkill(*ArcSkill, Target) : false;
		if (UWorld* World = GetWorld())
		{
			USkeletalMesh* VfxMesh = bArcanaDone ? nullptr : LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/AgeOfAether/VFX/FlameStrike/FlameStrike.FlameStrike"));
			UAnimSequence* VfxAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/AgeOfAether/VFX/FlameStrike/FlameStrike_Act00.FlameStrike_Act00"));
			if (VfxMesh)
			{
				const FVector Loc = Target->GetActorLocation();
				const FVector Dir = (Loc - GetActorLocation()).GetSafeNormal2D();
				const FRotator Rot(0.f, Dir.IsNearlyZero() ? GetActorRotation().Yaw + 90.f : Dir.Rotation().Yaw + 90.f, 0.f);
				FActorSpawnParameters P;
				P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				if (AAoaVfxEffect* Fx = World->SpawnActor<AAoaVfxEffect>(AAoaVfxEffect::StaticClass(), Loc, Rot, P))
				{
					Fx->InitEffect(VfxMesh, VfxAnim, 0.f, 1.0f);
				}
			}
		}
	}
}

void AAoaCharacter::HandleDeathEvent(AActor* DeadActor)
{
	// UE-CP-094: morte de outro personagem (PvP real) -> reporta ao GameServer para pontuar a guerra de guilda
	if (AAoaCharacter* Victim = Cast<AAoaCharacter>(DeadActor))
	{
		if (Victim != this)
		{
			ReportPvpKill(Victim);
		}
	}
	Notify(TEXT("ALVO DERROTADO - evento de morte emitido (U07)"), 3.5f);
}

FString AAoaCharacter::GetPvpName() const
{
	if (Social && !Social->GetPlayerName().IsEmpty()) { return Social->GetPlayerName(); }
	return GetName();
}

bool AAoaCharacter::SetPvpName(const FString& InName)
{
	if (!Social) { return false; }
	Social->SetPlayerName(InName);
	return Social->GetPlayerName().Equals(InName, ESearchCase::IgnoreCase);
}

FString AAoaCharacter::GetPvpSummary() const
{
	return FString::Printf(TEXT("pvpName=%s pvpKills=%d last=%s"), *GetPvpName(), PvpKillCount, *LastPvpKillResult);
}

bool AAoaCharacter::CanDealPvpDamageTo(const AAoaCharacter* Victim, FString* OutReason) const
{
	// UE-CP-109: checagem previa ao dano PvP (Attack.cpp CheckValidTarget/PKZone.cpp) via GameServer.
	if (!Victim || Victim == this)
	{
		if (OutReason) { *OutReason = TEXT("nao_pvp"); }
		return true;
	}
	int32 MuMap = -1, MuX = -1, MuY = -1;
	const FVector Loc = GetActorLocation();
	const int32 FoundMap = UAoaOriginalMapLibrary::FindMapAtWorld(Loc);
	if (FoundMap >= 0)
	{
		MuMap = FoundMap;
		int32 Tx = 128, Ty = 128;
		if (UAoaOriginalMapLibrary::WorldToMuTile(FoundMap, Loc, Tx, Ty)) { MuX = Tx; MuY = Ty; }
	}
	if (const UWorld* W = GetWorld())
	{
		if (const UAoaGameServerSubsystem* GS = W->GetSubsystem<UAoaGameServerSubsystem>())
		{
			FString Reason;
			const bool bOk = GS->CanPvpAttack(GetPvpName(), Victim->GetPvpName(), MuMap, MuX, MuY, Reason);
			if (OutReason) { *OutReason = FString::Printf(TEXT("map=%d x=%d y=%d %s"), MuMap, MuX, MuY, *Reason); }
			return bOk;
		}
	}
	if (OutReason) { *OutReason = TEXT("gameserver_ausente"); }
	return true;
}

void AAoaCharacter::ReportPvpKill(AAoaCharacter* Victim)
{
	if (!Victim || Victim == this) { return; }
	const FString KillerName = GetPvpName();
	const FString VictimName = Victim->GetPvpName();
	++PvpKillCount;
	UWorld* W = GetWorld();
	if (UAoaGameServerSubsystem* GS = W ? W->GetSubsystem<UAoaGameServerSubsystem>() : nullptr)
	{
		// UE-CP-101: regras de PK/duelo/area segura (gObjPlayerKiller/PKZone/Duel) com a posicao MU real do combate
		int32 MuMap = -1, MuX = -1, MuY = -1;
		const FVector Loc = GetActorLocation();
		const int32 FoundMap = UAoaOriginalMapLibrary::FindMapAtWorld(Loc);
		if (FoundMap >= 0)
		{
			MuMap = FoundMap;
			int32 Tx = 128, Ty = 128;
			if (UAoaOriginalMapLibrary::WorldToMuTile(FoundMap, Loc, Tx, Ty)) { MuX = Tx; MuY = Ty; }
		}
		// UE-CP-097: alem da guerra de guilda (0x64), a morte PvP pontua Gens (UserDieProc: familia rival)
		LastPvpKillResult = GS->AwardGuildWarKill(KillerName, VictimName) + TEXT(" || ") + GS->AwardGensKill(KillerName, VictimName) + TEXT(" || ") + GS->ApplyPvpKill(KillerName, VictimName, MuMap, MuX, MuY);
	}
	else
	{
		LastPvpKillResult = FString::Printf(TEXT("guildwarkill=0 reason=gameserver_ausente killer=%s victim=%s"), *KillerName, *VictimName);
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[PvP]: kill #%d %s -> %s | %s"), PvpKillCount, *KillerName, *VictimName, *LastPvpKillResult);
	Notify(FString::Printf(TEXT("PvP: %s derrotou %s | %s"), *KillerName, *VictimName, *LastPvpKillResult), 4.0f);
}

// ---------------------------------------------------------------- UI / foco
bool AAoaCharacter::IsInputModeGameAndUI() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	return PC && PC->bShowMouseCursor && IsAnyOverlayOpen();
}

bool AAoaCharacter::IsMouseCursorShown() const
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	return PC ? PC->bShowMouseCursor : false;
}

void AAoaCharacter::ToggleInventory()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport()) { CloseInventory(); return; }
	CloseAllOverlays();
	if (!ClassicInventoryWidget)
	{
		ClassicInventoryWidget = CreateWidget<UAoaClassicInventoryWidget>(PC);
		if (!ClassicInventoryWidget) { return; }
		ClassicInventoryWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseInventory);
	}
	if (UWorld* WW = GetWorld())
	{
		if (UAoaExpandedInventorySubsystem* Ex = WW->GetSubsystem<UAoaExpandedInventorySubsystem>()) { Ex->ApplyToCharacter(this); }
	}
	ClassicInventoryWidget->SetContext(this, Inventory, Equipment, Wallet);
	PresentPanel(ClassicInventoryWidget, 106);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: inventario original Season 6 ABERTO (V)"));
}

void AAoaCharacter::CloseInventory()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->RemoveFromParent(); }
	if (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport()) { ClassicInventoryWidget->RemoveFromParent(); }
	if (PC)
	{
		ApplyGameplayInputMode();
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: inventario FECHADO - foco de gameplay com cursor restaurado"));
}

AAoaMerchantActor* AAoaCharacter::FindNearestMerchant(float MaxDistance) const
{
	AAoaMerchantActor* Best = nullptr;
	double BestDist = static_cast<double>(MaxDistance);
	for (TActorIterator<AAoaMerchantActor> It(GetWorld()); It; ++It)
	{
		if (It->IsTeleporter()) { continue; }
		const double D = FVector::Dist(GetActorLocation(), It->GetActorLocation());
		if (D <= BestDist) { BestDist = D; Best = *It; }
	}
	return Best;
}

void AAoaCharacter::ToggleMerchant()
{
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport()))
	{
		CloseMerchant();
		return;
	}
	AAoaMerchantActor* MerchantActor = FindNearestMerchant();
	if (!MerchantActor || !MerchantActor->GetMerchant())
	{
		Notify(TEXT("Nenhum comerciante por perto"), 2.5f);
		return;
	}
	OpenMerchantWindow(MerchantActor);
}

void AAoaCharacter::OpenMerchantWindow(AAoaMerchantActor* MerchantActor)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !MerchantActor || !MerchantActor->GetMerchant()) { return; }
	if (MerchantWidget && MerchantWidget->IsInViewport()) { CloseMerchant(); }
	if (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport()) { CloseMerchant(); }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { CloseEventInstancePanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (ClientCharacterWidget && ClientCharacterWidget->IsInViewport()) { CloseCharacterPanel(); }
	if (ClientFriendsWidget && ClientFriendsWidget->IsInViewport()) { CloseClientFriendsPanel(); }
	if (ClientMenuWidget && ClientMenuWidget->IsInViewport()) { CloseClientMenuPanel(); }
	if (NpcDialogWidget && NpcDialogWidget->IsInViewport()) { CloseNpcDialog(); }
	OpenMerchant = MerchantActor;
	if (!ClassicMerchantWidget)
	{
		ClassicMerchantWidget = CreateWidget<UAoaClassicMerchantWidget>(PC);
		if (!ClassicMerchantWidget) { return; }
		ClassicMerchantWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseMerchant);
	}
	ClassicMerchantWidget->SetContext(this, MerchantActor, MerchantActor->GetMerchant(), Wallet, Inventory, Equipment);
	PresentPanel(ClassicMerchantWidget, 105);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: loja original Season 6 ABERTA (%s)"), *MerchantActor->GetMerchantDisplayName());
}

void AAoaCharacter::CloseMerchant()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (MerchantWidget && MerchantWidget->IsInViewport()) { MerchantWidget->RemoveFromParent(); }
	if (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport()) { ClassicMerchantWidget->RemoveFromParent(); }
	OpenMerchant = nullptr;
	if (PC && !((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())))
	{
		ApplyGameplayInputMode();
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: loja FECHADA - foco de gameplay com cursor restaurado"));
}

// ---------------------------------------------------------------- U10: Agenda/Eventos (J), Social/Chat (K), Troca (T)
void AAoaCharacter::ToggleEventPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); return; }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (!EventWidget)
	{
		EventWidget = CreateWidget<UAoaEventWidget>(PC);
		if (!EventWidget) { return; }
		EventWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseEventPanel);
	}
	EventWidget->SetContext(this);
	PresentPanel(EventWidget, 108);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U10]: Agenda de Eventos ABERTA (J)"));
}

void AAoaCharacter::CloseEventPanel()
{
	if (EventWidget && EventWidget->IsInViewport()) { EventWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U10]: Agenda de Eventos FECHADA"));
}

void AAoaCharacter::ToggleEventInstancePanel()
{
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { CloseEventInstancePanel(); return; }
	OpenEventInstancePanel(nullptr);
}

void AAoaCharacter::OpenEventInstancePanel(AAoaEventPortalActor* InPortal)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (!EventInstanceWidget)
	{
		EventInstanceWidget = CreateWidget<UAoaEventInstanceWidget>(PC);
		if (!EventInstanceWidget) { return; }
		EventInstanceWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseEventInstancePanel);
	}
	EventInstanceWidget->SetContext(this, InPortal);
	if (!EventInstanceWidget->IsInViewport()) { PresentPanel(EventInstanceWidget, 108); }
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[EventPortal]: painel de instancias ABERTO portal=%s"), InPortal ? *InPortal->GetPortalTitle() : TEXT("global"));
}

void AAoaCharacter::CloseEventInstancePanel()
{
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { EventInstanceWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[EventPortal]: painel de instancias FECHADO"));
}

UAoaEventInstanceWidget* AAoaCharacter::GetEventInstanceWidget() const { return EventInstanceWidget; }

void AAoaCharacter::ToggleSocialPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); return; }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (!SocialWidget)
	{
		SocialWidget = CreateWidget<UAoaSocialWidget>(PC);
		if (!SocialWidget) { return; }
		SocialWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseSocialPanel);
	}
	SocialWidget->SetContext(this);
	PresentPanel(SocialWidget, 108);
	if (Social) { Social->MarkChannelRead(EAoaChatChannel::System); }
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U10]: painel Social/Chat ABERTO (K)"));
}

void AAoaCharacter::CloseSocialPanel()
{
	if (SocialWidget && SocialWidget->IsInViewport()) { SocialWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U10]: painel Social/Chat FECHADO"));
}

void AAoaCharacter::ToggleTradePanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); return; }
	CloseAllOverlays();
	if (Trade && !Trade->IsOpen() && !bPlayerDead)
	{
		// Parceiro local sintetico (OFFLINE): holdings e oferta inicial de demonstracao (sem rede/SQL).
		TArray<FAoaSecurePartnerItem> Holdings;
		FAoaSecurePartnerItem FragA; FragA.DefinitionId = TEXT("aoa.frag.ardosia"); FragA.Quantity = 2; Holdings.Add(FragA);
		FAoaSecurePartnerItem Sword; Sword.DefinitionId = TEXT("aoa.espada.aco"); Sword.Quantity = 1; Holdings.Add(Sword);
		const FAoaSecureTradeResult OpenRes = Trade->OpenTrade(TEXT("Mercador Viajante"), 200, Holdings);
		if (OpenRes.bSuccess)
		{
			TArray<FAoaSecurePartnerItem> Offer;
			FAoaSecurePartnerItem FragOffer; FragOffer.DefinitionId = TEXT("aoa.frag.ardosia"); FragOffer.Quantity = 1; Offer.Add(FragOffer);
			Trade->SetPartnerOffer(60, Offer);
		}
	}
	if (!ClassicTradeWidget)
	{
		ClassicTradeWidget = CreateWidget<UAoaClassicTradeWidget>(PC);
		if (!ClassicTradeWidget) { return; }
		ClassicTradeWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseTradePanel);
	}
	ClassicTradeWidget->SetContext(this, Trade, Inventory, Wallet);
	PresentPanel(ClassicTradeWidget, 108);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: painel de Troca original Season 6 ABERTO (T)"));
}

void AAoaCharacter::CloseTradePanel()
{
	if (Trade && Trade->IsOpen()) { Trade->CancelTrade(); }
	if (TradeWidget && TradeWidget->IsInViewport()) { TradeWidget->RemoveFromParent(); }
	if (ClassicTradeWidget && ClassicTradeWidget->IsInViewport()) { ClassicTradeWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: painel de Troca FECHADO (troca cancelada se aberta)"));
}

UAoaInventoryComponent* AAoaCharacter::GetInventory() const { return Inventory; }
UAoaEquipmentComponent* AAoaCharacter::GetEquipment() const { return Equipment; }
UAoaAttributeComponent* AAoaCharacter::GetAttributes() const { return Attributes; }
UAoaCombatComponent* AAoaCharacter::GetCombat() const { return Combat; }
UAoaWalletComponent* AAoaCharacter::GetWallet() const { return Wallet; }
UAoaSocialComponent* AAoaCharacter::GetSocial() const { return Social; }
UAoaTradeComponent* AAoaCharacter::GetTrade() const { return Trade; }
UAoaInventoryWidget* AAoaCharacter::GetInventoryWidget() const { return InventoryWidget; }
UAoaClassicInventoryWidget* AAoaCharacter::GetClassicInventoryWidget() const { return ClassicInventoryWidget; }
UAoaClassicMerchantWidget* AAoaCharacter::GetClassicMerchantWidget() const { return ClassicMerchantWidget; }
UAoaMerchantWidget* AAoaCharacter::GetMerchantWidget() const { return MerchantWidget; }
UAoaEventWidget* AAoaCharacter::GetEventWidget() const { return EventWidget; }
UAoaSocialWidget* AAoaCharacter::GetSocialWidget() const { return SocialWidget; }
UAoaTradeWidget* AAoaCharacter::GetTradeWidget() const { return TradeWidget; }
UAoaClassicTradeWidget* AAoaCharacter::GetClassicTradeWidget() const { return ClassicTradeWidget; }
UAoaStatusWidget* AAoaCharacter::GetStatusWidget() const { return StatusWidget; }

void AAoaCharacter::ToggleStatusPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); return; }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (!StatusWidget)
	{
		StatusWidget = CreateWidget<UAoaStatusWidget>(PC);
		if (!StatusWidget) { return; }
		StatusWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseStatusPanel);
	}
	StatusWidget->SetContext(this);
	PresentPanel(StatusWidget, 108);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[UI]: Janela de Status ABERTA (V)"));
}

void AAoaCharacter::CloseStatusPanel()
{
	if (StatusWidget && StatusWidget->IsInViewport()) { StatusWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[UI]: Janela de Status FECHADA"));
}

// ---------------------------------------------------------------- Cliente original OGOCX: janelas classicas
void AAoaCharacter::ToggleCharacterPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientCharacterWidget && ClientCharacterWidget->IsInViewport()) { CloseCharacterPanel(); return; }
	CloseAllOverlays();
	if (!ClientCharacterWidget)
	{
		ClientCharacterWidget = CreateWidget<UAoaClientCharacterWidget>(PC);
		if (!ClientCharacterWidget) { return; }
		ClientCharacterWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseCharacterPanel);
	}
	ClientCharacterWidget->SetContext(this);
	PresentPanel(ClientCharacterWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Personagem/Status ABERTA (C)"));
}

void AAoaCharacter::CloseCharacterPanel()
{
	if (ClientCharacterWidget && ClientCharacterWidget->IsInViewport()) { ClientCharacterWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

void AAoaCharacter::ToggleClientFriendsPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientFriendsWidget && ClientFriendsWidget->IsInViewport()) { CloseClientFriendsPanel(); return; }
	CloseAllOverlays();
	if (!ClientFriendsWidget)
	{
		ClientFriendsWidget = CreateWidget<UAoaClientFriendsWidget>(PC);
		if (!ClientFriendsWidget) { return; }
		ClientFriendsWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientFriendsPanel);
	}
	ClientFriendsWidget->SetContext(this);
	PresentPanel(ClientFriendsWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela My Friend ABERTA (F)"));
}

void AAoaCharacter::CloseClientFriendsPanel()
{
	if (ClientFriendsWidget && ClientFriendsWidget->IsInViewport()) { ClientFriendsWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

void AAoaCharacter::ToggleClientMenuPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientMenuWidget && ClientMenuWidget->IsInViewport())
	{
		if (ClientMenuWidget->IsOptionsMode()) { ClientMenuWidget->OpenMode(false); return; }
		CloseClientMenuPanel();
		return;
	}
	// menu pode sobrepor o jogo; fecha paineis que capturam foco
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { CloseEventInstancePanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (ClientCharacterWidget && ClientCharacterWidget->IsInViewport()) { CloseCharacterPanel(); }
	if (ClientFriendsWidget && ClientFriendsWidget->IsInViewport()) { CloseClientFriendsPanel(); }
	if (NpcDialogWidget && NpcDialogWidget->IsInViewport()) { CloseNpcDialog(); }
	if (!ClientMenuWidget)
	{
		ClientMenuWidget = CreateWidget<UAoaClientMenuWidget>(PC);
		if (!ClientMenuWidget) { return; }
		ClientMenuWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientMenuPanel);
	}
	ClientMenuWidget->SetContext(this, Cast<AAoaGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr));
	ClientMenuWidget->OpenMode(false);
	PresentPanel(ClientMenuWidget, 112);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: menu do sistema ABERTO (U)"));
}

void AAoaCharacter::OpenClientOptionsPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientMenuWidget && ClientMenuWidget->IsInViewport() && ClientMenuWidget->IsOptionsMode()) { CloseClientMenuPanel(); return; }
	if (ClientMenuWidget && ClientMenuWidget->IsInViewport()) { ClientMenuWidget->OpenMode(true); return; }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { CloseEventInstancePanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (ClientCharacterWidget && ClientCharacterWidget->IsInViewport()) { CloseCharacterPanel(); }
	if (ClientFriendsWidget && ClientFriendsWidget->IsInViewport()) { CloseClientFriendsPanel(); }
	if (NpcDialogWidget && NpcDialogWidget->IsInViewport()) { CloseNpcDialog(); }
	if (!ClientMenuWidget)
	{
		ClientMenuWidget = CreateWidget<UAoaClientMenuWidget>(PC);
		if (!ClientMenuWidget) { return; }
		ClientMenuWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientMenuPanel);
	}
	ClientMenuWidget->SetContext(this, Cast<AAoaGameMode>(GetWorld() ? GetWorld()->GetAuthGameMode() : nullptr));
	ClientMenuWidget->OpenMode(true);
	PresentPanel(ClientMenuWidget, 112);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela de Opcoes ABERTA (Esc)"));
}

void AAoaCharacter::CloseClientMenuPanel()
{
	if (ClientMenuWidget && ClientMenuWidget->IsInViewport()) { ClientMenuWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

void AAoaCharacter::OpenNpcDialog(AAoaMerchantActor* MerchantActor)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !MerchantActor) { return; }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { CloseEventInstancePanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (ClientCharacterWidget && ClientCharacterWidget->IsInViewport()) { CloseCharacterPanel(); }
	if (ClientFriendsWidget && ClientFriendsWidget->IsInViewport()) { CloseClientFriendsPanel(); }
	if (ClientMenuWidget && ClientMenuWidget->IsInViewport()) { CloseClientMenuPanel(); }
	OpenMerchant = MerchantActor;
	if (!NpcDialogWidget)
	{
		NpcDialogWidget = CreateWidget<UAoaClientNpcDialogWidget>(PC);
		if (!NpcDialogWidget) { return; }
		NpcDialogWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseNpcDialog);
	}
	NpcDialogWidget->SetContext(this, MerchantActor);
	PresentPanel(NpcDialogWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: dialogo de NPC ABERTO (%s)"), *MerchantActor->GetMerchantDisplayName());
}

void AAoaCharacter::CloseNpcDialog()
{
	if (NpcDialogWidget && NpcDialogWidget->IsInViewport()) { NpcDialogWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

void AAoaCharacter::CloseAllOverlays()
{
	if ((MerchantWidget && MerchantWidget->IsInViewport()) || (ClassicMerchantWidget && ClassicMerchantWidget->IsInViewport())) { CloseMerchant(); }
	if ((InventoryWidget && InventoryWidget->IsInViewport()) || (ClassicInventoryWidget && ClassicInventoryWidget->IsInViewport())) { CloseInventory(); }
	if (StatusWidget && StatusWidget->IsInViewport()) { CloseStatusPanel(); }
	if (EventWidget && EventWidget->IsInViewport()) { CloseEventPanel(); }
	if (EventInstanceWidget && EventInstanceWidget->IsInViewport()) { CloseEventInstancePanel(); }
	if (SocialWidget && SocialWidget->IsInViewport()) { CloseSocialPanel(); }
	if ((TradeWidget && TradeWidget->IsInViewport()) || (ClassicTradeWidget && ClassicTradeWidget->IsInViewport())) { CloseTradePanel(); }
	if (ClientCharacterWidget && ClientCharacterWidget->IsInViewport()) { CloseCharacterPanel(); }
	if (ClientFriendsWidget && ClientFriendsWidget->IsInViewport()) { CloseClientFriendsPanel(); }
	if (ClientMenuWidget && ClientMenuWidget->IsInViewport()) { CloseClientMenuPanel(); }
	if (NpcDialogWidget && NpcDialogWidget->IsInViewport()) { CloseNpcDialog(); }
	if (ClientPartyWidget && ClientPartyWidget->IsInViewport()) { CloseClientPartyPanel(); }
	if (ClientGuildWidget && ClientGuildWidget->IsInViewport()) { CloseClientGuildPanel(); }
	if (ClientSkillsWidget && ClientSkillsWidget->IsInViewport()) { CloseClientSkillsPanel(); }
	if (ClientQuestWidget && ClientQuestWidget->IsInViewport()) { CloseClientQuestPanel(); }
	if (ClassicShopWidget && ClassicShopWidget->IsInViewport()) { CloseClassicShopPanel(); }
	if (ClassicChaosMixWidget && ClassicChaosMixWidget->IsInViewport()) { CloseClientChaosMixPanel(); }
	if (ClassicJewelsWidget && ClassicJewelsWidget->IsInViewport()) { CloseClientJewelsPanel(); }
	if (ClassicWarpWidget && ClassicWarpWidget->IsInViewport()) { CloseClientWarpPanel(); }
	if (ClassicQuestChainWidget && ClassicQuestChainWidget->IsInViewport()) { CloseClientQuestChainPanel(); }
	if (ClassicCashShopWidget && ClassicCashShopWidget->IsInViewport()) { CloseClientCashShopPanel(); }
	if (ClassicGensWidget && ClassicGensWidget->IsInViewport()) { CloseClientGensPanel(); }
	if (ClassicNpcTalkWidget && ClassicNpcTalkWidget->IsInViewport()) { CloseNpcTalkPanel(); }
	if (ClassicExpandedInventoryWidget && ClassicExpandedInventoryWidget->IsInViewport()) { CloseClientExpandedInventoryPanel(); }
	if (ClassicWarehouseWidget && ClassicWarehouseWidget->IsInViewport()) { CloseClientWarehousePanel(); }
	if (ClassicMasterTreeWidget && ClassicMasterTreeWidget->IsInViewport()) { CloseClientMasterTreePanel(); }
	if (ClassicConfigEditorWidget && ClassicConfigEditorWidget->IsInViewport()) { CloseClientConfigEditorPanel(); }
}

void AAoaCharacter::ToggleClientPartyPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientPartyWidget && ClientPartyWidget->IsInViewport()) { CloseClientPartyPanel(); return; }
	CloseAllOverlays();
	if (!ClientPartyWidget)
	{
		ClientPartyWidget = CreateWidget<UAoaClientPartyWidget>(PC);
		if (!ClientPartyWidget) { return; }
		ClientPartyWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientPartyPanel);
	}
	ClientPartyWidget->SetContext(this);
	PresentPanel(ClientPartyWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Party ABERTA (P)"));
}

void AAoaCharacter::CloseClientPartyPanel()
{
	if (ClientPartyWidget && ClientPartyWidget->IsInViewport()) { ClientPartyWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClientPartyWidget* AAoaCharacter::GetClientPartyWidget() const { return ClientPartyWidget; }

void AAoaCharacter::ToggleClientGuildPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientGuildWidget && ClientGuildWidget->IsInViewport()) { CloseClientGuildPanel(); return; }
	CloseAllOverlays();
	if (!ClientGuildWidget)
	{
		ClientGuildWidget = CreateWidget<UAoaClientGuildWidget>(PC);
		if (!ClientGuildWidget) { return; }
		ClientGuildWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientGuildPanel);
	}
	ClientGuildWidget->SetContext(this);
	PresentPanel(ClientGuildWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Guild ABERTA (G)"));
}

void AAoaCharacter::CloseClientGuildPanel()
{
	if (ClientGuildWidget && ClientGuildWidget->IsInViewport()) { ClientGuildWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClientGuildWidget* AAoaCharacter::GetClientGuildWidget() const { return ClientGuildWidget; }

void AAoaCharacter::ToggleClientSkillsPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientSkillsWidget && ClientSkillsWidget->IsInViewport()) { CloseClientSkillsPanel(); return; }
	CloseAllOverlays();
	if (!ClientSkillsWidget)
	{
		ClientSkillsWidget = CreateWidget<UAoaClientSkillsWidget>(PC);
		if (!ClientSkillsWidget) { return; }
		ClientSkillsWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientSkillsPanel);
	}
	ClientSkillsWidget->SetContext(this);
	PresentPanel(ClientSkillsWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Skills ABERTA (S)"));
}

void AAoaCharacter::CloseClientSkillsPanel()
{
	if (ClientSkillsWidget && ClientSkillsWidget->IsInViewport()) { ClientSkillsWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClientSkillsWidget* AAoaCharacter::GetClientSkillsWidget() const { return ClientSkillsWidget; }

void AAoaCharacter::ToggleClientQuestPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClientQuestWidget && ClientQuestWidget->IsInViewport()) { CloseClientQuestPanel(); return; }
	CloseAllOverlays();
	if (!ClientQuestWidget)
	{
		ClientQuestWidget = CreateWidget<UAoaClientQuestWidget>(PC);
		if (!ClientQuestWidget) { return; }
		ClientQuestWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientQuestPanel);
	}
	ClientQuestWidget->SetContext(this);
	PresentPanel(ClientQuestWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Quest/Missoes ABERTA (Y)"));
}

void AAoaCharacter::CloseClientQuestPanel()
{
	if (ClientQuestWidget && ClientQuestWidget->IsInViewport()) { ClientQuestWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClientQuestWidget* AAoaCharacter::GetClientQuestWidget() const { return ClientQuestWidget; }

void AAoaCharacter::ToggleClassicShopPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicShopWidget && ClassicShopWidget->IsInViewport()) { CloseClassicShopPanel(); return; }
	CloseAllOverlays();
	if (!ClassicShopWidget)
	{
		ClassicShopWidget = CreateWidget<UAoaClassicShopWidget>(PC);
		if (!ClassicShopWidget) { return; }
		ClassicShopWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClassicShopPanel);
	}
	ClassicShopWidget->SetContext(this, Inventory, Wallet);
	PresentPanel(ClassicShopWidget, 110);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: MU Item Shop ABERTO (X)"));
}

void AAoaCharacter::CloseClassicShopPanel()
{
	if (ClassicShopWidget && ClassicShopWidget->IsInViewport()) { ClassicShopWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicShopWidget* AAoaCharacter::GetClassicShopWidget() const { return ClassicShopWidget; }

void AAoaCharacter::ToggleClientChaosMixPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicChaosMixWidget && ClassicChaosMixWidget->IsInViewport()) { CloseClientChaosMixPanel(); return; }
	CloseAllOverlays();
	if (!ClassicChaosMixWidget)
	{
		ClassicChaosMixWidget = CreateWidget<UAoaClassicChaosMixWidget>(PC);
		if (!ClassicChaosMixWidget) { return; }
		ClassicChaosMixWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientChaosMixPanel);
	}
	ClassicChaosMixWidget->SetContext(this);
	PresentPanel(ClassicChaosMixWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: Chaos Machine / Item Mix ABERTA (M)"));
}

void AAoaCharacter::CloseClientChaosMixPanel()
{
	if (ClassicChaosMixWidget && ClassicChaosMixWidget->IsInViewport()) { ClassicChaosMixWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicChaosMixWidget* AAoaCharacter::GetClassicChaosMixWidget() const { return ClassicChaosMixWidget; }

void AAoaCharacter::ToggleClientJewelsPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicJewelsWidget && ClassicJewelsWidget->IsInViewport()) { CloseClientJewelsPanel(); return; }
	CloseAllOverlays();
	if (!ClassicJewelsWidget)
	{
		ClassicJewelsWidget = CreateWidget<UAoaClassicJewelsWidget>(PC);
		if (!ClassicJewelsWidget) { return; }
		ClassicJewelsWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientJewelsPanel);
	}
	ClassicJewelsWidget->SetContext(this);
	PresentPanel(ClassicJewelsWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Jewels / Opcoes ABERTA (F4)"));
}

void AAoaCharacter::CloseClientJewelsPanel()
{
	if (ClassicJewelsWidget && ClassicJewelsWidget->IsInViewport()) { ClassicJewelsWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicJewelsWidget* AAoaCharacter::GetClassicJewelsWidget() const { return ClassicJewelsWidget; }

void AAoaCharacter::ToggleClientWarpPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicWarpWidget && ClassicWarpWidget->IsInViewport()) { CloseClientWarpPanel(); return; }
	CloseAllOverlays();
	if (!ClassicWarpWidget)
	{
		ClassicWarpWidget = CreateWidget<UAoaClassicWarpWidget>(PC);
		if (!ClassicWarpWidget) { return; }
		ClassicWarpWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientWarpPanel);
	}
	ClassicWarpWidget->SetContext(this);
	PresentPanel(ClassicWarpWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Warp / Viagem ABERTA (B)"));
}

void AAoaCharacter::CloseClientWarpPanel()
{
	if (ClassicWarpWidget && ClassicWarpWidget->IsInViewport()) { ClassicWarpWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicWarpWidget* AAoaCharacter::GetClassicWarpWidget() const { return ClassicWarpWidget; }

void AAoaCharacter::ToggleClientQuestChainPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicQuestChainWidget && ClassicQuestChainWidget->IsInViewport()) { CloseClientQuestChainPanel(); return; }
	CloseAllOverlays();
	if (!ClassicQuestChainWidget)
	{
		ClassicQuestChainWidget = CreateWidget<UAoaClassicQuestChainWidget>(PC);
		if (!ClassicQuestChainWidget) { return; }
		ClassicQuestChainWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientQuestChainPanel);
	}
	ClassicQuestChainWidget->SetContext(this);
	PresentPanel(ClassicQuestChainWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Ordens de Marlon / Quests ABERTA (O)"));
}

void AAoaCharacter::CloseClientQuestChainPanel()
{
	if (ClassicQuestChainWidget && ClassicQuestChainWidget->IsInViewport()) { ClassicQuestChainWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicQuestChainWidget* AAoaCharacter::GetClassicQuestChainWidget() const { return ClassicQuestChainWidget; }

void AAoaCharacter::ToggleClientCashShopPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicCashShopWidget && ClassicCashShopWidget->IsInViewport()) { CloseClientCashShopPanel(); return; }
	CloseAllOverlays();
	if (!ClassicCashShopWidget)
	{
		ClassicCashShopWidget = CreateWidget<UAoaClassicCashShopWidget>(PC);
		if (!ClassicCashShopWidget) { return; }
		ClassicCashShopWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientCashShopPanel);
	}
	ClassicCashShopWidget->SetContext(this);
	PresentPanel(ClassicCashShopWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: MU Cash Shop original ABERTO (X)"));
}

void AAoaCharacter::CloseClientCashShopPanel()
{
	if (ClassicCashShopWidget && ClassicCashShopWidget->IsInViewport()) { ClassicCashShopWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicCashShopWidget* AAoaCharacter::GetClassicCashShopWidget() const { return ClassicCashShopWidget; }

void AAoaCharacter::ToggleClientGensPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicGensWidget && ClassicGensWidget->IsInViewport()) { CloseClientGensPanel(); return; }
	CloseAllOverlays();
	if (!ClassicGensWidget)
	{
		ClassicGensWidget = CreateWidget<UAoaClassicGensWidget>(PC);
		if (!ClassicGensWidget) { return; }
		ClassicGensWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientGensPanel);
	}
	ClassicGensWidget->SetContext(this);
	PresentPanel(ClassicGensWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: janela Gens System ABERTA (F3)"));
}

void AAoaCharacter::CloseClientGensPanel()
{
	if (ClassicGensWidget && ClassicGensWidget->IsInViewport()) { ClassicGensWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicGensWidget* AAoaCharacter::GetClassicGensWidget() const { return ClassicGensWidget; }

void AAoaCharacter::OpenNpcTalkPanel(int32 NpcClass)
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || NpcClass <= 0) { return; }
	CloseAllOverlays();
	if (!ClassicNpcTalkWidget)
	{
		ClassicNpcTalkWidget = CreateWidget<UAoaClassicNpcTalkWidget>(PC);
		if (!ClassicNpcTalkWidget) { return; }
		ClassicNpcTalkWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseNpcTalkPanel);
	}
	ClassicNpcTalkWidget->SetContext(this, NpcClass);
	PresentPanel(ClassicNpcTalkWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: dialogo NpcTalk ABERTO (classe %d)"), NpcClass);
	if (UWorld* W = GetWorld())
	{
		if (UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>())
		{
			GC->RequestNpcTalk(NpcClass);
		}
	}
}

void AAoaCharacter::CloseNpcTalkPanel()
{
	if (ClassicNpcTalkWidget && ClassicNpcTalkWidget->IsInViewport()) { ClassicNpcTalkWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicNpcTalkWidget* AAoaCharacter::GetClassicNpcTalkWidget() const { return ClassicNpcTalkWidget; }

void AAoaCharacter::ToggleClientExpandedInventoryPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicExpandedInventoryWidget && ClassicExpandedInventoryWidget->IsInViewport()) { CloseClientExpandedInventoryPanel(); return; }
	CloseAllOverlays();
	if (!ClassicExpandedInventoryWidget)
	{
		ClassicExpandedInventoryWidget = CreateWidget<UAoaClassicExpandedInventoryWidget>(PC);
		if (!ClassicExpandedInventoryWidget) { return; }
		ClassicExpandedInventoryWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientExpandedInventoryPanel);
	}
	ClassicExpandedInventoryWidget->SetContext(this);
	PresentPanel(ClassicExpandedInventoryWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: Inventario Expandido ABERTO (K)"));
}

void AAoaCharacter::CloseClientExpandedInventoryPanel()
{
	if (ClassicExpandedInventoryWidget && ClassicExpandedInventoryWidget->IsInViewport()) { ClassicExpandedInventoryWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicExpandedInventoryWidget* AAoaCharacter::GetClassicExpandedInventoryWidget() const { return ClassicExpandedInventoryWidget; }

void AAoaCharacter::ToggleClientWarehousePanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicWarehouseWidget && ClassicWarehouseWidget->IsInViewport()) { CloseClientWarehousePanel(); return; }
	CloseAllOverlays();
	if (!ClassicWarehouseWidget)
	{
		ClassicWarehouseWidget = CreateWidget<UAoaClassicWarehouseWidget>(PC);
		if (!ClassicWarehouseWidget) { return; }
		ClassicWarehouseWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientWarehousePanel);
	}
	ClassicWarehouseWidget->SetContext(this);
	PresentPanel(ClassicWarehouseWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: Armazem ABERTO (Z)"));
}

void AAoaCharacter::CloseClientWarehousePanel()
{
	if (ClassicWarehouseWidget && ClassicWarehouseWidget->IsInViewport()) { ClassicWarehouseWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicWarehouseWidget* AAoaCharacter::GetClassicWarehouseWidget() const { return ClassicWarehouseWidget; }

void AAoaCharacter::ToggleClientMasterTreePanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicMasterTreeWidget && ClassicMasterTreeWidget->IsInViewport()) { CloseClientMasterTreePanel(); return; }
	CloseAllOverlays();
	if (!ClassicMasterTreeWidget)
	{
		ClassicMasterTreeWidget = CreateWidget<UAoaClassicMasterTreeWidget>(PC);
		if (!ClassicMasterTreeWidget) { return; }
		ClassicMasterTreeWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientMasterTreePanel);
	}
	ClassicMasterTreeWidget->SetContext(this);
	PresentPanel(ClassicMasterTreeWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: Arvore Master ABERTA (R)"));
}

void AAoaCharacter::CloseClientMasterTreePanel()
{
	if (ClassicMasterTreeWidget && ClassicMasterTreeWidget->IsInViewport()) { ClassicMasterTreeWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicMasterTreeWidget* AAoaCharacter::GetClassicMasterTreeWidget() const { return ClassicMasterTreeWidget; }

void AAoaCharacter::ToggleClientMinimapPanel()
{
	if (IsClientMinimapVisible()) { HideClientMinimap(); } else { ShowClientMinimap(); }
}

void AAoaCharacter::ShowClientMinimap()
{
	if (IsClientMinimapVisible()) { return; }
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (!ClassicMinimapWidget)
	{
		ClassicMinimapWidget = CreateWidget<UAoaClassicMinimapWidget>(PC);
		if (!ClassicMinimapWidget) { return; }
	}
	ClassicMinimapWidget->SetContext(this);
	ClassicMinimapWidget->AddToViewport(15);
	ClassicMinimapWidget->SetVisibility(ESlateVisibility::SelfHitTestInvisible);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: Minimapa ABERTO (Tab)"));
}

void AAoaCharacter::HideClientMinimap()
{
	if (ClassicMinimapWidget && ClassicMinimapWidget->IsInViewport()) { ClassicMinimapWidget->RemoveFromParent(); }
}

bool AAoaCharacter::IsClientMinimapVisible() const
{
	return ClassicMinimapWidget && ClassicMinimapWidget->IsInViewport();
}

UAoaClassicMinimapWidget* AAoaCharacter::GetClassicMinimapWidget() const { return ClassicMinimapWidget; }

void AAoaCharacter::AutoOpenClientMinimap()
{
	bool bEnabled = true;
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	FString Text;
	if (FFileHelper::LoadFileToString(Text, *Path))
	{
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
		{
			const TSharedPtr<FJsonValue> MV = Root->TryGetField(TEXT("minimap"));
			if (MV.IsValid() && MV->Type == EJson::Object)
			{
				const TSharedPtr<FJsonValue> AV = MV->AsObject()->TryGetField(TEXT("auto_open"));
				if (AV.IsValid()) { bEnabled = AV->Type == EJson::Boolean ? AV->AsBool() : (AV->Type == EJson::Number ? AV->AsNumber() != 0.0 : true); }
			}
		}
	}
	if (bEnabled) { ShowClientMinimap(); }
}

void AAoaCharacter::ToggleClientConfigEditorPanel()
{
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC) { return; }
	if (ClassicConfigEditorWidget && ClassicConfigEditorWidget->IsInViewport()) { CloseClientConfigEditorPanel(); return; }
	CloseAllOverlays();
	if (!ClassicConfigEditorWidget)
	{
		ClassicConfigEditorWidget = CreateWidget<UAoaClassicConfigEditorWidget>(PC);
		if (!ClassicConfigEditorWidget) { return; }
		ClassicConfigEditorWidget->OnCloseRequested.AddUObject(this, &AAoaCharacter::CloseClientConfigEditorPanel);
	}
	ClassicConfigEditorWidget->SetContext(this);
	PresentPanel(ClassicConfigEditorWidget, 111);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ClientUI]: Editor de Configuracoes ABERTO (F7)"));
}

void AAoaCharacter::CloseClientConfigEditorPanel()
{
	if (ClassicConfigEditorWidget && ClassicConfigEditorWidget->IsInViewport()) { ClassicConfigEditorWidget->RemoveFromParent(); }
	ApplyGameplayInputMode();
}

UAoaClassicConfigEditorWidget* AAoaCharacter::GetClassicConfigEditorWidget() const { return ClassicConfigEditorWidget; }

FString AAoaCharacter::DevGameDataCommand(const FString& Command)
{
	UWorld* W = GetWorld();
	UAoaGameDataSubsystem* GD = W ? W->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { return TEXT("gamedata=null"); }
	TArray<FString> T;
	Command.ParseIntoArrayWS(T);
	if (T.Num() == 0) { return TEXT("uso: summary|counts|item <id>|monster <id>|skill <id>|spawns <map>|cfg get <path> <section> <key>|cfg set <path> <section> <key> <value>|cfg list <path>|reload"); }
	const FString Cmd = T[0].ToLower();
	if (Cmd == TEXT("reload")) { GD->ReloadAll(); return GD->GetSummary(); }
	if (Cmd == TEXT("summary")) { return GD->GetSummary(); }
	if (Cmd == TEXT("npcdialog") && T.Num() > 1)
	{
		// UE-CP-099: abre o dialogo NpcTalk (Leo 371 / Santa 465 / mordomos 543-544) e envia C1 05 30 ao GameServer
		const int32 NpcClass = FCString::Atoi(*T[1]);
		OpenNpcTalkPanel(NpcClass);
		const UAoaClassicNpcTalkWidget* Nt = GetClassicNpcTalkWidget();
		return FString::Printf(TEXT("npcdialog class=%d open=%d summary=%s"), NpcClass, (Nt && Nt->IsInViewport()) ? 1 : 0, Nt ? *Nt->GetSummary() : TEXT("null"));
	}
	if (Cmd == TEXT("npcclick") && T.Num() > 1)
	{
		UAoaClassicNpcTalkWidget* Nt = GetClassicNpcTalkWidget();
		if (!Nt) { return TEXT("npcclick=sem_dialogo"); }
		const FString Sub = T[1].ToLower();
		if (Sub == TEXT("presente")) { return Nt->DevClickReward(); }
		if (Sub == TEXT("gens")) { return Nt->DevClickGens(); }
		if (Sub == TEXT("snowman")) { return Nt->DevClickSnowman(); }
		if (Sub == TEXT("shopbuy")) { return Nt->DevClickShopBuy(T.Num() > 2 ? FCString::Atoi(*T[2]) : 0); }
		if (Sub == TEXT("shopsell")) { return Nt->DevClickShopSell(T.Num() > 2 ? FCString::Atoi(*T[2]) : 12); }
		if (Sub == TEXT("fechar")) { Nt->DevClickClose(); return TEXT("npcclick=closed"); }
		return TEXT("npcclick: uso presente|gens|fechar");
	}
	if (Cmd == TEXT("counts"))
	{
		return FString::Printf(TEXT("items=%d monsters=%d spawns=%d invasion=%d shops=%d shopItems=%d skills=%d master=%d eventBags=%d eventBagItems=%d eventFiles=%d moves=%d gates=%d quests=%d cashProducts=%d cashPackages=%d lua=%d files=%d"),
			GD->GetItemCount(), GD->GetMonsterCount(), GD->GetSpawnCount(), GD->GetInvasionSpawnCount(), GD->GetShopCount(), GD->GetShopItemCount(),
			GD->GetSkillCount(), GD->GetMasterSkillCount(), GD->GetEventBagCount(), GD->GetEventBagItemCount(), GD->GetEventFileCount(), GD->GetMoveCount(),
			GD->GetGateCount(), GD->GetQuestCount(), GD->GetCashShopProductCount(), GD->GetCashShopPackageCount(), GD->GetLuaScriptCount(), GD->GetLoadedFileCount());
	}
	if (Cmd == TEXT("item") && T.Num() > 1)
	{
		FAoaGameItemRecord It;
		if (!GD->FindItem(FCString::Atoi(*T[1]), It)) { return TEXT("item=not_found"); }
		return FString::Printf(TEXT("id=%d name=%s section=%d index=%d slot=%d skill=%d size=%dx%d level=%d dmg=%d..%d atkSpeed=%d dur=%d reqLevel=%d reqStr=%d reqDex=%d reqEnergy=%d reqVit=%d reqLead=%d classMask=%d"),
			It.Id, *It.Name, It.Section, It.Index, It.Slot, It.Skill, It.Width, It.Height, It.Level, It.DamageMin, It.DamageMax, It.AttackSpeed, It.Durability,
			It.ReqLevel, It.ReqStrength, It.ReqDexterity, It.ReqEnergy, It.ReqVitality, It.ReqLeadership, It.ClassMask);
	}
	if (Cmd == TEXT("monster") && T.Num() > 1)
	{
		FAoaGameMonsterRecord M;
		if (!GD->FindMonster(FCString::Atoi(*T[1]), M)) { return TEXT("monster=not_found"); }
		return FString::Printf(TEXT("id=%d name=%s level=%d hp=%.0f mana=%.0f dmg=%.0f..%.0f def=%.0f mdef=%.0f atkRate=%.0f defRate=%.0f moveRange=%.0f atkRange=%.0f viewRange=%.0f speed=%.0f atkSpeed=%.0f regen=%.0f attr=%d itemRate=%.0f moneyRate=%.0f maxItemLevel=%d skill=%d"),
			M.Id, *M.Name, M.Level, M.MaxLife, M.MaxMana, M.DamageMin, M.DamageMax, M.Defense, M.MagicDefense, M.AttackRate, M.DefenseRate, M.MoveRange, M.AttackRange, M.ViewRange, M.MoveSpeed, M.AttackSpeed, M.RegenTime, M.Attribute, M.ItemRate, M.MoneyRate, M.MaxItemLevel, M.MonsterSkill);
	}
	if (Cmd == TEXT("skill") && T.Num() > 1)
	{
		FAoaGameSkillRecord S;
		if (!GD->FindSkill(FCString::Atoi(*T[1]), S)) { return TEXT("skill=not_found"); }
		return FString::Printf(TEXT("id=%d name=%s damage=%.0f mp=%d bp=%d range=%.0f radio=%.0f delay=%.0f type=%s effect=%d reqLevel=%d reqEnergy=%d classMask=%d"),
			S.Id, *S.Name, S.Damage, S.MP, S.BP, S.Range, S.Radio, S.Delay, *S.Type, S.Effect, S.ReqLevel, S.ReqEnergy, S.ClassMask);
	}
	if (Cmd == TEXT("spawns") && T.Num() > 1)
	{
		const int32 Map = FCString::Atoi(*T[1]);
		const TArray<FAoaGameSpawnRecord> List = GD->GetSpawnsForMap(Map);
		FString Out = GD->GetSpawnSummaryForMap(Map) + TEXT(" | ");
		for (int32 i = 0; i < List.Num() && i < 3; ++i)
		{
			Out += FString::Printf(TEXT("[%s idx=%d x=%d y=%d range=%d qty=%d] "), List[i].bInvasion ? TEXT("INV") : (List[i].bArea ? TEXT("AREA") : TEXT("PT")), List[i].MonsterIndex, List[i].X, List[i].Y, List[i].Range, List[i].Quantity);
		}
		return Out;
	}
	if (Cmd == TEXT("cfg") && T.Num() > 2)
	{
		const FString Sub = T[1].ToLower();
		if (Sub == TEXT("get") && T.Num() >= 5) { return GD->GetServerConfigValue(T[2], T[3], T[4], TEXT("<absent>")); }
		if (Sub == TEXT("set") && T.Num() >= 6) { return GD->SetServerConfigValue(T[2], T[3], T[4], T[5], true) ? TEXT("saved=1") : TEXT("saved=0"); }
		if (Sub == TEXT("list") && T.Num() >= 3) { return GD->ListServerConfig(T[2]); }
	}
	if (Cmd == TEXT("registry") || Cmd == TEXT("reloadregistry"))
	{
		if (Cmd == TEXT("reloadregistry")) { FAoaItemRegistry::ReloadFromConfig(); }
		const TArray<FAoaItemDefinition>& All = FAoaItemRegistry::GetDefaults();
		const FAoaItemDefinition* Kris = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(0));
		const FAoaItemDefinition* Bolt = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(2055));
		return FString::Printf(TEXT("registryTotal=%d originals=%d | mu.0=%s (slot=%d req=%d atk=%d) | mu.2055=%s (stack=%d)"),
			All.Num(), FAoaItemRegistry::GetOriginalItemCount(),
			Kris ? *Kris->DisplayName.ToString() : TEXT("<none>"), Kris ? static_cast<int32>(Kris->EquipSlot) : -1, Kris ? Kris->RequiredLevel : -1, Kris ? Kris->AttrMods.Attack : -1,
			Bolt ? *Bolt->DisplayName.ToString() : TEXT("<none>"), Bolt ? Bolt->MaxStack : -1);
	}
	if (Cmd == TEXT("additem") && T.Num() > 1)
	{
		if (T.Num() > 2 && Inventory)
		{
			// UE-CP-093: additem <def> <up 0-15> <luck 0/1> <add 0-7> <harmony 0-255> <ex 0-255> <skill 0/1> <exc 0-63> <set 0-255>
			FAoaItemEnhancement E;
			E.UpgradeLevel = FMath::Clamp(FCString::Atoi(*T[2]), 0, 15);
			E.Luck = (T.Num() > 3 && FCString::Atoi(*T[3]) != 0) ? 1 : 0;
			E.AddOption = T.Num() > 4 ? FMath::Clamp(FCString::Atoi(*T[4]), 0, 7) : 0;
			E.HarmonyOption = T.Num() > 5 ? (FCString::Atoi(*T[5]) & 0xFF) : 0;
			E.ItemOptionEx = T.Num() > 6 ? (FCString::Atoi(*T[6]) & 0xFF) : 0;
			E.Skill = (T.Num() > 7 && FCString::Atoi(*T[7]) != 0) ? 1 : 0;
			E.Excellent = T.Num() > 8 ? FMath::Clamp(FCString::Atoi(*T[8]), 0, 63) : 0;
			E.SetOption = T.Num() > 9 ? FMath::Clamp(FCString::Atoi(*T[9]), 0, 255) : 0;
			E.EnsureSockets();
			FGuid OutId;
			const FAoaInvResult R = Inventory->TryAddEx(FName(*T[1]), E, -1, -1, &OutId);
			return FString::Printf(TEXT("add %s ok=%d detail=%s enh=[%s] inst=%s"), *T[1], R.bSuccess ? 1 : 0, *R.Detail, *AoaItemRow::EnhancementText(E), *OutId.ToString());
		}
		const FAoaInvResult R = Inventory ? Inventory->TryAdd(FName(*T[1]), 1, -1, -1) : FAoaInvResult::MakeError(EAoaInvOp::NotAllowed, TEXT("sem inventario"));
		return FString::Printf(TEXT("add %s ok=%d detail=%s"), *T[1], R.bSuccess ? 1 : 0, *R.Detail);
	}
	if (Cmd == TEXT("useitem") && T.Num() > 1)
	{
		return DevUseItem(T[1]);
	}
	if (Cmd == TEXT("pvpsummary"))
	{
		return GetPvpSummary();
	}
	if (Cmd == TEXT("spawnpvp") && T.Num() > 1)
	{
		// UE-CP-094: spawna um segundo personagem (vitima PvP de teste) com nome e HP configuravel
		UWorld* WW = GetWorld();
		if (!WW) { return TEXT("spawnpvp=0 reason=sem_world"); }
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		const FVector Loc = GetActorLocation() + GetActorForwardVector() * 120.f + FVector(0.f, 40.f, 0.f);
		AAoaCharacter* V = WW->SpawnActor<AAoaCharacter>(AAoaCharacter::StaticClass(), Loc, FRotator(0.f, GetActorRotation().Yaw + 180.f, 0.f), SP);
		if (!V) { return TEXT("spawnpvp=0 reason=spawn_falhou"); }
		V->SetPvpName(T[1]);
		int32 SpawnAtk = 1;
		if (UAoaAttributeComponent* VA = V->GetAttributes())
		{
			const int32 HP = T.Num() > 2 ? FMath::Clamp(FCString::Atoi(*T[2]), 1, 100000) : 20;
			SpawnAtk = T.Num() > 3 ? FMath::Clamp(FCString::Atoi(*T[3]), 1, 100000) : 1;
			VA->SetDefaultBaseAttributes(HP, 10, SpawnAtk, 0, true);
		}
		V->Tags.AddUnique(TEXT("AoaTestPvpVictim"));
		return FString::Printf(TEXT("spawnpvp ok=1 name=%s hp=%d atk=%d actor=%s"), *V->GetPvpName(), V->GetAttributes() ? V->GetAttributes()->GetCurrentHP() : -1, SpawnAtk, *V->GetName());
	}
	if (Cmd == TEXT("pvpkill") && T.Num() > 1)
	{
		// UE-CP-094: executa o combate real (U07 ExecuteAttack) contra outro AAoaCharacter ate mata-lo -> HandleDeathEvent(OnDeathEvent) -> ReportPvpKill -> GameServer AwardGuildWarKill
		UWorld* WW = GetWorld();
		if (!WW || !Combat) { return TEXT("pvpkill=0 reason=sem_mundo_ou_combate"); }
		const FString VictimName = T[1];
		const int32 MaxHits = T.Num() > 2 ? FMath::Clamp(FCString::Atoi(*T[2]), 1, 60) : 8;
		AAoaCharacter* Victim = nullptr;
		AAoaCharacter* DeadMatch = nullptr;
		for (TActorIterator<AAoaCharacter> It(WW); It; ++It)
		{
			if (*It == this) { continue; }
			if (It->GetPvpName().Equals(VictimName, ESearchCase::IgnoreCase) || It->GetName().Equals(VictimName, ESearchCase::IgnoreCase))
			{
				// UE-CP-101: prefere uma vitima viva (spawns repetidos do mesmo nome em testes de duelo/PK)
				if (It->GetAttributes() && It->GetAttributes()->IsAlive()) { Victim = *It; break; }
				if (!DeadMatch) { DeadMatch = *It; }
			}
		}
		if (!Victim) { Victim = DeadMatch; }
		if (!Victim) { return FString::Printf(TEXT("pvpkill=0 reason=victima_nao_encontrada victim=%s | %s"), *VictimName, *GetPvpSummary()); }
		if (!Victim->GetAttributes() || !Victim->GetAttributes()->IsAlive()) { return FString::Printf(TEXT("pvpkill=0 reason=victima_ja_morta victim=%s | %s"), *Victim->GetPvpName(), *GetPvpSummary()); }
		if (GetAttributes() && !GetAttributes()->IsAlive()) { return TEXT("pvpkill=0 reason=atacante_morto"); }
		// posiciona a vitima a frente do atacante (dentro do alcance do ataque basico) para o combate real
		const FVector VLoc = GetActorLocation() + GetActorForwardVector() * 80.f;
		Victim->SetActorLocationAndRotation(VLoc, (GetActorLocation() - VLoc).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		int32 Hits = 0;
		bool bKilled = false;
		FString Err;
		double Base = GetNowSeconds();
		// UE-CP-101: avanca o relogio simulado alem de recargas ativas (kills repetidos em testes de PK/duelo)
		for (int32 k = 0; k < 4; ++k)
		{
			const double Rem = Combat->GetCooldownRemaining(FAoaSkillRegistry::BasicAttackId, Base);
			if (Rem > 0.0) { Base += Rem + 0.01; } else { break; }
		}
		for (int32 i = 0; i < MaxHits; ++i)
		{
			const FAoaCombatResult R = Combat->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Victim, Base + i * 5.0);
			if (!R.bSuccess) { Err = FString::Printf(TEXT("op=%d %s"), static_cast<int32>(R.Op), *R.Detail); break; }
			++Hits;
			if (R.bKilled) { bKilled = true; break; }
		}
		return FString::Printf(TEXT("pvpkill ok=%d victim=%s(%s) hits=%d killed=%d victimHP=%d err=%s | %s"),
			(bKilled && Err.IsEmpty()) ? 1 : 0, *VictimName, *Victim->GetPvpName(), Hits, bKilled ? 1 : 0,
			Victim->GetAttributes() ? Victim->GetAttributes()->GetCurrentHP() : -1, *Err, *GetPvpSummary());
	}
	if (Cmd == TEXT("pvpattack") && T.Num() > 2)
	{
		// UE-CP-110: harness PvP generico - qualquer AAoaCharacter por nome PvP ataca outro (ex.: reflete dano no atacante)
		UWorld* WW = GetWorld();
		if (!WW) { return TEXT("pvpattack=0 reason=sem_mundo"); }
		auto FindActor = [&](const FString& N) -> AAoaCharacter*
		{
			if (GetPvpName().Equals(N, ESearchCase::IgnoreCase) || GetName().Equals(N, ESearchCase::IgnoreCase)) { return this; }
			AAoaCharacter* Dead = nullptr;
			for (TActorIterator<AAoaCharacter> It(WW); It; ++It)
			{
				if (It->GetPvpName().Equals(N, ESearchCase::IgnoreCase) || It->GetName().Equals(N, ESearchCase::IgnoreCase))
				{
					if (It->GetAttributes() && It->GetAttributes()->IsAlive()) { return *It; }
					if (!Dead) { Dead = *It; }
				}
			}
			return Dead;
		};
		AAoaCharacter* Attacker = FindActor(T[1]);
		AAoaCharacter* Target = FindActor(T[2]);
		if (!Attacker || !Target) { return FString::Printf(TEXT("pvpattack ok=0 reason=ator_nao_encontrado attacker=%s target=%s"), *T[1], *T[2]); }
		if (Attacker == Target) { return TEXT("pvpattack ok=0 reason=mesmo_ator"); }
		if (!Attacker->Combat) { return TEXT("pvpattack ok=0 reason=atacante_sem_combate"); }
		if (!Attacker->GetAttributes() || !Attacker->GetAttributes()->IsAlive()) { return TEXT("pvpattack ok=0 reason=atacante_morto"); }
		if (!Target->GetAttributes() || !Target->GetAttributes()->IsAlive()) { return TEXT("pvpattack ok=0 reason=alvo_morto"); }
		const int32 MaxHits = T.Num() > 3 ? FMath::Clamp(FCString::Atoi(*T[3]), 1, 60) : 1;
		const FVector TLoc = Target->GetActorLocation();
		const FVector ALoc = TLoc + Target->GetActorForwardVector() * 80.f;
		Attacker->SetActorLocationAndRotation(ALoc, (TLoc - ALoc).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		int32 Hits = 0, ReflectDmg = 0, LastDmg = 0;
		bool bKilled = false, bReflect = false;
		float ReflectRate = 0.f;
		FString Err;
		double Base = Attacker->GetNowSeconds();
		for (int32 k = 0; k < 4; ++k)
		{
			const double Rem = Attacker->Combat->GetCooldownRemaining(FAoaSkillRegistry::BasicAttackId, Base);
			if (Rem > 0.0) { Base += Rem + 0.01; } else { break; }
		}
		for (int32 i = 0; i < MaxHits; ++i)
		{
			const FAoaCombatResult R = Attacker->Combat->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Target, Base + i * 5.0);
			if (!R.bSuccess) { Err = FString::Printf(TEXT("op=%d %s"), static_cast<int32>(R.Op), *R.Detail); break; }
			++Hits;
			LastDmg = R.FinalDamage;
			bReflect = R.bMasterReflectProc;
			ReflectDmg += R.MasterReflectDamage;
			ReflectRate = R.MasterReflectRate;
			bKilled = R.bKilled;
			if (R.bKilled) { break; }
		}
		return FString::Printf(TEXT("pvpattack ok=%d attacker=%s(%s,hp=%d) target=%s(%s,hp=%d) hits=%d killed=%d dmg=%d mreflect=%d mreflectDmg=%d mreflectRate=%.0f err=%s"),
			(Hits > 0 && Err.IsEmpty()) ? 1 : 0, *T[1], *Attacker->GetPvpName(), Attacker->GetAttributes() ? Attacker->GetAttributes()->GetCurrentHP() : -1,
			*T[2], *Target->GetPvpName(), Target->GetAttributes() ? Target->GetAttributes()->GetCurrentHP() : -1,
			Hits, bKilled ? 1 : 0, LastDmg, bReflect ? 1 : 0, ReflectDmg, ReflectRate, *Err);
	}
	if (Cmd == TEXT("itemcodec") && T.Num() > 8)
	{
		// UE-CP-093: itemcodec <up> <luck> <add> <harmony> <ex> <skill> <exc> <set> [itemId] [qty] - roundtrip AoaItemRow Encode/Decode
		FAoaItemEnhancement E;
		E.UpgradeLevel = FMath::Clamp(FCString::Atoi(*T[1]), 0, 15);
		E.Luck = FCString::Atoi(*T[2]) != 0 ? 1 : 0;
		E.AddOption = FMath::Clamp(FCString::Atoi(*T[3]), 0, 7);
		E.HarmonyOption = FCString::Atoi(*T[4]) & 0xFF;
		E.ItemOptionEx = FCString::Atoi(*T[5]) & 0xFF;
		E.Skill = FCString::Atoi(*T[6]) != 0 ? 1 : 0;
		E.Excellent = FMath::Clamp(FCString::Atoi(*T[7]), 0, 63);
		E.SetOption = FMath::Clamp(FCString::Atoi(*T[8]), 0, 255);
		E.EnsureSockets();
		uint8 Rec[16];
		AoaItemRow::Encode(Rec, T.Num() > 9 ? FCString::Atoi(*T[9]) : 0, T.Num() > 10 ? FCString::Atoi(*T[10]) : 1, E);
		FAoaItemEnhancement D;
		const bool bOk = AoaItemRow::Decode(Rec, D);
		FString Hex;
		for (int32 i = 0; i < 16; ++i) { Hex += FString::Printf(TEXT("%02x"), static_cast<int32>(Rec[i])); }
		return FString::Printf(TEXT("itemcodec ok=%d text=[%s] decoded up=%d luck=%d add=%d skill=%d exc=%d set=%d harmony=0x%02x ex=0x%02x ver=%d hex=%s"),
			bOk ? 1 : 0, *AoaItemRow::EnhancementText(D), D.UpgradeLevel, D.Luck, D.AddOption, D.Skill, D.Excellent, D.SetOption, D.HarmonyOption & 0xFF, D.ItemOptionEx & 0xFF, static_cast<int32>(Rec[15]), *Hex);
	}
	if (Cmd == TEXT("spawnmerchant") && T.Num() > 1)
	{
		UWorld* WW = GetWorld();
		if (!WW) { return TEXT("sem world"); }
		const int32 ShopId = FCString::Atoi(*T[1]);
		const FVector Loc = GetActorLocation() + GetActorForwardVector() * 160.f + FVector(0.f, 120.f, 0.f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AAoaMerchantActor* Npc = WW->SpawnActor<AAoaMerchantActor>(AAoaMerchantActor::StaticClass(), Loc, FRotator(0.f, 180.f, 0.f), SP);
		if (!Npc) { return TEXT("spawnmerchant=null"); }
		Npc->Tags.AddUnique(TEXT("AoaTestSpawn"));
		const bool bOk = Npc->ConfigureFromOriginalShop(ShopId);
		UAoaMerchantComponent* Merc = Npc->GetMerchant();
		FString First = TEXT("");
		if (Merc && Merc->Stock.Num() > 0) { First = FString::Printf(TEXT("first=%s price=%d stock=%d"), *Merc->Stock[0].DefinitionId.ToString(), Merc->Stock[0].Price, Merc->Stock[0].Stock); }
		return FString::Printf(TEXT("ok=%d npc=%s stock=%d shopId=%d %s"), bOk ? 1 : 0, *Npc->GetMerchantDisplayName(), Merc ? Merc->Stock.Num() : -1, Npc->OriginalShopId, *First);
	}
	if (Cmd == TEXT("spawnnpctalk") && T.Num() > 1)
	{
		// UE-CP-115: spawna fisicamente um NPC de dialogo original (ex.: mordomo Gens 543/544) perto do jogador
		UWorld* WW = GetWorld();
		if (!WW) { return TEXT("sem world"); }
		const int32 NpcClass = FCString::Atoi(*T[1]);
		const FVector Loc = GetActorLocation() + GetActorForwardVector() * 160.f + FVector(0.f, 120.f, 0.f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AAoaMerchantActor* Npc = WW->SpawnActor<AAoaMerchantActor>(AAoaMerchantActor::StaticClass(), Loc, FRotator(0.f, 180.f, 0.f), SP);
		if (!Npc) { return TEXT("spawnnpctalk=null"); }
		Npc->Tags.AddUnique(TEXT("AoaTestSpawn"));
		const bool bOk = Npc->ConfigureFromOriginalNpcTalk(NpcClass);
		return FString::Printf(TEXT("ok=%d npc=%s class=%d isTalk=%d loc=(%.0f,%.0f,%.0f)"), bOk ? 1 : 0, *Npc->GetMerchantDisplayName(), Npc->NpcTalkClass, Npc->IsNpcTalk() ? 1 : 0, Loc.X, Loc.Y, Loc.Z);
	}
	if (Cmd == TEXT("spawnmonster") && T.Num() > 1)
	{
		UWorld* WW = GetWorld();
		if (!WW) { return TEXT("sem world"); }
		const int32 MonIdx = FCString::Atoi(*T[1]);
		const FVector Loc = GetActorLocation() + FVector(220.f, 180.f, 0.f);
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
		AAoaMonsterSpawner* Spawner = WW->SpawnActor<AAoaMonsterSpawner>(AAoaMonsterSpawner::StaticClass(), Loc, FRotator::ZeroRotator, SP);
		if (!Spawner) { return TEXT("spawnmonster=null"); }
		Spawner->Tags.AddUnique(TEXT("AoaTestSpawn"));
		Spawner->bSpawnOnBeginPlay = false;
		Spawner->MaxAlive = 1;
		Spawner->SpawnRadiusCm = 120.f;
		const bool bOk = Spawner->ConfigureFromOriginalMonster(MonIdx);
		if (!bOk) { Spawner->Destroy(); return TEXT("monster=not_found"); }
		AAoaEnemyActor* Enemy = Spawner->SpawnOne();
		FString EInfo = TEXT("enemy=null");
		if (Enemy)
		{
			Enemy->Tags.AddUnique(TEXT("AoaTestSpawn"));
			const int32 HP = Enemy->GetAttributes() ? Enemy->GetAttributes()->GetMaxHP() : -1;
			EInfo = FString::Printf(TEXT("enemy=%s level=%d maxHP=%d xp=%d ai=%s"), *Enemy->GetEnemyDisplayName(), Enemy->GetEffectiveLevel(), HP, Enemy->GetEffectiveXP(), *Enemy->GetAIStateName());
		}
		return FString::Printf(TEXT("ok=1 monsterIdx=%d %s alive=%d"), MonIdx, *EInfo, Spawner->GetAliveCount());
	}
	if (Cmd == TEXT("cleartest"))
	{
		UWorld* WW = GetWorld();
		int32 Removed = 0;
		if (WW)
		{
			for (TActorIterator<AActor> It(WW); It; ++It)
			{
				if (It->ActorHasTag(TEXT("AoaTestSpawn"))) { It->Destroy(); ++Removed; }
			}
		}
		return FString::Printf(TEXT("cleartest=%d"), Removed);
	}
	if (Cmd == TEXT("coord") && T.Num() >= 4)
	{
		const int32 Map = FCString::Atoi(*T[1]);
		const int32 MX = FCString::Atoi(*T[2]);
		const int32 MY = FCString::Atoi(*T[3]);
		FVector OutW;
		const bool bOk = UAoaOriginalMapLibrary::MuTileToWorld(Map, MX, MY, OutW);
		int32 RX = -1, RY = -1;
		if (bOk) { UAoaOriginalMapLibrary::WorldToMuTile(Map, OutW, RX, RY); }
		return FString::Printf(TEXT("map=%d tile=(%d,%d) mapped=%d world=(%.0f,%.0f) roundtrip=(%d,%d) worldMap=%d | mapas: %s"),
			Map, MX, MY, bOk ? 1 : 0, OutW.X, OutW.Y, RX, RY, bOk ? UAoaOriginalMapLibrary::FindMapAtWorld(OutW) : -1, *UAoaOriginalMapLibrary::DescribeMappedMaps());
	}
	if (Cmd == TEXT("spawnmap") && T.Num() >= 2)
	{
		UWorld* WW = GetWorld();
		UAoaOriginalSpawnDirector* Dir = WW ? WW->GetSubsystem<UAoaOriginalSpawnDirector>() : nullptr;
		if (!Dir) { return TEXT("spawndirector=null"); }
		const int32 Map = FCString::Atoi(*T[1]);
		const float Density = T.Num() > 2 ? FCString::Atof(*T[2]) : 0.25f;
		const int32 MaxSpawners = T.Num() > 3 ? FCString::Atoi(*T[3]) : 8;
		const bool bNpcs = T.Num() > 4 ? (FCString::Atoi(*T[4]) != 0) : true;
		const bool bMonsters = T.Num() > 5 ? (FCString::Atoi(*T[5]) != 0) : true;
		const int32 N = Dir->SpawnOriginalMap(Map, Density, MaxSpawners, bNpcs, bMonsters);
		return FString::Printf(TEXT("spawned=%d | %s"), N, *Dir->GetSpawnReport());
	}
	if (Cmd == TEXT("clearspawn"))
	{
		UWorld* WW = GetWorld();
		UAoaOriginalSpawnDirector* Dir = WW ? WW->GetSubsystem<UAoaOriginalSpawnDirector>() : nullptr;
		return Dir ? FString::Printf(TEXT("clearspawn=%d"), Dir->ClearOriginalSpawns()) : TEXT("spawndirector=null");
	}
	if (Cmd == TEXT("spawnreport"))
	{
		UWorld* WW = GetWorld();
		UAoaOriginalSpawnDirector* Dir = WW ? WW->GetSubsystem<UAoaOriginalSpawnDirector>() : nullptr;
		return Dir ? Dir->GetSpawnReport() : TEXT("spawndirector=null");
	}
	if (Cmd == TEXT("applyruntime"))
	{
		UWorld* WW = GetWorld();
		UAoaOriginalSpawnDirector* Dir = WW ? WW->GetSubsystem<UAoaOriginalSpawnDirector>() : nullptr;
		if (!Dir) { return TEXT("spawndirector=null"); }
		const int32 N = Dir->ApplyRuntimeConfig();
		return FString::Printf(TEXT("applyruntime=%d | %s"), N, *Dir->GetSpawnReport());
	}
	if (Cmd == TEXT("events") || Cmd == TEXT("eventstatus") || Cmd == TEXT("eventsreload") || Cmd == TEXT("event") || Cmd == TEXT("invasion") || Cmd == TEXT("invasionclear") || Cmd == TEXT("eventbag") || Cmd == TEXT("arena"))
	{
		UWorld* WW = GetWorld();
		UAoaOriginalEventDirector* EV = WW ? WW->GetSubsystem<UAoaOriginalEventDirector>() : nullptr;
		if (!EV) { return TEXT("eventdirector=null"); }
		if (Cmd == TEXT("arena"))
		{
			if (T.Num() == 1) { return EV->GetArenaStatus(); }
			const FString Sub = T[1].ToLower();
			if (Sub == TEXT("list")) { return EV->GetArenasList(); }
			if (Sub == TEXT("status")) { return EV->GetArenaStatus(); }
			if (Sub == TEXT("report")) { return EV->GetLastArenaReport(); }
			if (Sub == TEXT("portal") && T.Num() > 2)
			{
				AAoaArenaPortalActor* P = EV->SpawnArenaPortal(T[2], this);
				return FString::Printf(TEXT("portal=%s title=%s | %s"), P ? *P->GetArenaEventFile() : TEXT("null"), P ? *P->GetArenaTitle() : TEXT("-"), *EV->GetArenaStatus());
			}
			if (Sub == TEXT("enter") && T.Num() > 2)
			{
				const float Dur = T.Num() > 3 ? FCString::Atof(*T[3]) : -1.f;
				const bool bOk = EV->StartArena(T[2], this, Dur);
				return FString::Printf(TEXT("arena_enter=%d | %s"), bOk ? 1 : 0, *EV->GetArenaStatus());
			}
			if (Sub == TEXT("kill"))
			{
				const int32 N = T.Num() > 2 ? FCString::Atoi(*T[2]) : 1;
				return FString::Printf(TEXT("arena_killed=%d | %s"), EV->DevKillArenaEnemies(N), *EV->GetArenaStatus());
			}
			if (Sub == TEXT("interact"))
			{
				const bool bOk = EV->TryInteractArenaObjective(this);
				return FString::Printf(TEXT("arena_interact=%d | %s"), bOk ? 1 : 0, *EV->GetArenaStatus());
			}
			if (Sub == TEXT("clear")) { EV->ClearArena(); return EV->GetArenaStatus(); }
			return TEXT("uso: arena list|status|report|portal <file>|enter <file> [dur]|kill [n]|interact|clear");
		}
		if (Cmd == TEXT("eventsreload")) { EV->ReloadConfig(); return EV->GetStatus(); }
		if (Cmd == TEXT("events")) { return EV->GetEventsList(); }
		if (Cmd == TEXT("eventstatus")) { return EV->GetStatus(); }
		if (Cmd == TEXT("event") && T.Num() > 1)
		{
			const FString Sub = T[1].ToLower();
			if (Sub == TEXT("start") && T.Num() >= 3)
			{
				const float Dur = T.Num() > 3 ? FCString::Atof(*T[3]) : -1.f;
				const bool bOk = EV->StartEvent(T[2], Dur);
				return FString::Printf(TEXT("event_start=%d | %s"), bOk ? 1 : 0, *EV->GetStatus());
			}
			if (Sub == TEXT("stop")) { const bool b = EV->StopActiveEvent(); return FString::Printf(TEXT("event_stop=%d | %s"), b ? 1 : 0, *EV->GetStatus()); }
		}
		if (Cmd == TEXT("invasion"))
		{
			const int32 Group = T.Num() > 1 ? FCString::Atoi(*T[1]) : 3;
			const float Density = T.Num() > 2 ? FCString::Atof(*T[2]) : 0.25f;
			const int32 MaxSp = T.Num() > 3 ? FCString::Atoi(*T[3]) : 4;
			const int32 N = EV->StartInvasion(Group, Density, MaxSp);
			return FString::Printf(TEXT("invasion_spawned=%d | %s"), N, *EV->GetInvasionReport());
		}
		if (Cmd == TEXT("invasionclear")) { return FString::Printf(TEXT("invasionclear=%d"), EV->ClearInvasion()); }
		if (Cmd == TEXT("eventbag") && T.Num() > 1)
		{
			const int32 BagId = FCString::Atoi(*T[1]);
			const int32 Seed = T.Num() > 2 ? FCString::Atoi(*T[2]) : -1;
			return EV->RollEventBagForCharacter(BagId, this, Seed);
		}
	}
	if (Cmd == TEXT("chaos"))
	{
		UWorld* WW = GetWorld();
		UAoaChaosMixSubsystem* CM = WW ? WW->GetSubsystem<UAoaChaosMixSubsystem>() : nullptr;
		if (!CM) { return TEXT("chaossubsystem=null"); }
		if (T.Num() == 1 || T[1].ToLower() == TEXT("status")) { return CM->GetStatus(); }
		const FString Sub = T[1].ToLower();
		if (Sub == TEXT("list")) { return CM->GetRecipesSummary(); }
		if (Sub == TEXT("reload")) { CM->ReloadConfig(); return CM->GetStatus(); }
		if (Sub == TEXT("info") && T.Num() > 2) { return CM->GetRecipeInfo(T[2]); }
		if (Sub == TEXT("rate") && T.Num() > 2) { return FString::Printf(TEXT("recipe=%s rate=%.2f%%"), *T[2], CM->GetRecipeRate(T[2])); }
		if (Sub == TEXT("can") && T.Num() > 2)
		{
			FString Reason;
			const bool bCan = CM->CanMix(T[2], Inventory, Wallet, Reason);
			return FString::Printf(TEXT("recipe=%s can=%d reason=%s"), *T[2], bCan ? 1 : 0, *Reason);
		}
		if (Sub == TEXT("kit") && T.Num() > 2) { return CM->GiveRecipeKit(T[2], this); }
		if (Sub == TEXT("mix") && T.Num() > 2)
		{
			const int32 Seed = T.Num() > 3 ? FCString::Atoi(*T[3]) : -1;
			return CM->Mix(T[2], this, Seed);
		}
	}
	if (Cmd == TEXT("enhance"))
	{
		UWorld* WW = GetWorld();
		UAoaItemEnhanceSubsystem* EH = WW ? WW->GetSubsystem<UAoaItemEnhanceSubsystem>() : nullptr;
		if (!EH) { return TEXT("enhancesubsystem=null"); }
		if (T.Num() == 1 || T[1].ToLower() == TEXT("status")) { return EH->GetStatus(); }
		const FString Sub = T[1].ToLower();
		if (Sub == TEXT("reload")) { EH->ReloadConfig(); return EH->GetStatus(); }
		if (Sub == TEXT("rules")) { return EH->GetRulesSummary(); }
		if (Sub == TEXT("list")) { return EH->ListInventory(this); }
		if (Sub == TEXT("why") && T.Num() > 2) { return EH->DescribeDefinition(FCString::Atoi(*T[2])); }
		if (Sub == TEXT("harmonyoptions") && T.Num() > 2) { return EH->GetHarmonyOptionsText(FCString::Atoi(*T[2])); }
		if (Sub == TEXT("socketoptions")) { return EH->GetSocketOptionsText(); }
		if (Sub == TEXT("info") && T.Num() > 2) { return EH->DescribeInventoryItem(this, FCString::Atoi(*T[2])); }
		if (Sub == TEXT("give") && T.Num() > 2)
		{
			const int32 MuId = FCString::Atoi(*T[2]);
			const int32 Qty = T.Num() > 3 ? FMath::Max(1, FCString::Atoi(*T[3])) : 1;
			const FName DefId = FAoaItemRegistry::OriginalDefinitionId(MuId);
			const FAoaItemDefinition* GiveDef = FAoaItemRegistry::Find(DefId);
			if (!GiveDef) { return FString::Printf(TEXT("give mu.%d ok=0 detail=not_registered"), MuId); }
			TArray<FGuid> Ids;
			FAoaInvResult R = FAoaInvResult::MakeError(EAoaInvOp::NoSpace, TEXT("sem inventario"));
			if (Inventory)
			{
				if (GiveDef->IsStackable() && Qty <= GiveDef->MaxStack)
				{
					R = Inventory->TryAddQuantity(DefId, Qty, Ids);
				}
				else
				{
					R = FAoaInvResult::MakeOk();
					for (int32 k = 0; k < Qty; ++k)
					{
						FGuid NewId;
						R = Inventory->TryAdd(DefId, 1, -1, -1, NewId);
						if (!R.bSuccess) { break; }
						Ids.Add(NewId);
					}
				}
			}
			return FString::Printf(TEXT("give mu.%d qty=%d ok=%d instances=%d detail=%s"), MuId, Qty, R.bSuccess ? 1 : 0, Ids.Num(), *R.Detail);
		}
		if ((Sub == TEXT("bless") || Sub == TEXT("soul") || Sub == TEXT("life") || Sub == TEXT("harmony") || Sub == TEXT("smelt_low") || Sub == TEXT("smelt_high")) && T.Num() > 2)
		{
			const int32 TargetIdx = FCString::Atoi(*T[2]);
			const int32 Seed = T.Num() > 3 ? FCString::Atoi(*T[3]) : -1;
			return EH->UseJewel(this, TargetIdx, Sub, Seed);
		}
		if (Sub == TEXT("plus") && T.Num() > 3)
		{
			const int32 Seed = T.Num() > 4 ? FCString::Atoi(*T[4]) : -1;
			return EH->PlusMix(this, FCString::Atoi(*T[3]), FCString::Atoi(*T[2]), Seed);
		}
		if (Sub == TEXT("380") && T.Num() > 2)
		{
			const int32 Seed = T.Num() > 3 ? FCString::Atoi(*T[3]) : -1;
			return EH->Mix380(this, FCString::Atoi(*T[2]), Seed);
		}
		if (Sub == TEXT("init") && T.Num() > 2)
		{
			const int32 Count = T.Num() > 3 ? FCString::Atoi(*T[3]) : -1;
			return EH->InitSockets(this, FCString::Atoi(*T[2]), Count);
		}
		if (Sub == TEXT("seed") && T.Num() > 2)
		{
			const int32 Seed = T.Num() > 3 ? FCString::Atoi(*T[3]) : -1;
			return EH->CreateSeed(this, FCString::Atoi(*T[2]), Seed);
		}
		if (Sub == TEXT("sphere") && T.Num() > 3)
		{
			const int32 Seed = T.Num() > 4 ? FCString::Atoi(*T[4]) : -1;
			return EH->CreateSeedSphere(this, FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), Seed);
		}
		if (Sub == TEXT("mount") && T.Num() > 4)
		{
			return EH->MountSeedSphere(this, FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4]));
		}
		if (Sub == TEXT("unmount") && T.Num() > 3)
		{
			return EH->UnmountSeedSphere(this, FCString::Atoi(*T[2]), FCString::Atoi(*T[3]));
		}
		return TEXT("uso: enhance status|reload|rules|list|why <muid>|harmonyoptions <tipo>|socketoptions|info <idx>|give <muid> [qty]|bless|soul|life|harmony|smelt_low|smelt_high <idx> [seed]|plus <tipo 0..5> <idx> [seed]|380 <idx> [seed]|init <idx> [count]|seed <catalystIdx> [seed]|sphere <seedIdx> <sphereIdx> [seed]|mount <itemIdx> <sphereIdx> <socket>|unmount <itemIdx> <socket>");
	}
	if (Cmd == TEXT("gameclient"))
	{
		UWorld* WW = GetWorld();
		UAoaGameClientSubsystem* GC = WW ? WW->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
		if (!GC) { return TEXT("gameclient=null"); }
		const FString Sub = T.Num() > 1 ? T[1].ToLower() : TEXT("status");
		if (Sub == TEXT("status")) { return GC->GetStatus() + TEXT(" | ") + GC->GetCryptoStatus(); }
		if (Sub == TEXT("crypto")) { return GC->GetCryptoStatus(); }
		if (Sub == TEXT("reload")) { GC->ReloadCryptoConfig(); return GC->GetCryptoStatus(); }
		if (Sub == TEXT("disconnect")) { GC->Disconnect(); return TEXT("gameclient=disconnected"); }
		if (Sub == TEXT("login") && T.Num() > 3) { return GC->RequestLogin(T[2], T[3]) ? TEXT("gameclient=login_requested") : TEXT("gameclient=login_send_failed"); }
		if (Sub == TEXT("charlist")) { return GC->RequestCharList() ? TEXT("gameclient=charlist_requested") : TEXT("gameclient=charlist_send_failed"); }
		if (Sub == TEXT("create") && T.Num() > 4) { return GC->RequestCreateChar(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), T[4]) ? TEXT("gameclient=create_requested") : TEXT("gameclient=create_send_failed"); }
		if (Sub == TEXT("delete") && T.Num() > 3) { return GC->RequestDeleteChar(FCString::Atoi(*T[2]), T[3]) ? TEXT("gameclient=delete_requested") : TEXT("gameclient=delete_send_failed"); }
		if (Sub == TEXT("select") && T.Num() > 2) { return GC->RequestSelectChar(FCString::Atoi(*T[2])) ? TEXT("gameclient=select_requested") : TEXT("gameclient=select_send_failed"); }
		if (Sub == TEXT("logout")) { return GC->RequestLogout() ? TEXT("gameclient=logout_requested") : TEXT("gameclient=logout_send_failed"); }
		if (Sub == TEXT("items")) { return GC->RequestCharacterItems() ? TEXT("gameclient=items_requested") : TEXT("gameclient=items_send_failed"); }
		if (Sub == TEXT("itemlist")) { return GC->GetCharacterItemsSummary(); }
		if (Sub == TEXT("guildlist")) { return GC->RequestGuildList() ? TEXT("gameclient=guildlist_requested") : TEXT("gameclient=guildlist_send_failed"); }
		if (Sub == TEXT("guildcreate") && T.Num() > 2) { return GC->RequestGuildCreate(T[2]) ? TEXT("gameclient=guildcreate_requested") : TEXT("gameclient=guildcreate_send_failed"); }
		if (Sub == TEXT("guilddelete")) { return GC->RequestGuildDelete() ? TEXT("gameclient=guilddelete_requested") : TEXT("gameclient=guilddelete_send_failed"); }
		if (Sub == TEXT("guildstatus")) { return GC->GetGuildSummary(); }
		if (Sub == TEXT("guildinvite") && T.Num() > 2) { return GC->RequestGuildInvite(FCString::Atoi(*T[2])) ? TEXT("gameclient=guildinvite_requested") : TEXT("gameclient=guildinvite_send_failed"); }
		if (Sub == TEXT("guildanswer") && T.Num() > 3) { return GC->RequestGuildInviteAnswer(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]) != 0) ? TEXT("gameclient=guildanswer_requested") : TEXT("gameclient=guildanswer_send_failed"); }
		if (Sub == TEXT("guildmaster") && T.Num() > 2) { return GC->RequestGuildMasterAnswer(FCString::Atoi(*T[2]) != 0) ? TEXT("gameclient=guildmaster_requested") : TEXT("gameclient=guildmaster_send_failed"); }
		if (Sub == TEXT("guildrank") && T.Num() > 3) { return GC->RequestGuildAssignStatus(T[2], FCString::Atoi(*T[3])) ? TEXT("gameclient=guildrank_requested") : TEXT("gameclient=guildrank_send_failed"); }
		if (Sub == TEXT("guildkick") && T.Num() > 2) { return GC->RequestGuildKick(T[2]) ? TEXT("gameclient=guildkick_requested") : TEXT("gameclient=guildkick_send_failed"); }
		if (Sub == TEXT("guildtransfer") && T.Num() > 2) { return GC->RequestGuildTransferLeader(T[2]) ? TEXT("gameclient=guildtransfer_requested") : TEXT("gameclient=guildtransfer_send_failed"); }
		if (Sub == TEXT("guildtype") && T.Num() > 2) { return GC->RequestGuildAssignType(FCString::Atoi(*T[2])) ? TEXT("gameclient=guildtype_requested") : TEXT("gameclient=guildtype_send_failed"); }
		if (Sub == TEXT("guildwar") && T.Num() > 3) { return GC->RequestGuildWar(T[2], FCString::Atoi(*T[3])) ? TEXT("gameclient=guildwar_requested") : TEXT("gameclient=guildwar_send_failed"); }
		if (Sub == TEXT("guildviewport") && T.Num() > 2) { return GC->RequestGuildViewport(FCString::Atoi(*T[2])) ? TEXT("gameclient=guildviewport_requested") : TEXT("gameclient=guildviewport_send_failed"); }
		if (Sub == TEXT("guildwarstatus")) { return GC->GetGuildWarSummary(); }
		if (Sub == TEXT("guildviewstatus")) { return GC->GetGuildViewportSummary(); }
		if (Sub == TEXT("guildautosync") && T.Num() > 2) { GC->SetGuildAutoSync(FCString::Atoi(*T[2]) != 0); return GC->IsGuildAutoSyncEnabled() ? TEXT("gameclient=guildautosync=1") : TEXT("gameclient=guildautosync=0"); }
		if (Sub == TEXT("guildmark") && T.Num() > 2) { TArray<uint8> Mark; AoaGuildWire::HexToMark(T[2], Mark); return GC->RequestGuildMarkUpdate(Mark) ? TEXT("gameclient=guildmark_requested") : TEXT("gameclient=guildmark_send_failed"); }
		if (Sub == TEXT("guildrel") && T.Num() > 4) { return GC->RequestGuildRelation(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4])) ? TEXT("gameclient=guildrel_requested") : TEXT("gameclient=guildrel_send_failed"); }
		if (Sub == TEXT("guildrelbyname") && T.Num() > 4) { return GC->RequestGuildRelationByName(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), T[4]) ? TEXT("gameclient=guildrelbyname_requested") : TEXT("gameclient=guildrelbyname_send_failed"); }
		if (Sub == TEXT("guildrelans") && T.Num() > 5) { return GC->RequestGuildRelationAnswer(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4]) != 0, FCString::Atoi(*T[5])) ? TEXT("gameclient=guildrelans_requested") : TEXT("gameclient=guildrelans_send_failed"); }
		if (Sub == TEXT("guildunionlist")) { return GC->RequestGuildUnionList() ? TEXT("gameclient=guildunionlist_requested") : TEXT("gameclient=guildunionlist_send_failed"); }
		if (Sub == TEXT("guildkickunion") && T.Num() > 2) { return GC->RequestGuildKickUnion(T[2]) ? TEXT("gameclient=guildkickunion_requested") : TEXT("gameclient=guildkickunion_send_failed"); }
		if (Sub == TEXT("guildrelstatus")) { return GC->GetGuildRelationSummary(); }
		if (Sub == TEXT("guildunionstatus")) { return GC->GetUnionListSummary(); }
		if (Sub == TEXT("gensinsert") && T.Num() > 2) { return GC->RequestGensInsert(FCString::Atoi(*T[2])) ? TEXT("gameclient=gensinsert_requested") : TEXT("gameclient=gensinsert_send_failed"); }
		if (Sub == TEXT("gensdelete")) { return GC->RequestGensDelete() ? TEXT("gameclient=gensdelete_requested") : TEXT("gameclient=gensdelete_send_failed"); }
		if (Sub == TEXT("gensreward")) { return GC->RequestGensReward() ? TEXT("gameclient=gensreward_requested") : TEXT("gameclient=gensreward_send_failed"); }
		if (Sub == TEXT("gensmember")) { return GC->RequestGensMember() ? TEXT("gameclient=gensmember_requested") : TEXT("gameclient=gensmember_send_failed"); }
		if (Sub == TEXT("gensstatus")) { return GC->GetGensSummary(); }
		if (Sub == TEXT("npctalk") && T.Num() > 2) { return GC->RequestNpcTalk(FCString::Atoi(*T[2])) ? TEXT("gameclient=npctalk_requested") : TEXT("gameclient=npctalk_send_failed"); }
		if (Sub == TEXT("npctalkclose")) { return GC->RequestNpcTalkClose() ? TEXT("gameclient=npctalkclose_requested") : TEXT("gameclient=npctalkclose_send_failed"); }
		if (Sub == TEXT("snowman")) { return GC->RequestNpcSnowman() ? TEXT("gameclient=snowman_requested") : TEXT("gameclient=snowman_send_failed"); }
		if (Sub == TEXT("leoget")) { return GC->RequestLeoHelper() ? TEXT("gameclient=leoget_requested") : TEXT("gameclient=leoget_send_failed"); }
		if (Sub == TEXT("santaget")) { return GC->RequestSantaClaus() ? TEXT("gameclient=santaget_requested") : TEXT("gameclient=santaget_send_failed"); }
		if (Sub == TEXT("npcstatus")) { return GC->GetNpcTalkSummary(); }
		if (Sub == TEXT("masterstatus")) { return GC->GetMasterStateSummary(); }
		if (Sub == TEXT("shoplist")) { return GC->GetShopListSummary(); }
		if (Sub == TEXT("events")) { return GC->GetServerEventSummary(); }
		if (Sub == TEXT("cashpoint")) { return GC->RequestCashPoint() ? TEXT("cashpoint=requested") : TEXT("cashpoint=fail"); }
		if (Sub == TEXT("cashopen")) { return GC->RequestCashOpen(T.Num() > 2 && FCString::Atoi(*T[2]) != 0) ? TEXT("cashopen=requested") : TEXT("cashopen=fail"); }
		if (Sub == TEXT("cashbuy") && T.Num() > 7) { return GC->RequestCashBuy(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4]), FCString::Atoi(*T[5]), FCString::Atoi(*T[6]), FCString::Atoi(*T[7])) ? TEXT("cashbuy=requested") : TEXT("cashbuy=fail"); }
		if (Sub == TEXT("cashgift") && T.Num() > 8) { return GC->RequestCashGift(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4]), FCString::Atoi(*T[5]), FCString::Atoi(*T[6]), FCString::Atoi(*T[7]), FCString::Atoi(*T[8]), T.Num() > 9 ? T[9] : FString(), T.Num() > 10 ? T[10] : FString()) ? TEXT("cashgift=requested") : TEXT("cashgift=fail"); }
		if (Sub == TEXT("cashlist") && T.Num() > 3) { return GC->RequestCashItemList(FCString::Atoi(*T[2]), FCString::Atoi(*T[3])) ? TEXT("cashlist=requested") : TEXT("cashlist=fail"); }
		if (Sub == TEXT("cashuse") && T.Num() > 5) { return GC->RequestCashItemUse(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4]), FCString::Atoi(*T[5])) ? TEXT("cashuse=requested") : TEXT("cashuse=fail"); }
		if (Sub == TEXT("cashshop")) { return GC->GetCashShopSummary(); }
		if (Sub == TEXT("shopbuy") && T.Num() > 2) { return GC->RequestShopBuy(FCString::Atoi(*T[2])) ? TEXT("shopbuy=requested") : TEXT("shopbuy=fail"); }
		if (Sub == TEXT("shopsell") && T.Num() > 2) { return GC->RequestShopSell(FCString::Atoi(*T[2])) ? TEXT("shopsell=requested") : TEXT("shopsell=fail"); }
		if (Sub == TEXT("shoptrade")) { return GC->GetShopTradeSummary(); }
		if (Sub == TEXT("castlestate")) { return GC->RequestCastleSiegeState() ? TEXT("castlestate=requested") : TEXT("castlestate=fail"); }
		if (Sub == TEXT("castlesummary")) { return GC->GetCastleSiegeSummary(); }
		if (Sub == TEXT("castlereg")) { return GC->RequestCastleSiegeRegister() ? TEXT("castlereg=requested") : TEXT("castlereg=fail"); }
		if (Sub == TEXT("castlegiveup") && T.Num() > 2) { return GC->RequestCastleSiegeGiveUp(FCString::Atoi(*T[2]) != 0) ? TEXT("castlegiveup=requested") : TEXT("castlegiveup=fail"); }
		if (Sub == TEXT("castlereginfo")) { return GC->RequestCastleSiegeGuildRegInfo() ? TEXT("castlereginfo=requested") : TEXT("castlereginfo=fail"); }
		if (Sub == TEXT("castleregmark") && T.Num() > 2) { return GC->RequestCastleSiegeRegMark(FCString::Atoi(*T[2])) ? TEXT("castleregmark=requested") : TEXT("castleregmark=fail"); }
		if (Sub == TEXT("castletaxinfo")) { return GC->RequestCastleSiegeTaxInfo() ? TEXT("castletaxinfo=requested") : TEXT("castletaxinfo=fail"); }
		if (Sub == TEXT("castletax") && T.Num() > 3) { return GC->RequestCastleSiegeTaxChange(FCString::Atoi(*T[2]), FCString::Atoi(*T[3])) ? TEXT("castletax=requested") : TEXT("castletax=fail"); }
		if (Sub == TEXT("castledraw") && T.Num() > 2) { return GC->RequestCastleSiegeMoneyDraw(FCString::Atoi64(*T[2])) ? TEXT("castledraw=requested") : TEXT("castledraw=fail"); }
		if (Sub == TEXT("castleownermark")) { return GC->RequestCastleSiegeOwnerMark() ? TEXT("castleownermark=requested") : TEXT("castleownermark=fail"); }
		// UE-CP-118: Castle Siege NPCs/listas/portao
		if (Sub == TEXT("castlenpcbuy") && T.Num() > 3) { return GC->RequestCastleSiegeNpcBuy(FCString::Atoi(*T[2]), FCString::Atoi(*T[3])) ? TEXT("castlenpcbuy=requested") : TEXT("castlenpcbuy=fail"); }
		if (Sub == TEXT("castlenpcrepair") && T.Num() > 3) { return GC->RequestCastleSiegeNpcRepair(FCString::Atoi(*T[2]), FCString::Atoi(*T[3])) ? TEXT("castlenpcrepair=requested") : TEXT("castlenpcrepair=fail"); }
		if (Sub == TEXT("castlenpcupgrade") && T.Num() > 5) { return GC->RequestCastleSiegeNpcUpgrade(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4]), FCString::Atoi(*T[5])) ? TEXT("castlenpcupgrade=requested") : TEXT("castlenpcupgrade=fail"); }
		if (Sub == TEXT("castlenpclist") && T.Num() > 2) { return GC->RequestCastleSiegeNpcDbList(FCString::Atoi(*T[2])) ? TEXT("castlenpclist=requested") : TEXT("castlenpclist=fail"); }
		if (Sub == TEXT("castleregguilds")) { return GC->RequestCastleSiegeRegGuildList() ? TEXT("castleregguilds=requested") : TEXT("castleregguilds=fail"); }
		if (Sub == TEXT("castleattackguilds")) { return GC->RequestCastleSiegeAttackGuildList() ? TEXT("castleattackguilds=requested") : TEXT("castleattackguilds=fail"); }
		if (Sub == TEXT("castlegate") && T.Num() > 4) { return GC->RequestCastleSiegeGateOperate(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), FCString::Atoi(*T[4])) ? TEXT("castlegate=requested") : TEXT("castlegate=fail"); }
		if (Sub == TEXT("masterlearn") && T.Num() > 2) { return GC->RequestMasterLearn(FCString::Atoi(*T[2])) ? TEXT("gameclient=masterlearn_requested") : TEXT("gameclient=masterlearn_send_failed"); }
		if (Sub == TEXT("cashstatus")) { return GC->GetCashWalletSummary(); }
		if (Sub == TEXT("pkstatus")) { return GC->GetPkDuelSummary(); }
		if (Sub == TEXT("duelstart") && T.Num() > 3) { return GC->RequestDuelStart(FCString::Atoi(*T[2]), T[3]) ? TEXT("gameclient=duelstart_requested") : TEXT("gameclient=duelstart_send_failed"); }
		if (Sub == TEXT("duelok") && T.Num() > 4) { return GC->RequestDuelAnswer(FCString::Atoi(*T[2]) != 0, FCString::Atoi(*T[3]), T[4]) ? TEXT("gameclient=duelok_requested") : TEXT("gameclient=duelok_send_failed"); }
		if (Sub == TEXT("duelend")) { return GC->RequestDuelEnd() ? TEXT("gameclient=duelend_requested") : TEXT("gameclient=duelend_send_failed"); }
		return TEXT("uso: gameclient status|crypto|reload|disconnect|login <acc> <pwd>|charlist|create <slot> <class> <name>|delete <slot> <name>|select <slot>|logout|items|itemlist|guildlist|guildcreate <nome>|guilddelete|guildstatus|guildinvite <idx>|guildanswer <idx> <0/1>|guildmaster <0/1>|guildrank <nome> <status>|guildkick <nome>|guildtransfer <nome>|guildtype <0-2>|guildwar <guilda> <0-3>|guildviewport <num>|guildwarstatus|guildviewstatus|guildautosync <0/1>|guildmark <hex64>|guildrel <idx> <rel 1-2> <req 1-2>|guildrelans <rel> <req> <0/1> <idx>|guildunionlist|guildkickunion <guilda>|guildrelstatus|guildunionstatus");
	}
	if (Cmd == TEXT("cashshop"))
	{
		UWorld* WW = GetWorld();
		UAoaCashShopSubsystem* CS = WW ? WW->GetSubsystem<UAoaCashShopSubsystem>() : nullptr;
		if (!CS) { return TEXT("cashshopsubsystem=null"); }
		if (T.Num() == 1 || T[1].ToLower() == TEXT("status")) { return CS->GetCatalogSummary(); }
		const FString Sub = T[1].ToLower();
		if (Sub == TEXT("reload")) { CS->ReloadConfig(); return CS->GetCatalogSummary(); }
		if (Sub == TEXT("add") && T.Num() > 2) { return CS->AddCash(FCString::Atoi64(*T[2])) ? FString::Printf(TEXT("cash=%lld"), CS->GetCashBalance()) : TEXT("add=fail"); }
		if (Sub == TEXT("products") && T.Num() > 2)
		{
			const int32 N = FMath::Clamp(FCString::Atoi(*T[2]), 1, 30);
			const TArray<FAoaCashProductInfo> P = CS->GetProducts();
			FString Out = FString::Printf(TEXT("products=%d | "), P.Num());
			for (int32 i = 0; i < P.Num() && i < N; ++i) { Out += FString::Printf(TEXT("%d/%d=%s(mu.%d) %dc x%d lv=%d dur=%ds props=%s; "), P[i].BaseIndex, P[i].MainIndex, *P[i].ItemName, P[i].ItemId, P[i].CoinValue, P[i].Quantity, P[i].ItemLevel, P[i].DurationSeconds, *CS->GetProductEnhancementText(P[i])); }
			return Out;
		}
		if (Sub == TEXT("product") && T.Num() > 3)
		{
			FAoaCashProductInfo P;
			if (!CS->FindProduct(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), P)) { return TEXT("product=nao_encontrado_ou_sem_preco"); }
			return CS->GetProductDetailText(P);
		}
		if (Sub == TEXT("purchases")) { return CS->GetPurchasesSummary(); }
		if (Sub == TEXT("expire")) { CS->ProcessExpired(this); return CS->GetPurchasesSummary(); }
		if (Sub == TEXT("expireall")) { return CS->ExpireAllNow(this) + TEXT(" | ") + CS->GetPurchasesSummary(); }
		if (Sub == TEXT("offset") && T.Num() > 2) { CS->AddTimeOffset(FCString::Atod(*T[2])); return FString::Printf(TEXT("offset=%.0f"), CS->GetTimeOffset()); }
		if (Sub == TEXT("packages") && T.Num() > 2)
		{
			const int32 N = FMath::Clamp(FCString::Atoi(*T[2]), 1, 30);
			const TArray<FAoaCashPackageInfo> P = CS->GetPackages();
			FString Out = FString::Printf(TEXT("packages=%d | "), P.Num());
			for (int32 i = 0; i < P.Num() && i < N; ++i) { Out += FString::Printf(TEXT("%d/%d=%s(mu.%d) cat=%d %dc gp=%d comps=%d; "), P[i].BaseIndex, P[i].MainIndex, *P[i].ItemName, P[i].ItemId, P[i].Category, P[i].CoinValue, P[i].BonusGP, P[i].ComponentBase.Num()); }
			return Out;
		}
		if (Sub == TEXT("package") && T.Num() > 3)
		{
			FAoaCashPackageInfo P;
			if (!CS->FindPackage(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), P)) { return TEXT("package=nao_encontrado_ou_sem_preco"); }
			return CS->GetPackageDetailText(P);
		}
		if (Sub == TEXT("buy") && T.Num() > 3) { return CS->BuyProduct(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), this); }
		if (Sub == TEXT("pkg") && T.Num() > 3) { return CS->BuyPackage(FCString::Atoi(*T[2]), FCString::Atoi(*T[3]), this); }
		if (Sub == TEXT("sync")) { return CS->SyncToServer(this); }
		if (Sub == TEXT("pull")) { return CS->PullFromServer(this); }
		if (Sub == TEXT("serverwallet")) { return CS->GetServerWalletText(); }
		return TEXT("uso: cashshop status|reload|add <n>|products [n]|product <base> <main>|packages [n]|package <base> <main>|buy <base> <main>|pkg <base> <main>|purchases|expire|expireall|offset <segundos>|sync|pull|serverwallet");
	}
	if (Cmd == TEXT("warps") || Cmd == TEXT("warp"))
	{
		UWorld* WW = GetWorld();
		UAoaOriginalWarpSubsystem* WS = WW ? WW->GetSubsystem<UAoaOriginalWarpSubsystem>() : nullptr;
		if (!WS) { return TEXT("warpsubsystem=null"); }
		if (Cmd == TEXT("warps")) { return WS->GetWarpListText(!(T.Num() > 1 && T[1].ToLower() == TEXT("all"))); }
		if (T.Num() < 2) { return WS->GetLastResult(); }
		return WS->TryWarp(FCString::Atoi(*T[1]), this);
	}
	if (Cmd == TEXT("quests") || Cmd == TEXT("quest"))
	{
		UWorld* WW = GetWorld();
		UAoaOriginalQuestSubsystem* QS = WW ? WW->GetSubsystem<UAoaOriginalQuestSubsystem>() : nullptr;
		if (!QS) { return TEXT("questsubsystem=null"); }
		if (Cmd == TEXT("quests")) { return QS->GetStatus(); }
		if (T.Num() == 1) { return QS->GetStatus(); }
		const FString Sub = T[1].ToLower();
		if (Sub == TEXT("reload")) { QS->ReloadConfig(); return QS->GetStatus(); }
		if (Sub == TEXT("status")) { return QS->GetStatus(); }
		if (Sub == TEXT("reset")) { QS->ResetProgress(); return QS->GetStatus(); }
		if (Sub == TEXT("save")) { QS->SaveProgress(this); return QS->GetPersistenceSummary(this); }
		if (Sub == TEXT("load")) { QS->LoadProgress(this); return QS->GetStatus() + TEXT(" | ") + QS->GetPersistenceSummary(this); }
		if (Sub == TEXT("forget")) { QS->ClearMemoryOnly(); return QS->GetStatus() + TEXT(" | ") + QS->GetPersistenceSummary(this); }
		if (Sub == TEXT("loadserver")) { QS->RequestServerLoad(this); return QS->GetPersistenceSummary(this); }
		if (Sub == TEXT("persist")) { return QS->GetPersistenceSummary(this) + TEXT(" | bytes=") + QS->GetQuestBytesHex(); }
		if (Sub == TEXT("accept") && T.Num() > 2) { return QS->AcceptQuest(FCString::Atoi(*T[2]), this); }
		if (Sub == TEXT("turnin") && T.Num() > 2) { return QS->TurnInQuest(FCString::Atoi(*T[2]), this); }
		if (Sub == TEXT("prepare") && T.Num() > 2) { return QS->PrepareQuestKit(FCString::Atoi(*T[2]), this); }
		if (Sub == TEXT("progress") && T.Num() > 2) { return QS->GetProgressText(FCString::Atoi(*T[2]), this); }
		if (Sub == TEXT("kill") && T.Num() > 2)
		{
			const int32 Mon = FCString::Atoi(*T[2]);
			const int32 N = T.Num() > 3 ? FCString::Atoi(*T[3]) : 1;
			return QS->DevRegisterKill(Mon, N);
		}
		return TEXT("uso: quests | quest status|reload|reset|accept <q>|prepare <q>|turnin <q>|progress <q>|kill <monsterId> [n]|save|load|forget|loadserver|persist");
	}
	if (Cmd == TEXT("expinv"))
	{
		UWorld* WW = GetWorld();
		UAoaExpandedInventorySubsystem* Ex = WW ? WW->GetSubsystem<UAoaExpandedInventorySubsystem>() : nullptr;
		if (!Ex) { return TEXT("expinv=null"); }
		const FString Sub = T.Num() > 1 ? T[1].ToLower() : TEXT("status");
		if (Sub == TEXT("status")) { Ex->ApplyToCharacter(this); return Ex->GetSummary(this); }
		if (Sub == TEXT("reload")) { Ex->ReloadConfig(); Ex->LoadStore(); Ex->ApplyToCharacter(this); return Ex->GetSummary(this); }
		if (Sub == TEXT("apply")) { Ex->ApplyToCharacter(this); return Ex->GetSummary(this); }
		if (Sub == TEXT("grant")) { const FString R = Ex->GrantExpandItem(this); Ex->ApplyToCharacter(this); return R; }
		if (Sub == TEXT("expand") || Sub == TEXT("use")) { const FString R = Ex->TryExpandWithItem(this); return R; }
		if (Sub == TEXT("reset")) { const FString R = Ex->ResetCharacter(this); return R; }
		return TEXT("uso: expinv status|reload|apply|grant|expand|reset");
	}
	if (Cmd == TEXT("warehouse"))
	{
		UWorld* WW = GetWorld();
		UAoaWarehouseSubsystem* Wh = WW ? WW->GetSubsystem<UAoaWarehouseSubsystem>() : nullptr;
		if (!Wh) { return TEXT("warehouse=null"); }
		const FString Sub = T.Num() > 1 ? T[1].ToLower() : TEXT("status");
		if (Sub == TEXT("status")) { return Wh->GetSummary(this); }
		if (Sub == TEXT("reload")) { Wh->ReloadConfig(); Wh->SetAccount(Wh->ResolveAccount(this)); Wh->Reload(); return Wh->GetSummary(this); }
		if (Sub == TEXT("account") && T.Num() > 2) { Wh->SetAccount(T[2]); return Wh->GetSummary(this); }
		if (Sub == TEXT("slots")) { const int32 Page = T.Num() > 2 ? FMath::Clamp(FCString::Atoi(*T[2]) - 1, 0, 1) : 0; return Wh->GetSlotsText(Page, this); }
		if (Sub == TEXT("deposit") && T.Num() > 2) { return Wh->DepositInventoryIndex(this, FCString::Atoi(*T[2])); }
		if (Sub == TEXT("withdraw") && T.Num() > 2) { return Wh->WithdrawSlot(this, FCString::Atoi(*T[2])); }
		if (Sub == TEXT("grantexpand")) { return Wh->GrantExpandItem(this); }
		if (Sub == TEXT("expand")) { return Wh->ExpandWarehouse(this); }
		if (Sub == TEXT("save")) { Wh->SaveExtStore(); return Wh->GetSummary(this); }
		return TEXT("uso: warehouse status|reload|account <acc>|slots [1/2]|deposit <index>|withdraw <slot>|grantexpand|expand|save");
	}
	if (Cmd == TEXT("master"))
	{
		UWorld* WW = GetWorld();
		UAoaMasterSkillSubsystem* Mt = WW ? WW->GetSubsystem<UAoaMasterSkillSubsystem>() : nullptr;
		if (!Mt) { return TEXT("master=null"); }
		const FString Sub = T.Num() > 1 ? T[1].ToLower() : TEXT("status");
		if (Sub == TEXT("status")) { return Mt->GetSummary(this); }
		if (Sub == TEXT("reload")) { Mt->ReloadConfig(); Mt->LoadTree(); Mt->LoadStore(); Mt->ApplyAttributeEffects(this); return Mt->GetSummary(this); }
		if (Sub == TEXT("reset")) { return Mt->ResetCharacter(this); }
		if (Sub == TEXT("learn") && T.Num() > 2) { return Mt->LearnNode(this, FCString::Atoi(*T[2])); }
		if (Sub == TEXT("unlearn") && T.Num() > 2) { return Mt->UnlearnNode(this, FCString::Atoi(*T[2])); }
		if (Sub == TEXT("class") && T.Num() > 2) { return Mt->SetClass(T[2]) ? FString::Printf(TEXT("class=%s"), *Mt->GetClass()) : TEXT("class=0"); }
		if (Sub == TEXT("group") && T.Num() > 2) { const int32 Page = T.Num() > 3 ? FCString::Atoi(*T[3]) - 1 : 0; return Mt->GetGroupSummary(this, FCString::Atoi(*T[2]), FMath::Max(0, Page), 7); }
		if (Sub == TEXT("node") && T.Num() > 2) { return Mt->GetNodeStatusText(this, FCString::Atoi(*T[2])); }
		if (Sub == TEXT("effects")) { return Mt->GetEffectsText(this) + TEXT(" | ") + GetPrimaryStatsText(); }
		if (Sub == TEXT("combat")) { return Mt->GetCombatEffectsText(this); }
		if (Sub == TEXT("apply")) { Mt->ApplyAttributeEffects(this); return FString::Printf(TEXT("apply=ok %s"), *Mt->GetEffectsText(this)); }
		if (Sub == TEXT("sync")) { return Mt->SyncToServer(this); }
		if (Sub == TEXT("pull")) { return Mt->PullFromServer(this); }
		if (Sub == TEXT("serverstate")) { return Mt->GetServerStateText(this); }
		return TEXT("uso: master status|reload|reset|learn <id>|unlearn <id>|class <DW/DK/FE/MG/DL/SU/RF>|group <1-3> [page]|node <id>|effects|combat|apply|sync|pull|serverstate");
	}
	if (Cmd == TEXT("attrs"))
	{
		return GetPrimaryStatsText();
	}
	if (Cmd == TEXT("guildlocal"))
	{
		return Social ? FString::Printf(TEXT("guildlocal=%s"), *Social->FormatGuild()) : FString(TEXT("guildlocal=null"));
	}
	if (Cmd == TEXT("guilddisbandlocal"))
	{
		if (!Social) { return TEXT("guilddisbandlocal=null"); }
		const FAoaSocialResult R = Social->DisbandGuild(Social->GetPlayerName());
		return FString::Printf(TEXT("guilddisbandlocal=%d detail=%s"), R.bSuccess ? 1 : 0, *R.Detail);
	}
	if (Cmd == TEXT("guildnamed") && T.Num() > 1 && Social)
	{
		// UE-CP-089: cria guilda local com nome customizado (<=8 chars) para testar auto-sync Social -> GameServer
		const FAoaSocialResult R = Social->CreateGuild(T[1], Social->GetPlayerName(), CharacterLevel);
		return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail);
	}
	if (Cmd == TEXT("guildally") && T.Num() > 1 && Social)
	{
		const FAoaSocialResult R = Social->ProposeGuildAlliance(Social->GetPlayerName(), T[1], 0);
		return FString::Printf(TEXT("guildally=%d detail=%s | %s"), R.bSuccess ? 1 : 0, *R.Detail, *Social->FormatGuildRelations());
	}
	if (Cmd == TEXT("guildrelaccept") && Social)
	{
		const FAoaSocialResult R = Social->AnswerGuildAlliance(Social->GetPlayerName(), true);
		return FString::Printf(TEXT("guildrelaccept=%d detail=%s | %s"), R.bSuccess ? 1 : 0, *R.Detail, *Social->FormatGuildRelations());
	}
	if (Cmd == TEXT("guildreldeny") && Social)
	{
		const FAoaSocialResult R = Social->AnswerGuildAlliance(Social->GetPlayerName(), false);
		return FString::Printf(TEXT("guildreldeny=%d detail=%s | %s"), R.bSuccess ? 1 : 0, *R.Detail, *Social->FormatGuildRelations());
	}
	if (Cmd == TEXT("guildrival") && T.Num() > 1 && Social)
	{
		const FAoaSocialResult R = Social->DeclareGuildRival(Social->GetPlayerName(), T[1], 0);
		return FString::Printf(TEXT("guildrival=%d detail=%s | %s"), R.bSuccess ? 1 : 0, *R.Detail, *Social->FormatGuildRelations());
	}
	if (Cmd == TEXT("guildrelremove") && T.Num() > 1 && Social)
	{
		const FAoaSocialResult R = Social->RemoveGuildRelation(Social->GetPlayerName(), T[1]);
		return FString::Printf(TEXT("guildrelremove=%d detail=%s | %s"), R.bSuccess ? 1 : 0, *R.Detail, *Social->FormatGuildRelations());
	}
	if (Cmd == TEXT("guildrels"))
	{
		return Social ? FString::Printf(TEXT("guildrels guild=%s mark=%s | %s | %s"), *Social->GetGuildName(), *Social->GetGuildMarkHex(), *Social->FormatGuildRelations(), *Social->FormatGuild()) : FString(TEXT("guildrels=null"));
	}
	if (Cmd == TEXT("guildmarklocal") && T.Num() > 1 && Social)
	{
		TArray<uint8> Mark; AoaGuildWire::HexToMark(T[1], Mark);
		Social->SetGuildMark(Mark);
		return FString::Printf(TEXT("guildmarklocal=%s"), *Social->GetGuildMarkHex());
	}
	if (Cmd == TEXT("hudemblem"))
	{
		APlayerController* PC = Cast<APlayerController>(GetController());
		AAoaHud* Hud = PC ? Cast<AAoaHud>(PC->GetHUD()) : nullptr;
		return Hud ? FString::Printf(TEXT("hud=%s"), *Hud->GetEmblemSummary()) : FString(TEXT("hudemblem=null"));
	}
	if (Cmd == TEXT("socialbackup") && Social)
	{
		const FAoaSocialBackup B = Social->BackupState();
		FString Why;
		const bool bOk = Social->RestoreState(B, Why);
		return FString::Printf(TEXT("socialbackup=%d why=%s | guild=%s mark=%s | %s"), bOk ? 1 : 0, *Why, *Social->GetGuildName(), *Social->GetGuildMarkHex(), *Social->FormatGuildRelations());
	}
	if (Cmd == TEXT("guildpush") || Cmd == TEXT("guildget") || Cmd == TEXT("guildpull") || Cmd == TEXT("guildlast"))
	{
		UWorld* WW = GetWorld();
		UAoaGameServerSubsystem* GS = WW ? WW->GetSubsystem<UAoaGameServerSubsystem>() : nullptr;
		if (!GS) { return TEXT("gameserver=null"); }
		if (Cmd == TEXT("guildlast")) { return GS->GetLastGuildSyncSummary(); }
		if (Cmd == TEXT("guildpull"))
		{
			FAoaGuildRecordWire Rec;
			if (!Social) { return TEXT("guildpull=0 reason=sem_social"); }
			if (!GS->GetLastGuildRecord(Rec)) { return TEXT("guildpull=0 reason=nenhum_registro_do_dataserver"); }
			const bool bOk = Social->ApplyGuildSyncRecord(Rec);
			return FString::Printf(TEXT("guildpull=%d guild=%s members=%d | %s"), bOk ? 1 : 0, *Social->GetGuildName(), Social->GetGuildMembers().Num(), *Social->FormatGuild());
		}
		FString Account = T.Num() > 1 ? T[1] : FString();
		FString Char = T.Num() > 2 ? T[2] : FString();
		if (Account.IsEmpty())
		{
			if (UAoaGameClientSubsystem* GC = WW->GetSubsystem<UAoaGameClientSubsystem>()) { Account = GC->GetCurrentAccount(); }
			if (Account.IsEmpty()) { Account = TEXT("teste"); }
		}
		if (Char.IsEmpty()) { Char = Social ? Social->GetPlayerName() : FString(TEXT("Aventureiro")); if (Char.IsEmpty()) { Char = TEXT("Aventureiro"); } }
		if (Cmd == TEXT("guildget"))
		{
			GS->SendDataGuildGet(Account, Char);
			return FString::Printf(TEXT("guildget=requested account=%s char=%s"), *Account, *Char);
		}
		if (!Social) { return TEXT("guildpush=0 reason=sem_social"); }
		const FAoaGuildRecordWire Rec = Social->BuildGuildSyncRecord();
		GS->SendDataGuildSave(Account, Char, Rec);
		return FString::Printf(TEXT("guildpush=requested account=%s char=%s guild=%s master=%s members=%d score=%d"), *Account, *Char, *Rec.GuildName, *Rec.Master, Rec.Members.Num(), Rec.Score);
	}
	if (Cmd == TEXT("minimap"))
	{
		const FString Sub = T.Num() > 1 ? T[1].ToLower() : TEXT("status");
		if (Sub == TEXT("show")) { ShowClientMinimap(); return GetClassicMinimapWidget() ? GetClassicMinimapWidget()->GetSummary() : TEXT("minimap=null"); }
		if (Sub == TEXT("hide")) { HideClientMinimap(); return TEXT("minimap=hidden"); }
		if (Sub == TEXT("reload")) { if (ClassicMinimapWidget) { ClassicMinimapWidget->DevReloadConfig(); return ClassicMinimapWidget->GetSummary(); } return TEXT("minimap=fechado"); }
		if (Sub == TEXT("range") && T.Num() > 2) { if (!ClassicMinimapWidget) { ShowClientMinimap(); } if (ClassicMinimapWidget) { ClassicMinimapWidget->DevSetRange(FCString::Atoi(*T[2])); return ClassicMinimapWidget->GetSummary(); } return TEXT("minimap=null"); }
		if (Sub == TEXT("size") && T.Num() > 2) { if (!ClassicMinimapWidget) { ShowClientMinimap(); } if (ClassicMinimapWidget) { ClassicMinimapWidget->DevSetSize(FCString::Atoi(*T[2])); return ClassicMinimapWidget->GetSummary(); } return TEXT("minimap=null"); }
		if (Sub == TEXT("texture") && T.Num() > 2) { if (!ClassicMinimapWidget) { ShowClientMinimap(); } if (ClassicMinimapWidget) { ClassicMinimapWidget->DevSetUseTexture(FCString::Atoi(*T[2]) != 0); return ClassicMinimapWidget->GetSummary(); } return TEXT("minimap=null"); }
		if (Sub == TEXT("grid") && T.Num() > 2) { if (!ClassicMinimapWidget) { ShowClientMinimap(); } if (ClassicMinimapWidget) { ClassicMinimapWidget->DevSetShowGrid(FCString::Atoi(*T[2]) != 0); return ClassicMinimapWidget->GetSummary(); } return TEXT("minimap=null"); }
		if (!ClassicMinimapWidget) { ShowClientMinimap(); }
		if (!ClassicMinimapWidget) { return TEXT("minimap=null"); }
		ClassicMinimapWidget->RefreshNow();
		return FString::Printf(TEXT("visible=%d %s"), IsClientMinimapVisible() ? 1 : 0, *ClassicMinimapWidget->GetSummary());
	}
	if (Cmd == TEXT("cfg"))
	{
		const FString Sub = T.Num() > 1 ? T[1].ToLower() : TEXT("status");
		APlayerController* PC = Cast<APlayerController>(GetController());
		if (!ClassicConfigEditorWidget && PC)
		{
			ClassicConfigEditorWidget = CreateWidget<UAoaClassicConfigEditorWidget>(PC);
			if (ClassicConfigEditorWidget) { ClassicConfigEditorWidget->SetContext(this); }
		}
		if (!ClassicConfigEditorWidget) { return TEXT("cfg=null"); }
		UAoaClassicConfigEditorWidget* Cf = ClassicConfigEditorWidget;
		if (Sub == TEXT("status")) { return Cf->GetSummary(); }
		if (Sub == TEXT("reload")) { return Cf->DevReload(); }
		if (Sub == TEXT("save")) { return Cf->DevSave(); }
		if (Sub == TEXT("apply")) { return Cf->DevApply(); }
		if (Sub == TEXT("saveapply")) { return Cf->DevSaveAndApply(); }
		if (Sub == TEXT("get") && T.Num() > 3) { return Cf->DevFindText(T[2], T[3]); }
		if (Sub == TEXT("set") && T.Num() > 4)
		{
			FString Rest;
			for (int32 i = 4; i < T.Num(); ++i) { if (i > 4) { Rest += TEXT(" "); } Rest += T[i]; }
			return Cf->DevSetValue(T[2], T[3], Rest);
		}
		if (Sub == TEXT("entries"))
		{
			FString Out = FString::Printf(TEXT("entries=%d | "), Cf->GetEntryCount());
			for (int32 i = 0; i < Cf->GetEntryCount(); ++i) { Out += Cf->GetEntryText(i) + TEXT("; "); }
			return Out;
		}
		if (Sub == TEXT("arrays")) { return Cf->GetArraysDump(); }
		if (Sub == TEXT("arrayget") && T.Num() > 3) { return Cf->GetArrayText(T[2], T[3]); }
		if (Sub == TEXT("arrayset") && T.Num() > 5)
		{
			FString Rest;
			for (int32 i = 5; i < T.Num(); ++i) { if (i > 5) { Rest += TEXT(" "); } Rest += T[i]; }
			return Cf->DevSetArrayElement(T[2], T[3], FCString::Atoi(*T[4]), Rest);
		}
		if (Sub == TEXT("arrayadd") && T.Num() > 4)
		{
			FString Rest;
			for (int32 i = 4; i < T.Num(); ++i) { if (i > 4) { Rest += TEXT(" "); } Rest += T[i]; }
			return Cf->DevAddArrayElement(T[2], T[3], Rest);
		}
		if (Sub == TEXT("arrayremove") && T.Num() > 4) { return Cf->DevRemoveArrayElement(T[2], T[3], FCString::Atoi(*T[4])); }
		if (Sub == TEXT("arrayadjust") && T.Num() > 5) { return Cf->DevArrayAdjust(T[2], T[3], FCString::Atoi(*T[4]), FCString::Atoi(*T[5])); }
		if (Sub == TEXT("arraymode") && T.Num() > 2) { Cf->DevSetArrayMode(FCString::Atoi(*T[2]) != 0); return Cf->GetSummary(); }
		// UE-CP-105: arrays de objetos (ex.: game_server.pk_safe_zones) por campo
		if (Sub == TEXT("objectget") && T.Num() > 5) { return Cf->GetObjectFieldText(T[2], T[3], FCString::Atoi(*T[4]), T[5]); }
		if (Sub == TEXT("objectfields") && T.Num() > 4) { return Cf->GetObjectFieldsText(T[2], T[3], FCString::Atoi(*T[4])); }
		if (Sub == TEXT("objectset") && T.Num() > 6)
		{
			FString Rest;
			for (int32 i = 6; i < T.Num(); ++i) { if (i > 6) { Rest += TEXT(" "); } Rest += T[i]; }
			return Cf->DevSetObjectField(T[2], T[3], FCString::Atoi(*T[4]), T[5], Rest);
		}
		if (Sub == TEXT("objectadd") && T.Num() > 3) { return Cf->DevAddObjectElement(T[2], T[3]); }
		return TEXT("uso: cfg status|reload|save|apply|saveapply|get <secao> <chave>|set <secao> <chave> <valor>|entries|arrays|arrayget <secao> <chave>|arrayset <secao> <chave> <idx> <valor>|arrayadd <secao> <chave> [valor]|arrayremove <secao> <chave> <idx>|arrayadjust <secao> <chave> <idx> <delta>|arraymode <0/1>|objectget <secao> <chave> <idx> <campo>|objectfields <secao> <chave> <idx>|objectset <secao> <chave> <idx> <campo> <valor>|objectadd <secao> <chave>");
	}
	return TEXT("comando desconhecido");
}

FString AAoaCharacter::DevConnectServerCommand(const FString& Command)
{
	UWorld* W = GetWorld();
	UAoaConnectServerSubsystem* CS = W ? W->GetSubsystem<UAoaConnectServerSubsystem>() : nullptr;
	if (!CS) { return TEXT("connectserver=null"); }
	const FString Cmd = Command.TrimStartAndEnd().ToLower();
	if (Cmd == TEXT("start")) { const bool b = CS->StartServer(); return FString::Printf(TEXT("start=%d "), b ? 1 : 0) + CS->GetStatus(); }
	if (Cmd == TEXT("stop")) { CS->StopServer(); return CS->GetStatus(); }
	if (Cmd == TEXT("restart")) { const bool b = CS->RestartServer(); return FString::Printf(TEXT("restart=%d "), b ? 1 : 0) + CS->GetStatus(); }
	if (Cmd == TEXT("reload")) { CS->ReloadConfig(); return CS->GetStatus(); }
	if (Cmd == TEXT("list")) { return CS->GetServerListSummary(); }
	if (Cmd == TEXT("counters")) { return CS->GetCounters(); }
	return FString::Printf(TEXT("status: %s | %s | %s"), *CS->GetStatus(), *CS->GetServerListSummary(), *CS->GetCounters());
}

FString AAoaCharacter::DevGameServerCommand(const FString& Command)
{
	UWorld* W = GetWorld();
	UAoaGameServerSubsystem* GS = W ? W->GetSubsystem<UAoaGameServerSubsystem>() : nullptr;
	if (!GS) { return TEXT("gameserver=null"); }
	const FString Cmd = Command.TrimStartAndEnd().ToLower();
	TArray<FString> Tok;
	Command.TrimStartAndEnd().ParseIntoArray(Tok, TEXT(" "), true);
	if (Cmd == TEXT("start")) { const bool b = GS->StartServer(); return FString::Printf(TEXT("start=%d "), b ? 1 : 0) + GS->GetStatus(); }
	if (Cmd == TEXT("stop")) { GS->StopServer(); return GS->GetStatus(); }
	if (Cmd == TEXT("restart")) { const bool b = GS->RestartServer(); return FString::Printf(TEXT("restart=%d "), b ? 1 : 0) + GS->GetStatus(); }
	if (Cmd == TEXT("reload")) { GS->ReloadConfig(); return GS->GetStatus(); }
	if (Cmd == TEXT("sessions")) { return GS->GetSessionSummary(); }
	if (Cmd == TEXT("guildsessions")) { return GS->GetGuildSessionsSummary(); }
	if (Cmd == TEXT("live")) { const bool b = GS->SendLiveNow(); return FString::Printf(TEXT("live=%d "), b ? 1 : 0) + GS->GetCounters(); }
	if (Cmd == TEXT("accounts")) { return FString::Printf(TEXT("accounts=%d file=%s"), GS->GetAccountCount(), *GS->GetAccountsFilePath()); }
	if (Cmd == TEXT("save")) { return GS->SaveAccounts() ? TEXT("saved=1") : TEXT("saved=0"); }
	const FString Tok0 = Tok.Num() > 0 ? Tok[0].ToLower() : FString();
	if (Tok0 == TEXT("datapull"))
	{
		GS->RequestDataPull();
		return FString::Printf(TEXT("datapull=requested %s"), *GS->GetCounters());
	}
	if (Tok0 == TEXT("chars") && Tok.Num() > 1) { return GS->GetAccountCharsSummary(Tok[1]); }
	if (Tok0 == TEXT("inv") && Tok.Num() > 2) { return GS->GetAccountInventorySummary(Tok[1], FCString::Atoi(*Tok[2])); }
	if (Tok0 == TEXT("guildwarkill") && Tok.Num() > 2) { return GS->AwardGuildWarKill(Tok[1], Tok[2]); }
	if (Tok0 == TEXT("guildunion") && Tok.Num() > 1) { return GS->GetGuildUnionSummary(Tok[1]); }
	if (Tok0 == TEXT("gens")) { return Tok.Num() > 1 ? GS->GetGensMemberSummary(Tok[1]) : GS->GetGensSummary(); }
	if (Tok0 == TEXT("genslast")) { return GS->GetLastGensSummary(); }
	if (Tok0 == TEXT("genskill") && Tok.Num() > 2) { return GS->AwardGensKill(Tok[1], Tok[2]); }
	if (Tok0 == TEXT("gensparty") && Tok.Num() > 2) { return GS->SetGensPartyState(Tok[1], FCString::Atoi(*Tok[2]) != 0); }
	if (Tok0 == TEXT("gensdisablemove") && Tok.Num() > 1) { return GS->SendGensDisableMoveTo(Tok[1]); }
	if (Tok0 == TEXT("gensviewport")) { return GS->GetGensViewportSummary(); }
	if (Tok0 == TEXT("npctalk")) { return Tok.Num() > 1 ? GS->GetNpcTalkMemberSummary(Tok[1]) : GS->GetNpcTalkSummary(); }
	if (Tok0 == TEXT("npctalklast")) { return GS->GetLastNpcTalkResult(); }
	if (Tok0 == TEXT("givezen") && Tok.Num() > 2) { return GS->GiveZenTo(Tok[1], FCString::Atoi64(*Tok[2])); }
	if (Tok0 == TEXT("master")) { return Tok.Num() > 1 ? GS->GetMasterSummary(Tok[1]) : GS->GetMasterSummary(); }
	if (Tok0 == TEXT("masterlast")) { return GS->GetLastMasterResult(); }
	if (Tok0 == TEXT("masterlevelup") && Tok.Num() > 1) { return GS->SendMasterLevelUpTo(Tok[1]); }
	if (Tok0 == TEXT("cash")) { return Tok.Num() > 1 ? GS->GetCashSummary(Tok[1]) : GS->GetCashSummary(); }
	if (Tok0 == TEXT("cashlast")) { return GS->GetLastCashResult(); }
	if (Tok0 == TEXT("cashgive") && Tok.Num() > 3) { return GS->GiveCashTo(Tok[1], FCString::Atoi64(*Tok[2]), Tok.Num() > 4 ? FCString::Atoi64(*Tok[3]) : 0, Tok.Num() > 5 ? FCString::Atoi64(*Tok[4]) : 0); }
	if (Tok0 == TEXT("cashclient")) { return GS->GetCashClientSummary(Tok.Num() > 1 ? Tok[1] : FString()); }
	if (Tok0 == TEXT("cashperiodic")) { return GS->CashPeriodicDev(Tok.Num() > 2 ? Tok[1] : FString(), Tok.Num() > 2 ? Tok[2] : FString(), Tok.Num() > 3 ? FCString::Atoi(*Tok[3]) : 0, Tok.Num() > 4 ? FCString::Atoi(*Tok[4]) : 0); }
	if (Tok0 == TEXT("shoptrade")) { return GS->GetShopTradeSummary(); }
	if (Tok0 == TEXT("castlestate")) { return GS->CastleSiegeDev(Tok.Num() > 1 ? Tok[1].ToLower() : TEXT("status"), Tok.Num() > 2 ? Tok[2] : FString(), Tok.Num() > 3 ? Tok[3] : FString(), Tok.Num() > 4 ? Tok[4] : FString(), Tok.Num() > 5 ? Tok[5] : FString()); }
	if (Tok0 == TEXT("addinv") && Tok.Num() > 5) { return GS->AddInventoryItemDev(Tok[1], FCString::Atoi(*Tok[2]), FCString::Atoi(*Tok[3]), FCString::Atoi(*Tok[4]), FCString::Atoi(*Tok[5])); }
	if (Tok0 == TEXT("pk")) { return Tok.Num() > 1 ? GS->GetPkSummary(Tok[1]) : GS->GetPkSummary(); }
	if (Tok0 == TEXT("pklast")) { return GS->GetLastPvpRuleResult(); }
	if (Tok0 == TEXT("pvpcheck") && Tok.Num() > 2)
	{
		const int32 M = Tok.Num() > 3 ? FCString::Atoi(*Tok[3]) : -1;
		const int32 X = Tok.Num() > 4 ? FCString::Atoi(*Tok[4]) : -1;
		const int32 Y = Tok.Num() > 5 ? FCString::Atoi(*Tok[5]) : -1;
		return GS->CheckPvpAttack(Tok[1], Tok[2], M, X, Y);
	}
	if (Tok0 == TEXT("warpcheck") && Tok.Num() > 1) { return GS->CheckWarpBlocked(Tok[1]); }
	if (Tok0 == TEXT("pktick") && Tok.Num() > 2) { return GS->PkAddTime(Tok[1], FCString::Atoi(*Tok[2])); }
	if (Tok0 == TEXT("pvpk") && Tok.Num() > 2)
	{
		const int32 M = Tok.Num() > 3 ? FCString::Atoi(*Tok[3]) : -1;
		const int32 X = Tok.Num() > 4 ? FCString::Atoi(*Tok[4]) : -1;
		const int32 Y = Tok.Num() > 5 ? FCString::Atoi(*Tok[5]) : -1;
		return GS->ApplyPvpKill(Tok[1], Tok[2], M, X, Y);
	}
	if (Tok0 == TEXT("setlevel") && Tok.Num() > 3) { return GS->SetCharLevel(Tok[1], FCString::Atoi(*Tok[2]), FCString::Atoi(*Tok[3])); }
	if (Tok0 == TEXT("duel")) { return GS->GetDuelSummary(); }
	if (Tok0 == TEXT("duellast")) { return GS->GetLastDuelResult(); }
	if (Tok0 == TEXT("fillinv") && Tok.Num() > 3) { return GS->FillInventoryBag(Tok[1], FCString::Atoi(*Tok[2]), FCString::Atoi(*Tok[3]), Tok.Num() > 4 ? FCString::Atoi(*Tok[4]) : 7309); }
	return FString::Printf(TEXT("status: %s | %s | %s"), *GS->GetStatus(), *GS->GetSessionSummary(), *GS->GetCounters());
}

FString AAoaCharacter::DevJoinServerCommand(const FString& Command)
{
	UWorld* W = GetWorld();
	UAoaJoinServerSubsystem* JS = W ? W->GetSubsystem<UAoaJoinServerSubsystem>() : nullptr;
	if (!JS) { return TEXT("joinserver=null"); }
	TArray<FString> T;
	Command.TrimStartAndEnd().ParseIntoArray(T, TEXT(" "), true);
	const FString Cmd = T.Num() > 0 ? T[0].ToLower() : FString();
	if (Cmd == TEXT("start")) { const bool b = JS->StartServer(); return FString::Printf(TEXT("start=%d "), b ? 1 : 0) + JS->GetStatus(); }
	if (Cmd == TEXT("stop")) { JS->StopServer(); return JS->GetStatus(); }
	if (Cmd == TEXT("restart")) { const bool b = JS->RestartServer(); return FString::Printf(TEXT("restart=%d "), b ? 1 : 0) + JS->GetStatus(); }
	if (Cmd == TEXT("reload")) { JS->ReloadConfig(); return JS->GetStatus(); }
	if (Cmd == TEXT("accounts")) { return JS->GetAccountsSummary(); }
	if (Cmd == TEXT("account") && T.Num() > 1) { return JS->GetAccountSummary(T[1]); }
	if (Cmd == TEXT("sessions")) { return JS->GetSessionSummary(); }
	if (Cmd == TEXT("servers")) { return JS->GetServerSummary(); }
	if (Cmd == TEXT("counters")) { return JS->GetCounters(); }
	if (Cmd == TEXT("live")) { const bool b = JS->SendLiveNow(); return FString::Printf(TEXT("live=%d "), b ? 1 : 0) + JS->GetCounters(); }
	if (Cmd == TEXT("addaccount") && T.Num() > 2) { return JS->AddAccount(T[1], T[2], T.Num() > 3 ? FCString::Atoi(*T[3]) : 0) ? TEXT("addaccount=1") : TEXT("addaccount=0"); }
	if (Cmd == TEXT("level") && T.Num() > 2) { return JS->SetAccountLevel(T[1], FCString::Atoi(*T[2])) ? TEXT("level=1") : TEXT("level=0"); }
	return FString::Printf(TEXT("status: %s | %s | %s | %s"), *JS->GetStatus(), *JS->GetAccountsSummary(), *JS->GetServerSummary(), *JS->GetCounters());
}

FString AAoaCharacter::DevDataServerCommand(const FString& Command)
{
	UWorld* W = GetWorld();
	UAoaDataServerSubsystem* DS = W ? W->GetSubsystem<UAoaDataServerSubsystem>() : nullptr;
	if (!DS) { return TEXT("dataserver=null"); }
	TArray<FString> T;
	Command.TrimStartAndEnd().ParseIntoArray(T, TEXT(" "), true);
	const FString Cmd = T.Num() > 0 ? T[0].ToLower() : FString();
	if (Cmd == TEXT("start")) { const bool b = DS->StartServer(); return FString::Printf(TEXT("start=%d "), b ? 1 : 0) + DS->GetStatus(); }
	if (Cmd == TEXT("stop")) { DS->StopServer(); return DS->GetStatus(); }
	if (Cmd == TEXT("restart")) { const bool b = DS->RestartServer(); return FString::Printf(TEXT("restart=%d "), b ? 1 : 0) + DS->GetStatus(); }
	if (Cmd == TEXT("reload")) { DS->ReloadConfig(); return DS->GetStatus(); }
	if (Cmd == TEXT("accounts")) { return DS->GetAccountsSummary(); }
	if (Cmd == TEXT("chars") && T.Num() > 1) { return DS->GetAccountDetail(T[1]); }
	if (Cmd == TEXT("warehouse") && T.Num() > 1) { return DS->GetWarehouseSummary(T[1]); }
	if (Cmd == TEXT("quest") && T.Num() > 2) { return DS->GetQuestSummary(T[1], T[2]); }
	if (Cmd == TEXT("inv") && T.Num() > 2) { return DS->GetInventorySummary(T[1], T[2]); }
	if (Cmd == TEXT("whitems") && T.Num() > 1) { return DS->GetWarehouseItemsSummary(T[1], T.Num() > 2 ? FCString::Atoi(*T[2]) : 0); }
	if (Cmd == TEXT("tradex")) { return DS->GetTradeXSummary(T.Num() > 1 ? T[1] : FString()); }
	if (Cmd == TEXT("crywolf")) { return DS->GetCrywolfSummary(); }
	if (Cmd == TEXT("rankings")) { return DS->GetRankingsSummary(T.Num() > 1 ? T[1] : FString()); }
	if (Cmd == TEXT("castle")) { return DS->GetCastleSummary(); }
	if (Cmd == TEXT("guilds")) { return DS->GetGuildsSummary(); }
	if (Cmd == TEXT("guild") && T.Num() > 1) { return DS->GetGuildSummary(T[1]); }
	if (Cmd == TEXT("npctalk")) { return T.Num() > 2 ? DS->GetNpcTalkState(T[1], T[2]) : DS->GetNpcTalkSummary(); }
	if (Cmd == TEXT("gens")) { return T.Num() > 1 ? DS->GetGensMemberSummary(T[1]) : DS->GetGensSummary(); }
	if (Cmd == TEXT("master")) { return T.Num() > 1 ? DS->GetMasterSkillSummary(T[1]) : DS->GetMasterSkillSummary(); }
	if (Cmd == TEXT("cash")) { return T.Num() > 1 ? DS->GetCashShopSummary(T[1]) : DS->GetCashShopSummary(); }
	if (Cmd == TEXT("counters")) { return DS->GetCounters(); }
	if (Cmd == TEXT("save")) { return DS->SaveStore() ? TEXT("saved=1") : TEXT("saved=0"); }
	return FString::Printf(TEXT("status: %s | %s | %s"), *DS->GetStatus(), *DS->GetAccountsSummary(), *DS->GetCounters());
}

UAoaClientCharacterWidget* AAoaCharacter::GetClientCharacterWidget() const { return ClientCharacterWidget; }
UAoaClientFriendsWidget* AAoaCharacter::GetClientFriendsWidget() const { return ClientFriendsWidget; }
UAoaClientMenuWidget* AAoaCharacter::GetClientMenuWidget() const { return ClientMenuWidget; }
UAoaClientNpcDialogWidget* AAoaCharacter::GetNpcDialogWidget() const { return NpcDialogWidget; }

FString AAoaCharacter::DevItemPreviewCommand(const FString& Command)
{
	UWorld* World = GetWorld();
	UAoaItemPreviewSubsystem* Sub = World ? World->GetSubsystem<UAoaItemPreviewSubsystem>() : nullptr;
	const FString Cmd = Command.ToLower();
	if (Cmd == TEXT("demo"))
	{
		if (Inventory)
		{
			// Kit de demonstracao visual por categoria (itens reais do registro; nao altera regras).
			const TCHAR* Ids[] = { TEXT("aoa.orig.sword02"), TEXT("aoa.orig.shield03"), TEXT("aoa.orig.axe01"), TEXT("aoa.set102.elmo"),
				TEXT("aoa.set102.peitoral"), TEXT("aoa.set102.calca"), TEXT("aoa.set102.luvas"), TEXT("aoa.set102.botas"),
				TEXT("aoa.set102.asas"), TEXT("aoa.frag.ardosia"), TEXT("aoa.frasco.resina"), TEXT("aoa.reliquia.monstro"),
				TEXT("aoa.ferramenta.runica"), TEXT("aoa.espada.aco"), TEXT("aoa.escudo.aco") };
			int32 Added = 0;
			for (const TCHAR* Id : Ids)
			{
				FGuid IdOut;
				if (Inventory->TryAdd(FName(Id), 1, -1, -1, IdOut).bSuccess) { ++Added; }
			}
			return FString::Printf(TEXT("demo_added=%d total=%d"), Added, Inventory->GetInstanceCount());
		}
		return TEXT("no_inventory");
	}
	if (Cmd == TEXT("perf"))
	{
		UAoaPerfSubsystem* Perf = World ? World->GetSubsystem<UAoaPerfSubsystem>() : nullptr;
		return Perf ? Perf->FormatSummary() : FString(TEXT("no_perf"));
	}
	if (!Sub) { return TEXT("no_preview_subsystem"); }
	const FAoaItemPreviewStats S = Sub->GetStats();
	if (Cmd == TEXT("stats"))
	{
		return FString::Printf(TEXT("cached=%d targets=%d pins=%d mem=%lld hits=%d misses=%d evictions=%d renders=%d dynRenders=%d stage=%d captures=%d res=%d maxTargets=%d hover=%d returning=%d angle=%.2f dynamicKey=%s"),
			S.CachedKeys, S.TargetsAllocated, S.PinnedKeys, S.EstimatedMemoryBytes, S.CacheHits, S.CacheMisses, S.Evictions, S.TotalRenders,
			S.DynamicRenders, S.StageActors, S.CaptureComponents, S.Resolution, S.MaxTargets, Sub->IsHoverActive() ? 1 : 0,
			Sub->IsReturningToPresentation() ? 1 : 0, Sub->GetHoverAngleDegrees(), *Sub->GetHoverKey().DefinitionId.ToString());
	}
	if (Cmd.StartsWith(TEXT("limits ")))
	{
		FString Rest = Command.RightChop(7);
		FString A, B;
		if (Rest.Split(TEXT(","), &A, &B))
		{
			Sub->ConfigureLimits(FCString::Atoi(*A), FCString::Atoi(*B));
			return FString::Printf(TEXT("limits res=%d max=%d budget=%lld"), Sub->GetPreviewResolution(), Sub->GetMaxCachedTargets(), Sub->GetEstimatedMemoryBudgetBytes());
		}
	}
	return FString::Printf(TEXT("unknown; stats cached=%d targets=%d pins=%d mem=%lld stage=%d captures=%d"), S.CachedKeys, S.TargetsAllocated, S.PinnedKeys, S.EstimatedMemoryBytes, S.StageActors, S.CaptureComponents);
}

FString AAoaCharacter::DevU10Command(const FString& Command)
{
	UWorld* World = GetWorld();
	UAoaEventSubsystem* Ev = World ? World->GetSubsystem<UAoaEventSubsystem>() : nullptr;
	const FString Cmd = Command.ToLower();
	auto EvSummary = [this, Ev]() -> FString
	{
		if (!Ev) { return TEXT("events=null"); }
		Ev->UpdateSchedule();
		FAoaEventState S;
		if (Ev->GetActiveEvent(S))
		{
			const FAoaEventDefinition* D = Ev->FindDefinition(S.EventId);
			return FString::Printf(TEXT("event=%s phase=Active kills=%d/%d participant=%d completed=%d reward=%d pending=%d left=%.1fs"), *S.EventId.ToString(), S.Kills, D ? D->ObjectiveKills : 0, S.bParticipant ? 1 : 0, S.bCompleted ? 1 : 0, S.bRewardGranted ? 1 : 0, S.bRewardPending ? 1 : 0, FMath::Max(0.0, S.EndTime - Ev->GetNowSeconds()));
		}
		const TArray<FAoaEventState> States = Ev->GetEventStates();
		FString Out = TEXT("event=none");
		for (const FAoaEventState& St : States)
		{
			const FAoaEventDefinition* D = Ev->FindDefinition(St.EventId);
			Out += FString::Printf(TEXT(" | %s phase=%d next_in=%.1fs cd=%.1fs"), *St.EventId.ToString(), (int32)St.Phase, FMath::Max(0.0, St.StartTime - Ev->GetNowSeconds()), Ev->GetCooldownRemaining(St.EventId));
		}
		return Out;
	};
	if (Cmd == TEXT("status"))
	{
		const FAoaSecureTradeView V = Trade ? Trade->GetView() : FAoaSecureTradeView();
		return FString::Printf(TEXT("%s | wallet=%lld invFrag=%d invSword=%d invShield=%d | social party=%d guild=%s unread=%d rank=%d | trade open=%d myGold=%lld partnerGold=%lld history=%d"), *EvSummary(), Wallet ? Wallet->GetBalance() : int64(0), Inventory ? Inventory->CountTotalQuantity(TEXT("aoa.frag.ardosia")) : 0, Inventory ? Inventory->CountTotalQuantity(TEXT("aoa.espada.aco")) : 0, Inventory ? Inventory->CountTotalQuantity(TEXT("aoa.escudo.aco")) : 0, Social ? Social->GetPartyMembers().Num() : 0, Social ? *Social->GetGuildName() : TEXT(""), Social ? Social->GetUnreadTotal() : 0, Social ? Social->GetRankingPosition(Social->GetPlayerName()) : 0, V.State == EAoaSecureTradeState::Open ? 1 : 0, V.MyGold, V.PartnerGold, V.HistoryCount);
	}
	if (Cmd == TEXT("event_enter") && Ev) { const FAoaEventActionResult R = Ev->TryEnterEvent(this); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("event_leave") && Ev) { const FAoaEventActionResult R = Ev->TryLeaveEvent(this); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("event_claim") && Ev) { const FAoaEventActionResult R = Ev->ClaimReward(this); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("chat") && Social) { const FAoaSocialResult R = Social->SendChat(EAoaChatChannel::General, TEXT("Ola da PIE U10! Eventos, social e troca segura ativos.")); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("party") && Social)
	{
		FAoaSocialResult R = Social->CreateParty(Social->GetPlayerName(), CharacterLevel);
		if (R.bSuccess) { R = Social->InviteToParty(Social->GetPlayerName(), TEXT("Bia"), 5); }
		if (R.bSuccess) { R = Social->AcceptPartyInvite(TEXT("Bia")); }
		return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail);
	}
	if (Cmd == TEXT("guild") && Social)
	{
		FAoaSocialResult R = Social->CreateGuild(TEXT("Lobos de Aether"), Social->GetPlayerName(), CharacterLevel);
		if (R.bSuccess) { R = Social->InviteToGuild(Social->GetPlayerName(), TEXT("Cael"), 7); }
		if (R.bSuccess) { R = Social->AcceptGuildInvite(TEXT("Cael")); }
		return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail);
	}
	if (Cmd == TEXT("friend") && Social) { const FAoaSocialResult R = Social->AddFriend(TEXT("Bia"), 5); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("trade_offer_item") && Trade && Inventory)
	{
		const FAoaSecureTradeView V = Trade->GetView();
		const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
		for (const FAoaItemInstance& Inst : Snap.Items)
		{
			if (!V.MyItems.ContainsByPredicate([&Inst](const FAoaSecureTradeOfferItem& O) { return O.InstanceId == Inst.InstanceId; }))
			{
				const FAoaSecureTradeResult R = Trade->AddMyItem(Inst.InstanceId, 1);
				return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail);
			}
		}
		return TEXT("FAIL | inventario vazio");
	}
	if (Cmd == TEXT("trade_offer_gold") && Trade)
	{
		const FAoaSecureTradeView V = Trade->GetView();
		const int64 Next = FMath::Min(V.MyWalletBalance, V.MyGold + 50);
		const FAoaSecureTradeResult R = Trade->SetMyGold(Next);
		return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail);
	}
	if (Cmd == TEXT("trade_confirm_both") && Trade)
	{
		FAoaSecureTradeResult R = Trade->ConfirmMyOffer();
		if (R.bSuccess) { R = Trade->ConfirmPartnerOffer(); }
		return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail);
	}
	if (Cmd == TEXT("trade_cancel") && Trade) { const FAoaSecureTradeResult R = Trade->CancelTrade(); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("refresh_ui"))
	{
		if (EventWidget) { EventWidget->RefreshFromModel(); }
		if (SocialWidget) { SocialWidget->RefreshFromModel(); }
		if (TradeWidget) { TradeWidget->RefreshFromModel(); }
		return TEXT("OK | widgets atualizados");
	}
	return TEXT("Cmd desconhecido (status, event_enter, event_leave, event_claim, chat, party, guild, friend, trade_offer_item, trade_offer_gold, trade_confirm_both, trade_cancel, refresh_ui)");
}

FString AAoaCharacter::DevU13Command(const FString& Command)
{
	const FString Cmd = Command.ToLower();
	if (Cmd == TEXT("perf"))
	{
		if (UWorld* W = GetWorld())
		{
			if (UAoaPerfSubsystem* P = W->GetSubsystem<UAoaPerfSubsystem>()) { return P->FormatSummary(); }
		}
		return TEXT("perf=unavailable");
	}
	if (Cmd == TEXT("camera"))
	{
		const FRotator R = GetControlRotation();
		return FString::Printf(TEXT("mode=%d pitch=%.2f upperLimit=%.2f camLoc=(%.0f,%.0f,%.0f) actorLoc=(%.0f,%.0f,%.0f)"), (int32)CameraMode, R.Pitch, GetCameraPitchUpperLimit(), Camera ? Camera->GetComponentLocation().X : 0.f, Camera ? Camera->GetComponentLocation().Y : 0.f, Camera ? Camera->GetComponentLocation().Z : 0.f, GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
	}
	return TEXT("Cmd desconhecido (perf, camera)");
}

void AAoaCharacter::RestoreCharacterLevel(int32 NewLevel)
{
	CharacterLevel = FMath::Clamp(NewLevel, 1, 1000);
	if (Attributes && !RestoreAssignedPoints(Attributes->GetAssignedPoints()))
	{
		Attributes->SetAssignedPoints(FAoaPrimaryAttrs());
	}
	if (Equipment) { Equipment->SetOwnerLevel(CharacterLevel); }
}

void AAoaCharacter::OnStateLoaded()
{
	bPlayerDead = false;
	RespawnAtTime = -1.0;
	if (Equipment) { Equipment->SetOwnerLevel(CharacterLevel); }
	ApplyLevelBaseAttributes(true);
	RefreshEquipmentVisuals();
	UpdatePreviewCapture();
	if (Social && Progression) { Social->RefreshPlayerRanking(Social->GetPlayerName(), CharacterLevel, Progression->GetCurrentXP()); }
	if (bRespawnPointSet) { /* ponto de respawn da sessao preservado */ }
	bTempAnimActive = false;
	PlayAnimState(EAoaAnimState::Idle);
}

FAoaSaveResult AAoaCharacter::QuickSaveGame()
{
	if (UWorld* W = GetWorld())
	{
		if (UAoaSaveSubsystem* Save = W->GetSubsystem<UAoaSaveSubsystem>())
		{
			const FAoaSaveResult R = Save->SaveCharacter(this, TEXT("quick"));
			Notify(R.bSuccess ? FString::Printf(TEXT("Jogo salvo (slot quick): %s"), *R.Detail) : FString::Printf(TEXT("Falha ao salvar: %s"), *R.Detail), 3.5f);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U12]: save rapido %s - %s"), R.bSuccess ? TEXT("OK") : TEXT("FALHA"), *R.Detail);
			return R;
		}
	}
	return FAoaSaveResult::MakeError(EAoaSaveCode::InvalidData, TEXT("Subsistema de save indisponivel"));
}

FAoaSaveResult AAoaCharacter::QuickLoadGame()
{
	if (UWorld* W = GetWorld())
	{
		if (UAoaSaveSubsystem* Save = W->GetSubsystem<UAoaSaveSubsystem>())
		{
			const FAoaSaveResult R = Save->LoadCharacter(this, TEXT("quick"));
			Notify(R.bSuccess ? FString::Printf(TEXT("Jogo carregado (slot quick): %s"), *R.Detail) : FString::Printf(TEXT("Falha ao carregar: %s"), *R.Detail), 3.5f);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[U12]: load rapido %s - %s"), R.bSuccess ? TEXT("OK") : TEXT("FALHA"), *R.Detail);
			return R;
		}
	}
	return FAoaSaveResult::MakeError(EAoaSaveCode::InvalidData, TEXT("Subsistema de save indisponivel"));
}

void AAoaCharacter::QuickSaveAction() { QuickSaveGame(); }
void AAoaCharacter::QuickLoadAction() { QuickLoadGame(); }

FString AAoaCharacter::DevU12Command(const FString& Command)
{
	const FString Cmd = Command.ToLower();
	if (Cmd == TEXT("save")) { const FAoaSaveResult R = QuickSaveGame(); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("load")) { const FAoaSaveResult R = QuickLoadGame(); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); }
	if (Cmd == TEXT("delete"))
	{
		if (UWorld* W = GetWorld()) { if (UAoaSaveSubsystem* Save = W->GetSubsystem<UAoaSaveSubsystem>()) { const FAoaSaveResult R = Save->DeleteSave(TEXT("quick")); return FString::Printf(TEXT("%s | %s"), R.bSuccess ? TEXT("OK") : TEXT("FAIL"), *R.Detail); } }
		return TEXT("FAIL | sem save subsystem");
	}
	if (Cmd == TEXT("status"))
	{
		UWorld* W = GetWorld();
		UAoaSaveSubsystem* Save = W ? W->GetSubsystem<UAoaSaveSubsystem>() : nullptr;
		int32 EquippedCount = 0;
		if (Equipment)
		{
			const TArray<EAoaEquipmentSlot> Slots = { EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield, EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots, EAoaEquipmentSlot::Wings };
			for (EAoaEquipmentSlot S : Slots) { if (Equipment->HasEquipped(S)) { ++EquippedCount; } }
		}
		return FString::Printf(TEXT("exists=%d path=%s | level=%d xp=%d totalXP=%lld wallet=%lld inv=%d cells=%d equip=%d loc=(%.0f,%.0f,%.0f)"), (Save && Save->DoesSaveExist(TEXT("quick"))) ? 1 : 0, Save ? *Save->GetSlotPath(TEXT("quick")) : TEXT(""), CharacterLevel, Progression ? Progression->GetCurrentXP() : 0, Progression ? Progression->GetTotalXP() : 0, Wallet ? Wallet->GetBalance() : int64(0), Inventory ? Inventory->GetInstanceCount() : 0, Inventory ? Inventory->GetOccupiedCellCount() : 0, EquippedCount, GetActorLocation().X, GetActorLocation().Y, GetActorLocation().Z);
	}
	return TEXT("Cmd desconhecido (save, load, delete, status)");
}

void AAoaCharacter::Notify(const FString& Message, float DurationSeconds)
{
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Notify]: %s"), *Message);
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (AAoaHud* Hud = Cast<AAoaHud>(PC->GetHUD()))
		{
			Hud->SetToast(Message, DurationSeconds);
		}
	}
}

// ---------------------------------------------------------------- Acoes de dominio (teclas)
void AAoaCharacter::DevAdd()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnAddTestItem(); }
	else
	{
		const FAoaInvResult R = Inventory->TryAdd(TEXT("aoa.frag.ardosia"), 1);
		Notify(R.bSuccess ? TEXT("Adicionado: Fragmento de Ardosia") : FString::Printf(TEXT("Falha: %s"), *R.Detail));
	}
}
void AAoaCharacter::DevRemove()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnRemoveOne(); }
}
void AAoaCharacter::DevSplit()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnSplitFirst(); }
}
void AAoaCharacter::DevMerge()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnMergeFirstTwo(); }
}
void AAoaCharacter::DevMove()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnMoveFirst(); }
}

void AAoaCharacter::DevEquipFirst()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnEquipFirst(); return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (Def && Def->IsEquippable())
		{
			const FAoaEquipResult R = Equipment->TryEquip(Inventory, Inst.InstanceId);
			Notify(R.bSuccess ? FString::Printf(TEXT("Equipado: %s (+%d ATQ / +%d DEF / +%d HP)"), *Def->DisplayName.ToString(), Def->AttrMods.Attack, Def->AttrMods.Defense, Def->AttrMods.MaxHP)
				: FString::Printf(TEXT("Falha ao equipar: %s"), *R.Detail));
			return;
		}
	}
	const FAoaEquipResult R = Equipment->TryEquip(Inventory, FGuid());
	Notify(FString::Printf(TEXT("Falha ao equipar: %s"), *R.Detail));
}

void AAoaCharacter::DevUnequipWeapon()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnUnequipWeapon(); return; }
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, EAoaEquipmentSlot::Weapon);
	Notify(R.bSuccess ? TEXT("Desequipado: arma") : FString::Printf(TEXT("Falha ao desequipar: %s"), *R.Detail));
}

void AAoaCharacter::DevUnequipShield()
{
	if (InventoryWidget && InventoryWidget->IsInViewport()) { InventoryWidget->OnUnequipShield(); return; }
	const FAoaEquipResult R = Equipment->TryUnequip(Inventory, EAoaEquipmentSlot::Shield);
	Notify(R.bSuccess ? TEXT("Desequipado: escudo") : FString::Printf(TEXT("Falha ao desequipar: %s"), *R.Detail));
}

void AAoaCharacter::DevEquipDefinition(FName DefinitionId)
{
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		if (Inst.DefinitionId == DefinitionId)
		{
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
			const FAoaEquipResult R = Equipment->TryEquip(Inventory, Inst.InstanceId);
			Notify(R.bSuccess ? FString::Printf(TEXT("Equipado: %s (+%d ATQ / +%d DEF / +%d HP)"), Def ? *Def->DisplayName.ToString() : TEXT("?"), Def ? Def->AttrMods.Attack : 0, Def ? Def->AttrMods.Defense : 0, Def ? Def->AttrMods.MaxHP : 0)
				: FString::Printf(TEXT("Falha ao equipar: %s"), *R.Detail));
			return;
		}
	}
	Notify(TEXT("Falha ao equipar: item nao encontrado no inventario"), 2.5f);
}

FString AAoaCharacter::UseInventoryItem(const FGuid& InstanceId)
{
	LastItemUseMessage.Empty();
	if (!Inventory || !Combat) { LastItemUseMessage = TEXT("Inventario ou combate indisponivel."); return TEXT("use=0 detail=sem_inventario_ou_combate"); }
	const FAoaItemInstance* Inst = Inventory->FindById(InstanceId);
	if (!Inst) { LastItemUseMessage = TEXT("Item nao encontrado no inventario."); return TEXT("use=0 detail=item_nao_encontrado"); }
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst->DefinitionId);
	if (!Def) { LastItemUseMessage = TEXT("Definicao do item nao encontrada."); return TEXT("use=0 detail=definicao_nao_encontrada"); }
	const FName DefIdCopy = Inst->DefinitionId;
	// UE-CP-121: pocoes originais (MuItemId secao 14) e Frasco de Resina: recuperam HP/MP por percentual (GameServerInfo)
	{
		const int32 PctSrc[24] = { PotionPct[0], PotionPct[1], PotionPct[2], PotionPct[3], PotionPct[4], PotionPct[5], PotionPct[6], PotionPct[7], PotionPct[8], PotionPct[9], PotionPct[10], PotionPct[11], PotionPct[12], PotionPct[13], PotionPct[14], PotionPct[15], PotionPct[16], PotionPct[17], PotionPct[18], 0, 0, 0, 0, 0 };
		const FAoaPotionInfo PotInfo = AoaResolvePotion(Def, PctSrc);
		if (PotInfo.Kind != EAoaPotionKind::None)
		{
			if (bPlayerDead) { LastItemUseMessage = TEXT("Voce esta morto."); return FString::Printf(TEXT("use=0 def=%s detail=morto"), *DefIdCopy.ToString()); }
			if (!bGameplayCfgLoaded) { LoadGameplayConfig(); }
			const double NowP = GetNowSeconds();
			if (NowP < NextPotionUseTime) { LastItemUseMessage = TEXT("Aguarde para usar outra pocao."); return FString::Printf(TEXT("use=0 def=%s detail=cooldown rem=%.2f"), *DefIdCopy.ToString(), NextPotionUseTime - NowP); }
			if (PotInfo.HpPct <= 0 && PotInfo.MpPct <= 0 && PotInfo.SdPct <= 0)
			{
				LastItemUseMessage = FString::Printf(TEXT("%s nao tem efeito de HP/MP neste personagem."), *Def->DisplayName.ToString());
				Notify(LastItemUseMessage, 2.2f);
				return FString::Printf(TEXT("use=0 def=%s detail=pocao_sem_efeito_hp_mp"), *DefIdCopy.ToString());
			}
			const FAoaInvResult PotRem = Inventory->TryRemove(InstanceId, 1);
			if (!PotRem.bSuccess) { LastItemUseMessage = FString::Printf(TEXT("Nao foi possivel consumir a pocao: %s"), *PotRem.Detail); return FString::Printf(TEXT("use=0 def=%s detail=remove_falhou:%s"), *DefIdCopy.ToString(), *PotRem.Detail); }
			int32 Healed = 0, ManaRestored = 0;
			if (Attributes)
			{
				if (PotInfo.HpPct > 0) { Healed = Attributes->Heal(FMath::RoundToInt(Attributes->GetMaxHP() * (PotInfo.HpPct / 100.0f))); }
				if (PotInfo.MpPct > 0) { ManaRestored = Attributes->RestoreMana(FMath::RoundToInt(Attributes->GetMaxMana() * (PotInfo.MpPct / 100.0f))); }
			}
			NextPotionUseTime = NowP + PotionCooldownSeconds;
			const FVector Head = GetActorLocation() + FVector(0.f, 0.f, 200.f);
			if (Healed > 0) { SpawnFloatingText(Head, FString::Printf(TEXT("+%d"), Healed), FLinearColor(0.35f, 0.95f, 0.42f, 1.f), 0.85, true); }
			if (ManaRestored > 0) { SpawnFloatingText(Head + FVector(0.f, 0.f, 26.f), FString::Printf(TEXT("+%d MP"), ManaRestored), FLinearColor(0.35f, 0.62f, 1.0f, 1.f), 0.85, true); }
			FString Msg = FString::Printf(TEXT("%s: "), *Def->DisplayName.ToString());
			if (Healed > 0) { Msg += FString::Printf(TEXT("+%d HP "), Healed); }
			if (ManaRestored > 0) { Msg += FString::Printf(TEXT("+%d MP "), ManaRestored); }
			if (PotInfo.SdPct > 0) { Msg += FString::Printf(TEXT("SD +%d%% "), PotInfo.SdPct); }
			if (Healed <= 0 && ManaRestored <= 0) { Msg += TEXT("vitalidade ja cheia"); }
			LastItemUseMessage = Msg.TrimEnd();
			Notify(LastItemUseMessage, 2.2f);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Potion]: char=%s item=%s kind=%d hpPct=%d mpPct=%d sdPct=%d healed=%d mana=%d hp=%d/%d mp=%d/%d"), *GetName(), *DefIdCopy.ToString(), (int32)PotInfo.Kind, PotInfo.HpPct, PotInfo.MpPct, PotInfo.SdPct, Healed, ManaRestored, Attributes ? Attributes->GetCurrentHP() : 0, Attributes ? Attributes->GetMaxHP() : 0, Attributes ? Attributes->GetCurrentMana() : 0, Attributes ? Attributes->GetMaxMana() : 0);
			return FString::Printf(TEXT("use=1 potion kind=%d def=%s hp_pct=%d mp_pct=%d sd_pct=%d healed=%d mana=%d hp=%d/%d mp=%d/%d count_after=%d"), (int32)PotInfo.Kind, *DefIdCopy.ToString(), PotInfo.HpPct, PotInfo.MpPct, PotInfo.SdPct, Healed, ManaRestored, Attributes ? Attributes->GetCurrentHP() : 0, Attributes ? Attributes->GetMaxHP() : 0, Attributes ? Attributes->GetCurrentMana() : 0, Attributes ? Attributes->GetMaxMana() : 0, Inventory->CountTotalQuantity(DefIdCopy));
		}
	}
	const int32 TomeClass = FAoaItemRegistry::SpellTomeClassIndex(DefIdCopy);
	if (TomeClass < 0)
	{
		LastItemUseMessage = FString::Printf(TEXT("%s nao pode ser usado."), *Def->DisplayName.ToString());
		return FString::Printf(TEXT("use=0 def=%s detail=nao_utilizavel"), *DefIdCopy.ToString());
	}
	const FString ClassCode = ClassCodeFromIndex(CharacterClassIndex);
	const FString TomeCode = ClassCodeFromIndex(TomeClass);
	if (TomeClass != CharacterClassIndex)
	{
		LastItemUseMessage = FString::Printf(TEXT("Este tomo e de %s e nao pode ser usado por %s."), *TomeCode, *ClassCode);
		Notify(LastItemUseMessage, 4.f);
		return FString::Printf(TEXT("use=0 def=%s detail=classe_incompativel tome=%s char=%s"), *DefIdCopy.ToString(), *TomeCode, *ClassCode);
	}
	if (Combat->HasAllClassSkills(TomeClass))
	{
		LastItemUseMessage = FString::Printf(TEXT("Voce ja aprendeu todas as magias de %s."), *ClassCode);
		Notify(LastItemUseMessage, 4.f);
		return FString::Printf(TEXT("use=0 def=%s detail=ja_aprendeu class=%s learned=%d/%d"), *DefIdCopy.ToString(), *ClassCode,
			Combat->GetLearnedClassSkillCount(TomeClass), Combat->GetClassSkillCount(TomeClass));
	}
	const FAoaInvResult Rem = Inventory->TryRemove(InstanceId, 1);
	if (!Rem.bSuccess)
	{
		LastItemUseMessage = FString::Printf(TEXT("Nao foi possivel consumir o tomo: %s"), *Rem.Detail);
		return FString::Printf(TEXT("use=0 def=%s detail=remove_falhou:%s"), *DefIdCopy.ToString(), *Rem.Detail);
	}
	const int32 Added = Combat->LearnAllClassSkills(TomeClass);
	const int32 ClassSkills = Combat->GetClassSkillCount(TomeClass);
	const int32 LearnedNow = Combat->GetLearnedClassSkillCount(TomeClass);
	LastItemUseMessage = FString::Printf(TEXT("Magias aprendidas: %s - todas as %d magias da classe foram aprendidas! (%d/%d)"), *ClassCode, ClassSkills, LearnedNow, ClassSkills);
	Notify(LastItemUseMessage, 5.f);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SpellTome]: char=%s class=%s tome=%s added=%d learnedClass=%d/%d learnedTotal=%d"),
		*GetName(), *ClassCode, *DefIdCopy.ToString(), Added, LearnedNow, ClassSkills, Combat->GetLearnedSkillCount());
	return FString::Printf(TEXT("use=1 def=%s tome=%s class=%s learned_added=%d learned_class=%d/%d learned_total=%d removed=1"), *DefIdCopy.ToString(), *TomeCode, *ClassCode, Added, LearnedNow, ClassSkills, Combat->GetLearnedSkillCount());
}

FString AAoaCharacter::DevUseItem(const FString& DefinitionId)
{
	LastItemUseMessage.Empty();
	if (!Inventory) { return TEXT("use=0 detail=sem_inventario"); }
	const FName DefId(*DefinitionId);
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		if (Inst.DefinitionId == DefId) { return UseInventoryItem(Inst.InstanceId); }
	}
	LastItemUseMessage = FString::Printf(TEXT("%s nao encontrado no inventario."), *DefinitionId);
	return FString::Printf(TEXT("use=0 def=%s detail=item_nao_encontrado_no_inventario"), *DefinitionId);
}

FString AAoaCharacter::DevTryEquipDefinition(const FString& DefinitionId)
{
	if (!Inventory || !Equipment) { return TEXT("equip=0 detail=sem_inventario_ou_equipamento"); }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	const FName DefId(*DefinitionId);
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		if (Inst.DefinitionId != DefId) { continue; }
		const FAoaEquipResult R = Equipment->TryEquip(Inventory, Inst.InstanceId);
		return R.bSuccess ? FString::Printf(TEXT("equip=ok def=%s slot=%d rev=%d"), *DefinitionId, (int32)R.Slot, R.Revision)
			: FString::Printf(TEXT("equip=0 def=%s op=%d detail=%s"), *DefinitionId, (int32)R.Op, *R.Detail);
	}
	return FString::Printf(TEXT("equip=0 def=%s detail=item_nao_encontrado_no_inventario"), *DefinitionId);
}

void AAoaCharacter::DevBuyDefinition(FName DefinitionId)
{
	AAoaMerchantActor* MA = (OpenMerchant && OpenMerchant->GetMerchant()) ? OpenMerchant : FindNearestMerchant();
	if (!MA || !MA->GetMerchant()) { Notify(TEXT("Nenhum comerciante por perto"), 2.5f); return; }
	UAoaMerchantComponent* M = MA->GetMerchant();
	const FAoaTradeResult R = M->TryBuy(Wallet, Inventory, DefinitionId, 1);
	Notify(R.bSuccess ? FString::Printf(TEXT("Comprado: %s x1 por %lld"), *DefinitionId.ToString(), R.TotalCost) : FString::Printf(TEXT("Compra recusada: %s"), *R.Detail));
	if (MerchantWidget) { MerchantWidget->RefreshFromModel(); }
}

void AAoaCharacter::DevSellDefinition(FName DefinitionId)
{
	AAoaMerchantActor* MA = (OpenMerchant && OpenMerchant->GetMerchant()) ? OpenMerchant : FindNearestMerchant();
	if (!MA || !MA->GetMerchant()) { Notify(TEXT("Nenhum comerciante por perto"), 2.5f); return; }
	UAoaMerchantComponent* M = MA->GetMerchant();
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		if (Inst.DefinitionId == DefinitionId)
		{
			const FAoaTradeResult R = M->TrySell(Wallet, Inventory, Equipment, Inst.InstanceId, 1);
			Notify(R.bSuccess ? FString::Printf(TEXT("Vendido: %s x1 por %lld"), *DefinitionId.ToString(), R.TotalCost) : FString::Printf(TEXT("Venda recusada: %s"), *R.Detail));
			if (MerchantWidget) { MerchantWidget->RefreshFromModel(); }
			return;
		}
	}
	Notify(TEXT("Venda recusada: item nao encontrado no inventario"), 2.5f);
}

void AAoaCharacter::DevBuyFirst()
{
	AAoaMerchantActor* MA = (OpenMerchant && OpenMerchant->GetMerchant()) ? OpenMerchant : FindNearestMerchant();
	if (!MA || !MA->GetMerchant()) { Notify(TEXT("Nenhum comerciante por perto"), 2.5f); return; }
	UAoaMerchantComponent* M = MA->GetMerchant();
	for (const FAoaMerchantStockEntry& E : M->Stock)
	{
		if (E.Stock > 0 && E.Price > 0)
		{
			const FAoaTradeResult R = M->TryBuy(Wallet, Inventory, E.DefinitionId, 1);
			Notify(R.bSuccess ? FString::Printf(TEXT("Comprado: %s x1 por %lld"), *E.DefinitionId.ToString(), R.TotalCost) : FString::Printf(TEXT("Compra recusada: %s"), *R.Detail));
			if (MerchantWidget) { MerchantWidget->RefreshFromModel(); }
			return;
		}
	}
	Notify(TEXT("Compra recusada: nada em estoque"), 2.5f);
}

void AAoaCharacter::DevSellFirst()
{
	AAoaMerchantActor* MA = (OpenMerchant && OpenMerchant->GetMerchant()) ? OpenMerchant : FindNearestMerchant();
	if (!MA || !MA->GetMerchant()) { Notify(TEXT("Nenhum comerciante por perto"), 2.5f); return; }
	UAoaMerchantComponent* M = MA->GetMerchant();
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
		if (Def && Def->bSellable && M->GetSellPrice(Inst.DefinitionId) > 0)
		{
			const FAoaTradeResult R = M->TrySell(Wallet, Inventory, Equipment, Inst.InstanceId, 1);
			Notify(R.bSuccess ? FString::Printf(TEXT("Vendido: %s x1 por %lld"), *Def->DisplayName.ToString(), R.TotalCost) : FString::Printf(TEXT("Venda recusada: %s"), *R.Detail));
			if (MerchantWidget) { MerchantWidget->RefreshFromModel(); }
			return;
		}
	}
	Notify(TEXT("Venda recusada: nenhum item negociavel"), 2.5f);
}

void AAoaCharacter::DevDiscardFirst()
{
	AAoaLootManager* Manager = nullptr;
	for (TActorIterator<AAoaLootManager> It(GetWorld()); It; ++It) { Manager = *It; break; }
	if (!Manager) { Notify(TEXT("Sem gerenciador de loot no mapa"), 2.5f); return; }
	const FAoaInventorySnapshot Snap = Inventory->QuerySnapshot();
	if (Snap.Items.Num() == 0) { Notify(TEXT("Descarte recusado: inventario vazio"), 2.5f); return; }
	const FAoaItemInstance& Inst = Snap.Items[0];
	const FAoaLootResult R = Manager->TryDiscard(Inventory, Inst.InstanceId, 1, GetActorLocation() + GetActorForwardVector() * 120.f, PlayerId, GetNowSeconds());
	Notify(R.bSuccess ? FString::Printf(TEXT("Descartado no mundo: %s"), *Inst.DefinitionId.ToString()) : FString::Printf(TEXT("Descarte recusado: %s"), *R.Detail));
}

void AAoaCharacter::TryCollectNearestLoot()
{
	if (bPlayerDead || !Inventory || !GetWorld()) { return; }
	AAoaLootManager* Manager = nullptr;
	for (TActorIterator<AAoaLootManager> It(GetWorld()); It; ++It) { Manager = *It; break; }
	if (!Manager) { Notify(TEXT("Sem gerenciador de loot no mapa"), 2.5f); return; }
	AAoaLootEntity* Entity = Manager->FindForCollection(GetActorLocation(), PlayerId, GetNowSeconds(), *Inventory);
	if (!Entity) { Notify(TEXT("Nenhum loot por perto"), 2.5f); return; }
	const FString Summary = Entity->GetLootSummary();
	const FAoaLootResult R = Manager->TryCollect(Entity, Inventory, GetActorLocation(), PlayerId, GetNowSeconds());
	Notify(R.bSuccess ? FString::Printf(TEXT("Coletado: %s"), *Summary) : FString::Printf(TEXT("Coleta recusada: %s"), *R.Detail));
}

AAoaEnemyActor* AAoaCharacter::FindNearestLivingEnemy() const
{
	AAoaEnemyActor* Best = nullptr;
	double BestDist = TNumericLimits<double>::Max();
	for (TActorIterator<AAoaEnemyActor> It(GetWorld()); It; ++It)
	{
		if (!It->GetAttributes() || !It->GetAttributes()->IsAlive()) { continue; }
		const double D = FVector::Dist(GetActorLocation(), It->GetActorLocation());
		if (D < BestDist) { BestDist = D; Best = *It; }
	}
	return Best;
}

AAoaEnemyActor* AAoaCharacter::ResolveCombatTarget(FName SkillId) const
{
	AAoaEnemyActor* Selected = GetCurrentTarget();
	const FAoaSkillDef* Skill = Combat ? Combat->FindSkill(SkillId) : nullptr;
	if (Selected && Skill && Selected->GetAttributes() && Selected->GetAttributes()->IsAlive()
		&& FVector::Dist(GetActorLocation(), Selected->GetActorLocation()) <= static_cast<double>(Skill->RangeCm) + 0.01)
	{
		return Selected;
	}
	return FindNearestLivingEnemy();
}

void AAoaCharacter::TryBasicAttackNearest()
{
	if (bPlayerDead) { Notify(TEXT("Voce esta morto - aguarde o respawn"), 2.0f); return; }
	AAoaEnemyActor* Enemy = ResolveCombatTarget(FAoaSkillRegistry::BasicAttackId);
	if (!Enemy) { Notify(TEXT("Ataque sem alvo vivo"), 2.5f); return; }
	CurrentTarget = Enemy;
	const FAoaCombatResult R = Combat->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Enemy, GetNowSeconds());
	if (!R.bSuccess)
	{
		Notify(FString::Printf(TEXT("Ataque recusado: %s"), *R.Detail), 2.5f);
		UE_LOG(LogTemp, Log, TEXT("AoaCombat: basic FAIL op=%d detail=%s"), (int32)R.Op, *R.Detail);
	}
	else
	{
		LastCombatTime = GetNowSeconds();
		UE_LOG(LogTemp, Log, TEXT("AoaCombat: basic OK dmg=%d raw=%d killed=%d rev=%d"), R.FinalDamage, R.RawDamage, (int32)R.bKilled, R.Revision);
	}
}

void AAoaCharacter::TryUseSkillNearest()
{
	if (bPlayerDead) { Notify(TEXT("Voce esta morto - aguarde o respawn"), 2.0f); return; }
	if (!Combat) { Notify(TEXT("Combate indisponivel"), 2.f); return; }
	const FName CastId = !SelectedSkillId.IsNone() ? SelectedSkillId :
		(!SkillSlots[0].IsNone() ? SkillSlots[0] : FAoaSkillRegistry::ArdosianStrikeId);
	const auto* Selected = Combat->FindSkill(CastId);
	if (!Selected) { Notify(TEXT("Selecione uma habilidade valida na janela S"), 2.f); return; }
	AActor* CastTarget = this;
	if (!Combat->IsSelfCast(CastId))
	{
		AAoaEnemyActor* Enemy = nullptr;
		if (auto* PC = Cast<APlayerController>(GetController()))
		{
			FHitResult Hit;
			if (PC->GetHitResultUnderCursorByChannel(UEngineTypes::ConvertToTraceType(ECC_Visibility), false, Hit))
			{
				auto* Hovered = Cast<AAoaEnemyActor>(Hit.GetActor());
				if (IsValid(Hovered) && !Hovered->IsDead()) { Enemy = Hovered; }
			}
		}
		if (!Enemy) { Enemy = ResolveCombatTarget(CastId); }
		if (!Enemy)
		{
			Notify(FString::Printf(TEXT("%s: selecione um monstro vivo a ate %.0f cm"), *Selected->DisplayName.ToString(), Selected->RangeCm), 2.5f);
			return;
		}
		CurrentTarget = Enemy;
		CastTarget = Enemy;
	}
	const FAoaCombatResult R = Combat->ExecuteAttack(CastId, CastTarget, GetNowSeconds());
	if (!R.bSuccess)
	{
		Notify(FString::Printf(TEXT("Habilidade recusada: %s"), *R.Detail), 2.5f);
		UE_LOG(LogTemp, Log, TEXT("AoaCombat: skill %s FAIL op=%d detail=%s"), *CastId.ToString(), (int32)R.Op, *R.Detail);
	}
	else
	{
		LastCombatTime = GetNowSeconds();
		const FAoaSkillDef* Def = Combat->FindSkill(CastId);
		Notify(FString::Printf(TEXT("%s: %d de dano%s"), Def ? *Def->DisplayName.ToString() : *CastId.ToString(), R.FinalDamage, R.bKilled ? TEXT(" (alvo derrotado)") : TEXT("")), 2.5f);
		UE_LOG(LogTemp, Log, TEXT("AoaCombat: skill %s OK dmg=%d raw=%d mana=%d killed=%d rev=%d"), *CastId.ToString(), R.FinalDamage, R.RawDamage, R.ManaSpent, (int32)R.bKilled, R.Revision);
	}
}

FString AAoaCharacter::ClassCodeFromIndex(int32 Index)
{
	static const TCHAR* Codes[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	return Codes[FMath::Clamp(Index, 0, 6)];
}

int32 AAoaCharacter::ClassIndexFromCode(const FString& Code)
{
	static const TCHAR* Codes[7] = { TEXT("DW"), TEXT("DK"), TEXT("FE"), TEXT("MG"), TEXT("DL"), TEXT("SU"), TEXT("RF") };
	const FString Upper = Code.ToUpper();
	for (int32 i = 0; i < 7; ++i) { if (Upper == Codes[i]) { return i; } }
	return -1;
}

void AAoaCharacter::SetCharacterClassIndex(int32 Index)
{
	// SC-01G: validate raw value before storing; never coerce an invalid class to DW (index 0).
	if (!AoaModularBody::IsValidClassIndex(Index))
	{
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: SetCharacterClassIndex rejeitado valor bruto invalido=%d (classe atual=%d mantida)."), Index, CharacterClassIndex);
		return;
	}
	const int32 NextClass = Index;
	if (NextClass != CharacterClassIndex && Attributes) { Attributes->SetAssignedPoints(FAoaPrimaryAttrs()); }
	const bool bNewClass = NextClass != CharacterClassIndex;
	CharacterClassIndex = NextClass;
	if (bNewClass && HasActorBegunPlay())
	{
		RefreshEquipmentVisuals();
		if (!bPlayerDead && !bTempAnimActive) { PlayAnimState(GetVelocity().Size2D() > 20.f ? EAoaAnimState::Move : EAoaAnimState::Idle); }
	}
	if (!bNewClass && HasActorBegunPlay())
	{
		// Direct index assignment must still invalidate the resolved modular appearance.
		const FString WantSet = GetResolvedModularSetId();
		if (bModularActive && WantSet != ModularSetId) { RefreshEquipmentVisuals(); }
	}
}

void AAoaCharacter::SetConfirmedClassTier(int32 InRawTier)
{
	// Raw server-confirmed evolution state (never inferred locally, never incremented per notification).
	// Validate against the current family before storing: e.g. MG/DL/RF count 2 is invalid.
	int32 Promotions = 0; FString TierReason;
	if (!AoaModularBody::NormalizePromotions(CharacterClassIndex, InRawTier, Promotions, &TierReason))
	{
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: class_tier invalido=%d ignorado (mantido=%d, classe=%s): %s"), InRawTier, ConfirmedClassTier, *AoaModularBody::GameCode(CharacterClassIndex), *TierReason);
		return;
	}
	if (ConfirmedClassTier == InRawTier)
	{
		// Repeated server event: idempotent, same state keeps same set and idle continuity.
		const FString WantSet = GetResolvedModularSetId();
		if (bModularActive && WantSet != ModularSetId && HasActorBegunPlay()) { RefreshEquipmentVisuals(); }
		return;
	}
	ConfirmedClassTier = InRawTier;
	if (HasActorBegunPlay())
	{
		RefreshEquipmentVisuals();
		if (!bPlayerDead && !bTempAnimActive) { PlayAnimState(GetVelocity().Size2D() > 20.f ? EAoaAnimState::Move : EAoaAnimState::Idle); }
	}
}

void AAoaCharacter::ApplyConfirmedClassIdentity(int32 InClassIndex, int32 InRawTier)
{
	if (!AoaModularBody::IsValidClassIndex(InClassIndex))
	{
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: identidade rejeitada: classe bruta invalida=%d (personagem mantem classe=%d, sem corpo de outra familia)."), InClassIndex, CharacterClassIndex);
		return;
	}
	int32 Promotions = 0; FString TierReason;
	if (!AoaModularBody::NormalizePromotions(InClassIndex, InRawTier, Promotions, &TierReason))
	{
		// Incomplete/unreliable promotion data: never forge a stage or switch family; keep the last confirmed identity.
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[Modular]: identidade com tier invalido ignorada (class=%d tier=%d mantidos=%d/%d): %s"), InClassIndex, InRawTier, CharacterClassIndex, ConfirmedClassTier, *TierReason);
		return;
	}
	const bool bNewClass = InClassIndex != CharacterClassIndex;
	if (bNewClass && Attributes) { Attributes->SetAssignedPoints(FAoaPrimaryAttrs()); }
	CharacterClassIndex = InClassIndex;
	ConfirmedClassTier = InRawTier;
	if (HasActorBegunPlay())
	{
		RefreshEquipmentVisuals();
		if (!bPlayerDead && !bTempAnimActive) { PlayAnimState(GetVelocity().Size2D() > 20.f ? EAoaAnimState::Move : EAoaAnimState::Idle); }
	}
}

FString AAoaCharacter::GetResolvedModularSetId() const
{
	if (const FAoaModularBodyEntry* Entry = AoaModularBody::Resolve(CharacterClassIndex, ConfirmedClassTier)) { return Entry->SetId; }
	return FString();
}

FString AAoaCharacter::GetModularVisualSummary() const
{
	const FAoaModularBodyEntry* Entry = AoaModularBody::Resolve(CharacterClassIndex, ConfirmedClassTier);
	int32 Norm = 0; FString Reason;
	AoaModularBody::NormalizePromotions(CharacterClassIndex, ConfirmedClassTier, Norm, &Reason);
	const TCHAR* Pose = TEXT("nativePose");
	if (bModularActive)
	{
		if (bModularIdlePlaying) { Pose = TEXT("modularIdle"); }
		else if (IsGroundIdleForModularIdle() && IsModularArmedIdle()) { Pose = TEXT("armedNativeIdle"); }
		else if (IsGroundIdleForModularIdle() && bDragonAnyEquipped) { Pose = TEXT("dragonNativeIdle"); }
	}
	auto ParentInfo = [](const UActorComponent* Comp) -> FString
	{
		if (!Comp) { return TEXT("-"); }
		const USceneComponent* Scene = Cast<USceneComponent>(Comp);
		if (!Scene || !Scene->GetAttachParent()) { return TEXT("none"); }
		return Scene->GetAttachParent()->GetName() + TEXT(":") + Scene->GetAttachSocketName().ToString();
	};
	UActorComponent* WingComp = nullptr;
	if (IsValid(WingVisual)) { WingComp = WingVisual; }
	else if (IsValid(StaticWingVisual)) { WingComp = StaticWingVisual; }
	const FString ActiveSet = (bModularActive && !ModularSetId.IsEmpty()) ? ModularSetId : (Entry ? Entry->SetId : FString(TEXT("-")));
	const FString WantSet = Entry ? Entry->SetId : FString(TEXT("-"));
	FString Out = FString::Printf(TEXT("modular_enabled=%d class=%d(%s) rawTier=%d normalized=%d set=%s want=%s active=%d idle=%s idlePlaying=%d pose=%s openHelm=%d weapon=%s shield=%s wings=%s reason=%s"),
		AoaModularBody::IsModularVisualEnabled() ? 1 : 0, CharacterClassIndex, *AoaModularBody::GameCode(CharacterClassIndex), ConfirmedClassTier, Norm,
		*ActiveSet, *WantSet, bModularActive ? 1 : 0, *ModularIdleName, bModularIdlePlaying ? 1 : 0,
		Pose, bOpenHelmActive ? 1 : 0, *ParentInfo(SwordVisual), *ParentInfo(ShieldVisual), *ParentInfo(WingComp),
		Reason.IsEmpty() ? TEXT("-") : *Reason);
	static const TCHAR* Regions[AoaModularBody::RegionCount] = { TEXT("Helm"), TEXT("Armor"), TEXT("Gloves"), TEXT("Pants"), TEXT("Boots") };
	for (int32 R = 0; R < ModularVisuals.Num(); ++R)
	{
		UPoseableMeshComponent* P = ModularVisuals[R];
		Out += FString::Printf(TEXT(" %s=%s%s"), Regions[R], (P && P->GetSkinnedAsset()) ? *P->GetSkinnedAsset()->GetName() : TEXT("-"), (P && P->IsVisible()) ? TEXT("+") : TEXT("-"));
	}
	return Out;
}

FString AAoaCharacter::DevModularPreview(const FString& Mode)
{
	const FString M = Mode.ToLower();
	if (M == TEXT("idle"))
	{
		bPreviewForceMove = false; bTempAnimActive = false;
		PlayAnimState(EAoaAnimState::Idle);
	}
	else if (M == TEXT("move") || M == TEXT("run"))
	{
		bPreviewForceMove = true;
		PlayAnimState(EAoaAnimState::Move);
	}
	else if (M == TEXT("attack") || M == TEXT("combat"))
	{
		bPreviewForceMove = false;
		PlayAnimState(EAoaAnimState::Attack, true, 4.0f);
	}
	else if (M == TEXT("death")) { bPreviewForceMove = false; DevPlayDeath(); }
	UpdateModularBodyPose();
	return GetModularVisualSummary();
}

FString AAoaCharacter::DevSetOpenHelmPreview(bool bEnabled)
{
	bForceOpenHelmForTest = bEnabled;
	if (HasActorBegunPlay()) { RefreshEquipmentVisuals(); }
	UpdateModularBodyPose();
	return GetModularVisualSummary();
}

FString AAoaCharacter::GetCharacterClassCode() const
{
	return ClassCodeFromIndex(CharacterClassIndex);
}

bool AAoaCharacter::SetCharacterClassCode(const FString& Code)
{
	const int32 Idx = ClassIndexFromCode(Code);
	if (Idx < 0) { return false; }
	SetCharacterClassIndex(Idx);
	return true;
}

FString AAoaCharacter::DevSkillCommand(const FString& Command)
{
	TArray<FString> T;
	Command.ParseIntoArrayWS(T);
	if (T.Num() == 0) { return TEXT("uso: reload|count|info <id>|select <id>|cast <id>|class [code]|learn|learned|resetlearn|enemy|effects|rules|clearfx"); }
	const FString Cmd = T[0].ToLower();
	if (Cmd == TEXT("class"))
	{
		if (T.Num() > 1)
		{
			if (T[1].IsNumeric()) { SetCharacterClassIndex(FCString::Atoi(*T[1])); }
			else if (!SetCharacterClassCode(T[1])) { return FString::Printf(TEXT("class=invalid (%s)"), *T[1]); }
		}
		return FString::Printf(TEXT("class=%s index=%d"), *GetCharacterClassCode(), CharacterClassIndex);
	}
	if (Cmd == TEXT("enemy"))
	{
		AAoaEnemyActor* Enemy = FindNearestLivingEnemy();
		if (!Enemy) { return TEXT("enemy=none"); }
		UAoaAttributeComponent* A = Enemy->GetAttributes();
		return FString::Printf(TEXT("enemy=%s level=%d hp=%d/%d slow=%.0f%% stun=%d stunRemain=%.2f state=%s"), *Enemy->GetEnemyDisplayName(), Enemy->GetEffectiveLevel(), A ? A->GetCurrentHP() : -1, A ? A->GetMaxHP() : -1, Enemy->GetSlowPercent(), Enemy->IsStunned() ? 1 : 0, Enemy->GetStunRemaining(), *Enemy->GetAIStateName());
	}
	if (Cmd == TEXT("effects"))
	{
		UWorld* WW = GetWorld();
		UAoaSkillEffectSubsystem* Eff = WW ? WW->GetSubsystem<UAoaSkillEffectSubsystem>() : nullptr;
		return Eff ? Eff->GetSummary() : FString(TEXT("effects=null"));
	}
	if (Cmd == TEXT("rules"))
	{
		UWorld* WW = GetWorld();
		UAoaSkillEffectSubsystem* Eff = WW ? WW->GetSubsystem<UAoaSkillEffectSubsystem>() : nullptr;
		if (!Eff) { return TEXT("rules=null"); }
		Eff->ReloadConfig();
		return Eff->GetRulesSummary();
	}
	if (Cmd == TEXT("clearfx"))
	{
		UWorld* WW = GetWorld();
		UAoaSkillEffectSubsystem* Eff = WW ? WW->GetSubsystem<UAoaSkillEffectSubsystem>() : nullptr;
		if (Eff) { Eff->DevClearByType(T.Num() > 1 ? T[1].ToLower() : FString(TEXT("all"))); }
		return TEXT("clearfx=ok");
	}
	auto ResolveId = [](const FString& Raw) -> FName
	{
		if (Raw.IsNumeric()) { return FAoaSkillRegistry::OriginalSkillId(FCString::Atoi(*Raw)); }
		return FName(*Raw);
	};
	if (Cmd == TEXT("reload"))
	{
		FAoaSkillRegistry::ReloadFromConfig();
		if (Combat) { Combat->ReloadSkills(); }
		return FString::Printf(TEXT("reload: total=%d originals=%d"), FAoaSkillRegistry::GetDefaults().Num(), FAoaSkillRegistry::GetOriginalSkillCount());
	}
	if (Cmd == TEXT("count"))
	{
		const int32 Total = Combat ? Combat->Skills.Num() : FAoaSkillRegistry::GetDefaults().Num();
		return FString::Printf(TEXT("total=%d originals=%d selected=%s"), Total, FAoaSkillRegistry::GetOriginalSkillCount(), *SelectedSkillId.ToString());
	}
	if (Cmd == TEXT("info") && T.Num() > 1)
	{
		const FName Id = ResolveId(T[1]);
		const FAoaSkillDef* S = FAoaSkillRegistry::Find(Id);
		if (!S) { return FString::Printf(TEXT("skill=%s not_found"), *Id.ToString()); }
		const bool bClassOk = S->ClassMask == 0 || ((S->ClassMask & (1 << FMath::Clamp(CharacterClassIndex, 0, 6))) != 0);
		const bool bLearned = Combat && Combat->IsSkillLearned(S->SkillId);
		return FString::Printf(TEXT("id=%s muId=%d name=%s mp=%d cd=%.2f mult=%.2f range=%.0f basic=%d dmg=%d effect=%d reqLevel=%d reqEnergy=%d reqLeadership=%d classMask=0x%02X class=%s classAllowed=%d learned=%d learnedTotal=%d learnedClass=%d/%d"),
			*S->SkillId.ToString(), S->MuSkillId, *S->DisplayName.ToString(), S->ManaCost, S->CooldownSeconds, S->DamageMultiplier, S->RangeCm, S->bBasicAttack ? 1 : 0,
			S->BaseDamage, S->EffectId, S->RequireLevel, S->RequireEnergy, S->RequireLeadership, S->ClassMask & 0xFF, *GetCharacterClassCode(), bClassOk ? 1 : 0,
			bLearned ? 1 : 0, Combat ? Combat->GetLearnedSkillCount() : 0,
			Combat ? Combat->GetLearnedClassSkillCount(CharacterClassIndex) : 0, Combat ? Combat->GetClassSkillCount(CharacterClassIndex) : 0);
	}
	if (Cmd == TEXT("learn"))
	{
		if (!Combat) { return TEXT("learn=0 detail=sem_combate"); }
		const int32 Added = Combat->LearnAllClassSkills(CharacterClassIndex);
		return FString::Printf(TEXT("learn=ok class=%s added=%d learnedClass=%d/%d learnedTotal=%d"), *GetCharacterClassCode(), Added,
			Combat->GetLearnedClassSkillCount(CharacterClassIndex), Combat->GetClassSkillCount(CharacterClassIndex), Combat->GetLearnedSkillCount());
	}
	if (Cmd == TEXT("learned"))
	{
		if (!Combat) { return TEXT("learned=0 detail=sem_combate"); }
		return FString::Printf(TEXT("learned class=%s classSkills=%d/%d total=%d all=%d"), *GetCharacterClassCode(),
			Combat->GetLearnedClassSkillCount(CharacterClassIndex), Combat->GetClassSkillCount(CharacterClassIndex),
			Combat->GetLearnedSkillCount(), Combat->HasAllClassSkills(CharacterClassIndex) ? 1 : 0);
	}
	if (Cmd == TEXT("resetlearn"))
	{
		if (Combat) { Combat->ResetLearnedSkills(); }
		return FString::Printf(TEXT("resetlearn=ok total=%d"), Combat ? Combat->GetLearnedSkillCount() : 0);
	}
	if (Cmd == TEXT("select") && T.Num() > 1)
	{
		const FName Id = ResolveId(T[1]);
		if (!FAoaSkillRegistry::Find(Id)) { return FString::Printf(TEXT("select=%s not_found"), *Id.ToString()); }
		SelectedSkillId = Id;
		if (Combat && Combat->FindSkill(Id) == nullptr) { Combat->ReloadSkills(); }
		return FString::Printf(TEXT("selected=%s"), *SelectedSkillId.ToString());
	}
	if (Cmd == TEXT("cast") && T.Num() > 1)
	{
		if (!Combat || bPlayerDead) { return TEXT("cast=no_combat_or_dead"); }
		if (Combat->FindSkill(ResolveId(T[1])) == nullptr && FAoaSkillRegistry::Find(ResolveId(T[1]))) { Combat->ReloadSkills(); }
		const FName Id = ResolveId(T[1]);
		AAoaEnemyActor* Enemy = FindNearestLivingEnemy();
		if (!Enemy) { return TEXT("cast=no_living_enemy"); }
		const FAoaSkillDef* Def = Combat->FindSkill(Id);
		if (!Def) { return FString::Printf(TEXT("cast=%s not_found"), *Id.ToString()); }
		UAoaAttributeComponent* A = Attributes;
		const int32 ManaBefore = A ? A->GetCurrentMana() : -1;
		const FAoaCombatResult R = Combat->ExecuteAttack(Id, Enemy, GetNowSeconds());
		const int32 ManaAfter = A ? A->GetCurrentMana() : -1;
		UAoaAttributeComponent* EA = Enemy->GetAttributes();
		return FString::Printf(TEXT("skill=%s (%s) ok=%d dmg=%d raw=%d manaSpent=%d mana=%d->%d killed=%d op=%d detail=%s target=%s targetHP=%d/%d effect=%s mcrit=%d mdouble=%d mexc=%d mignore=%d mpct=%.0f cd=%.2f mreflect=%d mreflectDmg=%d mreflectRate=%.0f"),
			*Id.ToString(), *Def->DisplayName.ToString(), R.bSuccess ? 1 : 0, R.FinalDamage, R.RawDamage, R.ManaSpent, ManaBefore, ManaAfter, R.bKilled ? 1 : 0, (int32)R.Op, *R.Detail, *Enemy->GetEnemyDisplayName(),
			EA ? EA->GetCurrentHP() : -1, EA ? EA->GetMaxHP() : -1, *R.EffectText,
			R.bMasterCritical ? 1 : 0, R.bMasterDoubleDamage ? 1 : 0, R.bMasterExcellentDamage ? 1 : 0, R.bMasterIgnoreDefense ? 1 : 0, R.MasterSkillDamagePct, R.EffectiveCooldown,
			R.bMasterReflectProc ? 1 : 0, R.MasterReflectDamage, R.MasterReflectRate);
	}
	return TEXT("comando de skill desconhecido");
}

void AAoaCharacter::GrantDemoKit()
{
	// Consolidacao: kit do laboratorio inclui o conjunto Blade Knight 102 + asa para demonstrar
	// equipar/desequipar com atualizacao visual real; comerciante tambem vende o conjunto.
	Wallet->GrantInitial(600);
	FGuid Id;
	Inventory->TryAdd(TEXT("aoa.espada.aco"), 1, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.frasco.resina"), 2, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.ferramenta.runica"), 1, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.set102.elmo"), 1, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.set102.peitoral"), 1, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.set102.calca"), 1, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.set102.luvas"), 1, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.set102.botas"), 1, -1, -1, Id);
	Inventory->TryAdd(TEXT("aoa.set102.asas"), 1, -1, -1, Id);
	UpdatePreviewCapture();
}

// ---------------------------------------------------------------- Mundo Aberto: gates de nivel/quest (P-UE-44)
void AAoaCharacter::UnlockWorldGate(FName GateKey)
{
	if (!GateKey.IsNone() && !UnlockedWorldGates.Contains(GateKey))
	{
		UnlockedWorldGates.Add(GateKey);
	}
}

void AAoaCharacter::UpdateWorldGateTravel()
{
	if (bPlayerDead || !GetWorld())
	{
		return;
	}
	APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController())
	{
		return;
	}
	const FVector Pos = GetActorLocation();
	const FName Node = UAoaWorldGateLibrary::NodeAtPosition(Pos);
	if (!bGateTrackingInit)
	{
		bGateTrackingInit = true;
		LastGateValidLocation = Pos;
		LastGateNode = Node;
		return;
	}
	if (Node.IsNone())
	{
		// Em transicao aberta: atualiza o ultimo ponto valido, mantendo o ultimo nucleo visitado.
		LastGateValidLocation = Pos;
		return;
	}
	if (Node == LastGateNode)
	{
		LastGateValidLocation = Pos;
		return;
	}
	const FAoaWorldGateResult Res = UAoaWorldGateLibrary::CheckConnection(LastGateNode, Node, GetCharacterLevel(), UnlockedWorldGates);
	if (Res.bAllowed)
	{
		LastGateNode = Node;
		LastGateValidLocation = Pos;
		return;
	}
	// Bloqueado: devolve o jogador ao ultimo ponto valido e informa o requisito (toast + mensagem de sistema).
	SetActorLocation(LastGateValidLocation, false, nullptr, ETeleportType::TeleportPhysics);
	LastGateBlockMessage = Res.Message;
	const double Now = GetNowSeconds();
	if (Now >= NextGateBlockToastTime)
	{
		NextGateBlockToastTime = Now + 2.0;
		if (AAoaHud* Hud = Cast<AAoaHud>(PC->GetHUD()))
		{
			Hud->SetToast(Res.Message, 2.5f);
		}
		if (Social)
		{
			Social->SystemMessage(Res.Message, Now);
		}
	}
}
