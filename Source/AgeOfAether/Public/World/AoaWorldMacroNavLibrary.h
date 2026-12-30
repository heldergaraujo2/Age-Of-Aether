#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AoaWorldMacroNavLibrary.generated.h"

/**
 * P-UE-43 (CP-051): macro-navegacao das transicoes do Mundo Aberto 10x10 km.
 * Grid 200x200 celulas de 50 m derivado da mesma funcao analitica do relevo (rios/agua bloqueados,
 * 26 nucleos caminhaveis); A* 8 direcoes + suavizacao por linha de visada. Usado como fallback
 * de clique-para-mover fora do NavMesh local dos 26 nucleos.
 */
UCLASS()
class AGEOFAETHER_API UAoaWorldMacroNavLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	static constexpr int32 GridSize = 200;
	static constexpr float CellSizeCm = 5000.f;
	static constexpr float WorldSizeCm = 1000000.f;

	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static bool IsWalkableCell(int32 X, int32 Y);

	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static bool IsWalkablePosition(const FVector& WorldPosition);

	/** A* no grid macro (8 direcoes) com suavizacao; retorna lista de pontos (From ... To). */
	static bool FindMacroPath(const FVector& From, const FVector& To, TArray<FVector>& OutPoints);

	/** Teste de segmento reto XY inteiramente em celulas caminhaveis. */
	static bool SegmentWalkable(const FVector& A, const FVector& B);

	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static int32 CountWalkableCells();

	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static FString DescribeMacroNav();
};
