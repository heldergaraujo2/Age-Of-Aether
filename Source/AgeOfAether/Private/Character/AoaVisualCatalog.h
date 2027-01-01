#pragma once

#include "CoreMinimal.h"

class AActor;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UAnimSequence;
class USkeletalMesh;

namespace AoaVisualCatalog
{
	// Os IDs de classe são os índices de família já validados pelo jogo.
	constexpr int32 NeutralIdleIndex(int32 ClassIndex)
	{
		return ClassIndex == 2 || ClassIndex == 5 ? 2 : 1;
	}
	FString DefaultActionName(int32 Index);
	FString Path(const FString& Key);
	FString ClassKey(int32 ServerClass, const FString& Part);
	USkeletalMesh* Part(int32 ServerClass, const FString& Name, USkeletalMeshComponent* Leader);
	UAnimSequence* Action(int32 Index, USkeletalMeshComponent* Leader);
	struct FWings
	{
		USkeletalMeshComponent* Rig = nullptr;
		UStaticMeshComponent* Static = nullptr;
		UAnimSequence* Idle = nullptr;
	};
	FWings AttachWings(AActor* Owner, USkeletalMeshComponent* Body, FName DefinitionId);
}
