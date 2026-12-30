#include "World/AoaCashShopSubsystem.h"
#include "Character/AoaCharacter.h"
#include "Items/AoaInventoryComponent.h"
#include "Items/AoaItemTypes.h"
#include "Items/AoaItemRowCodec.h"
#include "Network/AoaGameClientSubsystem.h"
#include "Kismet/GameplayStatics.h"

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonWriter.h"

namespace
{
	TSharedPtr<FJsonObject> CsReadJson(const FString& Path)
	{
		FString Text;
		TSharedPtr<FJsonObject> Root;
		if (!FFileHelper::LoadFileToString(Text, *Path)) { return Root; }
		const TSharedRef<TJsonReader<TCHAR>> Reader = TJsonReaderFactory<TCHAR>::Create(Text);
		FJsonSerializer::Deserialize(Reader, Root);
		return Root;
	}

	FString CsStr(const TSharedPtr<FJsonObject>& O, const TCHAR* K, const FString& Def = FString())
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::String) { return V->AsString(); }
		if (V->Type == EJson::Number) { return FString::SanitizeFloat(V->AsNumber()); }
		return Def;
	}

	int32 CsInt(const TSharedPtr<FJsonObject>& O, const TCHAR* K, int32 Def = 0)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return FMath::RoundToInt(V->AsNumber()); }
		if (V->Type == EJson::String) { return FCString::Atoi(*V->AsString()); }
		return Def;
	}

	double CsNum(const TSharedPtr<FJsonObject>& O, const TCHAR* K, double Def)
	{
		if (!O.IsValid()) { return Def; }
		const TSharedPtr<FJsonValue> V = O->TryGetField(K);
		if (!V.IsValid()) { return Def; }
		if (V->Type == EJson::Number) { return V->AsNumber(); }
		if (V->Type == EJson::String) { return FCString::Atod(*V->AsString()); }
		return Def;
	}

	TArray<TSharedPtr<FJsonValue>> CsSubRows(const TSharedPtr<FJsonObject>& Root, const TCHAR* Key)
	{
		TArray<TSharedPtr<FJsonValue>> Out;
		if (!Root.IsValid()) { return Out; }
		const TSharedPtr<FJsonValue> KV = Root->TryGetField(Key);
		const TSharedPtr<FJsonObject> KO = (KV.IsValid() && KV->Type == EJson::Object) ? KV->AsObject() : nullptr;
		if (!KO.IsValid()) { return Out; }
		const TSharedPtr<FJsonValue> RV = KO->TryGetField(TEXT("rows"));
		if (RV.IsValid() && RV->Type == EJson::Array) { Out = RV->AsArray(); }
		return Out;
	}
}

void UAoaCashShopSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!InWorld.IsGameWorld()) { return; }
	WalletFile = FPaths::ConvertRelativePathToFull(FPaths::Combine(FPaths::ProjectSavedDir(), TEXT("AoaSaves"), TEXT("cashshop_wallet.json")));
	ReloadConfig();
}

void UAoaCashShopSubsystem::Deinitialize()
{
	Products.Reset();
	Packages.Reset();
	Super::Deinitialize();
}

bool UAoaCashShopSubsystem::LoadRuntime()
{
	StartingCash = 1000;
	CoinName = TEXT("Cash Points");
	ExpirationEnabled = true;
	DurationScale = 1.0;
	const TSharedPtr<FJsonObject> Root = CsReadJson(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json")));
	const TSharedPtr<FJsonValue> CV = Root.IsValid() ? Root->TryGetField(TEXT("cash_shop")) : nullptr;
	const TSharedPtr<FJsonObject> C = (CV.IsValid() && CV->Type == EJson::Object) ? CV->AsObject() : nullptr;
	if (C.IsValid())
	{
		StartingCash = FMath::Max<int64>(0, static_cast<int64>(CsNum(C, TEXT("starting_cash"), 1000.0)));
		const FString Name = CsStr(C, TEXT("coin_name"), TEXT("Cash Points"));
		if (!Name.IsEmpty()) { CoinName = Name; }
		// UE-CP-091: expiracao de itens com duracao e escala de tempo configuravel
		const TSharedPtr<FJsonValue> EV = C->TryGetField(TEXT("expiration_enabled"));
		if (EV.IsValid())
		{
			if (EV->Type == EJson::Boolean) { ExpirationEnabled = EV->AsBool(); }
			else if (EV->Type == EJson::Number) { ExpirationEnabled = EV->AsNumber() != 0.0; }
		}
		DurationScale = FMath::Clamp(CsNum(C, TEXT("duration_scale"), 1.0), 0.001, 100000.0);
	}
	return true;
}

void UAoaCashShopSubsystem::LoadCatalog()
{
	Products.Reset();
	AllProducts.Reset();
	Packages.Reset();
	// UE-CP-093: overrides editaveis de produto em runtime.json -> cash_shop.product_overrides["base/main"]
	TSharedPtr<FJsonObject> ProductOverrides;
	{
		const TSharedPtr<FJsonObject> Rt = CsReadJson(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("runtime.json")));
		const TSharedPtr<FJsonValue> CsV = Rt.IsValid() ? Rt->TryGetField(TEXT("cash_shop")) : nullptr;
		const TSharedPtr<FJsonObject> CsO = (CsV.IsValid() && CsV->Type == EJson::Object) ? CsV->AsObject() : nullptr;
		if (CsO.IsValid())
		{
			const TSharedPtr<FJsonValue> POV = CsO->TryGetField(TEXT("product_overrides"));
			if (POV.IsValid() && POV->Type == EJson::Object) { ProductOverrides = POV->AsObject(); }
		}
	}
	const TSharedPtr<FJsonObject> Root = CsReadJson(FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("cashshop.json")));
	for (const TSharedPtr<FJsonValue>& V : CsSubRows(Root, TEXT("product")))
	{
		const TSharedPtr<FJsonObject> R = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaCashProductInfo P;
		P.BaseIndex = CsInt(R, TEXT("BaseIndex"));
		P.MainIndex = CsInt(R, TEXT("MainIndex"));
		P.CoinValue = CsInt(R, TEXT("CoinValue"));
		P.ItemId = CsInt(R, TEXT("ItemIndex"));
		P.ItemLevel = CsInt(R, TEXT("ItemLevel"));
		P.Quantity = FMath::Max(1, CsInt(R, TEXT("ItemQuantity"), 0));
		P.DurationSeconds = CsInt(R, TEXT("ItemDuration"));
		P.SetOption = CsInt(R, TEXT("ItemSetOption"));
		P.HarmonyOption = CsInt(R, TEXT("ItemHarmonyOption"));
		P.OptionEx = CsInt(R, TEXT("ItemOptionEx"));
		// UE-CP-091: propriedades completas do produto
		P.Option1 = CsInt(R, TEXT("ItemOption1"));
		P.Option2 = CsInt(R, TEXT("ItemOption2"));
		P.Option3 = CsInt(R, TEXT("ItemOption3"));
		P.NewOption = CsInt(R, TEXT("ItemNewOption"));
		P.SocketOptions.Reset();
		for (int32 s = 1; s <= 5; ++s)
		{
			const FString Key = FString::Printf(TEXT("ItemSocketOption%d"), s);
			P.SocketOptions.Add(static_cast<uint8>(FMath::Clamp(CsInt(R, *Key, 255), 0, 255)));
		}
		P.SocketBonus = 255;
		if (ProductOverrides.IsValid())
		{
			const TSharedPtr<FJsonValue> OV = ProductOverrides->TryGetField(FString::Printf(TEXT("%d/%d"), P.BaseIndex, P.MainIndex));
			if (OV.IsValid() && OV->Type == EJson::Object)
			{
				const TSharedPtr<FJsonObject> O = OV->AsObject();
				if (O.IsValid())
				{
					if (O->HasField(TEXT("level"))) { P.ItemLevel = FMath::Clamp(CsInt(O, TEXT("level"), P.ItemLevel), 0, 15); }
					if (O->HasField(TEXT("option1"))) { P.Option1 = CsInt(O, TEXT("option1"), P.Option1); }
					if (O->HasField(TEXT("option2"))) { P.Option2 = CsInt(O, TEXT("option2"), P.Option2); }
					if (O->HasField(TEXT("option3"))) { P.Option3 = CsInt(O, TEXT("option3"), P.Option3); }
					if (O->HasField(TEXT("new_option"))) { P.NewOption = FMath::Clamp(CsInt(O, TEXT("new_option"), P.NewOption), 0, 63); }
					if (O->HasField(TEXT("set_option"))) { P.SetOption = FMath::Clamp(CsInt(O, TEXT("set_option"), P.SetOption), 0, 255); }
					if (O->HasField(TEXT("harmony_option"))) { P.HarmonyOption = CsInt(O, TEXT("harmony_option"), P.HarmonyOption) & 0xFF; }
					if (O->HasField(TEXT("option_ex"))) { P.OptionEx = CsInt(O, TEXT("option_ex"), P.OptionEx) & 0xFF; }
					if (O->HasField(TEXT("duration"))) { P.DurationSeconds = FMath::Max(0, CsInt(O, TEXT("duration"), P.DurationSeconds)); }
					const TArray<TSharedPtr<FJsonValue>>* SArr = nullptr;
					if (O->TryGetArrayField(TEXT("sockets"), SArr) && SArr)
					{
						P.SocketOptions.Reset();
						for (int32 s = 0; s < 5; ++s)
						{
							double D = 255.0;
							if (s < SArr->Num() && (*SArr)[s].IsValid()) { (*SArr)[s]->TryGetNumber(D); }
							P.SocketOptions.Add(static_cast<uint8>(FMath::Clamp(FMath::RoundToInt(D), 0, 255)));
						}
					}
				}
			}
		}
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(P.ItemId));
		if (!Def) { continue; }
		P.ItemName = Def->DisplayName.ToString();
		// UE-CP-092: guarda o catalogo completo (produtos gratuitos tambem sao componentes de pacotes)
		AllProducts.Add(P);
		if (P.CoinValue <= 0) { continue; }
		Products.Add(MoveTemp(P));
	}
	for (const TSharedPtr<FJsonValue>& V : CsSubRows(Root, TEXT("package")))
	{
		const TSharedPtr<FJsonObject> R = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
		if (!R.IsValid()) { continue; }
		FAoaCashPackageInfo P;
		P.Category = CsInt(R, TEXT("Category"));
		P.BaseIndex = CsInt(R, TEXT("BaseIndex"));
		P.MainIndex = CsInt(R, TEXT("MainIndex"));
		P.CoinValue = CsInt(R, TEXT("CoinValue"));
		P.ItemId = CsInt(R, TEXT("ItemIndex"));
		P.BonusGP = CsInt(R, TEXT("BonusGP"));
		// UE-CP-092: componentes do pacote (ProductBaseIndexN / ProductMainIndexN, N=1..10)
		for (int32 n = 1; n <= 10; ++n)
		{
			const FString BaseKey = FString::Printf(TEXT("ProductBaseIndex%d"), n);
			const FString MainKey = FString::Printf(TEXT("ProductMainIndex%d"), n);
			const int32 CB = CsInt(R, *BaseKey, 0);
			const int32 CM = CsInt(R, *MainKey, 0);
			if (CB > 0) { P.ComponentBase.Add(CB); P.ComponentMain.Add(CM); }
		}
		if (P.CoinValue <= 0) { continue; }
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(P.ItemId));
		if (!Def) { continue; }
		P.ItemName = Def->DisplayName.ToString();
		Packages.Add(MoveTemp(P));
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[CashShop]: catalogo products=%d packages=%d coin=%s cash=%lld"), Products.Num(), Packages.Num(), *CoinName, CashBalance);
}

bool UAoaCashShopSubsystem::LoadWallet()
{
	Purchases.Reset();
	ExpiredCount = 0;
	const TSharedPtr<FJsonObject> Root = CsReadJson(WalletFile);
	if (!Root.IsValid()) { RefreshActiveFlag(); return false; }
	CashBalance = static_cast<int64>(CsNum(Root, TEXT("cash"), static_cast<double>(StartingCash)));
	const TSharedPtr<FJsonValue> PV = Root->TryGetField(TEXT("purchases"));
	if (PV.IsValid() && PV->Type == EJson::Array)
	{
		for (const TSharedPtr<FJsonValue>& V : PV->AsArray())
		{
			const TSharedPtr<FJsonObject> O = (V.IsValid() && V->Type == EJson::Object) ? V->AsObject() : nullptr;
			if (!O.IsValid()) { continue; }
			FAoaCashPurchaseInfo Pc;
			Pc.ProductKey = CsStr(O, TEXT("product"));
			Pc.BaseIndex = CsInt(O, TEXT("base"));
			Pc.MainIndex = CsInt(O, TEXT("main"));
			Pc.ItemId = CsInt(O, TEXT("item"));
			Pc.ItemName = CsStr(O, TEXT("name"));
			Pc.Quantity = FMath::Max(1, CsInt(O, TEXT("qty"), 1));
			Pc.CoinValue = CsInt(O, TEXT("coin"));
			Pc.DurationSeconds = CsInt(O, TEXT("duration"));
			Pc.InstanceId = CsStr(O, TEXT("instance"));
			Pc.BoughtAt = CsNum(O, TEXT("bought_at"), 0.0);
			Pc.ExpireAt = CsNum(O, TEXT("expire_at"), 0.0);
			Pc.bExpired = CsInt(O, TEXT("expired"), 0) != 0;
			if (Pc.bExpired) { ++ExpiredCount; }
			Purchases.Add(MoveTemp(Pc));
		}
	}
	RefreshActiveFlag();
	return true;
}

bool UAoaCashShopSubsystem::SaveWallet() const
{
	if (WalletFile.IsEmpty()) { return false; }
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetNumberField(TEXT("cash"), static_cast<double>(CashBalance));
	Root->SetStringField(TEXT("coin"), CoinName);
	TArray<TSharedPtr<FJsonValue>> PArr;
	for (const FAoaCashPurchaseInfo& Pc : Purchases)
	{
		TSharedRef<FJsonObject> PO = MakeShared<FJsonObject>();
		PO->SetStringField(TEXT("product"), Pc.ProductKey);
		PO->SetNumberField(TEXT("base"), Pc.BaseIndex);
		PO->SetNumberField(TEXT("main"), Pc.MainIndex);
		PO->SetNumberField(TEXT("item"), Pc.ItemId);
		PO->SetStringField(TEXT("name"), Pc.ItemName);
		PO->SetNumberField(TEXT("qty"), Pc.Quantity);
		PO->SetNumberField(TEXT("coin"), Pc.CoinValue);
		PO->SetNumberField(TEXT("duration"), Pc.DurationSeconds);
		PO->SetStringField(TEXT("instance"), Pc.InstanceId);
		PO->SetNumberField(TEXT("bought_at"), Pc.BoughtAt);
		PO->SetNumberField(TEXT("expire_at"), Pc.ExpireAt);
		PO->SetNumberField(TEXT("expired"), Pc.bExpired ? 1 : 0);
		PArr.Add(MakeShared<FJsonValueObject>(PO));
	}
	Root->SetArrayField(TEXT("purchases"), PArr);
	FString Out;
	const TSharedRef<TJsonWriter<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>> Writer = TJsonWriterFactory<TCHAR, TPrettyJsonPrintPolicy<TCHAR>>::Create(&Out);
	if (!FJsonSerializer::Serialize(Root, Writer)) { return false; }
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(WalletFile), true);
	return FFileHelper::SaveStringToFile(Out, *WalletFile, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

void UAoaCashShopSubsystem::ReloadConfig()
{
	const int64 Before = CashBalance;
	LoadRuntime();
	LoadCatalog();
	LoadWallet();
	// se o arquivo de carteira nao existia, semeia com o valor inicial configuravel
	if (!FPaths::FileExists(WalletFile)) { CashBalance = StartingCash; SaveWallet(); }
	else if (CashBalance == 0 && Before == 0 && StartingCash > 0 && CsReadJson(WalletFile).IsValid() == false) { CashBalance = StartingCash; SaveWallet(); }
	RefreshActiveFlag();
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[CashShop]: config recarregada products=%d packages=%d coin=%s cash=%lld startingCash=%lld purchases=%d expired=%d expEnabled=%d durationScale=%.2f wallet=%s"),
		Products.Num(), Packages.Num(), *CoinName, CashBalance, StartingCash, Purchases.Num(), ExpiredCount, ExpirationEnabled ? 1 : 0, DurationScale, *WalletFile);
}

bool UAoaCashShopSubsystem::AddCash(int64 Amount)
{
	if (Amount <= 0) { return false; }
	CashBalance += Amount;
	SaveWallet();
	SyncToServer(nullptr);
	return true;
}

// ---------------------------------------------------------------- UE-CP-100: sincronizacao com o DataServer (CashShop 0x18 via GameServer)

FString UAoaCashShopSubsystem::SyncToServer(AAoaCharacter* Player)
{
	UWorld* W = GetWorld();
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!GC || !GC->IsConnected() || GC->GetSessionState() != 3)
	{
		LastResult = TEXT("cash_sync=0 reason=sem_sessao_no_jogo");
		return LastResult;
	}
	TArray<FAoaCashSyncItem> Items;
	for (const FAoaCashPurchaseInfo& Pc : Purchases)
	{
		if (Pc.bExpired) { continue; }
		FAoaCashSyncItem It;
		It.Base = Pc.BaseIndex;
		It.Main = Pc.MainIndex;
		It.Package = 0;
		It.Coin = static_cast<double>(Pc.CoinValue);
		It.ProductType = 80;
		Items.Add(It);
	}
	const bool bSent = GC->RequestCashShopSync(CashBalance, 0, 0, Items);
	LastResult = FString::Printf(TEXT("cash_sync=%d wcoin_c=%lld items=%d"), bSent ? 1 : 0, CashBalance, Items.Num());
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[CashShop]: %s"), *LastResult);
	return LastResult;
}

FString UAoaCashShopSubsystem::PullFromServer(AAoaCharacter* Player)
{
	UWorld* W = GetWorld();
	UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	if (!GC || !GC->HasCashWallet())
	{
		LastResult = TEXT("cash_pull=0 reason=sem_carteira_do_servidor");
		return LastResult;
	}
	CashBalance = FMath::Max<int64>(0, GC->GetCashWCoinC());
	SaveWallet();
	LastResult = FString::Printf(TEXT("cash_pull=ok wcoin_c=%lld wcoin_p=%lld goblin=%lld cash=%lld"), GC->GetCashWCoinC(), GC->GetCashWCoinP(), GC->GetCashGoblinPoint(), CashBalance);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[CashShop]: %s"), *LastResult);
	return LastResult;
}

FString UAoaCashShopSubsystem::GetServerWalletText() const
{
	const UWorld* W = GetWorld();
	const UAoaGameClientSubsystem* GC = W ? W->GetSubsystem<UAoaGameClientSubsystem>() : nullptr;
	return GC ? GC->GetCashWalletSummary() : FString(TEXT("gameclient=null"));
}

bool UAoaCashShopSubsystem::FindProduct(int32 BaseIndex, int32 MainIndex, FAoaCashProductInfo& Out) const
{
	for (const FAoaCashProductInfo& P : Products)
	{
		if (P.BaseIndex == BaseIndex && P.MainIndex == MainIndex) { Out = P; return true; }
	}
	return false;
}

bool UAoaCashShopSubsystem::FindPackage(int32 BaseIndex, int32 MainIndex, FAoaCashPackageInfo& Out) const
{
	for (const FAoaCashPackageInfo& P : Packages)
	{
		if (P.BaseIndex == BaseIndex && P.MainIndex == MainIndex) { Out = P; return true; }
	}
	return false;
}

bool UAoaCashShopSubsystem::FindProductByBase(int32 BaseIndex, FAoaCashProductInfo& Out) const
{
	// equivalente ao GetProductInfoByBaseIndex original: primeira linha do catalogo com o BaseIndex
	for (const FAoaCashProductInfo& P : AllProducts)
	{
		if (P.BaseIndex == BaseIndex) { Out = P; return true; }
	}
	return false;
}

TArray<FAoaCashProductInfo> UAoaCashShopSubsystem::ResolvePackageComponents(const FAoaCashPackageInfo& Pkg, int32* OutMissing) const
{
	TArray<FAoaCashProductInfo> Out;
	int32 Missing = 0;
	for (int32 i = 0; i < Pkg.ComponentBase.Num(); ++i)
	{
		const int32 Base = Pkg.ComponentBase[i];
		const int32 Main = (i < Pkg.ComponentMain.Num()) ? Pkg.ComponentMain[i] : 0;
		if (Base <= 0) { continue; }
		FAoaCashProductInfo Comp;
		bool bFound = false;
		if (Main != 0) { bFound = FindProduct(Base, Main, Comp); }
		else { bFound = FindProductByBase(Base, Comp); }
		if (bFound) { Out.Add(MoveTemp(Comp)); }
		else { ++Missing; }
	}
	if (OutMissing) { *OutMissing = Missing; }
	return Out;
}

FString UAoaCashShopSubsystem::GetPackageDetailText(const FAoaCashPackageInfo& Pkg) const
{
	int32 Missing = 0;
	const TArray<FAoaCashProductInfo> Comps = ResolvePackageComponents(Pkg, &Missing);
	FString Parts;
	for (const FAoaCashProductInfo& C : Comps)
	{
		Parts += FString::Printf(TEXT("[mu.%d %d/%d x%d %ds %s] "), C.ItemId, C.BaseIndex, C.MainIndex, C.Quantity, C.DurationSeconds, *GetProductEnhancementText(C));
	}
	const FString PartsOr = Parts.IsEmpty() ? FString(TEXT("(nenhum)")) : Parts;
	return FString::Printf(TEXT("%s (mu.%d) - pacote %d/%d | categoria %d | %d %s | BonusGP %d | componentes=%d missing=%d | %s"),
		*Pkg.ItemName, Pkg.ItemId, Pkg.BaseIndex, Pkg.MainIndex, Pkg.Category, Pkg.CoinValue, *CoinName, Pkg.BonusGP,
		Pkg.ComponentBase.Num(), Missing, *PartsOr);
}

TStatId UAoaCashShopSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UAoaCashShopSubsystem, STATGROUP_Tickables);
}

double UAoaCashShopSubsystem::NowSeconds() const
{
	return static_cast<double>(FDateTime::UtcNow().ToUnixTimestamp()) + TimeOffsetSeconds;
}

void UAoaCashShopSubsystem::RefreshActiveFlag()
{
	int32 Active = 0;
	for (const FAoaCashPurchaseInfo& Pc : Purchases)
	{
		if (!Pc.bExpired && Pc.ExpireAt > 0.0) { ++Active; }
	}
	bHasActiveTimedPurchases = (Active > 0);
}

int32 UAoaCashShopSubsystem::GetActiveTimedCount() const
{
	int32 Active = 0;
	for (const FAoaCashPurchaseInfo& Pc : Purchases)
	{
		if (!Pc.bExpired && Pc.ExpireAt > 0.0) { ++Active; }
	}
	return Active;
}

FAoaItemEnhancement UAoaCashShopSubsystem::BuildProductEnhancement(const FAoaCashProductInfo& P) const
{
	// Mapeia as propriedades originais do CashShopProduct.txt (GDCreateItemSend level/Option1..3/NewOption/SetOption/Harmony/OptionEx/Sockets)
	// para o aprimoramento da instancia UE (AoaItemRow): m_Level=UpgradeLevel, m_Option2=Luck, m_Option3=AddOption, Harmony, 380/OptionEx, sockets.
	FAoaItemEnhancement E;
	E.UpgradeLevel = FMath::Clamp(P.ItemLevel, 0, 15);
	E.Luck = (P.Option2 != 0) ? 1 : 0;
	E.AddOption = FMath::Clamp(P.Option3, 0, 7);
	// UE-CP-093: m_Option1 (skill), m_NewOption (excelente), m_SetOption (conjunto)
	E.Skill = (P.Option1 != 0) ? 1 : 0;
	E.Excellent = FMath::Clamp(P.NewOption, 0, 63);
	E.SetOption = FMath::Clamp(P.SetOption, 0, 255);
	E.HarmonyOption = P.HarmonyOption & 0xFF;
	E.ItemOptionEx = P.OptionEx & 0xFF;
	E.SocketOptions.Reset();
	for (int32 i = 0; i < 5; ++i)
	{
		E.SocketOptions.Add(i < P.SocketOptions.Num() ? static_cast<uint8>(P.SocketOptions[i]) : static_cast<uint8>(0xFF));
	}
	E.SocketBonus = 255;
	return E;
}

FString UAoaCashShopSubsystem::GetProductEnhancementText(const FAoaCashProductInfo& P) const
{
	const FAoaItemEnhancement E = BuildProductEnhancement(P);
	const FString Core = AoaItemRow::EnhancementText(E);
	return Core.IsEmpty() ? FString(TEXT("sem_propriedades")) : Core;
}

FString UAoaCashShopSubsystem::GetProductDetailText(const FAoaCashProductInfo& P) const
{
	FString Sock;
	for (int32 i = 0; i < 5; ++i)
	{
		const uint8 S = i < P.SocketOptions.Num() ? P.SocketOptions[i] : static_cast<uint8>(0xFF);
		Sock += (i == 0 ? FString() : TEXT(",")) + FString::Printf(TEXT("%02x"), static_cast<int32>(S));
	}
	return FString::Printf(TEXT("%s (mu.%d) - produto %d/%d | Nv %d | x%d | %d %s | dur=%ds | opt1=%d opt2=%d opt3=%d newOpt=%d setOpt=%d harmony=%d ex=%d sockets=[%s] | props=%s"),
		*P.ItemName, P.ItemId, P.BaseIndex, P.MainIndex, P.ItemLevel, P.Quantity, P.CoinValue, *CoinName, P.DurationSeconds,
		P.Option1, P.Option2, P.Option3, P.NewOption, P.SetOption, P.HarmonyOption, P.OptionEx, *Sock, *GetProductEnhancementText(P));
}

FString UAoaCashShopSubsystem::GetCatalogSummary() const
{
	int32 WithDur = 0;
	for (const FAoaCashProductInfo& P : Products) { if (P.HasDuration()) { ++WithDur; } }
	return FString::Printf(TEXT("products=%d allProducts=%d withDuration=%d packages=%d coin=%s cash=%lld | purchases=%d activeTimed=%d expired=%d expEnabled=%d durationScale=%.2f offset=%.0f | pkgExpanded=%d pkgDelivered=%d pkgMissing=%d | buysOk=%d buysFailed=%d | last=%s"),
		Products.Num(), AllProducts.Num(), WithDur, Packages.Num(), *CoinName, CashBalance, Purchases.Num(), GetActiveTimedCount(), ExpiredCount,
		ExpirationEnabled ? 1 : 0, DurationScale, TimeOffsetSeconds, PackageExpandedBuys, PackageItemsDelivered, PackageMissingComponents, BuysOk, BuysFailed, *LastResult.Left(240));
}

FString UAoaCashShopSubsystem::GetPurchasesSummary() const
{
	FString Out = FString::Printf(TEXT("purchases=%d activeTimed=%d expired=%d expEnabled=%d durationScale=%.2f offset=%.0f now=%.0f | "),
		Purchases.Num(), GetActiveTimedCount(), ExpiredCount, ExpirationEnabled ? 1 : 0, DurationScale, TimeOffsetSeconds, NowSeconds());
	for (const FAoaCashPurchaseInfo& Pc : Purchases)
	{
		Out += FString::Printf(TEXT("[%s mu.%d %s x%d %dc dur=%d bought=%.0f expire=%.0f %s inst=%s] "),
			*Pc.ProductKey, Pc.ItemId, *Pc.ItemName, Pc.Quantity, Pc.CoinValue, Pc.DurationSeconds, Pc.BoughtAt, Pc.ExpireAt,
			Pc.bExpired ? TEXT("EXPIRED") : (Pc.ExpireAt > 0.0 ? TEXT("ACTIVE") : TEXT("PERMANENT")), *Pc.InstanceId);
	}
	return Out;
}

void UAoaCashShopSubsystem::ProcessExpired(AAoaCharacter* Player)
{
	if (!ExpirationEnabled) { RefreshActiveFlag(); return; }
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Inv) { return; }
	const double Now = NowSeconds();
	bool bChanged = false;
	for (FAoaCashPurchaseInfo& Pc : Purchases)
	{
		if (Pc.bExpired || Pc.ExpireAt <= 0.0 || Now < Pc.ExpireAt) { continue; }
		FGuid Id;
		if (!Pc.InstanceId.IsEmpty() && FGuid::Parse(Pc.InstanceId, Id))
		{
			const bool bHad = Inv->FindById(Id) != nullptr;
			if (bHad) { Inv->TryRemove(Id, 1); }
		}
		Pc.bExpired = true;
		++ExpiredCount;
		bChanged = true;
	}
	if (bChanged)
	{
		SaveWallet();
		SyncToServer(Player);
		RefreshActiveFlag();
		LastResult = FString::Printf(TEXT("expire=ok expiredTotal=%d activeTimed=%d"), ExpiredCount, GetActiveTimedCount());
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[CashShop]: %s"), *LastResult);
	}
}

FString UAoaCashShopSubsystem::ExpireAllNow(AAoaCharacter* Player)
{
	const double Now = NowSeconds();
	int32 Armed = 0;
	for (FAoaCashPurchaseInfo& Pc : Purchases)
	{
		if (!Pc.bExpired && Pc.ExpireAt > 0.0) { Pc.ExpireAt = Now - 1.0; ++Armed; }
	}
	ProcessExpired(Player);
	SaveWallet();
	RefreshActiveFlag();
	return FString::Printf(TEXT("expireall armed=%d expiredTotal=%d activeTimed=%d"), Armed, ExpiredCount, GetActiveTimedCount());
}

void UAoaCashShopSubsystem::AddTimeOffset(double Seconds)
{
	TimeOffsetSeconds += Seconds;
}

void UAoaCashShopSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (!ExpirationEnabled || !bHasActiveTimedPurchases) { return; }
	const double Now = NowSeconds();
	if (Now < NextExpireCheck) { return; }
	NextExpireCheck = Now + 1.0;
	AAoaCharacter* Player = nullptr;
	if (UWorld* W = GetWorld()) { Player = Cast<AAoaCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0)); }
	ProcessExpired(Player);
}

FString UAoaCashShopSubsystem::BuyProduct(int32 BaseIndex, int32 MainIndex, AAoaCharacter* Player)
{
	FAoaCashProductInfo P;
	if (!FindProduct(BaseIndex, MainIndex, P))
	{
		++BuysFailed;
		LastResult = FString::Printf(TEXT("buy=0 kind=product product=%d/%d reason=produto_nao_encontrado_ou_sem_preco"), BaseIndex, MainIndex);
		return LastResult;
	}
	if (CashBalance < P.CoinValue)
	{
		++BuysFailed;
		LastResult = FString::Printf(TEXT("buy=0 kind=product product=%d/%d item=mu.%d reason=Cash insuficiente: precisa %d, tem %lld"), BaseIndex, MainIndex, P.ItemId, P.CoinValue, CashBalance);
		return LastResult;
	}
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Player || !Inv)
	{
		++BuysFailed;
		LastResult = TEXT("buy=0 reason=sem_jogador_ou_inventario");
		return LastResult;
	}
	const FName DefId = FAoaItemRegistry::OriginalDefinitionId(P.ItemId);
	const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
	if (!Def)
	{
		++BuysFailed;
		LastResult = FString::Printf(TEXT("buy=0 product=%d/%d reason=item mu.%d nao registrado"), BaseIndex, MainIndex, P.ItemId);
		return LastResult;
	}
	// UE-CP-091: propriedades aplicadas via TryAddEx (nao empilhaveis); empilhaveis continuam TryAdd
	const FAoaItemEnhancement Enh = BuildProductEnhancement(P);
	const bool bStackable = Def->IsStackable();
	CashBalance -= P.CoinValue;
	TArray<FGuid> Added;
	bool bFull = false;
	for (int32 i = 0; i < P.Quantity; ++i)
	{
		FGuid OutId;
		FAoaInvResult R;
		if (bStackable) { R = Inv->TryAdd(DefId, 1, -1, -1, OutId); }
		else { R = Inv->TryAddEx(DefId, Enh, -1, -1, &OutId); }
		if (R.bSuccess) { Added.Add(OutId); }
		else { bFull = true; break; }
	}
	if (bFull)
	{
		for (const FGuid& G : Added) { Inv->TryRemove(G, 1); }
		CashBalance += P.CoinValue;
		SaveWallet();
		++BuysFailed;
		LastResult = FString::Printf(TEXT("buy=0 kind=product product=%d/%d item=mu.%d reason=inventario cheio (compra estornada)"), BaseIndex, MainIndex, P.ItemId);
		return LastResult;
	}
	// UE-CP-091: historico persistente + expiracao para produtos com duracao
	const double Now = NowSeconds();
	double LastExpire = 0.0;
	for (const FGuid& G : Added)
	{
		FAoaCashPurchaseInfo Pc;
		Pc.ProductKey = FString::Printf(TEXT("product:%d/%d"), BaseIndex, MainIndex);
		Pc.BaseIndex = BaseIndex; Pc.MainIndex = MainIndex; Pc.ItemId = P.ItemId; Pc.ItemName = P.ItemName;
		Pc.Quantity = 1; Pc.CoinValue = P.CoinValue; Pc.DurationSeconds = P.DurationSeconds;
		Pc.InstanceId = G.ToString(); Pc.BoughtAt = Now;
		Pc.ExpireAt = (P.DurationSeconds > 0 && ExpirationEnabled) ? (Now + P.DurationSeconds * DurationScale) : 0.0;
		Pc.bExpired = false;
		LastExpire = Pc.ExpireAt;
		Purchases.Add(MoveTemp(Pc));
	}
	RefreshActiveFlag();
	SaveWallet();
	++BuysOk;
	SyncToServer(Player);
	LastResult = FString::Printf(TEXT("buy=ok kind=product product=%d/%d item=mu.%d (%s) qty=%d cost=%d cash=%lld level=%d duration=%d props=%s sockets=%s expireAt=%.0f purchases=%d activeTimed=%d"),
		P.BaseIndex, P.MainIndex, P.ItemId, *P.ItemName, P.Quantity, P.CoinValue, CashBalance, P.ItemLevel, P.DurationSeconds,
		*GetProductEnhancementText(P), *AoaItemRow::EnhancementText(Enh), LastExpire, Purchases.Num(), GetActiveTimedCount());
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[CashShop]: %s"), *LastResult);
	if (Player) { Player->Notify(FString::Printf(TEXT("Cash Shop: %s comprado por %d %s"), *P.ItemName, P.CoinValue, *CoinName), 3.5f); }
	return LastResult;
}

FString UAoaCashShopSubsystem::BuyPackage(int32 BaseIndex, int32 MainIndex, AAoaCharacter* Player)
{
	FAoaCashPackageInfo P;
	if (!FindPackage(BaseIndex, MainIndex, P))
	{
		++BuysFailed;
		LastResult = FString::Printf(TEXT("buy=0 kind=package package=%d/%d reason=pacote_nao_encontrado_ou_sem_preco"), BaseIndex, MainIndex);
		return LastResult;
	}
	if (CashBalance < P.CoinValue)
	{
		++BuysFailed;
		LastResult = FString::Printf(TEXT("buy=0 kind=package package=%d/%d item=mu.%d reason=Cash insuficiente: precisa %d, tem %lld"), BaseIndex, MainIndex, P.ItemId, P.CoinValue, CashBalance);
		return LastResult;
	}
	UAoaInventoryComponent* Inv = Player ? Player->GetInventory() : nullptr;
	if (!Player || !Inv)
	{
		++BuysFailed;
		LastResult = TEXT("buy=0 reason=sem_jogador_ou_inventario");
		return LastResult;
	}
	// UE-CP-092: expande o pacote nos produtos componentes originais (ProductBaseIndexN/ProductMainIndexN)
	int32 Missing = 0;
	TArray<FAoaCashProductInfo> Comps = ResolvePackageComponents(P, &Missing);
	const bool bFallbackPackageItem = (Comps.Num() == 0);
	if (bFallbackPackageItem)
	{
		// pacote sem componentes resolvidos: entrega o proprio item do pacote (comportamento anterior)
		FAoaCashProductInfo Legacy;
		Legacy.BaseIndex = P.BaseIndex; Legacy.MainIndex = P.MainIndex; Legacy.ItemId = P.ItemId; Legacy.ItemName = P.ItemName;
		Legacy.CoinValue = P.CoinValue; Legacy.Quantity = 1; Legacy.ItemLevel = 0; Legacy.DurationSeconds = 0;
		Comps.Add(MoveTemp(Legacy));
	}
	for (const FAoaCashProductInfo& C : Comps)
	{
		if (!FAoaItemRegistry::Find(FAoaItemRegistry::OriginalDefinitionId(C.ItemId)))
		{
			++BuysFailed;
			LastResult = FString::Printf(TEXT("buy=0 kind=package package=%d/%d reason=componente mu.%d nao registrado"), BaseIndex, MainIndex, C.ItemId);
			return LastResult;
		}
	}
	CashBalance -= P.CoinValue;
	struct FDeliveredItem { FAoaCashProductInfo Comp; FGuid Id; int32 Qty = 1; };
	TArray<FDeliveredItem> Delivered;
	bool bFull = false;
	for (const FAoaCashProductInfo& C : Comps)
	{
		const FName DefId = FAoaItemRegistry::OriginalDefinitionId(C.ItemId);
		const FAoaItemDefinition* Def = FAoaItemRegistry::Find(DefId);
		const FAoaItemEnhancement Enh = BuildProductEnhancement(C);
		const int32 Qty = FMath::Max(1, C.Quantity);
		if (Def && Def->IsStackable())
		{
			FGuid OutId;
			if (Inv->TryAdd(DefId, Qty, -1, -1, OutId).bSuccess)
			{
				FDeliveredItem D; D.Comp = C; D.Id = OutId; D.Qty = Qty; Delivered.Add(MoveTemp(D));
			}
			else { bFull = true; break; }
		}
		else
		{
			for (int32 q = 0; q < Qty; ++q)
			{
				FGuid OutId;
				if (Inv->TryAddEx(DefId, Enh, -1, -1, &OutId).bSuccess)
				{
					FDeliveredItem D; D.Comp = C; D.Id = OutId; D.Qty = 1; Delivered.Add(MoveTemp(D));
				}
				else { bFull = true; break; }
			}
			if (bFull) { break; }
		}
	}
	if (bFull)
	{
		for (const FDeliveredItem& D : Delivered) { Inv->TryRemove(D.Id, D.Qty); }
		CashBalance += P.CoinValue;
		SaveWallet();
		++BuysFailed;
		LastResult = FString::Printf(TEXT("buy=0 kind=package package=%d/%d cat=%d item=mu.%d (%s) reason=inventario cheio (compra estornada)"), BaseIndex, MainIndex, P.Category, P.ItemId, *P.ItemName);
		return LastResult;
	}
	if (P.BonusGP > 0) { CashBalance += P.BonusGP; }
	const double Now = NowSeconds();
	FString Parts;
	int32 DeliveredCount = 0;
	for (const FDeliveredItem& D : Delivered)
	{
		const FAoaCashProductInfo& C = D.Comp;
		FAoaCashPurchaseInfo Pc;
		Pc.ProductKey = FString::Printf(TEXT("package:%d/%d:product:%d/%d"), P.BaseIndex, P.MainIndex, C.BaseIndex, C.MainIndex);
		Pc.BaseIndex = C.BaseIndex; Pc.MainIndex = C.MainIndex; Pc.ItemId = C.ItemId; Pc.ItemName = C.ItemName;
		Pc.Quantity = D.Qty; Pc.CoinValue = C.CoinValue; Pc.DurationSeconds = C.DurationSeconds;
		Pc.InstanceId = D.Id.ToString(); Pc.BoughtAt = Now;
		Pc.ExpireAt = (C.DurationSeconds > 0 && ExpirationEnabled) ? (Now + C.DurationSeconds * DurationScale) : 0.0;
		Pc.bExpired = false;
		const double ThisExpire = Pc.ExpireAt;
		Purchases.Add(MoveTemp(Pc));
		DeliveredCount += D.Qty;
		Parts += FString::Printf(TEXT("%smu.%d x%d dur=%ds%s"), Parts.IsEmpty() ? TEXT("") : TEXT("; "), C.ItemId, D.Qty, C.DurationSeconds,
			C.DurationSeconds > 0 ? *FString::Printf(TEXT("->%.0f"), ThisExpire) : TEXT(""));
	}
	RefreshActiveFlag();
	SaveWallet();
	++BuysOk;
	PackageMissingComponents += Missing;
	if (!bFallbackPackageItem)
	{
		++PackageExpandedBuys;
		PackageItemsDelivered += DeliveredCount;
	}
	SyncToServer(Player);
	LastResult = FString::Printf(TEXT("buy=ok kind=package%s package=%d/%d cat=%d item=mu.%d (%s) components=%d delivered=%d missing=%d cost=%d bonusGP=%d cash=%lld purchases=%d activeTimed=%d parts=[%s]"),
		bFallbackPackageItem ? TEXT(":fallback") : TEXT(":expanded"), P.BaseIndex, P.MainIndex, P.Category, P.ItemId, *P.ItemName,
		Comps.Num(), DeliveredCount, Missing, P.CoinValue, P.BonusGP, CashBalance, Purchases.Num(), GetActiveTimedCount(), *Parts);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[CashShop]: %s"), *LastResult);
	if (Player) { Player->Notify(FString::Printf(TEXT("Cash Shop: pacote %s comprado por %d %s"), *P.ItemName, P.CoinValue, *CoinName), 3.5f); }
	return LastResult;
}
