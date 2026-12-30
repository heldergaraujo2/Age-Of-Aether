#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AoaOriginalMapLibrary.generated.h"

/**
 * Conversao de coordenadas dos mapas originais (MU tiles 0..255) para o mundo Unreal existente.
 * Os mapas do WorldOpen sao quadrados de 25.600 cm (256 tiles x 100 cm) centrados no nucleo:
 *   WorldX = CenterX + (MuX - 128) * 100
 *   WorldY = CenterY - (MuY - 128) * 100  (eixo Y invertido, igual ao layout importado)
 * Mapa 0 Lorencia: (132,132) -> (500400, 239600) = PlayerStart atual de Lorencia (validacao).
 * Mapas disponiveis no mundo atual (aglomerado UE-CP-061): 0 Lorencia, 1 Dungeon, 2 Devias, 3 Noria, 8 Tarkan.
 */
UCLASS()
class AGEOFAETHER_API UAoaOriginalMapLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "World|Original")
	static bool GetOriginalMapCenter(int32 MuMapNumber, FVector& OutCenter, FString& OutName);

	UFUNCTION(BlueprintCallable, Category = "World|Original")
	static bool IsOriginalMapMapped(int32 MuMapNumber);

	UFUNCTION(BlueprintCallable, Category = "World|Original")
	static bool MuTileToWorld(int32 MuMapNumber, int32 MuX, int32 MuY, FVector& OutWorld);

	UFUNCTION(BlueprintCallable, Category = "World|Original")
	static bool WorldToMuTile(int32 MuMapNumber, const FVector& World, int32& OutX, int32& OutY);

	/** Mapa original (numero MU) que contem o ponto do mundo, ou -1. */
	UFUNCTION(BlueprintCallable, Category = "World|Original")
	static int32 FindMapAtWorld(const FVector& World);

	UFUNCTION(BlueprintCallable, Category = "World|Original")
	static FString DescribeMappedMaps();
};
