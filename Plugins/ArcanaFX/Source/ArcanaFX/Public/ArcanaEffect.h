#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ArcanaEffect.generated.h"

class UProceduralMeshComponent;
class UMaterialInterface;
struct FArcanaMeshState;

/** Local, cosmetic effect. Spawn with the actor origin at ground level. */
UCLASS(Blueprintable, BlueprintType)
class ARCANAFX_API AArcanaEffect : public AActor
{
    GENERATED_BODY()
public:
    AArcanaEffect();
    UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Arcana")
    TObjectPtr<UProceduralMeshComponent> Surface;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true"))
    FName SkillKey = FName(TEXT("DW_Nova"));

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true"))
    TObjectPtr<UMaterialInterface> EffectMaterial;

    /** World-space ground position of the intended target. */
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true"))
    FVector Destination = FVector::ZeroVector;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true"))
    bool bUseDestination = false;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true",ClampMin="0.01"))
    float SizeMultiplier = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true",ClampMin="0.01"))
    float PlaybackSpeed = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true",ClampMin="0",ClampMax="3"))
    float Brightness = 1.f;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true",ClampMin="0",ClampMax="2"))
    int32 Quality = 2;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana", meta=(ExposeOnSpawn="true"))
    bool bRepeat = false;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana")
    bool bDestroyOnFinish = true;
    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Arcana")
    float CullDistanceCm = 4500.f;

    UFUNCTION(BlueprintCallable,Category="Arcana")
    bool PlaySpell(FName NewSkillKey);

    UFUNCTION(BlueprintPure,Category="Arcana")
    static TArray<FName> ListSpells();

    UFUNCTION(BlueprintPure,Category="Arcana")
    static float DurationSeconds(FName Key);

    virtual void Tick(float DeltaSeconds) override;
protected:
    virtual void BeginPlay() override;
private:
    TSharedPtr<FArcanaMeshState> State;
    int32 CurrentIndex = INDEX_NONE;
    float Elapsed = 0.f;
    void FinishEffect();
};
