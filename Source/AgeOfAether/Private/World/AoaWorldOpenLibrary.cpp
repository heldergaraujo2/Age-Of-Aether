#include "World/AoaWorldOpenLibrary.h"

#if WITH_EDITOR
#include "Engine/World.h"
#include "GameFramework/WorldSettings.h"
#include "WorldPartition/WorldPartition.h"
#include "WorldPartition/WorldPartitionRuntimeHash.h"
#include "WorldPartition/RuntimeHashSet/WorldPartitionRuntimeHashSet.h"
#include "WorldPartition/RuntimeHashSet/RuntimePartitionLHGrid.h"
#include "WorldPartition/RuntimeHashSet/RuntimePartition.h"

namespace
{
	UWorld* ResolveWorld(UObject* Ctx)
	{
		if (Ctx) { if (UWorld* W = Ctx->GetWorld()) { return W; } }
		return nullptr;
	}

	bool SetIntProp(UObject* Obj, FName Name, int64 Value)
	{
		if (!Obj) { return false; }
		FProperty* P = FindFProperty<FProperty>(Obj->GetClass(), Name);
		if (!P) { return false; }
		if (FUInt32Property* UP = CastField<FUInt32Property>(P)) { UP->SetPropertyValue_InContainer(Obj, (uint32)Value); return true; }
		if (FIntProperty* IP = CastField<FIntProperty>(P)) { IP->SetPropertyValue_InContainer(Obj, (int32)Value); return true; }
		if (FInt64Property* I64 = CastField<FInt64Property>(P)) { I64->SetPropertyValue_InContainer(Obj, Value); return true; }
		if (FFloatProperty* FP = CastField<FFloatProperty>(P)) { FP->SetPropertyValue_InContainer(Obj, (float)Value); return true; }
		if (FDoubleProperty* DP = CastField<FDoubleProperty>(P)) { DP->SetPropertyValue_InContainer(Obj, (double)Value); return true; }
		return false;
	}

	bool SetBoolProp(UObject* Obj, FName Name, bool bValue)
	{
		if (!Obj) { return false; }
		FBoolProperty* P = FindFProperty<FBoolProperty>(Obj->GetClass(), Name);
		if (!P) { return false; }
		P->SetPropertyValue_InContainer(Obj, bValue);
		return true;
	}

	FString GetIntProp(UObject* Obj, FName Name)
	{
		if (!Obj) { return TEXT("?"); }
		FProperty* P = FindFProperty<FProperty>(Obj->GetClass(), Name);
		if (!P) { return TEXT("?"); }
		if (FUInt32Property* UP = CastField<FUInt32Property>(P)) { return FString::FromInt(UP->GetPropertyValue_InContainer(Obj)); }
		if (FIntProperty* IP = CastField<FIntProperty>(P)) { return FString::FromInt(IP->GetPropertyValue_InContainer(Obj)); }
		if (FFloatProperty* FP = CastField<FFloatProperty>(P)) { return FString::SanitizeFloat(FP->GetPropertyValue_InContainer(Obj)); }
		return TEXT("?");
	}

	const URuntimePartition* FindMain(const UWorldPartitionRuntimeHashSet* HS)
	{
		if (!HS) { return nullptr; }
		TArray<FName> Names = HS->GetRuntimePartitionNames();
		if (Names.Num() <= 0) { return nullptr; }
		return HS->GetRuntimePartition(Names[0]);
	}
}

bool UAoaWorldOpenLibrary::ConfigureWorldPartition(UObject* WorldContextObject, int32 CellSize, int32 LoadingRange)
{
	UWorld* World = ResolveWorld(WorldContextObject);
	if (!World) { UE_LOG(LogTemp, Warning, TEXT("AoAWorldOpen: ConfigureWorldPartition sem mundo")); return false; }
	AWorldSettings* WS = World->GetWorldSettings();
	UWorldPartition* WP = WS ? WS->GetWorldPartition() : nullptr;
	if (!WP) { UE_LOG(LogTemp, Warning, TEXT("AoAWorldOpen: mundo sem WorldPartition")); return false; }
	UWorldPartitionRuntimeHashSet* HS = Cast<UWorldPartitionRuntimeHashSet>(WP->RuntimeHash);
	if (!HS)
	{
		// Converte o hash atual para RuntimeHashSet, mantendo o que for suportado.
		WP->SetRuntimeHashClass(UWorldPartitionRuntimeHashSet::StaticClass());
		HS = Cast<UWorldPartitionRuntimeHashSet>(WP->RuntimeHash);
	}
	if (!HS) { UE_LOG(LogTemp, Warning, TEXT("AoAWorldOpen: RuntimeHashSet indisponivel")); return false; }
	TArray<FName> Names = HS->GetRuntimePartitionNames();
	if (Names.Num() <= 0)
	{
		// Cria MainPartition se o hash veio vazio.
		HS->AddRuntimePartition(TEXT("MainPartition"), URuntimePartitionLHGrid::StaticClass());
		Names = HS->GetRuntimePartitionNames();
	}
	bool bOk = false;
	for (int32 i = 0; i < Names.Num(); ++i)
	{
		URuntimePartition* Part = HS->GetRuntimePartition(Names[i]);
		if (!Part) { continue; }
		SetIntProp(Part, TEXT("LoadingRange"), LoadingRange);
		if (Cast<URuntimePartitionLHGrid>(Part))
		{
			SetIntProp(Part, TEXT("CellSize"), CellSize);
			SetBoolProp(Part, TEXT("bIs2D"), true);
		}
		HS->OnRuntimePartitionChanged(Part);
		// HLODs: cada nivel espacial dobra a celula e a distancia.
		TArray<FName> HNames = HS->GetHLODSetupNames(Names[i]);
		for (int32 h = 0; h < HNames.Num(); ++h)
		{
			URuntimePartition* HP = HS->GetHLODSetupPartition(Names[i], HNames[h]);
			if (!HP) { continue; }
			const int64 Scale = (int64)2 << (h + 1); // 4x, 8x...
			SetIntProp(HP, TEXT("LoadingRange"), (int64)LoadingRange * Scale);
			if (Cast<URuntimePartitionLHGrid>(HP))
			{
				SetIntProp(HP, TEXT("CellSize"), (int64)CellSize * Scale);
				SetBoolProp(HP, TEXT("bIs2D"), true);
			}
			HS->OnRuntimePartitionChanged(HP);
		}
		bOk = true;
	}
	WP->Modify();
	HS->Modify();
	UE_LOG(LogTemp, Display, TEXT("AoAWorldOpen: WorldPartition configurado cell=%d loading=%d parts=%d ok=%d"), CellSize, LoadingRange, Names.Num(), bOk ? 1 : 0);
	return bOk;
}

FString UAoaWorldOpenLibrary::DescribeWorldPartition(UObject* WorldContextObject)
{
	UWorld* World = ResolveWorld(WorldContextObject);
	if (!World) { return TEXT("no_world"); }
	AWorldSettings* WS = World->GetWorldSettings();
	UWorldPartition* WP = WS ? WS->GetWorldPartition() : nullptr;
	if (!WP) { return TEXT("no_world_partition"); }
	UWorldPartitionRuntimeHashSet* HS = Cast<UWorldPartitionRuntimeHashSet>(WP->RuntimeHash);
	if (!HS) { return FString::Printf(TEXT("world_partition hash=%s"), WP->RuntimeHash ? *WP->RuntimeHash->GetClass()->GetName() : TEXT("null")); }
	FString Out = FString::Printf(TEXT("world=%s hash=%s streaming=%d parts=%d"), *World->GetMapName(), *HS->GetClass()->GetName(), WP->IsStreamingEnabled() ? 1 : 0, HS->GetRuntimePartitionNames().Num());
	TArray<FName> Names = HS->GetRuntimePartitionNames();
	for (const FName& N : Names)
	{
		const URuntimePartition* P = HS->GetRuntimePartition(N);
		FString H = TEXT("");
		for (const FName& HN : HS->GetHLODSetupNames(N))
		{
			const URuntimePartition* HP = HS->GetHLODSetupPartition(N, HN);
			H += FString::Printf(TEXT(" [%s cell=%s range=%s]"), *HN.ToString(), *GetIntProp((UObject*)HP, TEXT("CellSize")), *GetIntProp((UObject*)HP, TEXT("LoadingRange")));
		}
		Out += FString::Printf(TEXT(" | grid=%s cell=%s range=%s%s"), *N.ToString(), *GetIntProp((UObject*)P, TEXT("CellSize")), *GetIntProp((UObject*)P, TEXT("LoadingRange")), *H);
	}
	return Out;
}

bool UAoaWorldOpenLibrary::FinalizeWorldPartition(UObject* WorldContextObject)
{
	UWorld* World = ResolveWorld(WorldContextObject);
	if (!World) { return false; }
	AWorldSettings* WS = World->GetWorldSettings();
	UWorldPartition* WP = WS ? WS->GetWorldPartition() : nullptr;
	if (!WP) { return false; }
	UWorldPartitionRuntimeHashSet* HS = Cast<UWorldPartitionRuntimeHashSet>(WP->RuntimeHash);
	if (!HS) { return false; }
	for (const FName& N : HS->GetRuntimePartitionNames())
	{
		if (URuntimePartition* P = HS->GetRuntimePartition(N)) { HS->OnRuntimePartitionChanged(P); }
	}
	WP->Modify(); HS->Modify();
	return true;
}
#else
bool UAoaWorldOpenLibrary::ConfigureWorldPartition(UObject* WorldContextObject, int32 CellSize, int32 LoadingRange) { return false; }
FString UAoaWorldOpenLibrary::DescribeWorldPartition(UObject* WorldContextObject) { return TEXT("editor_only"); }
bool UAoaWorldOpenLibrary::FinalizeWorldPartition(UObject* WorldContextObject) { return false; }
#endif
