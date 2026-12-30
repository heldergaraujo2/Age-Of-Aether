#pragma once

#include "CoreMinimal.h"
#include "AoaItemTypes.generated.h"

/** Tipos de dominio do inventario 8x8 (U04) e equipamento (U05) - dados originais do projeto. */

/** Categoria visual para enquadramento/rotacao/pose da previa 3D (metadado de apresentacao). */
UENUM(BlueprintType)
enum class EAoaItemPreviewCategory : uint8
{
	Generic,
	Sword,
	Axe,
	Spear,
	Shield,
	Armor,
	Helm,
	Pants,
	Gloves,
	Boots,
	Wings,
	Potion,
	Gem,
	Accessory,
	Relic,
	Material
};

/** Slots de equipamento estaveis (U05; ampliado na Consolidacao: conjunto completo Blade Knight). */
UENUM(BlueprintType)
enum class EAoaEquipmentSlot : uint8
{
	None,
	Weapon,
	Shield,
	Helm,
	Armor,
	Pants,
	Gloves,
	Boots,
	Wings
};

/** Modificadores de atributo fornecidos por equipamento (U05). Somados de forma derivada, nunca acumulativa. */
USTRUCT(BlueprintType)
struct FAoaAttrMods
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 MaxHP = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 MaxMana = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 Attack = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 Defense = 0;
};

/** Atributos primarios (base + bonus da Arvore Master): usados nos requisitos de itens/habilidades. */
USTRUCT(BlueprintType)
struct FAoaPrimaryAttrs
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 Strength = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 Dexterity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 Vitality = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 Energy = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Attributes")
	int32 Leadership = 0;
};

USTRUCT(BlueprintType)
struct FAoaItemDefinition
{
	GENERATED_BODY()

	/** Identificador estavel (nao reutilizado). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FName DefinitionId;

	/** Metadados de apresentacao, separados do dominio. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FText DisplayName;

	/** Dimensoes em celulas (1..8), sempre positivas. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 WidthCells = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 HeightCells = 1;

	/** MaxStack > 0; 1 = nao empilhavel. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 MaxStack = 1;

	/** Slot de equipamento (None = nao equipavel). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	EAoaEquipmentSlot EquipSlot = EAoaEquipmentSlot::None;

	/** Requisito minimo parametrizavel (nivel do personagem). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	int32 RequiredLevel = 0;

	/** Id original do MuServer (grupo*512 + indice; -1 = item sintetico). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Mu")
	int32 MuItemId = -1;

	/** Nivel base original do item (coluna level do Item.txt). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Mu")
	int32 BaseLevel = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Mu")
	int32 ReqStrength = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Mu")
	int32 ReqDexterity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Mu")
	int32 ReqEnergy = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Mu")
	int32 ReqVitality = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Mu")
	int32 ReqLeadership = 0;

	/** Modificadores aplicados enquanto equipado. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FAoaAttrMods AttrMods;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bSellable = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	bool bDiscardable = true;

	/** Caminho estavel de asset no novo projeto (aparencia / malha / icone). Dominio nao carrega o asset. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FString AppearanceAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FString IconTexture;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
	FString WorldMeshAsset;

	// ---- Metadados de apresentacao 3D (nao alteram regras de dominio/economia)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Preview")
	EAoaItemPreviewCategory PreviewCategory = EAoaItemPreviewCategory::Generic;

	/** Nivel de aprimoramento real do item (0 = sem brilho de aprimoramento). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Preview")
	int32 PreviewEnhancementLevel = 0;

	/** Raridade real do item: 0 Comum, 1 Incomum, 2 Raro, 3 Epico, 4 Lendario. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Preview")
	int32 PreviewRarityTier = 0;

	/** VFX opcional validado do item (malha estatica/esqueletica) e animacao, quando existir no acervo. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Preview")
	FString PreviewVfxAsset;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item|Preview")
	FString PreviewVfxAnim;

	bool IsDimensionsValid() const { return WidthCells >= 1 && WidthCells <= 8 && HeightCells >= 1 && HeightCells <= 8; }
	bool IsStackable() const { return MaxStack > 1; }
	bool IsEquippable() const { return EquipSlot != EAoaEquipmentSlot::None; }
};

/** Aprimoramento da instancia (original MuServer: m_Level/bless/soul/life, Jewel of Harmony, opcao 380 e sockets). */
USTRUCT(BlueprintType)
struct FAoaItemEnhancement
{
	GENERATED_BODY()

	/** Nivel de upgrade +0..+15 (tambem usado como m_Level de Seed/Seed Sphere). */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 UpgradeLevel = 0;

	/** Opcao 2 (Luck): 0/1. */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 Luck = 0;

	/** Opcao 3 (Additional Option): 0..7 via Jewel of Life. */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 AddOption = 0;

	/** UE-CP-093: m_Option1 (skill de arma, 0/1). */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 Skill = 0;

	/** UE-CP-093: m_NewOption (bitmask de opcoes excelentes, 0..63). */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 Excellent = 0;

	/** UE-CP-093: m_SetOption (indice do conjunto/ancient; 0 = nenhum). */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 SetOption = 0;

	/** Jewel of Harmony: (optionIndex << 4) | optionLevel; 0 = nenhum. */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 HarmonyOption = 0;

	/** m_ItemOptionEx: bit 0x80 = item 380. */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 ItemOptionEx = 0;

	/** 5 slots: 0xFF = inexistente, 0xFE = vazio, outro = optionIndex + level*50. */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	TArray<uint8> SocketOptions;

	/** Indice do bonus de socket ativo (255 = nenhum). */
	UPROPERTY(BlueprintReadOnly, Category = "Item|Enhance")
	int32 SocketBonus = 255;

	void EnsureSockets()
	{
		while (SocketOptions.Num() < 5) { SocketOptions.Add(0xFF); }
		if (SocketOptions.Num() > 5) { SocketOptions.SetNum(5); }
	}
	uint8 GetSocket(int32 Index) const { return (Index >= 0 && Index < SocketOptions.Num()) ? SocketOptions[Index] : static_cast<uint8>(0xFF); }
	bool Is380() const { return (ItemOptionEx & 0x80) != 0; }
	bool HasInstanceOptions() const
	{
		if (UpgradeLevel || Luck || AddOption || Skill || Excellent || SetOption ||
			HarmonyOption || ItemOptionEx || SocketBonus != 255) { return true; }
		for (uint8 Option : SocketOptions) { if (Option != 0xFF) { return true; } }
		return false;
	}
	bool HasSkill() const { return Skill != 0; }
	int32 ExcellentBits() const { return Excellent & 0x3F; }
	bool HasExcellent() const { return (Excellent & 0x3F) != 0; }
	bool HasSetOption() const { return SetOption != 0; }
	int32 HarmonyIndex() const { return (HarmonyOption >> 4) & 0x0F; }
	int32 HarmonyLevel() const { return HarmonyOption & 0x0F; }
	bool IsHarmonyItem() const { return HarmonyIndex() > 0; }
};

USTRUCT(BlueprintType)
struct FAoaItemInstance
{
	GENERATED_BODY()

	/** GUID unico da instancia; nao muda em move simples; split cria nova. */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	FGuid InstanceId;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	FName DefinitionId;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	int32 Quantity = 1;

	/** Ancora (canto superior esquerdo do footprint), coordenadas 0..7. */
	UPROPERTY(BlueprintReadOnly, Category = "Item")
	int32 AnchorX = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	int32 AnchorY = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	FAoaItemEnhancement Enhancement;
};

/** Resultado tipado das operacoes — falhas nunca mutam estado. */
UENUM(BlueprintType)
enum class EAoaInvOp : uint8
{
	Ok,
	InvalidDefinition,
	InvalidDimensions,
	InvalidQuantity,
	OutOfBounds,
	Overlap,
	NotFound,
	NoSpace,
	StackIncompatible,
	StackOverflow,
	DuplicateInstance,
	NotAllowed,
	InvalidRequest
};

USTRUCT(BlueprintType)
struct FAoaInvResult
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	bool bSuccess = false;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	EAoaInvOp Op = EAoaInvOp::Ok;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	FString Detail;

	static FAoaInvResult MakeOk() { FAoaInvResult R; R.bSuccess = true; R.Op = EAoaInvOp::Ok; return R; }
	static FAoaInvResult MakeError(EAoaInvOp InOp, const FString& InDetail) { FAoaInvResult R; R.bSuccess = false; R.Op = InOp; R.Detail = InDetail; return R; }
};

/** Snapshot imutavel para apresentacao (U04.1: QuerySnapshot). */
USTRUCT(BlueprintType)
struct FAoaInventorySnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	TArray<FAoaItemInstance> Items;

	UPROPERTY(BlueprintReadOnly, Category = "Item")
	int32 Revision = 0;
};

/** Registro de definicoes: fixtures do projeto + itens originais do MuServer (Config/AoaGameData/items.json). */
struct FAoaItemRegistry
{
	static const TArray<FAoaItemDefinition>& GetDefaults();
	static const FAoaItemDefinition* Find(FName DefinitionId);
	/** Recarrega o registro a partir das fixtures + Config/AoaGameData/items.json. */
	static void ReloadFromConfig();
	/** Id de definicao do item original (ex.: id MU 0 -> "mu.0"). */
	static FName OriginalDefinitionId(int32 MuItemId);
	/** Quantidade de itens originais carregados do JSON (-1 = nao carregado). */
	static int32 GetOriginalItemCount();
	/** Busca definicao pelo id original do MuServer (grupo*512+indice). */
	static const FAoaItemDefinition* FindByMuId(int32 MuItemId);
	/** UE-CP-120: id de definicao do Tomo de Magias da classe (0 DW, 1 DK, 2 FE, 3 MG, 4 DL, 5 SU, 6 RF). */
	static FName SpellTomeDefinitionId(int32 ClassIndex);
	/** UE-CP-120: classe (0..6) dona do Tomo de Magias, ou -1 se a definicao nao for um tomo. */
	static int32 SpellTomeClassIndex(FName DefinitionId);
};
