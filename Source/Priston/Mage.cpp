#include "Mage.h"
#include "PlayerClips.h"
#include "Facets.h"
#include "PlayerClasses.h"
#include "Waylight.h"
#include "Windbell.h"
#include "Engine/GameInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/PointLightComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/PackageName.h"

namespace
{
using namespace MarketArt;

// Like the residents, resolve only installed wardrobe packages. No hard
// references to the local library in maps, Blueprints or public cooks.
template<typename T>
T* Wardrobe(const TCHAR* Relative)
{
    const FString Path=FString(TEXT("/Game/Fantacy_NPC/"))+Relative;
    if(!FPackageName::DoesPackageExist(Path)) return nullptr;
    return LoadObject<T>(nullptr,*(Path+TEXT(".")+FPackageName::GetShortName(Path)));
}

void MakeOrrery(FFacets& Frame,FFacets& Stone)
{
    const C Brass=Dye(0xb78549), Gold=Dye(0xecc985), Burnished=Dye(0x79502d);
    // Three fine brass hoops and a graduated meridian around a blue stone.
    auto Hoop=[&](V Axis,double R,double Gauge,C Tint)
    {
        V A,B;
        Axis.GetSafeNormal().FindBestAxisVectors(A,B);
        constexpr int Count=64, Sides=8;
        const int Start=Frame.Points.Num();
        for(int I=0;I<Count;++I)
        {
            const double T=2.*UE_DOUBLE_PI*I/Count;
            const V Radial=A*FMath::Cos(T)+B*FMath::Sin(T);
            for(int J=0;J<Sides;++J)
            {
                const double U=2.*UE_DOUBLE_PI*J/Sides;
                const V N=Radial*FMath::Cos(U)+Axis.GetSafeNormal()*FMath::Sin(U);
                Frame.Vertex(Radial*R+N*Gauge,N,Tint);
                const int L=Start+I*Sides,H=Start+(I+1)%Count*Sides,K=(J+1)%Sides;
                Frame.Indices.Append({L+J,L+K,H+J,L+K,H+K,H+J});
            }
        }
    };
    Hoop(V(1,0,0),9.3,.46,Brass);
    Hoop(V(1,0,0),8.34,.17,Gold);
    Hoop(V(.2,1,.14),7.6,.35,Gold);
    Hoop(V(0,-.38,1),8.72,.29,Burnished);
    for(int I=0;I<24;++I)
    {
        const V Ray=V(0,1,0).RotateAngleAxis(15.*I,V(1,0,0));
        Frame.Beam(Ray*8.25,Ray*(I%6 ? 9.4 : 10.3),I%6 ? .28 : .67,Gold);
        if(!(I%6)) Frame.Gem(Ray*10.3,V(.89),Gold,10);
    }
    // Alternate pale and deep cuts so the gem keeps its facets in sunlight.
    for(int I=0;I<8;++I)
    {
        auto Cut=[](int K)
        {
            const double T=K*UE_DOUBLE_PI/4.;
            return V(3.65*FMath::Cos(T),3.65*FMath::Sin(T),0);
        };
        const V A=Cut(I),B=Cut(I+1);
        const V Ridge(0,0,1.1),Tip(0,0,6.4);
        Stone.Face(A+Ridge,B+Ridge,Tip,Dye(I%2?0x46deff:0x2393df));
        Stone.Quad(A-Ridge,B-Ridge,B+Ridge,A+Ridge,Dye(I%3?0x3ac7f3:0x92ffff));
        Stone.Face(B-Ridge,A-Ridge,-Tip,Dye(I%2?0x1257ad:0x207fcd));
    }
    for(int I=0;I<9;++I)
    {
        const double T=2.4*I;
        Stone.Gem(V(5.7*FMath::Cos(T),5.7*FMath::Sin(T),5.3*FMath::Sin(3*T)),
            V(.18+.12*(I%3)),Dye(0xc0f5ff),7);
    }
}

// Cut a long travelling mantle from one fluted surface. The two sides,
// brass binding and stitches all follow the same shoulder and hem curves.
void MakeMantle(FFacets& Cloth)
{
    auto Sheet=[](double U,double T)
    {
        const double Pleat=FMath::Cos(13.*U+.55*T)+.39*FMath::Cos(21.*U-1.4*T);
        return V(-17.-14.*T+U*U*(14.+4.*T)+(1.3+2.*T)*Pleat,
                 U*(21.+13.*T),-T*(103.-11.*U*U+1.4*Pleat)-5.*U*U);
    };
    auto Normal=[&](double U,double T)
    {
        return ((Sheet(U+.001,T)-Sheet(U-.001,T))^(Sheet(U,T+.001)-Sheet(U,T-.001))).GetSafeNormal();
    };
    const C Wool=Dye(0x1e2c42), Lining=Dye(0x302635), Thread=Dye(0x976c3e), Border=Dye(0x274459);
    for(int S:{1,-1})
    {
        constexpr int Across=64, Down=24;
        for(int J=0;J<Down;++J)
        {
            const double T=double(J)/Down,H=double(J+1)/Down;
            for(int I=0;I<Across;++I)
            {
                const double U=2.*I/Across-1.,W=2.*(I+1)/Across-1.;
                const C DyeLot=S<0?Lining:(J==Down-2 || !I || I==Across-1?Border:Wool);
                const V A=Sheet(U,T),B=Sheet(W,T),D=Sheet(W,H),E=Sheet(U,H);
                if(S>0) Cloth.RoundQuad(A,B,D,E,DyeLot,Normal(U,T),Normal(W,T),Normal(W,H),Normal(U,H));
                else Cloth.Quad(E,D,B,A,DyeLot);
            }
        }
    }
    for(int S:{-1,1})
        for(int I=0;I<24;++I)
            Cloth.Beam(Sheet(S,I/24.),Sheet(S,(I+1)/24.),.57,Thread);
    for(double T:{.916,.965,.998})
        for(int I=-32;I<32;++I)
            Cloth.Beam(Sheet(I/32.,T),Sheet((I+1)/32.,T),T>.99?.81:.46,Thread);
    // The stitched directions on the back echo the Starwater compass.
    for(int I=0;I<8;++I)
    {
        const double A=I*UE_DOUBLE_PI/4., R=I%2 ? 8. : 13.;
        for(int Side:{-1,1})
        {
            V Last;
            for(int J=0;J<=10;++J)
            {
                const double F=J*.1, X=R*F, Y=Side*2.6*(1.-F);
                const double U=(X*FMath::Cos(A)-Y*FMath::Sin(A))/26.;
                const double T=.356+(X*FMath::Sin(A)+Y*FMath::Cos(A))/103.;
                const V P=Sheet(U,T)+Normal(U,T)*.24;
                if(J) Cloth.Beam(Last,P,.44,Thread);
                Last=P;
            }
        }
    }
}
}

void UMageMesh::Equip(UMaterialInterface* Paint)
{
    // The mesh already follows movement. Also wait for the traveller to set
    // this frame's position before evaluating the paused sequence.
    AddTickPrerequisiteActor(GetOwner());
    bool UseModels=true;
#if !UE_BUILD_SHIPPING
    UseModels=!FParse::Param(FCommandLine::Get(),TEXT("BaseCast"));
#endif
    auto* Session=GetWorld()->GetGameInstance()->GetSubsystem<UWaylightSession>();
    // A partial wardrobe may be missing the last chosen character. Do not
    // write the substitute back to the player's on-disk preference.
    if(UseModels)
    {
        const int Preferred=Session->PlayerLook;
        bool Ready=SelectLook(Preferred);
        if(!Ready && Preferred!=PristonClasses::Cleric) Ready=SelectLook(PristonClasses::Cleric);
        for(int I=0;!Ready && I<PristonClasses::Count;++I)
            if(I!=Preferred && I!=PristonClasses::Cleric) Ready=SelectLook(I);
        if(Ready)
        {
            Session->PlayerLook=Look;
            AddFill();
            return;
        }
    }
    auto* Body=UseModels ? Wardrobe<USkeletalMesh>(TEXT("Mesh/Male/Presets/SKM_Preset_Male_24")) : nullptr;
    if(Body)
    {
        Idle=Wardrobe<UAnimSequence>(TEXT("Demo/Animations/Male/A_MM_Idle"));
        Walk=Wardrobe<UAnimSequence>(TEXT("Demo/Animations/Male/A_MM_Walk_Fwd"));
        Run=Wardrobe<UAnimSequence>(TEXT("Demo/Animations/Male/A_MM_Run_Fwd"));
        for(auto* Clip:{Idle.Get(),Walk.Get(),Run.Get()})
            if(!Clip || Clip->GetSkeleton()!=Body->GetSkeleton()) Idle=nullptr;
    }
    if(Idle)
    {
        SetSkeletalMeshAsset(Body);
        SetRelativeLocationAndRotation(FVector(0,0,-94),FRotator(0,-90,0));
        SetCollisionEnabled(ECollisionEnabled::NoCollision);
        SetCanEverAffectNavigation(false);
        SetLightingChannels(true,false,true);
        // The hood is down so the face remains visible in conversations.
        auto Replace=[&](const TCHAR* Name,const TCHAR* Path)
        {
            for(int I=0;I<GetNumMaterials();++I)
                if(GetMaterial(I) && GetMaterial(I)->GetName()==Name)
                    if(auto* Dye=Wardrobe<UMaterialInterface>(Path)) SetMaterial(I,Dye);
        };
        Replace(TEXT("MI_Hood_Opened_Bordo"),TEXT("Materials/Head_Modul/Hood_Opened/MI_Hood_Opened_Blue"));
        Replace(TEXT("MI_Belt_Bordo"),TEXT("Materials/Cloth/Belt/MI_Belt_Blue"));
        Playing=Idle;
        PlayAnimation(Idle,true);
    }
    if(!Paint) return;
    auto Part=[&](FName Name)
    {
        auto* Mesh=NewObject<UProceduralMeshComponent>(GetOwner(),Name,RF_Transient);
        Mesh->SetupAttachment(GetOwner()->GetRootComponent());
        Mesh->SetLightingChannels(true,false,true);
        Mesh->SetCanEverAffectNavigation(false);
        Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh->RegisterComponent();
        return Mesh;
    };
    Orrery=Part(TEXT("Meridians"));
    Light=Part(TEXT("Waystone"));
    FFacets Frame,Stone;
    MakeOrrery(Frame,Stone);
    Frame.Upload(Orrery,Paint,true,true);
    Radiance=UMaterialInstanceDynamic::Create(Paint,this);
    Stone.Upload(Light,Radiance,false);
    AddPalmLight(Orrery);
    Mantle=Part(TEXT("Mantle"));
    FFacets Wool;
    MakeMantle(Wool);
    Wool.Upload(Mantle,Paint,true,true);
    if(Idle) AddFill();
}

void UMageMesh::AddPalmLight(USceneComponent* Parent,FName Socket)
{
    PalmLight=NewObject<UPointLightComponent>(GetOwner(),NAME_None,RF_Transient);
    PalmLight->SetupAttachment(Parent,Socket);
    PalmLight->SetAbsolute(false,false,true);
    PalmLight->SetLightingChannels(false,false,true);
    PalmLight->SetCastShadows(false);
    PalmLight->SetUseInverseSquaredFalloff(false);
    PalmLight->SetLightFalloffExponent(2);
    PalmLight->SetAttenuationRadius(56);
    PalmLight->SetLightColor(Dye(0x69caff));
    PalmLight->SetIntensity(18000);
    PalmLight->RegisterComponent();
}

void UMageMesh::AddFill()
{
    // A small fill on channel 2 lifts the face in shadow without affecting
    // the town, other people, or the player's visibility to click traces.
    for(int Side:{1,-1})
    {
        auto* Fill=NewObject<UPointLightComponent>(GetOwner(),NAME_None,RF_Transient);
        Fill->SetupAttachment(GetOwner()->GetRootComponent());
        Fill->SetRelativeLocation(Side>0 ? FVector(134,-53,74) : FVector(-115,76,143));
        if(Side<0) ShoulderLight=Fill;
        Fill->SetLightingChannels(false,false,true);
        Fill->SetCastShadows(false);
        Fill->SetUseInverseSquaredFalloff(false);
        Fill->SetLightFalloffExponent(2);
        Fill->SetAttenuationRadius(284);
        Fill->SetSpecularScale(.15f);
        Fill->SetIntensity(Side>0?74800:39300);
        Fill->SetLightColor(Dye(Side>0?0xffe6cc:0xb9d2ff));
        Fill->RegisterComponent();
    }
}

void UMageMesh::StreetFill(float Level)
{
    // The existing blue light catches the shoulder opposite the warm key.
    // Channel 2 keeps this off the paving and neighbouring faces.
    if(auto* LightOnBack=ShoulderLight.Get())
    {
        const float Value=39300.f+106000.f*FMath::Clamp(Level,0.f,1.f);
        if(!FMath::IsNearlyEqual(LightOnBack->Intensity,Value,85.f)) LightOnBack->SetIntensity(Value);
    }
}

void UMageMesh::Advance(float Dt,float Speed)
{
    Time+=Dt;
    CastAge=FMath::Min(1.f,CastAge+Dt);
    Lift=FMath::SmoothStep(0.f,.22f,CastAge)*(1-FMath::SmoothStep(.29f,.67f,CastAge));
    if(bStarfall) Lift=FMath::SmoothStep(0.f,.32f,CastAge)*(1-FMath::SmoothStep(.45f,.84f,CastAge));
    Motion=FMath::FInterpTo(Motion,Speed/385.f,Dt,8);
    if(Sequence)
    {
#if !UE_BUILD_SHIPPING
        const double Start=FPlatformTime::Seconds();
#endif
        AnimatePlayer(Dt,Speed);
#if !UE_BUILD_SHIPPING
        AdvanceUs=(FPlatformTime::Seconds()-Start)*1e6;
#endif
        return;
    }
    // Optional wardrobe and procedural Mage use the original length estimates.
    if(Speed>12)
    {
        const float Next=Cycle+Dt*Speed/(Speed<250?152.f:244.f);
        if(int(Next*2)!=int(Cycle*2))
        {
            ++Footfalls;
            ContactSide=Footfalls%2;
            ContactStrength=FMath::Min(Speed/385.f,1.25f);
        }
        Cycle=FMath::Frac(Next);
    }
    if(!Idle)
    {
        if(Mantle) Mantle->SetRelativeLocationAndRotation(FVector(0,0,51),FRotator(-18*Motion,0,0));
        if(SpellArm)
        {
            SpellArm->SetRelativeRotation(FRotator(29*Lift,0,0));
            ShowFocus(SpellArm->GetRelativeTransform().TransformPosition(FVector(31,-13,-21)));
        }
        return;
    }
    // Hysteresis avoids repeated transitions on corners. Keep the step
    // phase over a Shift change and crossfade from the last displayed pose.
    auto* Next=Speed<(Playing==Idle?22:9) ? Idle.Get() : Speed>(Playing==Run?235:275) ? Run.Get() : Walk.Get();
    if(Playing!=Next)
    {
        const float Phase=Next==Idle || Playing==Idle ? 0 : GetPosition()/Playing->GetPlayLength();
        Previous=GetComponentSpaceTransforms();
        Transition=0;
        Playing=Next;
        SetAnimation(Playing);
        Play(true);
        SetPosition(Phase*Playing->GetPlayLength(),false);
    }
    Transition+=Dt;
    SetPlayRate(Playing==Idle ? .94f : FMath::Clamp(Speed/(Playing==Run?420.f:170.f),.58f,1.24f));
}

FVector UMageMesh::FocusWorld() const
{
    if(Sequence) return GetSocketLocation(FocusBone);
    return Orrery ? Orrery->GetComponentLocation() : GetComponentLocation()+FVector(0,0,130);
}

void UMageMesh::ShowFocus(FVector Palm)
{
    if(!Orrery || !Light) return;
    const FVector P=Palm+FVector(3,-2,18+1.3*FMath::Sin(Time*2.7)+Lift*4);
    Orrery->SetRelativeLocationAndRotation(P,FRotator(20+Time*16,Time*31,12+Lift*45));
    Light->SetRelativeLocationAndRotation(P,FRotator(0,-Time*62,15));
    Light->SetRelativeScale3D(FVector(1+Lift*.23));
    PalmLight->SetIntensity(14600+Lift*25900);
    Radiance->SetVectorParameterValue(TEXT("Radiance"),
        FLinearColor(21500,27800,36400)*(.92f+.09f*FMath::Sin(Time*2.7f)+Lift*1.07f));
}

// Pose in mesh space before Unreal publishes the bone buffer. For the NPC
// skeleton +Y is forward, +X is the character's left and +Z is up.
void UMageMesh::PoseHand()
{
    auto& Bones=GetEditableComponentSpaceTransforms();
    const FReferenceSkeleton& Rig=GetSkeletalMeshAsset()->GetRefSkeleton();
    auto Rotate=[&](int Root,FQuat Delta)
    {
        const FVector At=Bones[Root].GetTranslation();
        for(int I=Root;I<Bones.Num();++I)
        {
            if(I!=Root && !Rig.BoneIsChildOf(I,Root)) continue;
            Bones[I].SetTranslation(At+Delta.RotateVector(Bones[I].GetTranslation()-At));
            Bones[I].SetRotation((Delta*Bones[I].GetRotation()).GetNormalized());
        }
    };
    auto Position=[&](int I){ return Bones[I].GetTranslation(); };
    auto Point=[&](int I,int J,FVector Direction)
    {
        const FVector Old=(Position(J)-Position(I)).GetSafeNormal();
        if(!Old.IsNearlyZero()) Rotate(I,FQuat::FindBetweenNormals(Old,Direction.GetSafeNormal()));
    };
    const int Arm=GetBoneIndex(TEXT("upperarm_l")), Elbow=GetBoneIndex(TEXT("lowerarm_l"));
    const int Wrist=GetBoneIndex(TEXT("hand_l")), Palm=GetBoneIndex(TEXT("middle_01_l"));
    const int Index=GetBoneIndex(TEXT("index_01_l")), Pinky=GetBoneIndex(TEXT("pinky_01_l"));
    for(int I:{Arm,Elbow,Wrist,Palm,Index,Pinky}) if(!Bones.IsValidIndex(I)) return;
    const float Sway=.045f*FMath::Sin(Time*2.7f);
    // Draw the focus in, extend the arm on release, then settle back into the idle pose.
    const float Reach=FMath::SmoothStep(.105f,.245f,CastAge)*(1-FMath::SmoothStep(.32f,.61f,CastAge));
    const float Raise=bStarfall?Lift:0.f;
    Point(Arm,Elbow,FVector(.38+.28*Lift-.37*Reach,.02+Sway+1.08*Reach,-1+.72*Reach+Raise));
    Point(Elbow,Wrist,FVector(.36-.53*Reach,1,.31+Sway+.56*Lift-.72*Reach+Raise*1.6));
    const FVector Direction=FVector(.08,1,.12+.26*Lift).GetSafeNormal();
    Point(Wrist,Palm,Direction);
    const FVector Across=FVector::VectorPlaneProject(Position(Index)-Position(Pinky),Direction).GetSafeNormal();
    const FVector Thumb=FVector::VectorPlaneProject(FVector(1,0,.14),Direction).GetSafeNormal();
    if(!Across.IsNearlyZero()) Rotate(Wrist,FQuat::FindBetweenNormals(Across,Thumb));

    auto Relative=[&](FVector P){ return GetRelativeTransform().TransformPosition(P); };
    ShowFocus(Relative(Position(Palm)));
    if(Mantle)
    {
        const FVector Shoulder=Relative(Position(Arm));
        const int Right=GetBoneIndex(TEXT("upperarm_r"));
        if(!Bones.IsValidIndex(Right)) return;
        const FVector Centre=(Shoulder+Relative(Position(Right)))*.5;
        Mantle->SetRelativeLocationAndRotation(Centre+FVector(0,0,6),
            FRotator(-1.5-18*Motion-FMath::Sin(Time*3.3),2*FMath::Sin(Time*2.1),0));
    }
}

void UMageMesh::FinalizeBoneTransform()
{
#if !UE_BUILD_SHIPPING
    const double Start=FPlatformTime::Seconds();
#endif
    if(bNeedToFlipSpaceBaseBuffers && IsDressed() && GetSkeletalMeshAsset())
    {
        auto& Bones=GetEditableComponentSpaceTransforms();
        // The capsule alone advances along a path, even for a clip with
        // a translating root track.
        if(Bones.Num())
        {
            FVector Offset=Bones[0].GetTranslation();
            Offset.Z=0;
            if(!Offset.IsNearlyZero())
                for(auto& Bone:Bones) Bone.AddToTranslation(-Offset);
        }
        if(Transition<.15f && Previous.Num()==Bones.Num())
        {
            const float Alpha=FMath::SmoothStep(0.f,.15f,Transition);
            const auto& Rig=GetSkeletalMeshAsset()->GetRefSkeleton();
            const int Spine=Rig.FindBoneIndex(TEXT("spine"));
            const float Step=bV2?FMath::SmoothStep(0.f,LegFade,Transition):Alpha;
            for(int I=0;I<Bones.Num();++I)
            {
                const FTransform Current=Bones[I];
                const bool Lower=bV2 && I!=Spine && !Rig.BoneIsChildOf(I,Spine);
                Bones[I].Blend(Previous[I],Current,Lower?Step:Alpha);
            }
        }
        if(Sequence)
        {
            LayerActions();
            if(bV2 && bPositioned) PlantFeet();
        }
        else PoseHand();
    }
    Super::FinalizeBoneTransform();
#if !UE_BUILD_SHIPPING
    PoseUs=(FPlatformTime::Seconds()-Start)*1e6;
#endif
}

// Public builds keep the same adult scale and silhouette without bundling
// the locally licensed face. A deep cowl frames an unlit opening.
void UMageMesh::MakeRobes(UProceduralMeshComponent* Body,
    const TArray<TObjectPtr<UProceduralMeshComponent>>& Limbs,UMaterialInterface* Paint)
{
    const C Coat=Dye(0x2a2729), Blue=Dye(0x273b57), Leather=Dye(0x49332a);
    const C Brass=Dye(0xb08a54), Dark=Dye(0x16151a);
    FFacets Outfit;
    Outfit.Ring(V(0,0,56),31,19,45,40,Coat,.79);
    Outfit.Ring(V(0,0,57),31.2,30.8,1.5,40,Brass,.79);
    Outfit.Ring(V(0,0,96),18,23,41,32,Coat,.72);
    Outfit.Ring(V(0,0,97),21,20,8,32,Leather,.81);
    Outfit.RoundedBox(V(16,0,101),V(3,10,6),Brass,.84);
    for(int S:{-1,1})
    {
        Outfit.Beam(V(14,2*S,105),V(16,7*S,135),1.3,Brass);
        Outfit.Beam(V(16,2*S,96),V(24,7*S,57),1.35,Brass);
    }
    Outfit.Gem(V(-3,0,163),V(15,14,20),Blue,36);
    Outfit.Gem(V(8,0,163),V(6,10.7,14),Dye(0x08090c),32);
    for(int I=0;I<48;++I)
    {
        auto Edge=[](double T){return V(13+2*FMath::Sin(T),10.1*FMath::Cos(T),163+13.5*FMath::Sin(T));};
        Outfit.Beam(Edge(I*UE_DOUBLE_PI/24),Edge((I+1)*UE_DOUBLE_PI/24),2.8,Blue);
    }
    Outfit.Ring(V(0,0,133),29,14,23,36,Blue,.73);
    Outfit.Ring(V(0,0,132),29.5,29,1.3,36,Brass,.73);
    Outfit.Gem(V(19,0,140),V(2,3.1,3.1),Brass,16);
    Outfit.Upload(Body,Paint,true,true);
    for(int I=0;I<4;++I)
    {
        const int S=I%2?1:-1;
        FFacets Part;
        if(I<2)
        {
            Part.Ring(V(0,0,-65),7.6,10.5,65,20,Dark);
            Part.Ring(V(0,0,-81),7,9,36,20,Leather);
            Part.Ring(V(0,0,-50),9.7,10,5,20,Coat);
            Part.RoundedBox(V(5,0,-82),V(26,14,12),Leather,4.7);
            Part.RoundedBox(V(5,0,-87),V(27,14,3),Dark,1.2);
            Limbs[I]->SetRelativeLocation(V(0,S*11,-3));
        }
        else
        {
            const V Elbow(-1,6*S,-31), Wrist=I==2?V(24,-12,-23):V(5,8,-56);
            auto Sleeve=[&](V A,V B,double R,double End,C Color)
            {
                Part.Frame=FTransform(FQuat::FindBetweenNormals(V::UpVector,(B-A).GetSafeNormal()),A);
                Part.Ring(V::ZeroVector,R,End,(B-A).Size(),20,Color);
                Part.Frame=FTransform::Identity;
            };
            Part.Gem(V::ZeroVector,V(9),Coat,16);
            Sleeve(V::ZeroVector,Elbow,9,7.4,Coat);
            Part.Gem(Elbow,V(7.4),Coat,16);
            Sleeve(Elbow,Wrist,7.5,5.7,Blue);
            Sleeve(FMath::Lerp(Elbow,Wrist,.7),Wrist,6.8,6,Leather);
            const V Hand=I==2?V(31,-13,-21):V(6,8,-63);
            Part.Gem(Hand,I==2?V(9,5,3.1):V(5,3.1,9),Leather,16);
            Limbs[I]->SetRelativeLocation(V(0,S*21,46));
        }
        Part.Upload(Limbs[I],Paint,true,true);
    }
    SpellArm=Limbs[2];
}

bool UMageMesh::SelectLook(int32 Index)
{
    if(Index<0 || Index>=UE_ARRAY_COUNT(PristonClasses::Looks)) return false;
    auto* Hunt=GetWorld()->GetGameInstance()->GetSubsystem<UWindbellHunt>();
    const bool Wand=Index==3;
    if(Index==Look && Wand==bWand) return true;
    FString Name=PristonClasses::Looks[Index].Asset;
    const FString Variant=TEXT("Varinha");
    const bool Custom=Index==3 && FPackageName::DoesPackageExist(TEXT("/Game/Characters/Players/")+Variant+TEXT("/SK_")+Variant);
    if(Custom) Name=Variant;
    const FString Folder=TEXT("/Game/Characters/Players/")+Name+TEXT("/");
    const FString Model=Folder+TEXT("SK_")+Name, Clip=Folder+TEXT("A_")+Name;
    if(!FPackageName::DoesPackageExist(Model) || !FPackageName::DoesPackageExist(Clip)) return false;
    auto* Body=LoadObject<USkeletalMesh>(nullptr,*(Model+TEXT(".SK_")+Name));
    auto* Track=LoadObject<UAnimSequence>(nullptr,*(Clip+TEXT(".A_")+Name));
    if(!Body || !Track || Track->GetSkeleton()!=Body->GetSkeleton() ||
        Body->GetRefSkeleton().FindBoneIndex(TEXT("hand_l"))==INDEX_NONE ||
        Body->GetRefSkeleton().FindBoneIndex(TEXT("spine"))==INDEX_NONE ||
        (Custom ? (!FMath::IsNearlyEqual(Track->GetPlayLength(),1045.f/30,.01f) ||
          Body->GetRefSkeleton().FindBoneIndex(TEXT("focus_tip"))<0 || Body->GetRefSkeleton().FindBoneIndex(TEXT("focus_grip"))<0)
          : !PlayerClips::Supported(Track->GetPlayLength()))) return false;
    const bool Updated=Custom || PlayerClips::Current(Track->GetPlayLength());
    if(Updated)
    {
        for(const FName Joint : {FName(TEXT("foot_l")),FName(TEXT("foot_r")),FName(TEXT("pelvis")),
            FName(TEXT("hand_r")),FName(TEXT("head")),FName(TEXT("chest"))})
            if(Body->GetRefSkeleton().FindBoneIndex(Joint)==INDEX_NONE) return false;
    }

    // Validate both packages before replacing anything on the live character.
    Previous.Reset();
    Radiance=nullptr;
    Sequence=nullptr;
    EmptyOverrideMaterials();
    SetSkeletalMeshAsset(Body);
    SetRelativeLocationAndRotation(FVector(0,0,-94),FRotator(0,-90,0));
    SetCollisionEnabled(ECollisionEnabled::NoCollision);
    SetCanEverAffectNavigation(false);
    SetLightingChannels(true,false,true);
    VisibilityBasedAnimTickOption=EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
    bFocusRig=Custom;
    bWand=Wand;
    Combat=Hunt;
    FocusBone=Custom?TEXT("focus_tip"):DoesSocketExist(TEXT("waystone")) ? TEXT("waystone") : TEXT("hand_l");
    if(!PalmLight) AddPalmLight(this,FocusBone);
    else PalmLight->AttachToComponent(this,FAttachmentTransformRules::SnapToTargetNotIncludingScale,FocusBone);
    PalmLight->SetLightColor(Dye(PristonClasses::Looks[Index].Colour));
    PalmLight->SetIntensity(0);
    PrestreamTextures(3.f,true);
    const int Crystal=GetMaterialIndex(TEXT("Crystal"));
    if(Crystal!=INDEX_NONE) Radiance=CreateDynamicMaterialInstance(Crystal);
    Look=Index;
    bV2=Updated;
    bPositioned=bAlternate=bNextRight=false;
    ReactAge=PreviewAge=RecoverAge=2;
    CombatWeight=ReadyTime=LastPace=Lean=Turn=Trail=0;
    for(int I=0;I<2;++I)
    {
        Feet[I]=FPlant();
        const auto& Rig=Body->GetRefSkeleton();
        auto& Foot=Feet[I];
        Foot.Bone=Rig.FindBoneIndex(I?TEXT("foot_r"):TEXT("foot_l"));
        if(bV2)
        {
            FTransform Ref;
            for(int J=Foot.Bone;J>=0;J=Rig.GetParentIndex(J)) Ref=Ref*Rig.GetRefBonePose()[J];
            Foot.Height=Ref.GetLocation().Z;
            Foot.Lower=Rig.GetRefBonePose()[Foot.Bone].GetTranslation().Size()*Ref.GetScale3D().Z;
            Foot.Upper=Rig.GetRefBonePose()[Rig.GetParentIndex(Foot.Bone)].GetTranslation().Size()*Ref.GetScale3D().Z;
        }
    }
    Cycle=Gait=0;
    CastAge=1;
    Sequence=Track;
    PlayAnimation(Track,false);
    SetPlayRate(0);
    SetPosition(0,false);
    return true;
}
