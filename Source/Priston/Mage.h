#pragma once

#include "CoreMinimal.h"
#include "Components/SkeletalMeshComponent.h"
#include "Mage.generated.h"

class UProceduralMeshComponent;
class UAnimSequence;
class UPointLightComponent;

// The traveller owns movement, navigation and the camera. This component
// poses each class, or the original Mage when the local models are absent.
UCLASS()
class PRISTON_API UMageMesh : public USkeletalMeshComponent
{
    GENERATED_BODY()
public:
    void Equip(UMaterialInterface* Paint);
    void MakeRobes(UProceduralMeshComponent* Body,
        const TArray<TObjectPtr<UProceduralMeshComponent>>& Limbs,UMaterialInterface* Paint);
#if !UE_BUILD_SHIPPING
    double AdvanceUs=0,PoseUs=0;
#endif
    void Advance(float Dt, float Speed);
    FVector FocusWorld() const;
    TWeakObjectPtr<class UWindbellHunt> Combat;
    void BeginBasic();
    void PreviewBasic();
    void StopPreview();
    void React();
    void Recover();
    void StreetFill(float Level);
    bool Previewing() const { return PreviewAge<.8f; }
    bool HasPlayerClips() const { return bV2; }
    uint32 Footfalls=0;
    int ContactSide=0;
    float ContactStrength=0;
#if !UE_BUILD_SHIPPING
    float SoleHeight(int Side) const { return Feet[Side].Height; }
#endif
    void CastSpell() { CastAge=0; bStarfall=false; }
    void CastStarfall() { CastAge=0; bStarfall=true; }
    virtual void FinalizeBoneTransform() override;
    bool IsDressed() const { return Sequence || Idle; }
    int32 CurrentLook() const { return Look; }
    bool SelectLook(int32 Index);

private:
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Sequence;
    int32 Look=INDEX_NONE, Gait=0;
    float Cycle=0;
    FName FocusBone;
    void AddFill();
    void AddPalmLight(USceneComponent* Parent,FName Socket=NAME_None);
    void AnimatePlayer(float Dt,float Speed);
    void LayerActions();
    void PlantFeet();
    void Layer(int First,int Last,float T,float Alpha,bool FullBody);
    struct FPlant
    {
        int Bone=INDEX_NONE;
        FVector Anchor=FVector::ZeroVector;
        float Grade=0,Upper=0,Lower=0,Height=0;
        bool Locked=false;
    };
    FPlant Feet[2];
    bool bFocusRig=false,bWand=false;
    bool bV2=false,bPositioned=false,bAlternate=false,bNextRight=false;
    float PreviewAge=1,ReactAge=1,RecoverAge=2,CombatWeight=0,ReadyTime=0;
    float LastPace=0,Lean=0,Turn=0,Trail=0,Heading=0,Delta=0,LegFade=.15f;
    FVector PreviousPlace=FVector::ZeroVector;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Idle;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Walk;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Run;
    UPROPERTY(Transient) TObjectPtr<UAnimSequence> Playing;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> SpellArm;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Orrery;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Light;
    UPROPERTY(Transient) TObjectPtr<UProceduralMeshComponent> Mantle;
    UPROPERTY(Transient) TObjectPtr<UMaterialInstanceDynamic> Radiance;
    UPROPERTY(Transient) TObjectPtr<UPointLightComponent> PalmLight;
    TWeakObjectPtr<UPointLightComponent> ShoulderLight;

    TArray<FTransform> Previous;
    bool bStarfall=false;
    float Transition=0, Time=0, Motion=0, CastAge=1, Lift=0;
    void PoseHand();
    void ShowFocus(FVector Palm);
};
