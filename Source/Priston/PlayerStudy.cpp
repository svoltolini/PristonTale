#include "MarketPlay.h"
#if !UE_BUILD_SHIPPING
#include "Windbell.h"
#include "Mage.h"
#include "TownFigure.h"
#include "PlayerClasses.h"
#include "SunwellSound.h"
#include "PristonClimate.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "HAL/FileManager.h"
#include "Misc/App.h"
#include "UnrealClient.h"

// A deterministic route using the regular controller, navigation, damage and rewards.
// Only positioning between takes and camera views are staged. No test hits.
struct FPlayerStudy
{
    int W=0,H=0,Fps=30,Frame=-1,Look=0,Site=0,Requested=0,Written=0,LastHit=-1;
    uint32 Starts=0,Hits=0,Bites=0,Released=0;
    bool Capture=false,Near=false,Failed=false,Skip=false;
    double SwitchMs=0;
    FSunwellSound Mix{128};
    TUniquePtr<FArchive> Video,Audio;
    void Receive(int32 Width,int32 Height,const TArray<FColor>& Pixels)
    {
        if(Width!=W || Height!=H || Pixels.Num()!=W*H || Written>=Requested)
        { Failed=true; return; }
        Video->Serialize(const_cast<FColor*>(Pixels.GetData()),int64(Pixels.Num())*4);
        ++Written;
    }
};

void AMarketController::StudyPlayers(float Dt)
{
    using namespace Windbell;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto* Player=CastChecked<ATraveler>(GetPawn());
    auto Fail=[&](const TCHAR* What)
    {
        UE_LOG(LogTemp,Error,TEXT("PristonTour FAIL player study %d %s"),Stage,What);
        bTour=false;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    static constexpr int Order[]={0,1,2,3,4,5};
    if(!PlayerStudy)
    {
        PlayerStudy=MakeShared<FPlayerStudy>();
        auto& S=*PlayerStudy;
        GetViewportSize(S.W,S.H);
        S.Fps=FMath::RoundToInt(1.f/Dt);
        S.Capture=FParse::Param(FCommandLine::Get(),TEXT("PlayerFilm"));
        S.Near=FParse::Param(FCommandLine::Get(),TEXT("PlayerNear"));
        if(S.Fps!=30 && S.Fps!=60 && S.Fps!=120) { Fail(TEXT("use a fixed timestep")); return; }
        if(S.Capture)
        {
            const FString Output=FPaths::ProjectSavedDir()/(S.Near ? TEXT("PristonPlayersNear") : TEXT("PristonPlayers"));
            S.Video.Reset(IFileManager::Get().CreateFileWriter(*(Output+TEXT(".bgra"))));
            S.Audio.Reset(IFileManager::Get().CreateFileWriter(*(Output+TEXT(".pcm"))));
            if(!S.Video || !S.Audio) { Fail(TEXT("output files")); return; }
            UGameViewportClient::OnScreenshotCaptured().AddSP(PlayerStudy.ToSharedRef(),&FPlayerStudy::Receive);
        }
        Portrait=GetWorld()->SpawnActor<ACameraActor>();
        Portrait->GetCameraComponent()->bConstrainAspectRatio=false;
        GetHUD()->bShowHUD=false;
    }
    auto& S=*PlayerStudy;
    if(S.Failed || S.Requested-S.Written>4) { Fail(TEXT("video readback")); return; }
    if(S.Frame==9*S.Fps)
    {
        if(S.Requested!=S.Written) { S.Skip=true; return; }
        S.Skip=false;
        UE_LOG(LogTemp,Display,TEXT("PLAYER_RESULT %s site=%d fps=%d starts=%d hits=%d incoming=%d wins=%d xp=%d coins=%d swap_ms=%.2f"),
            PristonClasses::Looks[S.Look].Asset,S.Site,S.Fps,Hunt->Casts-S.Starts,Hunt->Hits-S.Hits,Hunt->Bites-S.Bites,Hunt->Wins,Hunt->XP,Hunt->GoldEarned,S.SwitchMs);
        if(Hunt->Wins!=Stage+1 || Hunt->Casts-S.Starts!=Hunt->Hits-S.Hits || Hunt->Hits-S.Hits<2 || Hunt->Releases-S.Released!=Hunt->Hits-S.Hits)
        { Fail(TEXT("missed, duplicated or unfinished action")); return; }
        if(++Stage==UE_ARRAY_COUNT(Order))
        {
            if(S.Capture)
            {
                UGameViewportClient::OnScreenshotCaptured().RemoveAll(&S);
                if(!S.Video->Close() || !S.Audio->Close()) { Fail(TEXT("media flush")); return; }
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d player study fps=%d near=%d frames=%d hits=%u"),S.W,S.H,S.Fps,S.Near,S.Written,Hunt->Hits);
            bTour=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
        S.Frame=-1;
    }
    if(S.Frame==-1)
    {
        Cancel();
        S.Look=Order[Stage];
        const int Kind=S.Near ? 1 : 3;
        int N=Stage;
        S.Site=Sites().IndexOfByPredicate([&](const FSite& V){return V.Kind==Kind && V.Pack==INDEX_NONE && N--==0;});
        if(!Hunt->Available(S.Site) || !Hunt->Models[S.Site].IsValid()) { Fail(TEXT("missing local partner")); return; }
        const double Before=FPlatformTime::Seconds();
        OpenClasses();
        if(!ClassesOpen()) { Fail(TEXT("class guard")); return; }
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
        ClassKey(Keys[S.Look]);
        ClassKey(EKeys::Enter);
        S.SwitchMs=(FPlatformTime::Seconds()-Before)*1000;
        if(PlayerLook()!=S.Look) { Fail(TEXT("selection")); return; }
        Player->GetCharacterMovement()->StopMovementImmediately();
        const FVector P=Sites()[S.Site].P;
        const FVector Start=P+FVector(P.X>20500?-1450.:1450.,0,0);
        Player->SetActorLocationAndRotation(FVector(Start.X,Start.Y,Height(Start.X,Start.Y)+99),
            (P-Start).GetSafeNormal2D().Rotation(),false,nullptr,ETeleportType::TeleportPhysics);
        S.Starts=Hunt->Casts; S.Hits=Hunt->Hits; S.Released=Hunt->Releases; S.Bites=Hunt->Bites;
        S.LastHit=-1;
        S.Frame=-S.Fps;
        SetViewTarget(Portrait);
        Elapsed=4;
    }
    // Skip the pre-roll sentinel on the last warm-up frame.
    if(S.Frame==-2) ++S.Frame;
    const double T=double(S.Frame)/S.Fps;
    if(!S.Frame) ChooseSite(S.Site);
    bTourWalk=T<1.15;
    bSprint=T>2.15 && T<3.4;
    const FVector Here=Player->GetActorLocation();
    const FVector End=Sites()[S.Site].P;
    const FVector Forward=(End-Here).GetSafeNormal2D();
    const double Progress=FMath::SmoothStep(2.15,3.95,T);
    const double Yaw=FMath::Lerp(-111.,-68.,Progress)+9*FMath::Sin(1.4*T);
    const FVector Aim=Here+Forward*FMath::Min((End-Here).Size2D()*.46,Progress*225.)-FVector(0,0,8);
    const FVector Eye=Aim+Forward.RotateAngleAxis(Yaw,FVector::UpVector)*(410+Progress*(S.Near?32:192))+
        FVector(0,0,93+Progress*49);
    Portrait->GetCameraComponent()->FieldOfView=60;
    Portrait->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
}

void AMarketController::RecordPlayerFrame(float Dt)
{
    auto& S=*PlayerStudy;
    if(S.Skip) return;
    const int Frame=S.Frame++;
    if(Frame<0) return;
    const auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto* Player=CastChecked<ATraveler>(GetPawn());
    auto* Body=CastChecked<UMageMesh>(Player->GetMesh());
    const FVector Here=Player->GetActorLocation();
    const FVector L=Body->GetSocketLocation(TEXT("foot_l")),R=Body->GetSocketLocation(TEXT("foot_r"));
    auto Gap=[&](FVector Ankle,int Side)
    {
        FHitResult Hit;
        const FVector Up=FVector::UpVector;
        const bool Floor=GetWorld()->LineTraceSingleByChannel(Hit,Ankle+Up*15,Ankle-Up*90,
            ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(StudyGround),false,Player));
        return Floor ? Ankle.Z-Body->SoleHeight(Side)-Hit.ImpactPoint.Z : -999.;
    };
    UE_LOG(LogTemp,Display,TEXT("PLAYER_SOLE %d %d %.3f %.3f %.3f %.3f %.1f %d %d %d"),
        S.Look,Frame,Gap(L,0),Gap(R,1),Body->SoleHeight(0),Body->SoleHeight(1),
        Hunt->Available(Hunt->Target)?FVector::Dist2D(Here,Hunt->Position(Hunt->Target)):0.,
        Hunt->Wins,Hunt->XP,Hunt->GoldEarned);
    const auto* Calendar=GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
    const float Yaw=Portrait->GetActorRotation().Yaw;
    const float Speed=Player->GetVelocity().Size2D();
    auto Target=FSunwellMix::Vale(Here,Yaw,*Calendar,.54f,0,Hunt->Danger,Speed);
    Target.SetMusicLevel(.32f);
    S.Mix.FootContact(Body->Footfalls,Body->ContactSide,Hunt->Footsteps?Body->ContactStrength:0.f);
    S.Mix.HuntCues(*Hunt,Here,Yaw);
    const int Samples=FSunwellSound::Rate/S.Fps;
    int16 PCM[2*FSunwellSound::Rate/30];
    S.Mix.Render(Target,PCM,Samples);
    int Peak=0;
    for(int I=0;I<Samples*2;++I) Peak=FMath::Max(Peak,FMath::Abs(int(PCM[I])));
    UE_LOG(LogTemp,Display,TEXT("PLAYER_FRAME %d %d %.1f %.4f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %.3f %u %u %u %.4f %d"),
        S.Look,Frame,Speed,Body->GetPosition(),Here.X,Here.Y,Here.Z,L.X,L.Y,L.Z,R.X,R.Y,R.Z,
        Hunt->Casts,Hunt->Hits,Hunt->Bites,Hunt->Strike,Peak);
    UE_LOG(LogTemp,Display,TEXT("PLAYER_MARK %d %d %u %d %u %.4f %d %d %.3f %.3f %.3f"),
        S.Look,Frame,Body->Footfalls,Body->ContactSide,Hunt->Releases,Hunt->BasicAge,Hunt->BasicVisible,Hunt->BasicConfirmed,
        Body->GetSocketLocation(TEXT("pelvis")).Z,Body->GetSocketLocation(TEXT("hand_l")).Z,Body->GetSocketLocation(TEXT("hand_r")).Z);
    if(S.Capture)
    {
        S.Audio->Serialize(PCM,Samples*4);
        ++S.Requested;
        FScreenshotRequest::RequestScreenshot(false);
    }
}
#endif

#if !UE_BUILD_SHIPPING
#include "RenderTimer.h"
#include "RHIStats.h"
#include "DynamicRHI.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Scalability.h"

void AMarketController::SamplePlayers()
{
    auto* Player=Cast<ATraveler>(GetPawn());
    if(!Player) return;
    const auto* Body=CastChecked<UMageMesh>(Player->GetMesh());
    auto* Mesh=Body->GetSkeletalMeshAsset();
    static TWeakObjectPtr<USkeletalMesh> Last;
    if(Mesh && Mesh!=Last && Mesh->GetResourceForRendering())
    {
        Last=Mesh;
        const auto& LOD=Mesh->GetResourceForRendering()->LODRenderData[0];
        int W,H;
        GetViewportSize(W,H);
        auto Q=Scalability::GetQualityLevels();
        UE_LOG(LogTemp,Display,TEXT("PLAYER_MODEL %s %dx%d shadows=%d textures=%d effects=%d triangles=%d sections=%d bytes=%llu"),
            *Mesh->GetName(),W,H,Q.ShadowQuality,Q.TextureQuality,Q.EffectsQuality,LOD.GetTotalFaces(),LOD.RenderSections.Num(),
            (uint64)Mesh->GetResourceSizeBytes(EResourceSizeMode::Exclusive));
    }
    static double LastTime=0;
    static int64 MiB=0;
    if(GFrameCounter%120==0) MiB=FPlatformMemory::GetStats().UsedPhysical>>20;
    const double Now=FPlatformTime::Seconds();
    if(LastTime)
        UE_LOG(LogTemp,Display,TEXT("PLAYER_COST %d %d %d %.3f %.3f %.3f %.3f %.2f %d %lld %.1f %.1f"),
            bInVale,Stage,Body->CurrentLook(),(Now-LastTime)*1000,FPlatformTime::ToMilliseconds(GGameThreadTime),
            FPlatformTime::ToMilliseconds(GRenderThreadTime),FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
            Body->AdvanceUs+Body->PoseUs,GNumDrawCallsRHI[0],MiB,Player->GetVelocity().Size2D(),Player->Heading());
    LastTime=Now;
}
#endif

#if !UE_BUILD_SHIPPING
// Reposition only between cases. Combat still goes through the live input,
// range, timer and reward paths. One low-life setup exercises East Bell.
void AMarketController::InterruptPlayers()
{
    using namespace Windbell;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto* Player=CastChecked<ATraveler>(GetPawn());
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("PristonTour FAIL player interruption %d %s"),Stage,Why);
        bTour=false;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto Next=[&]()
    {
        UE_LOG(LogTemp,Display,TEXT("PLAYER_CASE %d starts=%u releases=%u hits=%u bites=%u wins=%d"),
               Stage,Hunt->Casts,Hunt->Releases,Hunt->Hits,Hunt->Bites,Hunt->Wins);
        // The Vale driver has a half-second map warm-up guard.
        ++Stage; Elapsed=.5f;
    };
    auto Place=[&](int I,double Gap)
    {
        Player->GetCharacterMovement()->StopMovementImmediately();
        const FVector P=Sites()[I].P+FVector(Gap,0,0);
        Player->SetActorLocation(FVector(P.X,P.Y,Height(P.X,P.Y)+96),false,nullptr,ETeleportType::TeleportPhysics);
    };
    if((Stage && Elapsed>8) || Hunt->Wins || Hunt->GoldEarned || Hunt->XP || Hunt->Hits>3)
    { Fail(TEXT("timeout or unearned results")); return; }
    switch(Stage)
    {
    case 0:
        ChooseSite(INDEX_NONE);
        if(Hunt->Casts || Hunt->Target!=INDEX_NONE) { Fail(TEXT("invalid site")); return; }
        Place(3,155);
        ChooseSite(3);
        Next();
        break;
    case 1:
        if(!Hunt->Released) break;
        OpenClasses();
        if(ClassesOpen() || !Hunt->BasicVisible || Hunt->Hits) { Fail(TEXT("picker guard")); return; }
        PausedStrike=Hunt->Strike;
        bBook=true;
        Next();
        break;
    case 2:
        if(Elapsed<1.02) break;
        bBook=false;
        if(Hunt->Hits || Hunt->Strike!=PausedStrike) { Fail(TEXT("pause")); return; }
        Cancel();
        Player->AddMovementInput(FVector::ForwardVector);
        Next();
        break;
    case 3:
        if(Elapsed<.62) { Player->AddMovementInput(FVector::ForwardVector); break; }
        if(Elapsed<1.01) break;
        if(Hunt->Hits || Hunt->BasicVisible || Hunt->EnemyHP) { Fail(TEXT("cancel before impact")); return; }
        Place(3,145);
        ChooseSite(3);
        Next();
        break;
    case 4:
        if(Hunt->Strike>.16) break;
        Place(6,145);
        ChooseSite(6);
        if(Hunt->BasicVisible || Hunt->Target!=6 || Hunt->Hits) { Fail(TEXT("switch")); return; }
        Next();
        break;
    case 5:
        if(!Hunt->Hits) break;
        if(Hunt->Hits!=1 || Hunt->Casts!=3 || FVector::Dist2D(Hunt->Impact,Sites()[6].P)>140)
        { Fail(TEXT("stale hit")); return; }
        Cancel();
        Next();
        break;
    case 6:
        if(Elapsed<1.33) break;
        if(Hunt->Hits!=1 || Hunt->BasicVisible || Hunt->ImpactAge<.6f) { Fail(TEXT("cancel after hit")); return; }
        Place(3,150);
        ChooseSite(3);
        Next();
        break;
    case 7:
        if(Hunt->Strike>.24) break;
        Place(3,710);
        Next();
        break;
    case 8:
        if(Elapsed<1.05) break;
        if(Hunt->Hits!=1 || Hunt->BasicVisible) { Fail(TEXT("outside range")); return; }
        Cancel();
        Place(3,150);
        ChooseSite(3);
        Next();
        break;
    case 9:
        if(!Hunt->EnemyHP || Hunt->Counter>.17f) break;
        Hunt->HP=1;
        Next();
        break;
    case 10:
        if(!Hunt->Bites || Elapsed<1.76) break;
        if(Hunt->HP!=Life(1) || Hunt->EnemyHP || Hunt->BasicVisible || Hunt->Hits!=3 ||
           FVector::Dist2D(Player->GetActorLocation(),Bell)>160)
        { Fail(TEXT("East Bell or follow-up")); return; }
        OpenClasses();
        ClassKey(EKeys::Two);
        ClassKey(EKeys::Enter);
        if(PlayerLook()!=1) { Fail(TEXT("picker after recovery")); return; }
        Next();
        break;
    case 11:
        // Next starts the stage clock at 0.5 s. Keep the last menu action
        // on screen for its full tail before closing the captured world.
        if(Elapsed<.84f) break;
        if(PlayerLook()!=1 || ClassesOpen() || Hunt->Hits!=3)
        { Fail(TEXT("unstable picker after recovery")); return; }
        int W,H;
        GetViewportSize(W,H);
        UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d player interruptions, recovery, no duplicate credits"),W,H);
        bTour=false;
        FPlatformMisc::RequestExit(false);
        break;
    }
}
#endif

#if !UE_BUILD_SHIPPING
// A repeatable crossing of the middle deck with boot bonuses and sprint
// exhaustion. Use normal movement input for the sharp changes of direction.
void AMarketController::StudyMobility(float Dt)
{
    using namespace Windbell;
    auto* Player=CastChecked<ATraveler>(GetPawn());
    auto* Body=CastChecked<UMageMesh>(Player->GetMesh());
    auto& Bag=*GetGameInstance()->GetSubsystem<UWaylightSession>();
    auto Fail=[&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp,Error,TEXT("PristonTour FAIL player mobility %d %s"),Stage,Reason);
        bTour=false;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    const int Order[]={0,1,2,3,4,5};
    const int Frame=FMath::RoundToInt((Elapsed-.5f)/Dt);
    if(!Stage || Elapsed>=13.4f)
    {
        if(Stage)
        {
            UE_LOG(LogTemp,Display,TEXT("PLAYER_ROUTE %d contacts=%u crossed=%d winded=%d speed=%.1f"),
                PlayerLook(),Body->Footfalls-PreviewStarts,Player->GetActorLocation().X<Brook(0)-500,
                bExhausted,Player->GetVelocity().Size2D());
            if(!bExhausted || Player->GetActorLocation().X>Brook(0)-500 || Body->Footfalls-PreviewStarts<24 ||
                Player->GetVelocity().Size2D()>1) { Fail(TEXT("crossing or stop")); return; }
        }
        if(Stage==UE_ARRAY_COUNT(Order))
        {
            int W,H;
            GetViewportSize(W,H);
            UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d six booted routes, sprint depletion, turns and stops"),W,H);
            bTour=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(!Stage && (!Bag.Purchase(ETradeItem::Boots) || !Bag.Apply(ETradeItem::Boots)))
        { Fail(TEXT("boot setup")); return; }
        if(Stage) Bag.UpdatePace(16,false,false);
        const int Look=Order[Stage++];
        OpenClasses();
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
        ClassKey(Keys[Look]);
        ClassKey(EKeys::Enter);
        if(PlayerLook()!=Look) { Fail(TEXT("selection")); return; }
        PreviewStarts=Body->Footfalls;
        const double X=Brook(0)+1840;
        Player->SetActorLocationAndRotation(FVector(X,0,Height(X,0)+96),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
        bExhausted=bSprint=bTourWalk=false;
        Elapsed=.5f;
        return;
    }
    const float T=Elapsed-.5f;
    bTourWalk=T<1.12f;
    if(T>=3.7f && T-Dt<3.7f) bSprint=true;
    if(T>=10 && Bag.Stamina()<2) bExhausted=true;
    const float Speed=Player->GetVelocity().Size2D();
    if((T>.65 && T<.9 && FMath::Abs(Speed-209)>4) ||
       (T>2.01 && T<2.14 && FMath::Abs(Speed-423.5f)>4) ||
       (T>5 && T<8 && FMath::Abs(Speed-529.375f)>4))
    { Fail(TEXT("booted pace")); return; }
    if(T>.2 && T<1.05) Player->AddMovementInput(-FVector::ForwardVector);
    if(T>1.54 && T<2.18) Player->AddMovementInput(FVector::RightVector);
    if(T>=2.18 && T<2.87) Player->AddMovementInput(-FVector::RightVector);
    if(T>3.28 && T<11.72) Player->AddMovementInput(-FVector::ForwardVector);
    if(T>1.1 && T<3.3) Player->Orbit(72*Dt,0);
    if(Frame%5==0)
        UE_LOG(LogTemp,Display,TEXT("PLAYER_PACE %d %.3f %.1f %.1f %d %u %.4f"),
            PlayerLook(),T,Speed,Player->GetActorRotation().Yaw,Bag.Stamina(),Body->Footfalls,Body->GetPosition());
}
#endif
