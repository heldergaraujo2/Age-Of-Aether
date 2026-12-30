#include "AstrariumStage.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Math/RotationMatrix.h"
#include "InputCoreTypes.h"
#include "Interfaces/IPluginManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace AetherLocal
{
    struct FStageRecord { const TCHAR* Group; const TCHAR* Material; int32 NV,NI,Start,Bones; };
    #include "StageData.inl"
    static constexpr int32 AnimationOffset = 17382288;
    static_assert(AnimationOffset + 430*1140*4 == ByteCount,"Inconsistent animation table");
    static FVector P(double X,double Y,double Z) {return FVector(Y*100.,X*100.,Z*100.);}
    static FQuat X(double A){return FQuat(FVector::RightVector,-A);}
    static FQuat Y(double A){return FQuat(FVector::ForwardVector,-A);}
    static FQuat Z(double A){return FQuat(FVector::UpVector,-A);}
    static float Ease(float A){ A=FMath::Clamp(A,0.f,1.f);return A*A*(3-2*A); }
    static float Ramp(float L,float H,float X0){ return Ease((X0-L)/(H-L)); }
    static FString Asset(const FString& N){return FString(TEXT("/Astrarium/Generated/"))+N+TEXT(".")+N;}
    static void ViewRect(int32 W,int32 H,float& Scale,float& Left,float& Top)
    {
        Scale=FMath::Min(W/1920.f,H/1080.f);
        Left=(W-1920*Scale)*.5f;Top=(H-1080*Scale)*.5f;
    }
    // The embedded demonstration characters/equipment in Chamber.bin are never created in production.
    // Their records remain in Layout so every byte offset of Chamber.bin stays intact.
    static bool IsDemoGroup(const FString& Key)
    {
        return Key.StartsWith(TEXT("Dragon")) || Key.StartsWith(TEXT("Weapon")) || Key.StartsWith(TEXT("Ward"));
    }
}
using namespace AetherLocal;

AAstrariumPreviewActor::AAstrariumPreviewActor()
{
    PrimaryActorTick.bCanEverTick = true;
    SetCanBeDamaged(false);
    SetActorEnableCollision(false);
}

AAstrariumStage::AAstrariumStage()
{
    PrimaryActorTick.bCanEverTick=true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("StageRoot")));
    Lens=CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
    Lens->SetupAttachment(GetRootComponent());
    Lens->SetFieldOfView(51.35f);
    Lens->SetAspectRatio(16.f/9.f);
    Lens->bConstrainAspectRatio=true;
    Lens->SetRelativeLocation(P(0,-7.74,2));
    Lens->SetRelativeRotation((P(0,0,1.04)-Lens->GetRelativeLocation()).Rotation());
    FPostProcessSettings& S=Lens->PostProcessSettings;
    S.bOverride_AutoExposureMethod=true; S.AutoExposureMethod=AEM_Manual;
    S.bOverride_AutoExposureApplyPhysicalCameraExposure=true; S.AutoExposureApplyPhysicalCameraExposure=false;
    S.bOverride_AutoExposureBias=true; S.AutoExposureBias=0.f;
    S.bOverride_BloomIntensity=true; S.BloomIntensity=.53f;
    S.bOverride_VignetteIntensity=true; S.VignetteIntensity=.55f;
    S.bOverride_MotionBlurAmount=true; S.MotionBlurAmount=.06f;
    Roster.SetNum(5);
    Actors.SetNum(5);
    ActorIds.SetNum(5);
    ActorRevisions.Init(-1,5);
    SeatReady.Init(false,5);
    SeatErrors.SetNum(5);
}

void AAstrariumStage::BeginPlay()
{
    Super::BeginPlay();
    if(GetNetMode()==NM_DedicatedServer){SetActorTickEnabled(false);return;}
    // Production mode: never fill the stage with demonstration models before the account response.
    Roster.SetNum(5);
    Assemble();
    if(!Ready){SetActorTickEnabled(false);return;}
    LightRig();
    if(APlayerController* PC=GetWorld()->GetFirstPlayerController()){
        if(OwnCamera)PC->SetViewTarget(this);
        if(EnableInputPolling){
            PC->bShowMouseCursor=true;
            FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
    }
}

void AAstrariumStage::Assemble()
{
    auto Plugin=IPluginManager::Get().FindPlugin(TEXT("Astrarium"));
    if(!Plugin.IsValid()||!FFileHelper::LoadFileToArray(Blob,*(Plugin->GetBaseDir()/TEXT("Resources/Chamber.bin")))||Blob.Num()!=ByteCount){
        UE_LOG(LogTemp,Error,TEXT("Astrarium: Chamber.bin ausente ou incorreto."));return;
    }
    TMap<FString,UMaterialInterface*> Masters;
    for(const FStageRecord& D:Layout){
        const FString Key(D.Group);
        if(IsDemoGroup(Key))continue;
        const FString Mat(D.Material);if(Masters.Contains(Mat))continue;
        UMaterialInterface* M=LoadObject<UMaterialInterface>(nullptr,*Asset(FString(TEXT("M_"))+Mat));
        if(!M){UE_LOG(LogTemp,Error,TEXT("Astrarium: gere o material M_%s com make_astrarium.py."),*Mat);return;}
        Masters.Add(Mat,M);
    }
    for(int32 I=0;I<int32(UE_ARRAY_COUNT(Layout));++I){
        const auto& D=Layout[I]; const FString Key(D.Group);
        // Skip demonstration characters/equipment BEFORE creating any component, preserving the offsets of
        // every scene record (Dais, Dial, Gate, Spiral, Flame, Spark, Motes, Citadel...).
        if(IsDemoGroup(Key))continue;
        if(D.Start<0||int64(D.Start)+int64(D.NV)*(D.Bones?64:32)+int64(D.NI)*4>Blob.Num())return;
        const float* V=reinterpret_cast<const float*>(Blob.GetData()+D.Start);
        TArray<FVector> Vertices,Normals; TArray<FVector2D> Coords; TArray<int32> Tri;
        Vertices.Reserve(D.NV);Normals.Reserve(D.NV);Coords.Reserve(D.NV);
        for(int32 J=0;J<D.NV;++J,V+=8){
            Vertices.Add(P(V[0],V[1],V[2]));
            Normals.Add(FVector(V[4],V[3],V[5]).GetSafeNormal());
            Coords.Add(FVector2D(V[6],V[7]));
        }
        Tri.SetNumUninitialized(D.NI);
        FMemory::Memcpy(Tri.GetData(),V,D.NI*4);
        for(int32 Id:Tri)if(Id<0||Id>=D.NV)return;
        const bool Both=Key.StartsWith(TEXT("Flame"))||Key.StartsWith(TEXT("Spark"));
        const bool Shared=D.Bones||Key==TEXT("Dais")||Key==TEXT("Dial");
        for(int32 Copy=0;Copy<(Shared?5:1);++Copy)
        for(int32 Side=Both?-1:0;Side<=1;Side+=2){
            auto* Proc=NewObject<UProceduralMeshComponent>(this);
            Proc->SetupAttachment(GetRootComponent());
            Proc->SetMobility(EComponentMobility::Movable);
            Proc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Proc->SetGenerateOverlapEvents(false);
            Proc->SetCanEverAffectNavigation(false);
            Proc->SetCastShadow(D.Bones>0||Key==TEXT("Sanctum")||Key==TEXT("Dais"));
            Proc->RegisterComponent();
            Proc->CreateMeshSection(0,Vertices,Tri,Normals,Coords,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
            auto* MID=UMaterialInstanceDynamic::Create(Masters.FindChecked(FString(D.Material)),this);
            Proc->SetMaterial(0,MID);
            Owners.Add(Shared?Copy:-1);
            Records.Add(I);Sides.Add(Side);Pieces.Add(Proc);Finish.Add(MID);
        }
    }
    Ready=true;
}

void AAstrariumStage::LightRig()
{
    auto Lamp=[&](FVector Location,FLinearColor Col,float Energy,float Radius,bool Shadow=false){
        auto* Point=NewObject<UPointLightComponent>(this);
        Point->SetupAttachment(GetRootComponent());
        Point->SetMobility(EComponentMobility::Movable);
        Point->SetRelativeLocation(Location);
        Point->SetCastShadows(Shadow);
        Point->bUseInverseSquaredFalloff=false;
        Point->SetLightFalloffExponent(2.f);
        Point->SetAttenuationRadius(Radius);
        Point->SetSourceRadius(16.f);
        Point->SetLightColor(Col);
        Point->SetIntensity(Energy);
        Point->RegisterComponent();return Point;
    };
    Fires.Add(Lamp(P(-2.04,.31,.58),FLinearColor(1,.28f,.054f),4.1f,285.f));
    Fires.Add(Lamp(P( 2.04,.31,.58),FLinearColor(1,.28f,.054f),4.1f,285.f));
    Fires.Add(Lamp(P(0,-.49,.35),FLinearColor(1,.42f,.12f),1.1f,235.f));
    Fires.Add(Lamp(P(0,2.45,1.62),FLinearColor(.07f,.49f,1.f),0.f,386.f));
    for(float Side:{-1.f,1.f}){
        Lamp(P(Side*5.24,-.64,3.2),FLinearColor(1.f,.85f,.71f),5.1f,482.f);
        Lamp(P(Side*5.04,3.39,2.6),FLinearColor(.38f,.67f,1.f),6.7f,495.f);
    }
    Lamp(P(-1.6,-2.4,3.5),FLinearColor(1,.85f,.68f),6.3f,625.f,true);
    Lamp(P(2.1,-1.4,2.05),FLinearColor(.42f,.61f,1),3.2f,584.f);
    Lamp(P(-1.51,1.48,2.26),FLinearColor(.36f,.65f,1),7.4f,526.f);
    Lamp(P(.71,1.84,2.51),FLinearColor(1,.51f,.17f),7.9f,464.f);
    Lamp(P(0,4.8,2.2),FLinearColor(.26f,.54f,1),4.9f,1150.f);
}

FAetherSeat AAstrariumStage::SelectedSeat() const
{
    return Roster.IsValidIndex(ActiveSeat)?Roster[ActiveSeat]:FAetherSeat();
}

bool AAstrariumStage::HasAnyCharacter() const
{
    for(const FAetherSeat& S:Roster){ if(!S.CharacterId.IsEmpty())return true; }
    return false;
}

int32 AAstrariumStage::FirstOccupiedSeat() const
{
    for(int32 I=0;I<5;++I){ if(Roster.IsValidIndex(I)&&!Roster[I].CharacterId.IsEmpty())return I; }
    return INDEX_NONE;
}

int32 AAstrariumStage::FirstFreeSeat() const
{
    for(int32 I=0;I<5;++I){ if(!Roster.IsValidIndex(I)||Roster[I].CharacterId.IsEmpty())return I; }
    return INDEX_NONE;
}

bool AAstrariumStage::IsSeatReady(int32 Index) const
{
    return SeatReady.IsValidIndex(Index)&&SeatReady[Index];
}

FString AAstrariumStage::GetSeatError(int32 Index) const
{
    return SeatErrors.IsValidIndex(Index)?SeatErrors[Index]:FString();
}

AActor* AAstrariumStage::GetSeatActor(int32 Index) const
{
    return Actors.IsValidIndex(Index)?Actors[Index].Get():nullptr;
}

int32 AAstrariumStage::GetActiveActorCount() const
{
    int32 Count=0;
    for(int32 I=0;I<5;++I){ if(Roster.IsValidIndex(I)&&!Roster[I].CharacterId.IsEmpty()&&IsValid(Actors.IsValidIndex(I)?Actors[I].Get():nullptr))++Count; }
    return Count;
}

FString AAstrariumStage::GetRosterSummary() const
{
    FString Out=FString::Printf(TEXT("ready=%d showingRoster=%d active=%d transition=%d departComplete=%d actors=%d |"),Ready?1:0,ShowingRoster?1:0,ActiveSeat,Transitioning()?1:0,DepartureComplete()?1:0,GetActiveActorCount());
    for(int32 I=0;I<5;++I){
        const bool bHas=Roster.IsValidIndex(I)&&!Roster[I].CharacterId.IsEmpty();
        Out+=FString::Printf(TEXT(" [%d=%s id=%s ready=%d fly=%d err=%s]"),I,bHas?*Roster[I].DisplayName:TEXT("-"),bHas?*Roster[I].CharacterId:TEXT("-"),IsSeatReady(I)?1:0,(bHas&&Roster[I].bCanFly)?1:0,*GetSeatError(I));
    }
    return Out;
}

void AAstrariumStage::ClearRosterState(bool bKeepActiveSeat)
{
    for(int32 I=0;I<5;++I){ DestroySeatActor(I); }
    ActiveSeat=bKeepActiveSeat?ActiveSeat:INDEX_NONE;
    EntryTime=-1.f; bDepartComplete=false; Announced=false; ClosingAt=-1.f; QueuedSeat=-1; IsDragging=false;
    DesiredYaw=CurrentYaw=DesiredInspect=Inspect=0.f;
    ShowingRoster=true;
}

void AAstrariumStage::DestroySeatActor(int32 Slot)
{
    if(!Actors.IsValidIndex(Slot))return;
    if(IsValid(Actors[Slot].Get()))Actors[Slot]->Destroy();
    Actors[Slot]=nullptr;
    if(ActorIds.IsValidIndex(Slot))ActorIds[Slot].Empty();
    if(ActorRevisions.IsValidIndex(Slot))ActorRevisions[Slot]=-1;
    if(SeatReady.IsValidIndex(Slot))SeatReady[Slot]=false;
    if(SeatErrors.IsValidIndex(Slot))SeatErrors[Slot].Empty();
}

bool AAstrariumStage::SpawnSeatActor(int32 Slot)
{
    if(!Roster.IsValidIndex(Slot))return false;
    DestroySeatActor(Slot);
    const FAetherSeat& Seat=Roster[Slot];
    if(Seat.CharacterId.IsEmpty())return true; // empty seat: no actor at all, no placeholder model
    if(!Seat.PreviewClass){
        SeatErrors[Slot]=TEXT("PreviewClass ausente");
        UE_LOG(LogTemp,Warning,TEXT("Astrarium: vaga %d (%s) sem PreviewClass; nenhum modelo substituto sera criado."),Slot,*Seat.CharacterId);
        OnSeatVisualFailed.Broadcast(Slot);
        return false;
    }
    if(!GetWorld())return false;
    const FTransform Xf=GetActorTransform();
    AActor* NewActor=GetWorld()->SpawnActorDeferred<AActor>(Seat.PreviewClass.Get(),Xf,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if(!NewActor){
        SeatErrors[Slot]=TEXT("falha ao criar ator de apresentacao");
        UE_LOG(LogTemp,Warning,TEXT("Astrarium: falha ao instanciar PreviewClass da vaga %d (%s)."),Slot,*Seat.CharacterId);
        OnSeatVisualFailed.Broadcast(Slot);
        return false;
    }
    // The actor stays hidden while its appearance is assembled; the first visible frame is already complete.
    NewActor->SetActorEnableCollision(false);
    NewActor->SetActorHiddenInGame(true);
    NewActor->FinishSpawning(Xf);
    NewActor->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::SnapToTargetIncludingScale);
    Actors[Slot]=NewActor;
    ActorIds[Slot]=Seat.CharacterId;
    ActorRevisions[Slot]=Seat.VisualRevision;
    return ApplySeatToActor(Slot);
}

bool AAstrariumStage::ApplySeatToActor(int32 Slot)
{
    if(!Roster.IsValidIndex(Slot)||!Actors.IsValidIndex(Slot))return false;
    AActor* A=Actors[Slot].Get();
    if(!IsValid(A)){ if(SeatReady.IsValidIndex(Slot))SeatReady[Slot]=false; return false; }
    if(Roster[Slot].CharacterId.IsEmpty()){ if(SeatReady.IsValidIndex(Slot))SeatReady[Slot]=false; return true; }
    A->SetActorHiddenInGame(true);
    bool bOk=false; FString Err=TEXT("PreviewClass nao implementa AAstrariumPreviewActor");
    if(AAstrariumPreviewActor* Preview=Cast<AAstrariumPreviewActor>(A)){
        bOk=Preview->ApplySeatVisual(Roster[Slot]);
        Err=Preview->GetSeatVisualError();
        if(!bOk&&Err.IsEmpty())Err=TEXT("falha ao montar aparencia");
    }
    if(SeatReady.IsValidIndex(Slot))SeatReady[Slot]=bOk;
    if(SeatErrors.IsValidIndex(Slot))SeatErrors[Slot]=bOk?FString():Err;
    ActorRevisions[Slot]=Roster[Slot].VisualRevision;
    if(!bOk){
        UE_LOG(LogTemp,Warning,TEXT("Astrarium: visual da vaga %d (%s) falhou: %s"),Slot,*Roster[Slot].CharacterId,*Err);
        OnSeatVisualFailed.Broadcast(Slot);
    }
    return bOk;
}

bool AAstrariumStage::RetrySeatVisual(int32 Index)
{
    if(!Roster.IsValidIndex(Index)||Roster[Index].CharacterId.IsEmpty())return false;
    if(!IsValid(Actors.IsValidIndex(Index)?Actors[Index].Get():nullptr))return SpawnSeatActor(Index);
    return ApplySeatToActor(Index);
}

void AAstrariumStage::SetRoster(const TArray<FAetherSeat>& Rows)
{
    // Normalize to exactly five seats, preserving holes (e.g. I, III and V occupied => II and IV free).
    TArray<FAetherSeat> NewRoster; NewRoster.SetNum(5);
    const int32 Copy=FMath::Min(5,Rows.Num());
    for(int32 I=0;I<Copy;++I)NewRoster[I]=Rows[I];
    // Defensive validation: duplicated IDs or duplicated slots are rejected before touching actors.
    for(int32 I=0;I<5;++I){
        if(NewRoster[I].CharacterId.IsEmpty())continue;
        for(int32 J=I+1;J<5;++J){
            if(!NewRoster[J].CharacterId.IsEmpty()&&NewRoster[J].CharacterId==NewRoster[I].CharacterId){
                UE_LOG(LogTemp,Warning,TEXT("Astrarium: roster invalido (CharacterId duplicado %s nas vagas %d/%d); alteracao ignorada."),*NewRoster[I].CharacterId,I,J);
                return;
            }
        }
    }
    const bool bHadTransition=Transitioning();
    const int32 PrevActive=ActiveSeat;
    const FString PrevActiveId=(Roster.IsValidIndex(PrevActive)&&!Roster[PrevActive].CharacterId.IsEmpty())?Roster[PrevActive].CharacterId:FString();
    const bool bWasFocus=!ShowingRoster&&!PrevActiveId.IsEmpty();
    Roster=NewRoster; Roster.SetNum(5);

    // Diff update per seat: unchanged IDs keep the same actor; changed content updates only that actor.
    for(int32 I=0;I<5;++I){
        const FString NewId=Roster[I].CharacterId;
        AActor* Existing=Actors.IsValidIndex(I)?Actors[I].Get():nullptr;
        if(NewId.IsEmpty()){
            if(Existing||!ActorIds.IsValidIndex(I)||!ActorIds[I].IsEmpty())DestroySeatActor(I);
            continue;
        }
        const bool bSameId=ActorIds.IsValidIndex(I)&&ActorIds[I]==NewId&&IsValid(Existing);
        if(!bSameId){
            SpawnSeatActor(I);
        } else if(ActorRevisions.IsValidIndex(I)&&ActorRevisions[I]!=Roster[I].VisualRevision){
            // isolated item/appearance change: rebuild only the affected actor while hidden
            ApplySeatToActor(I);
        }
    }

    // Selection preservation by CharacterId.
    int32 NewActive=INDEX_NONE;
    if(!PrevActiveId.IsEmpty()){
        for(int32 I=0;I<5;++I){ if(Roster[I].CharacterId==PrevActiveId){ NewActive=I; break; } }
    }
    if(NewActive!=INDEX_NONE){
        ActiveSeat=NewActive;
        if(bWasFocus&&!bHadTransition&&IsSeatReady(ActiveSeat))ShowingRoster=false;
        else if(bWasFocus&&!bHadTransition){ShowingRoster=true;}
    } else {
        if(bHadTransition){ EntryTime=-1.f; bDepartComplete=false; Announced=false; }
        ActiveSeat=FirstOccupiedSeat();
        if(ActiveSeat!=INDEX_NONE&&!IsSeatReady(ActiveSeat)){
            for(int32 I=0;I<5;++I){ if(Roster[I].CharacterId.IsEmpty()==false&&IsSeatReady(I)){ ActiveSeat=I; break; } }
        }
        ShowingRoster=true; ClosingAt=-1.f; QueuedSeat=-1; IsDragging=false;
        DesiredYaw=CurrentYaw=DesiredInspect=Inspect=0.f;
        if(ActiveSeat==INDEX_NONE&&bWasFocus){
            // selected hero disappeared (deleted/account changed): abort focus, clear stale visual state
            for(int32 I=0;I<5;++I){ if(IsValid(Actors.IsValidIndex(I)?Actors[I].Get():nullptr))Actors[I]->SetActorHiddenInGame(true); }
        }
    }
    if(ActiveSeat==INDEX_NONE){ ShowingRoster=true; EntryTime=-1.f; bDepartComplete=false; Announced=false; }
    if(ActiveSeat!=INDEX_NONE&&!IsSeatReady(ActiveSeat)&&ShowingRoster){ /* keep seeing other seats; primary action disabled by HUD until ready */ }
}

void AAstrariumStage::SetActorPhase(int32 Slot, FName Phase)
{
    if(!Actors.IsValidIndex(Slot))return;
    AActor* A=Actors[Slot].Get();
    if(!IsValid(A))return;
    if(AAstrariumPreviewActor* Preview=Cast<AAstrariumPreviewActor>(A))Preview->SetPreviewPhase(Phase);
    OnPreviewPhase.Broadcast(Slot,A,Phase);
}

void AAstrariumStage::SelectSeat(int32 Index)
{
    if(!Ready||Transitioning()||ClosingAt>=0||!Roster.IsValidIndex(Index))return;
    if(Roster[Index].CharacterId.IsEmpty()){OnCreateCharacter.Broadcast(Index);return;}
    if(!IsSeatReady(Index)||!IsValid(Actors.IsValidIndex(Index)?Actors[Index].Get():nullptr)){
        ShowNotice(TEXT("Falha ao carregar esta vaga. Use Tentar novamente."),2.5f);
        OnSeatVisualFailed.Broadcast(Index);
        return;
    }
    if(!ShowingRoster&&ActiveSeat!=Index){ReturnToRoster();QueuedSeat=Index;return;}
    ActiveSeat=Index;DesiredYaw=CurrentYaw=DesiredInspect=0.f;
    ChangeTime=Elapsed;ClosingAt=-1;QueuedSeat=-1;NoticeUntil=0.f;ShowingRoster=false;
    if(Fires.IsValidIndex(2)&&Fires[2])Fires[2]->SetLightColor(FLinearColor(1.f,.42f,.12f));
    // Profile is already resolved during ApplySeatVisual; the gesture can never use the previous hero's weapon.
    const FString Id=SelectedSeat().CharacterId;
    SetActorPhase(Index,FName(TEXT("Showcase")));
    OnSelected.Broadcast(Index,Id);
}

void AAstrariumStage::ReturnToRoster()
{
    if(Transitioning()||ShowingRoster)return;
    ClosingAt=Elapsed;QueuedSeat=-1;DesiredInspect=DesiredYaw=0.f;
    SetActorPhase(ActiveSeat,FName(TEXT("Return")));
}

void AAstrariumStage::Confirm()
{
    if(!Ready||Transitioning()||ClosingAt>=0)return;
    if(ShowingRoster){
        if(Roster.IsValidIndex(ActiveSeat)&&!Roster[ActiveSeat].CharacterId.IsEmpty()){
            if(IsSeatReady(ActiveSeat))SelectSeat(ActiveSeat);
            else ShowNotice(TEXT("Esta vaga ainda nao esta pronta."),2.f);
            return;
        }
        const int32 First=FirstOccupiedSeat();
        if(First!=INDEX_NONE){ SelectSeat(First); return; }
        // Empty account: primary action is creating the first character, never connecting.
        const int32 Free=FirstFreeSeat();
        if(Free!=INDEX_NONE)OnCreateCharacter.Broadcast(Free);
        return;
    }
    const FAetherSeat Sel=SelectedSeat();
    if(Sel.CharacterId.IsEmpty())return;
    if(!IsSeatReady(ActiveSeat)){ShowNotice(TEXT("Esta vaga ainda nao esta pronta."),2.f);return;}
    DesiredInspect=DesiredYaw=0.f;
    // Keep the showcase gesture essential time before the departure, bounded by a hard cap.
    EntryTime=FMath::Max(Elapsed+.17f,FMath::Min(ChangeTime+2.8f,Elapsed+4.5f));
    Announced=false; bDepartComplete=false;
    OnConfirmRequested.Broadcast(ActiveSeat,Sel.CharacterId);
}

void AAstrariumStage::CancelDeparture()
{
    const bool bWasTransition=Transitioning()||bDepartComplete;
    EntryTime=-1.f; Announced=false; bDepartComplete=false; ClosingAt=-1.f; QueuedSeat=-1; IsDragging=false;
    DesiredYaw=CurrentYaw=DesiredInspect=Inspect=0.f;
    ShowingRoster=false;
    if(!Roster.IsValidIndex(ActiveSeat)||Roster[ActiveSeat].CharacterId.IsEmpty())ShowingRoster=true;
    if(Roster.IsValidIndex(ActiveSeat)){
        if(AAstrariumPreviewActor* Preview=Cast<AAstrariumPreviewActor>(Actors.IsValidIndex(ActiveSeat)?Actors[ActiveSeat].Get():nullptr)){
            Preview->SetPreviewPhase(bWasTransition?FName(TEXT("Return")):FName(TEXT("Idle")));
        }
        if(IsValid(Actors.IsValidIndex(ActiveSeat)?Actors[ActiveSeat].Get():nullptr))Actors[ActiveSeat]->SetActorHiddenInGame(false);
    }
    EnsureWalkway(false);
    if(bWasTransition)UE_LOG(LogTemp,Log,TEXT("Astrarium: partida cancelada; foco e visibilidade restaurados na vaga %d."),ActiveSeat);
}

void AAstrariumStage::SetInspection(bool Enabled)
{
    if(ShowingRoster&&Enabled)SelectSeat(ActiveSeat);
    DesiredInspect=Enabled?1.f:0.f;
}

void AAstrariumStage::RotatePreview(float Degrees){DesiredYaw+=FMath::DegreesToRadians(Degrees);}

void AAstrariumStage::SetInputEnabled(bool bEnabled)
{
    bInputEnabledByGame=bEnabled;
    EnableInputPolling=bEnabled;
    if(APlayerController* PC=GetWorld()?GetWorld()->GetFirstPlayerController():nullptr){
        if(bEnabled){
            PC->bShowMouseCursor=true;
            FInputModeGameAndUI Mode;Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
    }
}

void AAstrariumStage::ShowNotice(const FString& Text, float Duration)
{
    Notice=Text;
    NoticeUntil=Elapsed+FMath::Max(.5f,Duration);
}

void AAstrariumStage::EndPlay(const EEndPlayReason::Type Reason)
{
    for(auto& A:Actors)if(IsValid(A.Get()))A->Destroy();
    Super::EndPlay(Reason);
}

void AAstrariumStage::EnsureWalkway(bool bVisible)
{
    if(!Walkway){
        Walkway=NewObject<UProceduralMeshComponent>(this,TEXT("AstrariumWalkway"));
        Walkway->SetupAttachment(GetRootComponent());
        Walkway->SetMobility(EComponentMobility::Movable);
        Walkway->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Walkway->SetGenerateOverlapEvents(false);
        Walkway->SetCastShadow(false);
        Walkway->RegisterComponent();
        if(!WalkwayMaterial)WalkwayMaterial=LoadObject<UMaterialInterface>(nullptr,*Asset(TEXT("M_OldGold")));
        if(!WalkwayMaterial)WalkwayMaterial=LoadObject<UMaterialInterface>(nullptr,*Asset(TEXT("M_Gold")));
        // Flat stone walkway between the central dais edge and the portal threshold (feet stay on the surface).
        const float X0=78.f,X1=292.f,HalfW=72.f,ZTop=0.8f,Thick=5.f;
        TArray<FVector> V;
        V.Add(FVector(X0,-HalfW,ZTop));V.Add(FVector(X0,HalfW,ZTop));V.Add(FVector(X1,HalfW,ZTop));V.Add(FVector(X1,-HalfW,ZTop));
        V.Add(FVector(X0,-HalfW,ZTop-Thick));V.Add(FVector(X0,HalfW,ZTop-Thick));V.Add(FVector(X1,HalfW,ZTop-Thick));V.Add(FVector(X1,-HalfW,ZTop-Thick));
        TArray<int32> T={0,2,1, 0,3,2, 4,5,6, 4,6,7, 0,1,5, 0,5,4, 2,3,7, 2,7,6, 1,2,6, 1,6,5, 3,0,4, 3,4,7};
        TArray<FVector> N;N.Init(FVector::UpVector,8);
        TArray<FVector2D> UV={FVector2D(0,0),FVector2D(0,1),FVector2D(1,1),FVector2D(1,0),FVector2D(0,0),FVector2D(0,1),FVector2D(1,1),FVector2D(1,0)};
        Walkway->CreateMeshSection(0,V,T,N,UV,TArray<FColor>(),TArray<FProcMeshTangent>(),false);
        if(WalkwayMaterial)Walkway->SetMaterial(0,WalkwayMaterial);
        Walkway->SetVisibility(false);
    }
    if(Walkway&&Walkway->IsVisible()!=bVisible)Walkway->SetVisibility(bVisible);
}

void AAstrariumStage::StepSelection(int32 Delta)
{
    if(!HasAnyCharacter())return;
    const int32 Start=Roster.IsValidIndex(ActiveSeat)?ActiveSeat:FirstOccupiedSeat();
    for(int32 Step=1;Step<=5;++Step){
        const int32 Idx=((Start+Delta*Step)%5+5)%5;
        if(Roster.IsValidIndex(Idx)&&!Roster[Idx].CharacterId.IsEmpty()){SelectSeat(Idx);return;}
    }
}

void AAstrariumStage::Poll(APlayerController* PC)
{
    if(!PC)return;
    if(PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::BackSpace)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)){ReturnToRoster();return;}
    if(PC->WasInputKeyJustPressed(EKeys::H))ShowOverlay=!ShowOverlay;
    if(PC->WasInputKeyJustPressed(EKeys::Z))SetInspection(DesiredInspect<.5f);
    if(PC->WasInputKeyJustPressed(EKeys::MouseScrollUp))SetInspection(true);
    if(PC->WasInputKeyJustPressed(EKeys::MouseScrollDown))SetInspection(false);
    if(PC->WasInputKeyJustPressed(EKeys::Right)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right))StepSelection(1);
    if(PC->WasInputKeyJustPressed(EKeys::Left)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left))StepSelection(-1);
    const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
    for(int32 I=0;I<5;++I)if(PC->WasInputKeyJustPressed(Keys[I]))SelectSeat(I);
    if(PC->WasInputKeyJustPressed(EKeys::Enter)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)){Confirm();return;}
    if(!PC->IsInputKeyDown(EKeys::LeftMouseButton))IsDragging=false;
    float MX,MY,Scale,Left,Top;int32 W,H;
    PC->GetViewportSize(W,H);
    if(!W||!H||!PC->GetMousePosition(MX,MY))return;
    ViewRect(W,H,Scale,Left,Top);
    MX=(MX-Left)/Scale;MY=(MY-Top)/Scale;
    if(PC->WasInputKeyJustPressed(EKeys::LeftMouseButton)){
        auto Hit=[&](float U,float V,float A,float B){return FMath::Abs(MX-U)<A&&FMath::Abs(MY-V)<B;};
        if(Hit(1830,83,39,39)){ShowOverlay=!ShowOverlay;return;}
        if(ShowOverlay){
            if(!ShowingRoster&&Hit(1617,83,78,34)){ReturnToRoster();return;}
            if(Hit(1755,83,34,34)){SetInspection(DesiredInspect<.5f);return;}
            if(Hit(1656,949,196,48)){Confirm();return;}
            if(Hit(565,967,38,45)){StepSelection(-1);return;}
            if(Hit(1355,967,38,45)){StepSelection(1);return;}
            for(int32 I=0;I<5;++I)if(Hit(714+I*123,967,60,79)){SelectSeat(I);return;}
        }
        if(ShowingRoster){
            const float Xs[]={209,561,960,1359,1711};
            const float Ys[]={456,493,540,493,456};
            int32 Chosen=-1;float Best=198.f;
            for(int32 I=0;I<5;++I)if(Hit(Xs[I],Ys[I],196,243)&&FMath::Abs(Xs[I]-MX)<Best){
                Best=FMath::Abs(Xs[I]-MX);Chosen=I;
            }
            if(Chosen>=0)SelectSeat(Chosen);
            return;
        }
        IsDragging=true;MouseStart=MX;PivotYaw=CurrentYaw;
    }
    if(IsDragging)DesiredYaw=PivotYaw+(MX-MouseStart)*.00375f;
}

void AAstrariumStage::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(!Ready)return;
    Elapsed+=FMath::Min(DeltaSeconds,.125f);
    const bool bTransition=Transitioning();
    if(EnableInputPolling&&bInputEnabledByGame&&!bTransition){
        if(APlayerController* PC=GetWorld()->GetFirstPlayerController())Poll(PC);
    }
    if(ClosingAt>=0&&Elapsed>=ClosingAt+.74f){
        int32 Next=QueuedSeat;
        ShowingRoster=true;ClosingAt=-1;QueuedSeat=-1;
        if(Next>=0)SelectSeat(Next);
        else if(Roster.IsValidIndex(ActiveSeat)&&!Roster[ActiveSeat].CharacterId.IsEmpty())SetActorPhase(ActiveSeat,FName(TEXT("Idle")));
    }
    if(bTransition&&Elapsed>=EntryTime&&!Announced){
        Announced=true;
        if(Roster.IsValidIndex(ActiveSeat)&&!Roster[ActiveSeat].CharacterId.IsEmpty())SetActorPhase(ActiveSeat,FName(TEXT("Depart")));
    }
    const float T=Elapsed,A=T-ChangeTime,D=bTransition?FMath::Max(T-EntryTime,0.f):0.f;
    if(bTransition&&D>=3.44f&&!bDepartComplete){
        bDepartComplete=true;
        const FString ID=(Roster.IsValidIndex(ActiveSeat)?Roster[ActiveSeat].CharacterId:FString());
        if(!ID.IsEmpty())OnEnterWorld.Broadcast(ActiveSeat,ID);
        if(IsActorBeingDestroyed())return;
        // Keep the departure covered/locked until the game controller either travels or calls CancelDeparture().
    }
    auto S=[](float W){return FMath::Sin(W);}; auto C=[](float W){return FMath::Cos(W);};
    auto Gauss=[](float X0,float Q,float W){return FMath::Exp(-FMath::Square((X0-Q)/W));};
    const bool bHasFocus=!ShowingRoster&&Roster.IsValidIndex(ActiveSeat)&&!Roster[ActiveSeat].CharacterId.IsEmpty();
    const bool bFly=bHasFocus&&Roster[ActiveSeat].bCanFly;
    const bool bWalkDepart=bTransition&&bHasFocus&&!bFly;
    float Ret=ClosingAt<0?1.f:1.f-Ramp(0,.73f,T-ClosingAt);
    const float F=ShowingRoster?0.f:Ramp(0,1.45f,A)*Ret, Lock=ShowingRoster?0.f:Ramp(0,.927f,A)*Ret;
    const float Gate=Ramp(.17f,1.49f,D)*(1.f-Ramp(2.68f,3.149f,D));
    const float Hit=Gauss(D,2.65f,.185f);
    const float Fly=bFly?Ramp(1.40f,2.60f,D):0.f;
    const float Lift=bFly?Ramp(.43f,1.40f,D):0.f;
    const float Turn=Ramp(.381f,1.395f,D);
    const float Walk=bWalkDepart?Ramp(.95f,3.05f,D):0.f;
    const float Shot=Ramp(1.4f,3.31f,D);
    const float Reveal=1.f-Ease(T/2.5f);
    const float Surge=ShowingRoster?0.f:(1.28f*Gauss(A,1.48f,.24f)+4*Hit+1.5f*Gauss(D,.45f,.41f))*Ret;
    const float Pulse=ShowingRoster?0.f:(.107f*Gauss(A,1.5f,.161f)+.125f*Gauss(D,.47f,.23f)+.31f*Gauss(D,2.57f,.178f))*Ret;
    CurrentYaw=FMath::FInterpTo(CurrentYaw,DesiredYaw,DeltaSeconds,6.4f);
    Inspect=FMath::FInterpTo(Inspect,DesiredInspect,DeltaSeconds,6.4f);
    const float Distance=FMath::Lerp(13.2f+1.32f*Reveal,6.48f-.081f*C(T*.61f)-1.66f*Inspect,F)+.26f*Gauss(D,1.22f,.49f)-3.38f*Shot;
    const float Look=FMath::Lerp(1.317f,1.073f+.33f*Inspect,F)+.37f*Lift;
    FVector Cam=P(.082*S(T*.65f)-.648*Reveal+.54f*F*S(2.17f*A)*FMath::Exp(-.58f*A)-.88*S(Shot*PI),-Distance,
                  FMath::Lerp(2.86f+Reveal*.99f,1.619f+.029f*S(.84f*T),F)-.304f*Gauss(D,1.29f,.674f)+.29f*Shot);
    Lens->SetRelativeLocationAndRotation(Cam,(P(0,Shot*2.7,Look)-Cam).Rotation());
    Lens->PostProcessSettings.AutoExposureBias=Pulse*.84f+Hit*3.4f-12.f*Ramp(2.76f,3.23f,D);
    for(int32 I=0;I<2;++I){
        if(!Fires.IsValidIndex(I)||!Fires[I])continue;
        Fires[I]->SetRelativeLocation(P((I==0?-1:1)*(3.815-1.725*F),-.368+.658*F,.58));
        Fires[I]->SetIntensity(3.95f+.45f*S(9.76f*T+I)+.33f*S(16.43f*T-I));
    }
    if(Fires.IsValidIndex(2)&&Fires[2])Fires[2]->SetIntensity(.71f+Pulse*9.f+Hit*14.f);
    if(Fires.IsValidIndex(3)&&Fires[3])Fires[3]->SetIntensity(15.f*Gate);
    EnsureWalkway(bWalkDepart&&D>.04f&&D<3.6f);
    FVector Bases[5],Spots[5]; FQuat Facing[5];float Sizes[5],Dais[5];bool Hidden[5];
    auto Station=[](int J){const float V=J-2.f;return P(2.82*V,.965*FMath::Abs(V),.246*FMath::Abs(V));};
    for(int32 J=0;J<5;++J){
        const bool Selected=bHasFocus&&J==ActiveSeat;
        const float Behind=Selected?0.f:Ramp(.13f,.95f,F);
        Bases[J]=Station(J)-Station(FMath::Clamp(ActiveSeat,0,4))*Lock+P(0,1.3*Behind,-4.2*Behind);
        float Az=-(J-2)*.115f+.038f*S(T*1.47f+2*J),Up=0,Travel=0;
        Sizes[J]=1.f;Dais[J]=.674f+.326f*(Selected?F:0.f);
        if(Selected){
            Az=FMath::Lerp(Az,CurrentYaw+.067f*S(.79f*T)+.265f*Gauss(A,1.51f,.32f),Lock);
            if(D>0){
                Az=Az*(1.f-Ramp(0,.46f,D))-.215f*Gauss(D,.32f,.199f)+PI*Turn+(bFly?.08f*S(PI*Fly):0.f);
                if(bFly){
                    Up=.50f*Lift+.142f*Gauss(D,1.059f,.30f)+.074f*S(Fly*2*PI)+.40f*Fly;
                    Travel=4.12f*Fly;
                    if(Fly>=.70f)Sizes[J]=0; // crossed the portal plane: hidden only at the portal surface
                }else{
                    Travel=2.88f*Walk; // feet stay on the ground/walkway; no lift, no scale shrink before the portal
                    if(Walk>=.9995f)Sizes[J]=0;
                }
            }
        }
        Hidden[J]=Behind>.99;
        Spots[J]=Bases[J]+P(0,Travel,.008+Up);Facing[J]=Z(Az);
        AActor* SeatActor=Actors.IsValidIndex(J)?Actors[J].Get():nullptr;
        if(IsValid(SeatActor)){
            const bool bSeatHasCharacter=Roster.IsValidIndex(J)&&!Roster[J].CharacterId.IsEmpty();
            const bool bSeatReady=SeatReady.IsValidIndex(J)&&SeatReady[J];
            const bool bHide=Hidden[J]||Sizes[J]<=0||!bSeatHasCharacter||!bSeatReady;
            if(SeatActor->IsHidden()!=bHide)SeatActor->SetActorHiddenInGame(bHide);
            SeatActor->SetActorRelativeTransform(Roster[J].ModelOffset*FTransform(Facing[J]*Z(PI),Spots[J],FVector(FMath::Max(.001f,Sizes[J]))));
        }
    }
    for(int32 I=0;I<Pieces.Num();++I){
        auto* Mesh=Pieces[I].Get();const auto& Rec=Layout[Records[I]];
        const FString G(Rec.Group);const int32 J=G[G.Len()-1]-'0',Slot=Owners[I];
        const float Side=float(Sides[I]);
        FQuat Q=FQuat::Identity;FVector V=FVector::ZeroVector,Scale(1);
        if(Slot>=0){
            const bool Plinth=G==TEXT("Dais")||G==TEXT("Dial");
            const bool bVisible=!Hidden[Slot]&&(Plinth||(!Roster.IsValidIndex(Slot)||Roster[Slot].CharacterId.IsEmpty()==false));
            if(Mesh->IsVisible()!=bVisible)Mesh->SetVisibility(bVisible);
            if(!bVisible)continue;
            if(Plinth){
                V=Bases[Slot];Scale=FVector(Dais[Slot]);
                if(G==TEXT("Dial"))Q=Z(-T*.158+Surge*.47);
            }else{
                if(Rec.Bones)continue; // demonstration character/equipment records are never created in production
                V=Spots[Slot];Scale=FVector(Sizes[Slot]);Q=Facing[Slot];
            }
        }else if(G==TEXT("Gate")||G==TEXT("Shock")||G.StartsWith(TEXT("Spiral"))){
            const float Size=G==TEXT("Shock")?3.21f*Gauss(D,2.73f,.18f):Gate;
            if(Mesh->IsVisible()!=(Size>.008f))Mesh->SetVisibility(Size>.008f);
            if(Size<=.008f)continue;
            Q=Y(T*(G==TEXT("Gate")?-.96:G==TEXT("Spiral0")?-1.568:G==TEXT("Spiral1")?2.113:.92));
            V=P(0,G==TEXT("Gate")?2.88:2.83,1.55);Scale=FVector(Size);
        }else if(G==TEXT("Meridian")||G==TEXT("Orbit")||G==TEXT("Crown")){
            const float Swing=Pulse*1.5f+Shot*5;
            if(G==TEXT("Meridian"))Q=X(.109*S(.24f*T))*Y(.12*T+Swing*1.69);
            else if(G==TEXT("Orbit"))Q=Z(.28*S(.27f*T))*X(-.22)*Y(-.074*T-Swing*1.32);
            else Q=Z(-.23f*C(.18f*T))*X(.15)*Y(.04f*T+Swing*.87f);
            V=P(0,3.35+1.63*(1-F)+1.2*Gate,1.535+.06*S(T*.49f)+.32*(1-F));
            Scale=FVector(1+.483*(1-F)+.35*Gate);
            if(FCString::Strcmp(Rec.Material,TEXT("Rune"))==0)
                Finish[I]->SetScalarParameterValue(TEXT("Radiance"),3.6f+.67f*S(T*2.4f)+Surge*1.31f);
        }else if(G.StartsWith(TEXT("Guardian"))||G.StartsWith(TEXT("Torch"))){
            const bool Torch=G.StartsWith(TEXT("Torch"));
            V=P((G.EndsWith(TEXT("L"))?1:-1)*(Torch?1.725:2.28)*F,(Torch?.658:-.77)*F,0);
        }else if(G.StartsWith(TEXT("Debris"))){
            V=P(.052*S(T*.24f+J),0,.183*S(T*.59f+J*2.094f));Q=Z(.046f*C(.34f*T+J));
        }else if(G.StartsWith(TEXT("Flame"))){
            V=P((3.815-1.725*F)*Side,-.368+.658*F,.344);Q=Z(.067*Side);
            const int32 Cell=FMath::FloorToInt(T*(21+1.7f*Side+2.3f*J)+47+18*Side+19*J)%64;
            Finish[I]->SetScalarParameterValue(TEXT("TileX"),(Cell%8+.011f)*.125f);
            Finish[I]->SetScalarParameterValue(TEXT("TileY"),(Cell/8+.011f)*.125f);
        }else if(G.StartsWith(TEXT("Spark"))){
            V=P((3.815-1.725*F)*Side+.061*S(T*4+J),-.368+.658*F,.35+FMath::Fmod(T*.47f+J*.37f,1.21f));Q=Z(T*.78);
        }else if(G.StartsWith(TEXT("Motes"))){
            V=P(.19*S(T*.515f+J),0,FMath::Fmod(T*.17f+J*1.17f,4.1f)-2.05);Q=Z(T*.038*(J%2?-1:1));
        }else continue;
        Mesh->SetRelativeTransform(FTransform(Q,V,Scale));
    }
}

AAstrariumGameMode::AAstrariumGameMode()
{
    DefaultPawnClass=nullptr;HUDClass=AAstrariumHUD::StaticClass();
    PlayerControllerClass=AAstrariumPlayerController::StaticClass();
}
void AAstrariumGameMode::BeginPlay()
{
    Super::BeginPlay();
    // Single stage owner for the sample GameMode: spawn here once; the HUD only renders the existing stage.
    AAstrariumStage* Existing=nullptr;
    for(TActorIterator<AAstrariumStage> It(GetWorld());It;++It){Existing=*It;break;}
    if(!Existing&&GetWorld())GetWorld()->SpawnActor<AAstrariumStage>();
}
AAstrariumPlayerController::AAstrariumPlayerController(){bAutoManageActiveCameraTarget=false;bShowMouseCursor=true;}
void AAstrariumHUD::BeginPlay()
{
    Super::BeginPlay();
    // The HUD never creates a stage; the game layer (or the sample GameMode) is the single owner.
    for(TActorIterator<AAstrariumStage> It(GetWorld());It;++It){Stage=*It;break;}
    for(const TCHAR* K:{TEXT("Frame"),TEXT("Button"),TEXT("Selected"),TEXT("Seal0"),TEXT("Seal1"),TEXT("Seal2"),TEXT("Seal3"),TEXT("Seal4"),TEXT("Tag")}){
        Labels.Add(LoadObject<UTexture2D>(nullptr,*Asset(FString(TEXT("UI_"))+K)));
    }
}

void AAstrariumHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas)return;
    if(!IsValid(Stage))
    {
        for(TActorIterator<AAstrariumStage> It(GetWorld());It;++It){Stage=*It;break;}
    }
    if(!IsValid(Stage))return;
    if(!Stage->Ready)return;
    if(!Stage->ShowOverlay||Stage->Transitioning()||Labels.Num()<9)return;
    const float K=Canvas->SizeX/1920.f,Ky=Canvas->SizeY/1080.f;
    auto Image=[&](int32 I,float U,float V,float W,float H){
        if(Labels[I]) DrawTexture(Labels[I],(U-W*.5f)*K,(V-H*.5f)*Ky,W*K,H*Ky,0,0,1,1,FLinearColor::White,BLEND_Translucent);
    };
    auto Caption=[&](const FString& Text,float U,float V,float Height,float Limit,FLinearColor Col,bool Center=false){
        float W=0,H=0;
        UFont* Font=GEngine->GetLargeFont();
        GetTextSize(Text,W,H,Font,1);
        float Scale=FMath::Min(Height*Ky/FMath::Max(H,1.f),Limit*K/FMath::Max(W,1.f));
        DrawText(Text,Col,U*K-(Center?W*.5f*Scale:0.f),V*Ky-H*.5f*Scale,Font,Scale);
    };
    Image(0,960,540,1920,1080);Image(1,1656,949,400,98);
    FAetherSeat Hero;
    const bool bHeroValid=Stage->Roster.IsValidIndex(Stage->ActiveSeat)&&!Stage->Roster[Stage->ActiveSeat].CharacterId.IsEmpty();
    if(bHeroValid)Hero=Stage->Roster[Stage->ActiveSeat];
    for(int32 I=0;I<5;++I){
        const bool Free=!Stage->Roster.IsValidIndex(I)||Stage->Roster[I].CharacterId.IsEmpty();
        if(Free)Caption(TEXT("+"),714+123*I,967,42,48,FLinearColor(1,.78f,.49f),true);
        else Image(3+I,714+123*I,967,128,128);
        if(Stage->ShowingRoster){
            const float Xs[]={209,561,960,1359,1711};
            const float Ys[]={258,299,341,299,258};
            Image(8,Xs[I],Ys[I],240,56);
            FString Label;
            if(Free)Label=TEXT("+ CRIAR");
            else if(!Stage->IsSeatReady(I))Label=Stage->Roster[I].DisplayName+(Stage->GetSeatError(I).IsEmpty()?TEXT("  /  CARREGANDO"):TEXT("  /  ERRO DE VISUAL"));
            else Label=Stage->Roster[I].DisplayName+TEXT("  /  NV. ")+FString::FromInt(Stage->Roster[I].Level);
            Caption(Label,Xs[I],Ys[I]-2,23,198,FLinearColor(1,.86f,.599f),true);
        }
    }
    if(Stage->Roster.IsValidIndex(Stage->ActiveSeat))Image(2,714+123*Stage->ActiveSeat,967,152,152);
    FLinearColor Gold(1.f,.606f,.271f),Ivory(1.f,.879f,.678f);
    const bool bAny=Stage->HasAnyCharacter();
    if(Stage->ShowingRoster){
        Caption(TEXT("ASTR\u00c1RIO DO ECLIPSE"),81,907,26,444,Gold);
        Caption(bAny?TEXT("Escolha seu her\u00f3i"):TEXT("Sala vazia"),78,959,49,439,Ivory);
        Caption(bAny?TEXT("Clique no guerreiro ou no seu selo"):TEXT("Crie seu primeiro personagem para entrar"),82,1015,22,435,Ivory);
        Caption(bHeroValid?TEXT("SELECIONAR"):TEXT("CRIAR PERSONAGEM"),1656,949,26,282,Ivory,true);
    }else if(bHeroValid){
        Caption(Hero.Archetype+TEXT("   /   NV. ")+FString::FromInt(Hero.Level),81,907,26,444,Gold);
        Caption(Hero.DisplayName,78,959,63,420,Ivory);
        Caption(Hero.Region,82,1015,25,411,Ivory);
        Caption(TEXT("CONECTAR"),1656,949,26,282,Ivory,true);
        Caption(TEXT("< VER TODOS"),1617,83,22,138,Ivory,true);
    }
    if(Stage->Elapsed<Stage->NoticeUntil)Caption(Stage->Notice,960,96,29,820,Ivory,true);
}
