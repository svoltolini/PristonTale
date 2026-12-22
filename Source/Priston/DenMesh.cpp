#include "CloverKnave.h"
#include "DenLayout.h"
#include "Windbell.h"

void UDenMesh::ResetPoseClock()
{
    Previous.Reset();
    Current=INDEX_NONE;
    Chosen=Moving=false;
    StepIndex=-1;
    StopTime=1;
    OffsetWorld=FVector::ZeroVector;
}

void UDenMesh::AdvanceAnimal(UWindbellHunt& Hunt,int I,float Dt,const FVector& Here)
{
    using namespace Windbell;
    const auto& Site=Sites()[I];
    const auto& Body=Den::Bodies[Site.Kind-1];
    auto& A=Hunt.Animals[I];
    SetTell(Hunt,I);
    const bool Pack=Site.Pack!=INDEX_NONE;
    const bool Focus=Pack?Hunt.Packs[Site.Pack].Alert:(Hunt.Target==I || Hunt.Solo==I);
    const double Distance=FVector::Dist2D(Here,A.Feet);
    const auto& Tactic=A.Move;
    const bool Locked=Tactic.Live || (Tactic.Fade>.16f && !Tactic.Broken);
    const bool Active=Focus && (Distance<=Site.Range()+1.e-5 || Locked) && (Pack || Hunt.EnemyHP>0);
    const FVector Visual=A.Feet+A.Lane;
    const FVector Aim=Locked?Tactic.Axis:(Here-Visual).GetSafeNormal2D();
    auto Take=[&](Den::FTake Action,float K,float Ease=.135f)
    {
        Sample(Action.Start,FMath::Clamp(K,0.f,float(Action.Length)),Dt,Ease);
    };
    auto Place=[&](FVector Point,double Sink)
    {
        const FVector X=FRotator(0,A.Yaw,0).Vector();
        const FVector Y=FVector::CrossProduct(FVector::UpVector,X);
        auto Grade=[&](FVector Axis)
        {
            const FVector V=Axis*(Site.Species().Size*.23);
            return (Height(Point.X+V.X,Point.Y+V.Y)-Height(Point.X-V.X,Point.Y-V.Y))/(2*V.Size());
        };
        const FVector Normal=(FVector::UpVector-X*Grade(X)-Y*Grade(Y)).GetSafeNormal();
        Point.Z=Height(Point.X,Point.Y)-.45-Sink;
        SetWorldLocationAndRotation(Point,FRotationMatrix::MakeFromZY(Normal,X).ToQuat());
    };
    Hurt=0;
    FootTravel=FVector::ZeroVector;
    LowerWeight=0;
    if(A.Fall>0)
    {
        const float U=1-A.Fall/Site.FallTime();
        Take(Den::Fall,U*Den::Fall.Length,.105f);
        Place(GetComponentLocation(),Site.Species().Size*.55*FMath::SmoothStep(.91f,1.f,U));
        return;
    }
    const float Pace=Body.StepTime;
    const float Wait=2.42f+.36f*(I%6);
    const float TurnTime=Site.Kind==Rare?2.65f:1.42f+.12f*(I%4);
    const float Span=Site.Kind==BellThief?148.f:Site.Kind==Rare?228.f:132.f;
    const float Cycles=Span/(Body.Walk*Site.Species().Size);
    const float Out=Cycles*Pace, End=Wait+Out, Half=End+.48f+TurnTime;
    if(Clock<0) { Clock=FMath::Fmod(I*1.723f,Half*2); GuardClock=FMath::Fmod(I*1.739f,8.f); }
    GuardClock=FMath::Fmod(GuardClock+Dt,8.f);
    const float Counter=Pack?A.Bite:Hunt.Counter;
    const float Lead=Den::Impact/Den::Rate;
    const bool Casting=Active && (A.Released<Lead || A.Casting);
    const bool Close=Active && !Casting && ((!A.LastRanged && A.Connected<Lead) || (Counter>0 && Counter<=Lead));
    const bool Chase=(Pack || Hunt.Solo==I || A.ShiftTime>0) && A.Running;
    float Stride=A.Stride;
    bool Walk=(Pack || Hunt.Solo==I || A.ShiftTime>0) && A.Speed>4;
    bool Turning=false;
    if(!Pack)
    {
        if(Focus)
        {
            A.Yaw=FMath::FixedTurn(A.Yaw,float(Aim.Rotation().Yaw),Dt*(Site.Kind==Rare?212.f:396.f));
            if(Hunt.Solo!=I && A.ShiftTime<=0) A.Speed=0;
            if(!Chosen && Distance<980) Hunt.Cue(I,ECue::Notice);
        }
        else
        {
            // Direction and travelled distance share a single clock. Hold
            // position while the den faces a player, then continue that leg.
            const float Base=float(IdleYaw(I));
            const float PrevYaw=Base-(Clock>=Half?180.f:0.f)-LastTurn;
            const bool Resuming=Current!=INDEX_NONE && FMath::Abs(FMath::FindDeltaAngleDegrees(A.Yaw,PrevYaw))>9.f;
            if(!Resuming) Clock=FMath::Fmod(Clock+Dt,Half*2);
            const bool Back=Clock>=Half;
            const float T=FMath::Fmod(Clock,Half);
            const float Travel=FMath::Clamp((T-Wait)/Out,0.f,1.f);
            const float U=FMath::Clamp((T-End-.48f)/TurnTime,0.f,1.f);
            const float Turns=180/Body.TurnAngle;
            const float Segment=U*Turns;
            const float Phase=FMath::Frac(Segment);
            const int Sign=(I%2)?1:-1;
            LastTurn=Sign*Body.TurnAngle*(FMath::FloorToFloat(Segment)+FMath::SmoothStep(0.f,1.f,Phase));
            const float Yaw=Base-(Back?180.f:0.f)-LastTurn;
            const FVector Axis=FRotator(0,Base,0).Vector();
            const FVector Destination=Site.P+Axis*(Span*(Back?1-Travel:Travel));
            A.Speed=FVector::Dist2D(A.Feet,Destination)/FMath::Max(Dt,.001f);
            const FVector ReturnStep=Destination-A.Feet;
            if(Current!=INDEX_NONE && ReturnStep.Size2D()>Dt*205.+1.)
            {
                const auto Shift=ReturnStep.GetClampedToMaxSize(Dt*194.);
                A.Feet+=Shift;
                A.Speed=Shift.Size2D()/FMath::Max(.001f,Dt);
                A.Stride=FMath::Frac(A.Stride+float(Shift.Size2D()/(Body.Walk*Site.Species().Size)));
            }
            else A.Feet=Destination;
            A.Feet.Z=Height(A.Feet.X,A.Feet.Y);
            A.Yaw=Current==INDEX_NONE?Yaw:FMath::FixedTurn(A.Yaw,Yaw,Dt*(Site.Kind==Rare?155.f:296.f));
            const bool Regroup=FVector::DistSquared2D(A.Feet,Destination)>1.;
            Walk=Regroup || (Travel>0 && Travel<1 && !Resuming);
            Stride=Regroup?A.Stride:FMath::Frac(Travel*Cycles);
            A.Stride=Stride;
            Turning=!Regroup && (U>0 || Resuming);
            if(Turning)
            {
                const float Diff=FMath::FindDeltaAngleDegrees(A.Yaw,Yaw);
                const auto Action=(Resuming?Diff<0:Sign>0)?Den::Left:Den::Right;
                const float F=Resuming?1-FMath::Frac(FMath::Abs(Diff)/Body.TurnAngle):Phase;
                Take(Action,F*Action.Length,.12f);
            }
        }
    }
    const float React=A.Reaction;
    if(A.Recoil>0)
    {
        const float T=1-A.Recoil/React;
        Hurt=FMath::SmoothStep(0.f,.22f,T)*(1-FMath::SmoothStep(.22f,1.f,T));
        if(Close || Casting) Hurt*=.46f;
    }
    // Casters can gather while still crossing a clearing. Keep the chase on
    // the hips and legs through the wind-up until they brake at their slot.
    const bool Travel=Walk && !Close;
    if(Casting && Travel)
    {
        const auto Gait=Chase?Den::Chase:Den::Patrol;
        LowerTime=(Gait.Start+Gait.Length*Stride)/Den::Rate;
        LowerWeight=FMath::SmoothStep(5.f,106.f,A.Speed);
    }
    if(Travel)
    {
        // At u=0 the right foot is mid stance. Advance sound at each plant.
        const float P=FMath::Frac(Stride+(Chase?.2f:Site.Kind==Rare?.325f:.28f));
        const int Step=FMath::FloorToInt(P*2);
        if(StepIndex>=0 && Step!=StepIndex && Distance<1120) Hunt.Cue(I,ECue::Step);
        StepIndex=Step;
    }
    else StepIndex=-1;
    if(Moving && !Travel) StopTime=0;
    Moving=Travel;
    StopTime+=Dt;
    FVector Offset=FVector::ZeroVector;
    if(Casting)
    {
        const float K=A.Released<Lead?Den::Impact+Den::Rate*A.Released:
            Den::Impact*(1-(Counter-Tactic.Flight)/FMath::Max(.05f,Tactic.Lead-Tactic.Flight));
        Take(Den::Cast,K,.095f);
    }
    else if(Close)
    {
        const bool Landed=(!A.LastRanged && A.Connected<Lead);
        const float K=Den::Impact+Den::Rate*(Landed?A.Connected:-Counter);
        const bool Alternate=(((Site.Kind==BellThief?0:I)+A.Swings-int(Landed))&1)!=0;
        Take(Alternate?Den::Shift:Den::Strike,K,.09f);
        // Bridge the remaining distance visually. Never move the logical
        // contact point, push the player or change the combat stop distance.
        const double Reach=Body.Reach*Site.Species().Size+19;
        const bool Bound=Site.Kind==3 || Site.Kind==5 || Site.Kind==6 || Site.Kind==BellThief;
        FourFeet=Site.Kind==Rare;
        const double Engage=Bound?FMath::SmoothStep(7.f,15.f,K)-FMath::SmoothStep(20.f,29.f,K):
            FMath::SmoothStep(5.f,17.f,K)-FMath::SmoothStep(19.f,31.f,K);
        const double TravelCm=FMath::Clamp(FVector::Dist2D(Visual,Locked?Tactic.AimPoint:Here)-Reach,-.21*Site.Species().Size,Site.Range()-Reach);
        Offset=Aim*(Engage*TravelCm);
        if(!Bound && !FourFeet && TravelCm>.47*Site.Species().Size)
        {
            // Beyond a single planted step, travel through the longer stride.
            // Retrace it on the way back. Preserve the authored shoulders and
            // both contact holds, even with a short player stopping distance.
            const float U=FMath::Frac(float(Engage*TravelCm/(Body.Run*Site.Species().Size)));
            LowerTime=(Den::Chase.Start+Den::Chase.Length*U)/Den::Rate;
            LowerWeight=FMath::SmoothStep(4.f,7.f,K)-FMath::SmoothStep(14.f,16.f,K)+
                FMath::SmoothStep(19.f,21.f,K)-FMath::SmoothStep(29.f,32.f,K);
        }
        else if(!Bound)
        {
            // Two diagonal contacts straddle the moving centre of mass.
            // Store corrections in unscaled component space for the pose pass.
            const double First=FMath::SmoothStep(5.f,11.f,K)-FMath::SmoothStep(25.f,31.f,K);
            const double Second=FMath::SmoothStep(11.f,17.f,K)-FMath::SmoothStep(19.f,25.f,K);
            FootTravel=FVector(First-Engage,Second-Engage,0)*TravelCm*100./Site.Species().Size;
            if(Alternate) Swap(FootTravel.X,FootTravel.Y);
        }
    }
    else if(Travel)
    {
        const auto Action=Chase?Den::Chase:Den::Patrol;
        Take(Action,Action.Length*Stride,Chase?.11f:.145f);
    }
    else if(!Turning)
    {
        if(StopTime<.40f) Take(Den::Brake,StopTime*30,.11f);
        else if(Focus || Distance<405.) Take(Den::Ready,FMath::Fmod(GuardClock*30,48.f),.19f);
        else Take(Den::Watch,FMath::Fmod((Pack?GuardClock:Clock)*30,120.f),.19f);
    }
    if(Tactic.Major && Tactic.Shape==EFootprint::Rush && (Tactic.Live || A.Connected<.53f))
    {
        const double Run=Tactic.Live?FMath::SmoothStep(0.,.18,.18-Tactic.Left):
            1.-FMath::SmoothStep(.15,.53,double(A.Connected));
        const double Side=Tactic.Shoulder;
        Offset=Tactic.Axis*(FMath::Max(0.,Tactic.Reach-72)*Run)+Tactic.Side()*Side*10*Run;
        FootTravel=FVector::ZeroVector;
        LowerWeight=0;
        if(!Tactic.Live && A.Connected>.065f)
            Take(Den::Brake,FMath::Min(12.f,(A.Connected-.065f)*30),.095f);
    }
    if(Tactic.Spell && Site.Kind==3 && Tactic.Live && !Tactic.Fired)
    {
        const double Brake=FMath::SmoothStep(.86,1.03,double(Tactic.Left));
        Offset+=Tactic.Side()*((I&1)?-1.:1.)*Brake*14;
    }
    if(Tactic.Fade>0 && !Tactic.Hit && !Tactic.Broken)
        Hurt=FMath::Max(Hurt,.62f*FMath::Sin(float(UE_PI)*Tactic.Fade/.54f));
    OffsetWorld=Close?Offset:FMath::VInterpConstantTo(OffsetWorld,Offset,Dt,520.f);
    FVector BodySpot=A.Feet+A.Lane+OffsetWorld;
    Place(BodySpot,0);
    if(!Tactic.Reposition.IsNearlyZero() && A.Connected>.15f && A.Connected<.54f && Hunt.BellCast.Speed(I)>0)
        AddWorldOffset(FVector(0,0,14*FMath::Sin(UE_DOUBLE_PI*(A.Connected-.15)/.39)));

    Chosen=Focus;
}
