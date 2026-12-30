#include "World/AoaExpandedInventorySubsystem.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "Network/AoaGameClientSubsystem.h"
#include "Social/AoaSocialComponent.h"

#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	TSharedPtr<FJsonObject> ExReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	FString ExStr(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::String) { return V->AsString(); }
		return Def;
	}

	double ExNum(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, double Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}

	bool ExBool(const TSharedPtr<FJsonObject>& O, const TCHAR* Key, bool Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(Key);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Boolean) { return V->AsBool(); }
		if (V->Type == EJson::Number) { return V->AsNumber() != 0.0; }
		if (V->Type == EJson::String) { return V->AsString().Equals(TEXT("1")) || V->AsString().Equals(TEXT("true"), ESearchCase::IgnoreCase); }
		return Def;
	}
}

void UAoaExpandedInventorySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	StoreFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("expanded_inventory.json")));
	ReloadConfig();
	LoadStore();
}

void UAoaExpandedInventorySubsystem::Deinitialize()
{
	Records.Reset();
	Super::Deinitialize();
}

void UAoaExpandedInventorySubsystem::ReloadConfig()
{
	bConfigEnabled = true;
	MaxExpansions = 2;
	RowsPerExpansion = 4;
	DefaultAccount = TEXT("teste");
	ExpandItems.Reset();
	ExpandItems.Add(TEXT("mu.7330"));
	const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json"));
	if (const TSharedPtr<FJsonObject> Root = ExReadJson(Path))
	{
		const TSharedPtr<FJsonValue> V = Root->TryGetField(TEXT("expanded_inventory"));
		if (V.IsValid() && V->Type == EJson::Object)
		{
			const TSharedPtr<FJsonObject> E = V->AsObject();
			bConfigEnabled = ExBool(E, TEXT("enabled"), true);
			MaxExpansions = FMath::Clamp(static_cast<int32>(ExNum(E, TEXT("max_expansions"), 2.0)), 0, 2);
			RowsPerExpansion = FMath::Clamp(static_cast<int32>(ExNum(E, TEXT("rows_per_expansion"), 4.0)), 1, 4);
			const FString Acc = ExStr(E, TEXT("default_account"), TEXT("teste"));
			if (!Acc.IsEmpty()) { DefaultAccount = Acc; }
			const TSharedPtr<FJsonValue> ItemsV = E->TryGetField(TEXT("expand_items"));
			if (ItemsV.IsValid() && ItemsV->Type == EJson::Array && ItemsV->AsArray().Num() > 0)
			{
				ExpandItems.Reset();
				for (const TSharedPtr<FJsonValue>& IV : ItemsV->AsArray())
				{
					if (IV.IsValid() && IV->Type == EJson::String && !IV->AsString().IsEmpty()) { ExpandItems.Add(IV->AsString()); }
				}
				if (ExpandItems.Num() == 0) { ExpandItems.Add(TEXT("mu.7330")); }
			}
		}
	}
}

bool UAoaExpandedInventorySubsystem::LoadStore()
{
	Records.Reset();
	const TSharedPtr<FJsonObject> Root = ExReadJson(StoreFile);
	if (!Root.IsValid()) { return false; }
	const TSharedPtr<FJsonValue> Arr = Root->TryGetField(TEXT("records"));
	if (Arr.IsValid() && Arr->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& RV : Arr->AsArray())
		{
			const TSharedPtr<FJsonObject> RO = RV.IsValid() ? RV->AsObject() : nullptr;
			if (!RO.IsValid()) { continue; }
			FRecord R;
			R.Account = ExStr(RO, TEXT("account"));
			R.Character = ExStr(RO, TEXT("character"));
			R.Expansions = static_cast<int32>(ExNum(RO, TEXT("expansions"), 0.0));
			if (!R.Account.IsEmpty()) { Records.Add(MoveTemp(R)); }
		}
	}
	return true;
}

bool UAoaExpandedInventorySubsystem::SaveStore() const
{
	if (StoreFile.IsEmpty()) { return false; }
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	TArray<TSharedPtr<FJsonValue>> Arr;
	for (const FRecord& R : Records)
	{
		TSharedRef<FJsonObject> RO = MakeShared<FJsonObject>();
		RO->SetStringField(TEXT("account"), R.Account);
		RO->SetStringField(TEXT("character"), R.Character);
		RO->SetNumberField(TEXT("expansions"), R.Expansions);
		Arr.Add(MakeShared<FJsonValueObject>(RO));
	}
	Root->SetArrayField(TEXT("records"), Arr);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(Root, Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(StoreFile), true);
	return FFileHelper::SaveStringToFile(Out, *StoreFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

int32 UAoaExpandedInventorySubsystem::FindRecord(const FString& Account, const FString& Character) const
{
	for (int32 i = 0; i < Records.Num(); ++i)
	{
		if (Records[i].Account.Equals(Account, ESearchCase::IgnoreCase) && Records[i].Character.Equals(Character, ESearchCase::IgnoreCase)) { return i; }
	}
	return INDEX_NONE;
}

int32 UAoaExpandedInventorySubsystem::GetExpansions(const FString& Account, const FString& Character) const
{
	const int32 Idx = FindRecord(Account, Character);
	return Idx >= 0 ? FMath::Clamp(Records[Idx].Expansions, 0, MaxExpansions) : 0;
}

int32 UAoaExpandedInventorySubsystem::GetExtraRowsFor(const FString& Account, const FString& Character) const
{
	return FMath::Clamp(GetExpansions(Account, Character) * RowsPerExpansion, 0, UAoaInventoryComponent::MaxRows - UAoaInventoryComponent::BaseRows);
}

int32 UAoaExpandedInventorySubsystem::GetRowsFor(const FString& Account, const FString& Character) const
{
	return FMath::Clamp(UAoaInventoryComponent::BaseRows + GetExtraRowsFor(Account, Character), UAoaInventoryComponent::BaseRows, UAoaInventoryComponent::MaxRows);
}

FString UAoaExpandedInventorySubsystem::GetExpandItemsText() const
{
	return FString::Join(ExpandItems, TEXT(", "));
}

FString UAoaExpandedInventorySubsystem::ResolveAccount(AAoaCharacter* Player) const
{
	if (Player)
	{
		if (const UWorld* W = Player->GetWorld())
		{
			if (const UAoaGameClientSubsystem* GC = W->GetSubsystem<UAoaGameClientSubsystem>())
			{
				const FString Acc = GC->GetCurrentAccount();
				if (!Acc.IsEmpty()) { return Acc; }
			}
		}
	}
	return DefaultAccount;
}

bool UAoaExpandedInventorySubsystem::EnsureCharacterName(AAoaCharacter* Player, const FString& CharacterName, FString& OutChar) const
{
	OutChar = CharacterName;
	if (OutChar.IsEmpty() && Player)
	{
		if (const UAoaSocialComponent* Soc = Player->GetSocial())
		{
			OutChar = Soc->GetPlayerName();
		}
	}
	if (OutChar.IsEmpty()) { OutChar = TEXT("Aventureiro"); }
	return true;
}

bool UAoaExpandedInventorySubsystem::ApplyServerExt(AAoaCharacter* Player, int32 Expansions, const FString& CharacterName)
{
	if (!Player || !bConfigEnabled) { return false; }
	FString Char;
	EnsureCharacterName(Player, CharacterName, Char);
	const FString Account = ResolveAccount(Player);
	const int32 Use = FMath::Clamp(Expansions, 0, MaxExpansions);
	const int32 Idx = FindRecord(Account, Char);
	if (Idx >= 0) { Records[Idx].Expansions = Use; }
	else
	{
		FRecord R;
		R.Account = Account;
		R.Character = Char;
		R.Expansions = Use;
		Records.Add(MoveTemp(R));
	}
	if (UAoaInventoryComponent* Inv = Player->GetInventory())
	{
		Inv->SetExtraRows(GetExtraRowsFor(Account, Char));
	}
	SaveStore();
	LastResult = FString::Printf(TEXT("applyserver account=%s char=%s expansions=%d rows=%d"), *Account, *Char, Use, GetRowsFor(Account, Char));
	return true;
}

void UAoaExpandedInventorySubsystem::ApplyToCharacter(AAoaCharacter* Player, const FString& CharacterName)
{
	if (!Player || !bConfigEnabled) { return; }
	FString Char;
	EnsureCharacterName(Player, CharacterName, Char);
	const FString Account = ResolveAccount(Player);
	if (UAoaInventoryComponent* Inv = Player->GetInventory())
	{
		Inv->SetExtraRows(GetExtraRowsFor(Account, Char));
	}
}

bool UAoaExpandedInventorySubsystem::ApplyRows(const FString& Account, const FString& Character, UAoaInventoryComponent* Inventory) const
{
	if (!Inventory) { return false; }
	return Inventory->SetExtraRows(GetExtraRowsFor(Account, Character));
}

int32 UAoaExpandedInventorySubsystem::ConsumeExpandItem(AAoaCharacter* Player, FString& OutDefId)
{
	OutDefId.Empty();
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Inv) { return 0; }
	const FAoaInventorySnapshot Snap = Inv->QuerySnapshot();
	for (const FAoaItemInstance& Inst : Snap.Items)
	{
		for (const FString& Allowed : ExpandItems)
		{
			if (Inst.DefinitionId.ToString().Equals(Allowed, ESearchCase::IgnoreCase))
			{
				const FAoaInvResult R = Inv->TryRemove(Inst.InstanceId, 1);
				if (R.bSuccess) { OutDefId = Inst.DefinitionId.ToString(); return 1; }
			}
		}
	}
	return 0;
}

FString UAoaExpandedInventorySubsystem::TryExpandWithItem(AAoaCharacter* Player, const FString& CharacterName)
{
	if (!bConfigEnabled)
	{
		LastResult = TEXT("expand=0 reason=expansao_desabilitada_no_runtime");
		return LastResult;
	}
	if (MaxExpansions <= 0)
	{
		LastResult = TEXT("expand=0 reason=max_expansions=0");
		return LastResult;
	}
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Player || !Inv)
	{
		LastResult = TEXT("expand=0 reason=sem_jogador_ou_inventario");
		return LastResult;
	}
	FString Char;
	EnsureCharacterName(Player, CharacterName, Char);
	const FString Account = ResolveAccount(Player);
	const int32 Cur = GetExpansions(Account, Char);
	if (Cur >= MaxExpansions)
	{
		LastResult = FString::Printf(TEXT("expand=0 account=%s char=%s reason=expansao_maxima_atingida (%d/%d)"), *Account, *Char, Cur, MaxExpansions);
		return LastResult;
	}
	int32 Idx = FindRecord(Account, Char);
	if (Idx < 0)
	{
		FRecord NewRec;
		NewRec.Account = Account;
		NewRec.Character = Char;
		Idx = Records.Add(MoveTemp(NewRec));
	}
	// so consome o item depois de validar que ainda ha expansao disponivel
	Records[Idx].Expansions = FMath::Min(Cur + 1, MaxExpansions);
	const int32 NewRows = GetRowsFor(Account, Char);
	Inv->SetExtraRows(NewRows - UAoaInventoryComponent::BaseRows);
	FString Consumed;
	const int32 Got = ConsumeExpandItem(Player, Consumed);
	if (Got == 0)
	{
		// sem item de expansao: reverte a expansao
		Records[Idx].Expansions = Cur;
		if (Records[Idx].Expansions <= 0) { Records.RemoveAt(Idx); }
		Inv->SetExtraRows(GetExtraRowsFor(Account, Char));
		LastResult = FString::Printf(TEXT("expand=0 account=%s char=%s reason=item_de_expansao_ausente (requer %s)"), *Account, *Char, *GetExpandItemsText());
		return LastResult;
	}
	SaveStore();
	LastResult = FString::Printf(TEXT("expand=ok account=%s char=%s expansions=%d/%d rows=%d consumed=%s"), *Account, *Char, Records[Idx].Expansions, MaxExpansions, NewRows, *Consumed);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[ExpandedInventory]: %s"), *LastResult);
	Player->Notify(FString::Printf(TEXT("Inventario expandido: %d/%d (+%d linhas)"), Records[Idx].Expansions, MaxExpansions, NewRows - UAoaInventoryComponent::BaseRows), 3.5f);
	return LastResult;
}

FString UAoaExpandedInventorySubsystem::GrantExpandItem(AAoaCharacter* Player)
{
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Inv || ExpandItems.Num() == 0) { LastResult = TEXT("grant=0 reason=sem_inventario_ou_item_configurado"); return LastResult; }
	const FName DefId(*ExpandItems[0]);
	if (!FAoaItemRegistry::Find(DefId)) { LastResult = FString::Printf(TEXT("grant=0 reason=item %s nao registrado"), *ExpandItems[0]); return LastResult; }
	FGuid OutId;
	const FAoaInvResult R = Inv->TryAdd(DefId, 1, -1, -1, OutId);
	LastResult = R.bSuccess ? FString::Printf(TEXT("grant=ok item=%s qty=1"), *ExpandItems[0]) : FString::Printf(TEXT("grant=0 reason=%s"), *R.Detail);
	return LastResult;
}

FString UAoaExpandedInventorySubsystem::ResetCharacter(AAoaCharacter* Player, const FString& CharacterName)
{
	FString Char;
	EnsureCharacterName(Player, CharacterName, Char);
	const FString Account = ResolveAccount(Player);
	const int32 Idx = FindRecord(Account, Char);
	if (Player)
	{
		if (UAoaInventoryComponent* Inv = Player->GetInventory())
		{
			if (!Inv->SetExtraRows(0))
			{
				LastResult = FString::Printf(TEXT("reset=0 account=%s char=%s reason=existem_itens_nas_linhas_expandidas"), *Account, *Char);
				return LastResult;
			}
		}
	}
	if (Idx >= 0) { Records.RemoveAt(Idx); SaveStore(); }
	LastResult = FString::Printf(TEXT("reset=ok account=%s char=%s rows=%d"), *Account, *Char, UAoaInventoryComponent::BaseRows);
	return LastResult;
}

FString UAoaExpandedInventorySubsystem::GetSummary(AAoaCharacter* Player, const FString& CharacterName) const
{
	FString Char;
	EnsureCharacterName(Player, CharacterName, Char);
	const FString Account = ResolveAccount(Player);
	return GetAccountSummary(Account, Char) + (Player && Player->GetInventory() ? FString::Printf(TEXT(" gridRows=%d cells=%d"), Player->GetInventory()->GetRowCount(), Player->GetInventory()->GetCellCount()) : FString());
}

FString UAoaExpandedInventorySubsystem::GetAccountSummary(const FString& Account, const FString& Character) const
{
	const int32 Exp = GetExpansions(Account, Character);
	const int32 Rows = GetRowsFor(Account, Character);
	return FString::Printf(TEXT("enabled=%d account=%s char=%s expansions=%d/%d rowsPerExpansion=%d rows=%d/%d items=[%s] records=%d | last=%s"),
		bConfigEnabled ? 1 : 0, *Account, *Character, Exp, MaxExpansions, RowsPerExpansion, Rows, UAoaInventoryComponent::MaxRows, *GetExpandItemsText(), Records.Num(), *LastResult);
}
