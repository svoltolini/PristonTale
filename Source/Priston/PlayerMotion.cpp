#include "Mage.h"
#include "PristonPerf.h"
#include "PlayerClips.h"
#include "Windbell.h"
#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

void UMageMesh::BeginBasic()
{
    // Older wardrobes have only a single gesture. Never start a skill here.
    if(!bV2) { CastAge=0; bStarfall=false; }
}

void UMageMesh::PreviewBasic()
{
    if(Previewing()) return;
    bAlternate=!bAlternate;
    PreviewAge=0;
    BeginBasic();
}

void UMageMesh::StopPreview()
{
    if(Previewing() && !bV2) CastAge=1;
    PreviewAge=1;
    CombatWeight=0;
    bPositioned=false;
}

void UMageMesh::React()
{
    if(ReactAge>.31f && RecoverAge>1) ReactAge=0;
}

void UMageMesh::Recover()
{
    RecoverAge=0;
    ReactAge=CastAge=1;
    CombatWeight=0;
    bPositioned=false;
}

void UMageMesh::AnimatePlayer(float Dt,float Speed)
{
    PRISTON_PERF_SCOPE(AnimatePlayer);
    using namespace PlayerClips;
    Delta=Dt;
    PreviewAge=FMath::Min(1.f,PreviewAge+Dt);
    ReactAge=FMath::Min(1.f,ReactAge+Dt);
    RecoverAge=FMath::Min(2.f,RecoverAge+Dt);
    const auto* Hunt=Combat.Get();
    const bool Engaged=Hunt && (Hunt->EnemyHP || Hunt->Alert!=INDEX_NONE || Hunt->BasicAge<.8f);
    CombatWeight=FMath::FInterpTo(CombatWeight,Engaged || Previewing()?1.f:0.f,Dt,9);
    const auto* Owner=GetOwner();
    const FVector Here=Owner->GetActorLocation();
    const float Facing=Owner->GetActorRotation().Yaw;
    const float Distance=FVector::Dist2D(Here,PreviousPlace);
    const bool Reset=!bPositioned || Distance>FMath::Max(75.f,Dt*720.f);
    const float Angle=Reset?0.f:FMath::FindDeltaAngleDegrees(Heading,Facing);
    const float Inv=1.f/FMath::Max(Dt,.001f);
    if(Reset)
    {
        for(auto& Foot:Feet) { Foot.Locked=false; Foot.Grade=0; }
        Lean=Turn=Trail=0;
        Previous.Reset();
        Gait=0;
    }
    bPositioned=true;
    PreviousPlace=Here;
    Heading=Facing;
    Trail=FMath::FInterpTo(Trail,Turn,Dt,7);
    Turn=FMath::FInterpTo(Turn,FMath::Clamp(Angle*Inv/460.f,-1.f,1.f),Dt,14);
    const float Acceleration=(Speed-LastPace)*Inv;
    Lean=FMath::FInterpTo(Lean,FMath::Clamp(Acceleration/1650.f,-1.f,1.f),Dt,13);
    LastPace=Speed;
    int Next=Speed<(Gait?9:22)?0:bV2 && Speed>(Gait==3?425:447)?3:
        Speed>(Gait>=2?235:275)?2:1;
    // A sudden stop can cross both thresholds within two frames. Finish the
    // supporting stride at the actual ground delta until braking ends.
    if(bV2 && Next && Next<Gait && Acceleration<-720.f) Next=Gait;
    const bool Starting=Next && !Gait;
    if(Gait!=Next)
    {
        if(!Reset) Previous=GetComponentSpaceTransforms();
        LegFade=Starting?.105f:Next?.055f:.14f;
        if(Starting) Cycle=bNextRight?.5f:0;
        Gait=Next;
        Transition=0;
    }
    Transition+=Dt;
    ReadyTime=FMath::Fmod(ReadyTime+Dt,12.f);
    constexpr FInterval Clips[]={PlayerClips::Idle,PlayerClips::Walk,PlayerClips::Run,Sprint};
    constexpr float Length[]={1,152.f,385.f*19/30,481.25f*16/30};
    if(Gait)
    {
        // Cross every half-cycle exactly once, even through a hitch or loop wrap.
        const float End=Cycle+(Reset?Speed*Dt:Distance)/Length[Gait];
        for(int I=FMath::FloorToInt(2*Cycle)+(Starting?0:1);I<=FMath::FloorToInt(2*End);++I)
        {
            ContactSide=I%2;
            bNextRight=!ContactSide;
            ContactStrength=FMath::Clamp(Speed/385.f,.32f,1.25f);
            ++Footfalls;
        }
        Cycle=FMath::Frac(End);
    }
    SetPosition(Clips[Gait].Time(Gait?Cycle:FMath::Frac(ReadyTime/4)),false);
    float Charge=Lift;
    if(bV2 && Look==0)
    {
        const float Age=Previewing()?PreviewAge:Hunt && (Hunt->BasicVisible || Hunt->BasicConfirmed)?Hunt->BasicAge:1.f;
        Charge=FMath::Max(Charge,FMath::SmoothStep(0.f,.19f,Age)*(1-FMath::SmoothStep(.22f,.46f,Age)));
    }
    if(Radiance) Radiance->SetScalarParameterValue(TEXT("Charge"),Charge);
    PalmLight->SetIntensity(Charge*42000);
}

void UMageMesh::Layer(int First,int Last,float T,float Alpha,bool FullBody)
{
    if(Alpha<.001f || T<0 || T>=1) return;
    const FAnimExtractContext Sample((First+T*(Last-First))/30.,false);
    const auto& Rig=GetSkeletalMeshAsset()->GetRefSkeleton();
    const int From=Rig.FindBoneIndex(FullBody?TEXT("pelvis"):TEXT("spine"));
    auto& Bones=GetEditableComponentSpaceTransforms();
    if(!Bones.IsValidIndex(From)) return;
    const TArray<FTransform,TInlineAllocator<32>> Base(Bones);
    for(int I=From;I<Bones.Num();++I)
    {
        if(I!=From && !Rig.BoneIsChildOf(I,From)) continue;
        const int Parent=Rig.GetParentIndex(I);
        FTransform Key=Rig.GetRefBonePose()[I],Local;
        Sequence->GetBoneTransform(Key,FSkeletonPoseBoneIndex(I),Sample,false);
        Local.Blend(Base[I].GetRelativeTransform(Base[Parent]),Key,Alpha);
        Bones[I]=Local*Bones[Parent];
        Bones[I].NormalizeRotation();
    }
}

void UMageMesh::LayerActions()
{
    using namespace PlayerClips;
    auto Apply=[this](FInterval Clip,float T,float Weight,bool Full)
    { Layer(Clip.First,Clip.Last,T,Weight,Full); };
    const float Skill=CastAge/(bStarfall?.84f:.70f);
    if(bV2)
    {
        const auto* Hunt=Combat.Get();
        const float Age=Previewing()?PreviewAge:Hunt && (Hunt->BasicVisible || Hunt->BasicConfirmed)?Hunt->BasicAge:1.f;
        const bool Second=Previewing()?!bAlternate:Hunt && !(Hunt->Casts&1);
        const float Settle=Gait?0.f:FMath::SmoothStep(0.f,.115f,Transition);
        const float A=FMath::SmoothStep(0.f,.086f,Age)*(1-FMath::SmoothStep(.61f,.8f,Age));
        if(CombatWeight>0 && A<.999f)
            Apply(Ready,FMath::Frac(ReadyTime/3),CombatWeight*(1-A)*(Gait?.28f:Settle),!Gait);
        if(A>0)
        {
            const FInterval Clip=Second?BasicB:BasicA;
            Apply(Clip,Age/.8f,A*Settle,true);
            if(Settle<1) Apply(Clip,Age/.8f,A*(1-Settle),false);
        }
        const float Flinch=ReactAge*30/14;
        Apply(PlayerClips::React,Flinch,(1-.78f*A)*(Skill<1?.15f:.65f),false);
        Apply(PlayerClips::Recover,RecoverAge/1.1f,(1-FMath::SmoothStep(.58f,1.1f,RecoverAge))*
            (Gait?0.f:1.f),true);
    }
    if(bFocusRig && Combat.IsValid() && !Previewing())
    {
        const auto& B=Combat->Caster();
        const auto& C=B.Pose;
        const bool Step=B.StepEnd>B.Time;
        const bool Salute=B.Time-B.Induction<1 && !Gait && !Step && (C.Id<0 || C.Start<B.Induction);
        if(Step || C.Id>=0 || Salute)
        {
            const bool Bolt=C.Id==SunBell::Bellbolt;
            const double Phase=Salute?B.Time-B.Induction:Step?1-(B.StepEnd-B.Time)/.32:(B.Time-C.Start)*1000/SunBell::Info(C.Id).Action;
            const FVector Move=GetOwner()->GetActorRotation().UnrotateVector(B.StepTo-B.StepFrom);
            const int Direction=FMath::Abs(Move.X)>FMath::Abs(Move.Y)?(Move.X<0?18:5):Move.Y<0?19:20;
            static constexpr int PoseFor[]={0,1,2,3,4,7,8,9,7,10,11,12,7,13,14,7,15,16,17,7};
            static_assert(UE_ARRAY_COUNT(PoseFor)==SunBell::Count);
            const int Take=Salute?7:Step?Direction:Bolt?6:PoseFor[C.Id];
            const int First=395+31*Take;
            const float Weight=FMath::SmoothStep(0.,.08,Phase)*(1-FMath::SmoothStep(.81,1.,Phase));
            if(Bolt && !Step && !Salute && B.Sun!=2) Apply(C.Serial%2?BasicA:BasicB,Phase,Weight,!Gait);
            else Layer(First,First+30,Phase,Weight,!Gait || Step);
        }
    }
    Apply(PlayerClips::Cast,Skill,FMath::SmoothStep(0.f,.12f,Skill)*(1-FMath::SmoothStep(.75f,1.f,Skill)),false);
}

void UMageMesh::PlantFeet()
{
    auto& Bones=GetEditableComponentSpaceTransforms();
    const auto& Rig=GetSkeletalMeshAsset()->GetRefSkeleton();
    const FTransform ToWorld=GetComponentTransform();
    // The pose faces +Y locally. The chest catches the head and the hem trails.
    auto Bend=[&](FName Name,double Pitch,double Yaw,double Roll)
    {
        const int Joint=Rig.FindBoneIndex(Name);
        if(!Bones.IsValidIndex(Joint)) return;
        const FVector Pivot=Bones[Joint].GetLocation();
        const FQuat Q=FRotator(Pitch,Yaw,Roll).Quaternion();
        for(int I=Joint;I<Bones.Num();++I)
        {
            if(I!=Joint && !Rig.BoneIsChildOf(I,Joint)) continue;
            Bones[I].SetTranslation(Pivot+Q.RotateVector(Bones[I].GetLocation()-Pivot));
            Bones[I].SetRotation((Q*Bones[I].GetRotation()).GetNormalized());
        }
    };
    if(bFocusRig && Combat.IsValid() && !Previewing())
    {
        const auto& Spell=Combat->Caster();
        if(Spell.Pose.Id==SunBell::DivineRays)
        {
            // The Varinha strip has one hand joint. Turn the palm in to cup the
            // crystal during the hold and fold it away on the downstroke.
            const double Age=Spell.Time-Spell.Pose.Start;
            const double Cup=FMath::SmoothStep(.02,.29,Age)*(1-FMath::SmoothStep(.42,.52,Age));
            Bend(TEXT("hand_l"),-17*Cup,-12*Cup,32*Cup);
        }
    }
    if(FMath::Abs(Lean)+FMath::Abs(Turn)+FMath::Abs(Trail)>.012f)
    {
        Bend(TEXT("spine"),-4*Turn,8*Turn,5*Lean);
        Bend(TEXT("head"),0,6*Turn,0);
        Bend(TEXT("cloak"),2*Trail,-12*Trail,-4*Lean);
        Bend(TEXT("hem"),0,-9*Trail,-3*Lean);
    }
    if(!IsInGameThread() || !GetWorld()) return;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(PristonBoot),false,GetOwner());
    for(int I=0;I<2;++I)
    {
        auto& Foot=Feet[I];
        if(!Bones.IsValidIndex(Foot.Bone)) continue;
        const int Knee=Rig.GetParentIndex(Foot.Bone);
        if(!Bones.IsValidIndex(Knee)) continue;
        const int Hip=Rig.GetParentIndex(Knee);
        if(!Bones.IsValidIndex(Hip)) continue;
        FTransform& Boot=Bones[Foot.Bone];
        const FVector Ankle=Boot.GetLocation();
        const FVector World=ToWorld.TransformPosition(Ankle);
        FVector Goal=World;
        const float Phase=FMath::Frac(Cycle+.5f*I);
        const float Stance=Gait==3?.25f:Gait==2?.29f:.54f;
        const float U=Phase/Stance;
        const bool Plant=Gait && U>=.14f && U<.81f;
        if(Plant)
        {
            if(!Foot.Locked || FVector::Dist2D(World,Foot.Anchor)>22) Foot.Anchor=World;
            const float Fade=1-FMath::SmoothStep(.59f,.81f,U);
            Goal+=((Foot.Anchor-World)*FVector(1,1,0)).GetClampedToMaxSize(14)*Fade;
        }
        Foot.Locked=Plant;
        FHitResult Hit;
        const FVector Base(Goal.X,Goal.Y,ToWorld.GetLocation().Z);
        const FVector Up=FVector::UpVector;
        const bool Ground=GetWorld()->LineTraceSingleByChannel(Hit,Base+Up*30,Base-Up*38,ECC_Visibility,Query)
            && Hit.ImpactNormal.Z>.65 && FMath::Abs(Hit.ImpactPoint.Z-Base.Z)<22;
        const float Grade=Ground?Hit.ImpactPoint.Z-Base.Z:0;
        Foot.Grade=FMath::FInterpTo(Foot.Grade,Grade,Delta,22);
        const float Support=Gait?1-FMath::SmoothStep(.68f,1.24f,U)+FMath::SmoothStep(.87f,1.f,Phase):1;
        Goal.Z+=FMath::Lerp(Foot.Grade,Grade,Support);
        if(Plant && Ground)
        {
            const float Flat=FMath::SmoothStep(.14f,.22f,U)*(1-FMath::SmoothStep(.59f,.81f,U));
            Goal.Z=FMath::Lerp(Goal.Z,Hit.ImpactPoint.Z+Foot.Height,Flat);
        }
        if(Ground && Support>.01f)
        {
            const FVector Normal=ToWorld.InverseTransformVectorNoScale(Hit.ImpactNormal);
            const FQuat Slope=FQuat::FindBetweenNormals(Up,FMath::Lerp(Up,Normal,Support*.80).GetSafeNormal());
            Boot.SetRotation((Slope*Boot.GetRotation()).GetNormalized());
        }
        const FVector Aim=ToWorld.InverseTransformPosition(Goal);
        if((Aim-Ankle).IsNearlyZero(.02)) continue;
        // Analytic two-link correction in component space, retaining the animated
        // bend plane and boot roll. No root motion, capsule or nav changes.
        const FVector A=Bones[Hip].GetLocation(),B=Bones[Knee].GetLocation();
        // A blended knee can momentarily shorten the chain. Use rest lengths.
        const double L=Foot.Upper,R=Foot.Lower;
        if(L<1 || R<1) continue;
        const FVector Axis=(Aim-A).GetSafeNormal();
        const double D=FMath::Clamp((Aim-A).Length(),FMath::Abs(L-R)+.04,L+R-.035);
        const double X=(L*L-R*R+D*D)/(2*D);
        FVector Pole=FVector::VectorPlaneProject(B-A,Axis).GetSafeNormal();
        if(Pole.IsNearlyZero() || Pole.Y<0) Pole=FVector::VectorPlaneProject(FVector::RightVector,Axis).GetSafeNormal();
        const FVector Joint=A+Axis*X+Pole*FMath::Sqrt(FMath::Max(0.,L*L-X*X));
        const FVector End=A+Axis*D;
        Bones[Hip].SetRotation((FQuat::FindBetweenVectors(B-A,Joint-A)*Bones[Hip].GetRotation()).GetNormalized());
        Bones[Knee].SetTranslation(Joint);
        Bones[Knee].SetRotation((FQuat::FindBetweenVectors(Ankle-B,End-Joint)*Bones[Knee].GetRotation()).GetNormalized());
        Boot.SetTranslation(End);
    }
}
