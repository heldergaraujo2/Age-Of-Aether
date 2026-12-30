#include "World/AoaMonsterAIController.h"
#include "Combat/AoaEnemyActor.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "NavigationData.h"

AAoaMonsterAIController::AAoaMonsterAIController()
{
	PrimaryActorTick.bCanEverTick = false;
	bAttachToPawn = false;
}

void AAoaMonsterAIController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	ControlledEnemy = Cast<AAoaEnemyActor>(InPawn);
}

AAoaEnemyActor* AAoaMonsterAIController::GetControlledEnemy() const
{
	if (ControlledEnemy) { return ControlledEnemy.Get(); }
	return Cast<AAoaEnemyActor>(GetPawn());
}

FVector AAoaMonsterAIController::GetNavAgentLocation() const
{
	const APawn* P = GetPawn();
	if (!P) { return Super::GetNavAgentLocation(); }
	const FVector Feet = P->GetNavAgentLocation();
	if (UNavigationSystemV1* NavSys = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld()))
	{
		FNavLocation Projected;
		const FVector Extent(140.f, 140.f, 180.f);
		if (NavSys->ProjectPointToNavigation(Feet, Projected, Extent))
		{
			return Projected.Location;
		}
	}
	return Feet;
}

bool AAoaMonsterAIController::RequestMoveTo(const FVector& Destination, float AcceptanceRadius)
{
	LastRequestedDest = Destination;
	bLastRequestOk = false;
	if (!GetPawn()) { return false; }
	const EPathFollowingRequestResult::Type Res = MoveToLocation(Destination, AcceptanceRadius, false, true, true, true, nullptr, true);
	// Sem NavMesh valido o MoveToLocation pode aceitar a requisicao de forma assincrona sem produzir path:
	// so consideramos sucesso quando ha path valido (ou o alvo ja foi alcancado), permitindo o fallback direto do ator.
	const UPathFollowingComponent* PFC = GetPathFollowingComponent();
	const bool bAtGoal = (Res == EPathFollowingRequestResult::AlreadyAtGoal);
	const bool bHasPath = (Res == EPathFollowingRequestResult::RequestSuccessful) && PFC && PFC->HasValidPath();
	bLastRequestOk = bAtGoal || bHasPath;
	if (Res == EPathFollowingRequestResult::RequestSuccessful && !bHasPath)
	{
		StopMovement();
	}
	return bLastRequestOk;
}

void AAoaMonsterAIController::StopAIMove()
{
	StopMovement();
	bLastRequestOk = false;
}

bool AAoaMonsterAIController::IsMoveRequestActive() const
{
	return GetMoveStatus() == EPathFollowingStatus::Moving;
}
