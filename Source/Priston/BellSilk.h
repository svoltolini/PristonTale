#pragma once
#include "CoreMinimal.h"
#include "ProceduralMeshComponent.h"
#include "BellSilk.generated.h"

class UWindbellHunt;
class UNiagaraComponent;
class UPointLightComponent;

// One late update after the Cleric has published the final hand pose.
UCLASS(Transient)
class UBellSilk final : public UProceduralMeshComponent
{
    GENERATED_BODY()
public:
    void Bind(UWindbellHunt& InHunt);
    void Sleep();
    virtual void TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn) override;
private:
    TWeakObjectPtr<UWindbellHunt> Hunt;
    struct FThread
    {
        TWeakObjectPtr<UNiagaraComponent> Beam;
        TWeakObjectPtr<UMaterialInstanceDynamic> Ink;
        FVector Spread{};
        double Birth=-2;
        int Serial=-1,Victim=-1;
        bool Running=false;
    };
    FThread Pool[6];
    TWeakObjectPtr<UProceduralMeshComponent> StormLayer;
    struct FCloudGeometry
    {
        TArray<FVector> XYZ;
        TArray<FVector2D> Tex;
        TArray<int32> Indices;
        TArray<FLinearColor> Params;
    } Cloud;
    FVector SpentMark{};
    double SpentAt=-100.;
    void DrawTempest(FVector Tip,int& Lit);
    TWeakObjectPtr<UPointLightComponent> Lamps[2];
    struct FSample { FVector P; double Time; };
    TArray<FSample> Trail;
    int Stroke=-1;
    TArray<FVector> Points;
    TArray<FVector2D> UV;
    TArray<FLinearColor> Colours;
    TArray<int32> Faces;
    FVector Eye,Right,Up;
    bool Quiet=false;
    void Strip(FVector A,FVector B,FVector C,FVector D,FLinearColor Ink,bool Round);
    void Line(FVector A,FVector B,double R,FLinearColor Ink,double End=1.);
    void Star(FVector P,double R,FLinearColor Ink,double H=1.);
    void Halo(FVector P,double Size,FLinearColor Ink);
    void Paint();
    void Resonance(FVector Tip);
    void Signs(FVector Tip);
    void FloorRing(FVector Centre,double R,FLinearColor Ink,double W,int Teeth=0,double Turn=0);
    void Chime(FVector Centre,double R,FLinearColor Ink,double Phase);
    void Splinters(FVector P,double Radius,double T,FLinearColor Ink,bool Inward=false);
    FVector Ground(FVector P,double Lift=6.) const;
    FVector Origin{},LastStep{};
    int Basic=-1;
    double FootTime=-10;
    TArray<FSample> Footwork;
};
