#include "World/AoaArenaPortalActor.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "UObject/ConstructorHelpers.h"

AAoaArenaPortalActor::AAoaArenaPortalActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	ClickProxy = CreateDefaultSubobject<USphereComponent>(TEXT("ClickProxy"));
	ClickProxy->SetupAttachment(Root);
	ClickProxy->InitSphereRadius(95.f);
	ClickProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ClickProxy->SetCollisionResponseToAllChannels(ECR_Ignore);
	ClickProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	MarkerMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MarkerMesh"));
	MarkerMesh->SetupAttachment(Root);
	MarkerMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (SphereMesh.Succeeded()) { MarkerMesh->SetStaticMesh(SphereMesh.Object); }
	MarkerMesh->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.9f));

	MarkerLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MarkerLight"));
	MarkerLight->SetupAttachment(Root);
	MarkerLight->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	MarkerLight->SetIntensity(4000.f);
	MarkerLight->SetAttenuationRadius(650.f);
	MarkerLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.12f));
}

void AAoaArenaPortalActor::ConfigurePortal(const FString& InEventFile, const FString& InTitle)
{
	EventFile = InEventFile;
	Title = InTitle;
	bObjective = false;
	if (MarkerLight) { MarkerLight->SetLightColor(FLinearColor(1.f, 0.55f, 0.12f)); MarkerLight->SetIntensity(4500.f); }
	if (MarkerMesh) { MarkerMesh->SetRelativeScale3D(FVector(0.55f, 0.55f, 0.9f)); }
}

void AAoaArenaPortalActor::ConfigureObjective(const FString& InEventFile, const FString& InTitle)
{
	EventFile = InEventFile;
	Title = InTitle;
	bObjective = true;
	if (MarkerLight) { MarkerLight->SetLightColor(FLinearColor(0.2f, 1.f, 0.35f)); MarkerLight->SetIntensity(5500.f); }
	if (MarkerMesh) { MarkerMesh->SetRelativeScale3D(FVector(0.45f, 0.45f, 0.75f)); }
}
