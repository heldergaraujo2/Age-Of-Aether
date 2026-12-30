#include "Loot/AoaLootEntity.h"
#include "Items/AoaItemTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"

AAoaLootEntity::AAoaLootEntity()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Visual = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Visual"));
	Visual->SetupAttachment(Root);
	Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Visual->SetRelativeLocation(FVector(0.f, 0.f, 28.f));

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	Glow->SetIntensity(180.f);
	Glow->SetAttenuationRadius(180.f);
	Glow->SetLightColor(FLinearColor(0.45f, 0.85f, 1.f));

	// U09.1: proxy de clique para loot (o Visual nao tem colisao). Bloqueia apenas Visibility; nao afeta
	// movimento, navegacao nem a colisao da camera (que ignora AAoaLootEntity no sweep).
	ClickProxy = CreateDefaultSubobject<USphereComponent>(TEXT("ClickProxy"));
	ClickProxy->SetupAttachment(Root);
	ClickProxy->SetRelativeLocation(FVector(0.f, 0.f, 30.f));
	ClickProxy->InitSphereRadius(55.f);
	ClickProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ClickProxy->SetCollisionResponseToAllChannels(ECR_Ignore);
	ClickProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	ClickProxy->SetGenerateOverlapEvents(false);
	ClickProxy->SetCanEverAffectNavigation(false);
}

void AAoaLootEntity::InitLoot(const FGuid& InLootId, FName InDefinitionId, int32 InQuantity, const FGuid& InOwnerId, double InExpireAtSeconds, bool bInDiscarded, double InSpawnTimeSeconds)
{
	LootId = InLootId;
	DefinitionId = InDefinitionId;
	Quantity = InQuantity;
	OwnerId = InOwnerId;
	ExpireAtSeconds = InExpireAtSeconds;
	bDiscarded = bInDiscarded;
	SpawnTimeSeconds = InSpawnTimeSeconds;

	UStaticMesh* Mesh = nullptr;
	if (const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId))
	{
		if (!Def->WorldMeshAsset.IsEmpty())
		{
			Mesh = LoadObject<UStaticMesh>(nullptr, *Def->WorldMeshAsset);
		}
	}
	if (Visual)
	{
		if (Mesh)
		{
			// Consolidacao FASE 5: loot 3D real do acervo; escala normalizada (~55 cm de altura) e
			// base apoiada no chao (z=2) a partir dos bounds reais da malha.
			Visual->SetStaticMesh(Mesh);
			const FBoxSphereBounds B = Mesh->GetBounds();
			const float Height = FMath::Max(1.f, static_cast<float>(B.BoxExtent.Z * 2.0));
			const float Scale = FMath::Clamp(55.f / Height, 0.35f, 1.6f);
			const float BottomZ = static_cast<float>(B.Origin.Z - B.BoxExtent.Z) * Scale;
			Visual->SetRelativeScale3D(FVector(Scale));
			Visual->SetRelativeLocation(FVector(0.f, 0.f, -BottomZ + 2.f));
			Visual->SetRelativeRotation(FRotator(0.f, 25.f, 0.f));
			bUsingRealItemMesh = true;
		}
		else
		{
			// substituto temporario documentado (item sem malha elegivel no lote)
			if (UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")))
			{
				Visual->SetStaticMesh(Cube);
			}
			Visual->SetRelativeScale3D(FVector(0.22f, 0.22f, 0.22f));
			Visual->SetRelativeLocation(FVector(0.f, 0.f, 11.f));
			bUsingRealItemMesh = false;
		}
	}
}

FString AAoaLootEntity::GetLootSummary() const
{
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId);
	const FString Name = Def ? Def->DisplayName.ToString() : DefinitionId.ToString();
	return FString::Printf(TEXT("%s x%d%s"), *Name, Quantity, bDiscarded ? TEXT(" (descartado)") : TEXT(""));
}
