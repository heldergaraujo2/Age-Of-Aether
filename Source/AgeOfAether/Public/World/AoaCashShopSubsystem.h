#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Items/AoaItemTypes.h"
#include "AoaCashShopSubsystem.generated.h"

class AAoaCharacter;

USTRUCT(BlueprintType)
struct FAoaCashProductInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 BaseIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 MainIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 CoinValue = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") FString ItemName;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 ItemLevel = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 Quantity = 1;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 DurationSeconds = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 SetOption = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 HarmonyOption = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 OptionEx = 0;
	// UE-CP-091: propriedades originais completas do CashShopProduct.txt
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 Option1 = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 Option2 = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 Option3 = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 NewOption = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") TArray<uint8> SocketOptions;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 SocketBonus = 255;

	bool HasDuration() const { return DurationSeconds > 0; }
};

USTRUCT(BlueprintType)
struct FAoaCashPackageInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 Category = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 BaseIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 MainIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 CoinValue = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") FString ItemName;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 BonusGP = 0;
	// UE-CP-092: componentes do pacote (ProductBaseIndex1..10 / ProductMainIndex1..10 do CashShopPackage.txt)
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") TArray<int32> ComponentBase;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") TArray<int32> ComponentMain;
	bool HasComponents() const { return ComponentBase.Num() > 0; }
};

/** UE-CP-091: registro de compra persistido em cashshop_wallet.json (historico + expiracao de itens com duracao). */
USTRUCT(BlueprintType)
struct FAoaCashPurchaseInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "CashShop") FString ProductKey;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 BaseIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 MainIndex = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 ItemId = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") FString ItemName;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 Quantity = 1;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 CoinValue = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") int32 DurationSeconds = 0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") FString InstanceId;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") double BoughtAt = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") double ExpireAt = 0.0;
	UPROPERTY(BlueprintReadOnly, Category = "CashShop") bool bExpired = false;
};

/**
 * Cash Shop original (Data/CashShop/CashShopProduct.txt + CashShopPackage.txt):
 *  - 352 produtos (271 com CoinValue > 0) e 146 pacotes (144 com CoinValue > 0), itens reais mu.<ItemIndex>.
 *  - Moeda propria "Cash Points" persistida em Saved/AoaSaves/cashshop_wallet.json (valor inicial de
 *    runtime.json -> cash_shop.starting_cash, editavel).
 *  - Compra real: valida saldo, debita Cash, adiciona item(ns) ao inventario (com rollback se cheio) e
 *    credita BonusGP de pacotes.
 *  - UE-CP-091: propriedades do produto aplicadas ao item (nivel/luck/additional/harmony/optionEx/sockets),
 *    duracao (ItemDuration: 6h/1d/3d/7d/10d/30d) com historico persistido e remocao automatica ao expirar
 *    (runtime.json -> cash_shop.expiration_enabled / duration_scale).
 */
UCLASS()
class UAoaCashShopSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;
	virtual bool IsTickable() const override { return bHasActiveTimedPurchases; }

	UFUNCTION(BlueprintCallable, Category = "CashShop") void ReloadConfig();
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetProductCount() const { return Products.Num(); }
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetPackageCount() const { return Packages.Num(); }
	UFUNCTION(BlueprintCallable, Category = "CashShop") TArray<FAoaCashProductInfo> GetProducts() const { return Products; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") TArray<FAoaCashPackageInfo> GetPackages() const { return Packages; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") TArray<FAoaCashPurchaseInfo> GetPurchases() const { return Purchases; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") int64 GetCashBalance() const { return CashBalance; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString GetCoinName() const { return CoinName; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString GetCatalogSummary() const;
	UFUNCTION(BlueprintCallable, Category = "CashShop") bool FindProduct(int32 BaseIndex, int32 MainIndex, FAoaCashProductInfo& Out) const;
	UFUNCTION(BlueprintCallable, Category = "CashShop") bool FindPackage(int32 BaseIndex, int32 MainIndex, FAoaCashPackageInfo& Out) const;
	// ---- UE-CP-092: expansao de pacotes nos produtos componentes originais
	bool FindProductByBase(int32 BaseIndex, FAoaCashProductInfo& Out) const;
	int32 GetAllProductCount() const { return AllProducts.Num(); }
	TArray<FAoaCashProductInfo> ResolvePackageComponents(const FAoaCashPackageInfo& Pkg, int32* OutMissing = nullptr) const;
	FString GetPackageDetailText(const FAoaCashPackageInfo& Pkg) const;
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetPackageExpandedBuys() const { return PackageExpandedBuys; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetPackageItemsDelivered() const { return PackageItemsDelivered; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetPackageMissingComponents() const { return PackageMissingComponents; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") bool AddCash(int64 Amount);
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString BuyProduct(int32 BaseIndex, int32 MainIndex, AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString BuyPackage(int32 BaseIndex, int32 MainIndex, AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString GetLastResult() const { return LastResult; }

	// ---- UE-CP-091: propriedades, duracao e historico persistido
	FAoaItemEnhancement BuildProductEnhancement(const FAoaCashProductInfo& P) const;
	FString GetProductEnhancementText(const FAoaCashProductInfo& P) const;
	FString GetProductDetailText(const FAoaCashProductInfo& P) const;
	/** Remove do inventario e marca como expiradas as compras temporarias vencidas (persiste carteira). */
	void ProcessExpired(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString ExpireAllNow(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "CashShop") void AddTimeOffset(double Seconds);
	UFUNCTION(BlueprintCallable, Category = "CashShop") double GetTimeOffset() const { return TimeOffsetSeconds; }
	double NowSeconds() const;
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString GetPurchasesSummary() const;
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetPurchaseCount() const { return Purchases.Num(); }
	// UE-CP-100: sincronizacao com o GameServer/DataServer (C2 F3 55 -> DataServer 0x18:30/31/32/33) e recarga (D2 01)
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString SyncToServer(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString PullFromServer(AAoaCharacter* Player);
	UFUNCTION(BlueprintCallable, Category = "CashShop") FString GetServerWalletText() const;
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetActiveTimedCount() const;
	UFUNCTION(BlueprintCallable, Category = "CashShop") int32 GetExpiredCount() const { return ExpiredCount; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") bool IsExpirationEnabled() const { return ExpirationEnabled; }
	UFUNCTION(BlueprintCallable, Category = "CashShop") double GetDurationScale() const { return DurationScale; }

private:
	bool LoadRuntime();
	void LoadCatalog();
	bool LoadWallet();
	bool SaveWallet() const;
	void RefreshActiveFlag();

	TArray<FAoaCashProductInfo> Products;
	TArray<FAoaCashProductInfo> AllProducts; // catalogo completo (inclui produtos gratuitos usados como componentes de pacote)
	TArray<FAoaCashPackageInfo> Packages;
	TArray<FAoaCashPurchaseInfo> Purchases;
	int64 CashBalance = 0;
	int64 StartingCash = 1000;
	FString CoinName = TEXT("Cash Points");
	FString WalletFile;
	FString LastResult = TEXT("nenhuma compra executada");
	int32 BuysOk = 0;
	int32 BuysFailed = 0;
	bool ExpirationEnabled = true;
	double DurationScale = 1.0;
	double TimeOffsetSeconds = 0.0;
	double NextExpireCheck = 0.0;
	bool bHasActiveTimedPurchases = false;
	int32 ExpiredCount = 0;
	int32 PackageExpandedBuys = 0;
	int32 PackageItemsDelivered = 0;
	int32 PackageMissingComponents = 0;
};
