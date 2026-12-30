#include "World/AoaIcarusIIAnimator.h"
#include "World/AoaIcarusIIAnimData.h"

#include "Components/MeshComponent.h"
#include "Components/SceneComponent.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace
{
	bool ReadU16(const uint8*& P, const uint8* End, uint16& Out)
	{
		if (End - P < 2) { return false; }
		FMemory::Memcpy(&Out, P, 2); P += 2; return true;
	}
	bool ReadU32(const uint8*& P, const uint8* End, uint32& Out)
	{
		if (End - P < 4) { return false; }
		FMemory::Memcpy(&Out, P, 4); P += 4; return true;
	}
	bool ReadF32(const uint8*& P, const uint8* End, float& Out)
	{
		if (End - P < 4) { return false; }
		FMemory::Memcpy(&Out, P, 4); P += 4; return true;
	}
	bool ReadFloats(const uint8*& P, const uint8* End, TArray<float>& Out, int32 Count)
	{
		const int32 Bytes = Count * 4;
		if (Count < 0 || End - P < Bytes) { return false; }
		Out.SetNumUninitialized(Count);
		if (Bytes > 0) { FMemory::Memcpy(Out.GetData(), P, Bytes); P += Bytes; }
		return true;
	}
	bool ReadString(const uint8*& P, const uint8* End, FString& Out)
	{
		uint16 Len = 0;
		if (!ReadU16(P, End, Len) || End - P < Len) { return false; }
		Out.Reset(Len);
		for (uint16 i = 0; i < Len; ++i) { Out.AppendChar(static_cast<TCHAR>(P[i])); }
		P += Len;
		return true;
	}
}

AAoaIcarusIIAnimator::AAoaIcarusIIAnimator()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = true;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
}

void AAoaIcarusIIAnimator::BeginPlay()
{
	Super::BeginPlay();
	if (!bParsed) { ParsePayload(); }
	BindChildActors();
	SetupEmissiveMaterials();
	ApplyTransforms(Elapsed);
	ApplyEmissive(Elapsed);
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[IcarusII]: animador iniciado tracks=%d emissivos=%d atores=%d duracao=%.2f"), Tracks.Num(), Emissives.Num(), BoundActors.Num(), Duration);
}

void AAoaIcarusIIAnimator::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bParsed) { return; }
	if (BindsNeedRefresh())
	{
		BindChildActors();
	}
	if (bPlayAnimation)
	{
		Elapsed += DeltaSeconds * PlayRate;
		if (Duration > 0.0f)
		{
			Elapsed = FMath::Fmod(Elapsed, Duration);
			if (Elapsed < 0.0f) { Elapsed += Duration; }
		}
	}
	ApplyTransforms(Elapsed);
	ApplyEmissive(Elapsed);
}

bool AAoaIcarusIIAnimator::BindsNeedRefresh()
{
	if (!bBindingsBuilt) { return true; }
	for (const auto& Pair : BoundActors)
	{
		if (!Pair.Value.IsValid()) { return true; }
	}
	return false;
}

bool AAoaIcarusIIAnimator::ParsePayload()
{
	Tracks.Reset();
	Emissives.Reset();
	bParsed = false;
	if (!AnimData || AnimData->Payload.Num() < 32) { return false; }
	const uint8* P = AnimData->Payload.GetData();
	const uint8* End = P + AnimData->Payload.Num();
	char Magic[4] = {};
	FMemory::Memcpy(Magic, P, 4); P += 4;
	if (FMemory::Memcmp(Magic, "IC2A", 4) != 0) { UE_LOG(LogTemp, Error, TEXT("AoaIcarusIIAnimator: payload sem assinatura IC2A")); return false; }
	uint32 Version = 0, TKC = 0, TC = 0, EKC = 0, EC = 0;
	float Dur = 24.0f;
	if (!ReadU32(P, End, Version) || !ReadF32(P, End, Dur) || !ReadU32(P, End, TKC) || !ReadU32(P, End, TC) || !ReadU32(P, End, EKC) || !ReadU32(P, End, EC))
	{
		return false;
	}
	if (Version != 1 || TKC == 0 || TC == 0)
	{
		UE_LOG(LogTemp, Error, TEXT("AoaIcarusIIAnimator: payload versao/campos invalidos v=%u keys=%u tracks=%u"), Version, TKC, TC);
		return false;
	}
	Duration = Dur;
	TransformKeyCount = static_cast<int32>(TKC);
	EmissiveKeyCount = static_cast<int32>(EKC);
	Tracks.Reserve(static_cast<int32>(TC));
	for (uint32 t = 0; t < TC; ++t)
	{
		FTransformTrack Track;
		FString Label;
		if (!ReadString(P, End, Label)) { return false; }
		Track.Key = FName(*Label);
		if (!ReadFloats(P, End, Track.Loc, TransformKeyCount * 3)) { return false; }
		if (!ReadFloats(P, End, Track.Rot, TransformKeyCount * 4)) { return false; }
		if (!ReadFloats(P, End, Track.Scale, TransformKeyCount * 3)) { return false; }
		Tracks.Add(MoveTemp(Track));
	}
	Emissives.Reserve(static_cast<int32>(EC));
	for (uint32 e = 0; e < EC; ++e)
	{
		FEmissiveTrack Track;
		if (!ReadString(P, End, Track.Name)) { return false; }
		if (!ReadFloats(P, End, Track.RGB, EmissiveKeyCount * 3)) { return false; }
		Emissives.Add(MoveTemp(Track));
	}
	bParsed = true;
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[IcarusII]: payload ok duration=%.2f transformKeys=%d tracks=%d emissiveKeys=%d emissives=%d"), Duration, TransformKeyCount, Tracks.Num(), EmissiveKeyCount, Emissives.Num());
	return true;
}

void AAoaIcarusIIAnimator::RebuildBindings()
{
	BindChildActors();
}

void AAoaIcarusIIAnimator::BindChildActors()
{
	BoundActors.Reset();
	bBindingsBuilt = true;
	UWorld* World = GetWorld();
	if (!World) { return; }
	for (TActorIterator<AActor> It(World); It; ++It)
	{
		AActor* A = *It;
		if (!A || A == this) { continue; }
		if (A->GetAttachParentActor() != this) { continue; }
		static const FString Prefix(TEXT("IC2Track:"));
		for (const FName& Tag : A->Tags)
		{
			const FString S = Tag.ToString();
			if (S.StartsWith(Prefix))
			{
				const FName Key(*S.Mid(Prefix.Len()));
				BoundActors.Add(Key, A);
				break;
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[IcarusII]: bindings atores=%d tracks=%d"), BoundActors.Num(), Tracks.Num());
}

void AAoaIcarusIIAnimator::SetupEmissiveMaterials()
{
	RuntimeMIDs.Reset();
	EmissiveByName.Reset();
	for (int32 i = 0; i < Emissives.Num(); ++i)
	{
		Emissives[i].RuntimeMIDIndex = INDEX_NONE;
		const FString Path = MaterialAssetFolder + Emissives[i].Name + TEXT(".") + Emissives[i].Name;
		UMaterialInterface* BaseMat = LoadObject<UMaterialInterface>(nullptr, *Path);
		if (!BaseMat)
		{
			UE_LOG(LogTemp, Warning, TEXT("AoaIcarusIIAnimator: material emissivo nao encontrado %s"), *Path);
			continue;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(BaseMat, this);
		if (!MID) { continue; }
		const int32 MidIndex = RuntimeMIDs.Add(MID);
		Emissives[i].RuntimeMIDIndex = MidIndex;
		EmissiveByName.Add(Emissives[i].Name, MidIndex);
	}
	if (EmissiveByName.Num() == 0) { return; }
	int32 Replaced = 0;
	for (const auto& Pair : BoundActors)
	{
		AActor* A = Pair.Value.Get();
		if (!A) { continue; }
		TArray<UMeshComponent*> Meshes;
		A->GetComponents<UMeshComponent>(Meshes);
		for (UMeshComponent* Mesh : Meshes)
		{
			if (!Mesh) { continue; }
			const int32 NumMats = Mesh->GetNumMaterials();
			for (int32 m = 0; m < NumMats; ++m)
			{
				UMaterialInterface* Cur = Mesh->GetMaterial(m);
				if (!Cur) { continue; }
				const int32* MidIndex = EmissiveByName.Find(Cur->GetName());
				if (MidIndex && RuntimeMIDs.IsValidIndex(*MidIndex) && RuntimeMIDs[*MidIndex])
				{
					Mesh->SetMaterial(m, RuntimeMIDs[*MidIndex]);
					++Replaced;
				}
			}
		}
	}
	UE_LOG(LogTemp, Log, TEXT("AgeOfAether[IcarusII]: materiais emissivos MIDs=%d slots_substituidos=%d"), RuntimeMIDs.Num(), Replaced);
}

void AAoaIcarusIIAnimator::ApplyTransforms(float TimeSeconds)
{
	if (!bParsed || Tracks.Num() == 0 || TransformKeyCount <= 0) { return; }
	const float T = Duration > 0.0f ? FMath::Fmod(FMath::Max(TimeSeconds, 0.0f), Duration) : 0.0f;
	const float FIdx = Duration > 0.0f ? (T / Duration) * static_cast<float>(TransformKeyCount - 1) : 0.0f;
	int32 I0 = FMath::Clamp(FMath::FloorToInt(FIdx), 0, TransformKeyCount - 1);
	int32 I1 = FMath::Min(I0 + 1, TransformKeyCount - 1);
	const float Alpha = FMath::Clamp(FIdx - static_cast<float>(I0), 0.0f, 1.0f);
	for (const FTransformTrack& Track : Tracks)
	{
		const TWeakObjectPtr<AActor>* Found = BoundActors.Find(Track.Key);
		AActor* A = Found ? Found->Get() : nullptr;
		if (!A) { continue; }
		const float* L0 = &Track.Loc[I0 * 3]; const float* L1 = &Track.Loc[I1 * 3];
		const float* S0 = &Track.Scale[I0 * 3]; const float* S1 = &Track.Scale[I1 * 3];
		const float* R0 = &Track.Rot[I0 * 4]; const float* R1 = &Track.Rot[I1 * 4];
		const FVector Loc(
			FMath::Lerp(L0[0], L1[0], Alpha),
			FMath::Lerp(L0[1], L1[1], Alpha),
			FMath::Lerp(L0[2], L1[2], Alpha));
		const FVector Scale(
			FMath::Lerp(S0[0], S1[0], Alpha),
			FMath::Lerp(S0[1], S1[1], Alpha),
			FMath::Lerp(S0[2], S1[2], Alpha));
		FQuat Q0(R0[0], R0[1], R0[2], R0[3]); Q0.Normalize();
		FQuat Q1(R1[0], R1[1], R1[2], R1[3]); Q1.Normalize();
		const FQuat Rot = FQuat::Slerp(Q0, Q1, Alpha);
		FTransform Xf(Rot, Loc, Scale);
		A->SetActorRelativeTransform(Xf, false, nullptr, ETeleportType::None);
	}
}

void AAoaIcarusIIAnimator::ApplyEmissive(float TimeSeconds)
{
	if (!bParsed || Emissives.Num() == 0 || EmissiveKeyCount <= 0) { return; }
	const float T = Duration > 0.0f ? FMath::Fmod(FMath::Max(TimeSeconds, 0.0f), Duration) : 0.0f;
	const float FIdx = Duration > 0.0f ? (T / Duration) * static_cast<float>(EmissiveKeyCount - 1) : 0.0f;
	const int32 I0 = FMath::Clamp(FMath::FloorToInt(FIdx), 0, EmissiveKeyCount - 1);
	const int32 I1 = FMath::Min(I0 + 1, EmissiveKeyCount - 1);
	const float Alpha = FMath::Clamp(FIdx - static_cast<float>(I0), 0.0f, 1.0f);
	for (const FEmissiveTrack& Track : Emissives)
	{
		if (!RuntimeMIDs.IsValidIndex(Track.RuntimeMIDIndex)) { continue; }
		UMaterialInstanceDynamic* MID = RuntimeMIDs[Track.RuntimeMIDIndex];
		if (!MID) { continue; }
		const float* C0 = &Track.RGB[I0 * 3]; const float* C1 = &Track.RGB[I1 * 3];
		const FLinearColor Color(
			FMath::Lerp(C0[0], C1[0], Alpha),
			FMath::Lerp(C0[1], C1[1], Alpha),
			FMath::Lerp(C0[2], C1[2], Alpha),
			1.0f);
		MID->SetVectorParameterValue(TEXT("EmissiveFactor"), Color);
	}
}

void AAoaIcarusIIAnimator::SetAnimationTime(float TimeSeconds)
{
	Elapsed = Duration > 0.0f ? FMath::Fmod(FMath::Max(TimeSeconds, 0.0f), Duration) : TimeSeconds;
	if (!bParsed) { ParsePayload(); }
	if (!bBindingsBuilt) { BindChildActors(); }
	ApplyTransforms(Elapsed);
	ApplyEmissive(Elapsed);
}

FString AAoaIcarusIIAnimator::DescribeAnimation() const
{
	return FString::Printf(TEXT("IcarusII animator: tracks=%d bound=%d emissives=%d mids=%d keys=%d duration=%.2f t=%.2f parsed=%d playing=%d"),
		Tracks.Num(), BoundActors.Num(), Emissives.Num(), RuntimeMIDs.Num(), TransformKeyCount, Duration, Elapsed, bParsed ? 1 : 0, bPlayAnimation ? 1 : 0);
}
