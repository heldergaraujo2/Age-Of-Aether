#include "SelectChar/AoaSelectCharHeroActor.h"
#include "Character/AoaVisualCatalog.h"
#include "Character/AoaModularBody.h"
#include "SelectChar/AoaSelectCharAssetCache.h"
#include "SelectChar/AoaSelectCharFlowSubsystem.h"
#include "Animation/AnimSequence.h"
#include "Animation/AoaDragonBlendAnimInstance.h"
#include "Components/MeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/Skeleton.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	// AAoaCharacter lives on a capsule whose center is 88 cm above the feet and uses MeshBaseOffset.Z = -79.4.
	// In the Astrarium the actor pivot is already the floor (feet), so the same model space is shifted by +8.6 cm.
	constexpr float PreviewMeshZOffset = 8.6f;
	constexpr float PreviewMeshXOffset = -3.85f;
	constexpr float DragonArmorScale = 1.9f;
	constexpr float DragonWingsZOffset = 137.f;
	const FVector MeshBaseLocation(PreviewMeshXOffset, 0.f, PreviewMeshZOffset);
	const FVector DragonWingsLocation(PreviewMeshXOffset, 0.f, PreviewMeshZOffset + DragonWingsZOffset);
}

AAoaSelectCharHeroActor::AAoaSelectCharHeroActor()
{
	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);
	PrimaryActorTick.bCanEverTick = true;
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	Profile = FAoaSelectCharPresentationProfile();
}

UAoaSelectCharAssetCache* AAoaSelectCharHeroActor::GetCache() const
{
	UWorld* W = GetWorld();
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UAoaSelectCharAssetCache>() : nullptr;
}

double AAoaSelectCharHeroActor::NowSeconds() const
{
	const UWorld* W = GetWorld();
	return W ? static_cast<double>(W->GetTimeSeconds()) : 0.0;
}

double AAoaSelectCharHeroActor::ClipDuration(const UAnimSequence* Clip) const
{
	if (!Clip) { return 0.5; }
	const float Rate = FMath::Max(0.01f, Clip->RateScale);
	return FMath::Max(0.08, static_cast<double>(Clip->GetPlayLength()) / Rate);
}

bool AAoaSelectCharHeroActor::Fail(const FString& Message)
{
	SeatVisualError = Message;
	bSeatVisualReady = false;
	UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: vaga %s falhou visualmente: %s"), *SeatCharacterId, *Message);
	return false;
}

void AAoaSelectCharHeroActor::ClearVisuals()
{
	for (UActorComponent* Comp : DynamicComponents)
	{
		if (!IsValid(Comp)) { continue; }
		if (USkeletalMeshComponent* Skel = Cast<USkeletalMeshComponent>(Comp))
		{
			Skel->SetLeaderPoseComponent(nullptr);
			Skel->SetSkeletalMeshAsset(nullptr);
		}
		if (UStaticMeshComponent* Stat = Cast<UStaticMeshComponent>(Comp)) { Stat->SetStaticMesh(nullptr); }
		Comp->DestroyComponent();
	}
	DynamicComponents.Reset();
	ModularPieces.Reset();
	ModularPoseDriver = nullptr;
	ModularIdleAnim = nullptr;
	ModularSetId.Empty();
	ModularIdleName.Empty();
	ModularFallbackReason.Empty();
	ModularPoseMode.Empty();
	bModularActive = false;
	bModularOpenHelm = false;
	LobbyMatteMids.Reset();
	LobbyMatteApplied = 0;
	LobbyMatteKept = 0;
	LobbyMatteKeptList.Empty();
	BodyMesh = nullptr;
	BasePieces.Reset();
	EquipPieces.Reset();
	RightHandVisual = nullptr;
	LeftHandVisual = nullptr;
	WingVisual = nullptr;
	StaticWingVisual = nullptr;
	NormalWingAnim = nullptr;
	NeutralIdle = nullptr;
	ClassTorso = nullptr;
	DragonWingsVisual = nullptr;
	DragonArmorVisuals.Reset();
	DragonMaster = nullptr;
	DragonAnim = nullptr;
	DragonIdleAnim = nullptr;
	DragonWalkAnim = nullptr;
	DragonRunAnim = nullptr;
	DragonAttackAnim = nullptr;
	DragonCurrentSequence = nullptr;
	DragonWingAnims.Reset();
	SeatVisualError.Empty();
	CurrentClipName.Empty();
	CurrentPhase = FName(TEXT("None"));
	bDragonArmorEquipped = false;
	SecondaryAt = ShowcaseEndAt = WingSwitchAt = -1.0;
	WingSwitchTo = -1;
	ActiveWingClip.Empty();
	bSeatVisualReady = false;
	bShowcaseNeutral = false;
}

USkeletalMeshComponent* AAoaSelectCharHeroActor::NewSkeletal(const TCHAR* BaseName, USceneComponent* Parent, const FString& MeshPath)
{
	UAoaSelectCharAssetCache* Cache = GetCache();
	USkeletalMesh* Mesh = Cache ? Cache->GetSkeletalMesh(MeshPath) : nullptr;
	if (!Mesh) { return nullptr; }
	const FName UniqueName = MakeUniqueObjectName(this, USkeletalMeshComponent::StaticClass(), FName(BaseName));
	USkeletalMeshComponent* Comp = NewObject<USkeletalMeshComponent>(this, UniqueName);
	if (!Comp) { return nullptr; }
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetCanEverAffectNavigation(false);
	Comp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Comp->bEnableUpdateRateOptimizations = false;
	Comp->RegisterComponent();
	if (Parent) { Comp->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform); }
	Comp->SetSkeletalMeshAsset(Mesh);
	Comp->SetRelativeLocation(FVector::ZeroVector);
	Comp->SetRelativeRotation(FRotator::ZeroRotator);
	Comp->SetRelativeScale3D(FVector(1.f));
	DynamicComponents.Add(Comp);
	return Comp;
}

UStaticMeshComponent* AAoaSelectCharHeroActor::NewStatic(const TCHAR* BaseName, USceneComponent* Parent, const FString& MeshPath, const TCHAR* SocketName)
{
	UAoaSelectCharAssetCache* Cache = GetCache();
	UStaticMesh* Mesh = Cache ? Cache->GetStaticMesh(MeshPath) : nullptr;
	if (!Mesh) { return nullptr; }
	const FName UniqueName = MakeUniqueObjectName(this, UStaticMeshComponent::StaticClass(), FName(BaseName));
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, UniqueName);
	if (!Comp) { return nullptr; }
	Comp->SetMobility(EComponentMobility::Movable);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetGenerateOverlapEvents(false);
	Comp->SetCanEverAffectNavigation(false);
	Comp->RegisterComponent();
	if (Parent) { Comp->AttachToComponent(Parent, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName); }
	Comp->SetStaticMesh(Mesh);
	Comp->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	Comp->SetRelativeScale3D(FVector(1.f));
	DynamicComponents.Add(Comp);
	return Comp;
}

UAnimSequence* AAoaSelectCharHeroActor::HeroAnim(const FString& AssetName) const
{
	UAoaSelectCharAssetCache* Cache = GetCache();
	return Cache ? Cache->GetAnim(UAoaSelectCharAssetCache::HeroAsset(AssetName)) : nullptr;
}

bool AAoaSelectCharHeroActor::ApplySeatVisual(const FAetherSeat& Seat)
{
	ClearVisuals();
	SeatCharacterId = Seat.CharacterId;
	if (SeatCharacterId.IsEmpty()) { return Fail(TEXT("vaga vazia nao deve criar ator")); }
	UWorld* W = GetWorld();
	UGameInstance* GI = W ? W->GetGameInstance() : nullptr;
	UAoaSelectCharAssetCache* Cache = GI ? GI->GetSubsystem<UAoaSelectCharAssetCache>() : nullptr;
	UAoaSelectCharFlowSubsystem* Flow = GI ? GI->GetSubsystem<UAoaSelectCharFlowSubsystem>() : nullptr;
	if (!Cache || !Flow) { return Fail(TEXT("subsistemas de selecao indisponiveis")); }
	if (!Cache->IsReady()) { return Fail(TEXT("cache de aparencia ainda carregando")); }
	FAoaSelectCharPreviewData Data;
	if (!Flow->GetPreviewDataById(SeatCharacterId, Data)) { return Fail(FString::Printf(TEXT("dados visuais ausentes para %s"), *SeatCharacterId)); }
	// SC-01G: validate raw server class/tier before building any mesh (never show a hero of another family).
	if (!AoaModularBody::IsValidClassIndex(Data.Class))
	{
		return Fail(FString::Printf(TEXT("classe bruta invalida (%d) na vaga %s; nenhum corpo sera exibido"), Data.Class, *SeatCharacterId));
	}
	if (AoaModularBody::IsModularVisualEnabled())
	{
		int32 DebugPromotions = 0; FString Why;
		if (!AoaModularBody::Resolve(Data.Class, Data.ClassTier, &DebugPromotions, &Why))
		{
			return Fail(FString::Printf(TEXT("classe/evolucao sem aparencia ativa (%s) na vaga %s"), *Why, *SeatCharacterId));
		}
	}
	Profile = AoaSelectCharRules::ResolvePresentationProfile(Data);
	if (Profile.bResolutionError) { return Fail(Profile.ResolutionError); }

	// ---- Body (PlayerHero) + base set 01 pieces (uncovered body segments stay visible)
	BodyMesh = NewSkeletal(TEXT("AoaPreviewBody"), SceneRoot, UAoaSelectCharAssetCache::HeroAsset(TEXT("PlayerHero_BaseArmor")));
	if (!BodyMesh) { return Fail(TEXT("malha PlayerHero_BaseArmor ausente no cache")); }
	BodyMesh->SetRelativeLocation(MeshBaseLocation);
	BodyMesh->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
	BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	BodyMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	NeutralIdle = AoaVisualCatalog::Action(AoaVisualCatalog::NeutralIdleIndex(Data.Class), BodyMesh);
	bool bUseTorso = false;
	if (auto* Torso = AoaVisualCatalog::Part(Data.Class, TEXT("Armor"), BodyMesh))
	{
		auto* Follower = NewSkeletal(TEXT("AoaPreviewTorso"), BodyMesh, UAoaSelectCharAssetCache::HeroAsset(TEXT("PlayerHero_BaseArmor")));
		if (Follower)
		{
			ClassTorso = Follower;
			Follower->EmptyOverrideMaterials();
			Follower->SetSkeletalMeshAsset(Torso);
			Follower->SetLeaderPoseComponent(BodyMesh, true);
			Follower->SetVisibility(!Profile.bHasArmor && !Profile.bDragonArmor);
			bUseTorso = true;
		}
	}
	BodyMesh->SetVisibility(!bUseTorso && !Profile.bHasArmor && !Profile.bDragonArmor, false);

	static const TCHAR* BaseNames[4] = { TEXT("PlayerHero_BaseHelm"), TEXT("PlayerHero_BaseGlove"), TEXT("PlayerHero_BasePant"), TEXT("PlayerHero_BaseBoot") };
	static const TCHAR* BaseCompNames[4] = { TEXT("AoaPreviewBaseHelm"), TEXT("AoaPreviewBaseGlove"), TEXT("AoaPreviewBasePant"), TEXT("AoaPreviewBaseBoot") };
	const bool bBaseVisible[4] = {
		!(Profile.bHasHelm || Profile.bDragonHelm), !(Profile.bHasGloves || Profile.bDragonGloves),
		!(Profile.bHasPants || Profile.bDragonPants), !(Profile.bHasBoots || Profile.bDragonBoots) };
	BasePieces.SetNum(4);
	for (int32 I = 0; I < 4; ++I)
	{
		USkeletalMeshComponent* Comp = NewSkeletal(BaseCompNames[I], BodyMesh, UAoaSelectCharAssetCache::HeroAsset(BaseNames[I]));
		if (!Comp) { ClearVisuals(); return Fail(FString::Printf(TEXT("malha base %s ausente no cache"), BaseNames[I])); }
		const TCHAR* Parts[] = { TEXT("Helm"), TEXT("Glove"), TEXT("Pant"), TEXT("Boot") };
		if (auto* Piece = AoaVisualCatalog::Part(Data.Class, Parts[I], BodyMesh))
		{
			Comp->EmptyOverrideMaterials();
			Comp->SetSkeletalMeshAsset(Piece);
		}
		Comp->SetLeaderPoseComponent(BodyMesh);
		Comp->SetVisibility(bBaseVisible[I], true);
		BasePieces[I] = Comp;
	}
	// ---- Equipped set 102 pieces (normal armor, leader-posed to the body)
	static const TCHAR* EquipNames[5] = { TEXT("PlayerHero_EquipHelm"), TEXT("PlayerHero_EquipArmor"), TEXT("PlayerHero_EquipGlove"), TEXT("PlayerHero_EquipPant"), TEXT("PlayerHero_EquipBoot") };
	static const TCHAR* EquipCompNames[5] = { TEXT("AoaPreviewEquipHelm"), TEXT("AoaPreviewEquipArmor"), TEXT("AoaPreviewEquipGlove"), TEXT("AoaPreviewEquipPant"), TEXT("AoaPreviewEquipBoot") };
	const bool bEquipVisible[5] = {
		Profile.bHasHelm && !Profile.bDragonHelm, Profile.bHasArmor && !Profile.bDragonArmor,
		Profile.bHasGloves && !Profile.bDragonGloves, Profile.bHasPants && !Profile.bDragonPants,
		Profile.bHasBoots && !Profile.bDragonBoots };
	EquipPieces.SetNum(5);
	for (int32 I = 0; I < 5; ++I)
	{
		if (!bEquipVisible[I]) { EquipPieces[I] = nullptr; continue; }
		USkeletalMeshComponent* Comp = NewSkeletal(EquipCompNames[I], BodyMesh, UAoaSelectCharAssetCache::HeroAsset(EquipNames[I]));
		if (!Comp) { ClearVisuals(); return Fail(FString::Printf(TEXT("malha de equipamento %s ausente no cache"), EquipNames[I])); }
		Comp->SetLeaderPoseComponent(BodyMesh);
		Comp->SetVisibility(true, true);
		EquipPieces[I] = Comp;
	}

	// ---- Weapons and shield on the real hand sockets of the PlayerHero skeleton
	// (Xulek PlayerObject: knife_gdf = right hand, hand_bofdgne01 = left hand).
	if (Profile.RightItem.bPresent)
	{
		if (!Profile.RightItem.MeshPath.IsEmpty())
		{
			RightHandVisual = NewStatic(TEXT("AoaPreviewRightHand"), BodyMesh, Profile.RightItem.MeshPath, TEXT("knife_gdf"));
			if (!RightHandVisual) { ClearVisuals(); return Fail(FString::Printf(TEXT("malha de mao direita ausente: %s"), *Profile.RightItem.MeshPath)); }
		}
	}
	if (Profile.LeftItem.bPresent)
	{
		if (!Profile.LeftItem.MeshPath.IsEmpty())
		{
			LeftHandVisual = NewStatic(TEXT("AoaPreviewLeftHand"), BodyMesh, Profile.LeftItem.MeshPath, TEXT("hand_bofdgne01"));
			if (!LeftHandVisual) { ClearVisuals(); return Fail(FString::Printf(TEXT("malha de mao esquerda ausente: %s"), *Profile.LeftItem.MeshPath)); }
		}
	}

	if (Profile.bHasWings && !Profile.bDragonWings)
	{
		const auto Mounted = AoaVisualCatalog::AttachWings(this, BodyMesh, FName(*Profile.WingsDefinitionId));
		WingVisual = Mounted.Rig;
		StaticWingVisual = Mounted.Static;
		NormalWingAnim = Mounted.Idle;
		if (Mounted.Rig) { DynamicComponents.Add(Mounted.Rig); }
		if (Mounted.Static) { DynamicComponents.Add(Mounted.Static); }
		if (Mounted.Idle) { ActiveWingClip = Mounted.Idle->GetName(); }
	}
	if (Profile.bDragonWings)
	{
		DragonWingsVisual = NewSkeletal(TEXT("AoaPreviewDragonWings"), SceneRoot, UAoaSelectCharAssetCache::DragonWingAsset(TEXT("SK_Asas_Dragon")));
		if (!DragonWingsVisual) { ClearVisuals(); return Fail(TEXT("malha SK_Asas_Dragon ausente no cache")); }
		DragonWingsVisual->SetRelativeLocation(DragonWingsLocation);
		DragonWingsVisual->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		DragonWingsVisual->SetRelativeScale3D(FVector(DragonArmorScale));
		DragonWingsVisual->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		static const TCHAR* WingNames[8] = { TEXT("AN_Asas_Abrir"), TEXT("AN_Asas_Impulso"), TEXT("AN_Asas_Planar"), TEXT("AN_Asas_Pouso"), TEXT("AN_Asas_Recolher"), TEXT("AN_Asas_Repouso"), TEXT("AN_Asas_Vigilia"), TEXT("AN_Asas_Voo") };
		DragonWingAnims.SetNum(8);
		for (int32 I = 0; I < 8; ++I)
		{
			DragonWingAnims[I] = Cache->GetAnim(UAoaSelectCharAssetCache::DragonWingAsset(WingNames[I]));
			if (!DragonWingAnims[I]) { ClearVisuals(); return Fail(FString::Printf(TEXT("animacao de asa ausente: %s"), WingNames[I])); }
		}
	}

	// ---- Dragon modular armor (SK_Dragon_Skeleton). Only the approved AN_Vigilia Idle comes from the
	// package; walking/running use the original Age of Aether clips retargeted for SK_Dragon_Skeleton.
	if (Profile.bHasAnyDragonArmor)
	{
		static const TCHAR* DragonMeshNames[5] = { TEXT("SK_Dragon_Helm"), TEXT("SK_Dragon_Armor"), TEXT("SK_Dragon_Gloves"), TEXT("SK_Dragon_Pants"), TEXT("SK_Dragon_Boots") };
		static const TCHAR* DragonCompNames[5] = { TEXT("AoaPreviewDragonHelm"), TEXT("AoaPreviewDragonArmor"), TEXT("AoaPreviewDragonGloves"), TEXT("AoaPreviewDragonPants"), TEXT("AoaPreviewDragonBoots") };
		const bool bPiece[5] = { Profile.bDragonHelm, Profile.bDragonArmor, Profile.bDragonGloves, Profile.bDragonPants, Profile.bDragonBoots };
		DragonArmorVisuals.SetNum(5);
		int32 MasterIdx = -1;
		for (int32 I = 0; I < 5; ++I)
		{
			if (!bPiece[I]) { DragonArmorVisuals[I] = nullptr; continue; }
			if (MasterIdx < 0 || I == 1) { MasterIdx = I; }
			USkeletalMeshComponent* Comp = NewSkeletal(DragonCompNames[I], SceneRoot, UAoaSelectCharAssetCache::DragonArmorAsset(DragonMeshNames[I]));
			if (!Comp) { ClearVisuals(); return Fail(FString::Printf(TEXT("malha de armadura Dragon ausente: %s"), DragonMeshNames[I])); }
			Comp->SetRelativeLocation(MeshBaseLocation);
			Comp->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
			Comp->SetRelativeScale3D(FVector(DragonArmorScale));
			Comp->SetVisibility(true, true);
			Comp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			DragonArmorVisuals[I] = Comp;
		}
		DragonMaster = DragonArmorVisuals.IsValidIndex(MasterIdx) ? DragonArmorVisuals[MasterIdx].Get() : nullptr;
		if (!DragonMaster) { ClearVisuals(); return Fail(TEXT("peca mestre Dragon ausente")); }
		DragonMaster->SetLeaderPoseComponent(nullptr);
		DragonMaster->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		DragonMaster->SetAnimInstanceClass(UAoaDragonBlendAnimInstance::StaticClass());
		DragonAnim = Cast<UAoaDragonBlendAnimInstance>(DragonMaster->GetAnimInstance());
		if (!DragonAnim) { DragonMaster->InitAnim(true); DragonAnim = Cast<UAoaDragonBlendAnimInstance>(DragonMaster->GetAnimInstance()); }
		if (!DragonAnim) { ClearVisuals(); return Fail(TEXT("instancia de animacao da armadura Dragon indisponivel")); }
		for (int32 I = 0; I < 5; ++I)
		{
			USkeletalMeshComponent* Comp = DragonArmorVisuals[I];
			if (!Comp || Comp == DragonMaster) { continue; }
			Comp->SetLeaderPoseComponent(DragonMaster);
		}
		DragonIdleAnim = Cache->GetAnim(UAoaSelectCharAssetCache::DragonArmorAsset(TEXT("AN_Vigilia")));
		DragonWalkAnim = Cache->GetAnim(UAoaSelectCharAssetCache::DragonRetargetAsset(TEXT("AN_Dragon_WalkOriginal")));
		DragonRunAnim = Cache->GetAnim(UAoaSelectCharAssetCache::DragonRetargetAsset(TEXT("AN_Dragon_RunOriginal")));
		DragonAttackAnim = Cache->GetAnim(UAoaSelectCharAssetCache::DragonRetargetAsset(TEXT("AN_Dragon_Attack1Original")));
		if (!DragonIdleAnim || !DragonWalkAnim || !DragonRunAnim)
		{
			ClearVisuals(); return Fail(TEXT("clipes da armadura Dragon (Idle/Walk/Run) ausentes no cache"));
		}
		bDragonArmorEquipped = true;
	}

	// SC-01G: modular body from the shared catalog (same resolver as the world). If modular assets are
	// missing, the already-built legacy body stays visible for this seat only and the reason is logged.
	if (AoaModularBody::IsModularVisualEnabled())
	{
		ApplyModularBody(Data);
	}

	// SC-01F (Edicao fosca): matte variant only on this lobby representation (component overrides).
	// World character assets/materials are never modified.
	ApplyLobbyMattePresentation();

	// Initial state: reveal Idle (or the approved Dragon Vigilia) with wings resting.
	SetPreviewPhase(FName(TEXT("Idle")));
	bSeatVisualReady = true;
	SeatVisualError.Empty();
	return true;
}

void AAoaSelectCharHeroActor::ClearModularVisuals()
{
	for (TObjectPtr<UPoseableMeshComponent>& P : ModularPieces)
	{
		if (IsValid(P)) { DynamicComponents.Remove(P); P->DestroyComponent(); }
	}
	if (IsValid(ModularPoseDriver)) { DynamicComponents.Remove(ModularPoseDriver); ModularPoseDriver->DestroyComponent(); }
	ModularPoseDriver = nullptr;
	ModularPieces.Reset();
	ModularIdleAnim = nullptr;
	ModularSetId.Empty();
	ModularIdleName.Empty();
	ModularFallbackReason.Empty();
	ModularPoseMode.Empty();
	bModularActive = false;
	bModularOpenHelm = false;
}

void AAoaSelectCharHeroActor::AttachModularAccessories()
{
	if (!bModularActive || ModularPieces.Num() != AoaModularBody::RegionCount || !BodyMesh) { return; }
	// All ModularPH_02 pieces share PlayerHero_Skeleton with BodyMesh: keep the original PlayerHero bones
	// (knife_gdf right hand, hand_bofdgne01 left hand, Bone05 wings) on the hidden leader, avoiding any
	// second city transform or incompatible hierarchy.
	if (RightHandVisual)
	{
		RightHandVisual->AttachToComponent(BodyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("knife_gdf")));
		RightHandVisual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	if (LeftHandVisual)
	{
		LeftHandVisual->AttachToComponent(BodyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("hand_bofdgne01")));
		LeftHandVisual->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	}
	auto MountWings = [this](USceneComponent* Wing)
	{
		if (!Wing) { return; }
		Wing->AttachToComponent(BodyMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, FName(TEXT("Bone05")));
		Wing->SetRelativeLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	};
	MountWings(WingVisual);
	MountWings(StaticWingVisual);
}

void AAoaSelectCharHeroActor::SuppressModularHair()
{
	static const TCHAR* HairBones[] = { TEXT("Bip01-Ponytail1"), TEXT("Bip01-Ponytail11"), TEXT("bip01-ponytail1"), TEXT("bip01-ponytail11"), TEXT("hair_01"), TEXT("hair_02"), TEXT("hair_03"), TEXT("hair_04") };
	for (UPoseableMeshComponent* P : ModularPieces)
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

void AAoaSelectCharHeroActor::UpdateModularBodyPose()
{
	if (!bModularActive || ModularPieces.Num() != AoaModularBody::RegionCount || !BodyMesh) { return; }
	// Single PlayerHero pose evaluation: BodyMesh (hidden leader) plays the modular Idle or the real
	// Showcase/Salute/Depart clip; all five ModularPH_02 pieces copy its pose directly (same skeleton/bones).
	const bool bModularIdleClip = ModularIdleAnim != nullptr && CurrentClipName.Equals(ModularIdleAnim->GetName(), ESearchCase::IgnoreCase);
	ModularPoseMode = bModularIdleClip ? TEXT("modularIdle") : TEXT("bodyPoseCopy");
	for (int32 R = 0; R < ModularPieces.Num(); ++R) { if (ModularPieces[R]) { ModularPieces[R]->SetRelativeLocation(MeshBaseLocation); } }
	for (UPoseableMeshComponent* P : ModularPieces) { if (P) { P->CopyPoseFromSkeletalComponent(BodyMesh); } }
	if (bModularOpenHelm) { SuppressModularHair(); }
}

bool AAoaSelectCharHeroActor::ApplyModularBody(const FAoaSelectCharPreviewData& Data)
{
	ClearModularVisuals();
	const FAoaModularBodyEntry* Entry = AoaModularBody::Resolve(Data.Class, Data.ClassTier);
	if (!Entry) { ModularFallbackReason = TEXT("sem entrada no catalogo"); return false; }
	UAoaSelectCharAssetCache* Cache = GetCache();
	USkeleton* NativeSkeleton = (BodyMesh && BodyMesh->GetSkeletalMeshAsset()) ? BodyMesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	USkeletalMesh* Meshes[AoaModularBody::RegionCount] = { nullptr, nullptr, nullptr, nullptr, nullptr };
	bool bMissing = NativeSkeleton == nullptr || AoaModularBody::IsResourceSimulatedMissing(Entry->SetId);
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
	{
		Meshes[R] = Cache ? Cache->GetSkeletalMesh(Entry->RegionPaths[R]) : nullptr;
		if (!Meshes[R]) { Meshes[R] = LoadObject<USkeletalMesh>(nullptr, *Entry->RegionPaths[R], nullptr, LOAD_NoWarn); }
		if (!Meshes[R] || Meshes[R]->GetSkeleton() != NativeSkeleton) { bMissing = true; Meshes[R] = nullptr; ModularFallbackReason += Entry->RegionPaths[R] + TEXT(" "); }
	}
	UAnimSequence* Idle = Cache ? Cache->GetAnim(Entry->IdlePath) : nullptr;
	if (!Idle) { Idle = LoadObject<UAnimSequence>(nullptr, *Entry->IdlePath, nullptr, LOAD_NoWarn); }
	if (Idle && (!AoaModularBody::IsIdleAllowedFor(Data.Class, Data.ClassTier, Idle->GetName()) || Idle->GetSkeleton() != NativeSkeleton)) { Idle = nullptr; }
	if (!Idle) { bMissing = true; ModularFallbackReason += Entry->IdlePath + TEXT(" "); }
	if (bMissing)
	{
		UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: corpo modular %s indisponivel na vaga %s (%s); mantendo base legada apenas nesta vaga."), *Entry->SetId, *SeatCharacterId, *ModularFallbackReason);
		return false;
	}
	// Single PlayerHero pose evaluation: BodyMesh (hidden leader) plays the modular Idle or native clips;
	// the five poseable regional followers copy its pose directly (same PlayerHero_Skeleton).
	ModularPoseDriver = nullptr;
	static const TCHAR* CompNames[AoaModularBody::RegionCount] = { TEXT("AoaModularHelm"), TEXT("AoaModularArmor"), TEXT("AoaModularGloves"), TEXT("AoaModularPants"), TEXT("AoaModularBoots") };
	ModularPieces.SetNum(AoaModularBody::RegionCount);
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
	{
		const FName UniqueName = MakeUniqueObjectName(this, UPoseableMeshComponent::StaticClass(), FName(CompNames[R]));
		UPoseableMeshComponent* Comp = NewObject<UPoseableMeshComponent>(this, UniqueName);
		if (!Comp) { ClearModularVisuals(); ModularFallbackReason = TEXT("falha ao criar componente modular"); return false; }
		Comp->SetMobility(EComponentMobility::Movable);
		Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Comp->SetGenerateOverlapEvents(false);
		Comp->SetCanEverAffectNavigation(false);
		Comp->RegisterComponent();
		Comp->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepRelativeTransform);
		Comp->SetRelativeLocation(MeshBaseLocation);
		Comp->SetRelativeRotation(FRotator(0.f, -90.f, 0.f));
		Comp->SetRelativeScale3D(FVector(1.f));
		Comp->SetSkinnedAssetAndUpdate(Meshes[R], true);
		Comp->SetCastShadow(true);
		DynamicComponents.Add(Comp);
		ModularPieces[R] = Comp;
	}
	ModularIdleAnim = Idle;
	ModularSetId = Entry->SetId;
	ModularIdleName = Entry->IdleClipName;
	bModularActive = true;
	// Open-face helmet runtime variant: keep modular face/head, suppress only hair strands.
	bModularOpenHelm = AoaModularBody::IsOpenHelmItemName(Profile.HelmDefinitionId, FString());
	// Legacy body is never drawn under the 5 modular pieces; it stays ticking as the animation source (Showcase/Depart/Armed).
	if (BodyMesh) { BodyMesh->SetVisibility(false, false); }
	if (ClassTorso) { ClassTorso->SetVisibility(false, false); }
	for (USkeletalMeshComponent* C : BasePieces) { if (C) { C->SetVisibility(false, false); } }
	// Per-region: equipped compatible item appearance hides ONLY the base piece of that region.
	for (int32 R = 0; R < AoaModularBody::RegionCount; ++R)
	{
		const bool bEquipVis = EquipPieces.IsValidIndex(R) && EquipPieces[R] && EquipPieces[R]->IsVisible() && EquipPieces[R]->GetSkeletalMeshAsset() != nullptr;
		const bool bDragonVis = DragonArmorVisuals.IsValidIndex(R) && DragonArmorVisuals[R] && DragonArmorVisuals[R]->IsVisible() && DragonArmorVisuals[R]->GetSkeletalMeshAsset() != nullptr;
		const bool bOpenHelmRegion = (R == AoaModularBody::Helm && bModularOpenHelm);
		ModularPieces[R]->SetVisibility(!((bEquipVis || bDragonVis) && !bOpenHelmRegion), false);
	}
	AttachModularAccessories();
	UpdateModularBodyPose();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: corpo modular lobby id=%s set=%s idle=%s class=%d tier=%d pecas=5 openHelm=%d skeleton=PlayerHero_Skeleton"), *SeatCharacterId, *ModularSetId, *ModularIdleName, Data.Class, Data.ClassTier, bModularOpenHelm ? 1 : 0);
	return true;
}

FString AAoaSelectCharHeroActor::GetModularSummary() const
{
	static const TCHAR* Regions[AoaModularBody::RegionCount] = { TEXT("Helm"), TEXT("Armor"), TEXT("Gloves"), TEXT("Pants"), TEXT("Boots") };
	auto ParentInfo = [](const UActorComponent* Comp) -> FString
	{
		if (!Comp) { return TEXT("-"); }
		const USceneComponent* Scene = Cast<USceneComponent>(Comp);
		if (!Scene || !Scene->GetAttachParent()) { return TEXT("none"); }
		return Scene->GetAttachParent()->GetName() + TEXT(":") + Scene->GetAttachSocketName().ToString();
	};
	UActorComponent* WingComp = nullptr;
	if (IsValid(WingVisual)) { WingComp = WingVisual.Get(); }
	else if (IsValid(StaticWingVisual)) { WingComp = StaticWingVisual.Get(); }
	const bool bIdleNow = bModularActive && ModularIdleAnim && CurrentClipName.Equals(ModularIdleAnim->GetName(), ESearchCase::IgnoreCase);
	FString Out = FString::Printf(TEXT("modular=%d set=%s idle=%s pose=%s openHelm=%d right=%s left=%s wings=%s fallback=%s"),
		bModularActive ? 1 : 0, ModularSetId.IsEmpty() ? TEXT("-") : *ModularSetId, ModularIdleName.IsEmpty() ? TEXT("-") : *ModularIdleName,
		bIdleNow ? TEXT("modularIdle") : (ModularPoseMode.IsEmpty() ? TEXT("-") : *ModularPoseMode), bModularOpenHelm ? 1 : 0,
		*ParentInfo(RightHandVisual), *ParentInfo(LeftHandVisual), *ParentInfo(WingComp),
		ModularFallbackReason.IsEmpty() ? TEXT("-") : *ModularFallbackReason);
	for (int32 R = 0; R < ModularPieces.Num(); ++R)
	{
		UPoseableMeshComponent* P = ModularPieces[R];
		Out += FString::Printf(TEXT(" %s=%s%s"), Regions[R], (P && P->GetSkinnedAsset()) ? *P->GetSkinnedAsset()->GetName() : TEXT("-"), (P && P->IsVisible()) ? TEXT("+") : TEXT("-"));
	}
	return Out;
}

void AAoaSelectCharHeroActor::ApplyLobbyMattePresentation()
{
	LobbyMatteMids.Reset();
	LobbyMatteApplied = 0;
	LobbyMatteKept = 0;
	LobbyMatteKeptList.Empty();
	for (UActorComponent* Comp : DynamicComponents)
	{
		UMeshComponent* MeshComp = Cast<UMeshComponent>(Comp);
		if (!MeshComp) { continue; }
		const int32 Num = MeshComp->GetNumMaterials();
		for (int32 I = 0; I < Num; ++I)
		{
			UMaterialInterface* Src = MeshComp->GetMaterial(I);
			if (!Src) { continue; }
			TArray<FString> Notes;
			if (UMaterialInstanceDynamic* MID = AAstrariumStage::CreateLobbyMatteInstance(this, Src, true, &Notes))
			{
				MeshComp->SetMaterial(I, MID);
				LobbyMatteMids.Add(MID);
				++LobbyMatteApplied;
			}
			else
			{
				++LobbyMatteKept;
				const FString Note = Notes.Num() > 0 ? Notes[0] : Src->GetName();
				if (!LobbyMatteKeptList.Contains(Note)) { LobbyMatteKeptList += Note + TEXT(" "); }
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: lobby matte id=%s aplicadas=%d mantidas=%d Metal=0 Aspereza=1 Especular=0 | %s"), *SeatCharacterId, LobbyMatteApplied, LobbyMatteKept, *GetMatteSummary());
}

FString AAoaSelectCharHeroActor::GetMatteSummary() const
{
	int32 Total = 0, Ok = 0, Dev = 0;
	float MinM = 1e9f, MaxM = -1e9f, MinA = 1e9f, MaxA = -1e9f, MinS = 1e9f, MaxS = -1e9f;
	for (UMaterialInstanceDynamic* MID : LobbyMatteMids)
	{
		if (!IsValid(MID)) { continue; }
		++Total;
		const float M = MID->K2_GetScalarParameterValue(FName(TEXT("Metal")));
		const float A = MID->K2_GetScalarParameterValue(FName(TEXT("Aspereza")));
		const float S = MID->K2_GetScalarParameterValue(FName(TEXT("Especular")));
		MinM = FMath::Min(MinM, M); MaxM = FMath::Max(MaxM, M);
		MinA = FMath::Min(MinA, A); MaxA = FMath::Max(MaxA, A);
		MinS = FMath::Min(MinS, S); MaxS = FMath::Max(MaxS, S);
		if (FMath::IsNearlyEqual(M, 0.f, 1e-3f) && FMath::IsNearlyEqual(A, 1.f, 1e-3f) && FMath::IsNearlyEqual(S, 0.f, 1e-3f)) { ++Ok; } else { ++Dev; }
	}
	if (Total == 0)
	{
		return FString::Printf(TEXT("matte_instances=0 matte_ok=0 matte_desvios=0 mantidas=%d"), LobbyMatteKept);
	}
	return FString::Printf(TEXT("matte_instances=%d matte_ok=%d matte_desvios=%d mantidas=%d metal=[%.3f,%.3f] aspereza=[%.3f,%.3f] especular=[%.3f,%.3f]"),
		Total, Ok, Dev, LobbyMatteKept, MinM, MaxM, MinA, MaxA, MinS, MaxS);
}

void AAoaSelectCharHeroActor::PlayDragonClip(UAnimSequence* Clip, bool bLoop)
{
	if (!DragonAnim || !Clip) { return; }
	if (DragonCurrentSequence == Clip && bLoop) { return; }
	DragonCurrentSequence = Clip;
	DragonAnim->PlayDragonSequence(Clip, bLoop, 0.18f, !bLoop);
}

void AAoaSelectCharHeroActor::PlayBodyClip(const FString& AssetName, bool bLoop)
{
	UAnimSequence* Clip = HeroAnim(AssetName);
	const bool bArmed = Profile.RightItem.bPresent || Profile.LeftItem.bPresent || Profile.LeftItem.bShield;
	// Unarmed rest in the lobby uses the ModularPH_02 Idle on the shared PlayerHero_Skeleton; armed/Showcase/
	// Depart/Return keep the game's native clips. Dragon partial/full avoids a second concurrent Idle.
	const bool bUseModularIdle = bModularActive && ModularIdleAnim && AssetName == Profile.IdleClip && !bArmed && !bDragonArmorEquipped;
	if (bUseModularIdle) { Clip = ModularIdleAnim; }
	else if (NeutralIdle && AssetName == Profile.IdleClip && !bArmed) { Clip = NeutralIdle; }
	if (!Clip) { return; }
	if (BodyMesh)
	{
		BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		BodyMesh->PlayAnimation(Clip, bLoop);
		BodyMesh->SetPlayRate(1.0f);
	}
	CurrentClipName = Clip->GetName();
	if (bDragonArmorEquipped)
	{
		// Dragon armor: only the approved AN_Vigilia Idle and the original Age of Aether locomotion
		// retargeted to SK_Dragon_Skeleton are used. Presentation/emotion clips are never fabricated.
		if (AssetName == Profile.IdleClip) { PlayDragonClip(DragonIdleAnim, true); }
		else if (AssetName == TEXT("PlayerHero_Act01") || AssetName == TEXT("PlayerHero_Act015")) { PlayDragonClip(DragonWalkAnim, true); }
		else if (AssetName == TEXT("PlayerHero_Act06") || AssetName == TEXT("PlayerHero_Act13") || AssetName == TEXT("PlayerHero_Act034") || AssetName == TEXT("PlayerHero_Act025") || AssetName == TEXT("PlayerHero_Act027")) { PlayDragonClip(DragonRunAnim, true); }
		else { PlayDragonClip(DragonIdleAnim, true); }
	}
}

void AAoaSelectCharHeroActor::PlayNormalWingIdle()
{
	if (WingVisual)
	{
		if (UAnimSequence* WingAnim = NormalWingAnim)
		{
			WingVisual->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			WingVisual->PlayAnimation(WingAnim, true);
			WingVisual->SetPlayRate(1.0f);
			ActiveWingClip = WingAnim->GetName();
		}
	}
}

void AAoaSelectCharHeroActor::PlayWingClip(int32 Index, bool bLoop)
{
	if (!DragonWingsVisual || !DragonWingAnims.IsValidIndex(Index) || !DragonWingAnims[Index]) { return; }
	DragonWingsVisual->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	DragonWingsVisual->PlayAnimation(DragonWingAnims[Index], bLoop);
	DragonWingsVisual->SetPlayRate(1.0f);
	ActiveWingClip = DragonWingAnims[Index]->GetName();
}

void AAoaSelectCharHeroActor::SetPreviewPhase(FName Phase)
{
	if (!bSeatVisualReady && Phase != FName(TEXT("Idle"))) { return; }
	CurrentPhase = Phase;
	const double Now = NowSeconds();
	SecondaryAt = ShowcaseEndAt = WingSwitchAt = -1.0;
	WingSwitchTo = -1;
	bShowcaseNeutral = false;

	if (Phase == FName(TEXT("Showcase")))
	{
		const bool bNeutral = bDragonArmorEquipped || Profile.ShowcaseClip.IsEmpty() || Profile.ShowcaseClip == Profile.IdleClip;
		bShowcaseNeutral = bNeutral;
		PlayBodyClip(bNeutral ? Profile.IdleClip : Profile.ShowcaseClip, bNeutral);
		if (bNeutral) { CurrentPhase = FName(TEXT("Idle")); }
		if (!bNeutral)
		{
			const double PrimaryLen = ClipDuration(HeroAnim(Profile.ShowcaseClip));
			if (!Profile.ShowcaseSecondaryClip.IsEmpty())
			{
				SecondaryAt = Now + PrimaryLen;
				ShowcaseEndAt = Now + PrimaryLen + ClipDuration(HeroAnim(Profile.ShowcaseSecondaryClip));
			}
			else
			{
				ShowcaseEndAt = Now + PrimaryLen;
			}
		}
		if (DragonWingsVisual && DragonWingAnims.IsValidIndex(0) && DragonWingAnims[0])
		{
			PlayWingClip(0, false); // Abrir em sincronia com o gesto
			WingSwitchAt = Now + ClipDuration(DragonWingAnims[0]);
			WingSwitchTo = 2; // Planar (abertas) apos a abertura
		}
		else if (WingVisual) { PlayNormalWingIdle(); }
		return;
	}
	if (Phase == FName(TEXT("Depart")))
	{
		const bool bFly = Profile.bCanFly;
		PlayBodyClip(bFly ? Profile.DepartFlyClip : Profile.DepartGroundClip, true);
		if (DragonWingsVisual && bFly && DragonWingAnims.IsValidIndex(1) && DragonWingAnims[1])
		{
			PlayWingClip(1, false); // Impulso -> Voo
			WingSwitchAt = Now + ClipDuration(DragonWingAnims[1]);
			WingSwitchTo = 7;
		}
		else if (DragonWingsVisual) { PlayWingClip(6, true); } // Vigilia durante a partida a pe
		else if (WingVisual && !bFly) { PlayNormalWingIdle(); }
		return;
	}
	if (Phase == FName(TEXT("Return")))
	{
		PlayBodyClip(Profile.IdleClip, true);
		if (DragonWingsVisual && DragonWingAnims.IsValidIndex(4) && DragonWingAnims[4])
		{
			PlayWingClip(4, false); // Recolher -> Vigilia
			WingSwitchAt = Now + ClipDuration(DragonWingAnims[4]);
			WingSwitchTo = 6;
		}
		else if (WingVisual) { PlayNormalWingIdle(); }
		return;
	}
	// Idle (and any safe default)
	CurrentPhase = Phase;
	PlayBodyClip(Profile.IdleClip, true);
	if (DragonWingsVisual) { PlayWingClip(6, true); } // Vigilia (asas recolhidas/repouso)
	else if (WingVisual) { PlayNormalWingIdle(); }
}

bool AAoaSelectCharHeroActor::PresentEquipmentSlot(int32 SlotIndex)
{
	if (!bSeatVisualReady) { return false; }
	SlotIndex = FMath::Clamp(SlotIndex, 0, 7);
	PresentedSlot = SlotIndex;
	const double Now = NowSeconds();
	SecondaryAt = ShowcaseEndAt = WingSwitchAt = -1.0; WingSwitchTo = -1;
	// Slots: 0 Helm,1 Armor,2 Gloves,3 Pants,4 Boots,5 Weapon,6 Shield,7 Wings.
	if (SlotIndex == 7 && Profile.bHasWings)
	{
		if (DragonWingsVisual)
		{
			SetPreviewPhase(FName(TEXT("Showcase"))); // Abrir -> Planar
			LastPresentation = FString::Printf(TEXT("slot=7 wings dragon clip=%s"), *CurrentClipName);
			return true;
		}
		if (WingVisual && HeroAnim(Profile.IdleClip))
		{
			PlayNormalWingIdle();
			if (UAnimSequence* Clip = HeroAnim(Profile.ShowcaseClip))
			{
				PlayBodyClip(Profile.ShowcaseClip, false);
				bShowcaseNeutral = false;
				ShowcaseEndAt = Now + ClipDuration(Clip);
			}
			LastPresentation = FString::Printf(TEXT("slot=7 wings normal clip=%s"), *CurrentClipName);
			return true;
		}
		return false;
	}
	if (bDragonArmorEquipped)
	{
		SetPreviewPhase(FName(TEXT("Idle")));
		LastPresentation = FString::Printf(TEXT("slot=%d dragon clip=%s"), SlotIndex, *CurrentClipName);
		return true;
	}
	// Prefer presentation clip for weapons/shield; armor pieces play a neutral salute/gesture.
	if (SlotIndex == 5 || SlotIndex == 6)
	{
		SetPreviewPhase(FName(TEXT("Showcase")));
		LastPresentation = FString::Printf(TEXT("slot=%d weapon clip=%s"), SlotIndex, *CurrentClipName);
		return true;
	}
	const FString ClipName = TEXT("PlayerHero_Act218");
	if (UAnimSequence* Clip = HeroAnim(ClipName))
	{
		PlayBodyClip(ClipName, false);
		bShowcaseNeutral = false;
		ShowcaseEndAt = Now + ClipDuration(Clip);
		CurrentClipName = ClipName;
		LastPresentation = FString::Printf(TEXT("slot=%d armor clip=%s"), SlotIndex, *CurrentClipName);
		return true;
	}
	SetPreviewPhase(FName(TEXT("Showcase")));
	LastPresentation = FString::Printf(TEXT("slot=%d fallback clip=%s"), SlotIndex, *CurrentClipName);
	return true;
}

bool AAoaSelectCharHeroActor::Salute()
{
	if (!bSeatVisualReady) { return false; }
	const double Now = NowSeconds();
	SecondaryAt = ShowcaseEndAt = WingSwitchAt = -1.0; WingSwitchTo = -1;
	PresentedSlot = -1;
	if (bDragonArmorEquipped)
	{
		SetPreviewPhase(FName(TEXT("Idle")));
		LastPresentation = FString::Printf(TEXT("saudacao dragon idle clip=%s"), *CurrentClipName);
		return true;
	}
	const FString ClipName = TEXT("PlayerHero_Act218");
	if (UAnimSequence* Clip = HeroAnim(ClipName))
	{
		PlayBodyClip(ClipName, false);
		bShowcaseNeutral = false;
		ShowcaseEndAt = Now + ClipDuration(Clip);
		CurrentClipName = ClipName;
		LastPresentation = FString::Printf(TEXT("saudacao clip=%s"), *CurrentClipName);
		return true;
	}
	SetPreviewPhase(FName(TEXT("Showcase")));
	LastPresentation = FString::Printf(TEXT("saudacao fallback clip=%s"), *CurrentClipName);
	return true;
}

void AAoaSelectCharHeroActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bSeatVisualReady) { return; }
	const double Now = NowSeconds();
	if (SecondaryAt >= 0.0 && Now >= SecondaryAt)
	{
		SecondaryAt = -1.0;
		if (bDragonArmorEquipped) { PlayDragonClip(DragonIdleAnim, true); }
		else if (UAnimSequence* Clip = HeroAnim(Profile.ShowcaseSecondaryClip))
		{
			if (BodyMesh)
			{
				BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				BodyMesh->PlayAnimation(Clip, false);
				BodyMesh->SetPlayRate(1.0f);
			}
			CurrentClipName = Profile.ShowcaseSecondaryClip;
		}
	}
	if (ShowcaseEndAt >= 0.0 && Now >= ShowcaseEndAt && !bShowcaseNeutral)
	{
		ShowcaseEndAt = -1.0;
		CurrentPhase = FName(TEXT("Idle"));
		PlayBodyClip(Profile.IdleClip, true);
	}
	if (WingSwitchAt >= 0.0 && Now >= WingSwitchAt && WingSwitchTo >= 0)
	{
		const int32 To = WingSwitchTo;
		WingSwitchAt = -1.0; WingSwitchTo = -1;
		PlayWingClip(To, true);
	}
	UpdateModularBodyPose();
}

bool AAoaSelectCharHeroActor::IsBodyVisible() const
{
	return (BodyMesh && BodyMesh->IsVisible()) || (ClassTorso && ClassTorso->IsVisible());
}

int32 AAoaSelectCharHeroActor::GetVisibleHandItemCount() const
{
	int32 Count = 0;
	if (RightHandVisual && RightHandVisual->IsVisible() && RightHandVisual->GetStaticMesh()) { ++Count; }
	if (LeftHandVisual && LeftHandVisual->IsVisible() && LeftHandVisual->GetStaticMesh()) { ++Count; }
	return Count;
}

bool AAoaSelectCharHeroActor::HasVisibleNormalWings() const
{
	return (WingVisual && WingVisual->IsVisible() && WingVisual->GetSkeletalMeshAsset()) ||
		(StaticWingVisual && StaticWingVisual->IsVisible() && StaticWingVisual->GetStaticMesh());
}

bool AAoaSelectCharHeroActor::HasVisibleDragonWings() const
{
	return DragonWingsVisual && DragonWingsVisual->IsVisible() && DragonWingsVisual->GetSkeletalMeshAsset() != nullptr;
}

FString AAoaSelectCharHeroActor::GetDragonArmorSummary() const
{
	FString Out = FString::Printf(TEXT("dragon=%d master=%s anim=%s clip=%s"), bDragonArmorEquipped ? 1 : 0,
		DragonMaster && DragonMaster->GetSkeletalMeshAsset() ? *DragonMaster->GetSkeletalMeshAsset()->GetName() : TEXT("none"),
		DragonAnim ? *DragonAnim->GetCurrentClipName() : TEXT("none"), *CurrentClipName);
	static const TCHAR* N[5] = { TEXT("helm"), TEXT("armor"), TEXT("gloves"), TEXT("pants"), TEXT("boots") };
	for (int32 I = 0; I < 5; ++I)
	{
		USkeletalMeshComponent* C = DragonArmorVisuals.IsValidIndex(I) ? DragonArmorVisuals[I].Get() : nullptr;
		Out += FString::Printf(TEXT(" %s=%s"), N[I], C && C->IsVisible() && C->GetSkeletalMeshAsset() ? *C->GetSkeletalMeshAsset()->GetName() : TEXT("-"));
	}
	return Out;
}

FString AAoaSelectCharHeroActor::GetWingSummary() const
{
	FString Normal = TEXT("-");
	if (WingVisual && WingVisual->GetSkeletalMeshAsset()) { Normal = FString::Printf(TEXT("%s@%s"), *WingVisual->GetSkeletalMeshAsset()->GetName(), *WingVisual->GetAttachSocketName().ToString()); }
	FString Dragon = TEXT("-");
	if (DragonWingsVisual && DragonWingsVisual->GetSkeletalMeshAsset()) { Dragon = FString::Printf(TEXT("%s clip=%s"), *DragonWingsVisual->GetSkeletalMeshAsset()->GetName(), *ActiveWingClip); }
	return FString::Printf(TEXT("normal=%s dragon=%s activeClip=%s"), *Normal, *Dragon, *ActiveWingClip);
}

FString AAoaSelectCharHeroActor::GetVisualSummary() const
{
	FString BaseVis, EquipVis;
	for (int32 I = 0; I < BasePieces.Num(); ++I) { BaseVis += FString::Printf(TEXT("%s%d"), I ? TEXT(",") : TEXT(""), BasePieces[I] && BasePieces[I]->IsVisible() ? 1 : 0); }
	for (int32 I = 0; I < EquipPieces.Num(); ++I) { EquipVis += FString::Printf(TEXT("%s%d"), I ? TEXT(",") : TEXT(""), EquipPieces[I] && EquipPieces[I]->IsVisible() ? 1 : 0); }
	return FString::Printf(TEXT("id=%s ready=%d phase=%s clip=%s body=%d base=[%s] equip=[%s] hands=%d right=%s left=%s dragonWings=%d normalWings=%d | %s | %s"),
		*SeatCharacterId, bSeatVisualReady ? 1 : 0, *CurrentPhase.ToString(), *CurrentClipName, IsBodyVisible() ? 1 : 0, *BaseVis, *EquipVis, GetVisibleHandItemCount(),
		Profile.RightItem.bPresent ? *Profile.RightItem.DefinitionId : TEXT("-"), Profile.LeftItem.bPresent ? *Profile.LeftItem.DefinitionId : TEXT("-"),
		HasVisibleDragonWings() ? 1 : 0, HasVisibleNormalWings() ? 1 : 0, *Profile.Summary(), *GetDragonArmorSummary())
		+ FString::Printf(TEXT(" | presentedSlot=%d last=%s | %s kept=[%s] | %s"), PresentedSlot, *LastPresentation, *GetMatteSummary(), *LobbyMatteKeptList.TrimEnd(), *GetModularSummary());
}
