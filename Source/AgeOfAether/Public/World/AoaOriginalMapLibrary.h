#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AoaOriginalMapLibrary.generated.h"

/**
 * Conversao de coordenadas dos mapas originais (MU tiles 0..255) para o mundo Unreal X201-Fronteiras.
 * As 23 regioes X201 sao quadrados de 25.600 cm (256 tiles x 100 cm) na grade 5x5 centrada em Lorencia:
 *   WorldX = CenterX + (MuX - 128) * 100
 *   WorldY = CenterY - (MuY - 128) * 100  (Y para sul; compativel com X201 local)
 * O numero MU classico e o indice w do pacote X201 menos 1 (Lorencia 0, Dungeon 1, ... Tarkan 8).
 * Mapa 0 Lorencia: (132,132) -> (500400, 239600) = PlayerStart de Lorencia (validacao).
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
