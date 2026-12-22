#include "Windbell.h"
#include "PristonPerf.h"
#include "CloverKnave.h"
#include "DenLayout.h"
#include "MarketSquare.h"
#include "Facets.h"
#include "Engine/GameInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

using namespace MarketArt;

namespace
{
USkeletalMeshComponent* SpawnMonster(AActor& Owner,int Kind)
{
    auto* Body=LoadObject<USkeletalMesh>(nullptr,*Windbell::ModelPath(Kind,TEXT("SK")));
    auto* Clip=LoadObject<UAnimSequence>(nullptr,*Windbell::ModelPath(Kind,TEXT("A")));
    if(!Body || !Clip || Body->GetSkeleton()!=Clip->GetSkeleton()) return nullptr;
    const bool Refined=Kind==Windbell::CloverKnave && Windbell::HasKnaveMotion();
    const bool Version2=FMath::Abs(Clip->GetPlayLength()*Den::Rate-Den::Fall.Start-Den::Fall.Length)<.1f;
    USkeletalMeshComponent* Model=nullptr;
    if(Refined) Model=NewObject<UCloverKnaveMesh>(&Owner,NAME_None,RF_Transient);
    else if(Version2) Model=NewObject<UDenMesh>(&Owner,NAME_None,RF_Transient);
    else Model=NewObject<USkeletalMeshComponent>(&Owner,NAME_None,RF_Transient);
    Model->VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
    Model->SetupAttachment(Owner.GetRootComponent());
    Model->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Model->SetCanEverAffectNavigation(false);
    Model->SetSkeletalMeshAsset(Body);
    if(auto* Meadow=Cast<AMarketSquare>(&Owner))
        for(int Slot=0;Slot<Model->GetNumMaterials();++Slot)
            if(auto* Material=Model->GetMaterial(Slot)) Model->SetMaterial(Slot,Meadow->ClimateMaterial(Material));
    Model->SetRelativeScale3D(V(.01*Windbell::Roster[Kind-1].Size));
    Model->SetVisibility(false);
    Model->RegisterComponent();
    Model->SetAnimationMode(EAnimationMode::AnimationSingleNode);
    Model->SetAnimation(Clip);
    if(auto* DenBody=Cast<UDenMesh>(Model)) DenBody->Sequence=Clip;
    Model->SetPlayRate(0);
    return Model;
}

// Markers in bell_thief.py at 30 fps. Seeking keeps the claw, hit and recovery
// on the hunt clock even while a menu is open or a frame takes longer.
void PoseBellThief(USkeletalMeshComponent& Model,const Windbell::FAnimal& A,
                   float Time,bool Fighting,float Strike,float Counter)
{
    float Frame=30*FMath::Fmod(Time,4.f);
    if(A.Fall>0) Frame=193+30*(.9f-A.Fall);
    else if(Fighting)
    {
        Frame=0;
        if(A.Contact>0) Frame=166+16*(1-A.Contact/.26f);
        else if(Counter>0 && Counter<.46f) Frame=146+20*(1-Counter/.46f);
        else if(Strike>.42f) Frame=183+9*FMath::Clamp((.72f-Strike)/.30f,0.f,1.f);
    }
    else if(A.Speed>1) Frame=121+24*FMath::Fmod(A.Stride,1.f);
    Model.SetPosition(Frame/30.f,false);
}

// Frame ranges match vale_rig.py. The contact pose is frame 20 of the
// strike or cast. A projectile leaves the crest before its timer runs out.
float MonsterFrame(const Windbell::FAnimal& A,float Time,bool Fighting,float Attack)
{
    if(A.Fall>0) return 203+30*(1-A.Fall);
    if(Fighting)
    {
        if(A.Casting && A.Missile>0)
            return 173+16*(1-A.Missile/UWindbellHunt::TravelTime);
        if(!A.Casting && A.Contact>0) return 136+16*(1-A.Contact/.26f);
        if(A.Casting && Attack>UWindbellHunt::TravelTime)
            return 153+20*FMath::Clamp(1-(Attack-UWindbellHunt::TravelTime)/.52f,0.f,1.f);
        if(!A.Casting && Attack>0 && Attack<.49f) return 116+20*(1-Attack/.49f);
    }
    if(A.Recoil>0) return 190+12*(1-FMath::Min(A.Recoil/.40f,1.f));
    if(A.Speed>2) return 91+24*FMath::Fmod(A.Stride,1.f);
    return 30*FMath::Fmod(Time,3.f);
}

void Plant(FFacets& M,int K)
{
    for(int I=0;I<12;++I)
    {
        const double H=(K==Windbell::Rush?88:54)+I%4*7;
        M.Frame=FTransform(FRotator(0,I*137.5,0),V::ZeroVector);
        M.Beam(V::ZeroVector,V(22,0,H),3,Dye(0x377035));
        M.Gem(V(21,0,H),V(7,7,K==Windbell::Rush?16:7),K==Windbell::Rush?Dye(0xf8efd4):Dye(0xd58ae1));
        M.Frame=FTransform(FRotator(39,I*137.5,0),V(0,0,8));
        M.Gem(V(32,0,0),V(28,9,4),Dye(I%2?0xa5cc4d:0x26834c));
    }
}
}


void Windbell::Populate(AActor& Owner,UMaterialInterface* Paint)
{
    auto* Hunt=Owner.GetGameInstance()->GetSubsystem<UWindbellHunt>();
    Hunt->Models.Reset();
    Hunt->PrepareMagic(Owner,Paint);
    for(int I=0;I<Sites().Num();++I)
    {
        const FSite& Site=Sites()[I];
        if(!Site.Plant())
        {
            auto* Model=InRoster(Site.Kind)?SpawnMonster(Owner,Site.Kind):nullptr;
            Hunt->Models.Add(Model);
            if(!Model) Hunt->Cooldown[I]=MAX_flt;
            continue;
        }
        FFacets Body;
        Plant(Body,Site.Kind);
        auto* Component=NewObject<UProceduralMeshComponent>(&Owner,NAME_None,RF_Transient);
        Component->SetupAttachment(Owner.GetRootComponent());
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetRelativeLocation(Site.P);
        Body.Upload(Component,Paint,true,true);
        Component->RegisterComponent();
        Hunt->Models.Add(Component);
    }
}

void UWindbellHunt::UpdateModels(float Dt,const FVector& Here,float Now)
{
    PRISTON_PERF_SCOPE(UpdateModels);
    using namespace Windbell;
    // Predict crossings over the next quarter second. A symmetric correction
    // keeps each pair on its own side. Relax only over live slots and blend
    // back to the exact authored ring when clear.
    for(int P=0;P<Packs.Num();++P)
    {
        const FPack& Group=Packs[P];
        if(!Group.Alive || FVector::DistSquared2D(Here,Clearings[P].Centre())>FMath::Square(6800.)) continue;
        FVector Lane[PackLimit];
        const double Room=Roster[Clearings[P].Kind-1].Size*.88;
        for(int J=0;J<Group.Size;++J)
        {
            auto& A=Animals[Group.First+J];
            Lane[J]=A.Move.Live?A.Lane:A.Lane*(1.-FMath::Clamp(Dt*6.,0.,1.));
        }
        for(int Pass=0;Pass<4;++Pass)
        for(int J=0;J<Group.Size;++J)
        for(int K=0;K<J;++K)
        {
            if(!Available(Group.First+J) || !Available(Group.First+K)) continue;
            const auto& A=Animals[Group.First+J];
            const auto& B=Animals[Group.First+K];
            const FVector D=(A.Feet+Lane[J]-B.Feet-Lane[K])*FVector(1,1,0);
            if(D.SizeSquared()>FMath::Square(Room+173)) continue;
            const FVector Velo=A.Velocity-B.Velocity;
            const double Ahead=Pass?0.:FMath::Clamp(-(D|Velo)/FMath::Max(1.,Velo.SizeSquared()),0.,.24);
            FVector Cross=D+Velo*Ahead;
            const double Gap=Cross.Size2D();
            if(Gap>=Room) continue;
            if(Gap<1.) Cross=FVector::CrossProduct(FVector::UpVector,Velo);
            if(Cross.IsNearlyZero()) Cross=FVector::RightVector;
            const FVector Shift=Cross.GetSafeNormal2D()*((Room-Gap)*(Ahead>0?.15:.5));
            if(!A.Move.Live) Lane[J]+=Shift*(B.Move.Live?2.:1.);
            if(!B.Move.Live) Lane[K]-=Shift*(A.Move.Live?2.:1.);
        }
        for(int J=0;J<Group.Size;++J)
        {
            auto& A=Animals[Group.First+J];
            if(A.Move.Live) continue;
            A.Lane=FMath::VInterpConstantTo(A.Lane,Lane[J].GetClampedToMaxSize(Room*.66),Dt,225.f);
        }
    }
    for(int I=0;I<Models.Num();++I)
    {
        auto* Model=Models[I].Get();
        if(!Model) continue;
        const auto& Site=Sites()[I];
        auto& A=Animals[I];
        const double D=FVector::Dist2D(A.Feet,Here);

        const bool Visible=(Available(I) || A.Fall>0) && D<5600.;
        if(Model->IsVisible()!=Visible)
        {
            if(auto* DenBody=Cast<UDenMesh>(Model)) DenBody->ResetPoseClock();
            Model->SetVisibility(Visible,true);
        }
        if(!Visible || Site.Plant()) continue;
        if(auto* Knave=Cast<UCloverKnaveMesh>(Model))
        {
            Knave->Advance(*this,I,Dt,Here);
            continue;
        }
        if(auto* DenBody=Cast<UDenMesh>(Model))
        {
            DenBody->AdvanceAnimal(*this,I,Dt,Here);
            continue;
        }
        auto& Mesh=*CastChecked<USkeletalMeshComponent>(Model);
        const bool Thief=Site.Kind==BellThief;
        if(A.Fall>0)
        {
            // Interrupting a leap must still leave the body resting on the slope.
            V Landing=Model->GetComponentLocation();
            Landing.Z=FMath::FInterpConstantTo(Landing.Z,Height(Landing.X,Landing.Y)-.7,Dt,180.);
            Model->SetWorldLocation(Landing);
            if(Thief) PoseBellThief(Mesh,A,Now,false,0,0);
            else Mesh.SetPosition(MonsterFrame(A,Now,false,0)/30.f,false);
            continue;
        }
        const bool Group=Site.Pack!=INDEX_NONE;
        const bool Fighting=(Group?Packs[Site.Pack].Alert:(Target==I || Solo==I)) && D<=Site.Range();
        const float Time=Now+I*1.739f;
        const float Bite=Group?A.Bite:Counter;
        const V Face=(Here-A.Feet).GetSafeNormal2D();
        if(!Group && I!=Solo)
        {
            const float Cycle=7.3f+.47f*(I%7);
            const float Visit=FMath::Fmod(Time,2*Cycle);
            const float Span=Site.Kind==Rare?2.25f:1.35f;
            const float Along=FMath::SmoothStep(0.f,Span,FMath::Fmod(Visit,Cycle));
            const V Axis=FRotator(0,IdleYaw(I),0).Vector();
            const V Goal=Site.P+Axis*(Visit<Cycle?Along:1.f-Along)*double(Thief?148:Site.Kind==Rare?228:132);
            const V Step=Target==I?V::ZeroVector:((Goal-A.Feet)*V(1,1,0)).GetClampedToMaxSize(Dt*132.);
            A.Feet+=Step;
            A.Feet.Z=Height(A.Feet.X,A.Feet.Y);
            A.Speed=Step.Size()/FMath::Max(Dt,.001f);
            A.Stride+=Step.Size()/(Thief?74.:Site.Species().Size*.68);
            const float Yaw=Target==I?Face.Rotation().Yaw:
                IdleYaw(I)+(Visit>=Cycle?180.:0.)+FMath::Sin(Time*.81f)*9.;
            A.Yaw=FMath::FixedTurn(A.Yaw,Yaw,Dt*(Site.Kind==Rare?195.f:420.f));
        }
        const float Lunge=!Fighting || A.Casting?0.f:A.Contact>0?FMath::SmoothStep(0.f,.26f,A.Contact):
            Bite>0?1-FMath::SmoothStep(0.f,.29f,Bite):0.f;
        const double Reach=FMath::Clamp(D-FMath::Max(85.,Site.Species().Size*.68),0.,153.);
        const float Kick=FMath::Sin(UE_PI*FMath::Sqrt(1-A.Recoil/.53f));
        const V Forward=FRotator(0,A.Yaw,0).Vector();
        const double Tilt=FMath::RadiansToDegrees(FMath::Atan2(
            Height(A.Feet.X+Forward.X*29,A.Feet.Y+Forward.Y*29)-Height(A.Feet.X-Forward.X*29,A.Feet.Y-Forward.Y*29),58.));
        V Spot=A.Feet+Face*(Lunge*Reach-Kick*(Group?25:7));
        Spot.Z=Height(Spot.X,Spot.Y)-.7+26*Lunge*(1-Lunge)+(Group?Kick*9:0);
        Model->SetWorldLocationAndRotation(Spot,FRotator(Tilt,A.Yaw,0).Quaternion()*FRotator(0,-90,0).Quaternion());
        if(Thief) PoseBellThief(Mesh,A,Time,Fighting,Strike,Counter);
        else Mesh.SetPosition(MonsterFrame(A,Time,Fighting,Bite)/30.f,false);
    }
}
