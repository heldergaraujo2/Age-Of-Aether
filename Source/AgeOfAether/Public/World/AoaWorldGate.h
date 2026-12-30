#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AoaWorldGate.generated.h"

/** Conexao planejada do mundo aberto (34 arestas do grafo REV02) com requisito de nivel e/ou desbloqueio. */
USTRUCT(BlueprintType)
struct FAoaWorldGateDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	FName A;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	FName B;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	int32 MinLevel = 1;

	/** None quando a conexao e apenas por nivel; caso contrario chave de desbloqueio (quest/evento/posse). */
	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	FName UnlockId;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	FString Label;
};

/** Resultado da checagem de um portao/conexao do mundo aberto. */
USTRUCT(BlueprintType)
struct FAoaWorldGateResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	bool bAllowed = true;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	int32 RequiredLevel = 0;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|WorldOpen")
	FString Message;
};

/**
 * P-UE-44: gates de nivel/quest das 34 conexoes do mundo aberto (10x10 km).
 * Regra pura e testavel: a travessia direta entre dois nucleos ligados por uma aresta com requisito
 * e bloqueada ate o jogador cumprir o nivel minimo e, quando houver, a chave de quest/evento/posse.
 */
UCLASS()
class AGEOFAETHER_API UAoaWorldGateLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** Tabela das 34 conexoes planejadas (REV02), com nivel minimo e chave de desbloqueio. */
	static const TArray<FAoaWorldGateDef>& GetGateDefs();

	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static int32 GetGateCount();

	/** Chave canonica da aresta (ordem alfabetica "a|b"), usada tambem para desbloquear por aresta. */
	static FName MakeEdgeKey(FName A, FName B);

	/** No do mundo aberto mais proximo dentro do footprint do nucleo original (None fora de todos/coords legadas). */
	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static FName NodeAtPosition(const FVector& WorldPosition);

	/** Checa a conexao direta (A,B) para o nivel do jogador e as chaves de desbloqueio. */
	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static FAoaWorldGateResult CheckConnection(FName A, FName B, int32 PlayerLevel, const TArray<FName>& Unlocked);

	/** Checa o deslocamento de From para To: so bloqueia quando a travessia direta entre dois nucleos tem requisito. */
	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static FAoaWorldGateResult CheckTravel(const FVector& From, const FVector& To, int32 PlayerLevel, const TArray<FName>& Unlocked);

	/** Resumo textual das conexoes com requisito (para logs/testes). */
	UFUNCTION(BlueprintCallable, Category = "AoA|WorldOpen")
	static FString DescribeGates();
};
