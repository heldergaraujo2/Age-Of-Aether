#include "World/AoaInstancedPropActor.h"
#include "Components/HierarchicalInstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "PhysicsEngine/BodySetup.h"

AAoaInstancedPropActor::AAoaInstancedPropActor()
{
	PrimaryActorTick.bCanEverTick = false;
	Instances = CreateDefaultSubobject<UHierarchicalInstancedStaticMeshComponent>(TEXT("Instances"));
	SetRootComponent(Instances);
	Instances->SetMobility(EComponentMobility::Movable);
	Instances->SetCollisionProfileName(TEXT("BlockAll"));
	Instances->SetGenerateOverlapEvents(false);
	Instances->SetCastShadow(true);
	Instances->SetCanEverAffectNavigation(true);
}

void AAoaInstancedPropActor::InitPropMesh(UStaticMesh* Mesh, bool bCollision, bool bCastShadow)
{
	bPropCollision = bCollision;
	if (!Instances) { return; }
	Instances->SetStaticMesh(Mesh);
	Instances->SetCollisionProfileName(bCollision ? TEXT("BlockAll") : TEXT("NoCollision"));
	Instances->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	Instances->SetCanEverAffectNavigation(bCollision);
	Instances->SetCastShadow(bCastShadow);
	Instances->SetMobility(EComponentMobility::Movable);
	// Colisao complexa (mesma geometria do asset) para estruturas; sem colisao para vegetacao/efeitos.
	if (Mesh && Mesh->GetBodySetup())
	{
		Mesh->GetBodySetup()->CollisionTraceFlag = CTF_UseComplexAsSimple;
	}
}

int32 AAoaInstancedPropActor::AddPropInstance(FVector Location, FRotator Rotation, float Scale)
{
	if (!Instances) { return INDEX_NONE; }
	const FTransform Xf(Rotation, Location, FVector(FMath::Max(0.01f, Scale)));
	return Instances->AddInstance(Xf, true);
}

int32 AAoaInstancedPropActor::GetInstanceCount() const
{
	return Instances ? Instances->GetInstanceCount() : 0;
}
