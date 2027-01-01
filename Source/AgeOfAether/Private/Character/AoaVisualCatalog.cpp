#include "AoaVisualCatalog.h"
#include "Character/AoaCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Animation/AnimSequence.h"
#include "Items/AoaInventoryComponent.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "Serialization/JsonReader.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace AoaVisualCatalog
{
	FString Path(const FString& Key)
	{
		static const auto Catalog = []()
		{
			TMap<FString, FString> Entries;
			FString Raw;
			const FString File = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("visual_profiles.json"));
			if (!FFileHelper::LoadFileToString(Raw, *File)) { return Entries; }
			TSharedPtr<FJsonObject> Root;
			auto Reader = TJsonReaderFactory<>::Create(Raw);
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				for (const auto& Pair : Root->Values)
				{
					FString Asset;
					if (Pair.Value.IsValid() && Pair.Value->TryGetString(Asset) && Asset.StartsWith(TEXT("/Game/")) &&
						!Asset.Contains(TEXT("..")) && Asset.Contains(TEXT("."))) { Entries.Add(FString(Pair.Key), Asset); }
				}
			}
			else { UE_LOG(LogTemp, Warning, TEXT("AoaVisual: visual_profiles.json invalido")); }
			return Entries;
		}();
		return Catalog.FindRef(Key);
	}

	FString ClassKey(int32 ServerClass, const FString& PartName)
	{
		return TEXT("class.") + AAoaCharacter::ClassCodeFromIndex(ServerClass) + TEXT(".") + PartName;
	}

	FString DefaultActionName(int32 Index)
	{
		// Mesma ordem de CLIPS em build_player_assets.py. Act03 e Act003 são ações diferentes.
		static constexpr int32 RawByAlias[] = { 4, 17, 39, 60, 141, 231, 26, 40, 41, 42, 61, 5, 18, 28, 43, 65, 44, 45 };
		for (int32 Alias = 0; Alias < static_cast<int32>(UE_ARRAY_COUNT(RawByAlias)); ++Alias)
		{
			if (RawByAlias[Alias] == Index) { return FString::Printf(TEXT("PlayerHero_Act%02d"), Alias); }
		}
		return FString::Printf(TEXT("PlayerHero_Act%03d"), Index);
	}

	UAnimSequence* Action(int32 Index, USkeletalMeshComponent* Leader)
	{
		if (!Leader || !Leader->GetSkeletalMeshAsset()) { return nullptr; }
		FString Asset = Path(FString::Printf(TEXT("action.%d"), Index));
		if (Asset.IsEmpty())
		{
			const FString Name = DefaultActionName(Index);
			Asset = FString::Printf(TEXT("/Game/AgeOfAether/Characters/PlayerHero/%s.%s"), *Name, *Name);
		}
		auto* Clip = LoadObject<UAnimSequence>(nullptr, *Asset, nullptr, LOAD_NoWarn);
		return Clip && Clip->GetSkeleton() == Leader->GetSkeletalMeshAsset()->GetSkeleton() ? Clip : nullptr;
	}

	USkeletalMesh* Part(int32 ServerClass, const FString& Name, USkeletalMeshComponent* Leader)
	{
		const FString Asset = Path(ClassKey(ServerClass, Name));
		if (Asset.IsEmpty() || !Leader || !Leader->GetSkeletalMeshAsset()) { return nullptr; }
		auto* Mesh = LoadObject<USkeletalMesh>(nullptr, *Asset);
		if (!Mesh) { return nullptr; }
		const auto& Ref = Mesh->GetRefSkeleton();
		int32 Common = 0;
		for (int32 I = 0; I < Ref.GetNum(); ++I)
		{
			if (Leader->GetBoneIndex(Ref.GetBoneName(I)) != INDEX_NONE) { ++Common; }
		}
		if (Common < 5 || Common * 4 < Ref.GetNum() * 3)
		{
			UE_LOG(LogTemp, Warning, TEXT("AoaVisual: rig incompativel %s (%d/%d)"), *Asset, Common, Ref.GetNum());
			return nullptr;
		}
		return Mesh;
	}

	FWings AttachWings(AActor* Owner, USkeletalMeshComponent* Body, FName DefinitionId)
	{
		FWings Result;
		const auto* Def = FAoaItemRegistry::Find(DefinitionId);
		if (!Owner || !Body || !Def) { return Result; }
		// A asa legada do conjunto de Blade Knight compartilha o modelo do item 12,5.
		const bool bLegacyBk = DefinitionId == FName(TEXT("aoa.set102.asas"));
		const FString Key = FString::Printf(TEXT("wing.%d."), bLegacyBk ? 6149 : Def->MuItemId);
		FString MeshPath = Path(Key + TEXT("mesh"));
		FString Clip = Path(Key + TEXT("idle"));
		if (MeshPath.IsEmpty() && bLegacyBk)
		{
			if (const auto* Dragon = FAoaItemRegistry::FindByMuId(6149)) { MeshPath = Dragon->WorldMeshAsset; }
		}
		if (MeshPath.IsEmpty() && !bLegacyBk) { MeshPath = Def->AppearanceAsset; }
		if (MeshPath.IsEmpty() && Def->MuItemId == 6145)
		{
			MeshPath = TEXT("/Game/AgeOfAether/Equipment/Wing02/Wing02.Wing02");
			Clip = TEXT("/Game/AgeOfAether/Equipment/Wing02/Wing02_Act00.Wing02_Act00");
		}
		UObject* Asset = MeshPath.IsEmpty() ? nullptr : StaticLoadObject(UObject::StaticClass(), nullptr, *MeshPath);
		if (!Asset && !bLegacyBk && !Def->WorldMeshAsset.IsEmpty())
		{
			Asset = StaticLoadObject(UObject::StaticClass(), nullptr, *Def->WorldMeshAsset);
		}
		const FName Socket(TEXT("Bone05"));
		auto Mount = [Body, Socket](UMeshComponent* Component)
		{
			Component->SetMobility(EComponentMobility::Movable);
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Component->SetCanEverAffectNavigation(false);
			Component->SetupAttachment(Body, Socket);
			Component->RegisterComponent();
			Component->SetWorldScale3D(FVector::OneVector);
		};
		if (auto* Mesh = Cast<USkeletalMesh>(Asset))
		{
			Result.Rig = NewObject<USkeletalMeshComponent>(Owner);
			Result.Rig->SetSkeletalMeshAsset(Mesh);
			Mount(Result.Rig);
			if (!Clip.IsEmpty()) { Result.Idle = LoadObject<UAnimSequence>(nullptr, *Clip); }
			if (Result.Idle && Result.Idle->GetSkeleton() == Mesh->GetSkeleton())
			{
				Result.Rig->PlayAnimation(Result.Idle, true);
			}
			else { Result.Idle = nullptr; }
		}
		else if (auto* Shape = Cast<UStaticMesh>(Asset))
		{
			Result.Static = NewObject<UStaticMeshComponent>(Owner);
			Result.Static->SetStaticMesh(Shape);
			Mount(Result.Static);
			Result.Static->SetRelativeLocation(-Shape->GetBounds().Origin);
		}
		else { UE_LOG(LogTemp, Warning, TEXT("AoaVisual: sem modelo para %s"), *DefinitionId.ToString()); }
		return Result;
	}
}
