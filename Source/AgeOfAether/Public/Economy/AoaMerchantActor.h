#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AoaMerchantActor.generated.h"

class UAoaMerchantComponent;
class USkeletalMeshComponent;
class UAnimSequence;
class UPointLightComponent;
class USphereComponent;
class AAoaCharacter;

/** Papel do NPC (U09): Merchant implementado; demais papeis reservados para U10+ (sem implementacao nesta rodada). */
UENUM(BlueprintType)
enum class EAoaNpcRole : uint8
{
	Merchant,
	QuestGiver,
	Teleporter,
	Storage,
	NpcTalk // UE-CP-099: NPC de dialogo original sem loja (Leo 371 / Papai Noel 465 / mordomos Gens 543-544)
};

/** Modelo visual elegivel do acervo (todos validados em Blender/UE). */
UENUM(BlueprintType)
enum class EAoaNpcVisual : uint8
{
	Breeder,
	Smith,
	ElfMerchant
};

/**
 * NPC de teste/mundo (U06/U09): comerciante com corpo 3D real do acervo (NPC_Breeder, Smith01 ou ElfMerchant01),
 * dominio UAoaMerchantComponent, estoque por perfil e estrutura reutilizavel de papel (Role) para NPCs futuros.
 * Sem rede/SQL; sem IA.
 */
UCLASS()
class AAoaMerchantActor : public AActor
{
	GENERATED_BODY()

public:
	AAoaMerchantActor();

	UFUNCTION(BlueprintCallable, Category = "Merchant")
	UAoaMerchantComponent* GetMerchant() const { return Merchant; }

	UFUNCTION(BlueprintCallable, Category = "Merchant")
	FString GetMerchantDisplayName() const;

	UFUNCTION(BlueprintCallable, Category = "Visual")
	USkeletalMeshComponent* GetBodyMesh() const { return BodyMesh; }

	UFUNCTION(BlueprintCallable, Category = "NPC")
	EAoaNpcRole GetNpcRole() const { return NpcRole; }

	UFUNCTION(BlueprintCallable, Category = "NPC")
	EAoaNpcVisual GetNpcVisual() const { return Visual; }

	/** Configura o estoque de teste do laboratorio/mundo (idempotente; chamado no BeginPlay). */
	void ConfigureDefaultStock();

	/** Configura o estoque a partir de uma loja original do MuServer (Config/AoaGameData/shops.json). */
	UFUNCTION(BlueprintCallable, Category = "NPC|Original")
	bool ConfigureFromOriginalShop(int32 ShopId);

	UPROPERTY(BlueprintReadOnly, Category = "NPC|Original")
	int32 OriginalShopId = -1;

	/** UE-CP-099: NPC de dialogo NpcTalk (Leo/Santa/mordomos Gens) - sem loja; abre o dialogo NpcTalk ao clicar. */
	UFUNCTION(BlueprintCallable, Category = "NPC|Talk")
	bool IsNpcTalk() const { return NpcRole == EAoaNpcRole::NpcTalk && NpcTalkClass > 0; }

	UFUNCTION(BlueprintCallable, Category = "NPC|Original")
	bool ConfigureFromOriginalNpcTalk(int32 MonsterIndex);

	UPROPERTY(BlueprintReadOnly, Category = "NPC|Talk")
	int32 NpcTalkClass = 0;

	UPROPERTY(BlueprintReadOnly, Category = "NPC|Talk")
	FString NpcTalkName;

	/** UE-CP-120: NPC Mestre das Magias - vende os 7 Tomos de Magias (1 por classe) ao preco/estoque informados. */
	UFUNCTION(BlueprintCallable, Category = "NPC|SpellShop")
	bool ConfigureAsSpellMentor(const FString& InName, int32 TomePrice, int32 TomeStock);

	UPROPERTY(BlueprintReadOnly, Category = "NPC|SpellShop")
	FString SpellMentorName;

	UPROPERTY(BlueprintReadOnly, Category = "NPC|SpellShop")
	int32 SpellTomePrice = 1;

	UPROPERTY(BlueprintReadOnly, Category = "NPC|SpellShop")
	int32 SpellTomeStock = 99;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	EAoaNpcRole NpcRole = EAoaNpcRole::Merchant;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	EAoaNpcVisual Visual = EAoaNpcVisual::Breeder;

	/** Perfil de estoque: "Default" (laboratorio), "Smith" (armas/armaduras) ou "Goods" (consumiveis/compra de loot). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FName StockProfile = TEXT("Default");

	/** NPC com NpcRole=Teleporter: ao clicar dentro da distancia de interacao, leva o jogador a este destino. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Teleporter")
	FVector TeleportDestination = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Teleporter")
	FString TeleporterName = TEXT("Guia do Zenite");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Teleporter")
	FString TeleportMessage = TEXT("Teleportando para Icarus II - Ventos do Alto...");

	UFUNCTION(BlueprintCallable, Category = "NPC|Teleporter")
	bool IsTeleporter() const { return NpcRole == EAoaNpcRole::Teleporter && !TeleportDestination.IsNearlyZero(); }

	UFUNCTION(BlueprintCallable, Category = "NPC|Teleporter")
	bool TeleportPlayer(AAoaCharacter* Player);

protected:
	virtual void BeginPlay() override;

	void ApplyVisualProfile();
	void ApplyStockProfile();

	UPROPERTY(VisibleAnywhere, Category = "Merchant")
	USceneComponent* Root;

	UPROPERTY(VisibleAnywhere, Category = "Merchant")
	USkeletalMeshComponent* BodyMesh;

	UPROPERTY(VisibleAnywhere, Category = "Merchant")
	UPointLightComponent* MarkerLight;

	UPROPERTY(VisibleAnywhere, Category = "Merchant")
	UAoaMerchantComponent* Merchant;

	/** Proxy de clique (U09.1): esfera QueryOnly que bloqueia apenas Visibility para o clique esquerdo abrir a loja. */
	UPROPERTY(VisibleAnywhere, Category = "NPC")
	USphereComponent* ClickProxy;

	UPROPERTY()
	UAnimSequence* IdleAnim = nullptr;
};
