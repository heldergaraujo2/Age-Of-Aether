#include "World/AoaAetherSkeletalPropActor.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"
#include "Engine/World.h"

AAoaAetherSkeletalPropActor::AAoaAetherSkeletalPropActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Mesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->SetCastShadow(true);
	Mesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

void AAoaAetherSkeletalPropActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyAnimation();
}

void AAoaAetherSkeletalPropActor::SetupSkeletalProp(USkeletalMesh* InMesh, UAnimSequence* InAnim, bool bLoop)
{
	LoopAnimation = InAnim;
	bLoopAnimation = bLoop;
	if (Mesh && InMesh)
	{
		Mesh->SetSkeletalMeshAsset(InMesh);
		Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	if (GetWorld() && GetWorld()->HasBegunPlay())
	{
		ApplyAnimation();
	}
}

void AAoaAetherSkeletalPropActor::ApplyAnimation()
{
	if (!Mesh) { return; }
	if (LoopAnimation)
	{
		Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Mesh->PlayAnimation(LoopAnimation, bLoopAnimation);
	}
}
