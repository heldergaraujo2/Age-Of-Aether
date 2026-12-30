#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/HUD.h"
#include "GameFramework/PlayerController.h"
#include "AstrariumStage.generated.h"

class UProceduralMeshComponent;
class UCameraComponent;
class UPointLightComponent;
class UMaterialInstanceDynamic;
class UTexture2D;

USTRUCT(BlueprintType)
struct ASTRARIUM_API FAetherSeat
{
    GENERATED_BODY()
    // Empty ID denotes an available slot. Only send IDs back to a server that validates ownership.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") FString CharacterId;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") FString DisplayName;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") FString Archetype;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") int32 Level = 1;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") FString Region;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") FLinearColor Color = FLinearColor(1.f, 0.42f, 0.12f, 1.f);
    // Local presentation actor, authored facing +X, pivot on floor. No controller or replication.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") TSubclassOf<AActor> PreviewClass;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") FTransform ModelOffset = FTransform::Identity;
    // Effective equipment decision: true only when the character has active wings and can fly in the departure.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") bool bCanFly = false;
    // Bumped by the game layer whenever the visual data of this CharacterId changes (e.g. equipment update).
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") int32 VisualRevision = 0;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAetherPick,int32,Index,const FString&,CharacterId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAetherVacancy,int32,Index);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FAetherPhase,int32,Index,AActor*,Preview,FName,Phase);

/**
 * Base class for the real presentation actors spawned on the Astrarium pedestals.
 * The Astrarium plugin only spawns PreviewClass and drives transitions; the game module
 * derives its lightweight visual actor from this class to build the character from the real
 * account/equipment data. The base actor is never a battle pawn and has no replication.
 */
UCLASS(Abstract)
class ASTRARIUM_API AAstrariumPreviewActor : public AActor
{
    GENERATED_BODY()
public:
    AAstrariumPreviewActor();

    /** Build/update the full appearance for this seat. Called while the actor is hidden. */
    virtual bool ApplySeatVisual(const FAetherSeat& Seat) { return false; }
    virtual bool IsSeatVisualReady() const { return bSeatVisualReady; }
    virtual FString GetSeatVisualError() const { return SeatVisualError; }
    /** Presentation phase: Idle, Showcase, Depart, Return. Only visual notifications, never gameplay. */
    virtual void SetPreviewPhase(FName Phase) {}
    /** Read-only summary used by automated tests and logs. */
    virtual FString GetVisualSummary() const { return TEXT("unimplemented"); }

    bool bSeatVisualReady = false;
    FString SeatVisualError;
};

UCLASS(Blueprintable)
class ASTRARIUM_API AAstrariumStage : public AActor
{
    GENERATED_BODY()
public:
    AAstrariumStage();
    UFUNCTION(BlueprintCallable,Category="Aether") void ReturnToRoster();
    UPROPERTY(BlueprintReadOnly,Category="Aether") bool ShowingRoster=true;
    UPROPERTY(BlueprintAssignable,Category="Aether") FAetherPhase OnPreviewPhase;
    bool DemoMode() const { return false; }
    virtual void BeginPlay() override;
    virtual void Tick(float DeltaSeconds) override;
    virtual void EndPlay(const EEndPlayReason::Type Reason) override;
    UPROPERTY(BlueprintAssignable,Category="Aether") FAetherPick OnSelected;
    UPROPERTY(BlueprintAssignable,Category="Aether") FAetherPick OnEnterWorld;
    UPROPERTY(BlueprintAssignable,Category="Aether") FAetherVacancy OnCreateCharacter;
    UPROPERTY(BlueprintAssignable,Category="Aether") FAetherPick OnConfirmRequested;
    UPROPERTY(BlueprintAssignable,Category="Aether") FAetherVacancy OnSeatVisualFailed;
    UFUNCTION(BlueprintCallable,Category="Aether") void SetRoster(const TArray<FAetherSeat>& Rows);
    UFUNCTION(BlueprintCallable,Category="Aether") void SelectSeat(int32 Index);
    UFUNCTION(BlueprintCallable,Category="Aether") void Confirm();
    /** Aborts an in-progress departure (e.g. server rejected the entry) and restores focus/visibility. */
    UFUNCTION(BlueprintCallable,Category="Aether") void CancelDeparture();
    UFUNCTION(BlueprintCallable,Category="Aether") void SetInspection(bool Enabled);
    UFUNCTION(BlueprintCallable,Category="Aether") void RotatePreview(float Degrees);
    UFUNCTION(BlueprintCallable,Category="Aether") void SetInputEnabled(bool bEnabled);
    UFUNCTION(BlueprintCallable,Category="Aether") void ShowNotice(const FString& Text, float Duration = 2.5f);
    /** Retries the visual resolution of one seat (isolated failure, never falls back to demo meshes). */
    UFUNCTION(BlueprintCallable,Category="Aether") bool RetrySeatVisual(int32 Index);
    UFUNCTION(BlueprintPure,Category="Aether") FAetherSeat SelectedSeat() const;
    bool HasAnyCharacter() const;
    bool IsSeatReady(int32 Index) const;
    FString GetSeatError(int32 Index) const;
    AActor* GetSeatActor(int32 Index) const;
    int32 GetActiveActorCount() const;
    FString GetRosterSummary() const;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") bool UseDemoWhenEmpty = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") bool EnableInputPolling = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") bool ShowOverlay = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") bool OwnCamera = true;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Aether") TArray<FAetherSeat> Roster;
    UPROPERTY(BlueprintReadOnly,Category="Aether") int32 ActiveSeat = INDEX_NONE;
    UPROPERTY(BlueprintReadOnly,Category="Aether") bool Ready = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") float DepartureVisualTimeout = 4.0f;
    bool Transitioning() const { return EntryTime >= 0.f; }
    bool DepartureComplete() const { return bDepartComplete; }
    FString Notice;
    float NoticeUntil = 0;
    float Elapsed = 0;
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Lens;
    UPROPERTY() TArray<TObjectPtr<AActor>> Actors;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> Pieces;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> Finish;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> Fires;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> Walkway = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> WalkwayMaterial = nullptr;
    TArray<FString> ActorIds;
    TArray<int32> ActorRevisions;
    TArray<bool> SeatReady;
    TArray<FString> SeatErrors;
    TArray<int32> Owners;
    TArray<int32> Records;
    TArray<int32> Sides;
    TArray<uint8> Blob;
    int32 QueuedSeat=-1;
    float ClosingAt=-1.f;
    bool Announced=false;
    bool bDepartComplete=false;
    bool bInputEnabledByGame=false;
    float EntryTime=-1.f, ChangeTime=-10.f, Inspect=0.f, DesiredInspect=0.f;
    float DesiredYaw=0.f, CurrentYaw=0.f, MouseStart=0.f, PivotYaw=0.f;
    bool IsDragging=false;
    void Assemble();
    void LightRig();
    void Poll(APlayerController* PC);
    bool SpawnSeatActor(int32 Slot);
    void DestroySeatActor(int32 Slot);
    bool ApplySeatToActor(int32 Slot);
    void SetActorPhase(int32 Slot, FName Phase);
    void EnsureWalkway(bool bVisible);
    void ClearRosterState(bool bKeepActiveSeat);
    int32 FirstOccupiedSeat() const;
    int32 FirstFreeSeat() const;
    void StepSelection(int32 Delta);
};

UCLASS()
class ASTRARIUM_API AAstrariumHUD : public AHUD
{
    GENERATED_BODY()
public:
    virtual void BeginPlay() override;
    virtual void DrawHUD() override;
private:
    UPROPERTY() TObjectPtr<AAstrariumStage> Stage;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> Labels;
};

UCLASS()
class ASTRARIUM_API AAstrariumPlayerController : public APlayerController
{
    GENERATED_BODY()
public:
    AAstrariumPlayerController();
};

UCLASS()
class ASTRARIUM_API AAstrariumGameMode : public AGameModeBase
{
    GENERATED_BODY()
public:
    AAstrariumGameMode();
    virtual void BeginPlay() override;
};
