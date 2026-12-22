#include "CloverKnave.h"
#include "Windbell.h"
#include "Engine/SkeletalMesh.h"
#include "Animation/AnimSequence.h"

namespace
{
// First samples of the 30 fps take in Scripts/clover_knave.py.
enum EKnavePose { Watch=0,Patrol=121,Pivot=154,Guard=185,Rake=234,Scoop=271,Fall=321 };
constexpr float ContactFrame=18.f;
}

void UDenMesh::SetTell(const UWindbellHunt& Hunt,int Index)
{
    const auto& A=Hunt.Animals[Index];
    const auto& T=A.Move;
    const auto& S=Windbell::Sites()[Index];
    Gesture=S.Kind;
    ClockSide=(T.Live || T.Fade>0)?T.Shoulder:((Index+A.Swings)&1)?-1.f:1.f;
    const float Cycle=T.Live?FMath::Clamp((T.Lead-T.Left)/FMath::Max(.01f,T.Lead-T.Flight),0.f,1.f):0.f;
    Load=T.Major?FMath::SmoothStep(.02f,.55f,Cycle)*(1-FMath::SmoothStep(.7f,1.f,Cycle)):0;
    Feint=Gesture==10 && T.Major?FMath::Sin(float(UE_PI)*FMath::Min(1.f,Cycle*2.55f)):0;
    Recover=T.Fade>0 && !T.Broken?FMath::Sin(float(UE_PI)*T.Fade/.54f)*(T.Hit?.38f:1.f):0;
    Fold=A.Fall>0?1-A.Fall/S.FallTime():0;
    Skew=A.ShiftTime>0?FMath::Clamp(A.Speed/160.f,0.f,1.f):0;
}

void UDenMesh::Sample(int Start,float Offset,float Dt,float BlendTime)
{
    if(Current!=Start)
    {
        Duration=Current==INDEX_NONE?0:BlendTime;
        if(Duration>0) Previous=GetComponentSpaceTransforms();
        Current=Start;
        Transition=0;
    }
    Frame=Offset;
    Transition+=Dt;
    SetPosition((Start+Offset)/30.f,false);
}

void UDenMesh::FinalizeBoneTransform()
{
    if(bNeedToFlipSpaceBaseBuffers && GetSkeletalMeshAsset())
    {
        auto& Pose=GetEditableComponentSpaceTransforms();
        const auto& Rig=GetSkeletalMeshAsset()->GetRefSkeleton();
        const bool Blending=Transition<Duration && Previous.Num()==Pose.Num();
        const UAnimSequence* Track=LowerWeight>0?Sequence.Get():nullptr;
        const bool Acting=Load>0 || Recover>0 || Fold>0 || Feint>0 || Skew>0;
        if((Track || Blending || Hurt>0 || Acting) && Rig.GetNum()==Pose.Num())
        {
            // Blend in parent space so a rapid change of direction never
            // shortens a limb. Keep the counter running through incoming hits.
            const int Chest=Rig.FindBoneIndex(TEXT("Chest")), Head=Rig.FindBoneIndex(TEXT("Head"));
            const int Spine=Rig.FindBoneIndex(TEXT("Spine1")), Tail=Rig.FindBoneIndex(TEXT("Tail0"));
            const float Alpha=Blending?FMath::SmoothStep(0.f,Duration,Transition):1.f;
            TArray<FTransform,TInlineAllocator<20>> TargetPose(Pose);
            for(int I=0;I<Pose.Num();++I)
            {
                const int Parent=Rig.GetParentIndex(I);
                FTransform Local=Parent<0?TargetPose[I]:TargetPose[I].GetRelativeTransform(TargetPose[Parent]);
                if(Track)
                {
                    const FName Name=Rig.GetBoneName(I);
                    if(Name==TEXT("Hips") || Name==TEXT("ThighR") || Name==TEXT("ThighL") ||
                        Name==TEXT("ShinR") || Name==TEXT("ShinL") || Name==TEXT("FootR") || Name==TEXT("FootL"))
                    {
                        // Each package imports its own skeleton in the mesh's
                        // reference order. Read the same cooked, in-place take.
                        FTransform Stride;
                        Track->GetBoneTransform(Stride,FSkeletonPoseBoneIndex(I),FAnimExtractContext(double(LowerTime)),false);
                        const FTransform Upper=Local;
                        Local.Blend(Upper,Stride,LowerWeight);
                    }
                }
                if(Blending)
                {
                    const FTransform From=Parent<0?Previous[I]:Previous[I].GetRelativeTransform(Previous[Parent]);
                    const FTransform To=Local;
                    Local.Blend(From,To,Alpha);
                }
                Pose[I]=Parent<0?Local:Local*Pose[Parent];
                if(Hurt>0 && (I==Chest || I==Head || I==Spine || I==Tail))
                {
                    const FVector Forward=FVector::RightVector;
                    const FQuat Recoil(FVector::CrossProduct(FVector::UpVector,-Forward),
                        FMath::DegreesToRadians((I==Tail?-6.:I==Head?7.:14.)*Hurt));
                    Pose[I].SetRotation(Recoil*Pose[I].GetRotation());
                }
                if(Acting)
                {
                    const FName Bone=Rig.GetBoneName(I);
                    const double Settle=FMath::Sin(UE_DOUBLE_PI*Fold);
                    double Lean=0,Turn=0,Roll=0;
                    if(I==Chest || I==Spine)
                    {
                        constexpr float Angle[]={12,9,4,5,7,5,15,-18,0,7};
                        if(Gesture!=9) Lean=-Angle[Gesture-1]*Load-9*Recover;
                        if(Gesture==8) Lean+=10*Settle;
                        if(Gesture==2 || Gesture==7) Roll=ClockSide*(11*Load-7*Recover+10*Settle);
                        if(Gesture==4) Turn=ClockSide*(23*Load-15*Recover);
                        if(Gesture==10) Turn=-24*Feint;
                        Turn+=Skew*ClockSide*12;
                    }
                    if(I==Head)
                    {
                        if(Gesture==5) { Lean=13*Load-9*Recover; Roll=11*Recover+6*Settle; }
                        if(Gesture==1) Lean=5*Load-14*Recover;
                        if(Gesture==10) Turn=21*Feint;
                        if(Gesture==9) Lean=-6*Load-8*Recover;
                        Turn-=Skew*ClockSide*14;
                    }
                    if(Gesture==9 && (Bone==TEXT("WingL") || Bone==TEXT("WingR")))
                    {
                        const double S=Bone==TEXT("WingL")?1.:-1.;
                        const double Delay=FMath::Clamp((Fold-(S>0?.08:.26))/.55,0.,1.);
                        Roll=S*(14*Load-7*Recover+12*FMath::Sin(Delay*UE_DOUBLE_PI));
                    }
                    if(Gesture==8 && (Bone==TEXT("ArmR") || Bone==TEXT("ArmL"))) Lean=24*Load;
                    if(Gesture==10 && Bone==TEXT("Chime")) Roll=23*Feint-25*Recover+13*Settle;
                    if(Gesture==7 && Bone==TEXT("Tail1")) Turn=ClockSide*(8*Load-11*Recover);
                    if(Gesture==6 && Bone==TEXT("Tail0")) Turn=ClockSide*(10*Load-12*Recover-17*Skew);
                    if(Lean || Turn || Roll)
                    {
                        const FQuat Add=FQuat(FVector::UpVector,FMath::DegreesToRadians(Turn))*
                            FQuat(FVector::ForwardVector,FMath::DegreesToRadians(Lean))*
                            FQuat(FVector::RightVector,FMath::DegreesToRadians(Roll));
                        Pose[I].SetRotation(Add*Pose[I].GetRotation());
                    }
                }
                Pose[I].NormalizeRotation();
            }
        }
        if(!FootTravel.IsNearlyZero() && Rig.GetNum()==Pose.Num())
        {
            // Keep the existing knee plane, two segment lengths and planted
            // sole orientation. Limit extension before the knee locks.
            auto Plant=[&](const TCHAR* Name,double Travel)
            {
                const int Foot=Rig.FindBoneIndex(FName(Name));
                if(Foot==INDEX_NONE) return;
                const int Shin=Rig.GetParentIndex(Foot);
                if(Shin==INDEX_NONE) return;
                const int Leg=Rig.GetParentIndex(Shin);
                if(Leg==INDEX_NONE) return;
                const FVector Hip=Pose[Leg].GetLocation();
                const FVector Knee=Pose[Shin].GetLocation();
                const FVector Ankle=Pose[Foot].GetLocation();
                const FVector Upper=Knee-Hip, Lower=Ankle-Knee;
                const double A=Upper.Size(), B=Lower.Size();
                if(A<.01 || B<.01) return;
                const FVector To=Ankle-Hip+FVector::RightVector*Travel;
                const double D=FMath::Clamp(To.Size(),FMath::Abs(A-B)+.001,A+B-.001);
                const FVector Axis=To.GetSafeNormal();
                const FVector Bend=FVector::VectorPlaneProject(Upper,(Ankle-Hip).GetSafeNormal());
                const FVector Normal=FVector::VectorPlaneProject(Bend,Axis).GetSafeNormal();
                if(Normal.IsNearlyZero()) return;
                const double X=(A*A-B*B+D*D)/(2.*D);
                const FVector Joint=Axis*X+Normal*FMath::Sqrt(FMath::Max(0.,A*A-X*X));
                Pose[Leg].SetRotation(FQuat::FindBetweenVectors(Upper,Joint)*Pose[Leg].GetRotation());
                Pose[Shin].SetTranslation(Hip+Joint);
                Pose[Shin].SetRotation(FQuat::FindBetweenVectors(Lower,Axis*D-Joint)*Pose[Shin].GetRotation());
                Pose[Foot].SetTranslation(Hip+Axis*D);
            };
            if(FourFeet)
            {
                Plant(TEXT("FrontFootR"),FootTravel.X);
                Plant(TEXT("FrontFootL"),FootTravel.Y);
                Plant(TEXT("HindFootR"),FootTravel.Y);
                Plant(TEXT("HindFootL"),FootTravel.X);
            }
            else
            {
                Plant(TEXT("FootR"),FootTravel.X);
                Plant(TEXT("FootL"),FootTravel.Y);
            }
        }
    }
    Super::FinalizeBoneTransform();
}

void UCloverKnaveMesh::Advance(UWindbellHunt& Hunt,int Index,float Dt,const FVector& Here)
{
    using namespace Windbell;
    const auto& Site=Sites()[Index];
    auto& A=Hunt.Animals[Index];
    SetTell(Hunt,Index);
    Hurt=0;
    if(A.Fall>0)
    {
        Chosen=false;
        const float Age=KnaveFall-A.Fall;
        Sample(Fall,FMath::Min(54.f,Age*30),Dt,.09f);
        // Keep the point of impact, including the end of a leap. Only retire
        // the body after the shoulder, head and heels have come to rest.
        FVector Ground=GetComponentLocation();
        Ground.Z=Height(Ground.X,Ground.Y)-.6-35*FMath::SmoothStep(1.86f,KnaveFall,Age);
        SetWorldLocation(Ground);
        return;
    }

    const bool Selected=Hunt.Target==Index || Hunt.Solo==Index;
    if(Clock<0) Clock=FMath::Fmod(Index*1.71f,12.f);
    if(!Selected)
    {
        Clock=FMath::Fmod(Clock+Dt,12.f);
        const bool Back=Clock>=6;
        const float T=FMath::Fmod(Clock,6.f);
        const float Travel=FMath::Clamp((T-2.4f)*30/64,0.f,1.f);
        const float Turn=FMath::SmoothStep(5.f,6.f,T);
        const FVector Direction=FRotator(0,IdleYaw(Index),0).Vector();
        const FVector Destination=Site.P+Direction*(1.32*Site.Species().Size*(Back?1-Travel:Travel));
        // Freeze the patrol phase while selected. Resume from that same spot.
        A.Feet=Destination;
        const int Step=int(Travel*4);
        if(StepIndex>=0 && Step!=StepIndex && Step>0 && FVector::DistSquared2D(Here,A.Feet)<FMath::Square(1150.))
            Hunt.Cue(Index,ECue::Step);
        StepIndex=Step;
        A.Feet.Z=Height(A.Feet.X,A.Feet.Y);
        A.Yaw=FMath::FixedTurn(A.Yaw,float(IdleYaw(Index))-(Back?180.f:0.f)-180*Turn,Dt*370.f);
        if(T>=5) Sample(Pivot,(T-5)*30,Dt,.12f);
        else if(Travel>0 && Travel<1) Sample(Patrol,32*FMath::Fmod(Travel*2,1.f),Dt,.14f);
        else Sample(Watch,FMath::Fmod(Clock*30,120.f),Dt,.17f);
        OffsetWorld=FMath::VInterpConstantTo(OffsetWorld,FVector::ZeroVector,Dt,290.f);
    }
    else
    {
        if(!Chosen) Alternate=((Index+Hunt.Wins)%2)!=0;
        GuardClock=FMath::Fmod(GuardClock+Dt,1.6f);
        const bool Locked=A.Move.Live || A.Move.Fade>.13f;
        const FVector Aim=Locked?A.Move.Axis:(Here-A.Feet).GetSafeNormal2D();
        A.Yaw=FMath::FixedTurn(A.Yaw,float(Aim.Rotation().Yaw),Dt*480.f);
        // Contact is resolved by TickHunt before presentation.
        const float ToHit=Hunt.Counter;
        const bool Attacking=Hunt.EnemyHP && Hunt.Counter>0;
        const float FromHit=1.15f-ToHit;
        const bool Returning=Attacking && FromHit<.55f && (Current==Rake || Current==Scoop);
        if(Hunt.Solo==Index && A.Speed>5) Sample(Patrol,32*FMath::Fmod(A.Stride,1.f),Dt,.12f);
        else if(Attacking && (ToHit<=.6f || Returning))
        {
            if(!Returning && Frame>30 && (Current==Rake || Current==Scoop))
                Alternate=!Alternate;
            const float K=Returning?ContactFrame+30*FromHit:ContactFrame-30*FMath::Max(0.f,ToHit);
            Sample(Alternate?Scoop:Rake,K,Dt,.075f);
            // The boots leave the earth on 9 and 25. No travel during the
            // plant. Adapt the length of the jump to the actual stopping gap.
            const float Out=FMath::Clamp((K-9)/10,0.f,1.f);
            const float Back=FMath::Clamp((K-25)/8,0.f,1.f);
            const double Distance=FMath::Clamp(FVector::Dist2D(Locked?A.Move.AimPoint:Here,A.Feet)-67.,-38.,90.);
            OffsetWorld=Aim*Distance*(Out-Back);
        }
        else
        {
            Sample(Guard,GuardClock*30,Dt,.14f);
            OffsetWorld=FMath::VInterpConstantTo(OffsetWorld,FVector::ZeroVector,Dt,290.f);
        }
        if(A.Recoil>0)
        {
            const float U=1-A.Recoil/.32f;
            Hurt=FMath::SmoothStep(0.f,.24f,U)*(1-FMath::SmoothStep(.24f,1.f,U));
            if(Current==Rake || Current==Scoop) Hurt*=.46f;
        }
    }
    Chosen=Selected;
    const FVector Facing=FRotator(0,A.Yaw,0).Vector();
    FVector P=A.Feet+OffsetWorld;
    P.Z=Height(P.X,P.Y)-.6;
    if(A.Move.Major && A.Move.Live && A.Move.Left<.27f)
    {
        const double U=FMath::Clamp(1.-A.Move.Left/.27,0.,1.);
        P.Z+=4*U*(1-U)*13;
    }
    if(A.Move.Major && A.Move.Fade>0 && !A.Move.Hit)
        Hurt=FMath::Max(Hurt,.91f*FMath::Sin(float(UE_PI)*A.Move.Fade/.54f));
    const FVector Side=FVector::CrossProduct(FVector::UpVector,Facing);
    auto Grade=[&](FVector V)
    {
        return (Height(P.X+29*V.X,P.Y+29*V.Y)-Height(P.X-29*V.X,P.Y-29*V.Y))/58.;
    };
    const FVector Normal=(FVector::UpVector-Facing*Grade(Facing)-Side*Grade(Side)).GetSafeNormal();
    SetWorldLocationAndRotation(P,FRotationMatrix::MakeFromZY(Normal,Facing).ToQuat());
}
