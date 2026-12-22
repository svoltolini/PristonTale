#include "Windbell.h"
#include "PristonPerf.h"
#include "DenLayout.h"
#include "Facets.h"
#include "PristonEffects.h"
#include "Mage.h"
#include "PlayerClasses.h"
#include "TownFigure.h"
#include "Materials/MaterialInstanceDynamic.h"

void UWindbellHunt::PrepareMagic(AActor& Owner,UMaterialInterface* Paint)
{
    auto* Mesh=NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
    Mesh->SetupAttachment(Owner.GetRootComponent());
    Mesh->SetAbsolute(true,true,true);
    Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Mesh->SetCanEverAffectNavigation(false);
    Mesh->SetCastShadow(false);
    auto* Glow=UMaterialInstanceDynamic::Create(Paint,Mesh);
    Glow->SetVectorParameterValue(TEXT("Radiance"),FLinearColor(98200,104000,123000));
    Mesh->SetMaterial(0,Glow);
    Mesh->RegisterComponent();
    Magic=Mesh;
    ImpactAge=BasicAge=1;
    Releases=0;
    BasicTarget=INDEX_NONE;
    BasicVisible=BasicConfirmed=Released=false;
    CueFloor=CueSerial;
    Casts=Hits=Bites=StarCasts=StarImpacts=Launches=0;
    LastCaster=LastAttacker=0;
    Stars.Reset();
    StarAge=2;
    for(auto& Animal:Animals) Animal.Contact=0;
}

namespace
{
using namespace MarketArt;

#include "ThreatArt.inl"

// An eight-point compass rose, spun out of the Mage's orrery. Each trail follows
// its own curved route and shares the same landing time as the damage calculation.
void DrawStarfall(FFacets& M,const UWindbellHunt& Hunt,const ATraveler& Player,const UMageMesh& Mage)
{
    if(Hunt.Stars.IsEmpty() || Hunt.StarAge>Hunt.StarTime+.57f) return;
    const C Gold=Dye(0xffa62d), Blue=Dye(0x155bdb), Teal=Dye(0x23c7fb), Ice=Dye(0xc4faff);
    const V Up=V::UpVector;
    const V Here=Player.GetActorLocation(),Hand=Mage.FocusWorld();
    const V Floor(Here.X,Here.Y,Windbell::Height(Here.X,Here.Y)+5);
    const double Age=Hunt.StarAge, Wind=FMath::Min(1.,Age/.34);
    const double After=FMath::Max(0.,Age-Hunt.StarTime);
    const double Fade=1-FMath::SmoothStep(.04,.56,After);
    const bool Quiet=PristonEffects::Reduced(Player.GetWorld());
    const int N=Hunt.Stars.Num();
    const float Energy=(Quiet?.63f:1.f)/FMath::Sqrt(1.f+.24f*(N-1));
    const V Crown=Floor+Up*(N>2?175.:194.);
    auto Radial=[](double Angle){ return V(FMath::Cos(Angle),FMath::Sin(Angle),0); };
    auto Arc=[&](V P,double Radius,double A,double Span,C Color,double Width,int Steps)
    {
        V Last=P+Radial(A)*Radius;
        for(int J=1;J<=Steps;++J)
        {
            const V Next=P+Radial(A+J*Span/Steps)*Radius;
            M.Beam(Last,Next,Width,Color);
            Last=Next;
        }
    };
    const double Radius=39+Wind*39+After*(Quiet?74:133);
    for(int J=0;J<8;++J)
    {
        const double A=J*UE_DOUBLE_PI/4+Age*1.32;
        const V Tip=Floor+Radial(A)*Radius*(J%2?.82:1.12);
        for(int Side:{-1,1})
            M.Beam(Tip,Floor+Radial(A+Side*.37)*(.61*Radius),1.4*Fade,J%2?Teal:Gold);
        Arc(Floor,Radius*.95,A+.047,.69,Blue,2.65*Fade,5);
        Arc(Floor,Radius*1.2,A+.065,.655,Gold,1.05*Fade,6);
    }
    if(Age<.37)
    {
        const V Source=FMath::Lerp(Hand,Crown,FMath::SmoothStep(0.,.34,Age));
        M.Gem(Source,V(6+5*Wind),Ice,8);
        for(int J=0;J<(Quiet?2:5);++J)
        {
            const double A=J*UE_DOUBLE_PI*.4+Age*9;
            Arc(Source,12+21*Wind,A,.87,J%2?Gold:Teal,1.5,5);
            M.Gem(Source+Radial(A)*(12+21*Wind),V(2,2,5),Gold,5);
        }
    }
    for(const auto& Star:Hunt.Stars)
    {
        const V End=Star.Point;
        const V Out=(End-Here).GetSafeNormal2D(),Side=Up^Out;
        const V Ground(End.X,End.Y,Windbell::Height(End.X,End.Y)+5.);
        const double A=Age*3.2+Star.Index;
        for(int J=0;J<4;++J)
            Arc(Ground,24+After*81,A+J*UE_DOUBLE_PI*.5,1.18,J%2?Blue:Teal,1.65*Fade,5);
        if(Age<.30) continue;
        // The bright core falls vertically in its last few centimetres.
        auto Path=[&](double U)
        {
            const double H=FMath::Sin(UE_DOUBLE_PI*U);
            const double Bend=(Star.Index%2?1.:-1.)*(N>2?24.:31.);
            return Crown+(End-Crown)*V(U*(2-U),U*(2-U),U*U)+H*(Side*Bend+Up*27);
        };
        const double Progress=(Age-.30)/(Hunt.StarTime-.30);
        const double Front=FMath::Min(1.,Progress);
        if(Progress<1.45)
        {
            const V Head=Path(Front);
            if(Progress<1)
            {
                M.Gem(Head,V(5,5,9),Ice,7);
                const V Cross=(Out+Side).GetSafeNormal();
                for(int Sign:{-1,1})
                {
                    M.Gem(Head+Cross*(Sign*6),V(3,3,3),Teal,5);
                    M.Beam(Head,Head+Up*(Sign*15),1.8,Gold);
                }
            }
            for(int J=0;J<(Quiet?5:N>2?9:13);++J)
            {
                const double U=FMath::Min(Front,Progress-J*.035);
                const double Tail=FMath::Max(0.,Progress-(J+1)*.035);
                if(U<=Tail) continue;
                const double Scale=1-J/15.;
                M.Beam(Path(Tail),Path(U),Scale*(N>2?2.65:3.28),(J<3?Ice:Teal)*Energy);
                auto Strand=[&](double T)
                {
                    return Path(T)+Side*(FMath::Sin(T*12+Age*9)*8)+Out*(FMath::Cos(T*12+Age*9)*6);
                };
                if(!Quiet) M.Beam(Strand(Tail),Strand(U),Scale*1.55,Gold*Energy);
                if(!Quiet && J%3==1) M.Gem(Path(Tail)-Side*9,V(1.9*Scale),Blue,4);
            }
        }
        if(!Star.Damage) continue;
        const double T=After/.57;
        for(int J=0;J<(Quiet?3:N>2?6:10);++J)
        {
            const V R=Radial(J*2.4+Star.Index);
            const V P=End+R*(12+T*61)+Up*(T*(100+23*(J%4))-T*T*156);
            M.Beam(P,P+(R*10+Up*(21-45*T))*Fade,2.1*Fade,(J%3?Teal:Gold)*Energy);
        }
    }
}
}

// All marks share one transient emissive section. They add no world lights.
void UWindbellHunt::DrawMagic(const ATraveler& Player)
{
    PRISTON_PERF_SCOPE(DrawMagic);
    using namespace MarketArt;
    auto* Mesh=Magic.Get();
    if(!Mesh) return;
#if !UE_BUILD_SHIPPING
    static const bool Measure=FParse::Param(FCommandLine::Get(),TEXT("FXMeasure"));
    const double CueStart=Measure?FPlatformTime::Seconds():0.;
#endif
    const C Ice=Dye(0x97efff), Blue=Dye(0x0984ef), Gold=Dye(0xffb547);
    const bool Quiet=PristonEffects::Reduced(Player.GetWorld());
    // Retain storage while the world is alive, including during the gaps
    // between attacks. The mesh consumes copies of these compact arrays.
    if(!CueMesh) CueMesh=MakeShared<FFacets>();
    FFacets& M=*CueMesh;
    M.Points.Reset(); M.Normals.Reset(); M.Colors.Reset(); M.Indices.Reset();
    M.Charts.Reset(); M.Grains.Reset(); M.Strips.Reset();
    const V Up=V::UpVector;
    if(CastChecked<UMageMesh>(Player.GetMesh())->CurrentLook()==3) DrawBell(M,Player);
    // Marks, travelling spells and collectible gold use one transient section.
    const V Chest=Player.GetActorLocation()+Up*18;
    for(int I=0;I<Animals.Num();++I)
    {
        const auto& A=Animals[I];
        if(!A.Fall && !A.Move.Live && A.Move.Fade<=0) continue;
        const auto& Site=Windbell::Sites()[I];
        if(Site.Plant()) continue;
        if(A.Fall>0)
        {
            const double Age=Site.FallTime()-A.Fall;
            const double T=Site.Refined()?FMath::Clamp((Age-.73)/.93,0.,1.):Age/Site.FallTime();
            const V Base=(Models[I].IsValid()?Models[I]->GetComponentLocation():A.Feet)+Up*18;
            // The short fall and the Knave's longer seated landing have different contact times.
            const double Settle=Site.Refined()?Age-1.13:Age-Site.FallTime()*.63;
            if(!Quiet && Age<.62)
            {
                const double F=Age/.62;
                const int K=Site.Kind;
                const C Tint=Dye(Site.Species().Tint);
                for(int J=0;J<5;++J)
                {
                    const V Spin=V::ForwardVector.RotateAngleAxis(72*J+F*43,Up);
                    const V P=Base+Spin*(23+F*39)+Up*(Site.AimHeight()*(1.-F*F)-10);
                    if(K==3 || K==5 || K==9) M.Gem(P,V(5,5,8)*(1.-F),Tint,4);
                    else if(K==6) M.Beam(Base+Spin*54,Base+Spin.RotateAngleAxis(33,Up)*68,4*(1-F),Tint);
                }
            }
            if(!Quiet && Settle>=0 && Settle<.24)
                for(int K=0;K<5;++K)
                {
                    const double U=Settle/.24;
                    const V D=V::ForwardVector.RotateAngleAxis(72*K+17*I,Up);
                    M.Gem(A.Feet+D*(19+U*33)+Up*(5+32*U*(1-U)),V(2,2,3)*(1-U),Dye(0x8a643e),4);
                }
            for(int K=0;K<FMath::Min(Quiet?1:5,Site.Species().Coins);++K)
            {
                const double U=FMath::Clamp((T-.055*K)*1.36,0.,1.);
                if(U<=0 || U>=1) continue;
                const V Direction=V(1,0,0).RotateAngleAxis(137.*K+31*I,Up);
                const V Where=FMath::Lerp(Base,Chest,FMath::SmoothStep(.45,1.,U))+
                    (Up*(81.+11*(K%3))+Direction*34)*(4*U*(1-U));
                const double R=7*(1-FMath::SmoothStep(.8,1.,U));
                M.Gem(Where,V(R,R,.32*R),Gold,6);
                M.Gem(Where+Up*2,V(.53*R,.53*R,.23*R),Dye(0xffef99),5);
            }
            continue;
        }
        PaintThreat(M,*this,I,Quiet);
    }
    const auto* Mage=Cast<UMageMesh>(Player.GetMesh());
    if(Mage) DrawStarfall(M,*this,Player,*Mage);
    if(Mage && BasicVisible && BasicTarget==Target && !ChargingStars() && EnemyHP && Models.IsValidIndex(Target) && Models[Target].IsValid())
    {
        const V Origin=Mage->FocusWorld();
        const V End=Models[Target]->GetComponentLocation()+Up*Windbell::Sites()[Target].AimHeight();
        const V Side=V::CrossProduct(End-Origin,Up).GetSafeNormal();
        const int Row=BasicLook;
        if(Row==2)
        {
            // A short travelling streak from the moving hand, aimed at the live mark.
            if(Released)
            {
                const double U=1.-Strike/Flight;
                const V Tip=FMath::Lerp(Origin,End,U);
                M.Beam(Tip,FMath::Lerp(Origin,End,FMath::Max(0.,U-.14)),1.52,Dye(0xfad99b));
                const V Shaft=(Tip-Origin).GetSafeNormal();
                for(int Sign:{-1,1}) M.Beam(Tip,Tip-Shaft*11+Side*Sign*4,1.42,Dye(0x99ddb0));
            }
        }
        else if(Row!=0)
        {
            // Project a short glint at the far end of the gesture. No phantom
            // contact in empty space and no connection to a cancelled target.
            if(Strike<.105f)
            {
                const double U=1-Strike/.105;
                const V Axis=(Side*((Casts&1)?1.:-1.)+Up*(Row==3?1.5:Row==5?-.8:.36)).GetSafeNormal();
                const C Accent=Dye(PristonClasses::Looks[BasicLook].Colour);
                if(Row==3)
                {
                    const V Centre=FMath::Lerp(Origin,End,.48+.46*U);
                    M.Gem(Centre,V(3+U*2),Dye(0xffcd78),6);
                    for(int K=0;K<7;++K)
                    {
                        const V Ray=Up.RotateAngleAxis(44*K+U*49,(End-Origin).GetSafeNormal());
                        M.Gem(Centre+Ray*(14-6*U),V(1.65),Accent,4);
                    }
                }
                else if(Row==4)
                {
                    const V Base=End-Up*25+Up*(1-U)*52;
                    M.Beam(Base,Base+Up*16,3.,Accent);
                    M.Beam(Base-Side*11,Base+Side*11,1.6,Gold);
                }
                else if(Row==5)
                {
                    for(int Sign:{-1,1})
                        M.Beam(End+(Side*Sign+Up)*((1-U)*29+8),End+(Side*Sign+Up)*((1-U)*29+23),1.75,Accent);
                }
                else
                {
                    const V Tip=End-Axis*(35.-35.*U);
                    M.Beam(Tip-Axis*22,Tip,1.7,Accent);
                    M.Beam(Tip-Up*8,Tip+Up*8,1.1,Ice);
                }
            }
        }
        else if(Strike>Flight)
        {
            const double T=(CastTime-Strike)/(CastTime-Flight);
            for(int J=0; J<7; ++J)
            {
                const V Ray=Side.RotateAngleAxis(J*360./7+T*80.,(End-Origin).GetSafeNormal());
                M.Gem(Origin+Ray*(28-14*T),V(.5+T),J%2?Blue:Gold,4);
            }
        }
        else
        {
            // Two orbiting filaments unwind along a descending arc from the casting hand.
            const double T=1-Strike/Flight;
            auto Arc=[&](double U){return FMath::Lerp(Origin,End,U)+(Up*36+Side*14)*(4*U*(1-U));};
            const V Tip=Arc(T);
            M.Gem(Tip,V(6.4),Ice);
            for(int Strand:{-1,0,1})
            {
                V Last=Tip;
                for(int K=1; K<=(Quiet?6:14); ++K)
                {
                    const double U=FMath::Max(0.,T-.049*K), R=1-K/15.;
                    const double Phase=U*13+T*6;
                    const V Twist=Side*FMath::Cos(Phase)+Up*FMath::Sin(Phase);
                    const V Next=Arc(U)+Twist*(Strand*9*FMath::Min(1.,K*.44)*R);
                    M.Beam(Last,Next,(Strand?1.52:4.8)*R,Strand==0?Ice:Strand<0?Dye(0x30d9a3):Gold);
                    if(U<=0) break;
                    Last=Next;
                }
            }
        }
    }
    if(ImpactAge<.28f)
    {
        const double T=ImpactAge/.28;
        const bool MagicHit=HitLook==PristonClasses::Mage;
        const C Tint=Dye(PristonClasses::Looks[HitLook].Colour);
        if(HitLook==4)
        {
            const V Ground(Impact.X,Impact.Y,Windbell::Height(Impact.X,Impact.Y)+4);
            for(int K=0;K<5;++K)
            {
                const V D=V::ForwardVector.RotateAngleAxis(72*K,Up);
                M.Gem(Ground+D*(12+T*32)+Up*(68*T*(1-T)),V(3,3,5)*(1-T),Dye(0x947748),4);
            }
        }
        for(int J=0; J<(Quiet?4:MagicHit?11:7); ++J)
        {
            const V Ray=V(1,0,.35+.59*FMath::Sin(5.*J)).RotateAngleAxis(J*137.5,Up);
            const V Spark=Impact+Ray*(10+(36+J%4*6)*(2*T-T*T))-Up*(29*T*T);
            M.Beam(Spark, Spark+Ray*(14*(1-T)), 2.6*(1-T), J%3==0?Gold:MagicHit?(J%3==1?Ice:Blue):Tint);
        }
    }
    // Keep a short glint on the side facing the Knave's claw.
    if(Available(Target) && Windbell::Sites()[Target].Refined() && Animals[Target].Contact>0)
    {
        const double Age=.26-Animals[Target].Contact;
        const double T=FMath::Clamp(Age/.16,0.,1.);
        const V Ray=(Animals[Target].Feet-Player.GetActorLocation()).GetSafeNormal2D();
        const V Side=V::CrossProduct(Ray,Up);
        const V Centre=Player.GetActorLocation()+Ray*23-Up*22;
        for(int J=-2;J<=2 && T<1;++J)
        {
            const V Arc=Ray*(7+J*J)+Side*(J*10)+Up*(J%2?14.:-15.);
            M.Beam(Centre+Arc*T,Centre+Arc*(T+.56*(1-T)),1.65*(1-T),Dye(0xffb352));
        }
    }
    // A separate warm flash at each point of contact preserves simultaneous attacks.
    if(Alert!=INDEX_NONE)
    {
        const auto& Pack=Packs[Alert];
        for(int I=Pack.First;I<Pack.First+Pack.Size;++I)
        {
            const float T=Animals[I].Contact/.26f;
            if(T<=0) continue;
            const V Feet=Player.GetActorLocation()-Up*91;
            const V Ray=(Animals[I].Feet-Feet).GetSafeNormal2D();
            const V Side=V::CrossProduct(Ray,Up);
            for(int J=-1;J<=1;++J)
            {
                const V P=Feet+Ray*(35+17*(1-T))+Side*(J*8)+Up*(31+J*4);
                M.Beam(P,P+(Up*19+Side*(J*9))*T,2*T,Dye(0xff6421));
            }
        }
    }
#if !UE_BUILD_SHIPPING
    const double BeforeUpload=Measure?FPlatformTime::Seconds():0.;
#endif
    if(M.Points.Num()) M.Upload(Mesh,Mesh->GetMaterial(0),false);
    else if(Mesh->GetNumSections()) Mesh->ClearAllMeshSections();
#if !UE_BUILD_SHIPPING
    if(Measure && M.Points.Num())
    {
        const double End=FPlatformTime::Seconds();
        UE_LOG(LogTemp,Display,TEXT("FX_GEOMETRY stars=%d vertices=%d triangles=%d build_us=%.1f submit_us=%.1f"),
            Stars.Num(),M.Points.Num(),M.Indices.Num()/3,(BeforeUpload-CueStart)*1e6,(End-BeforeUpload)*1e6);
    }
#endif
}
