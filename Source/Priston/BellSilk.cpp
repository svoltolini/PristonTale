#include "BellSilk.h"
#include "Windbell.h"
#include "TownFigure.h"
#include "Mage.h"
#include "PristonEffects.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/PlayerController.h"
#include "Misc/PackageName.h"

namespace
{
using V=FVector;
using C=FLinearColor;
const V Z(0,0,1);
const C Ivory(1,.77,.39), Honey(1,.41,.055), Fire(1,.23,.015);
double Sat(double X) { return FMath::Clamp(X,0.,1.); }
V Dir(double Angle) { return V(FMath::Cos(Angle),FMath::Sin(Angle),0); }
template<class T> T* SunAsset(const TCHAR* Name)
{
    FString Path=FString(TEXT("/Game/Characters/Players/SunBell/"))+Name;
    return FPackageName::DoesPackageExist(Path)?LoadObject<T>(nullptr,*(Path+TEXT(".")+Name)):nullptr;
}
}
void UBellSilk::Bind(UWindbellHunt& InHunt)
{
    Hunt=&InHunt;
    AActor* Owner=GetOwner();
    SetAbsolute(true,true,true);
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCanEverAffectNavigation(false);
    SetCastShadow(false);
    SetMaterial(0,SunAsset<UMaterialInterface>(TEXT("M_SunSilk")));
    PrimaryComponentTick.bCanEverTick=true;
    PrimaryComponentTick.TickGroup=TG_PostUpdateWork;
    RegisterComponent();
    if(auto* Sky=SunAsset<UMaterialInterface>(TEXT("M_TempestCloud")))
    {
        auto* Film=NewObject<UProceduralMeshComponent>(Owner,NAME_None,RF_Transient);
        Film->SetAbsolute(true,true,true);
        Film->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Film->SetCanEverAffectNavigation(false);
        Film->SetCastShadow(false);
        Film->SetTranslucentSortPriority(-2);
        Film->SetMaterial(0,Sky);
        Film->RegisterComponent();
        StormLayer=Film;
    }
    AddTickPrerequisiteComponent(CastChecked<ATraveler>(Owner)->GetMesh());
    auto* System=SunAsset<UNiagaraSystem>(TEXT("NS_SunThread"));
    auto* Thread=SunAsset<UMaterialInterface>(TEXT("M_SunThread"));
    if(Thread && System) for(auto& Part:Pool)
    {
        auto* FX=NewObject<UNiagaraComponent>(Owner,NAME_None,RF_Transient);
        FX->SetAutoActivate(false);
        FX->SetAsset(System);
        FX->SetCastShadow(false);
        FX->SetForceSolo(true);
        auto* Ink=UMaterialInstanceDynamic::Create(Thread,FX);
        FX->SetVariableMaterial(TEXT("User.Filament"),Ink);
        FX->RegisterComponent();
        Part.Beam=FX;
        Part.Ink=Ink;
        FX->SetVisibility(false);
        FX->Activate(true);
        FX->AdvanceSimulation(1,.016f);
        FX->DeactivateImmediate();
    }
    for(auto& Lamp:Lamps)
    {
        auto* Light=NewObject<UPointLightComponent>(Owner,NAME_None,RF_Transient);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetUseInverseSquaredFalloff(false);
        Light->SetLightFalloffExponent(3);
        Light->SetLightColor(C(.165,.33,1.));
        Light->SetAttenuationRadius(242);
        Light->SetIntensity(0);
        Light->RegisterComponent();
        Lamp=Light;
    }
    UE_LOG(LogTemp,Display,TEXT("SUN_POOL silk=%d ribbons=%d lights=2"),int(GetMaterial(0)!=nullptr),Pool[0].Beam.IsValid()?6:0);
}
void UBellSilk::Sleep()
{
    SetComponentTickEnabled(false);
    ClearAllMeshSections();
    if(StormLayer.IsValid()) StormLayer->ClearAllMeshSections();
    SpentAt=-100.;
    for(auto& Lamp:Lamps) if(Lamp.IsValid()) Lamp->SetIntensity(0);
    for(auto& P:Pool) if(P.Running && P.Beam.IsValid())
    {
        P.Beam->SetVisibility(false); P.Beam->DeactivateImmediate();
        P.Running=false;
    }
    Basic=-1; Footwork.Reset(); FootTime=-10;
    Stroke=-1;
    Trail.Reset();
}
void UBellSilk::Strip(V A,V B,V D,V E,C Ink,bool Round)
{
    const int I=Points.Num();
    Points.Append({A,B,D,E});
    const float X=Round?1:0;
    UV.Append({FVector2D(-1,-X),FVector2D(1,-X),FVector2D(1,X),FVector2D(-1,X)});
    Colours.Append({Ink,Ink,Ink,Ink});
    Faces.Append({I,I+1,I+2,I,I+2,I+3});
}
void UBellSilk::Line(V A,V B,double R,C Ink,double End)
{
    const V S=((B-A)^(Eye-A)).GetSafeNormal()*R;
    Strip(A-S,A+S,B+End*S,B-End*S,Ink,false);
}
void UBellSilk::Star(V P,double R,C Ink,double H)
{
    const V X=Right*R,Y=Up*(R*H);
    Strip(P-X-Y,P+X-Y,P+X+Y,P-X+Y,Ink,true);
}
void UBellSilk::Halo(V P,double Size,C Ink)
{
    Star(P,Size,Ink*.085);
    Star(P,Size*.31,Ink);
    Line(P-Right*Size*.63,P+Right*Size*.63,2.2,Ink*.42);
    Line(P-Up*Size*.4,P+Up*Size*.4,1.6,Ink*.48);
}
void UBellSilk::TickComponent(float Dt,ELevelTick Type,FActorComponentTickFunction* Fn)
{
    Super::TickComponent(Dt,Type,Fn);
    if(!Hunt.IsValid() || !GetWorld()->GetFirstPlayerController()) { Sleep(); return; }
    auto* Player=CastChecked<ATraveler>(GetOwner());
    if(CastChecked<UMageMesh>(Player->GetMesh())->CurrentLook()!=3) { Sleep(); return; }
    FRotator Facing;
    GetWorld()->GetFirstPlayerController()->GetPlayerViewPoint(Eye,Facing);
    Right=Facing.RotateVector(V::RightVector);
    Up=Facing.RotateVector(Z);
    Quiet=PristonEffects::Reduced(GetWorld());
    Points.Reset(); UV.Reset(); Faces.Reset(); Colours.Reset();
    Paint();
    if(Points.Num()) CreateMeshSection_LinearColor(0,Points,Faces,{},UV,Colours,{},false,false);
    else if(GetNumSections()) ClearAllMeshSections();
}
void UBellSilk::Paint()
{
    using namespace SunBell;
    const auto& B=Hunt->Caster();
    const auto* Player=CastChecked<ATraveler>(GetOwner());
    const auto* Body=CastChecked<UMageMesh>(Player->GetMesh());
    const V Tip=Body->FocusWorld();
    Signs(Tip);
    Resonance(Tip);
    const double Now=B.Time;
    const auto& Lift=B.Lift;
#if UE_BUILD_DEVELOPMENT
    if(FParse::Param(FCommandLine::Get(),TEXT("WandTrace")) && B.Pose.Id==DivineRays && Now-B.Pose.Start<=.58)
        UE_LOG(LogTemp,Display,TEXT("WAND_TIP serial=%d elapsed=%.5f tipZ=%.2f gripZ=%.2f headZ=%.2f"),
            B.Pose.Serial,Now-B.Pose.Start,Tip.Z-B.Feet.Z,Body->GetSocketLocation(TEXT("focus_grip")).Z-B.Feet.Z,
            Body->GetSocketLocation(TEXT("head")).Z-B.Feet.Z);
#endif
    // White plasma inside a much softer indigo corona. Only the wand setting
    // retains a few flecks of brass. Keep the colder, green-blue frost distinct.
    const C Core(.79,.91,1), Blue(.135,.35,1.), Violet(.22,.105,1.);
    const bool Raising=Lift.Id==DivineRays;
    const double Age=Now-Lift.Start;
    if(Raising)
    {
        if(Stroke!=Lift.Serial) { Trail.Reset(); Stroke=Lift.Serial; }
        const double U=Sat(Age/.38);
        const double Shine=.17+.82*FMath::SmoothStep(.0,.93,U);
        if(!Quiet) for(int J=0;J<19;++J)
        {
            const double T=FMath::Frac(J*.618+Age*2.8);
            const V D=Dir(J*4.12+T*2.4);
            const V P=Tip+(D*48+Z*((J%7)*9-33))*(1.-T);
            Line(P,P+D*(3+T*5)+Z*1.5,2.55,(J%5?Blue:Honey)*(Shine*FMath::Sin(T*UE_PI)),.13);
        }
        const V Crystal=Tip+(Eye-Tip).GetSafeNormal()*4;
        Halo(Crystal,23+44*Shine,Core*(Shine*(Quiet?.36:.8)));
        Star(Crystal,69,Blue*(Shine*(Quiet?.08:.24)));
        if(!Quiet && Age>.09)
        {
            // Two short, unclosed whorls feeding charge into the actual socket.
            for(int I:{-1,1})
            {
                V Prev=Crystal;
                for(int J=1;J<=14;++J)
                {
                    const double K=J/14.;
                    const double A=Age*10-K*4.9+I*1.57;
                    const double R=K*(44+18*(1.-U));
                    const V Next=Crystal+Dir(A)*R+Z*(K*(-23+12*FMath::Sin(7*K+I*Age*11)));
                    Line(Prev,Next,2.8-1.1*K,(I>0?Blue:Core)*(.49*Shine*(1-K)),.9);
                    Prev=Next;
                }
            }
        }
        if(Age>.33 && (Trail.IsEmpty() || Now>Trail.Last().Time)) Trail.Add({Tip,Now});
    }
    else if(Stroke!=-1 && !B.Events.ContainsByPredicate([this](const FFeedback& E){return E.Serial==Stroke && E.Id==DivineRays;}))
    {
        Trail.Reset(); Stroke=-1;
    }
    if(!Raising && !Trail.IsEmpty() && Now-Trail.Last().Time<.07 &&
        B.Events.ContainsByPredicate([&](const FFeedback& E){return E.Serial==Stroke && E.Time==Now;}))
        Trail.Add({Tip,Now});
    Trail.RemoveAll([Now](const FSample& T){return Now-T.Time>.181;});
    for(int I=1;I<Trail.Num();++I)
    {
        const double U=Sat(1.-(Now-Trail[I-1].Time)/.181);
        const V A=Trail[I-1].P,D=Trail[I].P;
        if(V::DistSquared(A,D)>160*160) continue;
        Line(A,D,2.8+4*U,Core*(U*U*.69),1.1);
        if(!Quiet) Line(A,D,19*U,Blue*(.105*U));
    }
    int Index=0,Lit=0;
    for(const auto& E:B.Events)
    {
        if(E.Id!=DivineRays || E.Victim<0 || E.Damage<=0) continue;
        const double T=Now-E.Time;
        if(T>=.362 || T<0 || Index>=6) continue;
        const V Feet=E.To+Z*4;
        const int Seed=E.Serial*73+E.Victim*431;
        int Order=0,Count=0;
        double Nearby=0;
        for(const auto& Other:B.Events) if(Other.Id==DivineRays && Other.Serial==E.Serial && Other.Victim>=0)
        {
            const double Gap=(Other.To-E.To)|Right;
            Nearby+=1.-FMath::SmoothStep(9.,78.,V::Dist(Other.To,E.To));
            if(Gap<-.001 || (FMath::Abs(Gap)<=.001 && Other.Victim<E.Victim)) ++Order;
            ++Count;
        }
        const double Side=Order-.5*(Count-1);
        auto& Thread=Pool[Index++];
        // A single fast onset, then a rolling decay. The shared resolver has
        // already dispatched the hit. No extra contact, recoil or thunder.
        const double Flash=1.-FMath::SmoothStep(Quiet?.065:.097,Quiet?.24:.305,T);
        const double Ash=1.-FMath::SmoothStep(.052,.362,T);
        const double Wire=Flash*(1.-.27*FMath::SmoothStep(.025,.115,T));
        const double Fringe=Ash*(.84+.16*FMath::Sin(Seed+T*39.));
        const double Power=Quiet?.61:1.;
        // Six hits may share a boot print. Preserve all strands at altitude
        // while the additive surface glow and sparks share the available light.
        const double Contact=Power/FMath::Max(1.,Nearby);
        const double ShineAtFeet=1./FMath::Max(1.,Nearby);
        if(T==0) Thread.Spread=(Feet-E.From).GetSafeNormal2D()*76+Dir(Seed)*25+Right*(Side*95);
        const V Apex=Thread.Spread;
        const double HitZ=(Hunt->Projection || B.Preview || !Windbell::Sites().IsValidIndex(E.Victim))?95:
            FMath::Clamp(double(Windbell::Sites()[E.Victim].AimHeight())*1.30,60.,184.);
        const V Hit=Feet+Z*HitZ;
        if(T==0)
        {
            if(!Quiet && Thread.Beam.IsValid() && Thread.Ink.IsValid() &&
                (!Thread.Running || Thread.Birth!=E.Time || Thread.Victim!=E.Victim))
            {
                Thread.Birth=E.Time; Thread.Serial=E.Serial; Thread.Victim=E.Victim;
                Thread.Beam->SetWorldLocation(Hit);
                Thread.Beam->SetVisibility(true);
                Thread.Beam->Activate(true);
                Thread.Running=true;
            }
#if UE_BUILD_DEVELOPMENT
            if(FParse::Param(FCommandLine::Get(),TEXT("WandTrace")))
                UE_LOG(LogTemp,Display,TEXT("SUN_CONTACT t=%.5f serial=%d victim=%d slot=%d count=%d full=%d pos=%s"),Now,E.Serial,E.Victim,Index,Count,int(E.Charged),*E.To.ToString());
#endif
        }
        if(Thread.Running && Thread.Ink.IsValid())
        {
            Thread.Ink->SetVectorParameterValue(TEXT("Shape"),C(Apex.X*.31,Apex.Y*.31,Seed%53+T*12));
            Thread.Ink->SetScalarParameterValue(TEXT("Fade"),.43*Flash);
        }
#if UE_BUILD_DEVELOPMENT
        if(T>0 && T<.052 && Thread.Running && Thread.Beam.IsValid() && FParse::Param(FCommandLine::Get(),TEXT("WandTrace")))
        {
            int32 Active=0,Total=0,Particles=0;
            Thread.Beam->GatherDebugHudStats(Active,Total,Particles);
            UE_LOG(LogTemp,Display,TEXT("SUN_THREAD victim=%d t=%.4f particles=%d"),E.Victim,T,Particles);
        }
#endif
        if(Flash>0)
        {
            // The lower path is pinned to the foot and body. A larger crown separates
            // coincident targets without displacing the actual impact.
            V Last=Feet;
            const int Steps=Quiet?26:56;
            V Perp=Right;
            double PriorWidth=3.65;
            FRandomStream Rand(Seed);
            for(int J=1;J<=Steps;++J)
            {
                const double U=double(J)/Steps;
                const double H=U*840;
                const double Rise=Sat((H-HitZ)/(840-HitZ));
                const double Cover=FMath::Lerp(ShineAtFeet,1.,FMath::SmoothStep(.01,.23,Rise));
                const V Noise=Dir(Seed+U*23+T*16)*8+Dir(Seed+U*68-T*19)*4+Dir(Rand.FRand()*6.28+T*17)*6;
                const V P=Feet+Z*H+Apex*Rise+Noise*(.25+.75*Sat(Rise*7))*Sat(H/60)*Sat((1-U)*8);
                const double R=(3.7-1.52*U)*(.57+.43*Flash);
                // Keep both sides of the ribbon continuous at every bend.
                const V Cross=((P-Last)^(Eye-Last)).GetSafeNormal();
                if(J==1) Perp=Cross;
                const V A=Perp*PriorWidth,D=Cross*R;
                Strip(Last-A,Last+A,P+D,P-D,Core*(.83*Wire*Power*Cover),false);
                if(!Quiet)
                {
                    Strip(Last-A*4.3,Last+A*4.3,P+D*4.3,P-D*4.3,Blue*(.12*Fringe*Cover),false);
                    Strip(Last-A*10,Last+A*10,P+D*10,P-D*10,Violet*(.021*Flash*Cover),false);
                }
                Perp=Cross; PriorWidth=R;
                if(!Quiet && (J==13 || J==20 || J==28))
                {
                    const double Fork=1-FMath::SmoothStep(.067,.152+.0037*J,T);
                    V Q=P;
                    const V Drift=Dir(Seed*.64+J*4)*12-Z*11;
                    for(int K=0;K<11 && Fork>0;++K)
                    {
                        const V Next=Q+Drift+Dir(K*3.75+J+T*32)*11;
                        Line(Q,Next,3.35-.22*K,(K<4?Core:Blue)*(Fork*(.61-K*.046)),.72);
                        Q=Next;
                    }
                }
                Last=P;
            }
            Halo(Hit,68,Core*(Wire*Contact*.61));
            Star(Hit+Z*8,87,Blue*(Fringe*Contact*.156));
            Star(Hit,13,Core*(Wire*Contact*.7));
        }
        const double Edge=Ash*(.76+.24*Ash)*ShineAtFeet;
        const bool Brook=!B.Preview && FMath::Abs(Feet.X-Windbell::Brook(Feet.Y))<800 && Feet.Z< -70;
        const bool Turf=!B.Preview && !Brook && !Windbell::OnTrack(Feet);
        const C Tint=Brook?C(.29,.72,1):Turf?C(.29,.49,1):C(.4,.38,1);
        Star(Feet+Z*8,108,Tint*(.33*Edge*Power),.55);
        if(!Quiet)
        {
            // The current runs along the receiving surface as the sky cools.
            // Fixed paths with moving tips give each contact one outward motion.
            for(int J=0;J<4;++J)
            {
                V End=Feet+Z*3;
                const V Out=Dir(Seed+J*1.571);
                const V Sideways=Out^Z;
                const double Reach=FMath::SmoothStep(.0,.135+.019*J,T);
                for(int K=1;K<=8;++K)
                {
                    const double U=K*.125;
                    const double Bend=FMath::Sin(Seed*.7+J*2.4+K*7.92)*12.;
                    const V Next=Ground(Feet+(Out*(U*(76+5*J))+Sideways*Bend)*Reach,8.);
                    if(Reach>.001) Line(End,Next,3.1-1.7*U,(J%2?Blue:Core)*(.52*Edge*(1.-.35*U)),.84);
                    End=Next;
                }
                Star(End,11.,Blue*(Edge*Reach*.46));
            }
        }
        const int Sparks=FMath::CeilToInt((Quiet?7.:42.)*ShineAtFeet);
        for(int J=0;J<Sparks;++J)
        {
            const double Dur=.16+.195*FMath::Frac(.38*J+.01*Seed);
            if(T>=Dur) continue;
            const double K=T/Dur;
            const V D=Dir(Seed+J*2.4);
            const double Height=J%3==0?49:22;
            const V A=Feet+D*(17+FMath::Frac(J*.436)*30+K*(Turf?46:58))+Z*(5+Height*4*K*(1-K));
            Line(A,A+(D*13+Z*(15-23*K))*(1-K),3.4,Tint*((1-K)*.95),.18);
            if(!Quiet && J<22)
            {
                const V Fleck=A+Z*(HitZ-19+16*FMath::Cos(J*1.4));
                Line(Fleck,Fleck+D*(5+K*4)+Z*(4-K*6),2.6,Core*(.83*(1-K)),.29);
            }
        }
        for(int J=0;J<30;++J)
        {
            if(J%5==0) continue;
            const double L=Seed+J*(UE_TWO_PI/30.);
            const double R=29+34*FMath::SmoothStep(.0,.27,T);
            const V Offset=E.Charged?Right*((J<15?1:-1)*22*Sat(1-T/.11)):V::ZeroVector;
            Line(Feet+Offset+Dir(L)*R,Feet+Offset+Dir(L+.21)*R,2.65,Tint*(Edge*.39));
        }
        if(!Quiet && Lit<2 && Ash>0)
        {
            auto* Lamp=Lamps[Lit++].Get();
            if(Lamp) { Lamp->SetWorldLocation(Feet+Z*53); Lamp->SetIntensity(83000*(.74*Flash+.26*Ash)*FMath::Max(.5,ShineAtFeet)); }
        }
    }
    DrawTempest(Tip,Lit);
    while(Lit<2) if(auto* Lamp=Lamps[Lit++].Get()) Lamp->SetIntensity(0);
    for(auto& Thread:Pool)
        if(Thread.Running && (Quiet || Now<Thread.Birth || Now-Thread.Birth>.306 || !Index))
        {
            if(auto* Beam=Thread.Beam.Get()) { Beam->SetVisibility(false); Beam->DeactivateImmediate(); }
            Thread.Running=false;
        }
}

namespace
{
const C Ice(.17,.66,1),Glass(.59,.91,1),Jade(.16,1,.55),Bronze(1,.31,.064);
}
V UBellSilk::Ground(V P,double Lift) const
{
    if(!Hunt->Caster().Preview) P.Z=Windbell::Height(P.X,P.Y);
    return P+Z*Lift;
}
void UBellSilk::FloorRing(V Centre,double R,C Ink,double W,int Teeth,double Turn)
{
    if(R<2) return;
    const int N=Quiet?32:56;
    V A=Ground(Centre+Dir(Turn)*R);
    for(int J=1;J<=N;++J)
    {
        const V B=Ground(Centre+Dir(Turn+J*(UE_TWO_PI/N))*R);
        if(!Teeth || J%Teeth) Line(A,B,W,Ink);
        A=B;
    }
}
void UBellSilk::Splinters(V P,double Radius,double T,C Ink,bool Inward)
{
    if(T<0 || T>=1) return;
    for(int J=0;J<(Quiet?5:15);++J)
    {
        const V D=Dir(J*2.4);
        const double F=1-T,Travel=Inward?F:T;
        const V A=Ground(P+D*(9+Radius*Travel*(.56+.44*FMath::Sin(3.4*J))))+Z*(4+T*F*(113+J*8));
        Line(A,A+D*(Inward?-14:14)+Z*(17-32*T),4.3,Ink*(F*.64),.11);
    }
}
void UBellSilk::Chime(V P,double R,C Ink,double Phase)
{
    // Profile of the skirt, shoulder, head, handle and swinging clapper.
    const int N=Quiet?12:24;
    const V Lip=P+Z*(.16*R);
    for(int I=0;I<N;++I)
    {
        const V D=Dir(I*UE_TWO_PI/N),E=Dir((I+1)*UE_TWO_PI/N);
        const auto BellWall=[&](V Centre,double Radius,V Top,double Neck,C Tint)
        {
            Strip(Centre+D*Radius,Centre+E*Radius,Top+E*Neck,Top+D*Neck,Tint,false);
        };
        if(!Quiet)
        {
            // Open shell. The lightest panels face the rim and the crown.
            const double Facet=.026+.013*FMath::Cos(I*UE_TWO_PI*3/N+Phase);
            BellWall(P,R,Lip,.82*R,Ink*.076);
            BellWall(Lip,.82*R,P+Z*(R*.48),R*.61,Ink*Facet);
            BellWall(P+Z*(R*.48),R*.61,P+Z*R,.55*R,Ink*Facet);
            BellWall(P+Z*R,.55*R,P+Z*(R*1.26),.41*R,Ink*.052);
            BellWall(P+Z*(R*1.26),.41*R,P+Z*(R*1.37),.17*R,Ink*.044);
        }
        Line(P+D*R,P+E*R,4.3,Ink);
        Line(Lip+D*.82*R,Lip+E*.82*R,3,Ink*.68);
        Line(P+D*.55*R+Z*R,P+E*.55*R+Z*R,2.8,Ink*.53);
        if(I%(N/6)==0)
        {
            const V A=Lip+D*.81*R,B=P+D*.55*R+Z*R;
            Line(P+D*R,A,4,Ink*.68);
            Line(A,B,5,Ink*.67,.55);
            Line(B,P+Z*(1.26*R)+D*.41*R,3,Ink*.8);
            Line(P+Z*(1.26*R)+D*.41*R,P+Z*(1.37*R)+D*.17*R,3,Ink*.8);
        }
    }
    const V Clapper=P+Right*(R*.28*FMath::Sin(Phase));
    Line(P+Z*(R*.51),Clapper,3,Ink);
    Star(Clapper,FMath::Max(10.,R*.24),Ink);
    for(int I=0;I<12;++I)
    {
        const auto Loop=[&](double T){return P+Z*(R*1.48)+(Right*FMath::Cos(T)+Up*FMath::Sin(T))*(R*.14);};
        Line(Loop(I*UE_PI/6),Loop((I+1)*UE_PI/6),3.1,Ink*.81);
    }
}

void UBellSilk::Signs(V Tip)
{
    using namespace SunBell;
    const auto& B=Hunt->Caster();
    const double Time=B.Time;
    const V Feet=B.Feet;
    const V Chest=Feet+Z*113;
    const double Detail=Quiet?.56:1.;
    const V Palm=CastChecked<UMageMesh>(CastChecked<ATraveler>(GetOwner())->GetMesh())->GetSocketLocation(TEXT("hand_l"));
    auto Leaf=[&](V P,V Aim,double Length,C Ink)
    {
        const V S=(Aim^(Eye-P)).GetSafeNormal()*Length*.28;
        const V K=P+Aim*Length*.4;
        Line(P,K+S,3.2,Ink); Line(P,K-S,3.2,Ink);
        Line(K+S,P+Aim*Length,3.2,Ink,.1); Line(K-S,P+Aim*Length,3.2,Ink,.1);
        Line(P,P+Aim*Length,6.,Ink*.28,.06);
    };
    auto Return=[&](V A,V D,double T,C Ink)
    {
        if(T<0 || T>=1) return;
        const auto Curve=[&](double U){return FMath::Lerp(A,D,U)+Z*FMath::Sin(UE_PI*U)*51+Right*(27*FMath::Sin(U*UE_PI*2));};
        const V P=Curve(T);
        for(int J=0;J<4;++J)
        {
            const double U=Sat(T-J*.044);
            Line(Curve(U),Curve(Sat(U-.044)),4.,Ink*((4-J)*.078),.7);
        }
        Halo(P,21,Ink*Detail);
    };
    const bool Moving=Time<B.StepEnd;
    if(Moving && (Footwork.IsEmpty() || Time>Footwork.Last().Time))
    {
        const V P=CastChecked<ATraveler>(GetOwner())->GetActorLocation()-Z*75;
        if(Footwork.IsEmpty() || Time-FootTime>.16)
        {
            Footwork.Reset(); Footwork.Add({B.StepFrom-Z*75,Time});
        }
        Footwork.Add({P,Time}); FootTime=Time;
    }
    if(!Moving && Time-FootTime>=0 && Time-FootTime<.08 && !Footwork.IsEmpty() && !Footwork.Last().P.Equals(Feet+Z*19,1.))
        Footwork.Add({Feet+Z*19,Time});
    Footwork.RemoveAll([Time](const FSample& F){return F.Time>Time || Time-F.Time>.37;});
    for(int I=1;I<Footwork.Num();++I)
    {
        auto Curve=[&](int K)
        {
            const auto& A=Footwork[K];
            const double F=Sat(1.-(B.StepEnd-A.Time)/.32);
            return A.P+(Right*18+Z*39)*FMath::Sin(UE_PI*F);
        };
        const double U=Sat(1-(Time-Footwork[I-1].Time)/.37);
        Line(Curve(I-1),Curve(I),4*U+1,Honey*(.42*U));
        if(!Quiet) Line(Curve(I-1)+Z*14,Curve(I)+Z*14,2,Jade*(.22*U));
    }
    if(B.Lift.Id!=None && B.Lift.Id!=DivineRays)
    {
        const int Id=B.Lift.Id;
        const double U=Sat((Time-B.Lift.Start)/(B.Lift.Due-B.Lift.Start));
        const bool Cold=Id==Frostwake || Id==WinterCourt || Id==WhiteSquall || Id==LongWinter;
        const C Tint=Cold?Glass:Id==PilgrimsGrace?Jade:Id==HighTempest?C(.43,.54,1):Honey;
        Halo(Tip,13+22*U,Tint*(U*.79));
        if(Id==Sunlance)
        {
            const V D=(B.Lift.Point-Feet).GetSafeNormal2D();
            Line(Tip-D*9,Tip+D*(32+66*U),5,Tint*(.33*U),.07);
        }
        if(Id==PilgrimsGrace) Return(Palm,Chest,U,Jade);
    }
    if(B.Grace>0) for(int I=0;I<B.Grace;++I)
    {
        const double A=I*.98+.13*FMath::Cos(Time*3);
        const V D=Right*(-FMath::Cos(A))+Up*FMath::Sin(A);
        Leaf(Chest-Right*18+D*18,D,21,Jade*(.47*Sat((B.GraceEnd-Time)*3)));
    }
    for(const auto& Spell:B.Pending)
    {
        if(Spell.Id==Bellbolt)
        {
            if(Spell.Serial!=Basic) { Origin=Tip; Basic=Spell.Serial; }
            const double U=Sat(1-(Spell.Due-Time)/.23);
            for(const auto& A:B.Contacts) if(Spell.Target==A.Id && A.Visible && A.HP>0)
            {
                const V To=A.Feet+Z*91;
                const auto Curve=[&](double K){return FMath::Lerp(Origin,To,K)+
                    (Right*((Spell.Serial%3-1)*17)+Z*14)*FMath::Sin(UE_PI*K);};
                const V P=Curve(U);
                const V D=(To-Origin).GetSafeNormal();
                Line(Curve(Sat(U-.16)),P,5,Honey*.61,1.38);
                Line(P,P+D*22,7,Ivory*.88,.03);
                Star(P,19,Honey*.48);
            }
        }
        if(Spell.Id==Bellfall)
        {
            const double L=Sat((Spell.Due-Time)/.45);
            FloorRing(Spell.Point,325,Bronze*.28,3,6);
            if(!Spell.Pulse) Chime(Ground(Spell.Point,14+163*FMath::Sqrt(L)),96+8*L,Bronze*.48,L*7.);
        }
    }
    for(const auto& E:B.Events)
    {
        const double T=Time-E.Time,F=Sat(1-T/.39);
        const V P=Ground(E.To),Hit=P+Z*98;
        if(E.Id==Bellbolt)
        {
            Star(Hit,31,Honey*F);
            Line(Hit-Right*11,Hit+Right*23+Up*17,3,Ivory*F,.13);
        }
        if(E.Id==Sunlance)
        {
            const double Hot=Sat(1-T/.22);
            if(E.Order==0)
            {
                const V D=(E.Aim-E.From).GetSafeNormal2D();
                const V End=E.From+D*800+Z*102;
                Line(Tip,End,7,Honey*(Hot*.55),.2);
                Line(End-D*116,End,11,Ivory*Hot,.08);
            }
            const double Peak=E.Charged && !E.Order?1.:.5;
            Halo(Hit,57*Peak+18,Ivory*(Peak*Hot));
            for(int I:{-1,1}) Line(Hit,Hit+(Right*I+Up)*35*Peak,4,Honey*F,.15);
        }
        if(E.Id==PilgrimsGrace)
        {
            if(E.Damage<0) Return(E.From+Z*79,Chest,T/.41,Jade);
            if(E.HealedAlly && B.Ally>0) Return(Palm,Chest-Right*86,T/.43,Jade);
        }
        if(E.Id==Frostwake && !E.Order)
        {
            const V Aim=(E.Aim-E.From).GetSafeNormal2D();
            const double U=Sat(T/.42),R=61+437*(1-FMath::Square(1-U));
            const int N=Quiet?7:14;
            for(int I=-N;I<=N;++I)
            {
                const V D=Aim.RotateAngleAxis(I*40./N,Z);
                const double Split=FMath::Sin(I*9.18+E.Serial);
                const V Rim=Ground(E.From+D*(R-13*Split));
                Line(Ground(E.From+D*FMath::Max(21.,R-107)),Rim,5,Ice*(.31*F));
                Line(Rim,Rim+D*(37+16*Split)+Z*(24+21*FMath::Cos(I*1.5)),7,Glass*(F*.59),.08);
                if(!Quiet && U>.33 && I%2)
                {
                    const V Chip=Rim+D*(51*U)+Z*(161*U*(1-U)+12*Split);
                    Line(Chip,Chip+D*10+Z*9,4.,Glass*F,.2);
                }
                if(I<N) Line(Rim,Ground(E.From+D.RotateAngleAxis(40./N,Z)*R),3,Ice*(F*.53));
            }
        }
        if(E.Id==Bellfall && E.Order==0)
        {
            const double U=Sat(T/.42);
            FloorRing(E.From,(E.Pulse?185:325)*FMath::Sqrt(U),Honey*(F*(E.Pulse?.23:.62)),5);
            if(!E.Pulse) Splinters(E.From,150,U,Bronze);
            if(!Quiet && !E.Pulse) for(int J=0;J<12;++J)
                Star(Ground(E.From+Dir(J*.524)*(69+U*158),15+U*20),50+U*52,Bronze*(.054*F),.46);
        }
        if(E.Id==Bellfall && E.Victim>=0) Halo(Hit,37,Honey*(.55*F));
    }
    for(const auto& A:B.Contacts)
    {
        const auto* State=B.Status.Find(A.Id);
        if(!State || A.HP<=0 || !A.Visible) continue;
        const V P=Ground(A.Feet);
        if(State->Chill>Time)
        {
            const bool Clasp=State->Root>Time;
            for(int J=0;J<6;++J)
            {
                const V D=Dir(J*UE_PI/3.);
                const V Base=P+D*29;
                Line(Base,Base+D*7+Z*(Clasp?49:18+5*(J%2)),Clasp?9:5,Ice*(Clasp?.53:.26),.07);
                if(Clasp) Line(Base+Z*17,P+Dir((J+1)*UE_PI/3.)*29+Z*17,4,Glass*.59);
            }
        }
    }
}

// Delayed spells read the resolver's pending pulses. Contact accents below
// are attached to recorded outcomes, including resisted control and over-heal.
void UBellSilk::Resonance(V Tip)
{
    using namespace SunBell;
    const auto& B=Hunt->Caster();
    const double Time=B.Time;
    const V Feet=B.Feet;
    const V Chest=Feet+Z*117;
    const double Power=Quiet?.56:1.;
    const int Pieces=Quiet?8:16;
    auto Band=[&](V P,double R,double Tilt,double Phase,C Tint,double Width)
    {
        V Side=Up*FMath::Cos(Tilt)+Right*FMath::Sin(Tilt);
        const V Axis=Right*FMath::Cos(Tilt)-Up*FMath::Sin(Tilt);
        auto Point=[&](double A){return P+(Axis*FMath::Cos(A)+Side*FMath::Sin(A)*.66)*R;};
        for(int J=0;J<Pieces;++J)
            if(J%4 || Quiet) Line(Point(Phase+UE_TWO_PI*J/Pieces),Point(Phase+UE_TWO_PI*(J+1)/Pieces),Width,Tint);
    };
    auto Curl=[&](V A,V D,double T,C Ink,double Side)
    {
        if(T<0 || T>=1) return;
        auto At=[&](double F){return FMath::Lerp(A,D,F)+(Right*Side+Z*41)*FMath::Sin(UE_PI*F);};
        for(int J=0;J<5;++J) Line(At(Sat(T-J*.043)),At(Sat(T-(J+1)*.043)),4.-.47*J,Ink*(.36-J*.07));
        Halo(At(T),24,Ink*Power);
    };
    if(B.Preview || Hunt->Projection)
    {
        for(const auto& A:B.Contacts) if(A.Visible && A.HP>0)
        {
            const V Q=Ground(A.Feet);
            FloorRing(A.Feet,39,Jade*.17,2.4,6);
            Line(Q,Q+Z*82,4,C(.22,.68,.52)*.4);
            Band(Q+Z*87,17,0,0,Jade*.38,3);
            for(int I:{-1,1}) Line(Q+Z*12,Q+Right*(I*24)+Z*60,2.4,Honey*.32);
        }
    }
    if(B.Level>=100)
    {
        const C Tone=B.Profile.Path==0?Honey:B.Profile.Path==1?Jade:Glass;
        for(int I=0;I<=B.Profile.Path;++I)
            Line(Tip-Z*(6+4*I)-Right*6,Tip-Z*(9+4*I)+Right*6,1.7,Tone*.37);
    }
    if(B.WayUntil>Time && B.Level>=40 && B.WayReady<=Time)
    {
        const double A=.3*Sat((B.WayUntil-Time)*3);
        const V Heel=Feet+Z*14;
        for(int J=0;J<9;++J)
        {
            const double X=Time*3-J*.22;
            Line(Heel+Dir(X)*34,Heel+Dir(X-.22)*34-Z,3,Honey*(A*(1-.09*J)));
        }
    }
    if(B.RelayUses && B.RelayDen==B.Den)
    {
        const V P=B.RelayPoint+Z*(96+(Quiet?0:6*FMath::Sin(Time*3)));
        Chime(P,35,Bronze*.46,Time*2);
        for(int J=0;J<B.RelayUses;++J) Star(P+Right*(J?13:-13)+Z*19,10,Ivory*.92);
        FloorRing(B.RelayPoint,40,Honey*.18,2.2,6,Time);
    }
    for(const auto& A:B.Contacts)
    {
        if(A.HP<=0 || !A.Visible) continue;
        if(A.Id==B.Mark && B.MarkUses)
        {
            double H=143;
            if(!B.Preview && !Hunt->Projection && Windbell::Sites().IsValidIndex(A.Id))
                H=Windbell::Sites()[A.Id].Species().Size+9;
            const V P=A.Feet+Z*H;
            const double Glow=.75*Sat((B.MarkEnd-Time)*3);
            for(int I=0;I<B.MarkUses;++I)
            {
                const V D=Up.RotateAngleAxis((I-1)*54,(Eye-P).GetSafeNormal());
                Line(P+D*5,P+D*27,7,Honey*Glow,.08);
                Star(P+D*20,5,Ivory*Glow);
            }
        }
    }
    for(const auto& Cast:B.Pending)
    {
        if(Cast.Id==NoondayRay)
        {
            const V D=(Cast.Point-Cast.From).GetSafeNormal2D();
            const V End=Cast.From+D*800+Z*94;
            const double T=Sat(1.-(Cast.Due-Time)/.3);
            Line(Tip,End,8,Honey*(.41*Power),.42);
            Line(Tip,End,21,Honey*(.06*Power),.68);
            const V P=FMath::Lerp(Tip,End,T);
            Band(P,17+T*10,D.Rotation().Yaw*.01745,T*3,Honey*.52,2.8);
            Star(P,16,Ivory*.64);
        }
        if(Cast.Id==LastLight)
            for(const auto& A:B.Contacts) if(A.Id==Cast.Target && A.HP>0 && A.Visible)
            {
                const double K=Sat((Cast.Due-Time)/.4);
                FloorRing(A.Feet,28+88*K,Honey*.4,3);
                for(int I=0;I<6;++I)
                {
                    const V Low=A.Feet+Z*14+Dir(I*UE_PI/3.)*(31+88*K);
                    Line(Low,Low+Z*(94+180*K),3,Honey*.3,.06);
                }
            }
    }
    for(const auto& Zone:B.Zones)
    {
        const double Left=Zone.End-Time;
        const double Age=(Zone.Id==WhiteSquall?3.:Zone.Id==DawnOrbit?1.65:Zone.Id==LongWinter?2.:4.)-Left;
        const double Phase=FMath::Frac(FMath::Max(0.,Age));
        const V P=Zone.Point;
        if(Zone.Id==WhiteSquall)
        {
            const V D=(P-Zone.From).GetSafeNormal2D(),Side=Z^D;
            for(int I:{-1,1})
                for(int J=0;J<20;++J)
                {
                    const V F=Zone.From+D*(J*40)+Side*(I*125);
                    Line(Ground(F),Ground(F+D*28),3,Ice*(.21*Sat(Left*2)));
                }
            const bool Return=Zone.Full && Age>=.9;
            const double T=Sat((Age-(Return?.9:0.))/.67);
            if(T<1) for(int J=0;J<Pieces*2;++J)
            {
                const V F=Zone.From+D*(800*(Return?1-T:T))+Side*(FMath::Sin(J*3.98)*116);
                const V Q=Ground(F,20+FMath::Sin(T*9+J*2.7)*18+J%4*14);
                Line(Q,Q+D*(Return?69:-69)+Z*14,4,Glass*(.47*Power),.1);
            }
        }
        if(Zone.Id==DawnOrbit)
        {
            const double T=FMath::Frac(FMath::Max(Age,0.)/.8);
            FloorRing(Feet,58+T*228,Honey*(.43*(1-T)),3.6,5,Age);
            for(int I=0;I<3;++I)
            {
                const V Q=Feet+Dir(Time*4+I*UE_TWO_PI/3)*104+Z*(39+21*I);
                Band(Q,28,.3*I,Age*3,Ivory*.35,3);
                Star(Q,13,Honey*.62);
            }
        }
        if(Zone.Id==WinterCourt)
        {
            FloorRing(P,300,Ice*.29,4,0);
            FloorRing(P,287,Glass*.24,2.7,4,Age*.07);
            FloorRing(P,36+264*Phase,Glass*(.44*(1-Phase)),4);
            for(int J=0;J<Pieces;++J)
            {
                const V D=Dir(J*UE_TWO_PI/Pieces);
                const V Q=Ground(P+D*297);
                Line(Q,Q+Z*(17+34*(1-Phase))-D*9,6,Ice*.35,.12);
            }
        }
        if(Zone.Id==LongWinter)
        {
            // A tessellated, low translucent surface. Shared jittered corners
            // keep the frost continuous over the banks and uneven field.
            const double Grow=FMath::SmoothStep(0.,.24,Age);
            const double Size=350*(.24+.76*Grow);
            FloorRing(P,Size,Glass*.48,4);
            const int Count=Pieces*2;
            auto Corner=[&](int J,int K)
            {
                J%=Count;
                const double R=Size*(K*.2+(K>0 && K<5?.049*FMath::Sin(J*13.1+K*1.3):0));
                return Ground(P+Dir(J*UE_TWO_PI/Count+.032*FMath::Cos(K*3.2+J*4.6))*R);
            };
            for(int J=0;J<Count;++J)
            {
                for(int K=0;K<5;++K)
                {
                    const V A=Corner(J,K),D=Corner(J,K+1),H=Corner(J+1,K+1);
                    const double Shade=.083+.032*FMath::Sin(J*26.7+K*3.31);
                    Strip(A,Corner(J+1,K),H,D,Ice*(Shade*(.66+Grow*.34)),false);
                    for(int I=1;I<=4;++I) UV[UV.Num()-I]=FVector2D(.29,0);
                    if((J+2*K)%5==0) Line(A,H,2.8,Glass*.38,.22);
                    if(!Quiet && J%4==0 && K==4)
                    {
                        Line(D,A,2.5,Glass*.23);
                        Line(A,A+(H-D)*.46-(D-A)*.75,2,Glass*.3,.1);
                    }
                }
                if(!(J%2)) Line(Corner(J,5),Corner(J,5)+Z*(32+J%7*5+64*Sat(.6-Left)),10,Glass*.4,.06);
            }
        }
    }
    for(const auto& E:B.Events)
    {
        const double T=Time-E.Time,F=Sat(1-T/.41);
        const V P=Ground(E.To),Hit=P+Z*102;
        if(E.Spirit) Curl(Hit,Tip,T/.43,Ice,-42);
        if(E.Way) Curl(Feet+Z*16,Tip,T/.38,Honey,44);
        if(E.SelfSpark) Curl(Tip,Chest,T/.46,Jade,42);
        if(E.AllySpark && B.Ally>0) Curl(Tip,Chest-Right*86,T/.46,Jade,-42);
        if(E.Dawn) Curl(Hit,Tip,T/.36,Jade,36);
        if(E.Thunder) Band(Hit,32+T*74,0,T,Honey*(.32*F),2.6);
        if(E.Winter) Band(P+Z*20,38,.12,T,Glass*(.54*F),2.5);
        if(E.Relay)
        {
            const V OriginBell=B.RelayPoint+Z*104;
            V A=OriginBell;
            for(int J=1;J<=9;++J)
            {
                const V D=FMath::Lerp(OriginBell,Hit,J/9.)+Up*(J==9?0:FMath::Sin(J*4.)*14);
                Line(A,D,3,Honey*F); A=D;
            }
            Band(OriginBell,18+T*157,0,T,Ivory*(F*.43),2);
        }
        if(E.Id==Hush && E.Victim>=0)
        {
            const V Centre=P+Z*139;
            for(int Side:{-1,1})
            {
                const V A=Centre+Right*(Side*(11+39*Sat(1-T/.13)));
                for(int J=-4;J<4;++J)
                {
                    auto At=[&](double K){return A+Right*(Side*18*FMath::Cos(K*.32))+Up*K*8;};
                    Line(At(J),At(J+1),4,Jade*F);
                }
            }
            if(T>.08) for(int J=0;J<8;++J)
            {
                const V D=Dir(J*.785)+Z*FMath::Sin(J*4.);
                Line(Centre+D*(11+T*116),Centre+D*(22+T*116),3,Glass*F,.2);
            }
        }
        if(E.Id==Sunbrand) Halo(Hit,36,Honey*F);
        if(E.Id==NoondayRay)
        {
            Star(Hit,E.Pulse==4?41:22,Ivory*F);
            if(!E.Order && E.Pulse==4 && T<.16)
            {
                const V End=E.From+(E.Aim-E.From).GetSafeNormal2D()*800+Z*94;
                Band(FMath::Lerp(Tip,End,T/.16),22,.12,T*12,Glass*(.5*(1-T/.16)),3);
            }
        }
        if(E.Id==WinterCourt || E.Id==WhiteSquall) Star(P+Z*26,39,Glass*(.45*F));
        if(!E.Moved.IsNearlyZero()) Splinters(P,66,T/.35,E.Id==DawnOrbit?Honey:Ice,E.Id==WinterCourt);
        if(E.Id==DawnOrbit)
        {
            if(E.Order==0) FloorRing(Feet,16+284*Sat(T/.35),Honey*F,(E.Charged && E.Pulse==2)?8:3);
            Star(Hit,27,Honey*F);
        }
        if(E.Id==LastLight)
        {
            Line(P,P+Z*900,14,Ivory*(Power*Sat(1-T/.25)),.23);
            Halo(Hit,89,Honey*(Power*F));
            if(E.LowLife) for(int I:{-1,1}) Band(Hit+Right*(I*T*89),41,.34*I,T,Ivory*(.68*F),4);
        }
        if(E.Id==LongWinter && E.Pulse)
        {
            if(!E.Order) for(int J=0;J<Pieces;++J) Splinters(E.Aim+Dir(J*2.4)*224,87,T/.53,Ice);
            Splinters(P,74,T/.37,Glass);
        }
        if(E.Shattered)
        {
            Splinters(E.To,91,T/.37,Glass);
            if(!Quiet) Band(P+Z*19,31+86*T,.17,T*3,Glass*(.72*F),3);
        }
        // If the final enemy fell on placement the resolver has already
        // retired its zone. Let the original pulse finish dissipating.
        if(E.Order==0 && !E.Pulse && F>0 && (E.Id==LongWinter || E.Id==WinterCourt || E.Id==DawnOrbit)
            && !B.Zones.ContainsByPredicate([&](const FState::FZone& Area){return Area.Id==E.Id;}))
        {
            if(E.Id==DawnOrbit) FloorRing(Feet,275-71*F,Honey*(.35*F),5,5);
            else FloorRing(E.Aim,Info(E.Id).Width*(1-F*.2),Ice*(.37*F),6);
        }
    }
}
