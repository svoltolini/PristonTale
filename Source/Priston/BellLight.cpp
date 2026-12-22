#include "BellSilk.h"
#include "Windbell.h"
#include "TownFigure.h"
#include "Facets.h"
#include "Mage.h"
#include "PristonEffects.h"

void UWindbellHunt::ClearBellSilk()
{
    if(Silk.IsValid()) Silk->Sleep();
}

void UWindbellHunt::DrawBell(MarketArt::FFacets& M,const ATraveler& Player)
{
    using namespace SunBell;
    using namespace MarketArt;
#if UE_BUILD_DEVELOPMENT
    if(FParse::Param(FCommandLine::Get(),TEXT("BellPlain"))) return;
#endif
    if(!Silk.IsValid() || Silk->GetOwner()!=&Player)
    {
        auto* Batch=NewObject<UBellSilk>(const_cast<ATraveler*>(&Player),NAME_None,RF_Transient);
        Batch->Bind(*this);
        Silk=Batch;
    }
    Silk->SetComponentTickEnabled(true);
    const auto& B=Caster();
    const auto* Body=CastChecked<UMageMesh>(Player.GetMesh());
    const V Up=V::UpVector,Tip=Body->FocusWorld(),Feet=B.Feet+Up*6;
    const C Amber=Dye(0xffaa26),Blue=Dye(0x66eaff);
    auto Arc=[&](V P,double R,C Ink,double Width,int Skip=5,double Angle=360,double Yaw=0.)
    {
        for(int J=0;J<36;++J)
        {
            if(Skip && !(J%Skip)) continue;
            auto Edge=[&](int K){return P+V(R,0,0).RotateAngleAxis(Yaw+Angle*K/36,Up);};
            M.Beam(Edge(J),Edge(J+1),Width,Ink);
        }
    };
    for(int J=0;J<B.Sun;++J)
    {
        const V Dir=V(1,0,0).RotateAngleAxis(120*J,Up);
        M.Beam(Tip+Dir*12,Tip+Dir*20,2.3,Amber);
    }
    auto Guide=[&](int Id,V Aim)
    {
        const auto& D=Info(Id);
        const V Dir=(Aim-B.Feet).GetSafeNormal2D(),Side=Up^Dir;
        const C GuideInk=D.Shape==Ground && FVector::Dist2D(Aim,B.Feet)>D.Reach?Dye(0xe64e1c):Amber;
        if(D.Shape==Ground) Arc(Aim+Up*7,D.Width,GuideInk,2.4);
        if(D.Shape==Radial) Arc(Feet,D.Reach,GuideInk,1.8);
        if(D.Shape==Line) for(double I:{-1.,1.}) M.Beam(Feet+Side*I*D.Width,Feet+Side*I*D.Width+Dir*D.Reach,2,GuideInk);
        if(D.Shape==Cone)
        {
            Arc(Feet,D.Reach,Blue,2,6,80,Dir.Rotation().Yaw-40);
            for(double I:{-40.,40.}) M.Beam(Feet,Feet+Dir.RotateAngleAxis(I,Up)*D.Reach,2,Blue);
        }
    };
    if(B.Aiming.Id>=0) Guide(B.Aiming.Id,B.Aiming.Aim);
    if(B.Lift.Id>=0) Guide(B.Lift.Id,B.Lift.Point);
}
