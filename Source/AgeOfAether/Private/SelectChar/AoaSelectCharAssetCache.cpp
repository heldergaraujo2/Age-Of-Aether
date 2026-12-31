#include "SelectChar/AoaSelectCharAssetCache.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/Paths.h"

void UAoaSelectCharAssetCache::EnsureRequested()
{
	if (bRequested) { return; }
	bRequested = true;
	bCompleted = false; bFailed = false; Error.Empty();
	static const TCHAR* HeroNames[] = {
		TEXT("PlayerHero_BaseArmor"), TEXT("PlayerHero_BaseHelm"), TEXT("PlayerHero_BaseGlove"), TEXT("PlayerHero_BasePant"), TEXT("PlayerHero_BaseBoot"),
		TEXT("PlayerHero_EquipHelm"), TEXT("PlayerHero_EquipArmor"), TEXT("PlayerHero_EquipGlove"), TEXT("PlayerHero_EquipPant"), TEXT("PlayerHero_EquipBoot")
	};
	for (const TCHAR* N : HeroNames) { Paths.Add(FSoftObjectPath(HeroAsset(N))); }
	for (int32 I = 0; I <= 17; ++I) { Paths.Add(FSoftObjectPath(HeroAsset(FString::Printf(TEXT("PlayerHero_Act%02d"), I)))); }
	static const TCHAR* RawActs[] = {
		TEXT("PlayerHero_Act218"), TEXT("PlayerHero_Act046"), TEXT("PlayerHero_Act050"), TEXT("PlayerHero_Act051"), TEXT("PlayerHero_Act148"),
		TEXT("PlayerHero_Act038"), TEXT("PlayerHero_Act025"), TEXT("PlayerHero_Act027"), TEXT("PlayerHero_Act034"), TEXT("PlayerHero_Act047"),
		TEXT("PlayerHero_Act015")
	};
	for (const TCHAR* N : RawActs) { Paths.Add(FSoftObjectPath(HeroAsset(N))); }
	static const TCHAR* Equip[][2] = {
		{TEXT("Sword01"), TEXT("Sword01")}, {TEXT("Sword02"), TEXT("Sword02")}, {TEXT("Sword03"), TEXT("Sword03")}, {TEXT("Axe01"), TEXT("Axe01")},
		{TEXT("Shield01"), TEXT("Shield01")}, {TEXT("Shield02"), TEXT("Shield02")}, {TEXT("Shield03"), TEXT("Shield03")},
		{TEXT("Wing02"), TEXT("Wing02")}, {TEXT("Wing02"), TEXT("Wing02_Act00")}
	};
	for (const auto& E : Equip) { Paths.Add(FSoftObjectPath(EquipAsset(E[0], E[1]))); }
	static const TCHAR* DragonArmor[] = {
		TEXT("SK_Dragon_Helm"), TEXT("SK_Dragon_Armor"), TEXT("SK_Dragon_Gloves"), TEXT("SK_Dragon_Pants"), TEXT("SK_Dragon_Boots"),
		TEXT("AN_Vigilia")
	};
	for (const TCHAR* N : DragonArmor) { Paths.Add(FSoftObjectPath(DragonArmorAsset(N))); }
	static const TCHAR* DragonRetarget[] = {
		TEXT("AN_Dragon_WalkOriginal"), TEXT("AN_Dragon_RunOriginal"), TEXT("AN_Dragon_Attack1Original"), TEXT("AN_Dragon_Skill1Original")
	};
	for (const TCHAR* N : DragonRetarget) { Paths.Add(FSoftObjectPath(DragonRetargetAsset(N))); }
	static const TCHAR* Wings[] = {
		TEXT("SK_Asas_Dragon"), TEXT("AN_Asas_Abrir"), TEXT("AN_Asas_Impulso"), TEXT("AN_Asas_Planar"), TEXT("AN_Asas_Pouso"),
		TEXT("AN_Asas_Recolher"), TEXT("AN_Asas_Repouso"), TEXT("AN_Asas_Vigilia"), TEXT("AN_Asas_Voo")
	};
	for (const TCHAR* N : Wings) { Paths.Add(FSoftObjectPath(DragonWingAsset(N))); }
	PathStrings.Reset();
	for (const FSoftObjectPath& P : Paths) { const FString S = P.ToString(); PathStrings.Add(S); RequestedPaths.Add(S); }
	Handle = Streamable.RequestAsyncLoad(Paths, FStreamableDelegate::CreateUObject(this, &UAoaSelectCharAssetCache::HandleAsyncComplete), FStreamableManager::AsyncLoadHighPriority);
	if (!Handle.IsValid())
	{
		bCompleted = true; bFailed = true; Error = TEXT("nao foi possivel iniciar o carregamento assincrono dos assets do Astrario");
		UE_LOG(LogTemp, Error, TEXT("AgeOfAether[SelectChar]: %s"), *Error);
	}
}

void UAoaSelectCharAssetCache::EnsureAdditionalPaths(const TArray<FString>& NewPaths)
{
	TArray<FString> Batch;
	for (const FString& P : NewPaths)
	{
		if (P.IsEmpty() || RequestedPaths.Contains(P)) { continue; }
		// Forbidden single-promotion intermediates must never enter the active cache/preload, even if a stale caller passes them.
		if (P.Contains(TEXT("MG_02")) || P.Contains(TEXT("DL_02")) || P.Contains(TEXT("RF_02")))
		{
			UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: caminho intermediario proibido ignorado no cache: %s"), *P);
			continue;
		}
		RequestedPaths.Add(P);
		PendingPaths.Add(P);
		Batch.Add(P);
	}
	if (Batch.Num() == 0) { return; }
	AdditionalRequested += Batch.Num();
	if (bHoldAdditionalForTest)
	{
		HeldBatch.Append(Batch);
		UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: cache modular retido para teste lote=%d pendentes=%d (recurso final em atraso)"), Batch.Num(), PendingPaths.Num());
		return;
	}
	TArray<FSoftObjectPath> SoftPaths;
	for (const FString& P : Batch) { SoftPaths.Add(FSoftObjectPath(P)); }
	AdditionalHistory.Append(Batch);
	AdditionalHandle = Streamable.RequestAsyncLoad(SoftPaths, FStreamableDelegate::CreateUObject(this, &UAoaSelectCharAssetCache::HandleAdditionalComplete, Batch), FStreamableManager::AsyncLoadHighPriority);
	if (!AdditionalHandle.IsValid())
	{
		for (const FString& P : Batch)
		{
			UObject* Obj = Streamable.LoadSynchronous(FSoftObjectPath(P), false);
			if (!Obj) { Obj = LoadObject<UObject>(nullptr, *P); }
			Loaded.Add(P, Obj);
			PendingPaths.Remove(P);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: cache modular solicitado lote=%d total_extra=%d pendentes=%d"), Batch.Num(), AdditionalRequested, PendingPaths.Num());
}

void UAoaSelectCharAssetCache::ReleaseHeldAdditionalForTest()
{
	bHoldAdditionalForTest = false;
	TArray<FString> Batch = MoveTemp(HeldBatch);
	HeldBatch.Reset();
	if (Batch.Num() > 0) { HandleAdditionalComplete(MoveTemp(Batch)); }
}

void UAoaSelectCharAssetCache::HandleAdditionalComplete(TArray<FString> Batch)
{
	for (const FString& P : Batch)
	{
		if (Loaded.Contains(P)) { PendingPaths.Remove(P); continue; }
		UObject* Obj = Streamable.LoadSynchronous(FSoftObjectPath(P), false);
		if (!Obj) { Obj = LoadObject<UObject>(nullptr, *P); }
		if (Obj) { Loaded.Add(P, Obj); }
		else { Loaded.Add(P, nullptr); UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: recurso modular ausente %s (falha isolada)."), *P); }
		PendingPaths.Remove(P);
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: cache modular concluido lote=%d pendentes=%d"), Batch.Num(), PendingPaths.Num());
}

bool UAoaSelectCharAssetCache::ArePathsLoaded(const TArray<FString>& InPaths) const
{
	for (const FString& P : InPaths)
	{
		if (P.IsEmpty()) { continue; }
		if (PendingPaths.Contains(P) || !Loaded.Contains(P)) { return false; }
	}
	return true;
}

void UAoaSelectCharAssetCache::HandleAsyncComplete()
{
	bool bAnyMissing = false;
	for (int32 I = 0; I < Paths.Num(); ++I)
	{
		const FString Path = Paths[I].ToString();
		UObject* Obj = Streamable.LoadSynchronous(Paths[I], false);
		if (!Obj) { Obj = LoadObject<UObject>(nullptr, *Path); }
		if (Obj) { Loaded.Add(Path, Obj); }
		else { Loaded.Add(Path, nullptr); bAnyMissing = true; }
	}
	bCompleted = true;
	bFailed = false;
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[SelectChar]: cache de aparencia carregado assets=%d carregados=%d ausentes=%d"), Paths.Num(), GetLoadedCount(), GetMissingCount());
	if (bAnyMissing) { UE_LOG(LogTemp, Warning, TEXT("AgeOfAether[SelectChar]: assets ausentes (falha isolada por vaga): %s"), *GetMissingSummary()); }
}

int32 UAoaSelectCharAssetCache::GetLoadedCount() const
{
	int32 Count = 0;
	for (const TPair<FString, TObjectPtr<UObject>>& Pair : Loaded) { if (Pair.Value) { ++Count; } }
	return Count;
}

int32 UAoaSelectCharAssetCache::GetMissingCount() const
{
	int32 Count = 0;
	for (const TPair<FString, TObjectPtr<UObject>>& Pair : Loaded) { if (!Pair.Value) { ++Count; } }
	return Count;
}

FString UAoaSelectCharAssetCache::GetMissingSummary() const
{
	FString Out;
	for (const TPair<FString, TObjectPtr<UObject>>& Pair : Loaded)
	{
		if (!Pair.Value) { Out += (Out.IsEmpty() ? TEXT("") : TEXT(", ")) + FPaths::GetBaseFilename(Pair.Key); }
	}
	return Out;
}

UObject* UAoaSelectCharAssetCache::Find(const FString& Path) const
{
	if (const TObjectPtr<UObject>* Found = Loaded.Find(Path)) { return Found->Get(); }
	return nullptr;
}

USkeletalMesh* UAoaSelectCharAssetCache::GetSkeletalMesh(const FString& Path) const { return Cast<USkeletalMesh>(Find(Path)); }
UStaticMesh* UAoaSelectCharAssetCache::GetStaticMesh(const FString& Path) const { return Cast<UStaticMesh>(Find(Path)); }
UAnimSequence* UAoaSelectCharAssetCache::GetAnim(const FString& Path) const { return Cast<UAnimSequence>(Find(Path)); }
