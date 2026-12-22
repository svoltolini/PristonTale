#include "MarketPlay.h"
#include "PristonPerf.h"

#if !UE_BUILD_SHIPPING
#include "Windbell.h"
#include "CloverKnave.h"
#include "Mage.h"
#include "TownFigure.h"
#include "SunwellSound.h"
#include "PristonClimate.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "UnrealClient.h"
#include "RHIStats.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "PlayerClasses.h"
#include "DenLayout.h"
#include "Components/BoxComponent.h"
#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"

// Opt-in packaged test. Record the viewport and render one matching block of the
// field soundscape per frame, even when the renderer runs slower than real time.
struct FHuntReel
{
    FSunwellSound Sound{108};
    TUniquePtr<FArchive> Video,Audio;
    int W=0,H=0,Frame=-24,Scene=0,Requested=0,Written=0;
    uint32 PreviousHits=0;
    bool Failed=false;
    uint32 LastStarImpact=0,HitsAtFirstStar=0;
    bool Touched=false,Settled=false;
    int KnaveWins=0;
    void Receive(int32 Width,int32 Height,const TArray<FColor>& Pixels)
    {
        if(W!=Width || H!=Height || Pixels.Num()!=W*H || Written>=Requested)
        { Failed=true; return; }
        Video->Serialize(const_cast<FColor*>(Pixels.GetData()),int64(Pixels.Num())*sizeof(FColor));
        ++Written;
    }
};

void AMarketController::AdvanceHuntReel()
{
    using namespace Windbell;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto* Player=CastChecked<ATraveler>(GetPawn());
    const bool Knave=FParse::Param(FCommandLine::Get(),TEXT("KnaveReel"));
    const bool RosterReel=!Knave && FParse::Param(FCommandLine::Get(),TEXT("RosterReel"));
    const bool Thief=!Knave && !RosterReel && FParse::Param(FCommandLine::Get(),TEXT("BellThiefWalk"));
    const bool Foxes=!Knave && !RosterReel && !Thief && FParse::Param(FCommandLine::Get(),TEXT("FoxReel"));
    const bool UseStars=Foxes && !FParse::Param(FCommandLine::Get(),TEXT("BasicOnly"));
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("PristonTour FAIL combat capture: %s"),Why);
        bTour=false;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    #include "ThreatFilm.inl"
    #include "ThreatChecks.inl"
    #include "MonsterChecks.inl"
    #include "MonsterViews.inl"
    #include "ThreatPerf.inl"
    #include "MonsterBench.inl"
    if(!HuntReel)
    {
        if(RosterReel)
            for(int K=1;K<=Rare;++K)
                if(!InRoster(K)) { Fail(TEXT("missing roster model")); return; }
        if(Knave && (!HasKnaveMotion() || !Hunt->Models.IsValidIndex(2) ||
            !Cast<UCloverKnaveMesh>(Hunt->Models[0].Get()) || !Cast<UCloverKnaveMesh>(Hunt->Models[2].Get())))
        { Fail(TEXT("missing Knave animation")); return; }
        if(!Knave && !RosterReel && !Thief && !HasPacks()) { Fail(TEXT("missing pack models")); return; }
        if(Foxes && Hunt->Packs[2].Size!=PackLimit)
        { Fail(TEXT("FoxReel needs five wardens, use -ValeSeed=44")); return; }
        if(Thief && (!HasBellThief() || !Hunt->Models.Last().IsValid()))
        { Fail(TEXT("missing Bell Thief")); return; }
        FApp::SetFixedDeltaTime(1./30);
        FApp::SetUseFixedTimeStep(true);
        HuntReel=MakeShared<FHuntReel>();
        auto& R=*HuntReel;
        GetViewportSize(R.W,R.H);
        const FString Output=FPaths::ProjectSavedDir()/(Knave?TEXT("CloverKnave"):RosterReel?TEXT("WindbellCast"):Foxes?(UseStars?TEXT("Starfall"):TEXT("FoxBasic")):Thief?TEXT("BellThief"):TEXT("MageHunt"));
        R.Video.Reset(IFileManager::Get().CreateFileWriter(*(Output+TEXT(".bgra"))));
        R.Audio.Reset(IFileManager::Get().CreateFileWriter(*(Output+TEXT(".pcm"))));
        if(!R.Video || !R.Audio) { Fail(TEXT("output files")); return; }
        UGameViewportClient::OnScreenshotCaptured().AddSP(HuntReel.ToSharedRef(),&FHuntReel::Receive);
        Portrait=GetWorld()->SpawnActor<ACameraActor>();
        Portrait->GetCameraComponent()->bConstrainAspectRatio=false;
        SetViewTarget(Portrait);
        UE_LOG(LogTemp,Display,TEXT("PristonTour combat mage=%d packs=%d/%d/%d"),
            CastChecked<UMageMesh>(Player->GetMesh())->IsDressed(),Hunt->Packs[0].Size,Hunt->Packs[1].Size,Hunt->Packs[2].Size);
    }
    auto& R=*HuntReel;
    if(R.Failed || R.Video->IsError() || R.Audio->IsError() || R.Requested-R.Written>5)
    { Fail(TEXT("missing or invalid frame")); return; }
    if(R.Scene==(Knave?2:RosterReel?Rare:(Thief || Foxes)?1:4))
    {
        if(R.Requested!=R.Written) return;
        UGameViewportClient::OnScreenshotCaptured().RemoveAll(&R);
        if(!R.Video->Close() || !R.Audio->Close()) { Fail(TEXT("flush")); return; }
        UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d combat frames=%d casts=%u impacts=%u bites=%u"),
            R.W,R.H,R.Written,Hunt->Casts,Hunt->Hits,Hunt->Bites);
        bTour=false;
        FPlatformMisc::RequestExit(false);
        return;
    }
    const int S=(Knave || RosterReel)?0:Foxes?3:R.Scene;
    const int Length[]={186,216,216,210};
    const int Solo=Knave?2*R.Scene:RosterReel?Sites().IndexOfByPredicate([&](const FSite& Site){
        return Site.Kind==R.Scene+1 && Site.Pack==INDEX_NONE;
    }):Thief?Sites().Num()-1:0;
    if(!S && (!Hunt->Models.IsValidIndex(Solo) || !Hunt->Models[Solo].IsValid()))
    { Fail(TEXT("missing den")); return; }
    const FVector Centre=S?Clearings[S-1].Centre():Sites()[Solo].P;
    const int Frames=Knave?370:RosterReel?240:UseStars?384:Thief?294:Length[S];
    if(R.Frame==-24)
    {
        Cancel();
        if(RosterReel)
        {
            Hunt->Level=FMath::Max(1,R.Scene-1);
            Hunt->XP=0;
            Hunt->Stars.Reset();
            Hunt->ImpactAge=1;
        }
        if(Knave)
        {
            R.Touched=R.Settled=false;
            R.KnaveWins=Hunt->Wins;
            CastChecked<UCloverKnaveMesh>(Hunt->Models[Solo].Get())->StartPatrol(R.Scene==0?.12f:1.5f);
        }
        Hunt->HP=Life(Hunt->Level);
        Hunt->Danger=0;
        Hunt->NoticeLeft=0;
        R.PreviousHits=Hunt->Hits;
        Player->GetCharacterMovement()->StopMovementImmediately();
        const FVector Start=Centre+FVector(Knave?623:S?1180:RosterReel?(R.Scene==8?810:640):Thief?695:790,0,0);
        Player->SetActorLocationAndRotation(FVector(Start.X,Start.Y,Height(Start.X,Start.Y)+99),
            FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
        bTourWalk=S==0 && !Knave && !RosterReel;
        GetHUD()->bShowHUD=S!=0;
        Portrait->GetCameraComponent()->FieldOfView=S?61:56;
    }
    if(R.Frame==(Knave?(R.Scene?57:170):RosterReel?52:Thief?78:6))
    {
        if(S) GoTo(Centre+FVector(420,0,0),false);
        else ChooseSite(Solo);
        if(Path.IsEmpty()) { Fail(TEXT("approach route")); return; }
    }
    if(RosterReel && R.Frame==54 && Sites()[Solo].Species().Caster && FParse::Param(FCommandLine::Get(),TEXT("DenClose")))
    {
        Cancel();
        const FVector Near=Hunt->Animals[Solo].Feet+FVector(229,0,0);
        Player->GetCharacterMovement()->StopMovementImmediately();
        Player->SetActorLocation(FVector(Near.X,Near.Y,Height(Near.X,Near.Y)+99),false,nullptr,ETeleportType::TeleportPhysics);
        ChooseSite(Solo);
    }
    if(UseStars)
    {
        // Exercise both player controls, including a rejected repeat during cooldown.
        auto Key=[&](EInputEvent Event)
        {
            Super::InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,
                FInputDeviceId::CreateFromInternalId(0),EKeys::Q,Event,Event==IE_Pressed?1.f:0.f,
                false,FPlatformTime::Cycles64()));
        };
        if(R.Frame==0 || R.Frame==92 || R.Frame==130 || R.Frame==292) Key(IE_Pressed);
        if(R.Frame==1 || R.Frame==93 || R.Frame==131 || R.Frame==293) Key(IE_Released);
        if(R.Frame==4 && (Hunt->StarWait>0 || Hunt->StarCasts)) { Fail(TEXT("empty cast")); return; }
        if(R.Frame==135 && Hunt->StarCasts!=1) { Fail(TEXT("cooldown")); return; }
        if(R.Frame==192)
        {
            TestCursor=CastChecked<AMarketHUD>(GetHUD())->StarCenter();
            CapturePointerInput(IE_Pressed);
            Click();
            ReleaseGround();
            TestCursor.Reset();
        }
        if(Hunt->StarImpacts!=R.LastStarImpact)
        {
            R.LastStarImpact=Hunt->StarImpacts;
            if(R.LastStarImpact==1) R.HitsAtFirstStar=Hunt->Hits;
            int Damage=0;
            for(const auto& Star:Hunt->Stars) Damage+=Star.Damage;
            UE_LOG(LogTemp,Display,TEXT("PristonTour Starfall cast=%u frame=%d targets=%d damage=%d hp=%d alive=%d wins=%d"),
                Hunt->StarCasts,R.Frame,Hunt->Stars.Num(),Damage,Hunt->HP,Hunt->Packs[2].Alive,Hunt->Wins);
            if(R.LastStarImpact==1 && (Hunt->Stars.Num()!=PackLimit || Damage!=PackLimit*Hunt->StarPower(1)))
            { Fail(TEXT("first volley")); return; }
        }
    }
    const FVector Here=Player->GetActorLocation();
    const double T=FMath::Max(0.,double(R.Frame)/(Foxes?384:Frames));
    // Look between the far animals. Leave the bottom fifth clear for the real item bar.
    struct FShot { double Yaw,Travel,Distance,Height,Offset; };
    constexpr FShot Shots[]={{101,14,478,89,-9},{-43,17,498,329,-72},
        {-19,16,586,432,-91},{-81,14,673,524,-109}};
    // Leave room for the crown above the Mage and the nearest warden below him.
    const FShot Shot=Foxes?FShot{-82,18,754,588,-89}:Shots[S];
    FVector Aim=Here+FVector(S?-105*(1-FMath::SmoothStep(.1,.39,T)):-92,0,Shot.Offset);
    FVector Eye=Aim+FRotator(0,Shot.Yaw+T*Shot.Travel,0).Vector()*Shot.Distance+FVector(0,0,Shot.Height);
    if(Knave)
    {
        const auto& A=Hunt->Animals[Solo];
        const auto* Mesh=CastChecked<UCloverKnaveMesh>(Hunt->Models[Solo].Get());
        const FVector Feet=Mesh->GetComponentLocation();
        const FVector Gap=Here-A.Feet;
        const float Age=A.Fall>0?KnaveFall-A.Fall:0;
        if(R.Frame<(R.Scene?47:153))
        {
            const double Angle=IdleYaw(Solo)+(R.Scene?-28:27)-(R.Scene?-.5:.62)*R.Frame;
            Aim=A.Feet+FVector(0,0,54);
            Eye=Aim+FRotator(0,Angle,0).Vector()*225+FVector(0,0,31);
        }
        else if(Age>.08f)
        {
            const double Slide=FMath::SmoothStep(.08f,1.46f,Age);
            Aim=Feet+FVector(0,0,48-30*Slide)-Gap.GetSafeNormal2D()*(14*Slide);
            Eye=Aim+FRotator(0,Gap.Rotation().Yaw+(R.Scene?-1:1)*(97+Slide*25),0).Vector()*
                (237+22*Slide)+FVector(0,0,48+80*Slide);
        }
        else
        {
            const double Distance=FMath::Max(400.,Gap.Size2D()*1.35);
            Aim=.56*A.Feet+.44*Here+FVector(0,0,67);
            Eye=Aim+FRotator(0,Gap.Rotation().Yaw+(R.Scene?-1:1)*(59+T*31),0).Vector()*Distance
                +FVector(0,0,Distance*.152);
        }
        if(A.Contact>0 && !R.Touched)
        {
            const int Expected=R.Scene?271:234;
            const FVector Wrist=Mesh->GetSocketLocation(R.Scene?TEXT("HandL"):TEXT("HandR"));
            const double Reach=FVector::Dist2D(Wrist,Here);
            UE_LOG(LogTemp,Display,TEXT("PristonTour Knave swipe=%d frame=%.2f wrist=%.1f hp=%d film=%d"),
                Mesh->ActionStart(),Mesh->ActionFrame(),Reach,Hunt->HP,R.Requested);
            if(Mesh->ActionStart()!=Expected || FMath::Abs(Mesh->ActionFrame()-18)>1.1f ||
                Hunt->HP!=Life(Hunt->Level)-Hit(CloverKnave) || Reach>36)
            { Fail(TEXT("Knave contact")); return; }
            R.Touched=true;
        }
        if(Age>1.81f && !R.Settled)
        {
            const double Head=Mesh->GetSocketLocation(TEXT("Head")).Z-Feet.Z;
            UE_LOG(LogTemp,Display,TEXT("PristonTour Knave settled head=%.1f film=%d"),Head,R.Requested);
            if(Mesh->ActionStart()!=321 || Head<5 || Head>37)
            { Fail(TEXT("Knave landing")); return; }
            R.Settled=true;
        }
    }
    else if(RosterReel)
    {
        const auto& A=Hunt->Animals[Solo];
        const double Size=Sites()[Solo].Species().Size;
        if(R.Frame<48)
        {
            Aim=A.Feet+FVector(0,0,Size*.50);
            Eye=Aim+FRotator(0,A.Yaw+32-R.Frame*.65,0).Vector()*(2.05*Size)+FVector(0,0,.23*Size);
        }
        else
        {
            const FVector Gap=Here-A.Feet;
            Aim=(Here+A.Feet)*.5+FVector(0,0,FMath::Max(41.,Size*.47-46.));
            const double Range=FMath::Max3(416.,Gap.Size2D()*1.19,Size*2.42);
            Eye=Aim+FRotator(0,Gap.Rotation().Yaw+65+21*T,0).Vector()*Range+FVector(0,0,Range*.225);
        }
    }
    else if(Thief)
    {
        const auto& Goblin=Hunt->Animals[Solo];
        if(R.Frame<75)
        {
            Aim=Goblin.Feet+FVector(0,0,62);
            Eye=Aim+FRotator(0,Goblin.Yaw+34-92*T,0).Vector()*272+FVector(0,0,23);
        }
        else
        {
            const FVector Gap=Here-Goblin.Feet;
            Aim=(Here+Goblin.Feet)*.5+FVector(0,0,31);
            const double Range=FMath::Max(441.,Gap.Size2D()*1.38);
            Eye=Aim+FRotator(0,Gap.Rotation().Yaw+52+24*T,0).Vector()*Range+FVector(0,0,97);
        }
    }
    Portrait->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
    if(Foxes && (R.Frame==209 || R.Frame==315))
        UE_LOG(LogTemp,Display,TEXT("PristonTour wardens frame=%d HP=%d alive=%d bites=%u"),
            R.Frame,Hunt->HP,Hunt->Packs[2].Alive,Hunt->Bites);
    if(R.Frame>=0)
    {
        const auto* Calendar=GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
        const float Heading=Portrait->GetActorRotation().Yaw;
        auto Mix=FSunwellMix::Vale(Here,Heading,*Calendar,.54f,0,Hunt->Danger,Player->GetVelocity().Size2D());
        Mix.SetMusicLevel(.48f);
        const auto* Walker=CastChecked<UMageMesh>(Player->GetMesh());
        R.Sound.FootContact(Walker->Footfalls,Walker->ContactSide,Hunt->Footsteps?Walker->ContactStrength:0.f);
        R.Sound.HuntCues(*Hunt,Here,Heading);
        if(!S)
        {
            const auto& A=Hunt->Animals[Solo];
            const auto* M=Cast<UDenMesh>(Hunt->Models[Solo].Get());
            if(M && (A.Released==0 || A.Connected==0 || A.Fall==Sites()[Solo].FallTime()))
            {
                const int Kind=Sites()[Solo].Kind;
                const bool Left=M->ActionStart()==Den::Shift.Start || M->ActionStart()==271;
                const TCHAR* Socket=Kind==Rare?TEXT("Head"):Kind==BellThief?(Left?TEXT("LeftHand"):TEXT("RightHand")):
                    M->ActionStart()==Den::Cast.Start?Den::Bodies[Kind-1].Anchor:Left?TEXT("HandL"):TEXT("HandR");
                const FName Anchor(Socket);
                const FVector Point=M->GetSocketLocation(Anchor);
                UE_LOG(LogTemp,Display,TEXT("DenEvent film=%d kind=%d take=%d local=%.2f release=%d contact=%d fall=%d ground=%.1f reach=%.1f source=%.1f"),
                    R.Requested,Sites()[Solo].Kind,M->ActionStart(),M->ActionFrame(),int(A.Released==0),int(A.Connected==0),int(A.Fall>0),
                    FVector::Dist2D(A.Feet,Here),FVector::Dist2D(Point,Here),A.Missile>0?FVector::Dist(A.Origin,Point):0.);
            }
        }
        int16 Block[2*FSunwellSound::Rate/30];
        R.Sound.Render(Mix,Block,UE_ARRAY_COUNT(Block)/2);
        R.Audio->Serialize(Block,sizeof(Block));
        ++R.Requested;
        FScreenshotRequest::RequestScreenshot(false);
    }
    // End each portrait after the reward has visibly reached the traveller.
    const bool Paid=RosterReel && Hunt->Bag[Sites()[Solo].Kind] && Hunt->Animals[Solo].Fall<.15f;
    const bool Done=Knave && Hunt->Wins>R.KnaveWins && Hunt->Animals[Solo].Fall<.32f;
    if(++R.Frame>=Frames || Paid || Done)
    {
        if(Knave && (!R.Settled || !R.Touched || Hunt->Bag[CloverKnave]!=R.Scene+1 ||
            Hunt->GoldEarned!=R.Scene+1 || Hunt->XP!=(R.Scene+1)*Reward(CloverKnave)))
        { Fail(TEXT("Knave encounter")); return; }
        int Attackers=0;
        if(S)
        {
            const auto& Pack=Hunt->Packs[S-1];
            for(int J=0;J<Pack.Size;++J) if(Hunt->Animals[Pack.First+J].Attacked) ++Attackers;
        }
        UE_LOG(LogTemp,Display,TEXT("PristonTour combat scene=%d attackers=%d hp=%d hits=%u frames=%d"),
            S,Attackers,Hunt->HP,Hunt->Hits-R.PreviousHits,R.Requested);
        if((S && Attackers!=Hunt->Packs[S-1].Size) || (!S && !Hunt->Bag[Sites()[Solo].Kind]) || Hunt->Hits==R.PreviousHits)
        { Fail(TEXT("missing attack")); return; }
        if(UseStars && Hunt->Hits<=R.HitsAtFirstStar) { Fail(TEXT("basic did not resume after Starfall")); return; }
        if(UseStars && (Hunt->StarCasts!=3 || Hunt->StarImpacts!=3 || Hunt->Packs[2].Alive ||
            Hunt->Wins!=PackLimit || Hunt->Bag[Clearings[2].Kind]!=PackLimit ||
            Hunt->Level!=2 || Hunt->XP!=PackLimit*Reward(Clearings[2].Kind)-Goal(1)))
        { Fail(TEXT("Starfall victory and rewards")); return; }
        R.Frame=-24;
        ++R.Scene;
    }
}
#endif
