#include "AstrariumStage.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace VigiliaLocal
{
    // Cena Vigilia das Cinzas portada do ZIP SelectChar-Fosco-UE5.9 (referencia C++ AVigiliaHUD/FVigiliaStage).
    constexpr double Unit = 182.0;
    static double Ease(double A,double B,double T)
    {
        const double W=FMath::Clamp((T-A)/(B-A),0.,1.);
        return W*W*(3.-2.*W);
    }
    static double Mix(double A,double B,double W){ return A+(B-A)*W; }
    static FVector P(double X,double Y,double Z){ return FVector(-Z,X,Y)*Unit; }
    static FVector Axis(float X,float Y,float Z){ return FVector(-Z,X,Y); }
    static float MatteLinear(float V){ return FMath::Pow(FMath::Clamp(V,0.f,1.f),2.2f); }
    static bool ReadsAsMatte(UMaterialInstanceDynamic* MID, float& OutM, float& OutA, float& OutS)
    {
        if (!IsValid(MID)) return false;
        OutM = MID->K2_GetScalarParameterValue(FName(TEXT("Metal")));
        OutA = MID->K2_GetScalarParameterValue(FName(TEXT("Aspereza")));
        OutS = MID->K2_GetScalarParameterValue(FName(TEXT("Especular")));
        return FMath::IsNearlyEqual(OutM,0.f,1e-3f)&&FMath::IsNearlyEqual(OutA,1.f,1e-3f)&&FMath::IsNearlyEqual(OutS,0.f,1e-3f);
    }
    static constexpr TCHAR MatteOpaquePath[] = TEXT("/Astrarium/Generated/M_VigiliaFosca.M_VigiliaFosca");
    static constexpr TCHAR MatteMaskedPath[] = TEXT("/Astrarium/Generated/M_VigiliaFosca_Masked.M_VigiliaFosca_Masked");
    static constexpr TCHAR CenaMasterPath[] = TEXT("/Astrarium/Generated/M_VigiliaCena.M_VigiliaCena");
    static constexpr TCHAR LumeMasterPath[] = TEXT("/Astrarium/Generated/M_LumeCena.M_LumeCena");

    // Posicoes de companhia do demo (x lateral, y altura, z profundidade, yaw). Todos em pe (y=0)
    // porque os herois reais nao possuem os clipes de sentar do prototipo.
    static const double Roles[6][4] = {
        {-1.361, 0.0, -1.971, 0.72},
        {-1.331, 0.0, -1.215, 0.64},
        {-0.866, 0.0, -1.813, 0.49},
        { 0.592, 0.0, -1.742,-0.46},
        { 1.069, 0.0, -2.698,-0.53},
        { 1.189, 0.0, -1.312,-0.74}
    };

    struct FBinReader
    {
        TArray<uint8> Data;
        int32 At=0;
        bool Valid=true;
        void Take(void* Dest,int64 Count)
        {
            if(!Valid||Count<0||At+Count>Data.Num()){Valid=false;return;}
            if(Count>0) FMemory::Memcpy(Dest,Data.GetData()+At,Count);
            At+=int32(Count);
        }
        int32 Num(int32 Max=2000000,int32 Min=0)
        {
            int32 V=0; Take(&V,4);
            if(V<Min||V>Max){Valid=false;return 0;}
            return V;
        }
        float Float(){ float V=0; Take(&V,4); return V; }
        FString Str()
        {
            const int32 N=Num(4096); TArray<char> S; S.SetNumZeroed(N+1);
            Take(S.GetData(),N); return FString(UTF8_TO_TCHAR(S.GetData()));
        }
    };

    static float UiScale(float W,float H){ return FMath::Min(W/1600.f,H/900.f); }
    static float FormPitch(float W,float H){ return FMath::Min(.12247f*W,.2177f*H); }
    static float FocusPanelW(float W){ return .241f*W; }
    static bool InRect(float MX,float MY,float X,float Y,float B,float K){ return MX>=X&&MX<X+B&&MY>=Y&&MY<Y+K; }
}

using namespace VigiliaLocal;

UMaterialInterface* AAstrariumStage::LoadMatteMaster(bool bMasked)
{
    return LoadObject<UMaterialInterface>(nullptr, bMasked ? MatteMaskedPath : MatteOpaquePath);
}

UMaterialInstanceDynamic* AAstrariumStage::CreateLobbyMatteInstance(UObject* Outer, UMaterialInterface* SourceMaterial, bool bAllowMasked, TArray<FString>* OutNotes)
{
    if (!SourceMaterial || !Outer) return nullptr;
    const EBlendMode Blend = SourceMaterial->GetBlendMode();
    if (Blend != BLEND_Opaque && Blend != BLEND_Masked)
    {
        if (OutNotes) OutNotes->Add(FString::Printf(TEXT("efeito:%s"), *SourceMaterial->GetName()));
        return nullptr;
    }
    const bool bMasked = (Blend == BLEND_Masked);
    if (bMasked && !bAllowMasked)
    {
        if (OutNotes) OutNotes->Add(FString::Printf(TEXT("recorte:%s"), *SourceMaterial->GetName()));
        return nullptr;
    }
    UMaterialInterface* Master = LoadMatteMaster(bMasked);
    if (!Master)
    {
        if (OutNotes) OutNotes->Add(TEXT("mestre-fosco-ausente"));
        return nullptr;
    }
    UTexture* Tex = nullptr;
    static const FName TexNames[] = { FName(TEXT("BaseColorTex")), FName(TEXT("BaseColor")), FName(TEXT("Albedo")), FName(TEXT("Diffuse")), FName(TEXT("MainTex")), FName(TEXT("Texture")) };
    for (const FName& N : TexNames) { if (SourceMaterial->GetTextureParameterValue(N, Tex)) { if (Tex) break; } }
    if (!Tex)
    {
        TArray<UTexture*> Used;
        SourceMaterial->GetUsedTextures(Used);
        for (UTexture* T : Used)
        {
            if (UTexture2D* Two = Cast<UTexture2D>(T)) { if (Two->SRGB) { Tex = Two; break; } }
        }
        if (!Tex) { for (UTexture* T : Used) { if (UTexture2D* Two = Cast<UTexture2D>(T)) { Tex = Two; break; } } }
    }
    if (!Tex)
    {
        if (OutNotes) OutNotes->Add(FString::Printf(TEXT("sem-textura:%s"), *SourceMaterial->GetName()));
        return nullptr;
    }
    UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Master, Outer);
    if (!MID) return nullptr;
    MID->SetTextureParameterValue(FName(TEXT("Cor")), Tex);
    MID->SetVectorParameterValue(FName(TEXT("Tinta")), FLinearColor(1.f, 1.f, 1.f, 1.f));
    MID->SetScalarParameterValue(FName(TEXT("Metal")), 0.f);
    MID->SetScalarParameterValue(FName(TEXT("Aspereza")), 1.f);
    MID->SetScalarParameterValue(FName(TEXT("Especular")), 0.f);
    if (OutNotes) OutNotes->Add(FString::Printf(TEXT("fosco:%s"), *SourceMaterial->GetName()));
    return MID;
}

FString AAstrariumStage::GetMatteSummary() const
{
    int32 Total=0,Ok=0,Deviations=0;
    float MinM=1e9f,MaxM=-1e9f,MinA=1e9f,MaxA=-1e9f,MinS=1e9f,MaxS=-1e9f;
    for (UMaterialInstanceDynamic* MID : MatteInstances)
    {
        if (!IsValid(MID)) continue;
        float M=0,A=0,S=0; ++Total;
        if (ReadsAsMatte(MID,M,A,S)) ++Ok; else ++Deviations;
        MinM=FMath::Min(MinM,M); MaxM=FMath::Max(MaxM,M);
        MinA=FMath::Min(MinA,A); MaxA=FMath::Max(MaxA,A);
        MinS=FMath::Min(MinS,S); MaxS=FMath::Max(MaxS,S);
    }
    if (Total==0) return TEXT("M_VigiliaFosca instancias=0 ok=0 desvios=0 (sem superficies foscas)");
    return FString::Printf(TEXT("M_VigiliaFosca instancias=%d ok=%d desvios=%d metal=[%.3f,%.3f] aspereza=[%.3f,%.3f] especular=[%.3f,%.3f]"),
        Total,Ok,Deviations,MinM,MaxM,MinA,MaxA,MinS,MaxS);
}

AAstrariumPreviewActor::AAstrariumPreviewActor()
{
    PrimaryActorTick.bCanEverTick = true;
    SetCanBeDamaged(false);
    SetActorEnableCollision(false);
}

AAstrariumStage::AAstrariumStage()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("VigiliaStageRoot")));
    Lens = CreateDefaultSubobject<UCameraComponent>(TEXT("Lens"));
    Lens->SetupAttachment(GetRootComponent());
    Lens->bConstrainAspectRatio = false;
    Lens->SetRelativeLocation(P(0,.759,6.163));
    Lens->SetRelativeRotation((P(0,.499,0)-Lens->GetRelativeLocation()).Rotation());
    FPostProcessSettings& S = Lens->PostProcessSettings;
    S.bOverride_AutoExposureMethod = true; S.AutoExposureMethod = AEM_Manual;
    S.bOverride_AutoExposureApplyPhysicalCameraExposure = true; S.AutoExposureApplyPhysicalCameraExposure = false;
    S.bOverride_AutoExposureBias = true; S.AutoExposureBias = 0.f;
    S.bOverride_VignetteIntensity = true; S.VignetteIntensity = .42f;
    S.bOverride_BloomIntensity = true; S.BloomIntensity = .37f;
    Roster.SetNum(5);
    Actors.SetNum(5);
    ActorIds.SetNum(5);
    ActorRevisions.Init(-1,5);
    SeatReady.Init(false,5);
    SeatErrors.SetNum(5);
    for (int32 I=0; I<5; ++I)
    {
        SeatPos[I]=FVector::ZeroVector; SeatFrom[I]=FVector::ZeroVector; SeatTo[I]=FVector::ZeroVector;
        SeatYaw[I]=0.f; SeatYawFrom[I]=0.f; SeatYawTo[I]=0.f; SeatRole[I]=-1;
    }
}

void AAstrariumStage::BeginPlay()
{
    Super::BeginPlay();
    if (GetNetMode() == NM_DedicatedServer) { SetActorTickEnabled(false); return; }
    Roster.SetNum(5);
    Assemble();
    if (!Ready) { SetActorTickEnabled(false); return; }
    LightRig();
    BuildCards();
    ComputeTargets(false);
    for (int32 I=0; I<5; ++I) { SeatFrom[I]=SeatTo[I]; SeatPos[I]=SeatTo[I]; SeatYawFrom[I]=SeatYawTo[I]; SeatYaw[I]=SeatYawTo[I]; }
    bReadyPlacement = true;
    SwitchTime = Elapsed - 10.0;
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
    {
        if (OwnCamera) PC->SetViewTarget(this);
        if (EnableInputPolling)
        {
            PC->bShowMouseCursor = true;
            FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
    }
    UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Astrarium]: %s"), *GetMatteSummary());
    UE_LOG(LogTemp, Log, TEXT("AgeOfAether[Vigilia]: cena SelectChar-Fosco carregada partes=%d chamas=%d texturas=%d"), EnvMeshes.Num(), Flames.Num(), VigiliaTextures.Num());
}

UTexture2D* AAstrariumStage::MapTexture(const FString& Name)
{
    if (Name.IsEmpty()) return nullptr;
    if (TObjectPtr<UTexture2D>* Found = VigiliaMaps.Find(Name)) return Found->Get();
    const FString Path = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("VigiliaData"), Name);
    UTexture2D* Tex = FImageUtils::ImportFileAsTexture2D(Path);
    if (!Tex) { UE_LOG(LogTemp, Warning, TEXT("Vigilia: textura ausente/invalida %s"), *Path); return nullptr; }
    VigiliaMaps.Add(Name, Tex);
    VigiliaTextures.Add(Tex);
    return Tex;
}

UMaterialInstanceDynamic* AAstrariumStage::MakeCenaMaterial(int32 MaterialIndex)
{
    if (!EnvMaterials.IsValidIndex(MaterialIndex)) return nullptr;
    if (CenaMids.Num() < EnvMaterials.Num()) CenaMids.SetNum(EnvMaterials.Num());
    if (CenaMids[MaterialIndex]) return CenaMids[MaterialIndex];
    const FEnvMaterial& Def = EnvMaterials[MaterialIndex];
    UMaterialInterface* Master = Def.bLuminous ? LumeMaster.Get() : CenaMaster.Get();
    if (!Master) return nullptr;
    UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Master, this);
    if (!MID) return nullptr;
    MID->SetTextureParameterValue(FName(TEXT("Cor")), MapTexture(Def.Texture));
    if (Def.bLuminous)
    {
        MID->SetScalarParameterValue(FName(TEXT("Luz")), 1.35f);
    }
    else
    {
        MID->SetScalarParameterValue(FName(TEXT("Metal")), 0.f);
        MID->SetScalarParameterValue(FName(TEXT("Aspereza")), 1.f);
        MID->SetScalarParameterValue(FName(TEXT("Especular")), 0.f);
        MatteInstances.Add(MID);
    }
    CenaMids[MaterialIndex] = MID;
    return MID;
}

bool AAstrariumStage::LoadVigilia()
{
    CenaMaster = LoadObject<UMaterialInterface>(nullptr, CenaMasterPath);
    LumeMaster = LoadObject<UMaterialInterface>(nullptr, LumeMasterPath);
    MatteMaster = LoadMatteMaster(false);
    if (!CenaMaster || !LumeMaster)
    {
        UE_LOG(LogTemp, Error, TEXT("Vigilia: materiais M_VigiliaCena/M_LumeCena ausentes em /Astrarium/Generated; execute make_astrarium.py (author_cena)."));
        return false;
    }
    FBinReader R;
    const FString BinPath = FPaths::Combine(FPaths::ProjectConfigDir(), TEXT("AoaGameData"), TEXT("VigiliaData"), TEXT("VigiliaCena.bin"));
    if (!FFileHelper::LoadFileToArray(R.Data, *BinPath) || R.Num(MAX_int32) != 0x41454137)
    {
        UE_LOG(LogTemp, Error, TEXT("Vigilia: VigiliaCena.bin ausente ou magic invalido (%s)"), *BinPath);
        return false;
    }
    const int32 NumMats = R.Num(500);
    EnvMaterials.Reserve(NumMats);
    for (int32 I=0; I<NumMats; ++I)
    {
        FEnvMaterial M; M.Texture = R.Str(); M.bLuminous = R.Num(1) != 0;
        M.Metal = R.Float(); M.Rough = R.Float();
        if (!R.Valid) return false;
        EnvMaterials.Add(M);
    }
    const int32 StaticCount = R.Num(500);
    for (int32 I=0; I<StaticCount; ++I)
    {
        const int32 Mat = R.Num(EnvMaterials.Num()-1);
        const int32 Joint = R.Num(-1,-2);
        const int32 Wing = R.Num(1);
        const int32 NV = R.Num(1000000), NT = R.Num(5000000), NS = R.Num(5000000);
        if (!R.Valid || NV <= 0 || NT <= 0 || NT % 3 || NS % 3) return false;
        TArray<FVector> Vertices, Normals; TArray<FVector2D> UV; TArray<FColor> Colors; TArray<int32> Tris, Short;
        Vertices.Reserve(NV); Normals.Reserve(NV); UV.Reserve(NV); Colors.Reserve(NV);
        for (int32 J=0; J<NV; ++J)
        {
            float A[8]={}; R.Take(A,32);
            Vertices.Add(P(A[0],A[1],A[2])); Normals.Add(Axis(A[3],A[4],A[5])); UV.Emplace(A[6],A[7]);
        }
        for (int32 J=0; J<NV; ++J)
        {
            uint8 C[3]={}; R.Take(C,3); Colors.Emplace(C[0],C[1],C[2],255);
        }
        Tris.SetNumUninitialized(NT); R.Take(Tris.GetData(),NT*4);
        Short.SetNumUninitialized(NS); R.Take(Short.GetData(),NS*4);
        if (!R.Valid) return false;
        for (int32 Idx : Tris) if (Idx<0||Idx>=NV) return false;
        for (int32 Idx : Short) if (Idx<0||Idx>=NV) return false;
        if (Joint == -1)
        {
            // Static records never use skin in this file; consume the bytes to keep the stream aligned.
            TArray<uint8> Skin; Skin.SetNumUninitialized(NV*4); R.Take(Skin.GetData(),NV*4);
            TArray<float> Weights; Weights.SetNumUninitialized(NV*4); R.Take(Weights.GetData(),NV*16);
        }
        if (!R.Valid) return false;
        UProceduralMeshComponent* Proc = NewObject<UProceduralMeshComponent>(this);
        Proc->SetupAttachment(GetRootComponent());
        Proc->SetMobility(EComponentMobility::Movable);
        Proc->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Proc->SetGenerateOverlapEvents(false);
        Proc->SetCanEverAffectNavigation(false);
        Proc->SetCastShadow(true);
        Proc->RegisterComponent();
        Proc->CreateMeshSection(0,Vertices,Tris,Normals,UV,Colors,TArray<FProcMeshTangent>(),false);
        if (UMaterialInstanceDynamic* MID = MakeCenaMaterial(Mat)) Proc->SetMaterial(0,MID);
        else return false;
        EnvMeshes.Add(Proc);
    }
    const int32 NF = R.Num(100);
    for (int32 I=0; I<NF; ++I)
    {
        float V[6]={}; R.Take(V,24);
        FFlame F; F.Center=P(V[0],V[1],V[2]); F.W=V[3]; F.H=V[4]; F.Seed=V[5];
        Flames.Add(F);
    }
    if (!R.Valid || R.At != R.Data.Num())
    {
        UE_LOG(LogTemp, Error, TEXT("Vigilia: leitura de VigiliaCena.bin inconsistente em %d de %d bytes."), R.At, R.Data.Num());
        return false;
    }
    return true;
}

void AAstrariumStage::Assemble()
{
    if (!LoadVigilia()) { Ready = false; return; }
    Ready = true;
}

void AAstrariumStage::LightRig()
{
    auto AddSun = [this](FRotator Rot,FLinearColor Col,float Intensity,bool bShadow,int32 Priority)
    {
        UDirectionalLightComponent* L = NewObject<UDirectionalLightComponent>(this);
        L->SetupAttachment(GetRootComponent());
        L->SetMobility(EComponentMobility::Movable);
        L->SetRelativeRotation(Rot);
        L->RegisterComponent();
        L->SetLightColor(Col); L->SetIntensity(Intensity); L->SetCastShadows(bShadow);
        L->SetForwardShadingPriority(Priority);
    };
    auto AddLamp = [this](FVector Loc,float Radius,FLinearColor Col,float Intensity)->UPointLightComponent*
    {
        UPointLightComponent* V = NewObject<UPointLightComponent>(this);
        V->SetupAttachment(GetRootComponent());
        V->SetMobility(EComponentMobility::Movable);
        V->SetRelativeLocation(Loc);
        V->RegisterComponent();
        V->SetLightColor(Col); V->SetAttenuationRadius(Radius); V->SetCastShadows(false); V->SetIntensity(Intensity);
        return V;
    };
    AddSun(FRotator(-47,32,0),FLinearColor(1.f,.89f,.768f),4.25f,true,10);
    AddSun(FRotator(-32,159,0),FLinearColor(.45f,.67f,1.f),5.6f,false,0);
    AddSun(FRotator(-23,-47,0),FLinearColor(.56f,.72f,1.f),2.3f,false,0);
    AddSun(FRotator(12,-8,0),FLinearColor(.61f,.65f,.77f),.96f,false,0);
    const FLinearColor Amber(1.f,.28f,.06f);
    FireLight = AddLamp(P(.808,.417,-.86),356.f,Amber,1100.f);
    PortalLight = AddLamp(P(1.056,.8,-3.74),528.f,FLinearColor(.1f,.46f,1.f),0.f);
    for (int32 J=3; J<8 && J<Flames.Num(); ++J) FlameLights.Add(AddLamp(Flames[J].Center,295.f,Amber,610.f));
    UExponentialHeightFogComponent* Fog = NewObject<UExponentialHeightFogComponent>(this);
    Fog->SetupAttachment(GetRootComponent());
    Fog->SetMobility(EComponentMobility::Movable);
    Fog->RegisterComponent();
    Fog->SetFogInscatteringColor(FLinearColor(.084f,.136f,.217f));
    Fog->SetFogDensity(.042f); Fog->SetStartDistance(570.f);
}

void AAstrariumStage::BuildCards()
{
    auto MakeCardMesh = [this](const TCHAR* Name)->UProceduralMeshComponent*
    {
        UProceduralMeshComponent* M = NewObject<UProceduralMeshComponent>(this, Name);
        M->SetupAttachment(GetRootComponent());
        M->SetMobility(EComponentMobility::Movable);
        M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        M->SetGenerateOverlapEvents(false);
        M->SetCanEverAffectNavigation(false);
        M->SetCastShadow(false);
        M->RegisterComponent();
        return M;
    };
    auto MakeLume = [this](const FString& TexName, float Luz)->UMaterialInstanceDynamic*
    {
        UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(LumeMaster, this);
        if (!MID) return nullptr;
        MID->SetTextureParameterValue(FName(TEXT("Cor")), MapTexture(TexName));
        MID->SetScalarParameterValue(FName(TEXT("Luz")), Luz);
        return MID;
    };
    auto MakeQuad = [](FVector O,FVector R,FVector Up,TArray<FVector>& V,TArray<int32>& T,TArray<FVector>& N,TArray<FVector2D>& UV,TArray<FColor>& C)
    {
        const int32 B=V.Num();
        V.Append({O-R-Up,O+R-Up,O+R+Up,O-R+Up});
        T.Append({B,B+1,B+2,B,B+2,B+3});
        UV.Append({FVector2D(0,1),FVector2D(1,1),FVector2D(1,0),FVector2D(0,0)});
        for(int32 J=0;J<4;++J){N.Add(FVector(-1,0,0));C.Add(FColor::White);}
    };
    // Sky card
    SkyMesh = MakeCardMesh(TEXT("VigiliaSky"));
    {
        TArray<FVector> V,N; TArray<FVector2D> UV; TArray<FColor> C; TArray<int32> T;
        MakeQuad(P(0,8.4,-69),FVector(0,130*Unit,0),FVector(0,0,50.4*Unit),V,T,N,UV,C);
        SkyMesh->CreateMeshSection(0,V,T,N,UV,C,TArray<FProcMeshTangent>(),false);
        SkyMesh->SetMaterial(0,MakeLume(TEXT("Ceu.jpg"),.46f));
        SkyMesh->SetTranslucentSortPriority(-10);
    }
    // Portal card (fading in during departure)
    PortalMesh = MakeCardMesh(TEXT("VigiliaPortal"));
    {
        TArray<FVector> V,N; TArray<FVector2D> UV; TArray<FColor> C; TArray<int32> T;
        MakeQuad(FVector::ZeroVector,FVector(0,1.06*Unit,0),FVector(0,0,1.06*Unit),V,T,N,UV,C);
        PortalMesh->CreateMeshSection(0,V,T,N,UV,C,TArray<FProcMeshTangent>(),false);
        PortalMesh->SetMaterial(0,MakeLume(TEXT("Portal.png"),2.25f));
        PortalMesh->SetRelativeLocation(P(1.056,.76,-4.191));
        PortalMesh->SetVisibility(false);
    }
    // Fire billboards (36 flame cards from the binary)
    FireMesh = MakeCardMesh(TEXT("VigiliaFire"));
    {
        TArray<FVector> V,N; TArray<FVector2D> UV; TArray<FColor> C; TArray<int32> T;
        C.Reserve(Flames.Num()*4); N.Reserve(Flames.Num()*4); UV.Reserve(Flames.Num()*4); V.Reserve(Flames.Num()*4); T.Reserve(Flames.Num()*6);
        for (const FFlame& F : Flames)
        {
            const int32 Cell = int32(double(0)*26+F.Seed)%64;
            const float TX=(Cell%8)*.125f+.0008f, TY=(Cell/8)*.125f+.0008f, DU=.1234f, DV=.1234f;
            const FVector R(0,Unit*F.W*.5,0), Up(0,0,Unit*F.H*.5);
            const int32 B=V.Num();
            V.Append({F.Center-R-Up,F.Center+R-Up,F.Center+R+Up,F.Center-R+Up});
            T.Append({B,B+1,B+2,B,B+2,B+3});
            UV.Append({FVector2D(TX,TY+DV),FVector2D(TX+DU,TY+DV),FVector2D(TX+DU,TY),FVector2D(TX,TY)});
            for(int32 K=0;K<4;++K){N.Add(FVector(-1,0,0));C.Add(FColor::White);}
        }
        FireMesh->CreateMeshSection(0,V,T,N,UV,C,TArray<FProcMeshTangent>(),false);
        FireMesh->SetMaterial(0,MakeLume(TEXT("Brasa.png"),5.f));
        FireMesh->SetTranslucentSortPriority(2);
    }
    UpdateFireCard();
}

void AAstrariumStage::UpdateFireCard()
{
    if (!FireMesh || Flames.Num()==0) return;
    TArray<FVector> V,N; TArray<FVector2D> UV; TArray<FColor> C;
    V.Reserve(Flames.Num()*4); N.Reserve(Flames.Num()*4); UV.Reserve(Flames.Num()*4); C.Reserve(Flames.Num()*4);
    for (const FFlame& F : Flames)
    {
        const int32 J = int32(Elapsed*26+F.Seed)%64;
        const float TX=(J%8)*.125f+.0008f, TY=(J/8)*.125f+.0008f, DU=.1234f, DV=.1234f;
        const FVector R(0,Unit*F.W*.5,0), Up(0,0,Unit*F.H*.5);
        V.Append({F.Center-R-Up,F.Center+R-Up,F.Center+R+Up,F.Center-R+Up});
        UV.Append({FVector2D(TX,TY+DV),FVector2D(TX+DU,TY+DV),FVector2D(TX+DU,TY),FVector2D(TX,TY)});
        for(int32 K=0;K<4;++K){N.Add(FVector(-1,0,0));C.Add(FColor::White);}
    }
    FireMesh->UpdateMeshSection(0,V,N,UV,C,TArray<FProcMeshTangent>());
}

FAetherSeat AAstrariumStage::SelectedSeat() const
{
    return Roster.IsValidIndex(ActiveSeat)?Roster[ActiveSeat]:FAetherSeat();
}

bool AAstrariumStage::HasAnyCharacter() const
{
    for (const FAetherSeat& S : Roster) { if (!S.CharacterId.IsEmpty()) return true; }
    return false;
}

int32 AAstrariumStage::FirstOccupiedSeat() const
{
    for (int32 I=0; I<5; ++I) { if (Roster.IsValidIndex(I)&&!Roster[I].CharacterId.IsEmpty()) return I; }
    return INDEX_NONE;
}

int32 AAstrariumStage::FirstFreeSeat() const
{
    for (int32 I=0; I<5; ++I) { if (!Roster.IsValidIndex(I)||Roster[I].CharacterId.IsEmpty()) return I; }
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
    for (int32 I=0; I<5; ++I)
    {
        if (Roster.IsValidIndex(I)&&!Roster[I].CharacterId.IsEmpty()&&IsValid(Actors.IsValidIndex(I)?Actors[I].Get():nullptr)) ++Count;
    }
    return Count;
}

FString AAstrariumStage::GetRosterSummary() const
{
    FString Out=FString::Printf(TEXT("ready=%d showingRoster=%d active=%d transition=%d departComplete=%d actors=%d |"),Ready?1:0,ShowingRoster?1:0,ActiveSeat,Transitioning()?1:0,DepartureComplete()?1:0,GetActiveActorCount());
    for (int32 I=0; I<5; ++I)
    {
        const bool bHas=Roster.IsValidIndex(I)&&!Roster[I].CharacterId.IsEmpty();
        Out+=FString::Printf(TEXT(" [%d=%s id=%s ready=%d fly=%d err=%s]"),I,bHas?*Roster[I].DisplayName:TEXT("-"),bHas?*Roster[I].CharacterId:TEXT("-"),IsSeatReady(I)?1:0,(bHas&&Roster[I].bCanFly)?1:0,*GetSeatError(I));
    }
    return Out;
}

void AAstrariumStage::ClearRosterState(bool bKeepActiveSeat)
{
    for (int32 I=0; I<5; ++I) { DestroySeatActor(I); }
    ActiveSeat = bKeepActiveSeat ? ActiveSeat : INDEX_NONE;
    EntryTime = -1.f; bDepartComplete = false; Announced = false; IsDragging = false;
    DesiredYaw = DragYaw = CurrentYaw = Turn = Zoom = 0.0;
    Action = -1; PresentedSlot = -1; HighlightSeat = 0; Spin = false; Changing = false;
    bHoverFocus = false; bHoverWasRotating = false; LastPresentation.Empty();
    ShowingRoster = true; bReadyPlacement = false;
}

void AAstrariumStage::DestroySeatActor(int32 Slot)
{
    if (!Actors.IsValidIndex(Slot)) return;
    if (IsValid(Actors[Slot].Get())) Actors[Slot]->Destroy();
    Actors[Slot] = nullptr;
    if (ActorIds.IsValidIndex(Slot)) ActorIds[Slot].Empty();
    if (ActorRevisions.IsValidIndex(Slot)) ActorRevisions[Slot] = -1;
    if (SeatReady.IsValidIndex(Slot)) SeatReady[Slot] = false;
    if (SeatErrors.IsValidIndex(Slot)) SeatErrors[Slot].Empty();
}

bool AAstrariumStage::SpawnSeatActor(int32 Slot)
{
    if (!Roster.IsValidIndex(Slot)) return false;
    DestroySeatActor(Slot);
    const FAetherSeat& Seat = Roster[Slot];
    if (Seat.CharacterId.IsEmpty()) return true;
    if (!Seat.PreviewClass)
    {
        SeatErrors[Slot] = TEXT("PreviewClass ausente");
        UE_LOG(LogTemp,Warning,TEXT("Vigilia: vaga %d (%s) sem PreviewClass; nenhum modelo substituto sera criado."),Slot,*Seat.CharacterId);
        OnSeatVisualFailed.Broadcast(Slot);
        return false;
    }
    if (!GetWorld()) return false;
    const FTransform Xf = GetActorTransform();
    AActor* NewActor = GetWorld()->SpawnActorDeferred<AActor>(Seat.PreviewClass.Get(),Xf,this,nullptr,ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
    if (!NewActor)
    {
        SeatErrors[Slot] = TEXT("falha ao criar ator de apresentacao");
        UE_LOG(LogTemp,Warning,TEXT("Vigilia: falha ao instanciar PreviewClass da vaga %d (%s)."),Slot,*Seat.CharacterId);
        OnSeatVisualFailed.Broadcast(Slot);
        return false;
    }
    NewActor->SetActorEnableCollision(false);
    NewActor->SetActorHiddenInGame(true);
    NewActor->FinishSpawning(Xf);
    NewActor->AttachToComponent(GetRootComponent(),FAttachmentTransformRules::SnapToTargetIncludingScale);
    Actors[Slot] = NewActor;
    ActorIds[Slot] = Seat.CharacterId;
    ActorRevisions[Slot] = Seat.VisualRevision;
    return ApplySeatToActor(Slot);
}

bool AAstrariumStage::ApplySeatToActor(int32 Slot)
{
    if (!Roster.IsValidIndex(Slot)||!Actors.IsValidIndex(Slot)) return false;
    AActor* A = Actors[Slot].Get();
    if (!IsValid(A)) { if (SeatReady.IsValidIndex(Slot)) SeatReady[Slot] = false; return false; }
    if (Roster[Slot].CharacterId.IsEmpty()) { if (SeatReady.IsValidIndex(Slot)) SeatReady[Slot] = false; return true; }
    A->SetActorHiddenInGame(true);
    bool bOk = false; FString Err = TEXT("PreviewClass nao implementa AAstrariumPreviewActor");
    if (AAstrariumPreviewActor* Preview = Cast<AAstrariumPreviewActor>(A))
    {
        bOk = Preview->ApplySeatVisual(Roster[Slot]);
        Err = Preview->GetSeatVisualError();
        if (!bOk && Err.IsEmpty()) Err = TEXT("falha ao montar aparencia");
    }
    if (SeatReady.IsValidIndex(Slot)) SeatReady[Slot] = bOk;
    if (SeatErrors.IsValidIndex(Slot)) SeatErrors[Slot] = bOk ? FString() : Err;
    ActorRevisions[Slot] = Roster[Slot].VisualRevision;
    if (!bOk)
    {
        UE_LOG(LogTemp,Warning,TEXT("Vigilia: visual da vaga %d (%s) falhou: %s"),Slot,*Roster[Slot].CharacterId,*Err);
        OnSeatVisualFailed.Broadcast(Slot);
    }
    return bOk;
}

bool AAstrariumStage::RetrySeatVisual(int32 Index)
{
    if (!Roster.IsValidIndex(Index)||Roster[Index].CharacterId.IsEmpty()) return false;
    if (!IsValid(Actors.IsValidIndex(Index)?Actors[Index].Get():nullptr)) return SpawnSeatActor(Index);
    return ApplySeatToActor(Index);
}

void AAstrariumStage::ComputeTargets(bool bForFocus)
{
    auto FormationTarget = [](int32 I,FVector& OutPos,float& OutYaw)
    {
        const double Q = (I-2)*0.80;
        const double Y = FMath::Abs(Q)<.1 ? .067 : (FMath::Abs(Q)<1.1 ? .03644 : 0.0);
        OutPos = P(Q,Y,.48-.019*Q*Q);
        OutYaw = float(-Q*.052);
    };
    for (int32 I=0; I<5; ++I) { SeatRole[I] = -1; }
    if (!bForFocus || !Roster.IsValidIndex(ActiveSeat) || Roster[ActiveSeat].CharacterId.IsEmpty())
    {
        for (int32 I=0; I<5; ++I) FormationTarget(I,SeatTo[I],SeatYawTo[I]);
        return;
    }
    // Chosen hero in front center.
    SeatTo[ActiveSeat] = P(0,.067,0); SeatYawTo[ActiveSeat] = 0.f; SeatRole[ActiveSeat] = -1;
    TArray<int32> Others;
    for (int32 I=0; I<5; ++I) { if (I!=ActiveSeat && Roster.IsValidIndex(I) && !Roster[I].CharacterId.IsEmpty()) Others.Add(I); }
    static const int32 R1[] = {5};
    static const int32 R2[] = {2,5};
    static const int32 R3[] = {1,2,5};
    static const int32 R4[] = {1,2,4,5};
    const int32 N = FMath::Min(4,Others.Num());
    const int32* Map = N==1 ? R1 : (N==2 ? R2 : (N==3 ? R3 : R4));
    for (int32 K=0; K<Others.Num(); ++K)
    {
        const int32 S = Others[K];
        if (K < N)
        {
            const int32 RoleIdx = Map[K];
            SeatRole[S] = RoleIdx;
            const double* R = Roles[RoleIdx];
            SeatTo[S] = P(R[0],0.0,R[2]);
            SeatYawTo[S] = float(R[3]);
        }
        else FormationTarget(S,SeatTo[S],SeatYawTo[S]);
    }
    for (int32 I=0; I<5; ++I)
    {
        if (I==ActiveSeat || Others.Contains(I)) continue;
        FormationTarget(I,SeatTo[I],SeatYawTo[I]);
    }
}

void AAstrariumStage::InitializeSeatPlacement()
{
    ComputeTargets(false);
    for (int32 I=0; I<5; ++I) { SeatFrom[I]=SeatTo[I]; SeatPos[I]=SeatTo[I]; SeatYawFrom[I]=SeatYawTo[I]; SeatYaw[I]=SeatYawTo[I]; }
    bReadyPlacement = true;
    SwitchTime = Elapsed - 10.0;
}

void AAstrariumStage::SetRoster(const TArray<FAetherSeat>& Rows)
{
    TArray<FAetherSeat> NewRoster; NewRoster.SetNum(5);
    const int32 Copy = FMath::Min(5,Rows.Num());
    for (int32 I=0; I<Copy; ++I) NewRoster[I] = Rows[I];
    for (int32 I=0; I<5; ++I)
    {
        if (NewRoster[I].CharacterId.IsEmpty()) continue;
        for (int32 J=I+1; J<5; ++J)
        {
            if (!NewRoster[J].CharacterId.IsEmpty()&&NewRoster[J].CharacterId==NewRoster[I].CharacterId)
            {
                UE_LOG(LogTemp,Warning,TEXT("Vigilia: roster invalido (CharacterId duplicado %s nas vagas %d/%d); alteracao ignorada."),*NewRoster[I].CharacterId,I,J);
                return;
            }
        }
    }
    const bool bHadTransition = Transitioning();
    const int32 PrevActive = ActiveSeat;
    const FString PrevActiveId = (Roster.IsValidIndex(PrevActive)&&!Roster[PrevActive].CharacterId.IsEmpty())?Roster[PrevActive].CharacterId:FString();
    const bool bWasFocus = !ShowingRoster&&!PrevActiveId.IsEmpty();
    TArray<bool> bNewSeat; bNewSeat.Init(false,5);
    Roster = NewRoster; Roster.SetNum(5);
    for (int32 I=0; I<5; ++I)
    {
        const FString NewId = Roster[I].CharacterId;
        AActor* Existing = Actors.IsValidIndex(I)?Actors[I].Get():nullptr;
        if (NewId.IsEmpty())
        {
            if (Existing||!ActorIds.IsValidIndex(I)||!ActorIds[I].IsEmpty()) DestroySeatActor(I);
            continue;
        }
        const bool bSameId = ActorIds.IsValidIndex(I)&&ActorIds[I]==NewId&&IsValid(Existing);
        if (!bSameId) { SpawnSeatActor(I); bNewSeat[I]=true; }
        else if ((ActorRevisions.IsValidIndex(I)&&ActorRevisions[I]!=Roster[I].VisualRevision) || (SeatReady.IsValidIndex(I)&&!SeatReady[I]))
        {
            // Re-apply isolated/failed seats when delayed modular assets finish loading (same ID/revision).
            ApplySeatToActor(I);
        }
    }
    int32 NewActive = INDEX_NONE;
    if (!PrevActiveId.IsEmpty())
    {
        for (int32 I=0; I<5; ++I) { if (Roster[I].CharacterId==PrevActiveId) { NewActive=I; break; } }
    }
    if (NewActive!=INDEX_NONE)
    {
        ActiveSeat = NewActive;
        if (bWasFocus&&!bHadTransition&&IsSeatReady(ActiveSeat)) ShowingRoster = false;
        else if (bWasFocus&&!bHadTransition) ShowingRoster = true;
    }
    else
    {
        if (bHadTransition) { EntryTime = -1.f; bDepartComplete = false; Announced = false; }
        ActiveSeat = FirstOccupiedSeat();
        if (ActiveSeat!=INDEX_NONE&&!IsSeatReady(ActiveSeat))
        {
            for (int32 I=0; I<5; ++I) { if (!Roster[I].CharacterId.IsEmpty()&&IsSeatReady(I)) { ActiveSeat=I; break; } }
        }
        ShowingRoster = true;
        Action = -1; PresentedSlot = -1; IsDragging = false; Spin = false; Turn = 0; Zoom = 0; DragYaw = 0; DesiredYaw = 0;
        if (ActiveSeat==INDEX_NONE&&bWasFocus)
        {
            for (int32 I=0; I<5; ++I) { if (IsValid(Actors.IsValidIndex(I)?Actors[I].Get():nullptr)) Actors[I]->SetActorHiddenInGame(true); }
        }
    }
    if (ActiveSeat==INDEX_NONE) { ShowingRoster = true; EntryTime = -1.f; bDepartComplete = false; Announced = false; HighlightSeat = 0; }
    else HighlightSeat = ActiveSeat;
    if (!bReadyPlacement) { InitializeSeatPlacement(); return; }
    const bool bFocusNow = !ShowingRoster && Roster.IsValidIndex(ActiveSeat) && !Roster[ActiveSeat].CharacterId.IsEmpty() && !Transitioning();
    for (int32 I=0; I<5; ++I) { SeatFrom[I]=SeatPos[I]; SeatYawFrom[I]=SeatYaw[I]; }
    ComputeTargets(bFocusNow);
    for (int32 I=0; I<5; ++I)
    {
        if (bNewSeat[I]) { SeatFrom[I]=SeatTo[I]; SeatPos[I]=SeatTo[I]; SeatYawFrom[I]=SeatYawTo[I]; SeatYaw[I]=SeatYawTo[I]; }
    }
    if (ShowingRoster) { for (int32 I=0; I<5; ++I) { SeatFrom[I]=SeatTo[I]; SeatPos[I]=SeatTo[I]; SeatYawFrom[I]=SeatYawTo[I]; SeatYaw[I]=SeatYawTo[I]; } SwitchTime = Elapsed - 10.0; }
    else SwitchTime = Elapsed;
}

void AAstrariumStage::SetActorPhase(int32 Slot, FName Phase)
{
    if (!Actors.IsValidIndex(Slot)) return;
    AActor* A = Actors[Slot].Get();
    if (!IsValid(A)) return;
    if (AAstrariumPreviewActor* Preview = Cast<AAstrariumPreviewActor>(A)) Preview->SetPreviewPhase(Phase);
    OnPreviewPhase.Broadcast(Slot,A,Phase);
}

void AAstrariumStage::SelectSeat(int32 Index)
{
    if (!Ready||Transitioning()||!Roster.IsValidIndex(Index)) return;
    if (Roster[Index].CharacterId.IsEmpty()) { OnCreateCharacter.Broadcast(Index); return; }
    if (!IsSeatReady(Index)||!IsValid(Actors.IsValidIndex(Index)?Actors[Index].Get():nullptr))
    {
        ShowNotice(TEXT("Falha ao carregar esta vaga. Use Tentar novamente."),2.5f);
        OnSeatVisualFailed.Broadcast(Index);
        return;
    }
    if (!ShowingRoster&&ActiveSeat==Index) return;
    Changing = !ShowingRoster;
    for (int32 I=0; I<5; ++I) { SeatFrom[I]=SeatPos[I]; SeatYawFrom[I]=SeatYaw[I]; }
    ActiveSeat = Index; HighlightSeat = Index; ShowingRoster = false;
    SwitchTime = Elapsed; Action = -1; PresentedSlot = -1; Spin = false; Turn = 0; DragYaw = 0; DesiredYaw = 0; Zoom = 0; LastPresentation.Empty();
    ComputeTargets(true);
    for (int32 I=0; I<5; ++I) { if (I != Index && IsValid(Actors.IsValidIndex(I)?Actors[I].Get():nullptr)) SetActorPhase(I, FName(TEXT("Idle"))); }
    SetActorPhase(Index,FName(TEXT("Idle")));
    UE_LOG(LogTemp,Log,TEXT("AgeOfAether[SelectChar]: her\u00f3i selecionado index=%d id=%s"),Index,*Roster[Index].CharacterId);
    OnSelected.Broadcast(Index,Roster[Index].CharacterId);
}

void AAstrariumStage::ReturnToRoster()
{
    if (Transitioning()||ShowingRoster) return;
    for (int32 I=0; I<5; ++I) { SeatFrom[I]=SeatPos[I]; SeatYawFrom[I]=SeatYaw[I]; }
    SwitchTime = Elapsed; Changing = false; Action = -1; PresentedSlot = -1; Spin = false; Turn = 0; DragYaw = 0; DesiredYaw = 0; Zoom = 0; LastPresentation.Empty();
    for (int32 I=0; I<5; ++I) { if (IsValid(Actors.IsValidIndex(I)?Actors[I].Get():nullptr)) SetActorPhase(I,FName(TEXT("Idle"))); }
    ShowingRoster = true;
    ComputeTargets(false);
}

void AAstrariumStage::Confirm()
{
    if (!Ready||Transitioning()) return;
    if (ShowingRoster)
    {
        if (Roster.IsValidIndex(ActiveSeat)&&!Roster[ActiveSeat].CharacterId.IsEmpty())
        {
            if (IsSeatReady(ActiveSeat)) SelectSeat(ActiveSeat);
            else ShowNotice(TEXT("Esta vaga ainda nao esta pronta."),2.f);
            return;
        }
        const int32 First = FirstOccupiedSeat();
        if (First!=INDEX_NONE) { SelectSeat(First); return; }
        const int32 Free = FirstFreeSeat();
        if (Free!=INDEX_NONE) OnCreateCharacter.Broadcast(Free);
        return;
    }
    const FAetherSeat Sel = SelectedSeat();
    if (Sel.CharacterId.IsEmpty()||!IsSeatReady(ActiveSeat)) return;
    Action = -1; PresentedSlot = -1; Spin = false; Turn = 0; Zoom = 0;
    EntryTime = Elapsed + .17f; Announced = false; bDepartComplete = false; SwitchTime = Elapsed;
    OnConfirmRequested.Broadcast(ActiveSeat,Sel.CharacterId);
}

void AAstrariumStage::CancelDeparture()
{
    const bool bWasTransition = Transitioning()||bDepartComplete;
    EntryTime = -1.f; Announced = false; bDepartComplete = false; IsDragging = false;
    Action = -1; PresentedSlot = -1; Spin = false; Turn = 0; DragYaw = 0; DesiredYaw = 0; Zoom = 0;
    ShowingRoster = !Roster.IsValidIndex(ActiveSeat) || Roster[ActiveSeat].CharacterId.IsEmpty();
    for (int32 I=0; I<5; ++I) { SeatFrom[I]=SeatPos[I]; SeatYawFrom[I]=SeatYaw[I]; }
    SwitchTime = Elapsed; Changing = false;
    for (int32 I=0; I<5; ++I)
    {
        if (IsValid(Actors.IsValidIndex(I)?Actors[I].Get():nullptr))
        {
            Actors[I]->SetActorHiddenInGame(false);
            SetActorPhase(I,FName(TEXT("Idle")));
        }
    }
    ComputeTargets(!ShowingRoster);
    if (bWasTransition) UE_LOG(LogTemp,Log,TEXT("Vigilia: partida cancelada; foco e visibilidade restaurados na vaga %d."),ActiveSeat);
}

void AAstrariumStage::SetInspection(bool Enabled)
{
    if (ShowingRoster&&Enabled) SelectSeat(ActiveSeat!=INDEX_NONE?ActiveSeat:FirstOccupiedSeat());
}

void AAstrariumStage::RotatePreview(float Degrees){ DesiredYaw += FMath::DegreesToRadians(Degrees); }

void AAstrariumStage::PresentEquipmentSlot(int32 SlotIndex)
{
    if (!Ready||ShowingRoster||Transitioning()||!Roster.IsValidIndex(ActiveSeat)||Roster[ActiveSeat].CharacterId.IsEmpty()) return;
    if (!IsSeatReady(ActiveSeat)||!IsValid(Actors.IsValidIndex(ActiveSeat)?Actors[ActiveSeat].Get():nullptr)) return;
    SlotIndex = FMath::Clamp(SlotIndex,0,7);
    Action = SlotIndex; GestureTime = Elapsed; PresentedSlot = SlotIndex; Spin = false; Turn = 0;
    bool bOk = false;
    if (AAstrariumPreviewActor* Preview = Cast<AAstrariumPreviewActor>(Actors[ActiveSeat].Get())) bOk = Preview->PresentEquipmentSlot(SlotIndex);
    if (!bOk) SetActorPhase(ActiveSeat,FName(TEXT("Showcase")));
    static const TCHAR* Names[8]={TEXT("Elmo"),TEXT("Peitoral"),TEXT("Luvas"),TEXT("Calcas"),TEXT("Botas"),TEXT("Arma"),TEXT("Defesa"),TEXT("Asas")};
    LastPresentation = FString::Printf(TEXT("slot=%d(%s) ok=%d"),SlotIndex,Names[SlotIndex],bOk?1:0);
    UE_LOG(LogTemp,Log,TEXT("AgeOfAether[Astrarium]: apresentar slot=%d(%s) ok=%d"),SlotIndex,Names[SlotIndex],bOk?1:0);
    ShowNotice(FString::Printf(TEXT("Apresentando: %s"),Names[SlotIndex]),1.6f);
}

void AAstrariumStage::Salute()
{
    if (!Ready||ShowingRoster||Transitioning()||!Roster.IsValidIndex(ActiveSeat)||Roster[ActiveSeat].CharacterId.IsEmpty()) return;
    if (!IsSeatReady(ActiveSeat)||!IsValid(Actors.IsValidIndex(ActiveSeat)?Actors[ActiveSeat].Get():nullptr)) return;
    Action = 8; GestureTime = Elapsed; PresentedSlot = -1; Spin = false; Turn = 0;
    bool bOk = false;
    if (AAstrariumPreviewActor* Preview = Cast<AAstrariumPreviewActor>(Actors[ActiveSeat].Get())) bOk = Preview->Salute();
    if (!bOk) SetActorPhase(ActiveSeat,FName(TEXT("Showcase")));
    LastPresentation = FString::Printf(TEXT("saudacao ok=%d"),bOk?1:0);
    UE_LOG(LogTemp,Log,TEXT("AgeOfAether[Astrarium]: saudacao ok=%d"),bOk?1:0);
}

void AAstrariumStage::StartFullSpin()
{
    if (!Ready||ShowingRoster||Transitioning()) return;
    Spin = true; Turn = 0; Action = -1; PresentedSlot = -1;
    LastPresentation = TEXT("giro360");
    UE_LOG(LogTemp,Log,TEXT("AgeOfAether[Astrarium]: giro360 iniciado"));
}

void AAstrariumStage::SetHoverRotation(bool bEnabled){ bHoverRotationEnabled = bEnabled; }

FString AAstrariumStage::GetPresentationSummary() const
{
    const double YawDeg = FMath::RadiansToDegrees(Turn + DesiredYaw);
    return FString::Printf(TEXT("slot=%d last=%s yaw=%.2f spinRemaining=%.2f hover=%d hoverRot=%d"),PresentedSlot,*LastPresentation,YawDeg,Spin?FMath::Max(0.0,2*PI-Turn):0.0,bHoverFocus?1:0,bHoverRotationEnabled?1:0);
}

void AAstrariumStage::SetInputEnabled(bool bEnabled)
{
    bInputEnabledByGame = bEnabled;
    EnableInputPolling = bEnabled;
    if (APlayerController* PC = GetWorld()?GetWorld()->GetFirstPlayerController():nullptr)
    {
        if (bEnabled)
        {
            PC->bShowMouseCursor = true;
            FInputModeGameAndUI Mode; Mode.SetHideCursorDuringCapture(false);
            Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
            PC->SetInputMode(Mode);
        }
    }
}

void AAstrariumStage::ShowNotice(const FString& Text, float Duration)
{
    Notice = Text; NoticeUntil = Elapsed + FMath::Max(.5f,Duration);
}

void AAstrariumStage::EndPlay(const EEndPlayReason::Type Reason)
{
    for (auto& A : Actors) { if (IsValid(A.Get())) A->Destroy(); }
    Super::EndPlay(Reason);
}

void AAstrariumStage::StepSelection(int32 Delta)
{
    if (!HasAnyCharacter()) return;
    const int32 Start = Roster.IsValidIndex(ActiveSeat)?ActiveSeat:FirstOccupiedSeat();
    for (int32 Step=1; Step<=5; ++Step)
    {
        const int32 Idx = ((Start+Delta*Step)%5+5)%5;
        if (Roster.IsValidIndex(Idx)&&!Roster[Idx].CharacterId.IsEmpty()) { SelectSeat(Idx); return; }
    }
}

void AAstrariumStage::Poll(APlayerController* PC)
{
    if (!PC) return;
    const bool bFormation = ShowingRoster;
    if (PC->WasInputKeyJustPressed(EKeys::H)) ShowOverlay = !ShowOverlay;
    if (bFormation)
    {
        if (PC->WasInputKeyJustPressed(EKeys::Right)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right))
        {
            for (int32 Step=1; Step<=5; ++Step)
            {
                const int32 Idx = (HighlightSeat+Step)%5;
                if (Roster.IsValidIndex(Idx)&&!Roster[Idx].CharacterId.IsEmpty()) { HighlightSeat = Idx; ActiveSeat = Idx; break; }
            }
        }
        if (PC->WasInputKeyJustPressed(EKeys::Left)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left))
        {
            for (int32 Step=1; Step<=5; ++Step)
            {
                const int32 Idx = ((HighlightSeat-Step)%5+5)%5;
                if (Roster.IsValidIndex(Idx)&&!Roster[Idx].CharacterId.IsEmpty()) { HighlightSeat = Idx; ActiveSeat = Idx; break; }
            }
        }
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
        for (int32 I=0; I<5; ++I) if (PC->WasInputKeyJustPressed(Keys[I])) { HighlightSeat = I; SelectSeat(I); return; }
        if (PC->WasInputKeyJustPressed(EKeys::Enter)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom))
        {
            const int32 Sel = Roster.IsValidIndex(HighlightSeat)?HighlightSeat:(ActiveSeat!=INDEX_NONE?ActiveSeat:0);
            if (Roster.IsValidIndex(Sel)&&!Roster[Sel].CharacterId.IsEmpty()) SelectSeat(Sel);
            else
            {
                const int32 Free = FirstFreeSeat();
                if (Free!=INDEX_NONE) OnCreateCharacter.Broadcast(Free);
            }
            return;
        }
    }
    else
    {
        if (PC->WasInputKeyJustPressed(EKeys::Escape)||PC->WasInputKeyJustPressed(EKeys::BackSpace)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) { ReturnToRoster(); return; }
        if (PC->WasInputKeyJustPressed(EKeys::Right)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)) { StepSelection(1); return; }
        if (PC->WasInputKeyJustPressed(EKeys::Left)||PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left)) { StepSelection(-1); return; }
        if (PC->WasInputKeyJustPressed(EKeys::Enter)||PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Bottom)) { Confirm(); return; }
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
        for (int32 I=0; I<5; ++I) if (PC->WasInputKeyJustPressed(Keys[I])) { SelectSeat(I); return; }
        if (PC->WasInputKeyJustPressed(EKeys::MouseScrollUp)) Zoom = FMath::Min(.35,Zoom+.06);
        if (PC->WasInputKeyJustPressed(EKeys::MouseScrollDown)) Zoom = FMath::Max(-.1,Zoom-.06);
    }
    if (!PC->IsInputKeyDown(EKeys::LeftMouseButton)) IsDragging = false;
    float MX,MY; int32 W,H;
    PC->GetViewportSize(W,H);
    if (!W||!H||!PC->GetMousePosition(MX,MY)) { bHoverFocus = false; return; }
    const float Fw=float(W),Fh=float(H);
    const bool bClick=PC->WasInputKeyJustPressed(EKeys::LeftMouseButton);
    if (bFormation)
    {
        const float Pitch=FormPitch(Fw,Fh);
        if (bClick)
        {
            for (int32 J=0; J<5; ++J)
            {
                const float X=Fw*.5f+(J-2)*Pitch;
                if (InRect(MX,MY,X-Pitch*.48f,Fh*.214f,Pitch*.96f,Fh*.653f)) { HighlightSeat=J; SelectSeat(J); return; }
            }
        }
        return;
    }
    const float B=FocusPanelW(Fw),L=Fw-B;
    const bool Hover=InRect(MX,MY,Fw*.286f,Fh*.122f,Fw*.185f,Fh*.766f);
    bHoverFocus = Hover && !Transitioning() && !IsDragging && PC->IsInputKeyDown(EKeys::LeftMouseButton)==false;
    if (bClick)
    {
        auto ClickStep = [this](int32 Delta)
        {
            const int32 Start=ActiveSeat;
            for(int32 Step=1;Step<=5;++Step)
            {
                const int32 Idx=((Start+Delta*Step)%5+5)%5;
                if (Roster.IsValidIndex(Idx)&&!Roster[Idx].CharacterId.IsEmpty()) { SelectSeat(Idx); return; }
            }
        };
        if (InRect(MX,MY,L+.045f*B,Fh*.055f,.126f*B,Fh*.056f)) { ClickStep(-1); return; }
        if (InRect(MX,MY,L+.83f*B,Fh*.055f,.126f*B,Fh*.056f)) { ClickStep(1); return; }
        for (int32 J=0; J<8; ++J)
        {
            const float Top=(.229f+J*.069f)*Fh;
            if (InRect(MX,MY,L+.055f*B,Top,.89f*B,Fh*.067f)) { PresentEquipmentSlot(J); return; }
        }
        if (InRect(MX,MY,L+.07f*B,Fh*.808f,.86f*B,Fh*.077f)) { Confirm(); return; }
        if (InRect(MX,MY,L+.15f*B,Fh*.903f,.70f*B,Fh*.055f)) { ReturnToRoster(); return; }
        if (InRect(MX,MY,.267f*Fw,Fh*.928f,.107f*Fw,Fh*.05f)) { Salute(); return; }
        if (InRect(MX,MY,.384f*Fw,Fh*.928f,.107f*Fw,Fh*.05f)) { StartFullSpin(); return; }
        if (MX<L)
        {
            for (int32 I=0; I<5; ++I)
            {
                if (I==ActiveSeat||!Roster.IsValidIndex(I)||Roster[I].CharacterId.IsEmpty()||!IsValid(Actors[I])) continue;
                FVector2D S;
                if (PC->ProjectWorldLocationToScreen(Actors[I]->GetActorLocation()+P(0,.61,0),S,true)
                    &&InRect(MX,MY,S.X-Fh*.068f,S.Y-Fh*.17f,Fh*.136f,Fh*.34f)) { SelectSeat(I); return; }
            }
            if (IsSeatReady(ActiveSeat)&&IsValid(Actors.IsValidIndex(ActiveSeat)?Actors[ActiveSeat].Get():nullptr))
            {
                IsDragging=true; MouseStart=MX; PivotYaw=DesiredYaw;
            }
        }
    }
    if (IsDragging) DesiredYaw = PivotYaw + (MX-MouseStart)*.00375;
}

void AAstrariumStage::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!Ready) return;
    Elapsed += FMath::Min(DeltaSeconds,.125f);
    const bool bTransition = Transitioning();
    const bool bFormation = ShowingRoster;
    const double T = Elapsed;
    const double D = bTransition ? FMath::Max(Elapsed-EntryTime,0.f) : -8.0;
    const double Q = T - SwitchTime;
    const double Age = T - GestureTime;
    const bool bFocus = !bFormation && !bTransition && Roster.IsValidIndex(ActiveSeat) && !Roster[ActiveSeat].CharacterId.IsEmpty() && IsSeatReady(ActiveSeat);
    if (EnableInputPolling&&bInputEnabledByGame&&!bTransition)
    {
        if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) Poll(PC);
    }
    if (Action>=0 && Age > (Action==8?3.62:(Action==7?2.75:2.4))) { Action=-1; PresentedSlot=-1; }
    if (bTransition&&Elapsed>=EntryTime&&!Announced)
    {
        Announced=true;
        if (Roster.IsValidIndex(ActiveSeat)&&!Roster[ActiveSeat].CharacterId.IsEmpty()) SetActorPhase(ActiveSeat,FName(TEXT("Depart")));
        for (int32 I=0; I<5; ++I)
        {
            if (I==ActiveSeat||!Roster.IsValidIndex(I)||Roster[I].CharacterId.IsEmpty()||!IsValid(Actors[I])) continue;
            if (AAstrariumPreviewActor* P = Cast<AAstrariumPreviewActor>(Actors[I].Get())) P->Salute();
        }
        UE_LOG(LogTemp,Log,TEXT("AgeOfAether[Vigilia]: partida iniciada slot=%d rota portal"),ActiveSeat);
    }
    if (bTransition&&D>=7.05f&&!bDepartComplete)
    {
        bDepartComplete=true;
        const FString ID=(Roster.IsValidIndex(ActiveSeat)?Roster[ActiveSeat].CharacterId:FString());
        if (!ID.IsEmpty()) OnEnterWorld.Broadcast(ActiveSeat,ID);
        if (IsActorBeingDestroyed()) return;
    }
    // Hover/spin rotation (demo: smooth 360 hover and full-spin button).
    const bool bWasHoverRotating=bHoverWasRotating;
    if (bFocus && Action<0 && (Spin||bHoverFocus))
    {
        Turn += DeltaSeconds*1.06;
        if (Spin && Turn>2*PI) { Spin=false; Turn=0; }
        bHoverWasRotating = true;
    }
    else
    {
        Turn = FMath::UnwindRadians(Turn)*FMath::Exp(-DeltaSeconds*6.0);
        bHoverWasRotating = false;
    }
    if (bHoverWasRotating!=bWasHoverRotating)
        UE_LOG(LogTemp,Log,TEXT("AgeOfAether[Astrarium]: hover giro=%d yaw=%.1f"),bHoverWasRotating?1:0,FMath::RadiansToDegrees(Turn+DesiredYaw));
    CurrentYaw = Turn + DesiredYaw;
    Focus = FMath::Clamp(Focus + DeltaSeconds*(bFormation?-.63:.55),0.,1.);
    // Camera and portal path ported from SelectChar-Fosco-UE5.9.
    int32 VW=0,VH=0;
    if (APlayerController* PC = GetWorld()->GetFirstPlayerController()) { PC->GetViewportSize(VW,VH); }
    const double Aspect = (VW>0&&VH>0) ? double(VW)/double(VH) : 16.0/9.0;
    const double F=Ease(0,1,Focus)*(Changing&&!bFormation?1-.48*Ease(0,.72,Q)*(1-Ease(.95,2,Q)):1.);
    const double G=Ease(0,1.59,D),Track=Ease(2.65,7.06,D);
    const double U=FMath::Clamp((D-1.649)/5.48,0.,1.),Ramp=.102;
    const double ZH=-4.86*(U<Ramp?U*U/(2*Ramp):U>1-Ramp?1-Ramp-(1-U)*(1-U)/(2*Ramp):U-Ramp/2)/(1-Ramp);
    const double XH=1.056*Ease(1.503,3.86,-ZH);
    const double Mask=Action<0?0:Ease(0,.65,Age)*(1-Ease(Action==8?2.85:1.4,Action==8?3.62:2.35,Age));
    static constexpr double Dist[]={.405,.27,.185,.14,.181,-.051,.119,-.136,.22};
    static constexpr double Aim[]={.214,.119,.038,-.221,-.293,.012,.043,.039,.146};
    const int32 ActionIdx=FMath::Clamp(Action,0,8);
    const double In=Mask*Dist[ActionIdx];
    const double Wide=FMath::Max(1.,1.72/Aspect);
    const double CamZ=Mix(Mix(6.163*FMath::Max(1.,1.735/Aspect),2.825*(1-In-Zoom)*Wide,F),4.253-3.93*Track,G);
    const double CamX=.346*(Aspect/1.778)*F*(1-G)*(1-Zoom-In)*Wide+G*(-.293+1.264*Track);
    const double CamY=Mix(Mix(.759,.699+In*.24,F),.953-.237*Track,G);
    const double AimY=Mix(Mix(.499,.584+.248*Zoom+Mask*Aim[ActionIdx],F),.616+Track*.171,G);
    const FVector CamPos=P(CamX,CamY,CamZ);
    Lens->SetWorldLocationAndRotation(CamPos,(P(CamX+.323*G*(1-Track),AimY,Mix(0,ZH-.433,G))-CamPos).Rotation());
    Lens->SetFieldOfView(float(FMath::RadiansToDegrees(2.*FMath::Atan(Mix(.249,.28,F)*Aspect))));
    Lens->PostProcessSettings.AutoExposureBias = 0.f;
    if (PortalMesh)
    {
        PortalMesh->SetVisibility(D>.44);
        PortalMesh->SetRelativeScale3D(FVector(Ease(.45,1.93,D)*(1+.013*FMath::Sin(T*11))));
        PortalMesh->SetRelativeRotation(FRotator(0,0,-T*62));
    }
    if (PortalLight) PortalLight->SetIntensity(float(Ease(.45,1.93,D)*(2900.+460.*FMath::Sin(T*7))));
    const bool bDoPose = T>=NextPose;
    if (bDoPose) { NextPose = T+.031; UpdateFireCard(); }
    if (FireLight) FireLight->SetIntensity(float(1150+120*FMath::Sin(T*16.5)+89*FMath::Cos(T*10.9)));
    // Seat transforms/animation for Mode formation/focus/departure.
    for (int32 I=0; I<5; ++I)
    {
        AActor* SeatActor=Actors.IsValidIndex(I)?Actors[I].Get():nullptr;
        if (!IsValid(SeatActor)) continue;
        const bool bHasSeat=Roster.IsValidIndex(I)&&!Roster[I].CharacterId.IsEmpty();
        const bool bReady=SeatReady.IsValidIndex(I)&&SeatReady[I];
        if (!bHasSeat||!bReady) { SeatActor->SetActorHiddenInGame(true); continue; }
        FVector V=SeatPos[I]; double Heading=SeatYaw[I]; bool bHide=false;
        const bool bIsChosen=(I==ActiveSeat);
        if (bTransition)
        {
            if (bIsChosen)
            {
                const double Floor=.022*(1-Ease(.844,.901,-ZH))+.022*(1-Ease(.794,.845,-ZH))+.023*(1-Ease(.72,.798,-ZH));
                V=P(XH,Floor,ZH);
                Heading=PI*Ease(.24,1.95,D)-.51*Ease(.777,1.96,-ZH)*(1-Ease(2.53,3.752,-ZH));
                if (D>7.15) bHide=true;
                // keep chosen facing camera orientation path (no Turn/Drag)
            }
            else
            {
                V=SeatTo[I]; Heading=SeatYawTo[I];
                const int32 S=SeatRole[I];
                const double L=Ease(.27+I*.045,1.72+I*.039,D);
                if (S==3||S==5) { V.X+=Unit*L*(S==5?-.294:1.281); V.Y+=Unit*L*(S==5?.716:-1.005); V.Z*=(1.-L); }
                if (S==4) V.Y+=Unit*.604*L;
                if (S==1) V.Y-=Unit*.241*L;
                if (S==2) V.X-=Unit*.399*L;
                Heading=Mix(Heading,FMath::Atan2(XH-V.Y/Unit,FMath::Max(-.66,ZH+V.X/Unit)),Ease(.72,6.37,D)*.88);
            }
            SeatPos[I]=V; SeatYaw[I]=float(Heading);
        }
        else
        {
            const double A=Ease(0,1.82,Q);
            V=FMath::Lerp(SeatFrom[I],SeatTo[I],A);
            Heading=FMath::Lerp(double(SeatYawFrom[I]),double(SeatYawTo[I]),A);
            if (!bFormation&&bIsChosen) Heading += Turn + DragYaw;
            SeatPos[I]=V; SeatYaw[I]=float(Heading);
        }
        const FQuat Rot(FVector::UpVector, PI - Heading); // demo faces -X; real hero actor is authored facing +X
        const FTransform LocalXf(Rot,V,FVector(1.f));
        SeatActor->SetActorRelativeTransform(Roster[I].ModelOffset*LocalXf);
        SeatActor->SetActorHiddenInGame(bHide);
    }
}

// HUD / GameMode below

AAstrariumGameMode::AAstrariumGameMode()
{
    DefaultPawnClass = nullptr; HUDClass = AAstrariumHUD::StaticClass();
    PlayerControllerClass = AAstrariumPlayerController::StaticClass();
}
void AAstrariumGameMode::BeginPlay()
{
    Super::BeginPlay();
    AAstrariumStage* Existing = nullptr;
    for (TActorIterator<AAstrariumStage> It(GetWorld()); It; ++It) { Existing = *It; break; }
    if (!Existing&&GetWorld()) GetWorld()->SpawnActor<AAstrariumStage>();
}
AAstrariumPlayerController::AAstrariumPlayerController(){ bAutoManageActiveCameraTarget = false; bShowMouseCursor = true; }
void AAstrariumHUD::BeginPlay()
{
    Super::BeginPlay();
    for (TActorIterator<AAstrariumStage> It(GetWorld()); It; ++It) { Stage = *It; break; }
}

void AAstrariumHUD::DrawHUD()
{
    Super::DrawHUD();
    if (!Canvas) return;
    if (!IsValid(Stage))
    {
        for (TActorIterator<AAstrariumStage> It(GetWorld()); It; ++It) { Stage = *It; break; }
    }
    if (!IsValid(Stage) || !Stage->Ready || !Stage->ShowOverlay) return;
    const float W = float(Canvas->SizeX), H = float(Canvas->SizeY);
    if (W <= 0.f || H <= 0.f) return;
    const float Scale = UiScale(W,H);
    const FLinearColor Linho(.61f,.55f,.456f,1.f), Ivory(.84f,.81f,.74f,1.f), Black(.006f,.009f,.012f,.95f), Line(.246f,.256f,.24f,.65f), Wine(.16f,.037f,.034f,.98f), LineSoft(.246f,.256f,.24f,.30f);
    auto Text = [this,W,H,Scale](const FString& S,float X,float Y,float Size,const FLinearColor& C,bool bCenter=true)
    {
        float A=0.f,B=0.f; UFont* Font=GEngine->GetMediumFont(); const float FS=Scale*Size;
        GetTextSize(S,A,B,Font,FS);
        DrawText(S,FLinearColor(0,0,0,.95f),X-A*.5f+1.f,Y-B*.5f+2.f,Font,FS);
        DrawText(S,C,X-A*.5f,Y-B*.5f,Font,FS);
    };
    auto Rect = [this](const FLinearColor& C,float X,float Y,float B,float K){ DrawRect(C,X,Y,B,K); };
    auto Button = [&](const FString& S,float X,float Y,float B,float K)
    {
        Rect(Black,X,Y,B,K); Rect(Line,X,Y,B,1.f); Rect(LineSoft,X,Y+K-1.f,B,1.f);
        Text(S,X+B*.5f,Y+K*.5f,1.14f,Ivory);
    };
    const bool bDep = Stage->Transitioning();
    const float D = Stage->GetDepartureElapsed();
    if (bDep)
    {
        Rect(FLinearColor::Black,0,0,W,H*.057f); Rect(FLinearColor::Black,0,H*.943f,W,H*.057f);
        const float A = float(FMath::Clamp((D-6.56)/.70,0.f,1.f));
        if (D>6.56f) Rect(FLinearColor(.46f,.79f,1.f,A),0,0,W,H);
        if (D>7.29f)
        {
            Rect(FLinearColor(0.006f,0.009f,0.012f,1.f),0,0,W,H);
            Text(TEXT("A G U A R D E  O  S E R V I D O R"),W*.5f,H*.47f,1.9f,Linho);
        }
        return;
    }
    const bool bFormation = Stage->ShowingRoster;
    const int32 Active = Stage->ActiveSeat;
    const bool bAny = Stage->HasAnyCharacter();
    if (bFormation)
    {
        Text(TEXT("A G E   O F   A E T H E R"),195*Scale,.125f*H,1.68f,Linho);
        Text(TEXT("V I G \u00cd L I A   D A S   C I N Z A S"),195*Scale,.162f*H,.99f,Ivory);
        const float Pitch=FormPitch(W,H);
        const int32 Highlight=Stage->GetHighlightSeat();
        for (int32 J=0; J<5; ++J)
        {
            const float X=W*.5f+(J-2)*Pitch;
            const bool bHas=Stage->Roster.IsValidIndex(J)&&!Stage->Roster[J].CharacterId.IsEmpty();
            const bool bHot=(J==Highlight);
            Rect(bHot?Linho:Line,X-Pitch*.38f,H*.775f,Pitch*.76f,2.f);
            if (bHas)
            {
                const FAetherSeat& Seat=Stage->Roster[J];
                const FLinearColor Col=bHot?Ivory:Linho;
                Text(Seat.DisplayName,X,H*.808f,1.5f,Col);
                const FString Sub=Stage->IsSeatReady(J)?FString::Printf(TEXT("%s  /  Nv. %d"),*Seat.Archetype,Seat.Level):TEXT("CARREGANDO...");
                Text(Sub,X,H*.842f,1.03f,Ivory);
                if (!Stage->GetSeatError(J).IsEmpty()) Text(TEXT("ERRO DE VISUAL"),X,H*.865f,.9f,Wine);
            }
            else
            {
                Text(TEXT("+ CRIAR"),X,H*.808f,1.35f,Linho);
                Text(Stage->Roster.Num()>0?TEXT("Vaga livre"):TEXT("Conta vazia"),X,H*.842f,1.0f,Ivory);
            }
        }
        Text(bAny?TEXT("1 - 5     \u00b7     SETAS PARA ALTERNAR     \u00b7     ENTER / CLIQUE PARA ESCOLHER"):TEXT("Crie seu primeiro personagem para entrar"),W*.5f,H*.95f,1.03f,Linho);
        if (Stage->Elapsed<Stage->NoticeUntil) Text(Stage->Notice,W*.5f,H*.088f,1.35f,Ivory);
        return;
    }
    // Focus mode (right panel + real equipment list)
    const FAetherSeat Hero = Stage->SelectedSeat();
    const float B=FocusPanelW(W),L=W-B;
    Rect(Black,L,0,B,H); Rect(Line,L,0,2.f,H);
    Text(Hero.DisplayName,L+B*.5f,H*.085f,2.05f,Ivory);
    Text(FString::Printf(TEXT("%s   \u00b7   Nv. %d"),*Hero.Archetype,Hero.Level),L+B*.5f,H*.137f,1.1f,Linho);
    Button(TEXT("<"),L+.045f*B,H*.055f,.126f*B,H*.056f);
    Button(TEXT(">"),L+.83f*B,H*.055f,.126f*B,H*.056f);
    Text(TEXT("E Q U I P A M E N T O S"),L+.5f*B,H*.197f,.95f,Linho);
    static const TCHAR* SlotNames[8]={TEXT("Elmo"),TEXT("Peitoral"),TEXT("Luvas"),TEXT("Cal\u00e7as"),TEXT("Botas"),TEXT("Arma"),TEXT("Defesa"),TEXT("Asas")};
    for (int32 J=0; J<8; ++J)
    {
        const float Top=(.229f+J*.069f)*H;
        const bool bSel=Stage->GetPresentedSlot()==J;
        if (bSel) Rect(Wine,L+.049f*B,Top,.9f*B,.067f*H);
        Rect(Line,L+.057f*B,Top,.886f*B,1.f);
        Text(FString::Printf(TEXT("%d"),J+1),L+.085f*B,Top+.034f*H,.98f,bSel?Ivory:Linho);
        Text(SlotNames[J],L+.18f*B,Top+.034f*H,.95f,bSel?Ivory:Linho);
        const FString Item=(Hero.EquipmentNames.IsValidIndex(J)&&!Hero.EquipmentNames[J].IsEmpty())?Hero.EquipmentNames[J]:TEXT("-");
        Text(Item.Left(30),L+.63f*B,Top+.034f*H,1.0f,bSel?Ivory:Linho);
    }
    Button(TEXT("C O N E C T A R"),L+.07f*B,H*.808f,.86f*B,H*.077f);
    Button(TEXT("Voltar"),L+.15f*B,H*.903f,.70f*B,H*.055f);
    Button(TEXT("Sauda\u00e7\u00e3o"),.267f*W,H*.928f,.107f*W,H*.05f);
    Button(TEXT("Girar 360\u00b0"),.384f*W,H*.928f,.107f*W,H*.05f);
    Text(TEXT("Passe o mouse no her\u00f3i para girar  \u00b7  arraste ou use a roda"),W*.39f,H*.982f,1.0f,Linho);
    if (Stage->Elapsed<Stage->NoticeUntil) Text(Stage->Notice,W*.39f,H*.09f,1.35f,Ivory);
}
