#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AoaIcarusIIAnimData.generated.h"

/**
 * Dados binarios compactos da animacao "Ventos_do_Alto" do mapa Icarus II.
 * O payload e gerado a partir de Unreal/scene.glb + Opcional/Emissao.csv (fontes originais preservadas)
 * e carregado no DataAsset em tempo de edicao; em runtime o animador faz o parse uma unica vez.
 */
UCLASS(BlueprintType)
class AGEOFAETHER_API UAoaIcarusIIAnimData : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "IcarusII")
	TArray<uint8> Payload;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "IcarusII")
	int32 PayloadBytes = 0;

	/** Preenche Payload a partir do arquivo binario gerado pelo pipeline (uso no Editor). */
	UFUNCTION(CallInEditor, BlueprintCallable, Category = "IcarusII")
	bool LoadPayloadFromFile(const FString& FilePath);
};
