#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AoaArenaPortalActor.generated.h"

class UStaticMeshComponent;
class USphereComponent;
class UPointLightComponent;

/** Portal de arena de evento (clicavel) ou marcador de objetivo (interacao apos abates). */
UCLASS()
class AAoaArenaPortalActor : public AActor
{
	GENERATED_BODY()

public:
	AAoaArenaPortalActor();

	void ConfigurePortal(const FString& InEventFile, const FString& InTitle);
	void ConfigureObjective(const FString& InEventFile, const FString& InTitle);

	UFUNCTION(BlueprintCallable, Category = "Events|Arena") FString GetArenaEventFile() const { return EventFile; }
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") FString GetArenaTitle() const { return Title; }
	UFUNCTION(BlueprintCallable, Category = "Events|Arena") bool IsObjectiveMarker() const { return bObjective; }

	UPROPERTY(BlueprintReadOnly, Category = "Events|Arena") FString EventFile;
	UPROPERTY(BlueprintReadOnly, Category = "Events|Arena") FString Title;
	UPROPERTY(BlueprintReadOnly, Category = "Events|Arena") bool bObjective = false;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Events|Arena") TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere, Category = "Events|Arena") TObjectPtr<UStaticMeshComponent> MarkerMesh;
	UPROPERTY(VisibleAnywhere, Category = "Events|Arena") TObjectPtr<USphereComponent> ClickProxy;
	UPROPERTY(VisibleAnywhere, Category = "Events|Arena") TObjectPtr<UPointLightComponent> MarkerLight;
};
