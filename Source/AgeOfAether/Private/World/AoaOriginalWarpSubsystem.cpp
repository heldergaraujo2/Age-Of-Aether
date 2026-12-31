#include "World/AoaOriginalWarpSubsystem.h"
#include "World/AoaOriginalMapLibrary.h"
#include "Data/AoaGameDataSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Network/AoaGameServerSubsystem.h"
#include "Progression/AoaProgressionComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/World.h"

bool UAoaOriginalWarpSubsystem::BuildEntry(const FAoaGameMoveInfo& Move, FAoaWarpEntryInfo& Out) const
{
	Out = FAoaWarpEntryInfo();
	Out.MoveId = Move.Id;
	Out.Name = Move.Name;
	Out.GateId = Move.Gate;
	Out.MinLevel = Move.MinLevel;
	Out.MaxLevel = Move.MaxLevel;
	Out.RequireMoney = Move.RequireMoney;
	const UWorld* World = GetWorld();
	const UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { Out.Reason = TEXT("gamedata=null"); return false; }
	FAoaGameGateInfo Gate;
	if (!GD->FindGate(Move.Gate, Gate)) { Out.Reason = FString::Printf(TEXT("gate %d nao encontrado"), Move.Gate); return false; }
	Out.TargetMap = Gate.Map;
	Out.TargetX = Gate.Tx;
	Out.TargetY = Gate.Ty;
	FVector Center; FString MapName;
	if (!UAoaOriginalMapLibrary::GetOriginalMapCenter(Gate.Map, Center, MapName))
	{
		Out.bAvailable = false;
		Out.Reason = FString::Printf(TEXT("mapa %d nao existe no mundo Unreal atual"), Gate.Map);
		return false;
	}
	Out.TargetMapName = MapName;
	Out.bAvailable = true;
	Out.Reason = TEXT("ok");
	return true;
}

TArray<FAoaWarpEntryInfo> UAoaOriginalWarpSubsystem::GetWarpEntries() const
{
	TArray<FAoaWarpEntryInfo> Out;
	const UWorld* World = GetWorld();
	const UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!GD) { return Out; }
	for (const FAoaGameMoveInfo& M : GD->GetMoves())
	{
		FAoaWarpEntryInfo E;
		BuildEntry(M, E);
		Out.Add(MoveTemp(E));
	}
	return Out;
}

TArray<FAoaWarpEntryInfo> UAoaOriginalWarpSubsystem::GetAvailableWarps() const
{
	TArray<FAoaWarpEntryInfo> Out;
	for (const FAoaWarpEntryInfo& E : GetWarpEntries())
	{
		if (E.bAvailable) { Out.Add(E); }
	}
	return Out;
}

FString UAoaOriginalWarpSubsystem::GetWarpListText(bool bOnlyAvailable) const
{
	const TArray<FAoaWarpEntryInfo> All = GetWarpEntries();
	int32 Avail = 0;
	FString Out = FString::Printf(TEXT("warps=%d | "), All.Num());
	for (const FAoaWarpEntryInfo& E : All)
	{
		if (E.bAvailable) { ++Avail; }
		if (bOnlyAvailable && !E.bAvailable) { continue; }
		if (E.bAvailable)
		{
			Out += FString::Printf(TEXT("%d=%s->%s(map%d) mu(%d,%d) lvl=%d zen=%d; "), E.MoveId, *E.Name, *E.TargetMapName, E.TargetMap, E.TargetX, E.TargetY, E.MinLevel, E.RequireMoney);
		}
		else
		{
			Out += FString::Printf(TEXT("%d=%s->[%s]; "), E.MoveId, *E.Name, *E.Reason);
		}
	}
	Out += FString::Printf(TEXT("| disponiveis=%d/%d (mapas X201-Fronteiras mapeados: %s)"), Avail, All.Num(), *UAoaOriginalMapLibrary::DescribeMappedMaps());
	return Out;
}

FString UAoaOriginalWarpSubsystem::TryWarp(int32 MoveId, AAoaCharacter* Player)
{
	UWorld* World = GetWorld();
	UAoaGameDataSubsystem* GD = World ? World->GetSubsystem<UAoaGameDataSubsystem>() : nullptr;
	if (!World || !GD || !Player)
	{
		LastResult = TEXT("warp=0 reason=sem_mundo_ou_jogador");
		return LastResult;
	}
	FAoaGameMoveInfo Move;
	if (!GD->FindMove(MoveId, Move))
	{
		++WarpsFailed;
		LastResult = FString::Printf(TEXT("warp=0 move=%d reason=move_nao_encontrado"), MoveId);
		return LastResult;
	}
	FAoaWarpEntryInfo Entry;
	if (!BuildEntry(Move, Entry))
	{
		++WarpsFailed;
		LastResult = FString::Printf(TEXT("warp=0 move=%d name=%s reason=%s"), Move.Id, *Move.Name, *Entry.Reason);
		return LastResult;
	}
	// UE-CP-109: penalidade de PK (Move.cpp:181: m_PKLimitFree == false && PKLevel >= 5 bloqueia warp)
	if (UAoaGameServerSubsystem* GS = World->GetSubsystem<UAoaGameServerSubsystem>())
	{
		FString PkWhy;
		int32 PkLevel = -1;
		if (GS->IsWarpBlockedByPk(Player->GetPvpName(), PkWhy, &PkLevel))
		{
			++WarpsFailed;
			LastResult = FString::Printf(TEXT("warp=0 move=%d name=%s target=%s reason=%s warpBlocked=1"), Move.Id, *Move.Name, *Entry.TargetMapName, *PkWhy);
			UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalWarp]: %s"), *LastResult);
			return LastResult;
		}
	}
	const int32 Level = Player->GetProgression() ? Player->GetProgression()->GetLevel() : Player->GetCharacterLevel();
	if (Level < Move.MinLevel || (Move.MaxLevel > 0 && Level > Move.MaxLevel))
	{
		++WarpsFailed;
		LastResult = FString::Printf(TEXT("warp=0 move=%d name=%s reason=nivel requer %d..%d (atual %d)"), Move.Id, *Move.Name, Move.MinLevel, Move.MaxLevel, Level);
		return LastResult;
	}
	UAoaWalletComponent* Wallet = Player->GetWallet();
	int64 Spent = 0;
	if (Move.RequireMoney > 0)
	{
		if (!Wallet || !Wallet->CanAfford(Move.RequireMoney))
		{
			++WarpsFailed;
			LastResult = FString::Printf(TEXT("warp=0 move=%d name=%s reason=Zen insuficiente: precisa %d, tem %lld"), Move.Id, *Move.Name, Move.RequireMoney, Wallet ? Wallet->GetBalance() : int64(0));
			return LastResult;
		}
	}
	FVector Dest;
	if (!UAoaOriginalMapLibrary::MuTileToWorld(Entry.TargetMap, Entry.TargetX, Entry.TargetY, Dest))
	{
		++WarpsFailed;
		LastResult = FString::Printf(TEXT("warp=0 move=%d reason=conversao_falhou"), Move.Id);
		return LastResult;
	}
	float GroundZ = 320.f;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AoaWarpGround), false, Player);
	if (World->LineTraceSingleByChannel(Hit, FVector(Dest.X, Dest.Y, 4000.f), FVector(Dest.X, Dest.Y, -4000.f), ECC_Visibility, Params))
	{
		const float HalfH = Player->GetCapsuleComponent() ? Player->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
		GroundZ = Hit.ImpactPoint.Z + HalfH + 2.f;
	}
	Dest.Z = GroundZ;
	if (Move.RequireMoney > 0 && Wallet) { if (Wallet->TryDebit(Move.RequireMoney)) { Spent = Move.RequireMoney; } }
	if (UCharacterMovementComponent* Cmc = Player->GetCharacterMovement()) { Cmc->StopMovementImmediately(); }
	Player->SetActorLocation(Dest, false, nullptr, ETeleportType::TeleportPhysics);
	Player->SetRespawnPoint(Dest);
	Player->Notify(FString::Printf(TEXT("Viagem para %s concluida (%d Zen)"), *Entry.TargetMapName, Move.RequireMoney), 3.5f);
	++WarpsOk;
	LastResult = FString::Printf(TEXT("warp=ok move=%d name=%s map=%d(%s) tile=(%d,%d)->world=(%.0f,%.0f,%.0f) cost=%lld wallet=%lld"), Move.Id, *Move.Name, Entry.TargetMap, *Entry.TargetMapName, Entry.TargetX, Entry.TargetY, Dest.X, Dest.Y, Dest.Z, Spent, Wallet ? Wallet->GetBalance() : int64(0));
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[OriginalWarp]: %s"), *LastResult);
	return LastResult;
}
