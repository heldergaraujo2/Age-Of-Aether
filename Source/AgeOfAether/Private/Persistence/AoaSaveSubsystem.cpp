#include "Persistence/AoaSaveSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Combat/AoaAttributeComponent.h"
#include "Progression/AoaProgressionComponent.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaEquipmentComponent.h"
#include "Items/AoaWalletComponent.h"
#include "Items/AoaItemTypes.h"
#include "Social/AoaSocialComponent.h"
#include "Events/AoaEventSubsystem.h"
#include "Trade/AoaTradeComponent.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonWriter.h"
#include "Serialization/JsonSerializer.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
	constexpr int64 MaxSafeGold = 1000000000000000LL; // 1e15 (precisao exata em double JSON)
	constexpr int64 MaxSafeXP = UAoaProgressionComponent::MaxStoredXP;

	bool GetIntField(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, int64& Out)
	{
		double D = 0.0;
		if (!Obj.IsValid() || !Obj->TryGetNumberField(Field, D)) { return false; }
		if (!FMath::IsFinite(D)) { return false; }
		if (FMath::Abs(D - FMath::RoundToDouble(D)) > 1e-6) { return false; }
		if (D < -9.0e15 || D > 9.0e15) { return false; }
		Out = static_cast<int64>(FMath::RoundToDouble(D));
		return true;
	}

	bool GetNumberField(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, double& Out)
	{
		if (!Obj.IsValid() || !Obj->TryGetNumberField(Field, Out) || !FMath::IsFinite(Out)) { return false; }
		return true;
	}

	FString GuidToStr(const FGuid& G) { return G.ToString(EGuidFormats::DigitsWithHyphens); }
	bool StrToGuid(const FString& S, FGuid& Out)
	{
		if (S.IsEmpty() || !FGuid::Parse(S, Out)) { return false; }
		return Out.IsValid();
	}

	TSharedPtr<FJsonObject> VecToJson(const FVector& V)
	{
		TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetNumberField(TEXT("x"), V.X); O->SetNumberField(TEXT("y"), V.Y); O->SetNumberField(TEXT("z"), V.Z);
		return O;
	}

	void WriteEnhToJson(const TSharedPtr<FJsonObject>& O, const FAoaItemEnhancement& E)
	{
		O->SetNumberField(TEXT("lvl"), E.UpgradeLevel);
		if (E.Luck != 0) { O->SetNumberField(TEXT("luck"), E.Luck); }
		if (E.AddOption != 0) { O->SetNumberField(TEXT("addopt"), E.AddOption); }
		if (E.HarmonyOption != 0) { O->SetNumberField(TEXT("harmony"), E.HarmonyOption); }
		if (E.ItemOptionEx != 0) { O->SetNumberField(TEXT("ex"), E.ItemOptionEx); }
		if (E.Skill != 0) { O->SetNumberField(TEXT("skill"), E.Skill); }
		if (E.Excellent != 0) { O->SetNumberField(TEXT("exc"), E.Excellent & 0x3F); }
		if (E.SetOption != 0) { O->SetNumberField(TEXT("setopt"), E.SetOption); }
		if (E.SocketBonus != 255) { O->SetNumberField(TEXT("sbonus"), E.SocketBonus); }
		bool bHasAnySocket = false;
		for (int32 i = 0; i < 5; ++i) { if (E.GetSocket(i) != 0xFF) { bHasAnySocket = true; break; } }
		if (bHasAnySocket)
		{
			TArray<TSharedPtr<FJsonValue>> SArr;
			for (int32 i = 0; i < 5; ++i) { SArr.Add(MakeShared<FJsonValueNumber>(static_cast<int32>(E.GetSocket(i)))); }
			O->SetArrayField(TEXT("sockets"), SArr);
		}
	}

	bool ParseEnhFromJson(const TSharedPtr<FJsonObject>& O, FAoaItemEnhancement& Out)
	{
		int64 V = 0;
		if (O->HasField(TEXT("lvl")))
		{
			if (!GetIntField(O, TEXT("lvl"), V) || V < 0 || V > 15) { return false; }
			Out.UpgradeLevel = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("luck")))
		{
			if (!GetIntField(O, TEXT("luck"), V) || V < 0 || V > 1) { return false; }
			Out.Luck = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("addopt")))
		{
			if (!GetIntField(O, TEXT("addopt"), V) || V < 0 || V > 7) { return false; }
			Out.AddOption = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("harmony")))
		{
			if (!GetIntField(O, TEXT("harmony"), V) || V < 0 || V > 255) { return false; }
			Out.HarmonyOption = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("ex")))
		{
			if (!GetIntField(O, TEXT("ex"), V) || V < 0 || V > 255) { return false; }
			Out.ItemOptionEx = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("skill")))
		{
			if (!GetIntField(O, TEXT("skill"), V) || V < 0 || V > 255) { return false; }
			Out.Skill = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("exc")))
		{
			if (!GetIntField(O, TEXT("exc"), V) || V < 0 || V > 63) { return false; }
			Out.Excellent = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("setopt")))
		{
			if (!GetIntField(O, TEXT("setopt"), V) || V < 0 || V > 255) { return false; }
			Out.SetOption = static_cast<int32>(V);
		}
		if (O->HasField(TEXT("sbonus")))
		{
			if (!GetIntField(O, TEXT("sbonus"), V) || V < 0 || V > 255) { return false; }
			Out.SocketBonus = static_cast<int32>(V);
		}
		const TArray<TSharedPtr<FJsonValue>>* SArr = nullptr;
		if (O->TryGetArrayField(TEXT("sockets"), SArr) && SArr)
		{
			if (SArr->Num() != 5) { return false; }
			Out.SocketOptions.Reset();
			for (const TSharedPtr<FJsonValue>& Sv : *SArr)
			{
				double D = 0.0;
				if (!Sv.IsValid() || !Sv->TryGetNumber(D) || D < 0 || D > 255 || FMath::Abs(D - FMath::RoundToDouble(D)) > 1e-6) { return false; }
				Out.SocketOptions.Add(static_cast<uint8>(FMath::RoundToInt(D)));
			}
		}
		return true;
	}

	struct FLoadItem { FGuid Guid; FName Def; int32 Qty = 1; int32 X = 0; int32 Y = 0; FAoaItemEnhancement Enh; };
	struct FLoadEquip { EAoaEquipmentSlot Slot = EAoaEquipmentSlot::None; FGuid Guid; FName Def; int32 Qty = 1; FAoaItemEnhancement Enh; };
	struct FLoadData
	{
		FAoaPrimaryAttrs Points;
		int32 Level = 1; int32 XPInLevel = 0; int64 TotalXP = 0; int64 Gold = 0;
		FVector Location = FVector::ZeroVector; bool bHasLocation = false;
		TArray<FLoadItem> Items; TArray<FLoadEquip> Equips;
	};

	bool ParseV1(const TSharedPtr<FJsonObject>& Root, FLoadData& Out, FString& Why)
	{
		const TSharedPtr<FJsonObject>* ProgObj = nullptr;
		const TSharedPtr<FJsonObject>* WalletObj = nullptr;
		const TSharedPtr<FJsonObject>* LocObj = nullptr;
		if (Root->TryGetObjectField(TEXT("progression"), ProgObj) && ProgObj && ProgObj->IsValid())
		{
			int64 Level = 0, XPIn = 0, TotalXP = 0;
			if (!GetIntField(*ProgObj, TEXT("level"), Level) || !GetIntField(*ProgObj, TEXT("xpInLevel"), XPIn) || !GetIntField(*ProgObj, TEXT("totalXP"), TotalXP)) { Why = TEXT("progression invalida"); return false; }
			if (Level < 1 || Level > 1000 || XPIn < 0 || XPIn > MAX_int32 || TotalXP < 0 || TotalXP > MaxSafeXP) { Why = TEXT("valores de progressao fora da faixa"); return false; }
			Out.Level = static_cast<int32>(Level); Out.XPInLevel = static_cast<int32>(XPIn); Out.TotalXP = TotalXP;
			const TArray<TSharedPtr<FJsonValue>>* Assigned = nullptr;
			if ((*ProgObj)->HasField(TEXT("assignedPoints")))
			{
				if (!(*ProgObj)->TryGetArrayField(TEXT("assignedPoints"), Assigned) || !Assigned || Assigned->Num() != 5)
				{ Why = TEXT("assignedPoints invalido"); return false; }
				int32* Values[] = { &Out.Points.Strength, &Out.Points.Dexterity, &Out.Points.Vitality, &Out.Points.Energy, &Out.Points.Leadership };
				for (int32 Index = 0; Index < 5; ++Index)
				{
					double Number = 0;
					const auto& Value = (*Assigned)[Index];
					if (!Value.IsValid() || !Value->TryGetNumber(Number) || !FMath::IsFinite(Number) ||
						Number < 0 || Number > 100000 || Number != FMath::RoundToDouble(Number))
					{ Why = TEXT("pontos invalidos"); return false; }
					*Values[Index] = static_cast<int32>(Number);
				}
			}
		}
		else { Why = TEXT("progression ausente"); return false; }
		if (Root->TryGetObjectField(TEXT("wallet"), WalletObj) && WalletObj && WalletObj->IsValid())
		{
			int64 Gold = -1;
			if (!GetIntField(*WalletObj, TEXT("balance"), Gold) || Gold < 0 || Gold > MaxSafeGold) { Why = TEXT("wallet invalida"); return false; }
			Out.Gold = Gold;
		}
		else { Why = TEXT("wallet ausente"); return false; }
		if (Root->TryGetObjectField(TEXT("location"), LocObj) && LocObj && LocObj->IsValid())
		{
			double X = 0, Y = 0, Z = 0;
			if (!GetNumberField(*LocObj, TEXT("x"), X) || !GetNumberField(*LocObj, TEXT("y"), Y) || !GetNumberField(*LocObj, TEXT("z"), Z)) { Why = TEXT("location invalida"); return false; }
			if (FMath::Abs(X) > 1.0e7 || FMath::Abs(Y) > 1.0e7 || FMath::Abs(Z) > 1.0e7) { Why = TEXT("location fora da faixa"); return false; }
			Out.Location = FVector(X, Y, Z); Out.bHasLocation = true;
		}
		const TArray<TSharedPtr<FJsonValue>>* InvArr = nullptr;
		if (Root->TryGetArrayField(TEXT("inventory"), InvArr) && InvArr)
		{
			for (const TSharedPtr<FJsonValue>& V : *InvArr)
			{
				const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
				if (!O.IsValid()) { Why = TEXT("item de inventario invalido"); return false; }
				FString GuidStr, DefStr;
				int64 Qty = 0, X = 0, Y = 0;
				if (!O->TryGetStringField(TEXT("guid"), GuidStr) || !O->TryGetStringField(TEXT("def"), DefStr)) { Why = TEXT("item sem guid/def"); return false; }
				FLoadItem It;
				if (!StrToGuid(GuidStr, It.Guid)) { Why = TEXT("guid de item invalido"); return false; }
				It.Def = FName(*DefStr);
				if (!FAoaItemRegistry::Find(It.Def)) { Why = FString::Printf(TEXT("definicao desconhecida: %s"), *DefStr); return false; }
				if (!GetIntField(O, TEXT("qty"), Qty) || !GetIntField(O, TEXT("x"), X) || !GetIntField(O, TEXT("y"), Y)) { Why = TEXT("item com campos numericos invalidos"); return false; }
				if (Qty < 1 || X < 0 || Y < 0 || X > 7 || Y > 7) { Why = TEXT("item com qty/ancora fora da faixa"); return false; }
				It.Qty = static_cast<int32>(Qty); It.X = static_cast<int32>(X); It.Y = static_cast<int32>(Y);
				if (!ParseEnhFromJson(O, It.Enh)) { Why = TEXT("item com aprimoramento invalido"); return false; }
				Out.Items.Add(It);
			}
		}
		const TArray<TSharedPtr<FJsonValue>>* EqArr = nullptr;
		if (Root->TryGetArrayField(TEXT("equipment"), EqArr) && EqArr)
		{
			for (const TSharedPtr<FJsonValue>& V : *EqArr)
			{
				const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
				if (!O.IsValid()) { Why = TEXT("entrada de equipamento invalida"); return false; }
				FString GuidStr, DefStr; int64 Slot = 0, Qty = 0;
				if (!O->TryGetStringField(TEXT("guid"), GuidStr) || !O->TryGetStringField(TEXT("def"), DefStr)) { Why = TEXT("equipamento sem guid/def"); return false; }
				if (!GetIntField(O, TEXT("slot"), Slot) || !GetIntField(O, TEXT("qty"), Qty)) { Why = TEXT("equipamento sem slot/qty"); return false; }
				FLoadEquip Eq;
				if (!StrToGuid(GuidStr, Eq.Guid)) { Why = TEXT("guid de equipamento invalido"); return false; }
				if (Slot < (int64)EAoaEquipmentSlot::Weapon || Slot > (int64)EAoaEquipmentSlot::Wings) { Why = TEXT("slot de equipamento invalido"); return false; }
				Eq.Slot = static_cast<EAoaEquipmentSlot>(Slot); Eq.Def = FName(*DefStr); Eq.Qty = static_cast<int32>(Qty);
				if (Qty != 1) { Why = TEXT("equipamento deve ter quantidade 1"); return false; }
				if (!ParseEnhFromJson(O, Eq.Enh)) { Why = TEXT("equipamento com aprimoramento invalido"); return false; }
				Out.Equips.Add(Eq);
			}
		}
		return true;
	}

	bool ValidateLoadData(const FLoadData& D, FString& Why)
	{
		if (D.Level < 1 || D.XPInLevel < 0 || D.TotalXP < 0) { Why = TEXT("progressao invalida"); return false; }
		if (D.Gold < 0 || D.Gold > MaxSafeGold) { Why = TEXT("ouro invalido"); return false; }
		TArray<bool> Occ; Occ.Init(false, UAoaInventoryComponent::CellCount);
		TSet<FGuid> Guids;
		for (const FLoadItem& It : D.Items)
		{
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(It.Def);
			if (!Def) { Why = FString::Printf(TEXT("definicao desconhecida: %s"), *It.Def.ToString()); return false; }
			if (Guids.Contains(It.Guid)) { Why = TEXT("guid duplicado no inventario"); return false; }
			Guids.Add(It.Guid);
			if (It.Qty < 1 || It.Qty > FMath::Max(1, Def->MaxStack)) { Why = TEXT("quantidade invalida para a definicao"); return false; }
			if (!Def->IsDimensionsValid() || It.X < 0 || It.Y < 0 || It.X + Def->WidthCells > UAoaInventoryComponent::GridSize || It.Y + Def->HeightCells > UAoaInventoryComponent::GridSize) { Why = TEXT("footprint fora dos limites 8x8"); return false; }
			for (int32 Y = It.Y; Y < It.Y + Def->HeightCells; ++Y)
			{
				for (int32 X = It.X; X < It.X + Def->WidthCells; ++X)
				{
					const int32 Idx = Y * UAoaInventoryComponent::GridSize + X;
					if (Occ[Idx]) { Why = TEXT("itens sobrepostos no inventario"); return false; }
					Occ[Idx] = true;
				}
			}
		}
		TSet<int32> Slots;
		for (const FLoadEquip& Eq : D.Equips)
		{
			const FAoaItemDefinition* Def = FAoaItemRegistry::Find(Eq.Def);
			if (!Def) { Why = FString::Printf(TEXT("definicao de equipamento desconhecida: %s"), *Eq.Def.ToString()); return false; }
			if (!Def->IsEquippable() || Def->EquipSlot != Eq.Slot) { Why = TEXT("item incompativel com o slot equipado"); return false; }
			if (Def->RequiredLevel > D.Level) { Why = TEXT("requisito de nivel do equipamento nao atendido"); return false; }
			if (Slots.Contains((int32)Eq.Slot)) { Why = TEXT("slot de equipamento duplicado"); return false; }
			Slots.Add((int32)Eq.Slot);
			if (Guids.Contains(Eq.Guid)) { Why = TEXT("guid de equipamento duplicado"); return false; }
			Guids.Add(Eq.Guid);
		}
		return true;
	}
}

namespace
{
	struct FLoadExt
	{
		FAoaSocialBackup Social;
		FAoaEventsPersistBackup Events;
		TArray<FAoaSecureTradeHistoryEntry> TradeHistory;
		bool bHasSocial = false;
	};

	bool ParseMemberArray(const TSharedPtr<FJsonObject>& Obj, const TCHAR* Field, TArray<FAoaSocialMember>& Out, FString& Why)
	{
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!Obj.IsValid() || !Obj->TryGetArrayField(Field, Arr) || !Arr) { return true; }
		for (const TSharedPtr<FJsonValue>& V : *Arr)
		{
			const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
			if (!O.IsValid()) { Why = FString::Printf(TEXT("%s: entrada invalida"), Field); return false; }
			FString Name; int64 Level = 1; bool bOnline = true;
			if (!O->TryGetStringField(TEXT("name"), Name) || !GetIntField(O, TEXT("level"), Level)) { Why = FString::Printf(TEXT("%s: name/level ausente"), Field); return false; }
			O->TryGetBoolField(TEXT("online"), bOnline);
			FAoaSocialMember M; M.Name = Name; M.Level = static_cast<int32>(Level); M.bOnline = bOnline; Out.Add(M);
		}
		return true;
	}

	bool ParseExtV2(const TSharedPtr<FJsonObject>& Root, FLoadExt& Ext, FString& Why)
	{
		// ---- social
		const TSharedPtr<FJsonObject>* SocObj = nullptr;
		if (Root->TryGetObjectField(TEXT("social"), SocObj) && SocObj && SocObj->IsValid())
		{
			Ext.bHasSocial = true;
			const TSharedPtr<FJsonObject>& S = *SocObj;
			if (!S->TryGetStringField(TEXT("playerName"), Ext.Social.PlayerName)) { Why = TEXT("social.playerName ausente"); return false; }
			int64 NextSeq = 1;
			if (S->HasField(TEXT("nextSeq"))) { if (!GetIntField(S, TEXT("nextSeq"), NextSeq) || NextSeq < 1) { Why = TEXT("social.nextSeq invalido"); return false; } }
			Ext.Social.NextSeq = NextSeq;
			const TArray<TSharedPtr<FJsonValue>>* UnreadArr = nullptr;
			if (S->TryGetArrayField(TEXT("unread"), UnreadArr) && UnreadArr)
			{
				for (const TSharedPtr<FJsonValue>& V : *UnreadArr)
				{
					double D = 0; if (!V.IsValid() || !V->TryGetNumber(D) || !FMath::IsFinite(D) || D < 0) { Why = TEXT("social.unread invalido"); return false; }
					Ext.Social.Unread.Add(FMath::RoundToInt(D));
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* IgnArr = nullptr;
			if (S->TryGetArrayField(TEXT("ignored"), IgnArr) && IgnArr)
			{
				for (const TSharedPtr<FJsonValue>& V : *IgnArr) { FString N; if (!V.IsValid() || !V->TryGetString(N)) { Why = TEXT("social.ignored invalido"); return false; } Ext.Social.IgnoredPlayers.Add(N); }
			}
			if (!ParseMemberArray(S, TEXT("friends"), Ext.Social.Friends, Why)) { return false; }
			const TSharedPtr<FJsonObject>* PartyObj = nullptr;
			if (S->TryGetObjectField(TEXT("party"), PartyObj) && PartyObj && PartyObj->IsValid())
			{
				if (!(*PartyObj)->TryGetStringField(TEXT("leader"), Ext.Social.PartyLeader)) { Ext.Social.PartyLeader.Empty(); }
				if (!ParseMemberArray(*PartyObj, TEXT("members"), Ext.Social.PartyMembers, Why)) { return false; }
				if (!ParseMemberArray(*PartyObj, TEXT("invites"), Ext.Social.PartyInvites, Why)) { return false; }
			}
			const TSharedPtr<FJsonObject>* GuildObj = nullptr;
			if (S->TryGetObjectField(TEXT("guild"), GuildObj) && GuildObj && GuildObj->IsValid())
			{
				if (!(*GuildObj)->TryGetStringField(TEXT("name"), Ext.Social.GuildName)) { Ext.Social.GuildName.Empty(); }
				if (!ParseMemberArray(*GuildObj, TEXT("invites"), Ext.Social.GuildInvites, Why)) { return false; }
				// UE-CP-102: marca 8x8 (hex 64) e relacoes de guilda (aliados/rivais/pendentes)
				FString MarkHex;
				if ((*GuildObj)->TryGetStringField(TEXT("mark"), MarkHex) && !MarkHex.IsEmpty()) { AoaGuildWire::HexToMark(MarkHex, Ext.Social.GuildMark); }
				auto ParseRelations = [&Why](const TSharedPtr<FJsonObject>& GO, const TCHAR* Field, TArray<FAoaGuildRelation>& Out) -> bool
				{
					const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
					if (!GO.IsValid() || !GO->TryGetArrayField(Field, Arr) || !Arr) { return true; }
					for (const TSharedPtr<FJsonValue>& V : *Arr)
					{
						const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
						if (!O.IsValid()) { Why = FString::Printf(TEXT("social.guild.%s invalido"), Field); return false; }
						FAoaGuildRelation R; int64 Members = 0;
						if (!O->TryGetStringField(TEXT("name"), R.Name)) { Why = FString::Printf(TEXT("social.guild.%s sem name"), Field); return false; }
						if (O->HasField(TEXT("members")) && (!GetIntField(O, TEXT("members"), Members) || Members < 0)) { Why = FString::Printf(TEXT("social.guild.%s.members invalido"), Field); return false; }
						R.Members = static_cast<int32>(Members);
						O->TryGetBoolField(TEXT("pending"), R.bPending);
						Out.Add(R);
					}
					return true;
				};
				if (!ParseRelations(*GuildObj, TEXT("allies"), Ext.Social.GuildAllies)) { return false; }
				if (!ParseRelations(*GuildObj, TEXT("rivals"), Ext.Social.GuildRivals)) { return false; }
				if (!ParseRelations(*GuildObj, TEXT("pending"), Ext.Social.GuildRelationsPending)) { return false; }
				const TArray<TSharedPtr<FJsonValue>>* GMArr = nullptr;
				if ((*GuildObj)->TryGetArrayField(TEXT("members"), GMArr) && GMArr)
				{
					for (const TSharedPtr<FJsonValue>& V : *GMArr)
					{
						const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
						if (!O.IsValid()) { Why = TEXT("social.guild.members invalido"); return false; }
						FString Name; int64 Level = 1, Rank = 0; bool bOnline = true;
						if (!O->TryGetStringField(TEXT("name"), Name) || !GetIntField(O, TEXT("level"), Level) || !GetIntField(O, TEXT("rank"), Rank)) { Why = TEXT("social.guild.member campos ausentes"); return false; }
						O->TryGetBoolField(TEXT("online"), bOnline);
						if (Rank < 0 || Rank > 2) { Why = TEXT("social.guild.rank invalido"); return false; }
						FAoaGuildMember M; M.Name = Name; M.Level = static_cast<int32>(Level); M.bOnline = bOnline; M.Rank = static_cast<EAoaGuildRank>(Rank); Ext.Social.GuildMembers.Add(M);
					}
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* RankArr = nullptr;
			if (S->TryGetArrayField(TEXT("ranking"), RankArr) && RankArr)
			{
				for (const TSharedPtr<FJsonValue>& V : *RankArr)
				{
					const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
					if (!O.IsValid()) { Why = TEXT("social.ranking invalido"); return false; }
					FString Name; int64 Level = 1, XP = 0, Score = 0;
					if (!O->TryGetStringField(TEXT("name"), Name) || !GetIntField(O, TEXT("level"), Level) || !GetIntField(O, TEXT("xp"), XP) || !GetIntField(O, TEXT("score"), Score)) { Why = TEXT("social.ranking campos ausentes"); return false; }
					if (Level < 1 || XP < 0 || Score < 0) { Why = TEXT("social.ranking valores invalidos"); return false; }
					FAoaRankingEntry E; E.Name = Name; E.Level = static_cast<int32>(Level); E.XP = static_cast<int32>(XP); E.Score = static_cast<int32>(Score); Ext.Social.Ranking.Add(E);
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* ChatArr = nullptr;
			if (S->TryGetArrayField(TEXT("chat"), ChatArr) && ChatArr)
			{
				for (const TSharedPtr<FJsonValue>& V : *ChatArr)
				{
					const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
					if (!O.IsValid()) { Why = TEXT("social.chat invalido"); return false; }
					int64 Seq = 0, Channel = 0; double Time = 0.0;
					FAoaChatMessage M;
					if (!O->TryGetStringField(TEXT("sender"), M.Sender) || !O->TryGetStringField(TEXT("text"), M.Text)) { Why = TEXT("social.chat sem sender/text"); return false; }
					if (!GetIntField(O, TEXT("seq"), Seq) || !GetIntField(O, TEXT("channel"), Channel)) { Why = TEXT("social.chat sem seq/channel"); return false; }
					if (!GetNumberField(O, TEXT("time"), Time)) { Time = 0.0; }
					if (Channel < 0 || Channel >= (int64)EAoaChatChannel::Count) { Why = TEXT("social.chat canal invalido"); return false; }
					O->TryGetStringField(TEXT("target"), M.Target);
					M.Seq = Seq; M.Channel = static_cast<EAoaChatChannel>(Channel); M.TimeSeconds = Time;
					Ext.Social.ChatLog.Add(M);
				}
			}
		}
		// ---- events
		const TSharedPtr<FJsonObject>* EvObj = nullptr;
		if (Root->TryGetObjectField(TEXT("events"), EvObj) && EvObj && EvObj->IsValid())
		{
			const TSharedPtr<FJsonObject>* CdObj = nullptr;
			if ((*EvObj)->TryGetObjectField(TEXT("cooldowns"), CdObj) && CdObj && CdObj->IsValid())
			{
				for (const auto& Pair : (*CdObj)->Values)
				{
					double Until = 0.0;
					if (!Pair.Value.IsValid() || !Pair.Value->TryGetNumber(Until) || !FMath::IsFinite(Until) || Until < -1.0) { Why = FString::Printf(TEXT("events.cooldown invalido (%s)"), *FString(Pair.Key)); return false; }
					Ext.Events.Cooldowns.Add(FName(*Pair.Key), Until);
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* LbArr = nullptr;
			if ((*EvObj)->TryGetArrayField(TEXT("leaderboard"), LbArr) && LbArr)
			{
				for (const TSharedPtr<FJsonValue>& V : *LbArr)
				{
					const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
					if (!O.IsValid()) { Why = TEXT("events.leaderboard invalido"); return false; }
					FString EventId, Name; int64 Kills = 0, Score = 0, Occ = 0; double Time = 0.0;
					if (!O->TryGetStringField(TEXT("eventId"), EventId) || !O->TryGetStringField(TEXT("name"), Name) || !GetIntField(O, TEXT("kills"), Kills) || !GetIntField(O, TEXT("score"), Score) || !GetIntField(O, TEXT("occurrence"), Occ) || !GetNumberField(O, TEXT("time"), Time)) { Why = TEXT("events.leaderboard campos invalidos"); return false; }
					if (EventId.IsEmpty() || Name.IsEmpty() || Kills < 0 || Score < 0 || Time < 0) { Why = TEXT("events.leaderboard valores invalidos"); return false; }
					FAoaEventLeaderboardEntry E; E.EventId = FName(*EventId); E.Name = Name; E.Kills = static_cast<int32>(Kills); E.Score = static_cast<int32>(Score); E.Occurrence = static_cast<int32>(Occ); E.TimeSeconds = Time; Ext.Events.Leaderboard.Add(E);
				}
			}
			const TArray<TSharedPtr<FJsonValue>>* PendArr = nullptr;
			if ((*EvObj)->TryGetArrayField(TEXT("pending"), PendArr) && PendArr)
			{
				for (const TSharedPtr<FJsonValue>& V : *PendArr)
				{
					const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
					if (!O.IsValid()) { Why = TEXT("events.pending invalido"); return false; }
					FString EventId, ItemId; int64 Gold = 0, Qty = 0;
					if (!O->TryGetStringField(TEXT("eventId"), EventId) || !GetIntField(O, TEXT("gold"), Gold) || !GetIntField(O, TEXT("qty"), Qty)) { Why = TEXT("events.pending campos invalidos"); return false; }
					O->TryGetStringField(TEXT("itemId"), ItemId);
					if (EventId.IsEmpty() || Gold < 0 || Gold > MaxSafeGold || Qty < 0) { Why = TEXT("events.pending valores invalidos"); return false; }
					FName ItemName = ItemId.IsEmpty() ? NAME_None : FName(*ItemId);
					if (Qty > 0 && !FAoaItemRegistry::Find(ItemName)) { Why = TEXT("events.pending item desconhecido"); return false; }
					FAoaPendingReward P; P.Gold = Gold; P.ItemId = ItemName; P.ItemQty = static_cast<int32>(Qty); Ext.Events.PendingRewards.Add(FName(*EventId), P);
				}
			}
		}
		// ---- trade (historico)
		const TSharedPtr<FJsonObject>* TrObj = nullptr;
		if (Root->TryGetObjectField(TEXT("trade"), TrObj) && TrObj && TrObj->IsValid())
		{
			const TArray<TSharedPtr<FJsonValue>>* HistArr = nullptr;
			if ((*TrObj)->TryGetArrayField(TEXT("history"), HistArr) && HistArr)
			{
				for (const TSharedPtr<FJsonValue>& V : *HistArr)
				{
					const TSharedPtr<FJsonObject> O = V.IsValid() ? V->AsObject() : nullptr;
					if (!O.IsValid()) { Why = TEXT("trade.history invalido"); return false; }
					FString GuidStr, Partner, Summary;
					if (!O->TryGetStringField(TEXT("opId"), GuidStr) || !O->TryGetStringField(TEXT("partner"), Partner) || !O->TryGetStringField(TEXT("summary"), Summary)) { Why = TEXT("trade.history campos ausentes"); return false; }
					FGuid Guid; if (!StrToGuid(GuidStr, Guid)) { Why = TEXT("trade.history opId invalido"); return false; }
					FAoaSecureTradeHistoryEntry H; H.OpId = Guid; H.PartnerName = Partner; H.Summary = Summary; Ext.TradeHistory.Add(H);
				}
			}
		}
		return true;
	}

	TSharedPtr<FJsonObject> MemberToJson(const FAoaSocialMember& M)
	{
		TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("name"), M.Name); O->SetNumberField(TEXT("level"), M.Level); O->SetBoolField(TEXT("online"), M.bOnline);
		return O;
	}
}

FString UAoaSaveSubsystem::GetSaveDirectory() const
{
	if (!DirectoryOverride.IsEmpty()) { return DirectoryOverride; }
	return FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"));
}

FString UAoaSaveSubsystem::GetSlotPath(const FString& Slot) const
{
	return FPaths::Combine(GetSaveDirectory(), Slot + TEXT(".json"));
}

bool UAoaSaveSubsystem::IsValidSlot(const FString& Slot) const
{
	if (Slot.IsEmpty() || Slot.Len() > 32) { return false; }
	for (TCHAR C : Slot)
	{
		const bool bOk = (C >= 'a' && C <= 'z') || (C >= 'A' && C <= 'Z') || (C >= '0' && C <= '9') || C == '_' || C == '-';
		if (!bOk) { return false; }
	}
	return true;
}

bool UAoaSaveSubsystem::DoesSaveExist(const FString& Slot) const
{
	return IsValidSlot(Slot) && IFileManager::Get().FileExists(*GetSlotPath(Slot));
}

FAoaSaveResult UAoaSaveSubsystem::DeleteSave(const FString& Slot)
{
	if (!IsValidSlot(Slot)) { return FAoaSaveResult::MakeError(EAoaSaveCode::InvalidSlot, TEXT("Slot invalido (use A-Z, 0-9, _ ou -)")); }
	const FString Path = GetSlotPath(Slot);
	if (!IFileManager::Get().FileExists(*Path)) { return FAoaSaveResult::MakeError(EAoaSaveCode::NotFound, TEXT("Save inexistente")); }
	if (!IFileManager::Get().Delete(*Path, false, true, true)) { return FAoaSaveResult::MakeError(EAoaSaveCode::DeleteFailed, TEXT("Falha ao apagar save")); }
	FAoaSaveResult R = FAoaSaveResult::MakeOk(TEXT("Save apagado")); R.Slot = Slot; R.FilePath = Path;
	return R;
}

FAoaSaveResult UAoaSaveSubsystem::SaveCharacter(AAoaCharacter* Player, const FString& Slot)
{
	if (!IsValidSlot(Slot)) { return FAoaSaveResult::MakeError(EAoaSaveCode::InvalidSlot, TEXT("Slot invalido (use A-Z, 0-9, _ ou -)")); }
	FAoaSaveResult Result; Result.Slot = Slot; Result.FilePath = GetSlotPath(Slot);
	if (!Player || !Player->GetInventory() || !Player->GetWallet() || !Player->GetEquipment() || !Player->GetProgression())
	{
		Result.Code = EAoaSaveCode::InvalidData; Result.Detail = TEXT("Personagem/dominio ausente"); return Result;
	}
	const int64 Balance = Player->GetWallet()->GetBalance();
	if (Balance < 0 || Balance > MaxSafeGold) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = TEXT("Saldo fora da faixa segura"); return Result; }
	const UAoaProgressionComponent* Prog = Player->GetProgression();

	TSharedPtr<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("schemaVersion"), CurrentSchemaVersion);
	Root->SetStringField(TEXT("savedAtUtc"), FDateTime::UtcNow().ToIso8601());
	Root->SetStringField(TEXT("game"), TEXT("AgeOfAether"));
	Root->SetObjectField(TEXT("location"), VecToJson(Player->GetActorLocation()));

	TSharedPtr<FJsonObject> ProgObj = MakeShared<FJsonObject>();
	ProgObj->SetNumberField(TEXT("level"), Prog ? Prog->GetLevel() : Player->GetCharacterLevel());
	ProgObj->SetNumberField(TEXT("xpInLevel"), Prog ? Prog->GetCurrentXP() : 0);
	ProgObj->SetNumberField(TEXT("totalXP"), Prog ? Prog->GetTotalXP() : 0);
	if (const auto* Attr = Player->GetAttributes())
	{
		const auto& Points = Attr->GetAssignedPoints();
		TArray<TSharedPtr<FJsonValue>> Spent;
		for (int32 N : {Points.Strength, Points.Dexterity, Points.Vitality, Points.Energy, Points.Leadership})
		{
			Spent.Add(MakeShared<FJsonValueNumber>(N));
		}
		ProgObj->SetArrayField(TEXT("assignedPoints"), Spent);
	}
	Root->SetObjectField(TEXT("progression"), ProgObj);

	TSharedPtr<FJsonObject> WalletObj = MakeShared<FJsonObject>();
	WalletObj->SetNumberField(TEXT("balance"), static_cast<double>(Balance));
	Root->SetObjectField(TEXT("wallet"), WalletObj);

	TArray<TSharedPtr<FJsonValue>> InvArr;
	const FAoaInventorySnapshot Snap = Player->GetInventory()->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetStringField(TEXT("guid"), GuidToStr(Inst.InstanceId));
		O->SetStringField(TEXT("def"), Inst.DefinitionId.ToString());
		O->SetNumberField(TEXT("qty"), Inst.Quantity);
		O->SetNumberField(TEXT("x"), Inst.AnchorX);
		O->SetNumberField(TEXT("y"), Inst.AnchorY);
		WriteEnhToJson(O, Inst.Enhancement);
		InvArr.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("inventory"), InvArr);

	TArray<TSharedPtr<FJsonValue>> EqArr;
	const TArray<EAoaEquipmentSlot> Slots = { EAoaEquipmentSlot::Weapon, EAoaEquipmentSlot::Shield, EAoaEquipmentSlot::Helm, EAoaEquipmentSlot::Armor, EAoaEquipmentSlot::Pants, EAoaEquipmentSlot::Gloves, EAoaEquipmentSlot::Boots, EAoaEquipmentSlot::Wings };
	for (EAoaEquipmentSlot S : Slots)
	{
		FAoaEquippedEntry E;
		if (!Player->GetEquipment()->GetEquipped(S, E)) { continue; }
		TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
		O->SetNumberField(TEXT("slot"), static_cast<int32>(S));
		O->SetStringField(TEXT("guid"), GuidToStr(E.InstanceId));
		O->SetStringField(TEXT("def"), E.DefinitionId.ToString());
		O->SetNumberField(TEXT("qty"), E.Quantity);
		WriteEnhToJson(O, E.Enhancement);
		EqArr.Add(MakeShared<FJsonValueObject>(O));
	}
	Root->SetArrayField(TEXT("equipment"), EqArr);

	// ---- U12 ciclo 2 (schema v2): social, eventos (cooldowns/leaderboard/pendencias) e historico de troca
	if (UAoaSocialComponent* Soc = Player->GetSocial())
	{
		const FAoaSocialBackup B = Soc->BackupState();
		TSharedPtr<FJsonObject> SO = MakeShared<FJsonObject>();
		SO->SetStringField(TEXT("playerName"), B.PlayerName);
		SO->SetNumberField(TEXT("nextSeq"), static_cast<double>(B.NextSeq));
		TArray<TSharedPtr<FJsonValue>> UArr;
		for (int32 U : B.Unread) { UArr.Add(MakeShared<FJsonValueNumber>(U)); }
		SO->SetArrayField(TEXT("unread"), UArr);
		TArray<TSharedPtr<FJsonValue>> IArr;
		for (const FString& N : B.IgnoredPlayers) { IArr.Add(MakeShared<FJsonValueString>(N)); }
		SO->SetArrayField(TEXT("ignored"), IArr);
		TArray<TSharedPtr<FJsonValue>> FArr;
		for (const FAoaSocialMember& M : B.Friends) { FArr.Add(MakeShared<FJsonValueObject>(MemberToJson(M))); }
		SO->SetArrayField(TEXT("friends"), FArr);
		TSharedPtr<FJsonObject> PO = MakeShared<FJsonObject>();
		PO->SetStringField(TEXT("leader"), B.PartyLeader);
		TArray<TSharedPtr<FJsonValue>> PMArr, PIArr;
		for (const FAoaSocialMember& M : B.PartyMembers) { PMArr.Add(MakeShared<FJsonValueObject>(MemberToJson(M))); }
		for (const FAoaSocialMember& M : B.PartyInvites) { PIArr.Add(MakeShared<FJsonValueObject>(MemberToJson(M))); }
		PO->SetArrayField(TEXT("members"), PMArr); PO->SetArrayField(TEXT("invites"), PIArr);
		SO->SetObjectField(TEXT("party"), PO);
		TSharedPtr<FJsonObject> GO = MakeShared<FJsonObject>();
		GO->SetStringField(TEXT("name"), B.GuildName);
		TArray<TSharedPtr<FJsonValue>> GMArr, GIArr;
		for (const FAoaGuildMember& M : B.GuildMembers)
		{
			FAoaSocialMember Base; Base.Name = M.Name; Base.Level = M.Level; Base.bOnline = M.bOnline;
			TSharedPtr<FJsonObject> O = MemberToJson(Base);
			O->SetNumberField(TEXT("rank"), static_cast<int32>(M.Rank));
			GMArr.Add(MakeShared<FJsonValueObject>(O));
		}
		for (const FAoaSocialMember& M : B.GuildInvites) { GIArr.Add(MakeShared<FJsonValueObject>(MemberToJson(M))); }
		GO->SetArrayField(TEXT("members"), GMArr); GO->SetArrayField(TEXT("invites"), GIArr);
		// UE-CP-102: marca 8x8 + relacoes de guilda no save local
		GO->SetStringField(TEXT("mark"), AoaGuildWire::BytesHex(B.GuildMark, 32));
		auto RelToArr = [](const TArray<FAoaGuildRelation>& Arr)
		{
			TArray<TSharedPtr<FJsonValue>> Out;
			for (const FAoaGuildRelation& R : Arr)
			{
				TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
				O->SetStringField(TEXT("name"), R.Name);
				O->SetNumberField(TEXT("members"), R.Members);
				O->SetBoolField(TEXT("pending"), R.bPending);
				Out.Add(MakeShared<FJsonValueObject>(O));
			}
			return Out;
		};
		GO->SetArrayField(TEXT("allies"), RelToArr(B.GuildAllies));
		GO->SetArrayField(TEXT("rivals"), RelToArr(B.GuildRivals));
		GO->SetArrayField(TEXT("pending"), RelToArr(B.GuildRelationsPending));
		SO->SetObjectField(TEXT("guild"), GO);
		TArray<TSharedPtr<FJsonValue>> RArr;
		for (const FAoaRankingEntry& E : B.Ranking)
		{
			TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
			O->SetStringField(TEXT("name"), E.Name); O->SetNumberField(TEXT("level"), E.Level); O->SetNumberField(TEXT("xp"), E.XP); O->SetNumberField(TEXT("score"), E.Score);
			RArr.Add(MakeShared<FJsonValueObject>(O));
		}
		SO->SetArrayField(TEXT("ranking"), RArr);
		TArray<TSharedPtr<FJsonValue>> CArr;
		for (const FAoaChatMessage& M : B.ChatLog)
		{
			TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
			O->SetNumberField(TEXT("seq"), static_cast<double>(M.Seq)); O->SetNumberField(TEXT("channel"), (int32)M.Channel);
			O->SetStringField(TEXT("sender"), M.Sender); O->SetStringField(TEXT("target"), M.Target); O->SetStringField(TEXT("text"), M.Text); O->SetNumberField(TEXT("time"), M.TimeSeconds);
			CArr.Add(MakeShared<FJsonValueObject>(O));
		}
		SO->SetArrayField(TEXT("chat"), CArr);
		Root->SetObjectField(TEXT("social"), SO);
	}
	if (UAoaEventSubsystem* Ev = GetWorld() ? GetWorld()->GetSubsystem<UAoaEventSubsystem>() : nullptr)
	{
		const FAoaEventsPersistBackup B = Ev->BackupPersistState();
		TSharedPtr<FJsonObject> EO = MakeShared<FJsonObject>();
		TSharedPtr<FJsonObject> CdO = MakeShared<FJsonObject>();
		for (const auto& Pair : B.Cooldowns) { CdO->SetNumberField(Pair.Key.ToString(), Pair.Value); }
		EO->SetObjectField(TEXT("cooldowns"), CdO);
		TArray<TSharedPtr<FJsonValue>> LArr;
		for (const FAoaEventLeaderboardEntry& E : B.Leaderboard)
		{
			TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
			O->SetStringField(TEXT("eventId"), E.EventId.ToString()); O->SetStringField(TEXT("name"), E.Name);
			O->SetNumberField(TEXT("kills"), E.Kills); O->SetNumberField(TEXT("score"), E.Score); O->SetNumberField(TEXT("occurrence"), E.Occurrence); O->SetNumberField(TEXT("time"), E.TimeSeconds);
			LArr.Add(MakeShared<FJsonValueObject>(O));
		}
		EO->SetArrayField(TEXT("leaderboard"), LArr);
		TArray<TSharedPtr<FJsonValue>> PArr;
		for (const auto& Pair : B.PendingRewards)
		{
			TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
			O->SetStringField(TEXT("eventId"), Pair.Key.ToString()); O->SetNumberField(TEXT("gold"), static_cast<double>(Pair.Value.Gold));
			O->SetStringField(TEXT("itemId"), Pair.Value.ItemId.IsNone() ? FString() : Pair.Value.ItemId.ToString()); O->SetNumberField(TEXT("qty"), Pair.Value.ItemQty);
			PArr.Add(MakeShared<FJsonValueObject>(O));
		}
		EO->SetArrayField(TEXT("pending"), PArr);
		Root->SetObjectField(TEXT("events"), EO);
	}
	if (UAoaTradeComponent* Tr = Player->GetTrade())
	{
		TSharedPtr<FJsonObject> TO = MakeShared<FJsonObject>();
		TArray<TSharedPtr<FJsonValue>> HArr;
		for (const FAoaSecureTradeHistoryEntry& H : Tr->GetHistory())
		{
			TSharedPtr<FJsonObject> O = MakeShared<FJsonObject>();
			O->SetStringField(TEXT("opId"), GuidToStr(H.OpId)); O->SetStringField(TEXT("partner"), H.PartnerName); O->SetStringField(TEXT("summary"), H.Summary);
			HArr.Add(MakeShared<FJsonValueObject>(O));
		}
		TO->SetArrayField(TEXT("history"), HArr);
		Root->SetObjectField(TEXT("trade"), TO);
	}

	FString Text;
	TSharedRef<TJsonWriter<>> Writer = TJsonWriterFactory<>::Create(&Text);
	if (!FJsonSerializer::Serialize(Root.ToSharedRef(), Writer)) { Result.Code = EAoaSaveCode::WriteFailed; Result.Detail = TEXT("Falha ao serializar JSON"); return Result; }
	const FString Dir = GetSaveDirectory();
	if (!IFileManager::Get().DirectoryExists(*Dir))
	{
		if (!IFileManager::Get().MakeDirectory(*Dir, true)) { Result.Code = EAoaSaveCode::WriteFailed; Result.Detail = TEXT("Falha ao criar diretorio de saves"); return Result; }
	}
	// Escrita atomica: grava .tmp e troca o arquivo final so depois de validar a escrita.
	const FString Tmp = Result.FilePath + TEXT(".tmp");
	if (!FFileHelper::SaveStringToFile(Text, *Tmp, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM))
	{
		IFileManager::Get().Delete(*Tmp, false, true, true);
		Result.Code = EAoaSaveCode::WriteFailed; Result.Detail = TEXT("Falha ao gravar arquivo temporario"); return Result;
	}
	if (!IFileManager::Get().Move(*Result.FilePath, *Tmp, true, true))
	{
		IFileManager::Get().Delete(*Tmp, false, true, true);
		Result.Code = EAoaSaveCode::WriteFailed; Result.Detail = TEXT("Falha ao promover arquivo temporario"); return Result;
	}
	Result.Bytes = Text.Len();
	return FAoaSaveResult::MakeOk(FString::Printf(TEXT("Save gravado: %d itens, %d equipados, %lld ouro, Nv %d"), Snap.Items.Num(), EqArr.Num(), Balance, Prog ? Prog->GetLevel() : Player->GetCharacterLevel()));
}

FAoaSaveResult UAoaSaveSubsystem::LoadCharacter(AAoaCharacter* Player, const FString& Slot)
{
	if (!IsValidSlot(Slot)) { return FAoaSaveResult::MakeError(EAoaSaveCode::InvalidSlot, TEXT("Slot invalido (use A-Z, 0-9, _ ou -)")); }
	FAoaSaveResult Result; Result.Slot = Slot; Result.FilePath = GetSlotPath(Slot);
	if (!Player || !Player->GetInventory() || !Player->GetWallet() || !Player->GetEquipment() || !Player->GetProgression())
	{
		Result.Code = EAoaSaveCode::InvalidData; Result.Detail = TEXT("Personagem/dominio ausente"); return Result;
	}
	if (!IFileManager::Get().FileExists(*Result.FilePath)) { Result.Code = EAoaSaveCode::NotFound; Result.Detail = TEXT("Save inexistente"); return Result; }
	FString Text;
	if (!FFileHelper::LoadFileToString(Text, *Result.FilePath)) { Result.Code = EAoaSaveCode::ReadFailed; Result.Detail = TEXT("Falha ao ler arquivo de save"); return Result; }
	TSharedPtr<FJsonObject> Root;
	TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Text);
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid()) { Result.Code = EAoaSaveCode::ParseError; Result.Detail = TEXT("JSON corrompido/invalido"); return Result; }
	int64 Version = -1;
	if (!GetIntField(Root, TEXT("schemaVersion"), Version) || Version < 0) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = TEXT("schemaVersion ausente ou invalido"); return Result; }
	if (Version > CurrentSchemaVersion) { Result.Code = EAoaSaveCode::UnsupportedVersion; Result.Detail = FString::Printf(TEXT("Save de versao futura (%lld > %d)"), Version, CurrentSchemaVersion); return Result; }

	FLoadData Data;
	FString Why;
	if (Version == 0)
	{
		// Migracao v0 -> v1: formato legado minimo {schemaVersion:0, level, xpTotal, gold}.
		int64 Level = 0, TotalXP = 0, Gold = -1;
		if (!GetIntField(Root, TEXT("level"), Level) || !GetIntField(Root, TEXT("xpTotal"), TotalXP) || !GetIntField(Root, TEXT("gold"), Gold)) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = TEXT("Save legado v0 incompleto"); return Result; }
		Data.Level = static_cast<int32>(FMath::Clamp<int64>(Level, 1, 1000)); Data.TotalXP = FMath::Clamp<int64>(TotalXP, 0, MaxSafeXP); Data.Gold = Gold; Data.XPInLevel = 0;
	}
	else
	{
		if (!ParseV1(Root, Data, Why)) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = Why; return Result; }
	}
	if (!ValidateLoadData(Data, Why)) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = Why; return Result; }
	const bool bHasExt = Version >= 2;
	FLoadExt Ext;
	if (bHasExt)
	{
		if (!ParseExtV2(Root, Ext, Why)) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = Why; return Result; }
		if (Ext.bHasSocial)
		{
			UAoaSocialComponent* Scratch = NewObject<UAoaSocialComponent>(GetWorld());
			FString SWhy;
			if (!Scratch || !Scratch->RestoreState(Ext.Social, SWhy)) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = SWhy.IsEmpty() ? TEXT("social invalido") : SWhy; return Result; }
		}
		if (Ext.TradeHistory.Num() > 50) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = TEXT("historico de troca acima de 50"); return Result; }
		for (const FAoaSecureTradeHistoryEntry& H : Ext.TradeHistory)
		{
			if (!H.OpId.IsValid() || H.PartnerName.IsEmpty()) { Result.Code = EAoaSaveCode::InvalidData; Result.Detail = TEXT("entrada de historico de troca invalida"); return Result; }
		}
	}

	// Backup completo antes de aplicar (transacao de carga).
	UAoaInventoryComponent* Inv = Player->GetInventory();
	UAoaWalletComponent* Wallet = Player->GetWallet();
	UAoaEquipmentComponent* Equip = Player->GetEquipment();
	UAoaProgressionComponent* Prog = Player->GetProgression();
	const FAoaInventoryStateBackup InvBack = Inv->BackupState();
	const FAoaWalletBackup WalletBack = Wallet->BackupState();
	const TArray<FAoaEquippedEntry> EquipBack = Equip->GetEquippedEntriesCopy();
	const int32 EquipRevBack = Equip->GetRevision();
	const int32 OldLevel = Prog->GetLevel(), OldXPIn = Prog->GetCurrentXP();
	const int64 OldTotalXP = Prog->GetTotalXP();
	const int32 OldCharLevel = Player->GetCharacterLevel();
	const FAoaPrimaryAttrs OldPoints = Player->GetAttributes() ? Player->GetAttributes()->GetAssignedPoints() : FAoaPrimaryAttrs();
	const FVector OldLoc = Player->GetActorLocation();
	UAoaSocialComponent* Soc = Player->GetSocial();
	UAoaEventSubsystem* Ev = GetWorld() ? GetWorld()->GetSubsystem<UAoaEventSubsystem>() : nullptr;
	UAoaTradeComponent* Tr = Player->GetTrade();
	const FAoaSocialBackup SocBack = Soc ? Soc->BackupState() : FAoaSocialBackup();
	const FAoaEventsPersistBackup EvBack = Ev ? Ev->BackupPersistState() : FAoaEventsPersistBackup();
	const TArray<FAoaSecureTradeHistoryEntry> TrBack = Tr ? Tr->GetHistory() : TArray<FAoaSecureTradeHistoryEntry>();

	bool bOk = true; FString ApplyWhy;
	Inv->ResetForLoad();
	Equip->ResetForLoad();
	FAoaWalletBackup NewWallet; NewWallet.Balance = Data.Gold; NewWallet.Revision = Wallet->GetRevision();
	Wallet->RestoreState(NewWallet);
	Prog->RestoreProgress(Data.Level, Data.XPInLevel, Data.TotalXP);
	Player->RestoreCharacterLevel(Prog->GetLevel());
	if (!Player->RestoreAssignedPoints(Data.Points)) { bOk = false; ApplyWhy = TEXT("Pontos acima do limite do nivel ou da classe"); }
	Equip->SetOwnerLevel(Prog->GetLevel());
	// Equipamentos primeiro (usa inventario vazio como area temporaria; devolve espaco ao equipar).
	for (const FLoadEquip& Eq : Data.Equips)
	{
		if (!bOk) { break; }
		TArray<FGuid> Unused;
		const FAoaInvResult AddR = Inv->TryAddWithIdEx(Eq.Def, 1, Eq.Guid, -1, -1, Eq.Enh);
		if (!AddR.bSuccess) { bOk = false; ApplyWhy = FString::Printf(TEXT("Falha ao restaurar equipamento %s: %s"), *Eq.Def.ToString(), *AddR.Detail); break; }
		const FAoaEquipResult EqR = Equip->TryEquip(Inv, Eq.Guid);
		if (!EqR.bSuccess) { bOk = false; ApplyWhy = FString::Printf(TEXT("Falha ao equipar %s: %s"), *Eq.Def.ToString(), *EqR.Detail); break; }
	}
	for (const FLoadItem& It : Data.Items)
	{
		if (!bOk) { break; }
		const FAoaInvResult AddR = Inv->TryAddWithIdEx(It.Def, It.Qty, It.Guid, It.X, It.Y, It.Enh);
		if (!AddR.bSuccess) { bOk = false; ApplyWhy = FString::Printf(TEXT("Falha ao restaurar item %s: %s"), *It.Def.ToString(), *AddR.Detail); break; }
	}
	// U12 ciclo 2: aplica social/eventos/trade (somente schema >= v2).
	if (bOk && bHasExt)
	{
		if (Ext.bHasSocial && Soc)
		{
			FString SWhy;
			if (!Soc->RestoreState(Ext.Social, SWhy)) { bOk = false; ApplyWhy = SWhy; }
		}
		if (bOk && Ev)
		{
			Ev->RestorePersistState(Ext.Events.Cooldowns, Ext.Events.Leaderboard, Ext.Events.PendingRewards);
		}
		if (bOk && Tr)
		{
			Tr->RestoreHistory(Ext.TradeHistory);
		}
	}
	if (!bOk)
	{
		// Rollback total: personagem volta identico ao estado anterior (inclusive social/eventos/trade).
		Inv->RestoreState(InvBack);
		Wallet->RestoreState(WalletBack);
		Equip->RestoreEquippedEntries(EquipBack, EquipRevBack);
		Prog->RestoreProgress(OldLevel, OldXPIn, OldTotalXP);
		Player->RestoreCharacterLevel(OldCharLevel);
		Player->RestoreAssignedPoints(OldPoints);
		Equip->SetOwnerLevel(OldLevel);
		Player->SetActorLocation(OldLoc, false, nullptr, ETeleportType::TeleportPhysics);
		if (Soc) { FString Dummy; Soc->RestoreState(SocBack, Dummy); }
		if (Ev) { Ev->RestorePersistState(EvBack.Cooldowns, EvBack.Leaderboard, EvBack.PendingRewards); }
		if (Tr) { Tr->RestoreHistory(TrBack); }
		Result.Code = EAoaSaveCode::ApplyFailed; Result.Detail = ApplyWhy; return Result;
	}
	if (Data.bHasLocation) { Player->SetActorLocation(Data.Location, false, nullptr, ETeleportType::TeleportPhysics); }
	Player->OnStateLoaded();
	Result.Bytes = Text.Len();
	return FAoaSaveResult::MakeOk(FString::Printf(TEXT("Save carregado (schema v%d%s): %d itens, %d equipados, %lld ouro, Nv %d"), CurrentSchemaVersion, Version == 0 ? TEXT(" migrado de v0") : (Version == 1 ? TEXT(" migrado de v1") : TEXT("")), Data.Items.Num(), Data.Equips.Num(), Data.Gold, Prog->GetLevel()));
}
