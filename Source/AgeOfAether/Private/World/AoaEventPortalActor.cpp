#include "World/AoaEventPortalActor.h"
#include "Character/AoaCharacter.h"
#include "Social/AoaSocialComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "UObject/ConstructorHelpers.h"

AAoaEventPortalActor::AAoaEventPortalActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	PortalMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PortalMesh"));
	PortalMesh->SetupAttachment(Root);
	PortalMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PortalMesh->SetRelativeScale3D(FVector(1.6f, 1.6f, 1.6f));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PortalArt(TEXT("/Game/AgeOfAether/World/Arena/Objects/Object01.Object01"));
	if (PortalArt.Succeeded()) { PortalMesh->SetStaticMesh(PortalArt.Object); }

	ClickProxy = CreateDefaultSubobject<USphereComponent>(TEXT("ClickProxy"));
	ClickProxy->SetupAttachment(Root);
	ClickProxy->InitSphereRadius(220.f);
	ClickProxy->SetRelativeLocation(FVector(0.f, 0.f, 120.f));
	ClickProxy->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	ClickProxy->SetCollisionResponseToAllChannels(ECR_Ignore);
	ClickProxy->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	PortalLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("PortalLight"));
	PortalLight->SetupAttachment(Root);
	PortalLight->SetRelativeLocation(FVector(0.f, 0.f, 260.f));
	PortalLight->SetIntensity(9000.f);
	PortalLight->SetAttenuationRadius(1800.f);
	PortalLight->SetLightColor(FLinearColor(0.95f, 0.35f, 0.25f));
	PortalLight->SetCastShadows(false);
}

FString AAoaEventPortalActor::GetPortalTitle() const
{
	if (!PortalTitle.IsEmpty()) { return PortalTitle; }
	const FAoaEventTemplateDef* Tpl = UAoaEventInstanceLibrary::FindTemplate(TemplateId);
	return Tpl ? FString::Printf(TEXT("Portal %s"), *Tpl->DisplayName) : FString(TEXT("Portal de Evento"));
}

TArray<FAoaEventInstanceDef> AAoaEventPortalActor::GetFamilyInstances() const
{
	TArray<FAoaEventInstanceDef> Out;
	for (const FAoaEventInstanceDef& D : UAoaEventInstanceLibrary::GetInstances())
	{
		if (D.TemplateId == TemplateId) { Out.Add(D); }
	}
	return Out;
}

void AAoaEventPortalActor::ConfigureFromTemplate(FName InTemplateId)
{
	const FAoaEventTemplateDef* Tpl = UAoaEventInstanceLibrary::FindTemplate(InTemplateId);
	if (!Tpl)
	{
		InTemplateId = TEXT("DS");
		Tpl = UAoaEventInstanceLibrary::FindTemplate(InTemplateId);
	}
	TemplateId = InTemplateId;
	PortalTitle = Tpl ? FString::Printf(TEXT("Portal %s"), *Tpl->DisplayName) : FString(TEXT("Portal de Evento"));
	if (PortalLight)
	{
		FLinearColor Tint(0.95f, 0.35f, 0.25f);
		switch (Tpl ? Tpl->Family : EAoaEventFamily::DevilSquare)
		{
		case EAoaEventFamily::DevilSquare: Tint = FLinearColor(0.95f, 0.25f, 0.20f); break;
		case EAoaEventFamily::BloodCastle: Tint = FLinearColor(0.90f, 0.18f, 0.35f); break;
		case EAoaEventFamily::ChaosCastle: Tint = FLinearColor(0.55f, 0.25f, 0.90f); break;
		case EAoaEventFamily::Kalima: Tint = FLinearColor(0.25f, 0.60f, 0.95f); break;
		case EAoaEventFamily::IllusionTemple: Tint = FLinearColor(0.95f, 0.75f, 0.30f); break;
		case EAoaEventFamily::DoubleGoer: Tint = FLinearColor(0.45f, 0.85f, 0.90f); break;
		case EAoaEventFamily::ImperialGuardian: Tint = FLinearColor(0.85f, 0.55f, 0.20f); break;
		default: break;
		}
		PortalLight->SetLightColor(Tint);
	}
}

bool AAoaEventPortalActor::ValidateTravel(int32 PlayerLevel, FName InstanceId, FString& OutError)
{
	OutError.Empty();
	const FAoaEventInstanceDef* Inst = UAoaEventInstanceLibrary::FindInstance(InstanceId);
	if (!Inst)
	{
		OutError = FString::Printf(TEXT("Instancia de evento desconhecida: %s"), *InstanceId.ToString());
		return false;
	}
	if (PlayerLevel < Inst->MinLevel)
	{
		OutError = FString::Printf(TEXT("%s requer nivel %d (recomendado %d-%d)"), *Inst->DisplayName, Inst->MinLevel, Inst->MinLevel, Inst->MaxLevel);
		return false;
	}
	return true;
}

bool AAoaEventPortalActor::ValidateFamilyAccess(FName InTemplateId, FName InstanceId, int32 PlayerLevel, FString& OutError)
{
	OutError.Empty();
	const FAoaEventInstanceDef* Inst = UAoaEventInstanceLibrary::FindInstance(InstanceId);
	if (!Inst)
	{
		OutError = FString::Printf(TEXT("Instancia de evento desconhecida: %s"), *InstanceId.ToString());
		return false;
	}
	if (Inst->TemplateId != InTemplateId)
	{
		OutError = FString::Printf(TEXT("%s pertence a familia %s, nao ao portal %s"), *Inst->DisplayName, *Inst->TemplateId.ToString(), *InTemplateId.ToString());
		return false;
	}
	return ValidateTravel(PlayerLevel, InstanceId, OutError);
}

FString AAoaEventPortalActor::BuildTravelOptions(FName InstanceId)
{
	return FString::Printf(TEXT("?Instance=%s"), *InstanceId.ToString());
}

bool AAoaEventPortalActor::CanTravel(AAoaCharacter* Player, FName InstanceId, FString& OutError) const
{
	if (!Player)
	{
		OutError = TEXT("personagem ausente");
		return false;
	}
	return ValidateFamilyAccess(TemplateId, InstanceId, Player->GetCharacterLevel(), OutError);
}

bool AAoaEventPortalActor::TravelStatic(UObject* WorldContext, AAoaCharacter* Player, FName InstanceId, FString& OutError)
{
	if (!Player)
	{
		OutError = TEXT("personagem ausente");
		return false;
	}
	if (!ValidateTravel(Player->GetCharacterLevel(), InstanceId, OutError)) { return false; }
	const FAoaEventInstanceDef* Inst = UAoaEventInstanceLibrary::FindInstance(InstanceId);
	if (!Inst || Inst->MapPath.IsEmpty())
	{
		OutError = TEXT("mapa-template da instancia indisponivel");
		return false;
	}
	UObject* Ctx = WorldContext ? WorldContext : static_cast<UObject*>(Player);
	const FString Options = BuildTravelOptions(InstanceId);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[EventPortal]: viajando para %s (%s) mapa=%s options=%s"), *Inst->DisplayName, *InstanceId.ToString(), *Inst->MapPath, *Options);
	UGameplayStatics::OpenLevel(Ctx, FName(*Inst->MapPath), true, Options);
	return true;
}

bool AAoaEventPortalActor::TravelToInstance(AAoaCharacter* Player, FName InstanceId, FString& OutError)
{
	if (!CanTravel(Player, InstanceId, OutError)) { return false; }
	if (Player && Player->GetSocial())
	{
		Player->GetSocial()->SystemMessage(FString::Printf(TEXT("Portal %s: entrando em %s..."), *GetPortalTitle(), *InstanceId.ToString()));
	}
	return TravelStatic(this, Player, InstanceId, OutError);
}
