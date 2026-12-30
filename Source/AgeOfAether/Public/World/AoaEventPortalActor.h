#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Events/AoaEventInstanceLibrary.h"
#include "AoaEventPortalActor.generated.h"

class AAoaCharacter;
class UStaticMeshComponent;
class USphereComponent;
class UPointLightComponent;

/**
 * P-UE-46 (CP-049): portal/NPC de evento no Mundo Aberto.
 * Cada portal representa uma das 7 familias/templates (TemplateId = DS/BC/CC/Kalima/IT/DG/IG),
 * lista as instancias da familia e viaja para o mapa-template via OpenLevel com ?Instance=<id>.
 */
UCLASS()
class AGEOFAETHER_API AAoaEventPortalActor : public AActor
{
	GENERATED_BODY()

public:
	AAoaEventPortalActor();

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	FName GetTemplateId() const { return TemplateId; }

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	FString GetPortalTitle() const;

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	TArray<FAoaEventInstanceDef> GetFamilyInstances() const;

	/** Configura o portal para a familia informada (DS/BC/CC/Kalima/IT/DG/IG) e atualiza titulo/cor. */
	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	void ConfigureFromTemplate(FName InTemplateId);

	/** Valida se o jogador pode viajar para a instancia por este portal (familia + nivel minimo). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	bool CanTravel(AAoaCharacter* Player, FName InstanceId, FString& OutError) const;

	/** Abre o mapa-template da instancia via OpenLevel (?Instance=<id>). */
	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	bool TravelToInstance(AAoaCharacter* Player, FName InstanceId, FString& OutError);

	/** Regras puras (testaveis sem mundo): existencia, nivel minimo e familia do portal. */
	static bool ValidateTravel(int32 PlayerLevel, FName InstanceId, FString& OutError);
	static bool ValidateFamilyAccess(FName InTemplateId, FName InstanceId, int32 PlayerLevel, FString& OutError);
	static FString BuildTravelOptions(FName InstanceId);

	/** Viagem direta (usada pela UI quando aberta por tecla sem portal ou por portal de outra familia). */
	static bool TravelStatic(UObject* WorldContext, AAoaCharacter* Player, FName InstanceId, FString& OutError);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AoA|Events")
	FName TemplateId = TEXT("DS");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "AoA|Events")
	FString PortalTitle;

protected:
	UPROPERTY(VisibleAnywhere, Category = "AoA|Events")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category = "AoA|Events")
	TObjectPtr<UStaticMeshComponent> PortalMesh;

	/** Proxy de clique (Visibility QueryOnly) para abrir a selecao de instancias com o clique esquerdo. */
	UPROPERTY(VisibleAnywhere, Category = "AoA|Events")
	TObjectPtr<USphereComponent> ClickProxy;

	UPROPERTY(VisibleAnywhere, Category = "AoA|Events")
	TObjectPtr<UPointLightComponent> PortalLight;
};
