#include "WindbellThreat.h"
#include "Windbell.h"
#include "DenLayout.h"
#include "TownFigure.h"
#include "Components/SkeletalMeshComponent.h"

namespace Windbell
{
static bool Opening(const UWindbellHunt& Hunt,int Pack,int I)
{
    if(Pack<0) return true;
    const auto& Group=Hunt.Packs[Pack];
    if(Group.Breath>0) return false;
    for(int J=Group.First;J<Group.First+Group.Size;++J)
        if(J!=I && Hunt.Animals[J].Move.Live && Hunt.Animals[J].Move.Major) return false;
    return true;
}

// Test the actual swept space of a normal sidestep, including the ground
// under the path. Choose an exit outside every current centre boundary.
static bool RoomToPass(UWindbellHunt& Hunt,int Pack,const ATraveler& Player,const FThreat& T)
{
    auto& Group=Hunt.Packs[Pack];
    const auto Here=Player.GetActorLocation();
    auto Clear=[&](FVector P)
    {
        if(Safe(P) || T.Contains(P)) return false;
        for(int J=Group.First;J<Group.First+Group.Size;++J)
        {
            const auto& Other=Hunt.Animals[J].Move;
            if(Other.Live && Other.Contains(P)) return false;
        }
        return true;
    };
    Group.OpenSides=0;
    for(int Try=-1;Try<24;++Try)
    {
        // Prefer the last opening and then a tangent. Alternate sides before
        // trying a longer diagonal. Keep the player's ability to disengage.
        const double Radius=Try<12?107.:171.;
        const auto Dir=T.Side().RotateAngleAxis(180*(Try%2)+30*((Try/2)%6),FVector::UpVector);
        FVector P=Try<0?Group.OpeningPoint:Here+Dir*Radius;
        const double Dist=FVector::Dist2D(Here,P);
        if(Dist<70 || Dist>190 || !Clear(P)) continue;
        P.Z=Height(P.X,P.Y)+94;
        if(FMath::Abs(P.Z-Here.Z)>61 || Player.GetWorld()->SweepTestByChannel(
            Here,P,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(35,71),
            FCollisionQueryParams(SCENE_QUERY_STAT(DenEscape),false,&Player))) continue;
        Group.OpeningPoint=P;
        Group.OpenSides=1;
        return true;
    }
    return false;
}

static void Commit(FThreat& T,int K,double Range,double Distance)
{
    T.Start=0;
    T.Reach=Range;
    T.HalfAngle=48;
    if(T.Spell)
    {
        T.Shape=EFootprint::Line;
        T.Reach=Distance;
        T.Width=T.Major?37.5:23.;
        T.Start=FMath::Min(45.,Distance*.3);
        T.Flight=.43f;
    }
    if(!T.Major)
    {
        if(!T.Spell) T.HalfAngle=36;
        return;
    }
    switch(K)
    {
    case 1:
    case 5:
    case 8:
        T.Shape=EFootprint::Disc;
        T.Width=K==1?54:K==5?94:99;
        T.Mark=T.At(FMath::Clamp(Distance,T.Width,Range-T.Width));
        if(K==5) T.Flight=.115f;
        break;
    case 2: T.HalfAngle=25; break;
    case 4: T.HalfAngle=83; break;
    case 10: T.HalfAngle=59; break;
    case 6:
        T.Shape=EFootprint::Twin;
        T.Width=39.;
        T.Split=(T.Id&1?1.:-1.)*183.;
        break;
    case 7: T.Shape=EFootprint::Rush; T.Width=50; T.Reach=FMath::Min(Range,Distance+18); break;
    case 9: T.Shape=EFootprint::Arc; T.HalfAngle=19; T.Flight=.18f; T.Reach=Range; T.Start=0; break;
    default: break;
    }
}
}

// One attempt per opportunity. Negative remaining time is deliberate. The
// contact can occur inside the last update, before the end of the player path.
bool UWindbellHunt::ResolveThreat(int I,const ATraveler& Player,float& Clock,float Dt)
{
    using namespace Windbell;
    const auto& Site=Sites()[I];
    auto& A=Animals[I];
    auto& T=A.Move;
    const int K=Site.Kind;
    const FVector Here=Player.GetActorLocation();
    const double D=FVector::Dist2D(A.Feet,Here);
    const bool Pack=Site.Pack>=0;
    // The short change of footing rotates about the runner. Preserve reach
    // and lock once. Wall and refuge checks precede any change in feet.
    const float Old=Clock;
    Clock-=Dt;
    if(!T.Live)
    {
        // A rotation around the traveller can introduce sub-micron roundoff.
        const bool Spell=Site.Ranged(FMath::Abs(D-245.)<1.e-6?245.:D);
        const double Speed=Solo==I?BellCast.Speed(I):1.;
        if(!Pack && A.Swings==0 && (K==3 || K==6 || K==10) && Speed>0 && D>86. &&
            Clock>Tells[K-1].Lead && Clock<Tells[K-1].Lead+.34)
        {
            const double StepCm=FMath::Min(D*.13,Speed*Dt*(K==3?174:K==10?146:122));
            const double Angle=FMath::RadiansToDegrees(StepCm/D)*((I&1)?-1.:1.);
            FVector Next=Here+(A.Feet-Here).RotateAngleAxis(Angle,FVector::UpVector);
            Next.Z=Height(Next.X,Next.Y);
            const FVector Lift(0,0,64);
            if(!Safe(Next) && FMath::Abs(Next.Z-A.Feet.Z)<24 &&
               !Player.GetWorld()->SweepTestByChannel(A.Feet+Lift,Next+Lift,FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeSphere(27),FCollisionQueryParams(SCENE_QUERY_STAT(DenBound),false,&Player)))
            {
                A.Feet=Next;
                A.Speed=StepCm/FMath::Max(.001f,Dt);
                A.Running=K==3;
                A.Stride=FMath::Frac(A.Stride+float(StepCm/(Site.Species().Size*
                    (A.Running?Den::Bodies[K-1].Run:Den::Bodies[K-1].Walk))));
                A.ShiftTime=.08f;
            }
        }
        const bool Major=(Spell || (!Site.Species().Caster && !(A.Swings%2))) &&
            Opening(*this,Site.Pack,I);
        const float Lead=Major?Tells[K-1].Lead:Spell?.86f:.51f;
        if(Clock>Lead) return false;
        if(Safe(Here) || !Sight(Player,A.Feet))
        {
            Clock=FMath::Max(Clock,Lead);
            return false;
        }
        T=FThreat{};
        T.Id=++ThreatSerial;
        T.Live=true; T.Major=Major; T.Spell=Spell;
        T.Left=Old; T.Lead=Lead;
        T.Base=A.Feet;
        // Alternate complete rushes. An intervening ordinary swipe must not
        // consume the next shoulder. Pose, skid and scale glints share this sign.
        T.Shoulder=((I+(K==7?A.Swings/2:A.Swings))&1)?-1:1;
        A.ShiftTime=0; A.Running=false; A.Speed=0;
        T.Mark=T.AimPoint=T.Last=Here;
        T.Axis=(Here-T.Base).GetSafeNormal2D();
        if(T.Axis.IsNearlyZero()) T.Axis=FRotator(0,A.Yaw,0).Vector();
        Commit(T,K,Spell?Site.Range():Site.Species().Caster?245.:Site.Range(),D);
        if(Pack)
        {
            if(!RoomToPass(*this,Site.Pack,Player,T))
            {
                // Discard a blocked opportunity, never queue a second rush.
                // Other members continue to move and keep their own clocks.
                A.CancelMotion();
                Clock=Wildlife.FRandRange(GuildRules::BiteMin/1000.f,GuildRules::BiteMax/1000.f);
                return false;
            }
            if(Major) Packs[Site.Pack].Breath=Lead+.26f;
        }
        A.Casting=Spell;
        A.Warned=true;
        Cue(I,ECue::Start);
    }
    if(T.Live && !T.Spell && !T.Fired && Clock<=(K==7?.18f:K==1?.27f:.11f))
    {
        T.Fired=true;
        Sounds.Add(EPristonCue::Drive,K,T.Base,I,Pack?.55f:.9f);
    }
    if(T.Spell && !T.Fired && Clock<=T.Flight)
    {
        T.Fired=true;
        A.Origin=T.Base+FVector(0,0,Site.AimHeight())+T.Axis*(K==Rare?122.:44.);
        const auto* M=Models.IsValidIndex(I)?Cast<USkeletalMeshComponent>(Models[I].Get()):nullptr;
        const FName Bone(Den::Bodies[K-1].Anchor);
        if(M && M->IsVisible() && M->GetBoneIndex(Bone)>=0) A.Origin=M->GetSocketLocation(Bone);
        A.Released=0;
        Cue(I,ECue::Release);
        LastCaster=K;
        ++Launches;
    }
    if(T.Spell && T.Fired) A.Missile=FMath::Max(.001f,Clock);
    FVector Point=Here;
    bool Touch=T.Moving()?T.Crossed(Here,Clock,Point):T.Pulse(Here,Clock,Point);
    // A cast cannot pass through cover even if the player emerges on the
    // other side before the projectile arrives.
    bool Blocked=false;
    if(T.Moving() && T.Fired)
    {
        // Independent cover for the two crests. Once a bank blocks one
        // current it cannot reappear past it.
        for(int L=0;L<(T.Shape==EFootprint::Twin?2:1);++L)
        {
        const FVector From=T.At(T.Front(T.Left),T.Split*L),To=T.At(T.Front(Clock),T.Split*L);
        FHitResult Wall;
        auto Lift=[](FVector P){ P.Z=Height(P.X,P.Y)+65; return P; };
        if(Player.GetWorld()->LineTraceSingleByChannel(Wall,Lift(From),Lift(To),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(BriarCover),false,&Player)) &&
            (!Touch || T.Along(Wall.ImpactPoint)<T.Along(Point)))
        {
            T.StrikePoint=Wall.ImpactPoint;
            T.Cover|=1<<L;
        }
        }
        if(Touch && (T.Cover&(FMath::Abs(T.Across(Point))<=T.Width?1:2))) Touch=false;
        Blocked=T.Cover==(T.Shape==EFootprint::Twin?3:1);
    }
    T.Last=Here;
    T.Left=Clock;
    if(!Blocked && !Touch && Clock>0) return false;
    T.Live=false;
    T.Hit=Touch && Available(I) && !Safe(Point) && !Safe(Here) && Sight(Player,T.Base);
    if(!Blocked) T.StrikePoint=T.Hit?Point:T.Mark;
    T.Fade=.54f;
    // One short recovery step on the first solo close response. Test the
    // ground and full corridor before committing either the feet or the hop.
    if(K==3 && !Pack && !T.Spell && A.Swings==0 && (Solo!=I || BellCast.Speed(I)>0))
    {
        const FVector Shift=-T.Axis*40+T.Side()*T.Shoulder*16;
        const FVector Lift(0,0,58);
        FVector Next=A.Feet+Shift;
        Next.Z=Height(Next.X,Next.Y);
        if(!Safe(Next) && FMath::Abs(Next.Z-A.Feet.Z)<18 &&
            !Player.GetWorld()->SweepTestByChannel(A.Feet+Lift,Next+Lift,FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeSphere(30),FCollisionQueryParams(SCENE_QUERY_STAT(BriarHop),false,&Player)))
            T.Reposition=Shift;
    }
    A.LastRanged=T.Spell;
    A.Warned=A.Casting=false;
    A.Missile=0;
    A.Connected=0;
    ++A.Swings;
#if !UE_BUILD_SHIPPING
    A.Attacked=true;
#endif
    if(!T.Hit)
    {
        ++Avoided;
        Sounds.Add(EPristonCue::GroundMiss,K,T.StrikePoint,I,Pack?.38f:.78f);
    }
    const float Repeat=Pack?Wildlife.FRandRange(GuildRules::BiteMin/1000.f,GuildRules::BiteMax/1000.f):
        (Site.Species().Caster?GuildRules::RepeatSpell:GuildRules::Repeat)/1000.f;
    Clock=Repeat+FMath::Max(0.f,Clock);
    return T.Hit;
}
