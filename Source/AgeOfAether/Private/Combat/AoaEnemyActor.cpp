#include "Combat/AoaEnemyActor.h"
#include "Character/AoaVisualCatalog.h"
#include "Combat/AoaCombatVisibility.h"
#include "Combat/AoaAttributeComponent.h"
#include "Combat/AoaCombatComponent.h"
#include "Character/AoaCharacter.h"
#include "World/AoaMonsterDefinition.h"
#include "World/AoaWorldMacroNavLibrary.h"
#include "World/AoaMonsterAIController.h"
#include "Progression/AoaBalanceLibrary.h"
#include "VFX/AoaVfxEffect.h"
#include "Events/AoaEventSubsystem.h"
#include "World/AoaOriginalQuestSubsystem.h"
#include "Social/AoaSocialComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/FloatingPawnMovement.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/**
	 * Trace vertical de chao aceitando somente atores marcados com a tag "AoaGround" (terreno/estrada/praca).
	 * Ignora arvores, rochas e construcoes (mesmo que tenham colisao complexa) para o monstro nao "subir" nelas.
	 */
	bool AoaEnemyTraceGround(UWorld* World, const FVector& Start, const FVector& End, const AActor* IgnoreActor, FHitResult& OutHit)
	{
		if (!World) { return false; }
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaEnemyGround), false, IgnoreActor);
		for (int32 i = 0; i < 12; ++i)
		{
			if (!World->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params)) { return false; }
			AActor* HitActor = OutHit.GetActor();
			if (HitActor && HitActor->ActorHasTag(TEXT("AoaGround"))) { return true; }
			Params.AddIgnoredActor(HitActor);
		}
		return false;
	}
}

AAoaEnemyActor::AAoaEnemyActor()
{
	PrimaryActorTick.bCanEverTick = true;

	// Raiz = capsula (centro do ator); o pe do modelo fica deslocado -HalfHeight para apoiar no chao.
	// Colisao "Pawn": bloqueia Pawn/WorldStatic/WorldDynamic (jogador e cenário) e ignora Visibility (LOS propria).
	Capsule = CreateDefaultSubobject<UCapsuleComponent>(TEXT("Capsule"));
	SetRootComponent(Capsule);
	Capsule->InitCapsuleSize(50.f, 70.f);
	Capsule->SetCollisionProfileName(TEXT("Pawn"));

	// Monster06 (mob de treino) reimportado com rotacao XYZ (Consolidacao FASE 5): o asset ja vem
	// em pe na origem (bounds UE: origem 8.64,-13.44,89.17 / extensao 51.81,55.42,89.54 -> pes em z=-0.37).
	MeshComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MeshComp"));
	MeshComp->SetupAttachment(Capsule);
	MeshComp->SetRelativeLocation(FVector(-8.64f, 13.44f, 0.37f - 70.f));
	MeshComp->SetRelativeRotation(FRotator::ZeroRotator);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	{
		static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshRef(TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06.Monster06"));
		if (MeshRef.Succeeded()) { MeshComp->SetSkeletalMeshAsset(MeshRef.Object); }
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act00(TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act00.Monster06AOA_Armature_Monster06_Act00"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act02(TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act02.Monster06AOA_Armature_Monster06_Act02"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act03(TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act03.Monster06AOA_Armature_Monster06_Act03"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act04(TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act04.Monster06AOA_Armature_Monster06_Act04"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act05(TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act05.Monster06AOA_Armature_Monster06_Act05"));
		static ConstructorHelpers::FObjectFinder<UAnimSequence> Act06(TEXT("/Game/AgeOfAether/Characters/Monster06/Monster06AOA_Armature_Monster06_Act06.Monster06AOA_Armature_Monster06_Act06"));
		IdleAnim = Act00.Succeeded() ? Act00.Object : nullptr;   // Stop1
		MoveAnim = Act02.Succeeded() ? Act02.Object : nullptr;   // Walk
		AttackAnim = Act03.Succeeded() ? Act03.Object : nullptr; // Attack1
		Attack2Anim = Act04.Succeeded() ? Act04.Object : nullptr;// Attack2
		HitAnim = Act05.Succeeded() ? Act05.Object : nullptr;    // Shock
		SkillAnim = Attack2Anim;
		DeathAnim = Act06.Succeeded() ? Act06.Object : nullptr;   // Die
	}

	Movement = CreateDefaultSubobject<UFloatingPawnMovement>(TEXT("Movement"));
	Movement->MaxSpeed = 250.f;
	Movement->Acceleration = 1600.f;
	Movement->Deceleration = 2400.f;
	Movement->SetUpdatedComponent(Capsule);

	Attributes = CreateDefaultSubobject<UAoaAttributeComponent>(TEXT("Attributes"));
	Combat = CreateDefaultSubobject<UAoaCombatComponent>(TEXT("Combat"));
	DisplayName = NSLOCTEXT("AoaEnemy", "Monster06Name", "Monstro 06 (Treino)");

	AIControllerClass = AAoaMonsterAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AAoaEnemyActor::ApplyConfig()
{
	if (bAppliedConfig || !Attributes) { return; }
	bAppliedConfig = true;
	if (Definition)
	{
		ApplyDefinitionConfig(Definition);
		return;
	}
	// Legado Monster06 (laboratorio/regressao): sem IA, sem XP.
	Attributes->SetDefaultBaseAttributes(MaxHP, MaxMana, Attack, Defense, true);
	Attributes->OnDamaged.AddUObject(this, &AAoaEnemyActor::HandleDamaged);
	Attributes->OnDeath.AddUObject(this, &AAoaEnemyActor::HandleDeath);
	EffectiveLevel = 1;
	EffectiveXP = 0;
	MoveSpeedCm = 0.f;
	AttackRangeCm = 150.f;
	PerceptionRangeCm = 0.f;
	LeashRangeCm = 0.f;
	AttackCooldownSeconds = 1.f;
	AttackWindupSeconds = 0.35f;
	PatrolRadiusCm = 0.f;
	PatrolWaitSeconds = 1.f;
	bAggressiveCfg = false;
	if (Movement)
	{
		Movement->MaxSpeed = 0.f;
		Movement->Deactivate();
	}
}

void AAoaEnemyActor::ApplyDefinitionConfig(UAoaMonsterDefinition* Def)
{
	if (!Def || !Attributes || !MeshComp || !Capsule) { return; }
	DisplayName = Def->DisplayName;
	const float Radius = FMath::Max(10.f, Def->CapsuleRadius);
	const float HalfHeight = FMath::Max(10.f, Def->CapsuleHalfHeight);
	Capsule->SetCapsuleSize(Radius, HalfHeight);
	const FString ProfileKey = Def->MonsterId.ToString() + TEXT(".");
	const FString MeshOverride = AoaVisualCatalog::Path(ProfileKey + TEXT("mesh"));
	USkeletalMesh* Chosen = MeshOverride.IsEmpty() ? nullptr : LoadObject<USkeletalMesh>(nullptr, *MeshOverride);
	if (!Chosen) { Chosen = Def->Mesh.LoadSynchronous(); }
	const auto* Defaults = GetDefault<AAoaEnemyActor>();
	if (!Chosen && Defaults->MeshComp) { Chosen = Defaults->MeshComp->GetSkeletalMeshAsset(); }
	if (USkeletalMesh* M = Chosen)
	{
		MeshComp->SetSkeletalMeshAsset(M);
		const float S = FMath::Max(0.05f, Def->MeshScale);
		const FBoxSphereBounds B = M->GetBounds();
		MeshComp->SetRelativeScale3D(FVector(S));
		// Raiz do ator = centro da capsula; apoia os pes em z = -HalfHeight (chao). Frente +Y -> yaw -90 para +X do ator.
		MeshComp->SetRelativeLocation(FVector(-B.Origin.X * S, -B.Origin.Y * S, -(B.Origin.Z - B.BoxExtent.Z) * S - HalfHeight));
		MeshComp->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	}
	// As definicoes dinamicas podem trazer somente atributos.
	auto Resolve = [this, &ProfileKey](const TCHAR* State, UAnimSequence* Configured, UAnimSequence* DefaultClip)
	{
		const auto* Body = MeshComp->GetSkeletalMeshAsset();
		auto Compatible = [Body](UAnimSequence* Candidate)
		{
			return Candidate && Body && Candidate->GetSkeleton() == Body->GetSkeleton();
		};
		const FString Path = AoaVisualCatalog::Path(ProfileKey + State);
		UAnimSequence* Explicit = Path.IsEmpty() ? nullptr : LoadObject<UAnimSequence>(nullptr, *Path);
		if (Compatible(Explicit)) { return Explicit; }
		if (Compatible(Configured)) { return Configured; }
		return Compatible(DefaultClip) ? DefaultClip : nullptr;
	};
	IdleAnim = Resolve(TEXT("idle"), Def->AnimIdle.LoadSynchronous(), Defaults->IdleAnim);
	MoveAnim = Resolve(TEXT("walk"), Def->AnimWalk.LoadSynchronous(), Defaults->MoveAnim);
	AttackAnim = Resolve(TEXT("attack"), Def->AnimAttack1.LoadSynchronous(), Defaults->AttackAnim);
	Attack2Anim = Resolve(TEXT("attack2"), Def->AnimAttack2.LoadSynchronous(), Defaults->Attack2Anim);
	HitAnim = Resolve(TEXT("hit"), Def->AnimHit.LoadSynchronous(), Defaults->HitAnim);
	DeathAnim = Resolve(TEXT("death"), Def->AnimDeath.LoadSynchronous(), Defaults->DeathAnim);
	if (!IdleAnim) { IdleAnim = MoveAnim; }
	if (!MoveAnim) { MoveAnim = IdleAnim; }
	if (!AttackAnim) { AttackAnim = Attack2Anim; }
	if (!Attack2Anim) { Attack2Anim = AttackAnim; }
	SkillAnim = Resolve(TEXT("skill"), nullptr, Attack2Anim);
	if (!IdleAnim || !AttackAnim || !DeathAnim)
	{
		UE_LOG(LogTemp, Warning, TEXT("AoaVisual: perfil de animacao incompleto %s"), *ProfileKey);
	}
	CurrentClip = nullptr;
	MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	if (HasActorBegunPlay()) { PlayClip(IdleAnim, true); }

	EffectiveLevel = FMath::Max(1, DefinitionLevelOverride > 0 ? DefinitionLevelOverride : Def->Level);
	EffectiveLootGrade = UAoaBalanceLibrary::LootGradeForLevel(EffectiveLevel);
	int32 HP, Atk, Defv;
	if (bBossOverride || EffectiveLevel > 50)
	{
		// P-UE-45: balanceamento AoA 1-400 (faixas F1..F10) acima do teto legado de nivel 50 ou para chefes.
		HP = UAoaBalanceLibrary::MonsterMaxHP(Def->MaxHP, EffectiveLevel, bBossOverride);
		Atk = UAoaBalanceLibrary::MonsterAttack(Def->Attack, EffectiveLevel);
		Defv = UAoaBalanceLibrary::MonsterDefense(Def->Defense, EffectiveLevel);
		EffectiveXP = FMath::Max(0, UAoaBalanceLibrary::MonsterKillXP(EffectiveLevel, bBossOverride, false));
	}
	else
	{
		// Conteudo legado (niveis 1..50): mantem a escala linear original (regressao U09 preservada).
		const float L = static_cast<float>(EffectiveLevel - 1);
		HP = FMath::Max(1, FMath::RoundToInt(Def->MaxHP * (1.f + 0.20f * L)));
		Atk = FMath::Max(0, FMath::RoundToInt(Def->Attack * (1.f + 0.10f * L)));
		Defv = FMath::Max(0, FMath::RoundToInt(Def->Defense * (1.f + 0.08f * L)));
		EffectiveXP = FMath::Max(0, FMath::RoundToInt(Def->XP * (1.f + 0.20f * L)));
	}
	Attributes->SetDefaultBaseAttributes(HP, Def->MaxMana, Atk, Defv, true);
	Attributes->OnDamaged.AddUObject(this, &AAoaEnemyActor::HandleDamaged);
	Attributes->OnDeath.AddUObject(this, &AAoaEnemyActor::HandleDeath);

	MoveSpeedCm = FMath::Max(0.f, Def->MoveSpeed);
	AttackRangeCm = FMath::Max(50.f, Def->AttackRangeCm);
	PerceptionRangeCm = FMath::Max(100.f, Def->PerceptionRangeCm);
	LeashRangeCm = FMath::Max(PerceptionRangeCm, Def->LeashRangeCm);
	AttackCooldownSeconds = FMath::Max(0.3f, Def->AttackCooldownSeconds);
	AttackWindupSeconds = FMath::Max(0.05f, Def->AttackWindupSeconds);
	PatrolRadiusCm = DefinitionPatrolRadiusOverride > 0.f ? DefinitionPatrolRadiusOverride : FMath::Max(50.f, Def->PatrolRadiusCm);
	PatrolWaitSeconds = FMath::Max(0.1f, Def->PatrolWaitSeconds);
	bAggressiveCfg = (DefinitionAggroOverride == 0) ? false : ((DefinitionAggroOverride == 1) ? true : Def->bAggressive);
	RespawnSecondsCfg = FMath::Max(0.5f, Def->RespawnSeconds);

	if (Movement)
	{
		Movement->MaxSpeed = MoveSpeedCm;
		Movement->Acceleration = MoveSpeedCm * 6.f + 200.f;
		Movement->Deceleration = MoveSpeedCm * 8.f + 400.f;
		Movement->SetUpdatedComponent(Capsule);
		Movement->Activate(true);
	}
	if (Combat)
	{
		TArray<FAoaSkillDef> Skills = FAoaSkillRegistry::GetDefaults();
		for (FAoaSkillDef& S : Skills)
		{
			if (S.SkillId == FAoaSkillRegistry::BasicAttackId)
			{
				// compensa a diferenca entre a raiz do monstro (chao) e o centro do capsule do jogador
				S.RangeCm = AttackRangeCm + 70.f;
				S.CooldownSeconds = AttackCooldownSeconds;
				S.DamageMultiplier = 1.f;
				S.ManaCost = 0;
			}
		}
		Combat->Skills = Skills;
	}
	AIRng.Initialize(DefinitionSeedOverride != 0 ? DefinitionSeedOverride : (Def->LootSeed + 17));
}

void AAoaEnemyActor::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ApplyConfig();
}

void AAoaEnemyActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyConfig();
	if (UWorld* W = GetWorld())
	{
		// Apoia a capsula no chao real (terreno/estaticos) no nascimento: centro = impacto + HalfHeight + 2cm.
		const float HH = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 80.f;
		FHitResult GroundHit;
		const FVector From = GetActorLocation() + FVector(0.f, 0.f, HH + 40.f);
		const FVector To = GetActorLocation() - FVector(0.f, 0.f, 2500.f);
		if (AoaEnemyTraceGround(W, From, To, this, GroundHit))
		{
			SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, GroundHit.ImpactPoint.Z + HH + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
	if (!bHomeInitialized)
	{
		HomeLocation = GetActorLocation();
		bHomeInitialized = true;
	}
	PlayClip(IdleAnim, true);
	if (Definition && GetWorld())
	{
		NextPatrolTime = static_cast<double>(GetWorld()->GetTimeSeconds()) + AIRng.FRandRange(0.3f, 1.5f);
	}
}

FVector AAoaEnemyActor::GetNavAgentLocation() const
{
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 80.f;
	return GetActorLocation() - FVector(0.f, 0.f, HalfHeight);
}

float AAoaEnemyActor::GetClipDuration(const UAnimSequence* Clip) const
{
	if (!Clip) { return 0.3f; }
	return static_cast<float>(Clip->GetPlayLength()) / FMath::Max(0.01f, Clip->RateScale);
}

void AAoaEnemyActor::PlayClip(UAnimSequence* Clip, bool bLoop)
{
	if (!Clip || !MeshComp) { return; }
	if (bLoop && CurrentClip == Clip && MeshComp->IsPlaying()) { return; }
	CurrentClip = Clip;
	if (MeshComp && Clip)
	{
		MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		MeshComp->PlayAnimation(Clip, bLoop);
		// U09.3: SingleNode aplica PlayRate * RateScale; manter PlayRate=1.0 (corrige duplicacao que deixava lento).
		MeshComp->SetPlayRate(1.0f); // U09.3: RateScale do asset ja e aplicado pelo SingleNode (PlayRate * RateScale)
	}
}

FString AAoaEnemyActor::GetEnemyDisplayName() const
{
	if (Definition && !Definition->DisplayName.IsEmpty()) { return Definition->DisplayName.ToString(); }
	return DisplayName.ToString();
}

FString AAoaEnemyActor::GetCurrentClipName() const
{
	return CurrentClip ? CurrentClip->GetName() : FString(TEXT("(none)"));
}

FString AAoaEnemyActor::GetAIStateName() const
{
	switch (AIState)
	{
	case EAoaAIState::Idle: return TEXT("Idle");
	case EAoaAIState::Patrol: return TEXT("Patrol");
	case EAoaAIState::Chase: return TEXT("Chase");
	case EAoaAIState::Attack: return TEXT("Attack");
	case EAoaAIState::Return: return TEXT("Return");
	case EAoaAIState::Dead: return TEXT("Dead");
	default: return TEXT("?");
	}
}

void AAoaEnemyActor::RestoreIdle()
{
	if (IsDead()) { return; }
	if (Definition && (AIState == EAoaAIState::Chase || AIState == EAoaAIState::Attack || AIState == EAoaAIState::Return))
	{
		return;
	}
	PlayClip(IdleAnim, true);
}

void AAoaEnemyActor::PlayHitFeedback()
{
	if (IsDead()) { return; }
	PlayClip(HitAnim, false);
	if (!Definition && GetWorld())
	{
		const float Len = HitAnim ? (static_cast<float>(HitAnim->GetPlayLength()) / FMath::Max(0.01f, HitAnim->RateScale)) : 0.3f;
		GetWorld()->GetTimerManager().SetTimer(HitRestoreTimer, this, &AAoaEnemyActor::RestoreIdle, FMath::Clamp(Len, 0.3f, 2.0f), false);
	}
}

void AAoaEnemyActor::PlayDeathFeedback()
{
	PlayClip(DeathAnim, false);
}

bool AAoaEnemyActor::IsDead() const
{
	return Attributes && !Attributes->IsAlive();
}

void AAoaEnemyActor::SetSlowPercent(float Percent)
{
	CurrentSlowPercent = FMath::Clamp(Percent, 0.f, 90.f);
	if (Movement && MoveSpeedCm > 0.f)
	{
		Movement->MaxSpeed = MoveSpeedCm * (1.f - CurrentSlowPercent / 100.f);
	}
}

void AAoaEnemyActor::ApplyStun(float Duration)
{
	if (Duration <= 0.f) { return; }
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;
	StunUntil = FMath::Max(StunUntil, Now + static_cast<double>(Duration));
	bAttackPending = false;
	if (AAoaMonsterAIController* MC = Cast<AAoaMonsterAIController>(GetController())) { MC->StopAIMove(); }
}

void AAoaEnemyActor::ClearStun()
{
	StunUntil = 0.0;
}

bool AAoaEnemyActor::IsStunned() const
{
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;
	return Now < StunUntil;
}

double AAoaEnemyActor::GetStunRemaining() const
{
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;
	return FMath::Max(0.0, StunUntil - Now);
}

void AAoaEnemyActor::HandleDamaged(int32 Delta, int32 NewHP)
{
	if (NewHP > 0)
	{
		if (Definition && GetWorld())
		{
			const double Now = static_cast<double>(GetWorld()->GetTimeSeconds());
			const bool bWasAttackPending = bAttackPending;
			bAttackPending = false;
			LastDamagedTime = Now;
			HitStunUntil = Now + FMath::Min(GetClipDuration(HitAnim), 0.9f);
			AggroUntil = Now + 8.0;
			NextAttackTime = FMath::Max(NextAttackTime, Now + 0.4);
			if (AIState == EAoaAIState::Idle || AIState == EAoaAIState::Patrol || AIState == EAoaAIState::Return)
			{
				SetAIState(EAoaAIState::Chase);
			}
			if (bWasAttackPending)
			{
				if (AAoaMonsterAIController* MC = Cast<AAoaMonsterAIController>(GetController())) { MC->StopAIMove(); }
			}
		}
		PlayHitFeedback();
	}
}

void AAoaEnemyActor::HandleDeath(UAoaAttributeComponent* Victim)
{
	if (bDeathHandled) { return; }
	bDeathHandled = true;
	++DeathHandledCount;
	AIState = EAoaAIState::Dead;
	bAttackPending = false;
	if (Movement) { Movement->StopMovementImmediately(); }
	if (AAoaMonsterAIController* MC = Cast<AAoaMonsterAIController>(GetController())) { MC->StopAIMove(); }
	PlayDeathFeedback();
	SpawnDeathVfx();
	RewardPlayer = ResolveRewardPlayer();
	GrantRewardsOnce();
	OnEnemyDied.Broadcast(this);
	if (UWorld* World = GetWorld())
	{
		AAoaCharacter* Player = GetRewardPlayer();
		if (Player && !Player->IsPlayerDead() && Player->GetAttributes() && Player->GetAttributes()->IsAlive())
		{
			if (UAoaEventSubsystem* Events = World->GetSubsystem<UAoaEventSubsystem>())
			{
				Events->NotifyEnemyKilled(Player, this);
			}
			if (UAoaOriginalQuestSubsystem* Quests = World->GetSubsystem<UAoaOriginalQuestSubsystem>())
			{
				Quests->NotifyEnemyKilled(Player, this);
			}
			if (UAoaSocialComponent* Soc = Player->GetSocial())
			{
				Soc->ReceiveChat(EAoaChatChannel::Combat, TEXT("Sistema"), FString::Printf(TEXT("%s derrotado (+%d XP)"), *GetEnemyDisplayName(), EffectiveXP));
			}
		}
	}
}

AAoaCharacter* AAoaEnemyActor::GetRewardPlayer() const
{
	return RewardPlayer.Get();
}

AAoaCharacter* AAoaEnemyActor::ResolveRewardPlayer() const
{
	if (!Attributes || !GetWorld()) { return nullptr; }
	const TWeakObjectPtr<AActor> Source = Attributes->GetKillingSource();
	if (Source.IsValid() || Source.IsStale())
	{
		// Um efeito de um jogador que saiu nunca transfere o abate a outro jogador.
		return Cast<AAoaCharacter>(Source.Get());
	}

	// Dano sem autor dos laboratorios legados. Nunca escolher por distancia entre varios jogadores.
	AAoaCharacter* OnlyPlayer = nullptr;
	for (TActorIterator<AAoaCharacter> It(GetWorld()); It; ++It)
	{
		if (OnlyPlayer) { return nullptr; }
		OnlyPlayer = *It;
	}
	return OnlyPlayer;
}

void AAoaEnemyActor::GrantRewardsOnce()
{
	if (!bDeathHandled || bRewardsGranted) { return; }
	bRewardsGranted = true;
	if (EffectiveXP <= 0) { return; }
	AAoaCharacter* Player = GetRewardPlayer();
	if (Player && !Player->IsPlayerDead() && Player->GetAttributes() && Player->GetAttributes()->IsAlive())
	{
		Player->GrantXP(EffectiveXP);
	}
}

void AAoaEnemyActor::SpawnDeathVfx()
{
	if (!Definition || !GetWorld()) { return; }
	USkeletalMesh* FxMesh = Definition->VfxMesh.LoadSynchronous();
	UAnimSequence* FxAnim = Definition->VfxAnim.LoadSynchronous();
	if (!FxMesh) { return; }
	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Loc = GetActorLocation() + FVector(0.f, 0.f, 10.f);
	if (AAoaVfxEffect* Fx = GetWorld()->SpawnActor<AAoaVfxEffect>(AAoaVfxEffect::StaticClass(), Loc, FRotator::ZeroRotator, P))
	{
		Fx->InitEffect(FxMesh, FxAnim, 0.f, FMath::Max(0.1f, Definition->VfxScale));
	}
}

// ---------------------------------------------------------------- IA (U09)
AAoaCharacter* AAoaEnemyActor::FindPlayer() const
{
	AAoaCharacter* Best = nullptr;
	double BestDist = TNumericLimits<double>::Max();
	if (const UWorld* World = GetWorld())
	{
		for (TActorIterator<AAoaCharacter> It(World); It; ++It)
		{
			AAoaCharacter* C = *It;
			if (!C || !C->GetAttributes() || !C->GetAttributes()->IsAlive()) { continue; }
			const double D = FVector::DistSquared(C->GetActorLocation(), GetActorLocation());
			if (D < BestDist) { BestDist = D; Best = C; }
		}
	}
	return Best;
}

void AAoaEnemyActor::SetAIState(EAoaAIState NewState)
{
	AIState = NewState;
}

bool AAoaEnemyActor::HasLineOfSightTo(AActor* Other) const
{
	if (!Other || !GetWorld()) { return false; }
	const float HalfHeight = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 80.f;
	const FVector Start = GetActorLocation() + FVector(0.f, 0.f, HalfHeight + 20.f);
	const FVector End = Other->GetActorLocation() + FVector(0.f, 0.f, 50.f);
	FHitResult Hit;
	return !AoaCombatVisibility::IsBlocked(*GetWorld(), Start, End, this, Other, Hit);
}

void AAoaEnemyActor::FaceLocation(const FVector& Loc, float DeltaSeconds)
{
	FVector To = Loc - GetActorLocation();
	To.Z = 0.f;
	if (To.SizeSquared() < 4.f) { return; }
	const float TargetYaw = To.Rotation().Yaw;
	const FRotator Current = GetActorRotation();
	const FRotator NewRot = FMath::RInterpTo(FRotator(0.f, Current.Yaw, 0.f), FRotator(0.f, TargetYaw, 0.f), DeltaSeconds, 8.f);
	SetActorRotation(NewRot);
}

void AAoaEnemyActor::ChoosePatrolPoint(FVector& OutPoint) const
{
	const float Angle = AIRng.FRandRange(0.f, 2.f * PI);
	const float Radius = PatrolRadiusCm * FMath::Sqrt(AIRng.FRand());
	OutPoint = HomeLocation + FVector(FMath::Cos(Angle) * Radius, FMath::Sin(Angle) * Radius, 0.f);
	if (UWorld* World = GetWorld())
	{
		FHitResult Hit;
		if (AoaEnemyTraceGround(World, OutPoint + FVector(0.f, 0.f, 500.f), OutPoint - FVector(0.f, 0.f, 1200.f), this, Hit))
		{
			const float HH = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 80.f;
			OutPoint.Z = Hit.ImpactPoint.Z + HH + 2.f;
		}
		else
		{
			OutPoint.Z = HomeLocation.Z;
		}
	}
}

void AAoaEnemyActor::MoveTowards(const FVector& Dest, float AcceptanceRadius)
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	const double Now = static_cast<double>(World->GetTimeSeconds());
	AAoaMonsterAIController* AIC = Cast<AAoaMonsterAIController>(GetController());
	const bool bNewDest = FVector::Dist2D(Dest, LastMoveDest) > 80.f;
	const bool bNavActive = AIC && AIC->IsMoveRequestActive();
	if (AIC)
	{
		if (bNewDest || (!bNavActive && (Now - LastPathRequestTime) > 1.2))
		{
			const bool bOk = AIC->RequestMoveTo(Dest, AcceptanceRadius);
			LastPathRequestTime = Now;
			LastMoveDest = Dest;
			bFallbackMove = !bOk;
			if (bOk) { return; }
		}
		else if (bNavActive && !bNewDest)
		{
			bFallbackMove = false;
			LastMoveDest = Dest;
			return;
		}
	}
	// Fallback direto com sweep + snap ao chao (usado em mundo sem NavMesh/falha de caminho).
	bFallbackMove = true;
	LastMoveDest = Dest;
	FVector Loc = GetActorLocation();
	FVector SteerTarget = Dest;
	float SteerAcceptance = AcceptanceRadius;
	// P-UE-43 (CP-055): no Mundo Aberto (transicoes sem NavMesh) a IA segue a rota macro (A*, rios/agua bloqueados).
	const bool bWorldOpen = World->GetMapName().Contains(TEXT("WorldOpen"));
	if (bWorldOpen)
	{
		const bool bGoalChanged = FVector::Dist2D(Dest, MacroMoveGoal) > 80.f || MacroMovePath.Num() < 2;
		if (bGoalChanged || (Now - MacroMoveRepathTime) > 2.0)
		{
			TArray<FVector> NewPath;
			if (UAoaWorldMacroNavLibrary::FindMacroPath(Loc, Dest, NewPath) && NewPath.Num() >= 2)
			{
				MacroMovePath = NewPath;
				MacroMoveIndex = 1;
			}
			else
			{
				MacroMovePath.Reset();
				MacroMoveIndex = 0;
			}
			MacroMoveGoal = Dest;
			MacroMoveRepathTime = Now;
		}
		if (MacroMovePath.Num() >= 2)
		{
			// Avanca waypoints ja alcancados; o ultimo ponto e sempre o destino final.
			while (MacroMoveIndex < MacroMovePath.Num() - 1 && FVector::Dist2D(Loc, MacroMovePath[MacroMoveIndex]) <= 90.f)
			{
				++MacroMoveIndex;
			}
			MacroMoveIndex = FMath::Clamp(MacroMoveIndex, 1, MacroMovePath.Num() - 1);
			SteerTarget = MacroMovePath[MacroMoveIndex];
			SteerAcceptance = (MacroMoveIndex >= MacroMovePath.Num() - 1) ? AcceptanceRadius : 45.f;
		}
	}
	FVector Delta(SteerTarget.X - Loc.X, SteerTarget.Y - Loc.Y, 0.f);
	const float Dist = Delta.Size();
	if (Dist > SteerAcceptance)
	{
		const FVector Dir = Delta / Dist;
		const float Speed = MoveSpeedCm * (1.f - CurrentSlowPercent / 100.f);
		const float Step = FMath::Min(Speed * World->GetDeltaSeconds(), Dist - SteerAcceptance);
		FHitResult Hit;
		AddActorWorldOffset(Dir * Step, true, &Hit);
		FHitResult GHit;
		if (AoaEnemyTraceGround(World, GetActorLocation() + FVector(0.f, 0.f, 300.f), GetActorLocation() - FVector(0.f, 0.f, 1200.f), this, GHit))
		{
			const float HH = Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 80.f;
			SetActorLocation(FVector(GetActorLocation().X, GetActorLocation().Y, GHit.ImpactPoint.Z + HH + 2.f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}
}

void AAoaEnemyActor::StartAttack(AActor* Target)
{
	UWorld* World = GetWorld();
	if (!World || !Target) { return; }
	const double Now = static_cast<double>(World->GetTimeSeconds());
	bAttackPending = true;
	PendingAttackTarget = Target;
	AttackImpactTime = Now + AttackWindupSeconds;
	NextAttackTime = Now + AttackCooldownSeconds;
	UAnimSequence* Clip = (AttackCounter++ % 2 == 0) ? (AttackAnim ? AttackAnim : Attack2Anim) : (Attack2Anim ? Attack2Anim : AttackAnim);
	PlayClip(Clip, false);
}

void AAoaEnemyActor::ResolveAttack()
{
	bAttackPending = false;
	AActor* Target = PendingAttackTarget.Get();
	PendingAttackTarget.Reset();
	UWorld* World = GetWorld();
	if (!Target || !World || IsDead() || !Combat) { return; }
	if (AAoaCharacter* P = Cast<AAoaCharacter>(Target))
	{
		if (P->IsPlayerDead() || !P->GetAttributes() || !P->GetAttributes()->IsAlive()) { return; }
	}
	const double Now = static_cast<double>(World->GetTimeSeconds());
	const FAoaCombatResult R = Combat->ExecuteAttack(FAoaSkillRegistry::BasicAttackId, Target, Now);
	if (R.bSuccess)
	{
		// VFX real de impacto corpo-a-corpo (acervo Effect/shockwave_ground01.bmd).
		USkeletalMesh* FxMesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/AgeOfAether/VFX/ShockwaveGround/Vfx_ShockwaveGround.Vfx_ShockwaveGround"));
		UAnimSequence* FxAnim = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/AgeOfAether/VFX/ShockwaveGround/Vfx_ShockwaveGround_Act00.Vfx_ShockwaveGround_Act00"));
		if (FxMesh)
		{
			FActorSpawnParameters P;
			P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			const FVector Loc = Target->GetActorLocation() - FVector(0.f, 0.f, 80.f);
			if (AAoaVfxEffect* Fx = World->SpawnActor<AAoaVfxEffect>(AAoaVfxEffect::StaticClass(), Loc, FRotator::ZeroRotator, P))
			{
				Fx->InitEffect(FxMesh, FxAnim, 0.f, 1.4f);
			}
		}
	}
}

void AAoaEnemyActor::ForceAggro(AActor* Target)
{
	if (!GetWorld() || IsDead()) { return; }
	AggroUntil = static_cast<double>(GetWorld()->GetTimeSeconds()) + 20.0;
	if (Target && Target != this) { PendingAttackTarget = Target; }
	SetAIState(EAoaAIState::Chase);
}

bool AAoaEnemyActor::ForceMoveTo(const FVector& Destination)
{
	LastMoveDest = Destination;
	PatrolTarget = Destination;
	LastPathRequestTime = -1000.0;
	AAoaMonsterAIController* AIC = Cast<AAoaMonsterAIController>(GetController());
	bool bOk = false;
	if (AIC)
	{
		bOk = AIC->RequestMoveTo(Destination, 60.f);
	}
	bFallbackMove = !bOk;
	SetAIState(EAoaAIState::Patrol);
	return bOk;
}

void AAoaEnemyActor::TickAI(float DeltaSeconds)
{
	UWorld* World = GetWorld();
	if (!World) { return; }
	const double Now = static_cast<double>(World->GetTimeSeconds());
	AAoaCharacter* Player = FindPlayer();
	const bool bPlayerAlive = Player && !Player->IsPlayerDead() && Player->GetAttributes() && Player->GetAttributes()->IsAlive();
	const float DistPlayer = bPlayerAlive ? FVector::Dist2D(GetActorLocation(), Player->GetActorLocation()) : 1e9f;
	const bool bSees = bPlayerAlive && DistPlayer <= PerceptionRangeCm && HasLineOfSightTo(Player);
	const bool bDamaged = (Now - LastDamagedTime) <= 5.0;

	if (bAttackPending)
	{
		if (Now >= AttackImpactTime)
		{
			ResolveAttack();
			if (IsDead()) { return; }
		}
		else
		{
			return;
		}
	}
	if (Now < HitStunUntil || Now < StunUntil) { return; }

	// Percepcao / aggro
	if (bPlayerAlive && bSees && (bAggressiveCfg || bDamaged || Now < AggroUntil))
	{
		if (AIState == EAoaAIState::Idle || AIState == EAoaAIState::Patrol || AIState == EAoaAIState::Return)
		{
			AggroUntil = Now + 5.0;
			SetAIState(EAoaAIState::Chase);
		}
		else if (AIState == EAoaAIState::Chase || AIState == EAoaAIState::Attack)
		{
			AggroUntil = Now + 5.0;
		}
	}

	switch (AIState)
	{
	case EAoaAIState::Idle:
		if (CurrentClip != IdleAnim && CurrentClip != HitAnim && !bAttackPending) { PlayClip(IdleAnim, true); }
		if (Now >= NextPatrolTime && PatrolRadiusCm > 1.f && MoveSpeedCm > 1.f)
		{
			FVector P;
			ChoosePatrolPoint(P);
			PatrolTarget = P;
			LastMoveDest = FVector(1e9f, 1e9f, 0.f);
			MoveTowards(PatrolTarget, 70.f);
			SetAIState(EAoaAIState::Patrol);
			NextPatrolTime = Now + FMath::Max(4.f, (PatrolRadiusCm * 2.f) / FMath::Max(80.f, MoveSpeedCm) + PatrolWaitSeconds * 2.f);
		}
		break;

	case EAoaAIState::Patrol:
		if (FVector::Dist2D(GetActorLocation(), PatrolTarget) <= 90.f || Now >= NextPatrolTime)
		{
			if (AAoaMonsterAIController* MC = Cast<AAoaMonsterAIController>(GetController())) { MC->StopAIMove(); }
			SetAIState(EAoaAIState::Idle);
			NextPatrolTime = Now + PatrolWaitSeconds * AIRng.FRandRange(0.8f, 1.5f);
			PlayClip(IdleAnim, true);
		}
		else
		{
			if (MoveAnim && CurrentClip != MoveAnim) { PlayClip(MoveAnim, true); }
			MoveTowards(PatrolTarget, 70.f);
			FaceLocation(PatrolTarget, DeltaSeconds);
		}
		break;

	case EAoaAIState::Chase:
		if (!bPlayerAlive) { SetAIState(EAoaAIState::Return); break; }
		if (FVector::Dist2D(GetActorLocation(), HomeLocation) > LeashRangeCm)
		{
			SetAIState(EAoaAIState::Return);
			break;
		}
		if (DistPlayer > PerceptionRangeCm * 1.6f && Now > AggroUntil)
		{
			SetAIState(EAoaAIState::Return);
			break;
		}
		if (DistPlayer <= AttackRangeCm && HasLineOfSightTo(Player))
		{
			if (AAoaMonsterAIController* MC = Cast<AAoaMonsterAIController>(GetController())) { MC->StopAIMove(); }
			SetAIState(EAoaAIState::Attack);
			FaceLocation(Player->GetActorLocation(), DeltaSeconds);
			if (Now >= NextAttackTime) { StartAttack(Player); }
		}
		else
		{
			if (MoveAnim && CurrentClip != MoveAnim) { PlayClip(MoveAnim, true); }
			MoveTowards(Player->GetActorLocation(), FMath::Max(80.f, AttackRangeCm * 0.8f));
			FaceLocation(Player->GetActorLocation(), DeltaSeconds);
		}
		break;

	case EAoaAIState::Attack:
		if (!bPlayerAlive) { SetAIState(EAoaAIState::Return); break; }
		if (DistPlayer > AttackRangeCm * 1.3f || !HasLineOfSightTo(Player))
		{
			SetAIState(EAoaAIState::Chase);
			break;
		}
		FaceLocation(Player->GetActorLocation(), DeltaSeconds);
		if (Now >= NextAttackTime && !bAttackPending)
		{
			StartAttack(Player);
		}
		break;

	case EAoaAIState::Return:
		if (bPlayerAlive && bSees && (bAggressiveCfg || bDamaged) && DistPlayer <= PerceptionRangeCm * 0.8f
			&& FVector::Dist2D(GetActorLocation(), HomeLocation) < LeashRangeCm * 0.5f)
		{
			AggroUntil = Now + 5.0;
			SetAIState(EAoaAIState::Chase);
			break;
		}
		if (FVector::Dist2D(GetActorLocation(), HomeLocation) <= 120.f)
		{
			if (AAoaMonsterAIController* MC = Cast<AAoaMonsterAIController>(GetController())) { MC->StopAIMove(); }
			bAttackPending = false;
			Attributes->RefillVitals();
			SetAIState(EAoaAIState::Idle);
			NextPatrolTime = Now + PatrolWaitSeconds * AIRng.FRandRange(0.8f, 1.4f);
			PlayClip(IdleAnim, true);
		}
		else
		{
			if (MoveAnim && CurrentClip != MoveAnim) { PlayClip(MoveAnim, true); }
			MoveTowards(HomeLocation, 90.f);
			FaceLocation(HomeLocation, DeltaSeconds);
		}
		break;

	default:
		break;
	}
}

void AAoaEnemyActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!Definition || IsDead()) { return; }
	if (!bAttackPending && MeshComp && CurrentClip && !MeshComp->IsPlaying())
	{
		PlayClip(GetVelocity().SizeSquared2D() > 25.f ? MoveAnim : IdleAnim, true);
	}
	TickAI(DeltaSeconds);
}
