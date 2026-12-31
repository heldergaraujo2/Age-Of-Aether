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
class UMaterialInterface;
class UTexture;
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
    // Real equipped item names for inspection panel. Order (8): Helm, Armor, Gloves, Pants, Boots, Weapon, Shield, Wings. Empty = no item.
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") TArray<FString> EquipmentNames;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAetherPick,int32,Index,const FString&,CharacterId);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAetherVacancy,int32,Index);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FAetherPhase,int32,Index,AActor*,Preview,FName,Phase);

/**
 * Base class for the real presentation actors spawned on the selection stage.
 * The stage only spawns PreviewClass and drives transitions; the game module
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
    /** Focus/inspect one equipped item (0 Helm,1 Armor,2 Gloves,3 Pants,4 Boots,5 Weapon,6 Shield,7 Wings). */
    virtual bool PresentEquipmentSlot(int32 SlotIndex) { return false; }
    /** Salute gesture for the highlighted hero. */
    virtual bool Salute() { return false; }
    /** Read-only summary used by automated tests and logs. */
    virtual FString GetVisualSummary() const { return TEXT("unimplemented"); }
    /** Read-only summary of the lobby-only matte variant (M_VigiliaFosca) applied to this preview actor. */
    virtual FString GetMatteSummary() const { return TEXT("matte_instances=0 matte_ok=0 matte_desvios=0 mantidas=0"); }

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
    UFUNCTION(BlueprintCallable,Category="Aether") void PresentEquipmentSlot(int32 SlotIndex);
    UFUNCTION(BlueprintCallable,Category="Aether") void Salute();
    UFUNCTION(BlueprintCallable,Category="Aether") void StartFullSpin();
    UFUNCTION(BlueprintCallable,Category="Aether") void SetHoverRotation(bool bEnabled);
    FString GetPresentationSummary() const;
    int32 GetPresentedSlot() const { return PresentedSlot; }
    int32 GetHighlightSeat() const { return HighlightSeat; }
    /** Seconds since the visible departure animation started (negative when not departing). */
    float GetDepartureElapsed() const { return EntryTime>=0.f ? FMath::Max(Elapsed-EntryTime,0.f) : -1.f; }
    /** SC-01F (Edicao fosca): verification of every matte solid instance effectively used by the stage. */
    FString GetMatteSummary() const;
    /** Loads the matte master(s) generated by make_astrarium.py (/Astrarium/Generated/M_VigiliaFosca[_Masked]). */
    static UMaterialInterface* LoadMatteMaster(bool bMasked);
    /** Creates a lobby-only matte MID for SourceMaterial. Never edits assets or world characters; returns nullptr for effect/untextured sources. */
    static UMaterialInstanceDynamic* CreateLobbyMatteInstance(UObject* Outer, UMaterialInterface* SourceMaterial, bool bAllowMasked, TArray<FString>* OutNotes = nullptr);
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
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Aether") float DepartureVisualTimeout = 8.0f;
    bool Transitioning() const { return EntryTime >= 0.f; }
    bool DepartureComplete() const { return bDepartComplete; }
    FString Notice;
    float NoticeUntil = 0;
    float Elapsed = 0;
private:
    UPROPERTY() TObjectPtr<UCameraComponent> Lens;
    UPROPERTY() TArray<TObjectPtr<AActor>> Actors;
    UPROPERTY() TArray<TObjectPtr<UProceduralMeshComponent>> EnvMeshes;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> SkyMesh = nullptr;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> PortalMesh = nullptr;
    UPROPERTY() TObjectPtr<UProceduralMeshComponent> FireMesh = nullptr;
    UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> FlameLights;
    UPROPERTY() TObjectPtr<UPointLightComponent> FireLight = nullptr;
    UPROPERTY() TObjectPtr<UPointLightComponent> PortalLight = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> MatteMaster = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> CenaMaster = nullptr;
    UPROPERTY() TObjectPtr<UMaterialInterface> LumeMaster = nullptr;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> MatteInstances;
    UPROPERTY() TArray<TObjectPtr<UMaterialInstanceDynamic>> CenaMids;
    UPROPERTY() TArray<TObjectPtr<UTexture2D>> VigiliaTextures;
    UPROPERTY() TMap<FString,TObjectPtr<UTexture2D>> VigiliaMaps;

    struct FEnvMaterial { FString Texture; bool bLuminous=false; float Metal=0.f; float Rough=1.f; };
    struct FFlame { FVector Center=FVector::ZeroVector; float W=0.f; float H=0.f; float Seed=0.f; };
    struct FFireQuad { FVector O; FVector R; FVector Up; float X; float Y; float DU; float DV; };

    TArray<FEnvMaterial> EnvMaterials;
    TArray<FFlame> Flames;
    TArray<FString> ActorIds;
    TArray<int32> ActorRevisions;
    TArray<bool> SeatReady;
    TArray<FString> SeatErrors;

    // Vigilia scene / camera / input state (ported from SelectChar-Fosco-UE5.9)
    double SwitchTime = -10.0;
    double GestureTime = -10.0;
    double NextPose = 0.0;
    double Focus = 0.0;
    double Turn = 0.0;
    double Zoom = 0.0;
    double DragYaw = 0.0;
    double DesiredYaw = 0.0;
    double CurrentYaw = 0.0;
    double MouseStart = 0.0;
    double PivotYaw = 0.0;
    int32 Action = -1;
    int32 PresentedSlot = -1;
    int32 HighlightSeat = 0;
    bool Spin = false;
    bool Changing = false;
    bool IsDragging = false;
    bool bHoverFocus = false;
    bool bHoverWasRotating = false;
    bool bHoverRotationEnabled = true;
    bool bReadyPlacement = false;
    bool bInputEnabledByGame = false;
    bool Announced = false;
    bool bDepartComplete = false;
    float EntryTime = -1.f;
    FString LastPresentation;

    // per-seat presentation interpolation (5 slots)
    FVector SeatPos[5];
    FVector SeatFrom[5];
    FVector SeatTo[5];
    float SeatYaw[5];
    float SeatYawFrom[5];
    float SeatYawTo[5];
    int32 SeatRole[5];

    void Assemble();
    void LightRig();
    void Poll(APlayerController* PC);
    bool SpawnSeatActor(int32 Slot);
    void DestroySeatActor(int32 Slot);
    bool ApplySeatToActor(int32 Slot);
    void SetActorPhase(int32 Slot, FName Phase);
    void ClearRosterState(bool bKeepActiveSeat);
    int32 FirstOccupiedSeat() const;
    int32 FirstFreeSeat() const;
    void StepSelection(int32 Delta);
    bool LoadVigilia();
    UTexture2D* MapTexture(const FString& Name);
    UMaterialInstanceDynamic* MakeCenaMaterial(int32 MaterialIndex);
    void BuildCards();
    void UpdateFireCard();
    void ComputeTargets(bool bForFocus);
    void InitializeSeatPlacement();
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
