#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AoaOriginalWarpSubsystem.generated.h"

class AAoaCharacter;

USTRUCT(BlueprintType)
struct FAoaWarpEntryInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 MoveId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") FString Name;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 GateId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 TargetMap = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") FString TargetMapName;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 TargetX = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 TargetY = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 MinLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 MaxLevel = 400;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") int32 RequireMoney = 0;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") bool bAvailable = false;
	UPROPERTY(BlueprintReadOnly, Category = "Warp") FString Reason;
};

/**
 * Warps/teleportes originais (moves.json + gates.json): cada Move aponta para um Gate cuja coluna
 * (map, tx, ty) define o destino em coordenadas MU, convertidas para o mundo Unreal existente
 * (UAoaOriginalMapLibrary). Valida mapa existente, nivel minimo/maximo e Zen; debita o Zen e teleporta
 * o jogador resolvendo a altura do chao. Apenas os mapas ja presentes no Unreal sao warpaveis.
 */
UCLASS()
class UAoaOriginalWarpSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "Warp") TArray<FAoaWarpEntryInfo> GetWarpEntries() const;
	UFUNCTION(BlueprintCallable, Category = "Warp") TArray<FAoaWarpEntryInfo> GetAvailableWarps() const;
	UFUNCTION(BlueprintCallable, Category = "Warp") FString GetWarpListText(bool bOnlyAvailable = true) const;
	/** Executa a viagem (valida e debita Zen real). Retorna relatorio textual. */
	UFUNCTION(BlueprintCallable, Category = "Warp") FString TryWarp(int32 MoveId, AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "Warp") FString GetLastResult() const { return LastResult; }

private:
	bool BuildEntry(const struct FAoaGameMoveInfo& Move, FAoaWarpEntryInfo& Out) const;

	FString LastResult = TEXT("nenhuma viagem executada");
	int32 WarpsOk = 0;
	int32 WarpsFailed = 0;
};
