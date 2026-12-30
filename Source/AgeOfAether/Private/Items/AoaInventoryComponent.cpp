#include "Items/AoaInventoryComponent.h"
#include "Progression/AoaBalanceLibrary.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

// ---------------------------------------------------------------- Registro de definicoes
// Fixtures sinteticas ORIGINAIS do projeto + itens originais do MuServer S6 (items.json).
namespace
{
	int32 AoaRegInt(const TSharedPtr<FJsonObject>& O, const TCHAR* K, int32 Def = 0)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return FMath::RoundToInt(V->AsNumber()); }
		if (V->Type == EJson::String) { return FCString::Atoi(*V->AsString()); }
		return Def;
	}

	int32 AoaOriginalLoadedCount = -1;

	void AoaAppendOriginalItems(TArray<FAoaItemDefinition>& D)
	{
		AoaOriginalLoadedCount = 0;
		const FString Dir = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"));
		FString Text;
		if (!FFileHelper::LoadFileToString(Text, *FPaths::Combine(Dir, TEXT("items.json")))) { return; }
		TSharedPtr<FJsonObject> Root;
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { return; }
		const TSharedPtr<FJsonValue> ItemsV = Root->TryGetField(TEXT("items"));
		if (!ItemsV.IsValid() || ItemsV->Type != EJson::Array) { return; }

		// pilha maxima por id (item_rules.json -> files.item_stack.rows[Index, MaxStack])
		// Manifesto produzido depois da importacao local. Ausencia da malha preserva o icone.
		TSharedPtr<FJsonObject> Visuals;
		FString VisualText;
		if (FFileHelper::LoadFileToString(VisualText, *FPaths::Combine(Dir, TEXT("item_visuals.json"))))
		{
			const auto VisualReader = TJsonReaderFactory<TCHAR>::Create(VisualText);
			if (!FJsonSerializer::Deserialize(VisualReader, Visuals))
			{
				UE_LOG(LogTemp, Warning, TEXT("AoaItems: item_visuals.json invalido"));
				Visuals.Reset();
			}
		}
		TMap<int32, int32> StackMap;
		FString RulesText;
		if (FFileHelper::LoadFileToString(RulesText, *FPaths::Combine(Dir, TEXT("item_rules.json"))))
		{
			TSharedPtr<FJsonObject> RulesRoot;
			const TSharedRef<TJsonReader<TCHAR>> RR = TJsonReaderFactory<TCHAR>::Create(RulesText);
			if (FJsonSerializer::Deserialize(RR, RulesRoot) && RulesRoot.IsValid())
			{
				const TSharedPtr<FJsonValue> FilesV = RulesRoot->TryGetField(TEXT("files"));
				const TSharedPtr<FJsonObject> Files = (FilesV.IsValid() && FilesV->Type == EJson::Object) ? FilesV->AsObject() : nullptr;
				const TSharedPtr<FJsonValue> StackV = Files.IsValid() ? Files->TryGetField(TEXT("item_stack")) : nullptr;
				const TSharedPtr<FJsonObject> StackObj = (StackV.IsValid() && StackV->Type == EJson::Object) ? StackV->AsObject() : nullptr;
				const TSharedPtr<FJsonValue> RowsV = StackObj.IsValid() ? StackObj->TryGetField(TEXT("rows")) : nullptr;
				if (RowsV.IsValid() && RowsV->Type == EJson::Array)
				{
					for (const TSharedPtr<FJsonValue>& RV : RowsV->AsArray())
					{
						const TSharedPtr<FJsonObject> Row = (RV.IsValid() && RV->Type == EJson::Object) ? RV->AsObject() : nullptr;
						if (!Row.IsValid()) { continue; }
						const int32 Idx = AoaRegInt(Row, TEXT("Index"), 0);
						const int32 MaxS = AoaRegInt(Row, TEXT("MaxStack"), 1);
						if (Idx > 0 && MaxS > 1) { StackMap.Add(Idx, FMath::Clamp(MaxS, 2, 255)); }
					}
				}
			}
		}

		for (const TSharedPtr<FJsonValue>& IV : ItemsV->AsArray())
		{
			const TSharedPtr<FJsonObject> R = (IV.IsValid() && IV->Type == EJson::Object) ? IV->AsObject() : nullptr;
			if (!R.IsValid()) { continue; }
			const int32 Id = AoaRegInt(R, TEXT("id"));
			const int32 Section = AoaRegInt(R, TEXT("section"));
			const TSharedPtr<FJsonValue> NameV = R->TryGetField(TEXT("name"));
			const FString Name = (NameV.IsValid() && NameV->Type == EJson::String) ? NameV->AsString() : FString::Printf(TEXT("Item %d"), Id);
			FAoaItemDefinition O;
			O.DefinitionId = FAoaItemRegistry::OriginalDefinitionId(Id);
			O.DisplayName = FText::FromString(Name);
			O.WidthCells = FMath::Clamp(AoaRegInt(R, TEXT("width"), 1), 1, 8);
			O.HeightCells = FMath::Clamp(AoaRegInt(R, TEXT("height"), 1), 1, 8);
			O.MaxStack = StackMap.Contains(Id) ? StackMap[Id] : 1;
			const int32 ItemLevel = AoaRegInt(R, TEXT("level"), 0);
			O.RequiredLevel = FMath::Max(0, AoaRegInt(R, TEXT("reqLevel"), 0));
			O.MuItemId = Section * 512 + AoaRegInt(R, TEXT("index"), 0);
			O.BaseLevel = ItemLevel;
			O.ReqStrength = AoaRegInt(R, TEXT("reqStrength"), 0);
			O.ReqDexterity = AoaRegInt(R, TEXT("reqDexterity"), 0);
			O.ReqEnergy = AoaRegInt(R, TEXT("reqEnergy"), 0);
			O.ReqVitality = AoaRegInt(R, TEXT("reqVitality"), 0);
			O.ReqLeadership = AoaRegInt(R, TEXT("reqLeadership"), 0);
			O.bSellable = true; O.bDiscardable = true;
			const int32 DmgMin = AoaRegInt(R, TEXT("damageMin"), 0);
			const int32 DmgMax = AoaRegInt(R, TEXT("damageMax"), 0);
			if (DmgMax > 0 || DmgMin > 0) { O.AttrMods.Attack = FMath::Max(1, (DmgMin + DmgMax) / 2); }

			const TCHAR* Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Slots_slot_grade.T_BS_Inv_Slots_slot_grade");
			switch (Section)
			{
			case 0: case 1: case 2: case 3: case 4: case 5:
				O.EquipSlot = EAoaEquipmentSlot::Weapon;
				O.PreviewCategory = (Section == 1) ? EAoaItemPreviewCategory::Axe : (Section == 3 ? EAoaItemPreviewCategory::Spear : (Section == 4 ? EAoaItemPreviewCategory::Generic : (Section == 5 ? EAoaItemPreviewCategory::Generic : EAoaItemPreviewCategory::Sword)));
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_espada.T_BS_Inv_Equipamentos_espada");
				break;
			case 6:
				O.EquipSlot = EAoaEquipmentSlot::Shield; O.PreviewCategory = EAoaItemPreviewCategory::Shield;
				O.AttrMods.Defense = FMath::Max(1, ItemLevel / 3 + 1);
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_escudo.T_BS_Inv_Equipamentos_escudo");
				break;
			case 7:
				O.EquipSlot = EAoaEquipmentSlot::Helm; O.PreviewCategory = EAoaItemPreviewCategory::Helm;
				O.AttrMods.Defense = FMath::Max(1, ItemLevel / 4 + 1); O.AttrMods.MaxHP = FMath::Max(0, ItemLevel / 2);
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_elmo.T_BS_Inv_Equipamentos_elmo");
				break;
			case 8:
				O.EquipSlot = EAoaEquipmentSlot::Armor; O.PreviewCategory = EAoaItemPreviewCategory::Armor;
				O.AttrMods.Defense = FMath::Max(2, ItemLevel / 3 + 2); O.AttrMods.MaxHP = FMath::Max(0, ItemLevel);
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_armadura.T_BS_Inv_Equipamentos_armadura");
				break;
			case 9:
				O.EquipSlot = EAoaEquipmentSlot::Pants; O.PreviewCategory = EAoaItemPreviewCategory::Pants;
				O.AttrMods.Defense = FMath::Max(1, ItemLevel / 4 + 1); O.AttrMods.MaxHP = FMath::Max(0, ItemLevel / 2);
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_calca.T_BS_Inv_Equipamentos_calca");
				break;
			case 10:
				O.EquipSlot = EAoaEquipmentSlot::Gloves; O.PreviewCategory = EAoaItemPreviewCategory::Gloves;
				O.AttrMods.Defense = FMath::Max(1, ItemLevel / 5 + 1);
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_luvas.T_BS_Inv_Equipamentos_luvas");
				break;
			case 11:
				O.EquipSlot = EAoaEquipmentSlot::Boots; O.PreviewCategory = EAoaItemPreviewCategory::Boots;
				O.AttrMods.Defense = FMath::Max(1, ItemLevel / 5 + 1);
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_botas.T_BS_Inv_Equipamentos_botas");
				break;
			case 12:
				if (AoaRegInt(R, TEXT("slot"), 7) == 7)
				{
					O.EquipSlot = EAoaEquipmentSlot::Wings; O.PreviewCategory = EAoaItemPreviewCategory::Wings;
					O.AttrMods.Defense = FMath::Max(1, ItemLevel / 4 + 1); O.AttrMods.Attack = FMath::Max(0, ItemLevel / 6);
					Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_asas.T_BS_Inv_Equipamentos_asas");
				}
				else { O.PreviewCategory = EAoaItemPreviewCategory::Material; Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_ataque.T_BS_Inv_Icones_Funcionais_ataque"); }
				break;
			case 14:
			{
				O.PreviewCategory = EAoaItemPreviewCategory::Potion;
				// UE-CP-121: icones originais BlackSteel por tipo de pocao (HP vermelho / MP azul / demais ambar)
				const int32 PotionIndex = AoaRegInt(R, TEXT("index"), 0);
				const bool bHp = (PotionIndex >= 0 && PotionIndex <= 3) || PotionIndex == 70;
				const bool bMp = (PotionIndex >= 4 && PotionIndex <= 6) || PotionIndex == 71;
				if (bHp) { Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_pocao_hp.T_BS_Inv_Icones_Funcionais_pocao_hp"); }
				else if (bMp) { Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_pocao_mp.T_BS_Inv_Icones_Funcionais_pocao_mp"); }
				else { Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_pocao_ambar.T_BS_Inv_Icones_Funcionais_pocao_ambar"); }
				break;
			}
			case 13: case 15:
				O.PreviewCategory = EAoaItemPreviewCategory::Gem;
				Icon = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Slots_slot_grade.T_BS_Inv_Slots_slot_grade");
				break;
			default:
				O.PreviewCategory = EAoaItemPreviewCategory::Generic;
				break;
			}
			O.IconTexture = Icon;
			auto ReadAsset = [](const TSharedPtr<FJsonObject>& Obj, const FString& Field, FString& Dest)
			{
				FString Path;
				if (Obj.IsValid() && Obj->TryGetStringField(Field, Path) && Path.StartsWith(TEXT("/Game/")) &&
					!Path.Contains(TEXT("..")) && Path.Contains(TEXT("."))) { Dest = Path; }
			};
			ReadAsset(Visuals, FString::FromInt(Id), O.WorldMeshAsset);
			ReadAsset(R, TEXT("mesh"), O.WorldMeshAsset);
			ReadAsset(R, TEXT("icon"), O.IconTexture);
			ReadAsset(R, TEXT("appearanceMesh"), O.AppearanceAsset);
			if (!O.IsEquippable()) { O.MaxStack = FMath::Clamp(AoaRegInt(R, TEXT("maxStack"), O.MaxStack), 1, 255); }
			O.AttrMods.Attack = FMath::Clamp(AoaRegInt(R, TEXT("attack"), O.AttrMods.Attack), 0, 1000000);
			O.AttrMods.Defense = FMath::Clamp(AoaRegInt(R, TEXT("defenseBonus"), O.AttrMods.Defense), 0, 1000000);
			O.AttrMods.MaxHP = FMath::Clamp(AoaRegInt(R, TEXT("hpBonus"), O.AttrMods.MaxHP), 0, 1000000);
			O.AttrMods.MaxMana = FMath::Clamp(AoaRegInt(R, TEXT("manaBonus"), O.AttrMods.MaxMana), 0, 1000000);
			D.Add(O);
			++AoaOriginalLoadedCount;
		}
	}

	void AoaBuildBuiltinItems(TArray<FAoaItemDefinition>& D);

	// Astrario/CP-122: built-in UE definitions (Dragon armor/wings, set 102, original weapons, grades) are real
	// items of the game but had no MuServer id, so they could not travel through the server inventory stream
	// (249 x 16 rows use a 16-bit item id). Assign stable synthetic ids in the unused 61000+ range so the normal
	// item pipeline (GameServer/DataServer inventory, F3 31 stream, F3 32 preview) carries them unchanged.
	void AoaAssignSyntheticMuIds(TArray<FAoaItemDefinition>& All)
	{
		static const TMap<FString, int32> Explicit = {
			{ TEXT("aoa.dragon.elmo"), 61001 }, { TEXT("aoa.dragon.peitoral"), 61002 }, { TEXT("aoa.dragon.calca"), 61003 },
			{ TEXT("aoa.dragon.luvas"), 61004 }, { TEXT("aoa.dragon.botas"), 61005 }, { TEXT("aoa.dragon.asas"), 61006 },
			{ TEXT("aoa.set102.elmo"), 61011 }, { TEXT("aoa.set102.peitoral"), 61012 }, { TEXT("aoa.set102.calca"), 61013 },
			{ TEXT("aoa.set102.luvas"), 61014 }, { TEXT("aoa.set102.botas"), 61015 }, { TEXT("aoa.set102.asas"), 61016 },
			{ TEXT("aoa.orig.sword02"), 61021 }, { TEXT("aoa.orig.sword03"), 61022 }, { TEXT("aoa.orig.axe01"), 61023 },
			{ TEXT("aoa.orig.shield02"), 61024 }, { TEXT("aoa.orig.shield03"), 61025 },
			{ TEXT("aoa.espada.aco"), 61031 }, { TEXT("aoa.escudo.aco"), 61032 }, { TEXT("aoa.espada.mestre"), 61033 }
		};
		TSet<int32> Used;
		for (FAoaItemDefinition& Def : All)
		{
			if (Def.MuItemId >= 0) { Used.Add(Def.MuItemId); continue; }
			if (const int32* Fixed = Explicit.Find(Def.DefinitionId.ToString())) { Def.MuItemId = *Fixed; Used.Add(*Fixed); }
		}
		int32 NextGrade = 61040;
		int32 NextOther = 61100;
		for (FAoaItemDefinition& Def : All)
		{
			if (Def.MuItemId >= 0 || Def.EquipSlot == EAoaEquipmentSlot::None) { continue; }
			const FString Id = Def.DefinitionId.ToString();
			if (Id.StartsWith(TEXT("aoa.g")) && NextGrade < 61100)
			{
				while (Used.Contains(NextGrade)) { ++NextGrade; }
				Def.MuItemId = NextGrade; Used.Add(NextGrade); ++NextGrade;
			}
			else
			{
				while (Used.Contains(NextOther) && NextOther <= 65535) { ++NextOther; }
				if (NextOther <= 65535) { Def.MuItemId = NextOther; Used.Add(NextOther); ++NextOther; }
			}
		}
	}

	TArray<FAoaItemDefinition>& AoaMutableRegistry()
	{
		static TArray<FAoaItemDefinition> All;
		if (All.Num() == 0)
		{
			AoaBuildBuiltinItems(All);
			AoaAppendOriginalItems(All);
			AoaAssignSyntheticMuIds(All);
		}
		return All;
	}

void AoaBuildBuiltinItems(TArray<FAoaItemDefinition>& D)
{
	{
		FAoaItemDefinition Fragmento;      // 1x1 empilhavel
		Fragmento.DefinitionId = TEXT("aoa.frag.ardosia");
		Fragmento.DisplayName = NSLOCTEXT("AoaItems", "FragArdosia", "Fragmento de Ardosia");
		Fragmento.WidthCells = 1; Fragmento.HeightCells = 1; Fragmento.MaxStack = 20;
		Fragmento.bSellable = true; Fragmento.bDiscardable = true;
		Fragmento.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Slots_slot_grade.T_BS_Inv_Slots_slot_grade");
		Fragmento.WorldMeshAsset = TEXT("/Game/AgeOfAether/Items/Item_Crystal.Item_Crystal"); // Consolidacao: loot 3D real (Crystal v12)
		Fragmento.PreviewCategory = EAoaItemPreviewCategory::Gem;
		D.Add(Fragmento);
	// ---- U11: itens ORIGINAIS do acervo (BMD v10 Item/ convertidos para StaticMesh + textura original)
	auto AddOriginalItem = [&D](const TCHAR* Id, const TCHAR* Name, int32 W, int32 H, EAoaEquipmentSlot Slot, int32 ReqLevel, int32 Atk, int32 Def, int32 HP, const TCHAR* Mesh, const TCHAR* Icon)
	{
		FAoaItemDefinition O;
		O.DefinitionId = FName(Id);
		O.DisplayName = FText::FromString(Name);
		O.WidthCells = W; O.HeightCells = H; O.MaxStack = 1;
		O.EquipSlot = Slot; O.RequiredLevel = ReqLevel;
		O.AttrMods.Attack = Atk; O.AttrMods.Defense = Def; O.AttrMods.MaxHP = HP;
		O.bSellable = true; O.bDiscardable = true;
		O.AppearanceAsset = Mesh; O.WorldMeshAsset = Mesh; O.IconTexture = Icon;
		// Categoria visual derivada do tipo real do item original (arma/escudo).
		if (Slot == EAoaEquipmentSlot::Weapon)
		{
			O.PreviewCategory = FString(Id).Contains(TEXT("axe")) ? EAoaItemPreviewCategory::Axe : EAoaItemPreviewCategory::Sword;
		}
		else if (Slot == EAoaEquipmentSlot::Shield) { O.PreviewCategory = EAoaItemPreviewCategory::Shield; }
		D.Add(O);
	};
	AddOriginalItem(TEXT("aoa.orig.sword02"), TEXT("Sword02 - Espada Original"), 1, 3, EAoaEquipmentSlot::Weapon, 0, 8, 0, 0,
		TEXT("/Game/AgeOfAether/Equipment/Sword02/Sword02.Sword02"), TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_espada.T_BS_Inv_Equipamentos_espada"));
	AddOriginalItem(TEXT("aoa.orig.sword03"), TEXT("Sword03 - Espada Original"), 1, 3, EAoaEquipmentSlot::Weapon, 0, 9, 0, 0,
		TEXT("/Game/AgeOfAether/Equipment/Sword03/Sword03.Sword03"), TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_espada.T_BS_Inv_Equipamentos_espada"));
	AddOriginalItem(TEXT("aoa.orig.axe01"), TEXT("Axe01 - Machado Original"), 1, 3, EAoaEquipmentSlot::Weapon, 0, 11, 0, 0,
		TEXT("/Game/AgeOfAether/Equipment/Axe01/Axe01.Axe01"), TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_espada.T_BS_Inv_Equipamentos_espada"));
	AddOriginalItem(TEXT("aoa.orig.shield02"), TEXT("Shield02 - Escudo Original"), 2, 2, EAoaEquipmentSlot::Shield, 0, 0, 4, 15,
		TEXT("/Game/AgeOfAether/Equipment/Shield02/Shield02.Shield02"), TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_escudo.T_BS_Inv_Equipamentos_escudo"));
	AddOriginalItem(TEXT("aoa.orig.shield03"), TEXT("Shield03 - Escudo Original"), 2, 2, EAoaEquipmentSlot::Shield, 0, 0, 5, 10,
		TEXT("/Game/AgeOfAether/Equipment/Shield03/Shield03.Shield03"), TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_escudo.T_BS_Inv_Equipamentos_escudo"));


		FAoaItemDefinition Frasco;         // 1x1 empilhavel
		Frasco.DefinitionId = TEXT("aoa.frasco.resina");
		Frasco.DisplayName = NSLOCTEXT("AoaItems", "FrascoResina", "Frasco de Resina");
		Frasco.WidthCells = 1; Frasco.HeightCells = 1; Frasco.MaxStack = 10;
		Frasco.bSellable = true; Frasco.bDiscardable = true;
		Frasco.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_pocao_ambar.T_BS_Inv_Icones_Funcionais_pocao_ambar");
		Frasco.WorldMeshAsset = TEXT("/Game/AgeOfAether/Items/Item_Potion02.Item_Potion02"); // Consolidacao: loot 3D real (Potion02)
		Frasco.PreviewCategory = EAoaItemPreviewCategory::Potion;
		D.Add(Frasco);
		FAoaItemDefinition Ferramenta;     // 2x2 nao empilhavel (nao negociavel no comerciante: ECO-06)
		Ferramenta.DefinitionId = TEXT("aoa.ferramenta.runica");
		Ferramenta.DisplayName = NSLOCTEXT("AoaItems", "FerramentaRunica", "Ferramenta Runica");
		Ferramenta.WidthCells = 2; Ferramenta.HeightCells = 2; Ferramenta.MaxStack = 1;
		Ferramenta.bSellable = false; Ferramenta.bDiscardable = false; // item vinculado (nao negociavel, nao descartavel)
		Ferramenta.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_protecao.T_BS_Inv_Icones_Funcionais_protecao");
		Ferramenta.PreviewCategory = EAoaItemPreviewCategory::Generic;
		D.Add(Ferramenta);
		FAoaItemDefinition Placa;          // 2x3 nao empilhavel
		Placa.DefinitionId = TEXT("aoa.placa.ferro");
		Placa.DisplayName = NSLOCTEXT("AoaItems", "PlacaFerro", "Placa de Ferro");
		Placa.WidthCells = 2; Placa.HeightCells = 3; Placa.MaxStack = 1;
		Placa.bSellable = true; Placa.bDiscardable = true;
		Placa.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Slots_slot_grade.T_BS_Inv_Slots_slot_grade");
		Placa.WorldMeshAsset = TEXT("/Game/AgeOfAether/Items/Item_Gem01.Item_Gem01"); // Consolidacao: loot 3D real (Gem01; sem modelo de placa dedicado no acervo)
		Placa.PreviewCategory = EAoaItemPreviewCategory::Gem;
		D.Add(Placa);

		// ---- Equipamento (U05) — assets reais importados no R03-P (Sword01/Shield01)
		FAoaItemDefinition Espada;         // 1x3, Weapon, +8 Ataque
		Espada.DefinitionId = TEXT("aoa.espada.aco");
		Espada.DisplayName = NSLOCTEXT("AoaItems", "EspadaAco", "Espada de Aco");
		Espada.WidthCells = 1; Espada.HeightCells = 3; Espada.MaxStack = 1;
		Espada.EquipSlot = EAoaEquipmentSlot::Weapon; Espada.RequiredLevel = 0;
		Espada.AttrMods.Attack = 8;
		Espada.bSellable = true; Espada.bDiscardable = true;
		Espada.AppearanceAsset = TEXT("/Game/AgeOfAether/Equipment/Sword01/Sword01.Sword01");
		Espada.WorldMeshAsset = TEXT("/Game/AgeOfAether/Equipment/Sword01/Sword01.Sword01");
		Espada.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_espada.T_BS_Inv_Equipamentos_espada");
		Espada.PreviewCategory = EAoaItemPreviewCategory::Sword;
		D.Add(Espada);

		FAoaItemDefinition Escudo;         // 2x2, Shield, +4 Defesa +15 HP max
		Escudo.DefinitionId = TEXT("aoa.escudo.aco");
		Escudo.DisplayName = NSLOCTEXT("AoaItems", "EscudoAco", "Escudo de Aco");
		Escudo.WidthCells = 2; Escudo.HeightCells = 2; Escudo.MaxStack = 1;
		Escudo.EquipSlot = EAoaEquipmentSlot::Shield; Escudo.RequiredLevel = 0;
		Escudo.AttrMods.Defense = 4; Escudo.AttrMods.MaxHP = 15;
		Escudo.bSellable = true; Escudo.bDiscardable = true;
		Escudo.AppearanceAsset = TEXT("/Game/AgeOfAether/Equipment/Shield01/Shield01.Shield01");
		Escudo.WorldMeshAsset = TEXT("/Game/AgeOfAether/Equipment/Shield01/Shield01.Shield01");
		Escudo.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_escudo.T_BS_Inv_Equipamentos_escudo");
		Escudo.PreviewCategory = EAoaItemPreviewCategory::Shield;
		D.Add(Escudo);

		FAoaItemDefinition EspadaMestre;   // 1x3, Weapon, requisito de nivel 10 (teste negativo EQ-05)
		EspadaMestre.DefinitionId = TEXT("aoa.espada.mestre");
		EspadaMestre.DisplayName = NSLOCTEXT("AoaItems", "EspadaMestre", "Espada do Mestre");
		EspadaMestre.WidthCells = 1; EspadaMestre.HeightCells = 3; EspadaMestre.MaxStack = 1;
		EspadaMestre.EquipSlot = EAoaEquipmentSlot::Weapon; EspadaMestre.RequiredLevel = 10;
		EspadaMestre.AttrMods.Attack = 20; EspadaMestre.AttrMods.MaxMana = 10;
		EspadaMestre.bSellable = true; EspadaMestre.bDiscardable = true;
		EspadaMestre.AppearanceAsset = TEXT("/Game/AgeOfAether/Equipment/Sword01/Sword01.Sword01");
		EspadaMestre.WorldMeshAsset = TEXT("/Game/AgeOfAether/Equipment/Sword01/Sword01.Sword01");
		EspadaMestre.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_espada.T_BS_Inv_Equipamentos_espada");
		EspadaMestre.PreviewCategory = EAoaItemPreviewCategory::Sword;
		D.Add(EspadaMestre);

		FAoaItemDefinition Reliquia;       // 2x1 loot do monstro (U08)
		Reliquia.DefinitionId = TEXT("aoa.reliquia.monstro");
		Reliquia.DisplayName = NSLOCTEXT("AoaItems", "ReliquiaMonstro", "Reliquia do Monstro");
		Reliquia.WidthCells = 2; Reliquia.HeightCells = 1; Reliquia.MaxStack = 1;
		Reliquia.bSellable = true; Reliquia.bDiscardable = true;
		Reliquia.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Icones_Funcionais_ataque.T_BS_Inv_Icones_Funcionais_ataque");
		Reliquia.WorldMeshAsset = TEXT("/Game/AgeOfAether/Items/Item_AncientStatue.Item_AncientStatue"); // Consolidacao: loot 3D real (AncientStatue v12)
		Reliquia.PreviewCategory = EAoaItemPreviewCategory::Relic;
		D.Add(Reliquia);

		// ---- Consolidacao FASE 4: conjunto completo Blade Knight (set 102, acervo Data/Player v10) + asa Wing02
		FAoaItemDefinition Elmo102;
		Elmo102.DefinitionId = TEXT("aoa.set102.elmo");
		Elmo102.DisplayName = NSLOCTEXT("AoaItems", "Elmo102", "Elmo do Conjunto 102");
		Elmo102.WidthCells = 2; Elmo102.HeightCells = 2; Elmo102.MaxStack = 1;
		Elmo102.EquipSlot = EAoaEquipmentSlot::Helm; Elmo102.RequiredLevel = 0;
		Elmo102.AttrMods.Defense = 2; Elmo102.AttrMods.MaxHP = 5;
		Elmo102.bSellable = true; Elmo102.bDiscardable = true;
		Elmo102.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipHelm.PlayerHero_EquipHelm");
		Elmo102.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_elmo.T_BS_Inv_Equipamentos_elmo");
		Elmo102.PreviewCategory = EAoaItemPreviewCategory::Helm;
		D.Add(Elmo102);

		FAoaItemDefinition Peitoral102;
		Peitoral102.DefinitionId = TEXT("aoa.set102.peitoral");
		Peitoral102.DisplayName = NSLOCTEXT("AoaItems", "Peitoral102", "Peitoral do Conjunto 102");
		Peitoral102.WidthCells = 2; Peitoral102.HeightCells = 3; Peitoral102.MaxStack = 1;
		Peitoral102.EquipSlot = EAoaEquipmentSlot::Armor; Peitoral102.RequiredLevel = 0;
		Peitoral102.AttrMods.Defense = 8; Peitoral102.AttrMods.MaxHP = 20;
		Peitoral102.bSellable = true; Peitoral102.bDiscardable = true;
		Peitoral102.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipArmor.PlayerHero_EquipArmor");
		Peitoral102.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_armadura.T_BS_Inv_Equipamentos_armadura");
		Peitoral102.PreviewCategory = EAoaItemPreviewCategory::Armor;
		D.Add(Peitoral102);

		FAoaItemDefinition Calca102;
		Calca102.DefinitionId = TEXT("aoa.set102.calca");
		Calca102.DisplayName = NSLOCTEXT("AoaItems", "Calca102", "Calca do Conjunto 102");
		Calca102.WidthCells = 2; Calca102.HeightCells = 2; Calca102.MaxStack = 1;
		Calca102.EquipSlot = EAoaEquipmentSlot::Pants; Calca102.RequiredLevel = 0;
		Calca102.AttrMods.Defense = 4; Calca102.AttrMods.MaxHP = 10;
		Calca102.bSellable = true; Calca102.bDiscardable = true;
		Calca102.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipPant.PlayerHero_EquipPant");
		Calca102.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_calca.T_BS_Inv_Equipamentos_calca");
		Calca102.PreviewCategory = EAoaItemPreviewCategory::Pants;
		D.Add(Calca102);

		FAoaItemDefinition Luvas102;
		Luvas102.DefinitionId = TEXT("aoa.set102.luvas");
		Luvas102.DisplayName = NSLOCTEXT("AoaItems", "Luvas102", "Luvas do Conjunto 102");
		Luvas102.WidthCells = 1; Luvas102.HeightCells = 1; Luvas102.MaxStack = 1;
		Luvas102.EquipSlot = EAoaEquipmentSlot::Gloves; Luvas102.RequiredLevel = 0;
		Luvas102.AttrMods.Defense = 2; Luvas102.AttrMods.MaxHP = 5;
		Luvas102.bSellable = true; Luvas102.bDiscardable = true;
		Luvas102.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipGlove.PlayerHero_EquipGlove");
		Luvas102.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_luvas.T_BS_Inv_Equipamentos_luvas");
		Luvas102.PreviewCategory = EAoaItemPreviewCategory::Gloves;
		D.Add(Luvas102);

		FAoaItemDefinition Botas102;
		Botas102.DefinitionId = TEXT("aoa.set102.botas");
		Botas102.DisplayName = NSLOCTEXT("AoaItems", "Botas102", "Botas do Conjunto 102");
		Botas102.WidthCells = 1; Botas102.HeightCells = 2; Botas102.MaxStack = 1;
		Botas102.EquipSlot = EAoaEquipmentSlot::Boots; Botas102.RequiredLevel = 0;
		Botas102.AttrMods.Defense = 2; Botas102.AttrMods.MaxHP = 5;
		Botas102.bSellable = true; Botas102.bDiscardable = true;
		Botas102.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipBoot.PlayerHero_EquipBoot");
		Botas102.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_botas.T_BS_Inv_Equipamentos_botas");
		Botas102.PreviewCategory = EAoaItemPreviewCategory::Boots;
		D.Add(Botas102);

		FAoaItemDefinition Asas102;
		Asas102.DefinitionId = TEXT("aoa.set102.asas");
		Asas102.DisplayName = NSLOCTEXT("AoaItems", "Asas102", "Asas do Conjunto 102");
		Asas102.WidthCells = 2; Asas102.HeightCells = 2; Asas102.MaxStack = 1;
		Asas102.EquipSlot = EAoaEquipmentSlot::Wings; Asas102.RequiredLevel = 0;
		Asas102.AttrMods.Defense = 5; Asas102.AttrMods.MaxHP = 10; Asas102.AttrMods.Attack = 5;
		Asas102.bSellable = true; Asas102.bDiscardable = true;
		Asas102.AppearanceAsset = TEXT("/Game/AgeOfAether/Equipment/Wing02/Wing02.Wing02");
		Asas102.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_asas.T_BS_Inv_Equipamentos_asas");
		Asas102.PreviewCategory = EAoaItemPreviewCategory::Wings;
		D.Add(Asas102);

		// ---- UE-CP-104: armadura modular Dragon (5 pecas importadas de mapas/Personagem alfa omega/dragon)
		// Aparencia = SkeletalMeshes proprias (SK_Dragon_*) no esqueleto SK_Dragon_Skeleton com animacoes originais.
		FAoaItemDefinition DragonElmo;
		DragonElmo.DefinitionId = TEXT("aoa.dragon.elmo");
		DragonElmo.DisplayName = NSLOCTEXT("AoaItems", "DragonElmo", "Elmo de Dragao");
		DragonElmo.WidthCells = 2; DragonElmo.HeightCells = 2; DragonElmo.MaxStack = 1;
		DragonElmo.EquipSlot = EAoaEquipmentSlot::Helm; DragonElmo.RequiredLevel = 0;
		DragonElmo.AttrMods.Defense = 12; DragonElmo.AttrMods.MaxHP = 30;
		DragonElmo.bSellable = true; DragonElmo.bDiscardable = true;
		DragonElmo.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Helm.SK_Dragon_Helm");
		DragonElmo.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_elmo.T_BS_Inv_Equipamentos_elmo");
		DragonElmo.PreviewCategory = EAoaItemPreviewCategory::Helm;
		D.Add(DragonElmo);

		FAoaItemDefinition DragonPeitoral;
		DragonPeitoral.DefinitionId = TEXT("aoa.dragon.peitoral");
		DragonPeitoral.DisplayName = NSLOCTEXT("AoaItems", "DragonPeitoral", "Peitoral de Dragao");
		DragonPeitoral.WidthCells = 2; DragonPeitoral.HeightCells = 3; DragonPeitoral.MaxStack = 1;
		DragonPeitoral.EquipSlot = EAoaEquipmentSlot::Armor; DragonPeitoral.RequiredLevel = 0;
		DragonPeitoral.AttrMods.Defense = 30; DragonPeitoral.AttrMods.MaxHP = 80;
		DragonPeitoral.bSellable = true; DragonPeitoral.bDiscardable = true;
		DragonPeitoral.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Armor.SK_Dragon_Armor");
		DragonPeitoral.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_armadura.T_BS_Inv_Equipamentos_armadura");
		DragonPeitoral.PreviewCategory = EAoaItemPreviewCategory::Armor;
		D.Add(DragonPeitoral);

		FAoaItemDefinition DragonCalca;
		DragonCalca.DefinitionId = TEXT("aoa.dragon.calca");
		DragonCalca.DisplayName = NSLOCTEXT("AoaItems", "DragonCalca", "Calca de Dragao");
		DragonCalca.WidthCells = 2; DragonCalca.HeightCells = 2; DragonCalca.MaxStack = 1;
		DragonCalca.EquipSlot = EAoaEquipmentSlot::Pants; DragonCalca.RequiredLevel = 0;
		DragonCalca.AttrMods.Defense = 18; DragonCalca.AttrMods.MaxHP = 40;
		DragonCalca.bSellable = true; DragonCalca.bDiscardable = true;
		DragonCalca.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Pants.SK_Dragon_Pants");
		DragonCalca.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_calca.T_BS_Inv_Equipamentos_calca");
		DragonCalca.PreviewCategory = EAoaItemPreviewCategory::Pants;
		D.Add(DragonCalca);

		FAoaItemDefinition DragonLuvas;
		DragonLuvas.DefinitionId = TEXT("aoa.dragon.luvas");
		DragonLuvas.DisplayName = NSLOCTEXT("AoaItems", "DragonLuvas", "Luvas de Dragao");
		DragonLuvas.WidthCells = 1; DragonLuvas.HeightCells = 1; DragonLuvas.MaxStack = 1;
		DragonLuvas.EquipSlot = EAoaEquipmentSlot::Gloves; DragonLuvas.RequiredLevel = 0;
		DragonLuvas.AttrMods.Defense = 10; DragonLuvas.AttrMods.MaxHP = 20;
		DragonLuvas.bSellable = true; DragonLuvas.bDiscardable = true;
		DragonLuvas.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Gloves.SK_Dragon_Gloves");
		DragonLuvas.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_luvas.T_BS_Inv_Equipamentos_luvas");
		DragonLuvas.PreviewCategory = EAoaItemPreviewCategory::Gloves;
		D.Add(DragonLuvas);

		FAoaItemDefinition DragonBotas;
		DragonBotas.DefinitionId = TEXT("aoa.dragon.botas");
		DragonBotas.DisplayName = NSLOCTEXT("AoaItems", "DragonBotas", "Botas de Dragao");
		DragonBotas.WidthCells = 1; DragonBotas.HeightCells = 2; DragonBotas.MaxStack = 1;
		DragonBotas.EquipSlot = EAoaEquipmentSlot::Boots; DragonBotas.RequiredLevel = 0;
		DragonBotas.AttrMods.Defense = 10; DragonBotas.AttrMods.MaxHP = 20;
		DragonBotas.bSellable = true; DragonBotas.bDiscardable = true;
		DragonBotas.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/DragonArmor/SK_Dragon_Boots.SK_Dragon_Boots");
		DragonBotas.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_botas.T_BS_Inv_Equipamentos_botas");
		DragonBotas.PreviewCategory = EAoaItemPreviewCategory::Boots;
		D.Add(DragonBotas);

	// UE-CP-119: Asas de Dragao (mapas/Personagem alfa omega/Asa Dragon) - SK_Asas_Dragon + 8 animacoes proprias; venda no Hanzo por 1 zen
	FAoaItemDefinition DragonAsas;
	DragonAsas.DefinitionId = TEXT("aoa.dragon.asas");
	DragonAsas.DisplayName = NSLOCTEXT("AoaItems", "DragonAsas", "Asas de Dragao");
	DragonAsas.WidthCells = 2; DragonAsas.HeightCells = 2; DragonAsas.MaxStack = 1;
	DragonAsas.EquipSlot = EAoaEquipmentSlot::Wings; DragonAsas.RequiredLevel = 0;
	DragonAsas.AttrMods.Defense = 20; DragonAsas.AttrMods.MaxHP = 60; DragonAsas.AttrMods.Attack = 15;
	DragonAsas.bSellable = true; DragonAsas.bDiscardable = true;
	DragonAsas.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/DragonWings/SK_Asas_Dragon.SK_Asas_Dragon");
	DragonAsas.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_asas.T_BS_Inv_Equipamentos_asas");
	DragonAsas.PreviewCategory = EAoaItemPreviewCategory::Wings;
	D.Add(DragonAsas);

		// ---- P-UE-45 (CP-045): catalogo G1..G10 (10 graus x arma/armadura/acessorio = 30 pecas)
		// Reutiliza aparencias/malhas/icones originais ja importados; atributos seguem as faixas AoA 1-400.
		static const TCHAR* GradeNames[10] = {
			TEXT("Sementeira"), TEXT("Despertar"), TEXT("Aguas e Pedra"), TEXT("Torre e Deserto"), TEXT("Ceu e Corrupcao"),
			TEXT("Planalto Arcano"), TEXT("Refinaria e Fortalezas"), TEXT("Geleira e Serpentes"), TEXT("Pantano e Ruinas"), TEXT("Coroa") };
		static const TCHAR* WeaponMeshes[3] = {
			TEXT("/Game/AgeOfAether/Equipment/Sword02/Sword02.Sword02"),
			TEXT("/Game/AgeOfAether/Equipment/Sword03/Sword03.Sword03"),
			TEXT("/Game/AgeOfAether/Equipment/Axe01/Axe01.Axe01") };
		for (int32 G = 1; G <= UAoaBalanceLibrary::AoABandCount; ++G)
		{
			const int32 BandLevel = UAoaBalanceLibrary::GradeRequiredLevel(G);
			const float HpMul = UAoaBalanceLibrary::HPMultiplier(BandLevel);
			const float DmgMul = UAoaBalanceLibrary::DamageMultiplier(BandLevel);
			const float DefMul = UAoaBalanceLibrary::DefenseMultiplier(BandLevel);
			const TCHAR* GName = GradeNames[FMath::Clamp(G - 1, 0, 9)];

			FAoaItemDefinition Weapon;
			Weapon.DefinitionId = FName(*FString::Printf(TEXT("aoa.g%d.arma"), G));
			Weapon.DisplayName = FText::FromString(FString::Printf(TEXT("Arma G%d - %s"), G, GName));
			Weapon.WidthCells = 1; Weapon.HeightCells = 3; Weapon.MaxStack = 1;
			Weapon.EquipSlot = EAoaEquipmentSlot::Weapon;
			Weapon.RequiredLevel = BandLevel;
			Weapon.AttrMods.Attack = FMath::RoundToInt(8.0f * HpMul);
			Weapon.bSellable = true; Weapon.bDiscardable = true;
			Weapon.AppearanceAsset = WeaponMeshes[(G - 1) % 3];
			Weapon.WorldMeshAsset = Weapon.AppearanceAsset;
			Weapon.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_espada.T_BS_Inv_Equipamentos_espada");
			Weapon.PreviewCategory = ((G - 1) % 3 == 2) ? EAoaItemPreviewCategory::Axe : EAoaItemPreviewCategory::Sword;
			D.Add(Weapon);

			FAoaItemDefinition Armor;
			Armor.DefinitionId = FName(*FString::Printf(TEXT("aoa.g%d.armadura"), G));
			Armor.DisplayName = FText::FromString(FString::Printf(TEXT("Armadura G%d - %s"), G, GName));
			Armor.WidthCells = 2; Armor.HeightCells = 3; Armor.MaxStack = 1;
			Armor.EquipSlot = EAoaEquipmentSlot::Armor;
			Armor.RequiredLevel = BandLevel;
			Armor.AttrMods.Defense = FMath::RoundToInt(6.0f * DefMul);
			Armor.AttrMods.MaxHP = FMath::RoundToInt(20.0f * HpMul);
			Armor.bSellable = true; Armor.bDiscardable = true;
			Armor.AppearanceAsset = TEXT("/Game/AgeOfAether/Characters/PlayerHero/PlayerHero_EquipArmor.PlayerHero_EquipArmor");
			Armor.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_armadura.T_BS_Inv_Equipamentos_armadura");
			Armor.PreviewCategory = EAoaItemPreviewCategory::Armor;
			D.Add(Armor);

			FAoaItemDefinition Accessory;
			Accessory.DefinitionId = FName(*FString::Printf(TEXT("aoa.g%d.acessorio"), G));
			Accessory.DisplayName = FText::FromString(FString::Printf(TEXT("Acessorio G%d - %s"), G, GName));
			Accessory.WidthCells = 2; Accessory.HeightCells = 2; Accessory.MaxStack = 1;
			Accessory.EquipSlot = EAoaEquipmentSlot::Wings;
			Accessory.RequiredLevel = BandLevel;
			Accessory.AttrMods.Attack = FMath::RoundToInt(2.0f * DmgMul);
			Accessory.AttrMods.Defense = FMath::RoundToInt(3.0f * DefMul);
			Accessory.AttrMods.MaxHP = FMath::RoundToInt(10.0f * HpMul);
			Accessory.bSellable = true; Accessory.bDiscardable = true;
			Accessory.AppearanceAsset = TEXT("/Game/AgeOfAether/Equipment/Wing02/Wing02.Wing02");
			Accessory.WorldMeshAsset = Accessory.AppearanceAsset;
			Accessory.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Inv_Equipamentos_asas.T_BS_Inv_Equipamentos_asas");
			Accessory.PreviewCategory = EAoaItemPreviewCategory::Wings;
			D.Add(Accessory);
		}
	}
	// UE-CP-120: Tomos de Magias (1 por classe) - ao usar, o personagem aprende todas as magias da sua classe.
	// Vendidos pelo NPC Mestre das Magias (spell_shop em runtime.json).
	{
		static const TCHAR* TomeCodes[7] = { TEXT("dw"), TEXT("dk"), TEXT("fe"), TEXT("mg"), TEXT("dl"), TEXT("su"), TEXT("rf") };
		static const TCHAR* TomeNames[7] = {
			TEXT("Dark Wizard"), TEXT("Dark Knight"), TEXT("Fairy Elf"), TEXT("Magic Gladiator"),
			TEXT("Dark Lord"), TEXT("Summoner"), TEXT("Rage Fighter") };
		for (int32 TomeClass = 0; TomeClass < 7; ++TomeClass)
		{
			FAoaItemDefinition Tome;
			Tome.DefinitionId = FName(*FString::Printf(TEXT("aoa.tome.%s"), TomeCodes[TomeClass]));
			Tome.DisplayName = FText::FromString(FString::Printf(TEXT("Tomo de Magias: %s"), TomeNames[TomeClass]));
			Tome.WidthCells = 1; Tome.HeightCells = 1; Tome.MaxStack = 1;
			Tome.EquipSlot = EAoaEquipmentSlot::None; Tome.RequiredLevel = 0;
			Tome.bSellable = true; Tome.bDiscardable = true;
			Tome.IconTexture = TEXT("/Game/AgeOfAether/UI/BlackSteel/T_BS_Hud_Slots_e_Atalhos_newui_skill.T_BS_Hud_Slots_e_Atalhos_newui_skill");
			Tome.PreviewCategory = EAoaItemPreviewCategory::Relic;
			Tome.PreviewRarityTier = 2;
			D.Add(Tome);
		}
	}
}
} // namespace

const TArray<FAoaItemDefinition>& FAoaItemRegistry::GetDefaults()
{
	return AoaMutableRegistry();
}

void FAoaItemRegistry::ReloadFromConfig()
{
	TArray<FAoaItemDefinition>& All = AoaMutableRegistry();
	All.Reset();
	AoaOriginalLoadedCount = -1;
	AoaBuildBuiltinItems(All);
	AoaAppendOriginalItems(All);
	AoaAssignSyntheticMuIds(All);
}

FName FAoaItemRegistry::OriginalDefinitionId(int32 MuItemId)
{
	return FName(*FString::Printf(TEXT("mu.%d"), MuItemId));
}

int32 FAoaItemRegistry::GetOriginalItemCount()
{
	GetDefaults();
	return AoaOriginalLoadedCount;
}

const FAoaItemDefinition* FAoaItemRegistry::FindByMuId(int32 MuItemId)
{
	if (MuItemId < 0) { return nullptr; }
	for (const FAoaItemDefinition& Def : GetDefaults())
	{
		if (Def.MuItemId == MuItemId) { return &Def; }
	}
	return nullptr;
}

FName FAoaItemRegistry::SpellTomeDefinitionId(int32 ClassIndex)
{
	static const TCHAR* Ids[7] = { TEXT("aoa.tome.dw"), TEXT("aoa.tome.dk"), TEXT("aoa.tome.fe"), TEXT("aoa.tome.mg"), TEXT("aoa.tome.dl"), TEXT("aoa.tome.su"), TEXT("aoa.tome.rf") };
	return (ClassIndex >= 0 && ClassIndex < 7) ? FName(Ids[ClassIndex]) : NAME_None;
}

int32 FAoaItemRegistry::SpellTomeClassIndex(FName DefinitionId)
{
	for (int32 ClassIndex = 0; ClassIndex < 7; ++ClassIndex)
	{
		if (DefinitionId == SpellTomeDefinitionId(ClassIndex)) { return ClassIndex; }
	}
	return -1;
}

const FAoaItemDefinition* FAoaItemRegistry::Find(FName DefinitionId)
{
	for (const FAoaItemDefinition& Def : GetDefaults())
	{
		if (Def.DefinitionId == DefinitionId)
		{
			return &Def;
		}
	}
	return nullptr;
}

// ---------------------------------------------------------------- Componente
UAoaInventoryComponent::UAoaInventoryComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	Rows = BaseRows;
	CellMap.Init(FGuid(), GetCellCount());
}

bool UAoaInventoryComponent::SetRows(int32 NewRows)
{
	NewRows = FMath::Clamp(NewRows, BaseRows, MaxRows);
	if (NewRows == Rows) { return true; }
	if (NewRows < Rows)
	{
		for (const auto& Pair : Instances)
		{
			const FAoaItemInstance& Inst = Pair.Value;
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
			const int32 H = Def ? Def->HeightCells : 1;
			if (Inst.AnchorY + H > NewRows) { return false; }
		}
	}
	TArray<FGuid> NewCells;
	NewCells.Init(FGuid(), NewRows * GridSize);
	const int32 CopyRows = FMath::Min(Rows, NewRows);
	for (int32 Y = 0; Y < CopyRows; ++Y)
	{
		for (int32 X = 0; X < GridSize; ++X) { NewCells[Y * GridSize + X] = CellMap[Y * GridSize + X]; }
	}
	CellMap = MoveTemp(NewCells);
	Rows = NewRows;
	Commit();
	return true;
}

bool UAoaInventoryComponent::SetExtraRows(int32 ExtraRows)
{
	return SetRows(BaseRows + FMath::Clamp(ExtraRows, 0, MaxRows - BaseRows));
}

FAoaInventorySnapshot UAoaInventoryComponent::QuerySnapshot() const
{
	FAoaInventorySnapshot Snap;
	Snap.Revision = Revision;
	Snap.Items.Reserve(Instances.Num());
	for (const auto& Pair : Instances)
	{
		Snap.Items.Add(Pair.Value);
	}
	Snap.Items.Sort([](const FAoaItemInstance& A, const FAoaItemInstance& B) { return A.InstanceId.ToString() < B.InstanceId.ToString(); });
	return Snap;
}

const FAoaItemDefinition* UAoaInventoryComponent::ResolveDefinition(FName DefinitionId, FAoaInvResult& OutError) const
{
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefinitionId);
	if (!Def)
	{
		OutError = FAoaInvResult::MakeError(EAoaInvOp::InvalidDefinition, FString::Printf(TEXT("definicao inexistente: %s"), *DefinitionId.ToString()));
		return nullptr;
	}
	if (!Def->IsDimensionsValid())
	{
		OutError = FAoaInvResult::MakeError(EAoaInvOp::InvalidDimensions, TEXT("dimensoes invalidas na definicao"));
		return nullptr;
	}
	if (Def->MaxStack < 1)
	{
		OutError = FAoaInvResult::MakeError(EAoaInvOp::StackIncompatible, TEXT("MaxStack < 1"));
		return nullptr;
	}
	return Def;
}

bool UAoaInventoryComponent::FootprintFits(const FAoaItemDefinition& Def, int32 X, int32 Y, const FGuid& IgnoreInstance, FString& OutWhy) const
{
	if (X < 0 || Y < 0 || X + Def.WidthCells > GridSize || Y + Def.HeightCells > Rows)
	{
		OutWhy = TEXT("footprint fora dos limites da grade");
		return false;
	}
	for (int32 DY = 0; DY < Def.HeightCells; ++DY)
	{
		for (int32 DX = 0; DX < Def.WidthCells; ++DX)
		{
			const FGuid& Owner = CellMap[(Y + DY) * GridSize + (X + DX)];
			if (Owner.IsValid() && Owner != IgnoreInstance)
			{
				OutWhy = TEXT("sobreposicao com instancia existente");
				return false;
			}
		}
	}
	return true;
}

void UAoaInventoryComponent::Occupy(const FAoaItemInstance& Inst)
{
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Inst.DefinitionId);
	if (!Def) { return; }
	for (int32 DY = 0; DY < Def->HeightCells; ++DY)
	{
		for (int32 DX = 0; DX < Def->WidthCells; ++DX)
		{
			CellMap[(Inst.AnchorY + DY) * GridSize + (Inst.AnchorX + DX)] = Inst.InstanceId;
		}
	}
}

void UAoaInventoryComponent::Release(const FAoaItemInstance& Inst)
{
	for (FGuid& Cell : CellMap)
	{
		if (Cell == Inst.InstanceId)
		{
			Cell.Invalidate();
		}
	}
}

bool UAoaInventoryComponent::FindFirstFit(const FAoaItemDefinition& Def, int32& OutX, int32& OutY) const
{
	for (int32 Y = 0; Y <= Rows - Def.HeightCells; ++Y)
	{
		for (int32 X = 0; X <= GridSize - Def.WidthCells; ++X)
		{
			FString Why;
			if (FootprintFits(Def, X, Y, FGuid(), Why))
			{
				OutX = X; OutY = Y;
				return true;
			}
		}
	}
	return false;
}

void UAoaInventoryComponent::Commit()
{
	++Revision;
	OnInventoryChanged.Broadcast();
}

FAoaInvResult UAoaInventoryComponent::TryAdd(FName DefinitionId, int32 Quantity, int32 PreferredX, int32 PreferredY)
{
	FGuid TempId;
	return TryAdd(DefinitionId, Quantity, PreferredX, PreferredY, TempId);
}

FAoaInvResult UAoaInventoryComponent::TryAdd(FName DefinitionId, int32 Quantity, int32 PreferredX, int32 PreferredY, FGuid& OutInstanceId)
{
	OutInstanceId.Invalidate();
	FAoaInvResult Err;
	const FAoaItemDefinition* Def = ResolveDefinition(DefinitionId, Err);
	if (!Def) { return Err; }

	if (Quantity < 1) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("quantidade < 1")); }
	if (Def->IsStackable())
	{
		if (Quantity > Def->MaxStack) { return FAoaInvResult::MakeError(EAoaInvOp::StackOverflow, TEXT("quantidade > MaxStack")); }
	}
	else if (Quantity != 1)
	{
		return FAoaInvResult::MakeError(EAoaInvOp::StackIncompatible, TEXT("item nao empilhavel exige quantidade 1"));
	}

	int32 X = PreferredX, Y = PreferredY;
	if (PreferredX < 0 && PreferredY < 0)
	{
		// auto-posicao (first-fit) — apenas com AMBOS os sentinels -1
		if (!FindFirstFit(*Def, X, Y)) { return FAoaInvResult::MakeError(EAoaInvOp::NoSpace, TEXT("sem espaco para o footprint")); }
	}
	else if (PreferredX < 0 || PreferredY < 0)
	{
		// indice negativo explicito = erro (contrato INV-04)
		return FAoaInvResult::MakeError(EAoaInvOp::OutOfBounds, TEXT("indice negativo explicito"));
	}
	else
	{
		FString Why;
		if (!FootprintFits(*Def, X, Y, FGuid(), Why)) { return FAoaInvResult::MakeError(EAoaInvOp::OutOfBounds, Why); }
	}

	FAoaItemInstance Inst;
	Inst.InstanceId = FGuid::NewGuid();
	Inst.DefinitionId = DefinitionId;
	Inst.Quantity = Quantity;
	Inst.AnchorX = X;
	Inst.AnchorY = Y;
	Instances.Add(Inst.InstanceId, Inst);
	Occupy(Inst);
	OutInstanceId = Inst.InstanceId;
	Commit();
	return FAoaInvResult::MakeOk();
}

FAoaInvResult UAoaInventoryComponent::TryRemove(const FGuid& InstanceId, int32 Quantity)
{
	const FAoaItemInstance* Inst = Instances.Find(InstanceId);
	if (!Inst) { return FAoaInvResult::MakeError(EAoaInvOp::NotFound, TEXT("instancia inexistente")); }
	if (Quantity < 1) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("quantidade < 1")); }
	if (Quantity > Inst->Quantity) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("quantidade > atual")); }

	if (Quantity == Inst->Quantity)
	{
		FAoaItemInstance Copy = *Inst;
		Release(Copy);
		Instances.Remove(InstanceId);
	}
	else
	{
		FAoaItemInstance& Mutable = Instances[InstanceId];
		Mutable.Quantity -= Quantity;
	}
	Commit();
	return FAoaInvResult::MakeOk();
}

FAoaInvResult UAoaInventoryComponent::TryMove(const FGuid& InstanceId, int32 NewX, int32 NewY)
{
	const FAoaItemInstance* Found = Instances.Find(InstanceId);
	if (!Found) { return FAoaInvResult::MakeError(EAoaInvOp::NotFound, TEXT("instancia inexistente")); }
	FAoaItemInstance Inst = *Found;

	if (Inst.AnchorX == NewX && Inst.AnchorY == NewY)
	{
		return FAoaInvResult::MakeOk(); // no-op documentado (mesma posicao)
	}

	FAoaInvResult Dummy;
	const FAoaItemDefinition* Def = ResolveDefinition(Inst.DefinitionId, Dummy);
	if (!Def) { return Dummy; }

	FString Why;
	// valida ignorando o proprio footprint (move sobre celulas proprias permitido)
	if (!FootprintFits(*Def, NewX, NewY, InstanceId, Why))
	{
		if (Why.Contains(TEXT("fora dos limites"))) { return FAoaInvResult::MakeError(EAoaInvOp::OutOfBounds, Why); }
		return FAoaInvResult::MakeError(EAoaInvOp::Overlap, Why);
	}

	Release(Inst);                       // libera a ocupacao antiga ANTES de ocupar a nova
	Inst.AnchorX = NewX;
	Inst.AnchorY = NewY;
	Instances[InstanceId] = Inst;
	Occupy(Inst);
	Commit();
	return FAoaInvResult::MakeOk();
}

FAoaInvResult UAoaInventoryComponent::TrySplit(const FGuid& InstanceId, int32 Quantity, FGuid& OutNewInstanceId)
{
	OutNewInstanceId.Invalidate();
	const FAoaItemInstance* Found = Instances.Find(InstanceId);
	if (!Found) { return FAoaInvResult::MakeError(EAoaInvOp::NotFound, TEXT("instancia inexistente")); }
	FAoaItemInstance Src = *Found;

	FAoaInvResult Dummy;
	const FAoaItemDefinition* Def = ResolveDefinition(Src.DefinitionId, Dummy);
	if (!Def) { return Dummy; }
	if (!Def->IsStackable()) { return FAoaInvResult::MakeError(EAoaInvOp::StackIncompatible, TEXT("item nao empilhavel")); }
	if (Quantity < 1) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("split com quantidade < 1")); }
	if (Quantity >= Src.Quantity) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("split total (deve restar >= 1 na origem)")); }

	// nova instancia precisa de espaco proprio (atomicidade: validar antes de mutar)
	int32 NewX = -1, NewY = -1;
	if (!FindFirstFit(*Def, NewX, NewY))
	{
		return FAoaInvResult::MakeError(EAoaInvOp::NoSpace, TEXT("sem espaco para a nova pilha do split"));
	}

	FAoaItemInstance NewInst;
	NewInst.InstanceId = FGuid::NewGuid();
	NewInst.DefinitionId = Src.DefinitionId;
	NewInst.Quantity = Quantity;
	NewInst.AnchorX = NewX;
	NewInst.AnchorY = NewY;
	NewInst.Enhancement = Src.Enhancement;
	Instances[InstanceId].Quantity = Src.Quantity - Quantity;
	Instances.Add(NewInst.InstanceId, NewInst);
	Occupy(NewInst);
	OutNewInstanceId = NewInst.InstanceId;
	Commit();
	return FAoaInvResult::MakeOk();
}

FAoaInvResult UAoaInventoryComponent::TryMerge(const FGuid& SourceId, const FGuid& TargetId)
{
	if (SourceId == TargetId) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("merge na mesma instancia")); }
	const FAoaItemInstance* Src = Instances.Find(SourceId);
	const FAoaItemInstance* Dst = Instances.Find(TargetId);
	if (!Src || !Dst) { return FAoaInvResult::MakeError(EAoaInvOp::NotFound, TEXT("instancia inexistente")); }
	if (Src->DefinitionId != Dst->DefinitionId) { return FAoaInvResult::MakeError(EAoaInvOp::StackIncompatible, TEXT("definoes diferentes")); }

	FAoaInvResult Dummy;
	const FAoaItemDefinition* Def = ResolveDefinition(Src->DefinitionId, Dummy);
	if (!Def) { return Dummy; }
	if (!Def->IsStackable()) { return FAoaInvResult::MakeError(EAoaInvOp::StackIncompatible, TEXT("nao empilhavel")); }

	if (Src->Enhancement.HasInstanceOptions() || Dst->Enhancement.HasInstanceOptions())
	{
		return FAoaInvResult::MakeError(EAoaInvOp::StackIncompatible, TEXT("nao misture pilhas com opcoes individuais"));
	}
	const int32 Sum = Src->Quantity + Dst->Quantity;
	if (Sum > Def->MaxStack)
	{
		// DECISAO DE CONTRATO: merge parcial NAO e permitido — rejeicao explicita (INV-17)
		return FAoaInvResult::MakeError(EAoaInvOp::StackOverflow, FString::Printf(TEXT("soma %d > MaxStack %d (merge parcial nao suportado)"), Sum, Def->MaxStack));
	}

	Instances[TargetId].Quantity = Sum;
	FAoaItemInstance SrcCopy = *Src;
	Release(SrcCopy);
	Instances.Remove(SourceId);
	Commit();
	return FAoaInvResult::MakeOk();
}

bool UAoaInventoryComponent::IsCellOccupied(int32 X, int32 Y) const
{
	if (X < 0 || Y < 0 || X >= GridSize || Y >= Rows) { return false; }
	return CellMap[Y * GridSize + X].IsValid();
}

FGuid UAoaInventoryComponent::GetInstanceIdAt(int32 X, int32 Y) const
{
	if (X < 0 || Y < 0 || X >= GridSize || Y >= Rows) { return FGuid(); }
	return CellMap[Y * GridSize + X];
}

int32 UAoaInventoryComponent::GetOccupiedCellCount() const
{
	int32 Count = 0;
	for (const FGuid& Cell : CellMap) { if (Cell.IsValid()) { ++Count; } }
	return Count;
}

FString UAoaInventoryComponent::DebugDump() const
{
	FString Out = FString::Printf(TEXT("rev=%d instances=%d occupied=%d\n"), Revision, Instances.Num(), GetOccupiedCellCount());
	TArray<FGuid> Ids;
	Instances.GetKeys(Ids);
	Ids.Sort([](const FGuid& A, const FGuid& B) { return A.ToString() < B.ToString(); });
	for (const FGuid& Id : Ids)
	{
		const FAoaItemInstance& I = Instances[Id];
		Out += FString::Printf(TEXT("  %s def=%s qty=%d at(%d,%d)\n"), *Id.ToString(EGuidFormats::DigitsWithHyphens), *I.DefinitionId.ToString(), I.Quantity, I.AnchorX, I.AnchorY);
	}
	return Out;
}

// ---------------------------------------------------------------- Extensoes transacionais (U05-U08)
const FAoaItemInstance* UAoaInventoryComponent::FindById(const FGuid& InstanceId) const
{
	return Instances.Find(InstanceId);
}

int32 UAoaInventoryComponent::CountTotalQuantity(FName DefinitionId) const
{
	int32 Total = 0;
	for (const auto& Pair : Instances)
	{
		if (Pair.Value.DefinitionId == DefinitionId) { Total += Pair.Value.Quantity; }
	}
	return Total;
}

FAoaInventoryStateBackup UAoaInventoryComponent::BackupState() const
{
	FAoaInventoryStateBackup B;
	B.Instances = Instances;
	B.CellMap = CellMap;
	B.Revision = Revision;
	return B;
}

void UAoaInventoryComponent::RestoreState(const FAoaInventoryStateBackup& Backup)
{
	Instances = Backup.Instances;
	CellMap = Backup.CellMap;
	Revision = Backup.Revision;
}

void UAoaInventoryComponent::ResetForLoad()
{
	Instances.Empty();
	CellMap.Init(FGuid(), GetCellCount());
	Commit();
}

bool UAoaInventoryComponent::CanAddInstance(FName DefinitionId, FString& OutWhy) const
{
	FAoaInvResult Err;
	const FAoaItemDefinition* Def = ResolveDefinition(DefinitionId, Err);
	if (!Def) { OutWhy = Err.Detail; return false; }
	int32 X = 0, Y = 0;
	if (!FindFirstFit(*Def, X, Y)) { OutWhy = TEXT("sem espaco para o footprint da instancia"); return false; }
	return true;
}

bool UAoaInventoryComponent::BuildAddPlan(const FAoaItemDefinition& Def, int32 Quantity, TArray<FAddPlanStep>& OutPlan, FString& OutWhy) const
{
	OutPlan.Reset();
	if (Quantity < 1) { OutWhy = TEXT("quantidade < 1"); return false; }
	if (!Def.IsStackable())
	{
		if (Quantity != 1) { OutWhy = TEXT("item nao empilhavel exige quantidade 1"); return false; }
	}
	else if (Quantity > Def.MaxStack * GetCellCount())
	{
		OutWhy = TEXT("quantidade excede a capacidade total do inventario"); return false;
	}

	// copias de simulacao (nenhuma mutacao no estado real)
	TMap<FGuid, int32> SimQty;
	TArray<FGuid> Order;
	Order.Reserve(Instances.Num());
	for (const auto& Pair : Instances)
	{
		Order.Add(Pair.Key);
		SimQty.Add(Pair.Key, Pair.Value.Quantity);
	}
	Order.Sort([](const FGuid& A, const FGuid& B) { return A.ToString() < B.ToString(); });
	TArray<FGuid> SimCells = CellMap;

	auto SimFits = [this, &SimCells, &Def](int32 X, int32 Y) -> bool
	{
		if (X < 0 || Y < 0 || X + Def.WidthCells > GridSize || Y + Def.HeightCells > Rows) { return false; }
		for (int32 DY = 0; DY < Def.HeightCells; ++DY)
		{
			for (int32 DX = 0; DX < Def.WidthCells; ++DX)
			{
				if (SimCells[(Y + DY) * GridSize + (X + DX)].IsValid()) { return false; }
			}
		}
		return true;
	};

	int32 Remaining = Quantity;
	if (Def.IsStackable())
	{
		for (const FGuid& Id : Order)
		{
			if (Remaining <= 0) { break; }
			const FAoaItemInstance& Inst = Instances[Id];
			if (Inst.DefinitionId != Def.DefinitionId || Inst.Enhancement.HasInstanceOptions()) { continue; }
			const int32 Space = Def.MaxStack - SimQty[Id];
			if (Space <= 0) { continue; }
			const int32 Move = FMath::Min(Space, Remaining);
			FAddPlanStep Step;
			Step.bMerge = true; Step.ExistingId = Id; Step.Qty = Move;
			OutPlan.Add(Step);
			SimQty[Id] += Move;
			Remaining -= Move;
		}
	}

	int32 NextDummy = 1;
	while (Remaining > 0)
	{
		const int32 Chunk = Def.IsStackable() ? FMath::Min(Remaining, Def.MaxStack) : 1;
		bool bFound = false;
		int32 FX = 0, FY = 0;
		for (int32 Y = 0; Y <= Rows - Def.HeightCells && !bFound; ++Y)
		{
			for (int32 X = 0; X <= GridSize - Def.WidthCells && !bFound; ++X)
			{
				if (SimFits(X, Y)) { FX = X; FY = Y; bFound = true; }
			}
		}
		if (!bFound)
		{
			OutPlan.Reset();
			OutWhy = TEXT("sem espaco para o footprint (novas pilhas)");
			return false;
		}
		// ocupa na simulacao com um marcador valido
		const FGuid Marker(0, 0, 0, static_cast<uint32>(NextDummy++));
		for (int32 DY = 0; DY < Def.HeightCells; ++DY)
		{
			for (int32 DX = 0; DX < Def.WidthCells; ++DX)
			{
				SimCells[(FY + DY) * GridSize + (FX + DX)] = Marker;
			}
		}
		FAddPlanStep Step;
		Step.bMerge = false; Step.Qty = Chunk; Step.X = FX; Step.Y = FY;
		OutPlan.Add(Step);
		Remaining -= Chunk;
	}
	return true;
}

bool UAoaInventoryComponent::CanAddQuantity(FName DefinitionId, int32 Quantity, FString& OutWhy) const
{
	FAoaInvResult Err;
	const FAoaItemDefinition* Def = ResolveDefinition(DefinitionId, Err);
	if (!Def) { OutWhy = Err.Detail; return false; }
	TArray<FAddPlanStep> Plan;
	return BuildAddPlan(*Def, Quantity, Plan, OutWhy);
}

FAoaInvResult UAoaInventoryComponent::TryAddQuantity(FName DefinitionId, int32 Quantity, TArray<FGuid>& OutInstanceIds)
{
	OutInstanceIds.Reset();
	FAoaInvResult Err;
	const FAoaItemDefinition* Def = ResolveDefinition(DefinitionId, Err);
	if (!Def) { return Err; }
	if (Quantity < 1) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("quantidade < 1")); }
	if (!Def->IsStackable() && Quantity != 1) { return FAoaInvResult::MakeError(EAoaInvOp::StackIncompatible, TEXT("item nao empilhavel exige quantidade 1")); }

	TArray<FAddPlanStep> Plan;
	FString Why;
	if (!BuildAddPlan(*Def, Quantity, Plan, Why))
	{
		return FAoaInvResult::MakeError(EAoaInvOp::NoSpace, Why);
	}
	// commit de todas as etapas (plano ja validado; nenhuma falha esperada)
	for (const FAddPlanStep& Step : Plan)
	{
		if (Step.bMerge)
		{
			Instances[Step.ExistingId].Quantity += Step.Qty;
			OutInstanceIds.Add(Step.ExistingId);
		}
		else
		{
			FAoaItemInstance Inst;
			Inst.InstanceId = FGuid::NewGuid();
			Inst.DefinitionId = DefinitionId;
			Inst.Quantity = Step.Qty;
			Inst.AnchorX = Step.X;
			Inst.AnchorY = Step.Y;
			Instances.Add(Inst.InstanceId, Inst);
			Occupy(Inst);
			OutInstanceIds.Add(Inst.InstanceId);
		}
	}
	Commit();
	return FAoaInvResult::MakeOk();
}

FAoaInvResult UAoaInventoryComponent::TryAddWithId(FName DefinitionId, int32 Quantity, const FGuid& InInstanceId, int32 PreferredX, int32 PreferredY)
{
	return TryAddWithIdEx(DefinitionId, Quantity, InInstanceId, PreferredX, PreferredY, FAoaItemEnhancement());
}

FAoaInvResult UAoaInventoryComponent::TryAddWithIdEx(FName DefinitionId, int32 Quantity, const FGuid& InInstanceId, int32 PreferredX, int32 PreferredY, const FAoaItemEnhancement& Enhancement)
{
	if (!InInstanceId.IsValid()) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidRequest, TEXT("InstanceId invalido")); }
	if (Instances.Contains(InInstanceId)) { return FAoaInvResult::MakeError(EAoaInvOp::DuplicateInstance, TEXT("InstanceId ja existe no inventario")); }
	FAoaInvResult Err;
	const FAoaItemDefinition* Def = ResolveDefinition(DefinitionId, Err);
	if (!Def) { return Err; }
	if (Quantity < 1) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidQuantity, TEXT("quantidade < 1")); }
	if (Def->IsStackable() ? Quantity > Def->MaxStack : Quantity != 1)
	{
		return FAoaInvResult::MakeError(Def->IsStackable() ? EAoaInvOp::StackOverflow : EAoaInvOp::StackIncompatible, TEXT("quantidade invalida para a definicao"));
	}
	int32 X = PreferredX, Y = PreferredY;
	if (PreferredX < 0 && PreferredY < 0)
	{
		if (!FindFirstFit(*Def, X, Y)) { return FAoaInvResult::MakeError(EAoaInvOp::NoSpace, TEXT("sem espaco para o footprint")); }
	}
	else
	{
		FString Why;
		if (PreferredX < 0 || PreferredY < 0) { return FAoaInvResult::MakeError(EAoaInvOp::OutOfBounds, TEXT("indice negativo explicito")); }
		if (!FootprintFits(*Def, X, Y, FGuid(), Why)) { return FAoaInvResult::MakeError(EAoaInvOp::OutOfBounds, Why); }
	}
	FAoaItemInstance Inst;
	Inst.InstanceId = InInstanceId;
	Inst.DefinitionId = DefinitionId;
	Inst.Quantity = Quantity;
	Inst.AnchorX = X;
	Inst.AnchorY = Y;
	Inst.Enhancement = Enhancement;
	Instances.Add(Inst.InstanceId, Inst);
	Occupy(Inst);
	Commit();
	return FAoaInvResult::MakeOk();
}

FAoaInvResult UAoaInventoryComponent::TryAddEx(FName DefinitionId, const FAoaItemEnhancement& Enhancement, int32 PreferredX, int32 PreferredY, FGuid* OutInstanceId)
{
	if (OutInstanceId) { OutInstanceId->Invalidate(); }
	FAoaInvResult Err;
	const FAoaItemDefinition* Def = ResolveDefinition(DefinitionId, Err);
	if (!Def) { return Err; }
	if (Def->IsStackable()) { return FAoaInvResult::MakeError(EAoaInvOp::InvalidRequest, TEXT("TryAddEx exige item nao empilhavel")); }
	int32 X = PreferredX, Y = PreferredY;
	if (PreferredX < 0 && PreferredY < 0)
	{
		if (!FindFirstFit(*Def, X, Y)) { return FAoaInvResult::MakeError(EAoaInvOp::NoSpace, TEXT("sem espaco para o footprint")); }
	}
	else if (PreferredX < 0 || PreferredY < 0)
	{
		return FAoaInvResult::MakeError(EAoaInvOp::OutOfBounds, TEXT("indice negativo explicito"));
	}
	else
	{
		FString Why;
		if (!FootprintFits(*Def, X, Y, FGuid(), Why)) { return FAoaInvResult::MakeError(EAoaInvOp::OutOfBounds, Why); }
	}
	FAoaItemInstance Inst;
	Inst.InstanceId = FGuid::NewGuid();
	Inst.DefinitionId = DefinitionId;
	Inst.Quantity = 1;
	Inst.AnchorX = X;
	Inst.AnchorY = Y;
	Inst.Enhancement = Enhancement;
	Instances.Add(Inst.InstanceId, Inst);
	Occupy(Inst);
	if (OutInstanceId) { *OutInstanceId = Inst.InstanceId; }
	Commit();
	return FAoaInvResult::MakeOk();
}

bool UAoaInventoryComponent::UpdateEnhancement(const FGuid& InstanceId, const FAoaItemEnhancement& NewEnhancement)
{
	FAoaItemInstance* Inst = Instances.Find(InstanceId);
	if (!Inst) { return false; }
	Inst->Enhancement = NewEnhancement;
	Commit();
	return true;
}
