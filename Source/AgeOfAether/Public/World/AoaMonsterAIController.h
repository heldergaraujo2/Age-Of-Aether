#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "AoaMonsterAIController.generated.h"

class AAoaEnemyActor;

/**
 * AIController generico dos monstros (U09): possui o AAoaEnemyActor (APawn com UFloatingPawnMovement)
 * e executa requisicoes de movimento pelo NavMesh (MoveToLocation) com suporte a fallback do ator
 * quando nao ha caminho/navmesh (ex.: testes em mundo transitorio ou falha de navegacao).
 */
UCLASS()
class AAoaMonsterAIController : public AAIController
{
	GENERATED_BODY()

public:
	AAoaMonsterAIController();

	virtual void OnPossess(APawn* InPawn) override;

	/** Projeta os pes do monstro no NavMesh (tolerante a diferenca de altura entre colisao visual e NavMesh). */
	virtual FVector GetNavAgentLocation() const override;

	UFUNCTION(BlueprintCallable, Category = "AI")
	AAoaEnemyActor* GetControlledEnemy() const;

	/** Solicita movimento ate Destination via NavMesh (MoveToLocation). Retorna true se o path foi aceito. */
	UFUNCTION(BlueprintCallable, Category = "AI")
	bool RequestMoveTo(const FVector& Destination, float AcceptanceRadius = 60.f);

	UFUNCTION(BlueprintCallable, Category = "AI")
	void StopAIMove();

	UFUNCTION(BlueprintCallable, Category = "AI")
	bool IsMoveRequestActive() const;

	UFUNCTION(BlueprintCallable, Category = "AI")
	FVector GetLastRequestedDestination() const { return LastRequestedDest; }

	UFUNCTION(BlueprintCallable, Category = "AI")
	bool WasLastRequestSuccessful() const { return bLastRequestOk; }

protected:
	UPROPERTY()
	TObjectPtr<AAoaEnemyActor> ControlledEnemy = nullptr;

	FVector LastRequestedDest = FVector::ZeroVector;
	bool bLastRequestOk = false;
};
