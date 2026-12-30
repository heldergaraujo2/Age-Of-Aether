#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "AoaEventInstanceLibrary.generated.h"

/**
 * P-UE-46 (CP-046): catalogo das 7 familias/templates de instancia de evento e das 38 instancias
 * planejadas na REV02 (eventos_e_instancias.csv, linhas E03..E40). Os 7 mapas-template ficam em
 * /Game/AgeOfAether/Events/L_AoA_Event_<Familia> e reutilizam o terreno original da Arena.
 */
UENUM(BlueprintType)
enum class EAoaEventFamily : uint8
{
	DevilSquare,
	BloodCastle,
	ChaosCastle,
	Kalima,
	IllusionTemple,
	DoubleGoer,
	ImperialGuardian
};

USTRUCT(BlueprintType)
struct FAoaEventTemplateDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FName TemplateId;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	EAoaEventFamily Family = EAoaEventFamily::DevilSquare;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString MapPath;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString Description;
};

USTRUCT(BlueprintType)
struct FAoaEventInstanceDef
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FName InstanceId;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FName TemplateId;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	EAoaEventFamily Family = EAoaEventFamily::DevilSquare;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString OriginalId;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	int32 OriginalMapId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	int32 MinLevel = 1;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	int32 MaxLevel = 400;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString MapPath;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString Biome;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString RewardNote;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString AccessNote;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FName UnlockKey;
};

/** P-UE-46 (CP-054): padrao de encontro diferenciado por familia de instancia. */
USTRUCT(BlueprintType)
struct FAoaEventEncounterSpawnSpec
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FVector2D Offset = FVector2D::ZeroVector;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	bool bBoss = false;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	int32 MaxAlive = 2;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	int32 LevelBonus = 0;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	float RespawnSeconds = 12.f;
};

USTRUCT(BlueprintType)
struct FAoaEventEncounterPlan
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FName InstanceId;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FName TemplateId;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString Pattern;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString BossTitle;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString NormalMonsterAsset;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString BossMonsterAsset = TEXT("DA_Giant");

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	int32 NormalSpawners = 0;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	int32 BossSpawners = 0;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	TArray<FAoaEventEncounterSpawnSpec> Spawners;

	UPROPERTY(BlueprintReadOnly, Category = "AoA|Events")
	FString Signature;
};

UCLASS()
class AGEOFAETHER_API UAoaEventInstanceLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** P-UE-46 (CP-054): plano de encontro por familia (quantidade/posicoes de spawners, chefe, titulo, monstro normal). */
	static FAoaEventEncounterPlan BuildEncounterPlan(FName InstanceId);
	static FString DescribeEncounterPlan(FName InstanceId);
	static const TArray<FAoaEventTemplateDef>& GetTemplates();
	static const TArray<FAoaEventInstanceDef>& GetInstances();

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	static int32 GetTemplateCount();

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	static int32 GetInstanceCount();

	static const FAoaEventTemplateDef* FindTemplate(FName TemplateId);
	static const FAoaEventInstanceDef* FindInstance(FName InstanceId);

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	static TArray<FAoaEventInstanceDef> GetInstancesForLevel(int32 Level);

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	static FString TemplateMapPath(EAoaEventFamily Family);

	/** Chave de gate do mundo aberto desbloqueada ao concluir a instancia (None = nenhuma). */
	static FName UnlockKeyForInstance(FName InstanceId);

	UFUNCTION(BlueprintCallable, Category = "AoA|Events")
	static FString DescribeCatalog();
};
