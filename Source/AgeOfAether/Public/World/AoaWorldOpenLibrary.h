#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AoaWorldOpenLibrary.generated.h"

/** Utilidades de editor para o mundo aberto (World Partition, grid e diagnostico). Somente editor. */
UCLASS()
class AGEOFAETHER_API UAoaWorldOpenLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Configura a particao MainPartition (CellSize/LoadingRange) e os HLODs do RuntimeHashSet do mundo atual. */
	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen", meta = (WorldContext = "WorldContextObject"))
	static bool ConfigureWorldPartition(UObject* WorldContextObject, int32 CellSize, int32 LoadingRange);

	/** Retorna um resumo textual do World Partition do mundo (para logs/verificacao). */
	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen", meta = (WorldContext = "WorldContextObject"))
	static FString DescribeWorldPartition(UObject* WorldContextObject);

	/** Garante que a MainPartition e os HLODs usam bIs2D e grava de volta o runtime hash. */
	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen", meta = (WorldContext = "WorldContextObject"))
	static bool FinalizeWorldPartition(UObject* WorldContextObject);
};
