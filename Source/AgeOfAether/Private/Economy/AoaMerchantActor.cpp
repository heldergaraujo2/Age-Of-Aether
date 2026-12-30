#include "Economy/AoaMerchantActor.h"
#include "Economy/AoaMerchantComponent.h"
#include "Character/AoaCharacter.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "Engine/World.h"
#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/SphereComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/CollisionProfile.h"

namespace
{
	struct FAoaNpcVisualDef
	{
		const TCHAR* MeshPath;
		const TCHAR* IdlePath;
		float Yaw;
	};
	const FAoaNpcVisualDef& GetNpcVisualDef(EAoaNpcVisual V)
	{
		static const FAoaNpcVisualDef Breeder = {
			TEXT("/Game/AgeOfAether/Characters/NPC_Breeder/NPC_Breeder.NPC_Breeder"),
			TEXT("/Game/AgeOfAether/Characters/NPC_Breeder/NPC_Breeder_Act00.NPC_Breeder_Act00"), 0.f };
		static const FAoaNpcVisualDef Smith = {
			TEXT("/Game/AgeOfAether/Characters/NPC_Smith/NPC_Smith.NPC_Smith"),
			TEXT("/Game/AgeOfAether/Characters/NPC_Smith/NPC_Smith_Act00.NPC_Smith_Act00"), -90.f };
		static const FAoaNpcVisualDef Elf = {
			TEXT("/Game/AgeOfAether/Characters/NPC_ElfMerchant/NPC_ElfMerchant.NPC_ElfMerchant"),
			TEXT("/Game/AgeOfAether/Characters/NPC_ElfMerchant/NPC_ElfMerchant_Act00.NPC_ElfMerchant_Act00"), -90.f };
		if (V == EAoaNpcVisual::Smith) { return Smith; }
		if (V == EAoaNpcVisual::ElfMerchant) { return Elf; }
		return Breeder;
	}
}

AAoaMerchantActor::AAoaMerchantActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	BodyMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(Root);
	BodyMesh->SetRelativeLocation(FVector::ZeroVector);
	BodyMesh->SetRelativeRotation(FRotator::ZeroRotator);
	BodyMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BodyMesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	BodyMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);

	MarkerLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MarkerLight"));
	MarkerLight->SetupAttachment(Root);
	MarkerLight->SetRelativeLocation(FVector(0.f, 0.f, 190.f));
	MarkerLight->SetIntensity(300.f);
	MarkerLight->SetLightColor(FLinearColor(1.f, 0.72f, 0.35f));
	MarkerLight->SetAttenuationRadius(320.f);

	// U09.1: proxy de clique para NPC (malhas esqueleticas do acervo sem PhysicsAsset nao bloqueiam Visibility).
	ClickProxy = CreateDefaultSubobject<USphereComponent>(TEXT("ClickProxy"));
	ClickProxy->SetupAttachment(Root);
	ClickProxy->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	ClickProxy->InitSphereRadius(55.f);
	ClickProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ClickProxy->SetCollisionResponseToAllChannels(ECR_Ignore);
	ClickProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	ClickProxy->SetGenerateOverlapEvents(false);
	ClickProxy->SetCanEverAffectNavigation(false);

	Merchant = CreateDefaultSubobject<UAoaMerchantComponent>(TEXT("Merchant"));
}

void AAoaMerchantActor::ApplyVisualProfile()
{
	const FAoaNpcVisualDef& Def = GetNpcVisualDef(Visual);
	USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, Def.MeshPath);
	if (BodyMesh && Mesh)
	{
		BodyMesh->SetSkeletalMeshAsset(Mesh);
		const FBoxSphereBounds B = Mesh->GetBounds();
		// Raiz do ator no chao; centraliza XY e apoia os pes em z=0 a partir dos bounds reais.
		BodyMesh->SetRelativeLocation(FVector(-B.Origin.X, -B.Origin.Y, -(B.Origin.Z - B.BoxExtent.Z)));
		BodyMesh->SetRelativeRotation(FRotator(0.f, Def.Yaw, 0.f));
	}
	IdleAnim = LoadObject<UAnimSequence>(nullptr, Def.IdlePath);
}

void AAoaMerchantActor::ApplyStockProfile()
{
	if (!Merchant) { return; }
	if (NpcRole == EAoaNpcRole::Teleporter)
	{
		Merchant->MerchantName = TeleporterName;
		Merchant->Stock.Reset();
		return;
	}
	if (NpcRole == EAoaNpcRole::NpcTalk)
	{
		Merchant->MerchantName = NpcTalkName.IsEmpty() ? FString::Printf(TEXT("NPC %d"), NpcTalkClass) : NpcTalkName;
		Merchant->Stock.Reset();
		return;
	}
	const FString Profile = StockProfile.ToString();
	const bool bDefault = Profile.IsEmpty() || Profile.Equals(TEXT("Default"), ESearchCase::IgnoreCase);
	const bool bSmith = Profile.Equals(TEXT("Smith"), ESearchCase::IgnoreCase) || (bDefault && Visual == EAoaNpcVisual::Smith);
	const bool bGoods = Profile.Equals(TEXT("Goods"), ESearchCase::IgnoreCase) || (bDefault && Visual == EAoaNpcVisual::ElfMerchant);
	const bool bEquipment = Profile.Equals(TEXT("Equipment"), ESearchCase::IgnoreCase);
	const bool bPotion = Profile.Equals(TEXT("Potion"), ESearchCase::IgnoreCase);
	const bool bSpellMentor = Profile.Equals(TEXT("SpellMentor"), ESearchCase::IgnoreCase);
	if (bSmith)
	{
		Merchant->MerchantName = TEXT("Ferreiro Smith");
		Merchant->ConfigureEntry(TEXT("aoa.espada.aco"), 120, 3, 60);
		Merchant->ConfigureEntry(TEXT("aoa.escudo.aco"), 90, 3, 45);
		Merchant->ConfigureEntry(TEXT("aoa.set102.elmo"), 80, 2, 40);
		Merchant->ConfigureEntry(TEXT("aoa.set102.peitoral"), 140, 2, 70);
		Merchant->ConfigureEntry(TEXT("aoa.set102.calca"), 90, 2, 45);
		Merchant->ConfigureEntry(TEXT("aoa.set102.luvas"), 60, 2, 30);
		Merchant->ConfigureEntry(TEXT("aoa.set102.botas"), 60, 2, 30);
		Merchant->ConfigureEntry(TEXT("aoa.set102.asas"), 200, 1, 100);
		// UE-CP-104: armadura modular Dragon (5 pecas) a venda por 1 zen cada
		Merchant->ConfigureEntry(TEXT("aoa.dragon.elmo"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.peitoral"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.calca"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.luvas"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.botas"), 1, 99, 1);
		// UE-CP-119: Asas de Dragao (voo + botao Voar Rapido) a venda por 1 zen
		Merchant->ConfigureEntry(TEXT("aoa.dragon.asas"), 1, 99, 1);
		// compra o loot dos monstros (mesma economia; estoque 0 = nao revende)
		Merchant->ConfigureEntry(TEXT("aoa.reliquia.monstro"), 40, 0, 25);
		Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 8, 0, 4);
	}
	else if (bEquipment)
	{
		// Comerciante de equipamentos (Lorencia/U09.1): armas, escudo, pecas do conjunto 102, asas e compra de loot.
		Merchant->MerchantName = TEXT("Mercador de Equipamentos");
		Merchant->ConfigureEntry(TEXT("aoa.espada.aco"), 120, 2, 60);
		Merchant->ConfigureEntry(TEXT("aoa.escudo.aco"), 90, 3, 45);
		Merchant->ConfigureEntry(TEXT("aoa.set102.elmo"), 80, 2, 40);
		Merchant->ConfigureEntry(TEXT("aoa.set102.peitoral"), 140, 2, 70);
		Merchant->ConfigureEntry(TEXT("aoa.set102.calca"), 90, 2, 45);
		Merchant->ConfigureEntry(TEXT("aoa.set102.luvas"), 60, 2, 30);
		Merchant->ConfigureEntry(TEXT("aoa.set102.botas"), 60, 2, 30);
		Merchant->ConfigureEntry(TEXT("aoa.set102.asas"), 200, 1, 100);
		// UE-CP-104: armadura modular Dragon (5 pecas) a venda por 1 zen cada
		Merchant->ConfigureEntry(TEXT("aoa.dragon.elmo"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.peitoral"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.calca"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.luvas"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.botas"), 1, 99, 1);
		// UE-CP-119: Asas de Dragao (voo + botao Voar Rapido) a venda por 1 zen
		Merchant->ConfigureEntry(TEXT("aoa.dragon.asas"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.reliquia.monstro"), 40, 0, 25);
		Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 8, 0, 4);
	}
	else if (bPotion)
	{
		// Comerciante de pocoes (Lorencia/U09.1): frasco de resina, fragmentos e compra de loot.
		Merchant->MerchantName = TEXT("Boticaria de Lorencia");
		Merchant->ConfigureEntry(TEXT("aoa.frasco.resina"), 15, 20, 7);
		Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 8, 30, 4);
		Merchant->ConfigureEntry(TEXT("aoa.placa.ferro"), 20, 10, 10);
		Merchant->ConfigureEntry(TEXT("aoa.reliquia.monstro"), 40, 0, 25);
	}
	else if (bGoods)
	{
		Merchant->MerchantName = TEXT("Mercadora Elf");
		Merchant->ConfigureEntry(TEXT("aoa.frasco.resina"), 15, 20, 7);
		Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 8, 30, 4);
		Merchant->ConfigureEntry(TEXT("aoa.reliquia.monstro"), 40, 0, 25);
		Merchant->ConfigureEntry(TEXT("aoa.placa.ferro"), 20, 10, 10);
	}
	else if (bSpellMentor)
	{
		// UE-CP-120: Mestre das Magias - 7 Tomos de Magias (1 por classe); ao usar, aprende todas as magias da classe.
		Merchant->MerchantName = SpellMentorName.IsEmpty() ? FString(TEXT("Arquimago Solon")) : SpellMentorName;
		for (int32 TomeClass = 0; TomeClass < 7; ++TomeClass)
		{
			const FName TomeId = FAoaItemRegistry::SpellTomeDefinitionId(TomeClass);
			if (FAoaItemRegistry::Find(TomeId))
			{
				Merchant->ConfigureEntry(TomeId, FMath::Max(0, SpellTomePrice), FMath::Max(0, SpellTomeStock), FMath::Max(0, SpellTomePrice));
			}
		}
	}
	else
	{
		// Perfil de laboratorio (preserva a demo/regressao R03-X/UE-CP-012).
		Merchant->ConfigureEntry(TEXT("aoa.espada.aco"), 120, 2, 60);
		Merchant->ConfigureEntry(TEXT("aoa.escudo.aco"), 90, 2, 45);
		Merchant->ConfigureEntry(TEXT("aoa.frasco.resina"), 15, 10, 7);
		Merchant->ConfigureEntry(TEXT("aoa.frag.ardosia"), 8, 20, 4);
		Merchant->ConfigureEntry(TEXT("aoa.reliquia.monstro"), 40, 0, 25);
		Merchant->ConfigureEntry(TEXT("aoa.set102.elmo"), 80, 2, 40);
		Merchant->ConfigureEntry(TEXT("aoa.set102.peitoral"), 140, 2, 70);
		Merchant->ConfigureEntry(TEXT("aoa.set102.calca"), 90, 2, 45);
		Merchant->ConfigureEntry(TEXT("aoa.set102.luvas"), 60, 2, 30);
		Merchant->ConfigureEntry(TEXT("aoa.set102.botas"), 60, 2, 30);
		Merchant->ConfigureEntry(TEXT("aoa.set102.asas"), 200, 1, 100);
		// UE-CP-104: armadura modular Dragon (5 pecas) a venda por 1 zen cada
		Merchant->ConfigureEntry(TEXT("aoa.dragon.elmo"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.peitoral"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.calca"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.luvas"), 1, 99, 1);
		Merchant->ConfigureEntry(TEXT("aoa.dragon.botas"), 1, 99, 1);
		// UE-CP-119: Asas de Dragao (voo + botao Voar Rapido) a venda por 1 zen
		Merchant->ConfigureEntry(TEXT("aoa.dragon.asas"), 1, 99, 1);
	}
}

void AAoaMerchantActor::ConfigureDefaultStock()
{
	ApplyStockProfile();
}

bool AAoaMerchantActor::ConfigureFromOriginalShop(int32 ShopId)
{
	if (!Merchant || NpcRole == EAoaNpcRole::Teleporter) { return false; }
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { return false; }
	FAoaGameShopRecord Shop;
	if (!GD->FindShop(ShopId, Shop)) { return false; }
	Merchant->Stock.Reset();
	Merchant->MerchantName = Shop.Name;
	int32 Added = 0;
	for (const FAoaGameShopItemRecord& It : Shop.Items)
	{
		const FName DefId = FAoaItemRegistry::OriginalDefinitionId(It.ItemId);
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
		if (!Def) { continue; }
		// preco derivado do nivel/atributos do item original (economia local configuravel)
		const int32 Price = It.Price > 0 ? It.Price : FMath::Max(10, 20 + It.Level * 15 + Def->AttrMods.Attack * 4 + Def->AttrMods.Defense * 4 + Def->AttrMods.MaxHP / 2);
		const int32 SellPrice = It.SellPrice >= 0 ? It.SellPrice : FMath::Max(1, Price / 2);
		FAoaItemEnhancement Options;
		Options.UpgradeLevel = FMath::Clamp(It.Level, 0, 15);
		Options.Skill = It.Skill != 0;
		Options.Luck = It.Luck != 0;
		Options.AddOption = FMath::Clamp(It.Option, 0, 7);
		Options.Excellent = FMath::Clamp(It.Excellent, 0, 63);
		const int32 Available = It.Stock >= 0 ? It.Stock : (It.Level >= 6 ? 1 : 99);
		Merchant->ConfigureStockItem(DefId, Price, Available, SellPrice, Options);
		++Added;
	}
	// UE-CP-104: armadura modular Dragon (5 pecas) a venda por 1 zen no ferreiro de Lorencia (loja original 0 -
	// Hanzo the Blacksmith) e nos mercadores de arma/artesao (lojas originais 8 Zienna e 9 Eo).
	if (Shop.bIncludeDragon && (ShopId == 0 || ShopId == 8 || ShopId == 9))
	{
		static const TCHAR* DragonSaleIds[6] = { TEXT("aoa.dragon.elmo"), TEXT("aoa.dragon.peitoral"), TEXT("aoa.dragon.calca"), TEXT("aoa.dragon.luvas"), TEXT("aoa.dragon.botas"), TEXT("aoa.dragon.asas") };
		for (const TCHAR* DragonId : DragonSaleIds)
		{
			if (FAoaItemRegistry::Find(FName(DragonId))) { Merchant->ConfigureEntry(FName(DragonId), 1, 99, 1); }
		}
	}
	OriginalShopId = ShopId;
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameData]: loja original '%s' (id=%d) carregada no NPC: %d/%d itens"), *Shop.Name, ShopId, Added, Shop.Items.Num());
	return Added > 0;
}

bool AAoaMerchantActor::ConfigureFromOriginalNpcTalk(int32 MonsterIndex)
{
	// UE-CP-099: NPC de dialogo original (Leo 371 / Papai Noel 465 / mordomos Gens 543-544) sem loja
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	FString Name = FString::Printf(TEXT("NPC %d"), MonsterIndex);
	if (GD)
	{
		FAoaGameMonsterRecord Mon;
		if (GD->FindMonster(MonsterIndex, Mon) && !Mon.Name.IsEmpty()) { Name = Mon.Name; }
	}
	NpcRole = EAoaNpcRole::NpcTalk;
	NpcTalkClass = MonsterIndex;
	NpcTalkName = Name;
	OriginalShopId = -1;
	if (Merchant)
	{
		Merchant->Stock.Reset();
		Merchant->MerchantName = Name;
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameData]: NPC NpcTalk original '%s' (classe=%d) configurado sem loja"), *Name, MonsterIndex);
	return true;
}

bool AAoaMerchantActor::ConfigureAsSpellMentor(const FString& InName, int32 TomePrice, int32 TomeStock)
{
	if (!Merchant) { return false; }
	NpcRole = EAoaNpcRole::Merchant;
	OriginalShopId = -1;
	NpcTalkClass = 0;
	NpcTalkName.Empty();
	SpellMentorName = InName.IsEmpty() ? FString(TEXT("Arquimago Solon")) : InName;
	SpellTomePrice = FMath::Max(0, TomePrice);
	SpellTomeStock = FMath::Max(0, TomeStock);
	StockProfile = TEXT("SpellMentor");
	ApplyStockProfile();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[GameData]: NPC Mestre das Magias '%s' configurado com %d tomos (price=%d stock=%d)"),
		*SpellMentorName, Merchant->Stock.Num(), SpellTomePrice, SpellTomeStock);
	return Merchant->Stock.Num() > 0;
}

void AAoaMerchantActor::BeginPlay()
{
	Super::BeginPlay();
	ApplyVisualProfile();
	ApplyStockProfile();
	if (BodyMesh && IdleAnim)
	{
		BodyMesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		BodyMesh->PlayAnimation(IdleAnim, true);
		BodyMesh->SetPlayRate(1.0f);
	}
}

FString AAoaMerchantActor::GetMerchantDisplayName() const
{
	if (NpcRole == EAoaNpcRole::Teleporter && !TeleporterName.IsEmpty()) { return TeleporterName; }
	if (NpcRole == EAoaNpcRole::NpcTalk && !NpcTalkName.IsEmpty()) { return NpcTalkName; }
	return Merchant ? Merchant->MerchantName : FString(TEXT("Comerciante"));
}

bool AAoaMerchantActor::TeleportPlayer(AAoaCharacter* Player)
{
	if (!Player || !IsTeleporter()) { return false; }
	if (UCharacterMovementComponent* Move = Player->GetCharacterMovement())
	{
		Move->StopMovementImmediately();
	}
	Player->SetActorLocation(TeleportDestination, false, nullptr, ETeleportType::TeleportPhysics);
	Player->SetRespawnPoint(TeleportDestination);
	Player->Notify(TeleportMessage, 4.0f);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[IcarusII]: NPC %s teleportou o jogador para (%.0f, %.0f, %.0f)"), *TeleporterName, TeleportDestination.X, TeleportDestination.Y, TeleportDestination.Z);
	return true;
}
