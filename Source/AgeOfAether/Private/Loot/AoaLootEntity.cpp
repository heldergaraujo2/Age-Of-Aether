#include "Loot/AoaLootEntity.h"
#include "Items/AoaItemTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/Texture2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/BillboardComponent.h"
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
	Glow->SetCastShadows(false);
	Glow->SetIntensity(80.f);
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

	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId);
	if (!Def) { return; }
	const FString& Path = Def->WorldMeshAsset.IsEmpty() ? Def->AppearanceAsset : Def->WorldMeshAsset;
	UObject* Asset = Path.IsEmpty() ? nullptr : StaticLoadObject(UObject::StaticClass(), nullptr, *Path);
	auto Fit = [](USceneComponent* Component, const FBoxSphereBounds& Bounds)
	{
		const float Diameter = FMath::Max(1.f, static_cast<float>(Bounds.BoxExtent.GetMax() * 2.0));
		const float Scale = FMath::Clamp(52.f / Diameter, 0.01f, 50.f);
		const FRotator Facing(0.f, 25.f, 0.f);
		const FVector Offset = Facing.RotateVector(Bounds.Origin * Scale);
		Component->SetRelativeScale3D(FVector(Scale));
		Component->SetRelativeRotation(Facing);
		Component->SetRelativeLocation(FVector(0., 0., 2. + Bounds.BoxExtent.Z * Scale) - Offset);
	};
	bUsingRealItemMesh = false;
	if (UStaticMesh* Mesh = Cast<UStaticMesh>(Asset))
	{
		Visual->SetStaticMesh(Mesh);
		Fit(Visual, Mesh->GetBounds());
		bUsingRealItemMesh = true;
	}
	else if (USkeletalMesh* Skinned = Cast<USkeletalMesh>(Asset))
	{
		auto* Render = NewObject<USkeletalMeshComponent>(this);
		Render->SetupAttachment(Root);
		Render->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Render->SetCanEverAffectNavigation(false);
		Render->SetSkeletalMesh(Skinned);
		Render->SetComponentTickEnabled(false);
		Fit(Render, Skinned->GetBounds());
		Render->RegisterComponent();
		bUsingRealItemMesh = true;
	}
	else if (!Def->IconTexture.IsEmpty())
	{
		if (UTexture2D* Icon = LoadObject<UTexture2D>(nullptr, *Def->IconTexture))
		{
			// Um cartaz com o icone real continua selecionavel mesmo sem o pacote de malhas.
			auto* Card = NewObject<UBillboardComponent>(this);
			Card->SetupAttachment(Root);
			Card->SetSprite(Icon);
			Card->SetRelativeLocation(FVector(0.f, 0.f, 24.f));
			Card->SetRelativeScale3D(FVector(36.f / FMath::Max(1, Icon->GetSizeX())));
			Card->SetHiddenInGame(false);
			Card->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Card->RegisterComponent();
		}
	}
	if (Enhancement.HasExcellent() || Enhancement.UpgradeLevel >= 7)
	{
		Glow->SetLightColor(Enhancement.HasExcellent() ? FLinearColor(0.15f, 1.f, 0.55f) : FLinearColor(1.f, 0.63f, 0.19f));
		Glow->SetIntensity(150.f);
	}
}

FString AAoaLootEntity::GetLootSummary() const
{
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId);
	FString Name = Def ? Def->DisplayName.ToString() : DefinitionId.ToString();
	if (Enhancement.UpgradeLevel > 0) { Name += FString::Printf(TEXT(" +%d"), Enhancement.UpgradeLevel); }
	if (Enhancement.HasExcellent()) { Name += TEXT(" Excellent"); }
	return FString::Printf(TEXT("%s x%d%s"), *Name, Quantity, bDiscarded ? TEXT(" (descartado)") : TEXT(""));
}
