#include "ArcanaEffect.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectGlobals.h"
#include "Kismet/GameplayStatics.h"
#include "Camera/PlayerCameraManager.h"
#include "ArcanaCore.h"

struct FArcanaMeshState
{
    ArcanaDrawing::Canvas Canvas;
    TArray<FVector> Positions,Normals;
    TArray<int32> Indices;
    TArray<FVector2D> UV;
    TArray<FColor> Colors;
    TArray<FProcMeshTangent> Tangents;
};
namespace
{
    const TArray<FName>& ArcanaKeyList()
    {
        static const TArray<FName> Keys=[](){
            TArray<FName> Result;
            for(const auto& Entry: ArcanaDrawing::Book)
            {
                Result.Add(FName(UTF8_TO_TCHAR(Entry.Key)));
            }
            return Result;
        }();
        return Keys;
    }
    ArcanaDrawing::Vec AsLocal(const FVector& Value)
    {
        return {float(Value.X),float(Value.Y),float(Value.Z)};
    }
}
AArcanaEffect::AArcanaEffect()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.TickGroup = TG_PostPhysics;
    bReplicates = false;
    Surface = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("ArcanaSurface"));
    SetRootComponent(Surface);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetGenerateOverlapEvents(false);
    Surface->SetCastShadow(false);
    Surface->SetCanEverAffectNavigation(false);
}
TArray<FName> AArcanaEffect::ListSpells(){return ArcanaKeyList();}
float AArcanaEffect::DurationSeconds(FName Key)
{
    const int32 I=ArcanaKeyList().IndexOfByKey(Key);
    return I==INDEX_NONE ? 0.f : ArcanaDrawing::Book[I].Duration;
}
void AArcanaEffect::BeginPlay()
{
    Super::BeginPlay();
    if(GetNetMode()==NM_DedicatedServer){Destroy();return;}
    if(!PlaySpell(SkillKey)){FinishEffect();}
}
bool AArcanaEffect::PlaySpell(FName NewSkillKey)
{
    const int32 I=ArcanaKeyList().IndexOfByKey(NewSkillKey);
    if(I==INDEX_NONE){UE_LOG(LogTemp,Warning,TEXT("ArcanaFX: unknown skill %s"), *NewSkillKey.ToString());return false;}
    if(!EffectMaterial)
    {
        EffectMaterial=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/ArcanaFX/M_ArcanaSpatial.M_ArcanaSpatial"));
    }
    if(!EffectMaterial)
    {
        UE_LOG(LogTemp,Warning,TEXT("ArcanaFX: assign M_ArcanaSpatial or execute preparar_3d.py in the editor."));
        return false;
    }
    if(!State.IsValid()){State=MakeShared<FArcanaMeshState>();}
    SkillKey=NewSkillKey;CurrentIndex=I;Elapsed=0;
    Surface->SetMaterial(0,EffectMaterial.Get());
    Surface->SetVisibility(false);
    SetActorTickEnabled(true);
    return true;
}
void AArcanaEffect::FinishEffect()
{
    CurrentIndex=INDEX_NONE;
    Surface->SetVisibility(false);
    SetActorTickEnabled(false);
    if(bDestroyOnFinish){Destroy();}
}
void AArcanaEffect::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if(CurrentIndex==INDEX_NONE||!State.IsValid())return;
    const auto& Data=ArcanaDrawing::Book[CurrentIndex];
    Elapsed+=DeltaSeconds*FMath::Max(.01f,PlaybackSpeed);
    if(Elapsed>=Data.Duration)
    {
        if(!bRepeat){FinishEffect();return;}
        Elapsed=FMath::Fmod(Elapsed,Data.Duration);
    }
    const FTransform Pose=GetActorTransform();
    const float Cm=100.f*FMath::Max(.01f,SizeMultiplier);
    FVector Endpoint((Data.Space=='D'?4.30:Data.Space=='M'?1.82:0.0)*Cm,0,0);
    if(bUseDestination && Data.Space!='S')Endpoint=Pose.InverseTransformPosition(Destination);
    const FQuat Face=FRotator(0,Endpoint.Rotation().Yaw,0).Quaternion();
    const FVector EndInFrame=Face.UnrotateVector(Endpoint)/Cm;
    FVector Right(0,1,0),Top(0,0,1);
    int32 DetailLevel=FMath::Clamp(Quality,0,2);
    if(const APlayerCameraManager* Cam=UGameplayStatics::GetPlayerCameraManager(this,0))
    {
        const FVector Eye=Cam->GetCameraLocation();
        const double Distance=FMath::Min(FVector::Distance(GetActorLocation(),Eye),FVector::Distance(Pose.TransformPosition(Endpoint),Eye));
        if(CullDistanceCm>0 && Distance>CullDistanceCm){Surface->SetVisibility(false);return;}
        if(Distance>2400.)DetailLevel=0;else if(Distance>1250.)DetailLevel=FMath::Min(DetailLevel,1);
        const FQuat Q=Cam->GetCameraRotation().Quaternion();
        Right=Face.UnrotateVector(Pose.InverseTransformVectorNoScale(Q.GetRightVector()));
        Top=Face.UnrotateVector(Pose.InverseTransformVectorNoScale(Q.GetUpVector()));
    }
    auto& S=*State;
    S.Canvas.animate(Data,Elapsed/Data.Duration,AsLocal(EndInFrame),AsLocal(Right),AsLocal(Top),DetailLevel);
    const int32 Active=int32(S.Canvas.points.size());
    if(Active==0){Surface->SetVisibility(false);return;}
    const bool Grow=Active>S.Positions.Num();
    if(Grow)
    {
        const int32 Count=int32(FMath::RoundUpToPowerOfTwo(uint32(Active)));
        S.Positions.SetNum(Count);S.UV.SetNum(Count);S.Colors.SetNum(Count);
        S.Indices.Reset(Count/4*6);
        for(int32 I=0;I<Count;I+=4)
        {
            S.Indices.Add(I);S.Indices.Add(I+1);S.Indices.Add(I+2);
            S.Indices.Add(I+2);S.Indices.Add(I+3);S.Indices.Add(I);
        }
    }
    const auto Encode=[this](float V){return uint8(FMath::Clamp(V*Brightness*51.f+.5f,0.f,255.f));};
    for(int32 I=0;I<Active;I++)
    {
        const auto& V=S.Canvas.points[I];
        S.Positions[I]=Face.RotateVector(FVector(V.p.x,V.p.y,V.p.z)*Cm);
        S.Colors[I]=FColor(Encode(V.c.x),Encode(V.c.y),Encode(V.c.z),255);
        S.UV[I]=FVector2D(V.u,V.v);
    }
    for(int32 I=Active;I<S.Positions.Num();I++)
    {
        S.Positions[I]=FVector::ZeroVector;S.Colors[I]=FColor::Black;S.UV[I]=FVector2D::ZeroVector;
    }
    if(Grow)
    {
        Surface->CreateMeshSection(0,S.Positions,S.Indices,S.Normals,S.UV,S.Colors,S.Tangents,false);
    }
    else
    {
        Surface->UpdateMeshSection(0,S.Positions,S.Normals,S.UV,S.Colors,S.Tangents);
    }
    Surface->SetVisibility(true);
}
