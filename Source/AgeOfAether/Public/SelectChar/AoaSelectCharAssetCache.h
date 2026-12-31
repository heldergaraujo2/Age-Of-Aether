#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Engine/StreamableManager.h"
#include "AoaSelectCharAssetCache.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UStaticMesh;
class UObject;

/**
 * Shared, game-instance cache for every visual asset needed by the Astrarium presentation actors.
 * Resources are requested asynchronously once during the loading state; later roster updates and
 * hero switches only reuse the cached references (no synchronous loading on click, no duplication).
 */
UCLASS()
class UAoaSelectCharAssetCache : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	/** Starts the asynchronous load once. Safe to call repeatedly. */
	void EnsureRequested();
	/** SC-01G: requests only the modular set assets really referenced by the current roster (late list/updates). */
	void EnsureAdditionalPaths(const TArray<FString>& NewPaths);
	bool ArePathsLoaded(const TArray<FString>& InPaths) const;
	bool HasPendingAdditional() const { return PendingPaths.Num() > 0; }
	int32 GetAdditionalRequestedCount() const { return AdditionalRequested; }
	/** SC-01G test hook: holds the next additional batches as pending until released (delayed final resource). */
	void SetHoldAdditionalForTest(bool bHold) { bHoldAdditionalForTest = bHold; }
	void ReleaseHeldAdditionalForTest();
	bool IsPathRequested(const FString& Path) const { return RequestedPaths.Contains(Path); }
	bool IsReady() const { return bCompleted; }
	bool HasRequestFailed() const { return bFailed; }
	FString GetError() const { return Error; }
	int32 GetRequestedCount() const { return Paths.Num(); }
	int32 GetLoadedCount() const;
	int32 GetMissingCount() const;
	FString GetMissingSummary() const;

	UObject* Find(const FString& Path) const;
	USkeletalMesh* GetSkeletalMesh(const FString& Path) const;
	UStaticMesh* GetStaticMesh(const FString& Path) const;
	UAnimSequence* GetAnim(const FString& Path) const;

	/** Deterministic asset path helpers (shared with hero actor / tests). */
	static FString HeroAsset(const FString& Name) { return FString::Printf(TEXT("/Game/AgeOfAether/Characters/PlayerHero/%s.%s"), *Name, *Name); }
	static FString EquipAsset(const FString& Folder, const FString& Name) { return FString::Printf(TEXT("/Game/AgeOfAether/Equipment/%s/%s.%s"), *Folder, *Name, *Name); }
	static FString DragonArmorAsset(const FString& Name) { return FString::Printf(TEXT("/Game/AgeOfAether/Characters/DragonArmor/%s.%s"), *Name, *Name); }
	static FString DragonRetargetAsset(const FString& Name) { return FString::Printf(TEXT("/Game/AgeOfAether/Characters/DragonArmor/Retarget/%s.%s"), *Name, *Name); }
	static FString DragonWingAsset(const FString& Name) { return FString::Printf(TEXT("/Game/AgeOfAether/Characters/DragonWings/%s.%s"), *Name, *Name); }

protected:
	void HandleAsyncComplete();
	void HandleAdditionalComplete(TArray<FString> Batch);

private:
	UPROPERTY(Transient)
	TMap<FString, TObjectPtr<UObject>> Loaded;

	FStreamableManager Streamable;
	TSharedPtr<FStreamableHandle> Handle;
	TSharedPtr<FStreamableHandle> AdditionalHandle;
	TArray<FSoftObjectPath> Paths;
	TArray<FString> PathStrings;
	TSet<FString> RequestedPaths;
	TSet<FString> PendingPaths;
	TArray<FString> AdditionalHistory;
	TArray<FString> HeldBatch;
	bool bHoldAdditionalForTest = false;
	int32 AdditionalRequested = 0;
	bool bRequested = false;
	bool bCompleted = false;
	bool bFailed = false;
	FString Error;
};
