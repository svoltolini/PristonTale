#pragma once
#include "CoreMinimal.h"

// Coordinates are player-centre centimetres. The renderer and resolver both
// consume this record. No sockets, random numbers or live aim after lock.
namespace Windbell
{
enum class EFootprint : uint8 { Arc, Disc, Line, Twin, Rush };
struct FThreat
{
    FVector Base{}, Axis{1,0,0}, Mark{}, AimPoint{}, Last{}, StrikePoint{};
    uint64 Id=0;
    uint8 Cover=0;
    int8 Shoulder=1;
    FVector Reposition{};
    EFootprint Shape=EFootprint::Arc;
    double Reach=0, Width=0, HalfAngle=0, Start=0, Split=0;
    float Lead=0, Flight=0, Left=0, Fade=0;
    bool Live=false, Major=false, Spell=false, Fired=false, Hit=false, Broken=false;
    bool Breakable() const { return Live && Spell && !Fired; }
    bool Moving() const { return Shape==EFootprint::Line || Shape==EFootprint::Twin; }
    FVector Side() const { return FVector::UpVector^Axis; }
    FVector At(double X,double Y=0) const { return Base+Axis*X+Side()*Y; }
    double Along(const FVector& P) const { return (P-Base)|Axis; }
    double Across(const FVector& P) const { return (P-Base)|Side(); }
    double Front(double Remaining) const
    {
        return FMath::Lerp(Start,Reach,FMath::Clamp(1.-Remaining/FMath::Max(.001,double(Flight)),0.,1.));
    }
    bool InBand(double Y) const
    {
        return FMath::Abs(Y)<=Width+1.e-5 ||
            (Shape==EFootprint::Twin && FMath::Abs(Y-Split)<=Width+1.e-5);
    }
    bool Contains(const FVector& P) const
    {
        if(Shape==EFootprint::Disc) return FVector::DistSquared2D(P,Mark)<=Width*Width+1.e-5;
        const double X=Along(P);
        if(Shape==EFootprint::Arc)
            return FVector::DistSquared2D(Base,P)<=Reach*Reach+1.e-5 &&
                X+1.e-6>=FVector::Dist2D(Base,P)*FMath::Cos(FMath::DegreesToRadians(HalfAngle));
        return X>=Start-1.e-5 && X<=Reach+1.e-5 && InBand(Across(P));
    }
    // Intersect in relative motion. Clip the tick to the actual travelling
    // interval, including short crossings on a stalled frame and reverse runs.
    bool Crossed(const FVector& To,float Next,FVector& Point) const
    {
        const double Dt=Left-Next;
        if(Dt<=0 || Left<0 || Next>Flight) return false;
        const double A=FMath::Clamp((Left-Flight)/Dt,0.,1.), B=FMath::Clamp(Left/Dt,0.,1.);
        const FVector P=FMath::Lerp(Last,To,A), Q=FMath::Lerp(Last,To,B);
        const double U=Along(P)-Front(Left), V=Along(Q)-Front(Next);
        if((U>1.e-5 && V>1.e-5) || (U< -1.e-5 && V< -1.e-5)) return false;
        double T=FMath::Abs(U-V)<1.e-6?0.:FMath::Clamp(U/(U-V),0.,1.);
        if(FMath::Abs(U)<1.e-5 && FMath::Abs(V)<1.e-5 && !InBand(Across(P)))
        {
            const double D=Across(Q)-Across(P);
            if(FMath::Abs(D)<1.e-6) return false;
            T=2;
            for(double Centre:{0.,Split})
            {
                const double Edge=(Centre-FMath::Sign(D)*Width-Across(P))/D;
                if(Edge>=0 && Edge<=1) T=FMath::Min(T,Edge);
            }
            if(T>1) return false;
        }
        Point=FMath::Lerp(P,Q,T);
        return InBand(Across(Point));
    }
    bool Pulse(const FVector& To,float Next,FVector& Point) const
    {
        if(Next>0) return false;
        Point=FMath::Lerp(Last,To,FMath::Clamp(double(Left)/FMath::Max(.00001,double(Left-Next)),0.,1.));
        return Contains(Point);
    }
};
struct FTell { const TCHAR* Name; const TCHAR* Hint; float Lead; };
inline constexpr FTell Tells[]={
    {TEXT("Clover Pounce"),TEXT("Step back as the Knave crouches."),.68f},
    {TEXT("Orchard Brace"),TEXT("Circle past the lowered shoulder."),.68f},
    {TEXT("Briar Dart"),TEXT("Sidestep when three amber seeds line up."),1.03f},
    {TEXT("Root Sweep"),TEXT("Back out of the violet furrow."),.77f},
    {TEXT("Marsh Seal"),TEXT("Leave the broken turquoise circle."),.92f},
    {TEXT("Split Current"),TEXT("Run between the two blue crests."),1.06f},
    {TEXT("Ember Rush"),TEXT("Step across the side of the ember lane."),.78f},
    {TEXT("Bellscar Quake"),TEXT("Clear the rust patch as both arms rise."),.88f},
    {TEXT("Cinder Breath"),TEXT("Move past the edge of the fan at the throat glow."),.95f},
    {TEXT("False Chime"),TEXT("Wait for the bell to swing back, then step out."),.84f}
};
}
