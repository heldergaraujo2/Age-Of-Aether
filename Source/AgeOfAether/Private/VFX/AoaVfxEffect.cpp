#include "VFX/AoaVfxEffect.h"
#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"

AAoaVfxEffect::AAoaVfxEffect()
{
	PrimaryActorTick.bCanEverTick = true;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	MeshComp = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("MeshComp"));
	MeshComp->SetupAttachment(Root);
	MeshComp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
	MeshComp->SetRelativeLocation(FVector(0.f, 0.f, 0.f));

	FlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("FlashLight"));
	FlashLight->SetupAttachment(Root);
	FlashLight->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	FlashLight->SetIntensity(0.f);
	FlashLight->SetAttenuationRadius(420.f);
	FlashLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.18f));
	FlashLight->SetCastShadows(false);
}

void AAoaVfxEffect::InitEffect(USkeletalMesh* InMesh, UAnimSequence* InAnim, float DurationSeconds, float InScale)
{
	ActiveAnim = InAnim;
	if (MeshComp)
	{
		if (InMesh) { MeshComp->SetSkeletalMeshAsset(InMesh); }
		MeshComp->SetRelativeScale3D(FVector(InScale));
		if (InAnim)
		{
			MeshComp->SetAnimationMode(EAnimationMode::AnimationSingleNode);
			MeshComp->PlayAnimation(InAnim, false);
			MeshComp->SetPlayRate(1.0f);
		}
	}
	const float ClipLen = InAnim ? (static_cast<float>(InAnim->GetPlayLength()) / FMath::Max(0.01f, InAnim->RateScale)) : 0.6f;
	const float UseDuration = DurationSeconds > 0.f ? DurationSeconds : FMath::Max(0.35f, ClipLen);
	EndTimeSeconds = (GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0) + UseDuration;
	if (FlashLight)
	{
		BaseLightIntensity = 2600.f;
		FlashLight->SetIntensity(BaseLightIntensity);
	}
	bActive = true;
}

void AAoaVfxEffect::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bActive) { return; }
	const double Now = GetWorld() ? static_cast<double>(GetWorld()->GetTimeSeconds()) : 0.0;
	const double Remaining = EndTimeSeconds - Now;
	if (FlashLight)
	{
		FlashLight->SetIntensity(FMath::Max(0.f, BaseLightIntensity * static_cast<float>(FMath::Clamp(Remaining / 0.5, 0.0, 1.0))));
	}
	if (Remaining <= 0.0)
	{
		bActive = false;
		Destroy();
	}
}

FString AAoaVfxEffect::GetEffectName() const
{
	return ActiveAnim ? ActiveAnim->GetName() : FString(TEXT("(none)"));
}
