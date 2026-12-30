#pragma once

#include "CoreMinimal.h"
#include "AstrariumStage.h"
#include "SelectChar/AoaSelectCharRules.h"
#include "AoaSelectCharHeroActor.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;
class UStaticMeshComponent;
class UAoaDragonBlendAnimInstance;
class UAoaSelectCharAssetCache;

/**
 * Lightweight local presentation actor used on the Astrarium pedestals.
 * It is not a Pawn: no controller, no AI, no damage, no combat collision and no gameplay effects.
 * Appearance is assembled from the same skeletons, sockets, offsets, materials and animation clips
 * used by AAoaCharacter for the real equipment streamed by the server.
 */
UCLASS()
class AAoaSelectCharHeroActor : public AAstrariumPreviewActor
{
	GENERATED_BODY()

public:
	AAoaSelectCharHeroActor();

	virtual bool ApplySeatVisual(const FAetherSeat& Seat) override;
	virtual void SetPreviewPhase(FName Phase) override;
	virtual FString GetVisualSummary() const override;
	virtual void Tick(float DeltaSeconds) override;

	const FAoaSelectCharPresentationProfile& GetProfile() const { return Profile; }
	FString GetCurrentClipName() const { return CurrentClipName; }
	FName GetCurrentPhase() const { return CurrentPhase; }
	FString GetSeatCharacterId() const { return SeatCharacterId; }
	FString GetLastError() const { return SeatVisualError; }

	// Test/dev hooks (read-only)
	bool HasBodyMesh() const { return BodyMesh != nullptr; }
	bool IsBodyVisible() const;
	int32 GetVisibleHandItemCount() const;
	bool HasVisibleNormalWings() const;
	bool HasVisibleDragonWings() const;
	bool HasDragonArmorVisual() const { return bDragonArmorEquipped; }
	FString GetDragonArmorSummary() const;
	FString GetWingSummary() const;

private:
	UPROPERTY() TObjectPtr<USceneComponent> SceneRoot;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> BodyMesh;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> BasePieces; // 0 helm, 1 glove, 2 pant, 3 boot
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> EquipPieces; // 0 helm, 1 armor, 2 glove, 3 pant, 4 boot
	UPROPERTY() TObjectPtr<UStaticMeshComponent> RightHandVisual;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> LeftHandVisual;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> WingVisual;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> StaticWingVisual;
	UPROPERTY() TObjectPtr<UAnimSequence> NormalWingAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> NeutralIdle;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> ClassTorso;
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> DragonWingsVisual;
	UPROPERTY() TArray<TObjectPtr<USkeletalMeshComponent>> DragonArmorVisuals; // indexed 0 helm,1 armor,2 gloves,3 pants,4 boots
	UPROPERTY() TObjectPtr<USkeletalMeshComponent> DragonMaster;
	UPROPERTY() TObjectPtr<UAoaDragonBlendAnimInstance> DragonAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> DragonIdleAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> DragonWalkAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> DragonRunAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> DragonAttackAnim;
	UPROPERTY() TObjectPtr<UAnimSequence> DragonCurrentSequence;
	UPROPERTY() TArray<TObjectPtr<UAnimSequence>> DragonWingAnims;
	UPROPERTY() TArray<TObjectPtr<UActorComponent>> DynamicComponents;

	FAoaSelectCharPresentationProfile Profile;
	FString SeatCharacterId;
	FString CurrentClipName;
	FName CurrentPhase = FName(TEXT("None"));
	bool bDragonArmorEquipped = false;
	double SecondaryAt = -1.0;
	double ShowcaseEndAt = -1.0;
	double WingSwitchAt = -1.0;
	int32 WingSwitchTo = -1;
	FString ActiveWingClip;
	bool bShowcaseNeutral = false;

	UAoaSelectCharAssetCache* GetCache() const;
	void ClearVisuals();
	bool Fail(const FString& Message);
	USkeletalMeshComponent* NewSkeletal(const TCHAR* BaseName, USceneComponent* Parent, const FString& MeshPath);
	UStaticMeshComponent* NewStatic(const TCHAR* BaseName, USceneComponent* Parent, const FString& MeshPath, const TCHAR* SocketName);
	UAnimSequence* HeroAnim(const FString& AssetName) const;
	double NowSeconds() const;
	double ClipDuration(const UAnimSequence* Clip) const;
	void PlayBodyClip(const FString& AssetName, bool bLoop);
	void PlayDragonClip(UAnimSequence* Clip, bool bLoop);
	void PlayWingClip(int32 Index, bool bLoop);
	void PlayNormalWingIdle();
};
