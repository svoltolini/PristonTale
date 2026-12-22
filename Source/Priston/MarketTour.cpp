#include "MarketPlay.h"
#include "PristonPerf.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "SunwellSurvey.h"
#include "VFXSurvey.h"
#include "Apothecary.h"
#include "Windbell.h"
#include "Waylight.h"
#include "WindbellRim.h"
#include "SunwellSound.h"
#include "SunwellCast.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"
#include "MarketSquare.h"
#include "MarketPlaces.h"
#include "PristonClimate.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameInstance.h"
#include "MarketRoutes.h"
#include "MarketPortal.h"
#include "CivicSquare.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Camera/CameraActor.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/SkeletalMesh.h"
#include "EngineUtils.h"
#include "TownFigure.h"
#include "Mage.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

#if !UE_BUILD_SHIPPING
#include "Facets.h"
#include "NavMesh/RecastNavMesh.h"

// Test the same visible nameplate and canvas transform used for a real click.
// The projected head position is below the label in the Atlas HUD.
TOptional<FVector2D> AMarketHUD::ResidentLabelCentre(const ATownGuide* Resident) const
{
    for(const auto& Tag:NameTags)
        if(Tag.Owner.Get()==Resident) return Tag.Rect.GetCenter()+CanvasOrigin;
    return {};
}

namespace
{
// Opt-in fixed-step capture. The audio sidecar contains the matching town
// mix. The cue log identifies each exact source take, including cuts on exit.
struct FResidentRecording
{
    TUniquePtr<FArchive> Picture, Bed;
    FSunwellSound Sound{3261};
    int32 Frames=0, Requests=0;
    FString Previous;
    bool Error=false;
    void Write(int32 W,int32 H,const TArray<FColor>& Pixels)
    {
        if(!Picture || W*H!=Pixels.Num() || Frames>=Requests) { Error=true; return; }
        Picture->Serialize(const_cast<FColor*>(Pixels.GetData()),int64(Pixels.Num())*sizeof(FColor));
        ++Frames;
    }
    bool Sample(ATraveler* Player,const FString& Take,int Stage)
    {
        if(Stage==15)
        {
            UGameViewportClient::OnScreenshotCaptured().RemoveAll(this);
            Picture.Reset();
            Bed.Reset();
            UE_LOG(LogTemp,Display,TEXT("Resident film %d frames requested %d"),Frames,Requests);
            return !Error && Frames==Requests && Frames>0;
        }
        if(!Picture)
        {
            const FString File=FPaths::ProjectSavedDir()/TEXT("SunwellPeople");
            Picture.Reset(IFileManager::Get().CreateFileWriter(*(File+TEXT(".bgra"))));
            Bed.Reset(IFileManager::Get().CreateFileWriter(*(File+TEXT(".pcm"))));
            if(!Picture || !Bed) return false;
            UGameViewportClient::OnScreenshotCaptured().AddRaw(this,&FResidentRecording::Write);
            UE_LOG(LogTemp,Display,TEXT("Resident film path %s"),*FPaths::ConvertRelativePathToFull(File));
        }
        if(Take!=Previous)
        {
            UE_LOG(LogTemp,Display,TEXT("Resident cue %d %s"),Requests,Take.IsEmpty()?TEXT("cut"):*Take);
            Previous=Take;
        }
        auto* Clock=Player->GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
        auto Mix=FSunwellMix::At(Player->GetActorLocation(),Player->Heading(),*Clock,.54f,0,0,false);
        Mix.SetMusicLevel(.48f);
        int16 Block[1600];
        Sound.Render(Mix,Block,800);
        Bed->Serialize(Block,sizeof(Block));
        ++Requests;
        FScreenshotRequest::RequestScreenshot(false);
        return !Error && !Bed->IsError() && !Picture->IsError();
    }
};
bool CheckRoundOvers()
{
    for(double Radius : {1.,4.})
    {
        const FVector Size(28,87,17);
        const FRotator Rotation(11,81,26);
        MarketArt::FFacets Part;
        Part.RoundedBox(FVector::ZeroVector,Size,FLinearColor::White,Radius,Rotation);
        const int Count=Part.Points.Num();
        if(Count!=(Radius==1. ? 24 : 48) || Part.Indices.Num()!=(2*Count-4)*3) return false;
        FBox Bounds(ForceInit);
        for(int K=0;K<Count;++K)
        {
            if(!Part.Normals[K].IsUnit()) return false;
            Bounds+=Rotation.UnrotateVector(Part.Points[K]);
        }
        if(!Bounds.GetSize().Equals(Size,.001)) return false;
        // The exterior must be front-facing, including all mirrored corners.
        for(int I=0;I<Part.Indices.Num();I+=3)
        {
            const int A=Part.Indices[I], B=Part.Indices[I+1], D=Part.Indices[I+2];
            const FVector Cross=(Part.Points[B]-Part.Points[A])^(Part.Points[D]-Part.Points[A]);
            if((Cross|Part.Points[A])>=0. || (Cross|Part.Normals[A])>=0.) return false;
        }
    }
    return true;
}

// Flood only traversable polygons connected to the actual player start.
// Area is in cm². The old 119 m square included water and buildings, so
// four times its entire footprint gives a conservative walkable target.
double ReachableSquareMetres(UWorld* World, FVector Origin,FBox* Extents=nullptr)
{
    const auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
    if(!Nav) return 0;
    const auto* Mesh=Cast<ARecastNavMesh>(Nav->GetDefaultNavDataInstance());
    FNavLocation Start;
    if(!Mesh || !Nav->ProjectPointToNavigation(Origin,Start,FVector(50,50,80),Mesh)) return 0;
    const bool CheckVale=Extents && Windbell::InVale(World);
    TArray<NavNodeRef> Queue{Start.NodeRef}, Adjacent;
    TSet<NavNodeRef> Visited;
    Visited.Add(Start.NodeRef);
    TArray<FVector> Vertices;
    double Area=0;
    for(int I=0;I<Queue.Num();++I)
    {
        // Detour's dtTriArea2D is a signed double area in UE 5.9.
        // Sum the XY triangles explicitly, independent of winding.
        Vertices.Reset();
        if(!Mesh->GetPolyVerts(Queue[I],Vertices)) return 0;
        if(Extents) for(const FVector& V:Vertices)
        {
            // A tiny rasterisation allowance is fine. No reachable polygon
            // should escape through a join between two sections of treeline.
            if(CheckVale && Windbell::Rim::Margin(V.X,V.Y)<-100.)
            {
                UE_LOG(LogTemp,Error,TEXT("PristonTour outside the vale at %s"),*V.ToString());
                return 0;
            }
            *Extents+=V;
        }
        for(int K=2;K<Vertices.Num();++K)
            Area+=.5*FMath::Abs(((Vertices[K-1]-Vertices[0])^(Vertices[K]-Vertices[0])).Z);
        Adjacent.Reset();
        Mesh->GetPolyNeighbors(Queue[I],Adjacent);
        for(NavNodeRef Neighbor : Adjacent)
        {
            if(!Neighbor || Visited.Contains(Neighbor)) continue;
            Visited.Add(Neighbor);
            Queue.Add(Neighbor);
        }
    }
    return Area/10000.;
}

// Sample clear skies at the normal play rate. Verify that both ramps last
// minutes, the changes are monotone and the windows follow distinct curves.
bool CheckTwilight()
{
    for(const auto Season:{EPristonSeason::Spring,EPristonSeason::Summer,EPristonSeason::Autumn,EPristonSeason::Winter})
    {
        auto* Clock=NewObject<UPristonCalendar>();
        Clock->Start(0,4292,Season,false);
        FPristonTwilight Light;
        int Dawn=0,Dusk=0;
        for(int S=0;S<3600;++S)
        {
            const auto Before=Light;
            Light.Advance(Clock->SolarAltitude(),0,Clock->Weights.A,1.f);
            if(S>0)
            {
                auto Smooth=[&](float Past,float Current)
                {
                    const float Delta=(Current-Past)*(S<=1800?-1.f:1.f);
                    return Delta>=-.0001f && Delta<.012f;
                };
                if(!Smooth(Before.Street,Light.Street) || !Smooth(Before.Fire,Light.Fire) ||
                   !Smooth(Before.Supper,Light.Supper) || !Smooth(Before.Evening,Light.Evening) ||
                   !Smooth(Before.Late,Light.Late)) return false;
            }
            if(Light.Fire>.01f && Light.Fire<.99f)
            {
                if(S<1800) ++Dawn;
                else ++Dusk;
            }
            Clock->Advance(1.f,60.f,false);
        }
        if(Dawn<160 || Dusk<160 || Light.Late<.999f) return false;
        UE_LOG(LogTemp,Display,TEXT("PristonTour season=%d fire fade dawn=%ds dusk=%ds"),int32(Season),Dawn,Dusk);
    }
    return true;
}

// A brief flurry, a pause and a second shower must carry the same snowpack
// between them, independently of the frame rate or the preview key.
bool CheckSnowpack()
{
    for (int Hz : {1,60})
    {
        auto* State=NewObject<UPristonCalendar>();
        State->Start(10,4292,EPristonSeason::Winter,false);
        const float Base=State->Cover;
        auto Run=[&](int Seconds,bool bBuilding)
        {
            for(int Frame=0;Frame<Seconds*Hz;++Frame)
            {
                const float Old=State->Cover;
                State->Advance(1.f/Hz,60.f,false);
                const float Change=(State->Cover-Old)*Hz;
                if (State->Cover<Base || State->Cover>1.f ||
                    (bBuilding ? Change<0 || Change>.006f : Change>0 || Change<-.0015f)) return false;
            }
            return true;
        };
        State->ToggleShower();
        if(!Run(30,true) || State->Cover<.62f || State->Cover>.67f) return false;
        State->ToggleShower();
        if(!Run(45,false) || State->Cover<.56f || State->Cover>.61f) return false;
        State->ToggleShower();
        if(!Run(90,true) || State->FreshSnow()<.999f) return false;
        State->ToggleShower();
        if(!Run(195,false) || FMath::Abs(State->Cover-.74f)>.01f) return false;
        if(!Run(200,false) || State->Cover!=Base || State->FreshSnow()!=0) return false;
    }
    return true;
}

// Simulate an entire eight-day year with the same runtime solver. Serialize
// mid-year and compare every subsequent tick without touching the player save.
bool CheckCalendar()
{
    auto* A=NewObject<UPristonCalendar>();
    A->Start(0,4292,EPristonSeason::Spring,false);
    UPristonCalendar* B=nullptr;
    int RainSeconds=0, SnowSeconds=0, Storms=0, LastEnd=0;
    bool bStorm=false;
    for (int I=1;I<=28801;++I)
    {
        const float OldCloud=A->Cloud;
        A->Advance(1.f,60.f,true);
        if (FMath::Abs(A->Cloud-OldCloud)>.021f || A->Hour<0 || A->Hour>=24.) return false;
        if (I%3600==1)
        {
            if (FMath::Abs(A->Hour-1./150.)>.001 || A->DayOfSeason()!=1+(I/3600)%2 ||
                int32(A->Season())!=(I/7200)%4) return false;
        }
        if (A->Rain>0) ++RainSeconds;
        if (A->Snow>0) ++SnowSeconds;
        const bool bNow=A->Rain>0 || A->Snow>0;
        if (bNow && !bStorm)
        {
            if (A->Cloud<.68f || I-LastEnd<705 || (A->Snow>0)!=(A->Season()==EPristonSeason::Winter))
                return false;
            ++Storms;
        }
        if (!bNow && bStorm) LastEnd=I;
        bStorm=bNow;
        if (B)
        {
            B->Advance(1.f,60.f,true);
            if (A->Hour!=B->Hour || A->Rain!=B->Rain || A->Snow!=B->Snow ||
                A->Cover!=B->Cover || A->Wind!=B->Wind || A->Weights!=B->Weights) return false;
        }
        if (I==7250)
        {
            TArray<uint8> Bytes;
            if (!UGameplayStatics::SaveGameToMemory(A,Bytes)) return false;
            B=Cast<UPristonCalendar>(UGameplayStatics::LoadGameFromMemory(Bytes));
            if (!B) return false;
        }
    }
    UE_LOG(LogTemp,Display,TEXT("PristonTour calendar 3600s/day 8 days, %d storms, rain %ds, snow %ds, save/load matched"),
        Storms,RainSeconds,SnowSeconds);
    return RainSeconds>0 && SnowSeconds>0 && RainSeconds+SnowSeconds<5760;
}
}
#endif

// Exercise the controller through real key events, without moving the user's OS cursor.
void AMarketController::AdvanceTour(float Dt)
{
#if !UE_BUILD_SHIPPING
    auto* Player = Cast<ATraveler>(GetPawn());
    if (!Player) return;
    const FVector Here = Player->GetActorLocation();
    const double Now = FPlatformTime::Seconds();
    if (Stage>0 && Stage<7 && LastFrame>0) FrameTimes.Add((Now-LastFrame)*1000);
    if(SunwellSurvey::Timing() && LastFrame>0)
        SunwellSurvey::Sample((Now-LastFrame)*1000,Stage,Room,RoomPhase);
    const double FrameMs=(Now-LastFrame)*1000;
    if(LastFrame>0 && !bCapture && FParse::Param(FCommandLine::Get(),TEXT("ResidentsWalk")))
    {
        if((Stage==7 || Stage==8 || Stage==40 || Stage==41) && InDialogue() && GetViewTarget()==Portrait)
            PortraitTimes.Add(FrameMs);
        if(Stage==38 || Stage==39) StreetTimes.Add(FrameMs);
    }
    LastFrame = Now;
    Elapsed += Dt;
    if(FParse::Param(FCommandLine::Get(),TEXT("FXSurvey")) && (Elapsed<3 || VFXSurvey::Visit(*this,Dt,false))) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("FXFilm")))
    {
        FString Take;
        if(LightingStage!=INDEX_NONE)
        {
            static const TCHAR* Weather[]={TEXT("Afternoon"),TEXT("Rain"),TEXT("Clearing"),TEXT("Dusk"),
                TEXT("Night"),TEXT("Dawn"),TEXT("Noon")};
            if(LightingStage>=0 && LightingStage<UE_ARRAY_COUNT(Weather)) Take=Weather[LightingStage];
        }
        else if(RoomPhase>=13 && RoomPhase<18)
            Take=Room==MarketPlaces::Inn?TEXT("Hearth"):RoomPhase==17?TEXT("Street"):TEXT("Threshold");
        else if(FishPhase>=1 && FishPhase<=3) Take=TEXT("Trout");
        else if(Stage>=75 && Stage<=78) Take=TEXT("Waylight");
        else if(Stage==79 && Elapsed<3.2f) Take=TEXT("Trail");
        else if(Stage>=32 && Stage<=36 && FParse::Param(FCommandLine::Get(),TEXT("PortalWalk"))) Take=TEXT("Seal");
        PristonFilm::Record(*this,Dt,Take,Here,Room,true);
    }
    auto Next = [&]() { ++Stage; Elapsed=0; };
    auto Fail = [&](const TCHAR* Reason)
    {
        UE_LOG(LogTemp, Error, TEXT("PristonTour FAIL stage=%d reason=%s position=%s"),Stage,Reason,*Here.ToString());
        bTour = false;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    FViewport* Viewport = GetWorld()->GetGameViewport()->Viewport;
    const auto Device = FInputDeviceId::CreateFromInternalId(0);
    auto Key = [&](FKey K, EInputEvent Event)
    {
        if(K==EKeys::LeftMouseButton) CapturePointerInput(Event);
        Super::InputKey(FInputKeyEventArgs(Viewport,Device,K,Event,Event==IE_Released ? 0.f : 1.f,
            false,FPlatformTime::Cycles64()));
    };
    auto MoveMouse = [&](FKey K, float Value)
    {
        Super::InputKey(FInputKeyEventArgs(Viewport,Device,K,Value,Dt,1,FPlatformTime::Cycles64()));
    };
    auto ClickWorld = [&](FVector WorldPoint)
    {
        FVector2D Screen;
        if (!ProjectWorldLocationToScreen(WorldPoint,Screen)) { Fail(TEXT("projection")); return; }
        TestCursor=Screen;
        Key(EKeys::LeftMouseButton,IE_Pressed);
    };
    // A pending view target can still be partway through its blend.
    // Capture the settled counter and speaker before selecting a purchase.
    auto AtCounter=[&]()
    {
        return !Portrait || (GetViewTarget()==Portrait && PlayerCameraManager &&
            PlayerCameraManager->GetCameraLocation().Equals(Portrait->GetActorLocation(),1.));
    };
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("ResidentFilm"));
    if(Film && Stage>0)
    {
        static FResidentRecording Recorder;
        if(!FMath::IsNearlyEqual(Dt,1.f/30,.001f) || bCapture ||
           !Recorder.Sample(Player,IsValid(Speech) && Speech->Sound ? Speech->Sound->GetName() : FString(),Stage))
        { Fail(TEXT("resident recording requires tour at fixed 30 fps")); return; }
    }
    if(Stage==150) { CheckPearWalk(Dt,FrameMs); return; }
    const bool Silent=FParse::Param(FCommandLine::Get(),TEXT("SilentResidents"));
    if(Silent && IsValid(Speech)) { Fail(TEXT("missing-audio fallback spawned a voice")); return; }
    const bool CheckPlayback=!Silent && GetWorld()->AllowAudioPlayback() &&
        !FParse::Param(FCommandLine::Get(),TEXT("NoSound"));
    const bool LongWalk=Stage==16 || Stage==18 || Stage==25 || Stage==29 || Stage==31 || Stage==49 ||
                        Stage==79 || Stage==87 || Stage==89 || Stage==102 || Stage==115 || Stage==162 || Stage==163;
    if (Elapsed>(Stage==0 ? 65 : LongWalk ? 95 : 20)) { Fail(TEXT("timeout")); return; }
    if(Stage>=130 && Stage<150)
    {
        const auto* UI=CastChecked<AMarketHUD>(GetHUD());
        for(FKey K:{EKeys::LeftMouseButton,EKeys::Tab,EKeys::E,EKeys::Q,EKeys::L,EKeys::Escape})
            if(IsInputKeyDown(K)) Key(K,IE_Released);
        if(Elapsed<.68f) return;
        auto Press=[&](FKey K) { Key(K,IE_Pressed); Next(); };
        auto ClickAt=[&](FVector2D At) { TestCursor=At; Press(EKeys::LeftMouseButton); };
        auto Shot=[&](const TCHAR* Name)
        {
            if(bCapture) FScreenshotRequest::RequestScreenshot(FString(Name),true,false);
        };
        switch(Stage)
        {
        case 130:
            if(!UI->HasHudArt() || WideMap() || !RoutesOpen()) { Fail(TEXT("HUD startup")); return; }
            ClickAt(UI->MinimapCentre());
            break;
        case 131:
            if(!WideMap() || !Path.IsEmpty()) { Fail(TEXT("map click leaked")); return; }
            TestCursor.Reset();
            Press(EKeys::L);
            break;
        case 132:
            if(RoutesOpen() || UI->OverRoute(UI->RouteCenter())) { Fail(TEXT("route collapse")); return; }
            Shot(TEXT("MarketHudWide.png"));
            ClickAt(UI->SprintCentre());
            break;
        case 133:
            if(!Sprinting() || !Path.IsEmpty()) { Fail(TEXT("sprint control")); return; }
            Press(EKeys::E);
            break;
        case 134:
            if(Sprinting()) { Fail(TEXT("sprint key")); return; }
            TestCursor.Reset();
            Press(EKeys::Tab);
            break;
        case 135:
            if(WideMap() || !UI->LessonButton(EWaylightAction::FindTeacher).IsSet())
                { Fail(TEXT("map zoom or teacher")); return; }
            GetGameInstance()->GetSubsystem<UWaylightSession>()->Teach();
            Press(EKeys::Q);
            break;
        case 136:
            if(!ChoosingWaylight() || !UI->LessonButton(EWaylightAction::Fountain).IsSet() ||
                !UI->LessonButton(EWaylightAction::Gate).IsSet()) { Fail(TEXT("skill chooser")); return; }
            Shot(TEXT("MarketHudSkill.png"));
            Press(EKeys::Q);
            break;
        case 137:
            if(ChoosingWaylight() || !UI->TradeButton(ETradeAction::Bag).IsSet())
                { Fail(TEXT("skill close or inventory")); return; }
            Shot(TEXT("MarketHud.png"));
            ClickAt(*UI->TradeButton(ETradeAction::Bag));
            break;
        case 138:
            if(!BagOpen() || UI->OverMap(UI->LocalPixel(UI->MinimapCentre())))
                { Fail(TEXT("bag focus")); return; }
            Press(EKeys::Escape);
            break;
        case 139:
            if(BagOpen()) { Fail(TEXT("close inventory")); return; }
            ClickAt(UI->GraphicsCenter());
            break;
        case 140:
            if(!GraphicsOpen()) { Fail(TEXT("graphics slot")); return; }
            Press(EKeys::Escape);
            break;
        case 141:
            if(GraphicsOpen()) { Fail(TEXT("close graphics")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour HUD passed map, route collapse, sprint, skill, bag and graphics"));
            Stage=15;
            Elapsed=0;
            break;
        default: Fail(TEXT("unknown HUD stage"));
        }
        return;
    }
    if(Stage>=100 && Stage<130)
    {
        using A=ETradeAction;
        using I=ETradeItem;
        const auto* UI=CastChecked<AMarketHUD>(GetHUD());
        auto& Bag=*GetGameInstance()->GetSubsystem<UWaylightSession>();
        for(FKey K:{EKeys::LeftMouseButton,EKeys::V,EKeys::Escape,EKeys::I,EKeys::One,EKeys::Two,EKeys::Three})
            if(IsInputKeyDown(K)) Key(K,IE_Released);
        // The screenshot writer can delay input dispatch on the next frame.
        if(Elapsed<.58f || GetWorld()->GetRealTimeSeconds()<NextServiceClick) return;
        auto Press=[&](FKey K) { Key(K,IE_Pressed); Next(); };
        auto Select=[&](A Action,I Item=I::Count)
        {
            TestCursor=UI->TradeButton(Action,Item);
            if(!TestCursor.IsSet()) { Fail(TEXT("missing trade button")); return; }
            const auto* Hit=UI->TradeAt(UI->LocalPixel(*TestCursor));
            if(!Hit || Hit->Action!=Action || Hit->Item!=Item) { Fail(TEXT("trade hit box")); return; }
            Press(EKeys::LeftMouseButton);
        };
        auto Shot=[&](const TCHAR* Name)
        {
            if(bCapture) FScreenshotRequest::RequestScreenshot(FString(Name),true,false);
        };
        switch(Stage)
        {
        case 100: Press(EKeys::V); break;
        case 101: Select(A::FindReto); break;
        case 102:
            if(!InDialogue() || !AtCounter()) return;
            Shot(TEXT("MarketOutfit.png"));
            Select(A::Buy,I::Boots);
            break;
        case 103: Select(A::Buy,I::Belt); break;
        case 104: Select(A::Buy,I::Clasp); break;
        case 105:
            ReadLine(); // A replay leaves service, confirmation and inventory untouched.
            if(Bag.Coins()!=5 || Bag.Purchase(I::Clasp)) { Fail(TEXT("purchase guard")); return; }
            Press(EKeys::Escape); break;
        case 106: Press(EKeys::I); break;
        case 107: Select(A::Select,I::Boots); break;
        case 108: Select(A::Apply,I::Boots); break;
        case 109: Select(A::Select,I::Belt); break;
        case 110: Select(A::Apply,I::Belt); break;
        case 111: Select(A::Select,I::Clasp); break;
        case 112: Select(A::Apply,I::Clasp); break;
        case 113:
            if(Bag.Limit()!=6 || !Bag.Equipped(I::Boots) || Bag.ManaLimit()!=2 ||
               Bag.Sell(I::Boots) || Bag.UpdatePace(0,false,true)<1.09f) { Fail(TEXT("gear bonuses")); return; }
            Shot(TEXT("MarketBag.png"));
            Next();
            break;
        case 114: Select(A::FindLukas); break;
        case 115:
            if(!InDialogue() || !AtCounter()) return;
            Select(A::Preview);
            break;
        case 116:
            Shot(TEXT("MarketForge.png"));
            Select(A::CancelForge);
            break;
        case 117:
            ReadLine(); // A replay leaves service, confirmation and inventory untouched.
            if(Bag.Coins()!=5 || Bag.Quantity(I::Sunstone)!=1 || !Bag.Equipped(I::Clasp))
                { Fail(TEXT("cancelled forge spent items")); return; }
            Select(A::Preview);
            break;
        case 118: Select(A::Forge); break;
        case 119:
            ReadLine(); // A replay leaves service, confirmation and inventory untouched.
            if(Bag.Coins()!=3 || Bag.Quantity(I::Sunstone) || Bag.Quantity(I::Clasp) ||
               Bag.ManaLimit()!=3 || !Bag.Equipped(I::SunClasp) || Bag.Forge() || Bag.Purchase(I::Clasp))
                { Fail(TEXT("forge transaction")); return; }
            Shot(TEXT("MarketForged.png"));
            Press(EKeys::Escape);
            break;
        case 120:
            if(!Bag.Apply(I::Boots) || !Bag.Sell(I::Boots) || Bag.Quantity(I::Boots) ||
                Bag.UpdatePace(0,false,true)!=1 || !Bag.Buy() || !Bag.Buy() || !Bag.Buy() || Bag.Apply(I::Belt))
                { Fail(TEXT("unequip and capacity")); return; }
            Bag.Teach();
            Press(EKeys::Two);
            break;
        case 121:
            if(Bag.ManaNow()!=2 || Bag.Bottles()!=2 || Bag.Apply(I::SunClasp))
                { Fail(TEXT("mana slot or clasp removal")); return; }
            Press(EKeys::One);
            break;
        case 122:
            if(Bag.Quantity(I::Life)!=1) { Fail(TEXT("wasted life potion")); return; }
            Bag.UpdatePace(4,true,true);
            Press(EKeys::Three);
            break;
        case 123:
            if(Bag.Quantity(I::Endurance) || Bag.Stamina()!=100)
                { Fail(TEXT("stamina potion")); return; }
            Shot(TEXT("MarketOutfitBelt.png"));
            UE_LOG(LogTemp,Display,TEXT("PristonTour Outfit passed purchases, equipment, forge, cancellation, quick slots"));
            Stage=15;
            Elapsed=0;
            break;
        default: Fail(TEXT("unknown outfit stage"));
        }
        return;
    }
    // Isolated listening test. First the ordinary story branch must pass the
    // existing checks. Then audition each contextual reading at that post.
    // This does not change the resident day, inventory or story conditions.
    if((Stage==8 || Stage==40) && FParse::Param(FCommandLine::Get(),TEXT("AudioReadings")))
    {
        if(!CheckPlayback || !Guide() || !InDialogue()) { Fail(TEXT("context needs a voiced visit")); return; }
        if(Elapsed<.2f || ReadingAloud()) return;
        if(ReadingKey!=TEXT("Context"))
        {
            const auto& Speaker=SunwellCast::At(Guide()->ResidentIndex);
            ReadingKey=TEXT("Context");
            DialogueText=SunwellCast::Context(Speaker.Role);
            ReadLine();
            if(!IsValid(Speech) || Line().IsEmpty() || !Line().EqualTo(DialogueText))
            { Fail(TEXT("context reading or subtitle")); return; }
            Elapsed=0;
            return;
        }
    }
    if(Stage>=70 && Stage<=90)
    {
        // Exercise the real HUD rectangles through the same input path as a traveller.
        using E=EWaylightAction;
        const auto* UI=CastChecked<AMarketHUD>(GetHUD());
        auto& Lesson=*GetGameInstance()->GetSubsystem<UWaylightSession>();
        for(FKey K:{EKeys::LeftMouseButton,EKeys::Escape})
            if(IsInputKeyDown(K)) Key(K,IE_Released);
        if(Elapsed<.55f || GetWorld()->GetRealTimeSeconds()<NextServiceClick) return;
        auto BuyMana=[&]()
        {
            TestCursor=UI->TradeButton(ETradeAction::Buy,ETradeItem::Mana);
            if(!TestCursor.IsSet()) { Fail(TEXT("missing mana purchase")); return; }
            Key(EKeys::LeftMouseButton,IE_Pressed);
            Next();
        };
        auto Select=[&](E Action)
        {
            TestCursor=UI->LessonButton(Action);
            if(!TestCursor.IsSet() || UI->LessonAt(UI->LocalPixel(*TestCursor))!=Action)
            {
                Fail(TEXT("missing or overlapping Waylight button"));
                return;
            }
            Key(EKeys::LeftMouseButton,IE_Pressed);
            Next();
        };
        auto Shot=[&](const TCHAR* Name)
        {
            if(bCapture) FScreenshotRequest::RequestScreenshot(FString(Name),true,false);
        };
        switch(Stage)
        {
        case 70:
            for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
            {
                if(SunwellCast::At(It->ResidentIndex).Service!=SunwellCast::EService::Lesson) continue;
                ClickWorld(It->GetActorLocation());
                Next();
                return;
            }
            Fail(TEXT("missing teacher"));
            break;
        case 71:
            if(!InDialogue()) break;
            if(Lesson.Learned() || Lesson.Coins()!=12) { Fail(TEXT("initial lesson")); break; }
            Select(E::Teach);
            break;
        case 72:
            ReadLine(); // A replay leaves service, confirmation and inventory untouched.
            if(!Lesson.Learned() || !Lesson.Charged()) { Fail(TEXT("learning Waylight")); break; }
            Shot(TEXT("MarketLesson.png"));
            Select(E::Practise);
            break;
        case 73:
            if(InDialogue() || !bPickingLight) { Fail(TEXT("practice menu")); break; }
            Key(EKeys::Escape,IE_Pressed);
            Next();
            break;
        case 74:
            if(bPickingLight || !Lesson.Charged()) { Fail(TEXT("cancel practice")); break; }
            if(FParse::Param(FCommandLine::Get(),TEXT("FXClassAtLesson")))
            {
                static int Phase=0;
                if(!Phase) { OpenClasses(); ++Phase; Elapsed=0; return; }
                if(Phase<4 && !ClassesOpen()) { Fail(TEXT("lesson preview")); return; }
                if(Phase==1) { Shot(TEXT("MarketLessonCleric.png")); ++Phase; Elapsed=0; return; }
                if(Phase==2) { ClassKey(EKeys::One); ClassKey(EKeys::SpaceBar); ++Phase; Elapsed=0; return; }
                if(Phase==3) { Shot(TEXT("MarketLessonCourt.png")); ++Phase; Elapsed=0; return; }
                if(Phase==4) { Shot(TEXT("MarketCourtRest.png")); ++Phase; Elapsed=0; return; }
                if(Phase==5) { ClassKey(EKeys::Escape); ++Phase; Elapsed=0; return; }
                if(ClassesOpen() || PlayerLook()!=Lesson.PlayerLook) { Fail(TEXT("lesson restore")); return; }
                Shot(TEXT("MarketLessonReturn.png"));
            }
            Select(E::Choose);
            break;
        case 75: Select(E::Fountain); break;
        case 76:
            if(Lesson.Charged() || Sparks.Num()<100 || !Path.IsEmpty() ||
                FVector::Dist2D(Sparks.Last(),MarketRoutes::Market)>120)
                { Fail(TEXT("fountain trail without movement")); break; }
            Shot(TEXT("MarketWaylight.png"));
            Select(E::Choose);
            break;
        case 77: Select(E::Gate); break;
        case 78:
            if(Sparks.IsEmpty() || FVector::Dist2D(Sparks.Last(),MarketRoutes::Market)>120 || NoticeText.IsEmpty())
                { Fail(TEXT("empty mana guard")); break; }
            Select(E::FindMerchant);
            break;
        case 79:
            if(!InDialogue()) break;
            if(SunwellCast::At(Guide()->ResidentIndex).Service!=SunwellCast::EService::Potions)
                { Fail(TEXT("find Silvan")); break; }
            if(!AtCounter()) break;
            Shot(TEXT("MarketShop.png"));
            BuyMana();
            break;
        case 80:
            ReadLine(); // A replay leaves service, confirmation and inventory untouched.
            if(Lesson.Bottles()!=1 || Lesson.Coins()!=11) { Fail(TEXT("first draught")); break; }
            Shot(TEXT("MarketPurchase.png"));
            BuyMana();
            break;
        case 81:
            if(Lesson.Bottles()!=2 || Lesson.Coins()!=10 || Lesson.Buy() || UI->TradeButton(ETradeAction::Buy,ETradeItem::Mana).IsSet())
                { Fail(TEXT("potion capacity")); break; }
            Key(EKeys::Escape,IE_Pressed);
            Next();
            break;
        case 82: Select(E::Drink); break;
        case 83:
            if(!Lesson.Charged() || Lesson.Bottles()!=1) { Fail(TEXT("restore mana")); break; }
            Select(E::Drink);
            break;
        case 84:
            if(!Lesson.Charged() || Lesson.Bottles()!=1) { Fail(TEXT("full mana guard")); break; }
            Select(E::Choose);
            break;
        case 85: Select(E::Gate); break;
        case 86:
            if(FVector::Dist(Here,PlayerCameraManager->GetCameraLocation())<360)
                { Fail(TEXT("camera blocked after leaving Silvan")); break; }
            if(Lesson.Charged() || Sparks.IsEmpty() || !Path.IsEmpty() ||
                FMath::Abs(Sparks.Last().X-(MarketRoutes::GateX+440))>120)
                { Fail(TEXT("gate trail from market")); break; }
            Shot(TEXT("MarketGateTrail.png"));
            if(FParse::Param(FCommandLine::Get(),TEXT("AudioOutcomes")))
            {
                const FVector Landing=Sparks.Last();
                GoTo(Landing,false);
                if(Path.IsEmpty()) { Fail(TEXT("no gate approach")); break; }
                Next();
                break;
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour Waylight passed lesson, practice, cancel, two casts, merchant, coins and full mana"));
            Stage=15;
            Elapsed=0;
            break;
        case 87:
            if(!Path.IsEmpty()) break;
            if(!Sparks.IsEmpty() || FVector::Dist2D(Here,FVector(MarketRoutes::GateX+440.,0,0))>=130.)
            { Fail(TEXT("gate trail arrival")); break; }
            if(!Lesson.Drink() || !Lesson.SpendMana()) { Fail(TEXT("last draught")); break; }
            Next();
            break;
        case 88:
        {
            // A disposable test inventory. Space accepted purchases apart so
            // their mixer acknowledgements can be inspected independently.
            using I=ETradeItem;
            if(Lesson.Coins()>0)
            {
                const I Item=Lesson.Coins()==10?I::Boots:Lesson.Coins()==7?I::Belt:
                    Lesson.Coins()==5?I::Clasp:Lesson.Coins()==3?I::Bread:Lesson.Coins()==2?I::Endurance:I::Life;
                if(!Lesson.Purchase(Item)) { Fail(TEXT("outcome inventory")); break; }
                Elapsed=0;
                break;
            }
            Lesson.UpdatePace(2.f,true,true);
            const int Before=Lesson.Stamina();
            if(!Lesson.Apply(I::Bread) || Lesson.Stamina()<=Before || !Lesson.CanRest())
            { Fail(TEXT("bread or restore condition")); break; }
            UseWaylight(E::FindTeacher);
            Next();
            break;
        }
        case 89:
            if(!InDialogue() || !AtCounter()) break;
            Select(E::Teach);
            break;
        case 90:
            if(Lesson.ManaNow()!=1 || Lesson.CanRest() || Lesson.Coins()!=0 || Lesson.Bottles()!=0)
            { Fail(TEXT("teacher restore")); break; }
            Cancel();
            UE_LOG(LogTemp,Display,TEXT("PristonTour Waylight arrival, bread and free restore passed"));
            Stage=15;
            Elapsed=0;
            break;
        default: Fail(TEXT("unknown lesson stage"));
        }
        return;
    }
    if (LightingStage != INDEX_NONE)
    {
        // Keep the starting camera still. Exercise the preview key, including midnight.
        if (IsInputKeyDown(EKeys::N)) Key(EKeys::N,IE_Released);
        if (IsInputKeyDown(EKeys::R)) Key(EKeys::R,IE_Released);
        TActorIterator<AMarketSquare> Square(GetWorld());
        if (!Square) { Fail(TEXT("missing market")); return; }
        GustLow=FMath::Min(GustLow,Square->WindStrength());
        GustHigh=FMath::Max(GustHigh,Square->WindStrength());
        if (LightingStage==4 && Elapsed>3.1f)
        {
            TInlineComponentArray<UPointLightComponent*> Torches(*Square);
            for (auto* Point : Torches)
            {
                if (Point->AttenuationRadius!=581) continue;
                FlameLow=FMath::Min(FlameLow,Point->Intensity);
                FlameHigh=FMath::Max(FlameHigh,Point->Intensity);
                break;
            }
        }
        if (Elapsed < 4) return;
        if (LightingStage==0 && !CheckTwilight()) { Fail(TEXT("natural light transitions")); return; }
        if (LightingStage==4)
        {
            const float Swing=FlameHigh/FMath::Max(FlameLow,1.f);
            if (Swing<1.025f || Swing>1.225f || GustHigh-GustLow<.35f)
                { Fail(TEXT("torch flicker or changing wind")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour flame min=%.0f max=%.0f wind=%.2f..%.2f"),
                FlameLow,FlameHigh,GustLow,GustHigh);
        }
        const double Times[] = {15.,15.,15.,17.25,22.,6.75,12.};
        const TCHAR* Views[] = {TEXT("Afternoon"),TEXT("Rain"),TEXT("Clearing"),TEXT("Sunset"),TEXT("Night"),TEXT("Dawn"),TEXT("Noon")};
        const double Hour = Square->Hour();
        if (Hour <= Times[LightingStage] || Hour > Times[LightingStage]+.32)
            { Fail(TEXT("clock or preview input")); return; }
        TInlineComponentArray<UPointLightComponent*> Points(*Square);
        Points.RemoveAll([](const UPointLightComponent* Point){ return !Point->IsVisible(); });
        int32 Lit = 0;
        for (const auto* Point : Points) if (Point->Intensity > 0) ++Lit;
        const bool bClear=LightingStage==0 || LightingStage==2 || LightingStage==6;
        if (!Square->WeatherReady() || FMath::Abs(Square->RainAmount()-(LightingStage==1?1.f:0.f))>.01 ||
            (LightingStage==1 && Square->Wetness()<.95f) || (LightingStage==2 && Square->Wetness()<.55f) ||
            (LightingStage==6 && Square->Wetness()>.08f))
            { Fail(TEXT("rain, drying or wind")); return; }
        const auto& Light=Square->NightLevels();
        UE_LOG(LogTemp,Display,TEXT("PristonTour %s street=%.3f fire=%.3f windows=%.3f/%.3f/%.3f"),
            Views[LightingStage],Light.Street,Light.Fire,Light.Supper,Light.Evening,Light.Late);
        if ((LightingStage==3 || LightingStage==5) &&
            !(Light.Supper>Light.Street && Light.Street>Light.Fire && Light.Fire>Light.Evening &&
              Light.Evening>Light.Late && Light.Supper<1 && Light.Late<.01f))
            { Fail(TEXT("staggered dawn or dusk")); return; }
        if ((bClear && Light.Supper>0) || (LightingStage==4 && Light.Late<.999f))
            { Fail(TEXT("window end levels")); return; }
        int32 Fills=0;
        for(const auto* P:Points)
            if(P->ComponentHasTag(TEXT("Priston.Bounce")) && P->Intensity>0 && !P->CastShadows) ++Fills;
        if (Fills!=2 || Lit != (bClear ? 1+Fills : Points.Num()))
            { Fail(TEXT("lamp fade")); return; }
        UE_LOG(LogTemp,Display,TEXT("PristonTour %s hour=%.3f lit=%d/%d rain=%.2f wet=%.2f wind=%.2f"),
            Views[LightingStage],Hour,Lit,Points.Num(),Square->RainAmount(),Square->Wetness(),Square->WindStrength());
        if (bCapture) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Market%s.png"),Views[LightingStage]),true,false);
        if (++LightingStage == UE_ARRAY_COUNT(Times)) LightingStage = INDEX_NONE;
        else Key(LightingStage<=2?EKeys::R:EKeys::N,IE_Pressed);
        Elapsed = 0;
        return;
    }
    if (SeasonStage != INDEX_NONE)
    {
        for (FKey K : {EKeys::F,EKeys::R,EKeys::N})
            if (IsInputKeyDown(K)) Key(K,IE_Released);
        auto* State=GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
        TActorIterator<AMarketSquare> Town(GetWorld());
        if (!Town) { Fail(TEXT("missing market")); return; }
        if (SeasonStage==1 && Elapsed>=1.45f && Elapsed-Dt<1.45f &&
            (State->Weights.G<.24f || State->Weights.G>.71f))
            { Fail(TEXT("season did not blend")); return; }
        struct FSeasonView
        {
            const TCHAR* Name;
            int Index;
            bool bSnow;
            FKey NextKey;
            float ExpectedCover=0;
            int ExtraSeconds=0;
        };
        const FSeasonView Views[]={
            {TEXT("Spring"),0,false,EKeys::F},
            {TEXT("Summer"),1,false,EKeys::F},
            {TEXT("Autumn"),2,false,EKeys::F},
            {TEXT("Winter"),3,false,EKeys::R,.48f},
            {TEXT("SnowStart"),3,true,EKeys::Invalid,.495f},
            {TEXT("SnowBuilding"),3,true,EKeys::Invalid,.74f,38},
            {TEXT("Snow"),3,true,EKeys::N,1.f,45},
            {TEXT("SnowDusk"),3,true,EKeys::N,1.f},
            {TEXT("SnowNight"),3,true,EKeys::R,1.f},
            {TEXT("AfterSnow"),3,false,EKeys::Invalid,.997f},
            {TEXT("Settling"),3,false,EKeys::Invalid,.74f,188},
            {TEXT("WinterRest"),3,false,EKeys::F,.48f,198},
            {TEXT("Thaw"),0,false,EKeys::Invalid}
        };
        const auto& View=Views[SeasonStage];
        // Simulate the long waits in the isolated tour calendar, then give
        // the materials and camera three seconds to settle before capture.
        if (Elapsed>=1 && Elapsed-Dt<1)
            for(int I=0;I<View.ExtraSeconds;++I) State->Advance(1.f,Town->CycleMinutes,false);
        if (Elapsed<4) return;
        if (SeasonStage==0 && (!FMath::IsNearlyEqual(Town->CycleMinutes,60.f) || !CheckCalendar()))
            { Fail(TEXT("60-minute day, natural year or save/load")); return; }
        if (SeasonStage==0 && !CheckSnowpack()) { Fail(TEXT("snow depth over repeated flurries")); return; }
        UE_LOG(LogTemp,Display,TEXT("PristonTour %s season=%d hour=%.3f snow=%.3f cover=%.3f wet=%.3f"),
            View.Name,int32(State->Season()),State->Hour,State->Snow,State->Cover,State->Wet);
        if (!Town->WeatherReady() || int32(State->Season())!=View.Index || State->Weights.Component(View.Index)<.999f ||
            FMath::Abs(State->Snow-(View.bSnow?1.f:0.f))>.01f || State->Rain>.001f ||
            FMath::Abs(State->Cover-View.ExpectedCover)>.012f ||
            (View.bSnow && View.NextKey==EKeys::R && State->Hour<22) ||
            (SeasonStage==UE_ARRAY_COUNT(Views)-1 && State->Wet<.35f))
            { Fail(TEXT("season, flurry, settling or thaw")); return; }
        if (bCapture) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Market%s.png"),View.Name),true,false);
        if (++SeasonStage==UE_ARRAY_COUNT(Views)) SeasonStage=INDEX_NONE;
        else if (View.NextKey.IsValid()) Key(View.NextKey,IE_Pressed);
        Elapsed=0;
        return;
    }
    if (TownView != INDEX_NONE)
    {
        // Let exposure, TAA and shadow cascades settle at each inspection point.
        struct FView { const TCHAR* Name; FVector Eye, Focus; float FOV; };
        const FView Views[] = {
            {TEXT("Fountain"),{-540,-395,333},{0,0,104},63},
            {TEXT("River"),{2430,-1810,110},{2470,51,-108},77},
            {TEXT("Flame"),{-1230,-234,317},{-757,-426,246},61},
            {TEXT("Avenue"),{-1970,34,486},{635,-1,117},81},
            {TEXT("Gables"),{2520,1146,629},{4060,2083,668},77},
            {TEXT("District"),{-7010,-3730,8550},{200,0,190},80},
            {TEXT("SunGate"),{-3550,150,484},{-5550,0,622},72},
            {TEXT("Shops"),{270,1320,272},{300,2460,236},77},
            {TEXT("Belfry"),{-1225,394,517},{-3780,-615,1042},74},
            {TEXT("Dial"),{-2950,-460,1055},{-3780,-615,1127},52},
            {TEXT("CartLane"),{-1387,2065,407},{-2790,1060,265},79},
            {TEXT("Cathedral"),{976,-408,437},{3950,0,834},76},
            {TEXT("Canal"),{2261,-2314,312},{2540,0,162},75},
            {TEXT("Pottery"),{270,2031,167},{331,2675,135},92},
            {TEXT("Guildhall"),{-1044,479,462},{-2460,1760,467},72},
            {TEXT("Timber"),{1350,2020,242},{1332,2408,199},79},
            {TEXT("Workshop"),{367,-423,929},{367,2590,452},70},
            {TEXT("Roofline"),{2735,-3538,1280},{4330,-2552,651},77},
            {TEXT("Lake"),{-388,5907,633},{2038,10100,145},79},
            {TEXT("Promenade"),{2515,6250,301},{8630,6720,327},81},
            {TEXT("Flags"),{2750,0,2100},{4068,0,2070},74},
            {TEXT("FlagsLater"),{2750,0,2100},{4068,0,2070},74},
            {TEXT("Orchard"),{-9720,-235,617},{-10412,2390,281},80},
            {TEXT("Linden"),{9790,11970,691},{10885,9090,807},80},
            {TEXT("Quay"),{-13120,13690,430},{-12500,11020,475},73},
            {TEXT("Basin"),{1900,24000,17050},{0,0,0},81},
            {TEXT("Cherry"),{358,410,352},{1368,987,392},67},
            {TEXT("Harbour"),{6780,10900,605},{8530,7840,368},74},
            {TEXT("GateFront"),{-4040,504,398},{-5550,0,531},83},
            {TEXT("Door"),{-4900,-56,222},{-5550,0,231},67},
            {TEXT("Hearth"),{-7650,-790,478},{-6290,120,340},81},
            {TEXT("Bonfire"),{-6090,172,287},{-6810,0,168},75},
            {TEXT("Curtain"),{-4270,-2430,1341},{-5550,-1440,312},86},
            {TEXT("CrossStreet"),{4830,3600,347},{7760,3600,134},77},
            {TEXT("Towpath"),{2290,6740,482},{1904,4995,59},80},
            {TEXT("Court"),{-8020,2530,3750},{-5920,0,153},77},
            {TEXT("Bank"),{-1990,10380,684},{-4500,10350,877},82},
            {TEXT("Inscription"),{-3130,10335,241},{-4250,10350,321},68},
            {TEXT("Assembly"),{-4070,10414,492},{-1520,10350,975},82},
            {TEXT("Institutions"),{-3025,10453,481},{-3100,7810,464},105},
            {TEXT("Registry"),{-4520,8730,281},{-4610,7560,487},97},
            {TEXT("Treasury"),{-1670,8950,301},{-1570,7570,534},93},
            {TEXT("BankFlag"),{-3580,9410,1496},{-4770,10279,1571},73},
            {TEXT("Square"),{-2210,14610,4130},{-3150,9810,65},73},
            {TEXT("Smoke"),{-3016,371,1243},{-3770,2196,1190},77},
            {TEXT("SmokeLater"),{-3016,371,1243},{-3770,2196,1190},77},
            {TEXT("Lakeside"),{255,16048,1516},{-3080,9920,829},73},
            {TEXT("University"),{14050,-9950,781},{14100,-13350,861},78},
            {TEXT("Reading"),{13990,-11190,238},{13485,-11940,168},74},
            {TEXT("Book"),{14739,-11720,224},{14712,-11940,119},77},
            {TEXT("Colonnade"),{14340,-11330,237},{15429,-12120,207},84},
            {TEXT("Campus"),{16036,-8834,4235},{14000,-12200,447},74},
            {TEXT("Ramparts"),{-1922,326,3860},{-5450,-87,158},81},
            {TEXT("Turret"),{-4760,3520,667},{-5550,2290,495},84},
            {TEXT("SunBell"),{1789,-1229,511},{1260,-2590,601},90},
            {TEXT("Skiff"),{-25,8090,325},{545,7500,-92},73},
            {TEXT("Reeds"),{2124,7318,15},{1570,7000,-49},72},
            {TEXT("Meadow"),{10160,-1923,64},{9660,-1524,101},76},
            {TEXT("Verge"),{9910,-1771,368},{10505,-2304,104},83},
            {TEXT("Gallery"),{-705,-10860,282},{-2450,-9660,459},64},
            {TEXT("Lantern"),{421,-993,417},{771,-427,283},58},
            {TEXT("Rooftops"),{-1032,826,1450},{-1900,2630,578},76},
            {TEXT("StarwaterCourt"),{4490,6190,1090},{4400,8150,104},79},
            {TEXT("Arcade"),{3620,6520,282},{4310,8180,169},77},
            {TEXT("Pines"),{4420,7810,439},{3510,9090,362},67},
            {TEXT("Lindens"),{2370,1450,536},{1703,2760,447},78},
            {TEXT("Weave"),{1940,-621,305},{2190,-439,314},48},
            {TEXT("Standard"),{-4410,10140,1839},{-4885,10439,1842},55},
            {TEXT("Arch"),{2300,-11980,32},{2450,-10780,86},69},
            {TEXT("Mill"),{1150,-10800,581},{3150,-10717,253},79},
            {TEXT("Wheel"),{1986,-10174,241},{2720,-9790,76},74},
            {TEXT("Cellar"),{1405,-1940,108},{1192,-2324,109},55},
            {TEXT("Cooper"),{1080,-1855,135},{1165,-2325,102},56},
            {TEXT("TavernFront"),{1438,-1809,223},{1270,-2370,230},81},
            {TEXT("Summits"),{4761,7880,481},{8500,21000,1890},62},
            {TEXT("Shore"),{-334,5840,530},{2160,11900,620},65},
            {TEXT("Grain"),{3012,-10449,110},{3420,-10153,66},52},
            {TEXT("Landing"),{6130,13500,910},{8785,8312,430},65},
            {TEXT("BellLane"),{1848,-1378,417},{667,-2410,476},83},
            {TEXT("InnDoor"),{1463,-1835,137},{1270,-2400,164},77},
            {TEXT("Carving"),{1486,-2038,132},{1331,-2400,138},55},
            {TEXT("Casks"),{1080,-1855,135},{1165,-2325,102},56},
            {TEXT("BellGable"),{1789,-1229,511},{1260,-2590,601},90},
            {TEXT("Workshops"),{-851,-1637,525},{-129,-2520,479},86},
            {TEXT("LaneWalk"),{-1212,-1996,163},{228,-2110,166},74},
            {TEXT("Jetty"),{555,-1987,145},{267,-2342,276},80},
            {TEXT("AtTheCut"),{1830,-1940,167},{1102,-2450,260},79},
            {TEXT("FromTheQuay"),{2487,-1491,582},{1043,-2390,485},77},
            {TEXT("BellRoofs"),{1072,-760,1751},{545,-2425,234},76},
            {TEXT("AlongTheStalls"),{1517,-2026,163},{275,-2028,209},75},
            {TEXT("Coping"),{335,-181,147},{143,16,86},66},
            {TEXT("Parapet"),{2255,-152,126},{2599,-227,92},68},
            {TEXT("Awning"),{544,-1123,161},{224,-1760,163},64},
            {TEXT("Traveller"),{-320,44,106},{-555,-136,95},70},
            {TEXT("Satchel"),{-845,-309,122},{-555,-136,101},68},
            {TEXT("Mage"),{-344,-169,154},{-542,-147,141},46},
            {TEXT("MageCast"),{-335,-93,138},{-539,-155,132},52},
            {TEXT("MillDeck"),{3240,-10956,645},{2385,-10800,119},74},
            {TEXT("MillLanding"),{1412,-10700,450},{2850,-10800,145},75},
            {TEXT("Towpath"),{2090,-9445,870},{2480,-10980,110},75},
            {TEXT("RiverCrossing"),{1410,-3760,560},{2500,-3600,80},73},
            {TEXT("MarketCrossing"),{3477,44,565},{2450,0,100},78},
            {TEXT("RiverMouth"),{2350,5244,923},{2460,7240,53},71},
            {TEXT("LakeShore"),{-388,5907,633},{2038,10100,145},79},
            {TEXT("LakePier"),{6780,10900,605},{8530,7840,368},74}
        };
        if(FParse::Param(FCommandLine::Get(),TEXT("DistrictSurvey")))
        {
            if(!SunwellSurvey::Next(*this,Views,Elapsed,TownView))
            {
                SetViewTarget(Player);
                GetHUD()->bShowHUD=true;
                TownView=INDEX_NONE;
            }
            return;
        }
        const bool bRiver=FParse::Param(FCommandLine::Get(),TEXT("RiverViews"));
        const bool bMage=FParse::Param(FCommandLine::Get(),TEXT("MageViews"));
        const bool bLane=FParse::Param(FCommandLine::Get(),TEXT("LaneViews"));
        const bool bAlpine=FParse::Param(FCommandLine::Get(),TEXT("AlpineViews"));
        const bool bCourt=FParse::Param(FCommandLine::Get(),TEXT("CourtViews"));
        const bool bDetail=FParse::Param(FCommandLine::Get(),TEXT("DetailViews"));
        const bool bCollege=FParse::Param(FCommandLine::Get(),TEXT("CollegeViews"));
        const bool bCivic=FParse::Param(FCommandLine::Get(),TEXT("CivicViews"));
        const bool bGate=FParse::Param(FCommandLine::Get(),TEXT("GateViews"));
        const bool bLake=FParse::Param(FCommandLine::Get(),TEXT("LakeViews"));
        // Inspect the actual closest player orbit, then restore the normal tour camera.
        if(bMage && TownView==UE_ARRAY_COUNT(Views)+1)
        {
            if(Elapsed<1.2f) return;
            if(Elapsed-Dt<1.2f)
            {
                if(FMath::Abs(Player->ActualZoom()-310.f)>1 || FMath::Abs(Player->Tilt()+10.f)>1)
                    { Fail(TEXT("close Mage orbit")); return; }
                FScreenshotRequest::RequestScreenshot(TEXT("MarketMageOrbit.png"),true,false);
                return;
            }
            if(Elapsed<1.55f) return;
            Player->Zoom((Player->Distance()-2180.f)/95.f);
            Player->Orbit(6-Player->Heading(),-37-Player->Tilt());
            TownView=INDEX_NONE;
            Elapsed=0;
            return;
        }
        if (TownView==0 && (bMage || bRiver || bLane || bAlpine || bCourt || bDetail || bCollege || bCivic || bGate || bLake))
        {
            const TCHAR* First=bMage ? TEXT("Traveller") : bRiver ? TEXT("MillDeck") : bLane ? TEXT("BellLane") : bAlpine ? TEXT("Cellar") : bCourt ? TEXT("StarwaterCourt") : bDetail ? TEXT("SunBell") : bCollege ? TEXT("University") : bCivic ? TEXT("Bank") : bGate ? TEXT("GateFront"):TEXT("Lake");
            while(TownView<UE_ARRAY_COUNT(Views) && FCString::Strcmp(Views[TownView].Name,First)!=0)
                ++TownView;
        }
        else if (TownView > 0 && Elapsed < 1.2f)
        {
            if(Elapsed>=.94f && Elapsed-Dt<.94f && FCString::Strcmp(Views[TownView-1].Name,TEXT("MageCast"))==0)
                Player->CastSpell();
            return;
        }
        else if (TownView > 0 && Elapsed-Dt < 1.2f)
        {
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Market%s.png"),Views[TownView-1].Name),false,false);
            return;
        }
        else if (TownView > 0 && Elapsed < 1.6f) return;
        if (TownView == UE_ARRAY_COUNT(Views) ||
                 (!bRiver && FCString::Strcmp(Views[TownView].Name,TEXT("MillDeck"))==0) ||
                 (!bLane && FCString::Strcmp(Views[TownView].Name,TEXT("BellLane"))==0) ||
                 (!bAlpine && FCString::Strcmp(Views[TownView].Name,TEXT("Cellar"))==0) ||
                 (bDetail && !bCourt && FCString::Strcmp(Views[TownView].Name,TEXT("StarwaterCourt"))==0) ||
                 (bLake && !bGate && !bCivic && FCString::Strcmp(Views[TownView].Name,TEXT("GateFront"))==0) ||
                 (bGate && !bCivic && !bCollege && FCString::Strcmp(Views[TownView].Name,TEXT("Bank"))==0) ||
                 (bCollege && !bDetail && FCString::Strcmp(Views[TownView].Name,TEXT("SunBell"))==0) ||
                 (bCivic && !bCollege && FCString::Strcmp(Views[TownView].Name,TEXT("University"))==0))
        {
            SetViewTarget(Player);
            GetHUD()->bShowHUD=true;
            TownView=INDEX_NONE;
            if(bMage)
            {
                Player->Zoom(30);
                Player->Orbit(192-Player->Heading(),90);
                TownView=UE_ARRAY_COUNT(Views)+1;
            }
        }
        else
        {
            GetHUD()->bShowHUD=false;
            const FView& View=Views[TownView++];
            if(bMage && FCString::Strcmp(View.Name,TEXT("Traveller"))==0)
            {
                auto* Body=Cast<UMageMesh>(Player->GetMesh());
                const bool bBase=FParse::Param(FCommandLine::Get(),TEXT("BaseCast"));
                if(!Body || Body->IsDressed()==bBase || (!bBase && !Body->DoesSocketExist(TEXT("hand_l"))))
                    { Fail(TEXT("unexpected Mage outfit, animation or hand")); return; }
                UE_LOG(LogTemp,Display,TEXT("PristonTour Mage %s"),bBase ? TEXT("travelling robes") : *Body->GetSkeletalMeshAsset()->GetName());
            }
            auto* Camera=GetWorld()->SpawnActor<ACameraActor>(View.Eye,(View.Focus-View.Eye).Rotation());
            Camera->GetCameraComponent()->SetFieldOfView(View.FOV);
            SetViewTarget(Camera);
        }
        Elapsed=0;
        return;
    }
    // Use the real HUD and input bindings on both sides of each doorway.
    // Skip the long inter-district walks already covered by BankWalk /
    // CollegeWalk, and verify the new tavern path from the player start.
    if(Stage==0 && FParse::Param(FCommandLine::Get(),TEXT("RoomWalk")) && RoomPhase<18)
    {
        if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
        if(Elapsed<.48f) return;
        const int Door=1+RoomPhase/6;
        const bool InnView=Door==MarketPlaces::Inn && FParse::Param(FCommandLine::Get(),TEXT("FXInnView"));
        const float EntryHeading=InnView ? MarketPlaces::InnYaw-13.f : 6.f;
        const float EntryTilt=InnView ? -42.f : -37.f;
        const float EntryDistance=InnView ? 1260.f : 2180.f;
        const auto* UI=CastChecked<AMarketHUD>(GetHUD());
        TActorIterator<AMarketSquare> Town(GetWorld());
        const FVector Landing=MarketPlaces::Threshold(Door);
        const FVector Aisle=MarketPlaces::Floor(Door)+FVector(140,0,0);
        if(!Town) { Fail(TEXT("missing room owner")); return; }
        if(SunwellSurvey::Timing() && RoomPhase%6==3 && Elapsed<5.f) return;
#if UE_BUILD_DEVELOPMENT
        // Keep all approaches and waits identical in the zero/one/three-door comparison.
        // Hold the restored camera in place before the normal test relocates the player.
        static const bool Study=FParse::Param(FCommandLine::Get(),TEXT("ExitStudy"));
        static const int VisitMask=[] { int Mask=7; FParse::Value(FCommandLine::Get(),TEXT("VisitMask="),Mask); return Mask; }();
        if(Study && RoomPhase%6==5 && PristonPerf::HoldingExit(Elapsed))
        {
            // Separate capture runs only. Frame intervals from these runs are ineligible.
            if(bCapture)
                for(int Second:{1,2,3})
                    if(Elapsed>=Second && Elapsed-Dt<Second)
                        FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Exit%d_%d.png"),Door,Second),true,false);
            return;
        }
        if(Study && !(VisitMask & (1<<(Door-1))) && RoomPhase%6>=1 && RoomPhase%6<=4)
        {
            if(RoomPhase%6==1 && Door==MarketPlaces::Inn && (!Path.IsEmpty() || Player->GetVelocity().Size2D()>2)) return;
            if(RoomPhase%6==3 && Elapsed<5.f) return;
            if(RoomPhase%6==4)
            {
                // Match the exit position and settle from the same capsule height.
                Cancel();
                Player->GetCharacterMovement()->StopMovementImmediately();
                Player->SetActorLocation(Landing+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
            }
            ++RoomPhase;
            Elapsed=0;
            return;
        }
#endif
        switch(RoomPhase%6)
        {
            case 0:
                if(RoomPhase==0)
                {
                    if(Elapsed<4 || UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld())) return;
                    Origin=Here;
                    const auto* ToInn=UNavigationSystemV1::FindPathToLocationSynchronously(
                        GetWorld(),Player->GetNavAgentLocation(),MarketPlaces::Threshold(MarketPlaces::Inn),Player);
                    if(!ToInn || ToInn->IsPartial() || ToInn->PathPoints.Num()<2)
                        { Fail(TEXT("tavern threshold")); return; }
                }
                if(Door==MarketPlaces::Inn)
                {
                    // Additional filmed pass with the route seen from the square.
                    // The default regression still uses the untouched starting orbit.
                    if(InnView)
                    {
                        Player->Orbit(EntryHeading-Player->Heading(),EntryTilt-Player->Tilt());
                        Player->Zoom((Player->Distance()-EntryDistance)/95.f);
                    }
                    if(!UI->OverHall(UI->HallCenter())) { Fail(TEXT("missing tavern route")); return; }
                    TestCursor=UI->HallCenter();
                    Key(EKeys::LeftMouseButton,IE_Pressed);
                }
                else Player->SetActorLocation(Landing+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
                break;
            case 1:
                if(Door==MarketPlaces::Inn)
                {
                    if(!Path.IsEmpty() || Player->GetVelocity().Size2D()>2) return;
                    if(FVector::Dist2D(Here,Landing)>65) { Fail(TEXT("tavern arrival")); return; }
                    UE_LOG(LogTemp,Display,TEXT("PristonTour walked from the market to the inn in %.1fs"),Elapsed);
                }
                if(MarketPlaces::Nearby(Here)!=Door || !UI->OverHall(UI->HallCenter()))
                    { Fail(TEXT("entry prompt")); return; }
                TestCursor=UI->HallCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                break;
            case 2:
                if(Room!=Door || FVector::Dist2D(Here,MarketPlaces::Entry(Door))>25 || !Town->WeatherReady())
                    { Fail(TEXT("room entry or precipitation")); return; }
                ClickWorld(Aisle);
                break;
            case 3:
                if(!Path.IsEmpty() || Elapsed<(InnView ? 5.f : 1.65f)) return;
                if(FVector::Dist2D(Here,Aisle)>49 || FMath::Abs(Here.Z-90)>29)
                    { Fail(TEXT("walk inside room")); return; }
                if(bCapture)
                {
                    const TCHAR* Views[]={TEXT("MarketTill.png"),TEXT("MarketStacks.png"),TEXT("MarketTaproom.png")};
                    FScreenshotRequest::RequestScreenshot(Views[Door-1],true,false);
                }
                break;
            case 4:
                TestCursor=UI->HallCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                break;
            case 5:
                if(Room || FVector::Dist2D(Here,Landing)>35 || !Town->WeatherReady() ||
                   FMath::Abs(Player->Heading()-EntryHeading)>1 || FMath::Abs(Player->Distance()-EntryDistance)>1 ||
                   FMath::Abs(Player->Tilt()-EntryTilt)>1)
                    { Fail(TEXT("return to street")); return; }
                if(InnView)
                {
                    UE_LOG(LogTemp,Display,TEXT("FX_RETURN heading=%.1f pitch=%.1f cm=%.1f"),Player->Heading(),Player->Tilt(),Player->Distance());
                    Player->Orbit(6-Player->Heading(),-37-Player->Tilt());
                    Player->Zoom((Player->Distance()-2180.f)/95.f);
                }
#if UE_BUILD_DEVELOPMENT
                if(Study && !(VisitMask & (1<<(Door-1))))
                {
                    UE_LOG(LogTemp,Display,TEXT("PristonTour waited outside %s"),MarketPlaces::Name(Door));
                }
                else
#endif
                {
                    UE_LOG(LogTemp,Display,TEXT("PristonTour visited %s and restored street view"),MarketPlaces::Name(Door));
                }
                if(Door==MarketPlaces::Library || Door==MarketPlaces::Inn)
                    Player->SetActorLocation(Origin,false,nullptr,ETeleportType::TeleportPhysics);
                break;
        }
        ++RoomPhase;
#if UE_BUILD_DEVELOPMENT
        if(Study && RoomPhase==18)
        {
            static int Remaining=[] { int Count=1; FParse::Value(FCommandLine::Get(),TEXT("RoomLoops="),Count); return FMath::Clamp(Count,1,20); }();
            if(--Remaining>0) RoomPhase=0;
        }
#endif
        if(RoomPhase==18 && FParse::Param(FCommandLine::Get(),TEXT("FXRoomStress")))
        {
            static int Trips=0;
            ++Trips;
            TInlineComponentArray<UPointLightComponent*> Lamps(*Town);
            TInlineComponentArray<UPrimitiveComponent*> Parts(*Town);
            int Visible=0;
            for(const auto* Lamp:Lamps) Visible+=Lamp->IsVisible() && Lamp->Intensity>0;
            UE_LOG(LogTemp,Display,TEXT("FX_ROOMS round=%d lights=%d active=%d primitives=%d rssMB=%.1f"),
                Trips,Lamps.Num(),Visible,Parts.Num(),FPlatformMemory::GetStats().UsedPhysical/1048576.);
            static const int FirstLights=Lamps.Num(),FirstParts=Parts.Num();
            if(Lamps.Num()!=FirstLights || Parts.Num()!=FirstParts)
                { Fail(TEXT("room component growth")); return; }
            if(Trips<4) RoomPhase=0;
        }
        Elapsed=0;
        return;
    }
    switch (Stage)
    {
        case 0:
        {
            // Runtime-generated tiles can outlast warm-up on a busy machine.
            // Measure the complete connected surface, never a partial build.
            if (Elapsed < 4 || UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld())) break;
            if(!PristonGraphics::Matches(Graphics)) { Fail(TEXT("initial graphics preset")); return; }
            if(!CheckRoundOvers()) { Fail(TEXT("rounded edges, normals or bounds")); return; }
            if (!Guide()) { Fail(TEXT("missing guide")); return; }
            TSet<FString> Seen;
            for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
            {
                const auto& Def=SunwellCast::At(It->ResidentIndex);
                if(Seen.Contains(Def.Id) || It->Role()!=Def.Role || !It->HasOutfit() ||
                   !SunwellCast::Voice(Def,false) || !SunwellCast::Voice(Def,true) ||
                   !SunwellCast::Voice(Def,FString(TEXT("Context"))) ||
                   (It->Role()==SunwellCast::ERole::Rowan && !SunwellCast::Voice(Def,FString(TEXT("Delivered")))))
                { Fail(TEXT("duplicate resident, missing rig or missing voice")); return; }
                Seen.Add(Def.Id);
            }
            if(Seen.Num()!=12 || Guide()->Role()!=SunwellCast::ERole::Mira || Guide()->Vendor)
                { Fail(TEXT("expected twelve including one original Mira")); return; }
            if(FParse::Param(FCommandLine::Get(),TEXT("SoundCheck")) && !FSunwellSound::Check())
                { Fail(TEXT("sound zones or waveform levels")); return; }
            if (FParse::Param(FCommandLine::Get(),TEXT("ClimateTravel")))
            {
                // The standalone test visits the same map twice. Keep only a
                // weak witness across the teardown of the entire first world.
                static TWeakObjectPtr<UPristonCalendar> BeforeTravel;
                static double Departure = 0;
                auto* State = GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
                if (BeforeTravel.IsExplicitlyNull())
                {
                    BeforeTravel = State;
                    Departure = State->Hour;
                    while (State->Season()!=EPristonSeason::Winter) State->NextSeason();
                    State->ToggleShower();
                    UGameplayStatics::OpenLevel(this,GetWorld()->GetOutermost()->GetFName());
                    return;
                }
                // Recast can take longer than the four-second warm-up.
                // Measure the expected clock delta from the new controller's
                // accumulated game ticks, including the wait for navigation.
                const double Delta=FMath::Fmod(State->Hour-Departure+24.,24.);
                const double Expected=Elapsed*24./3600.;
                UE_LOG(LogTemp,Display,TEXT("PristonTour travel ticks=%.3fs delta=%.6fh expected=%.6fh"),Elapsed,Delta,Expected);
                if (BeforeTravel.Get()!=State || State->Season()!=EPristonSeason::Winter ||
                    State->Snow<.99f || FMath::Abs(Delta-Expected)>.001)
                    { Fail(TEXT("calendar reset or advanced at the wrong rate on travel")); return; }
                UE_LOG(LogTemp,Display,TEXT("PristonTour map travel retained the calendar %.3f to %.3f snow=%.2f"),
                    Departure,State->Hour,State->Snow);
            }
            TActorIterator<AMarketSquare> Square(GetWorld());
            if (!Square || !Square->SunGate || Square->SunGate->GetBounds().BoxExtent.Z < 600)
                { Fail(TEXT("Sun Gate mesh or scale")); return; }
            if (!Square->Cathedral || Square->Cathedral->GetBounds().BoxExtent.Z < 1000 || !Square->ShopRoof)
                { Fail(TEXT("cathedral or shop")); return; }
            if (!Square->CraftPaint || !Square->LeafPaint || !Square->KilnRoof)
                { Fail(TEXT("missing workshop art")); return; }
            if (!Square->WeatherReady() || Square->WindStrength()<=0)
                { Fail(TEXT("weather materials or wind")); return; }
            TInlineComponentArray<UPointLightComponent*> Fixtures(*Square);
            int PoleCount=0, TorchCount=0, HearthCount=0;
            for (auto* Point:Fixtures)
            {
                if (Point->AttenuationRadius==1040)
                {
                    if ((Point->Intensity>0)!=(Square->NightLevels().Fire>0))
                        { Fail(TEXT("court fire and daylight disagree")); return; }
                    ++HearthCount;
                }
                if (Point->AttenuationRadius==581) ++TorchCount;
                if (Point->AttenuationRadius!=675 && Point->AttenuationRadius!=581) continue;
                const FVector P=Point->GetRelativeLocation();
                if (MarketRoutes::Verge(P.X,P.Y)<40)
                {
                    UE_LOG(LogTemp,Error,TEXT("Blocked street at %s"),*P.ToString());
                    Fail(TEXT("light in carriageway")); return;
                }
                ++PoleCount;
            }
            if (PoleCount<40 || PoleCount>=216 || TorchCount<=8 || HearthCount!=1)
                { Fail(TEXT("street fixtures and fire court")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour %d post lamps, %d torches, %d hearth"),PoleCount-TorchCount,TorchCount,HearthCount);
            auto CrossWall=[&](double Y)
            {
                const FVector A(MarketRoutes::GateX-494,Y,0),B(MarketRoutes::GateX+494,Y,0);
                const auto* Pass=UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(),A,B,Player);
                return Pass && !Pass->IsPartial() && Pass->PathPoints.Num()>=2 && Pass->GetPathLength()<1030;
            };
            if(!CrossWall(0)) { Fail(TEXT("gate threshold")); return; }
            for(int Passage : MarketRoutes::CrossStreets)
                if(!CrossWall(Passage)) { Fail(TEXT("open cross street")); return; }
            for(int S : {-1,1})
            {
                const double Y=S*MarketRoutes::WallEnd;
                if(!GetWorld()->LineTraceTestByChannel(FVector(-5900,Y,149),FVector(-5240,Y,149),ECC_Pawn) ||
                    !CrossWall(Y+S*555)) { Fail(TEXT("gatehouse end or bypass")); return; }
            }
            const auto& College=CivicSquare::University;
            for(const FVector& P : {College.Landing(), FVector(13600,-11560,0),FVector(14600,-11560,0)})
            {
                const auto* Walk=UNavigationSystemV1::FindPathToLocationSynchronously(
                    GetWorld(),Player->GetNavAgentLocation(),P,Player);
                if(!Walk || Walk->IsPartial() || Walk->PathPoints.Num()<2)
                    { Fail(TEXT("university reading court")); return; }
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour both wall ends, five clear streets and university passed"));
            if(!GetWorld()->LineTraceTestByChannel(FVector(-5920,608,130),FVector(-5250,608,130),ECC_Pawn) ||
               !GetWorld()->LineTraceTestByChannel(FVector(-5920,-608,130),FVector(-5250,-608,130),ECC_Pawn))
                { Fail(TEXT("gate wall connection")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour %d posts clear rain=%.2f wet=%.2f wind=%.2f"),
                PoleCount,Square->RainAmount(),Square->Wetness(),Square->WindStrength());
            TInlineComponentArray<UStaticMeshComponent*> Buildings(*Square);
            int32 Homes=0;
            for (UStaticMesh* Model : {Square->Guildhall.Get(),Square->Weaver.Get(),Square->Malthouse.Get(),
                Square->SunBell.Get(),Square->FishingSkiff.Get(),Square->CountingHouse.Get(),Square->Dyers.Get(),Square->KilnRoof.Get()})
            {
                if (!Model || Model->GetNumLODs()!=3) { Fail(TEXT("market model LODs")); return; }
                int32 Count=0;
                for (const auto* Mesh : Buildings)
                {
                    if (Mesh->GetStaticMesh()!=Model) continue;
                    if (Mesh->GetMaterial(0)!=Square->ClimateMaterial(Square->CraftPaint)) { Fail(TEXT("building material")); return; }
                    ++Count;
                }
                if (!Count) { Fail(TEXT("unused building model")); return; }
                if (Model==Square->FishingSkiff && Count!=5) { Fail(TEXT("fishing boats")); return; }
                if (Model!=Square->KilnRoof && Model!=Square->FishingSkiff) Homes+=Count;
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour %d craft houses and pottery roof, three LODs each"),Homes);
            for (int Y : {MarketRoutes::MillBridge,-7200,-3600,0,3600,6230})
            {
                // Check the physical layout even during daylight. Sun Mill
                // has bare parapets, the other bridges have diagonal posts.
                const int ExpectedPerRail=Y==MarketRoutes::MillBridge ? 0 : 1;
                int RailLights[2]={};
                for(const auto* Point:Fixtures)
                {
                    const FVector Offset=Point->GetRelativeLocation()-FVector(2450,Y,0);
                    if(FMath::Abs(Offset.X)>430 || FMath::Abs(Offset.Y)>440) continue;
                    const int Side=Offset.Y<0 ? -1 : 1;
                    if(FMath::Abs(Offset.X-400.*Side)>1. || FMath::Abs(Offset.Y)<290)
                        { Fail(TEXT("unexpected light on bridge deck or landing")); return; }
                    ++RailLights[Side>0 ? 1 : 0];
                }
                if(RailLights[0]!=ExpectedPerRail || RailLights[1]!=ExpectedPerRail)
                    { Fail(TEXT("bridge lantern spacing")); return; }
                const auto* Crossing = UNavigationSystemV1::FindPathToLocationSynchronously(
                    GetWorld(),FVector(1660,Y,0),FVector(3380,Y,0),Player);
                if (!Crossing || Crossing->IsPartial() || Crossing->PathPoints.Num()<2 || Crossing->GetPathLength()>1790)
                    { Fail(TEXT("bridge crossing")); return; }
                const auto* ReturnPath=UNavigationSystemV1::FindPathToLocationSynchronously(
                    GetWorld(),FVector(3380,Y,0),FVector(1660,Y,0),Player);
                if (!ReturnPath || ReturnPath->IsPartial() || ReturnPath->PathPoints.Num()<2 || ReturnPath->GetPathLength()>1790)
                    { Fail(TEXT("return bridge crossing")); return; }
            }
            for (const FVector& Goal : {AMarketSquare::PotteryOrigin(),MarketPortal::Landing(),FVector(0,-3550,0),
                FVector(-5030,0,0),FVector(3500,0,0),FVector(3250,-3600,0),FVector(3250,3600,0)})
            {
                const auto* LanePath = UNavigationSystemV1::FindPathToLocationSynchronously(
                    GetWorld(),Player->GetNavAgentLocation(),Goal,Player);
                if (!LanePath || LanePath->IsPartial() || LanePath->PathPoints.Num()<2)
                    { Fail(TEXT("outer lane navigation")); return; }
            }
            for(const auto& Site:CivicSquare::Offices)
            {
                const auto* Walk=UNavigationSystemV1::FindPathToLocationSynchronously(
                    GetWorld(),Player->GetNavAgentLocation(),Site.Landing(),Player);
                FHitResult Face;
                const FVector Height(0,0,150);
                if(!Walk || Walk->IsPartial() || Walk->PathPoints.Num()<2 ||
                    !GetWorld()->LineTraceSingleByChannel(Face,Site.Landing()+Height,Site.Centre+Height,ECC_Visibility) ||
                    !Face.GetComponent() || !Face.GetComponent()->ComponentHasTag(Site.Id))
                    { Fail(Site.Name); return; }
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour four civic entrances, %d active chimneys"),Square->ActiveFlues());
            const double Area=ReachableSquareMetres(GetWorld(),Player->GetNavAgentLocation());
            UE_LOG(LogTemp,Display,TEXT("PristonTour reachable %.1f m2, %.2fx original total footprint"),Area,Area/(119.*119.));
            if (Area<4*119*119) { Fail(TEXT("insufficient connected land")); return; }
            for (const FVector& Goal : {FVector(830,8110,0),FVector(-7970,10360,0),FVector(-12500,13860,0),
                FVector(8000,9910,0),FVector(16150,15110,0),FVector(-17200,-7200,0),FVector(17300,-7200,0),
                FVector(-7750,-14100,0),FVector(3450,-10800,0)})
            {
                const auto* RouteToLake=UNavigationSystemV1::FindPathToLocationSynchronously(
                    GetWorld(),Player->GetNavAgentLocation(),Goal,Player);
                if (!RouteToLake || RouteToLake->IsPartial() || RouteToLake->PathPoints.Num()<2)
                {
                    UE_LOG(LogTemp,Error,TEXT("Unreachable goal %s"),*Goal.ToString());
                    Fail(TEXT("lake ward navigation")); return;
                }
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour cathedral, shop, six bridges, outer wards and five piers passed"));
            // The east stall divides two walkable lanes. The house beyond blocks both movement and camera.
            const auto* Detour = UNavigationSystemV1::FindPathToLocationSynchronously(
                GetWorld(),FVector(250,-1420,0),FVector(250,-2130,0),Player);
            if (!Detour || Detour->IsPartial() || Detour->PathPoints.Num()<3)
                { Fail(TEXT("market stall navigation")); return; }
            const FVector Lane(150,-2130,130), Wall(150,-2630,130);
            if (!GetWorld()->LineTraceTestByChannel(Lane,Wall,ECC_Camera) ||
                !GetWorld()->LineTraceTestByChannel(Lane,Wall,ECC_Pawn))
                { Fail(TEXT("building collision")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour market stall detour and building collision passed"));
            Origin = Here;
            if (bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketStart.png"),true,false);
            ClickWorld(FVector(670,40,0));
            Next();
            break;
        }
        case 1:
            Key(EKeys::LeftMouseButton,IE_Released);
            if (Path.Num() < 3) { Fail(TEXT("expected a detour around fountain")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour path has %d waypoints"),Path.Num());
            Next();
            break;
        case 2:
            if (Here.Size2D()<210) { Fail(TEXT("intersected fountain")); return; }
            if (FVector::Dist2D(Here,FVector(670,40,0))>50)
            {
                if (Path.IsEmpty()) { Fail(TEXT("route interrupted")); return; }
                break;
            }
            if (!Path.IsEmpty() || Player->GetVelocity().Size2D()>2) break;
            Key(EKeys::RightMouseButton,IE_Pressed);
            MoveMouse(EKeys::MouseX,155.f/.32f);
            MoveMouse(EKeys::MouseWheelAxis,8);
            Next();
            break;
        case 3:
            // Travel applies the Enhanced Input deltas after this tick's assertions.
            if (IsInputKeyDown(EKeys::RightMouseButton))
            {
                UE_LOG(LogTemp,Display,TEXT("PristonTour orbit active=%d delta=%.2f"),int(bOrbit),OrbitDelta.X);
                Key(EKeys::RightMouseButton,IE_Released);
                Elapsed=0;
                break;
            }
            // Count completed camera ticks after dispatch, even at low frame rates.
            if(Elapsed-Dt<.38f) break;
            if(FMath::Abs(Player->ActualZoom()-Player->Distance())>3.f) { Fail(TEXT("zoom settling")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour heading=%.1f distance=%.1f"),Player->Heading(),Player->Distance());
            if (!FMath::IsNearlyEqual(Player->Distance(),1420.f) ||
                !FMath::IsNearlyEqual(Player->Heading(),161.f,.3f))
                { Fail(TEXT("orbit or zoom")); return; }
            Key(EKeys::D,IE_Pressed);
            Key(EKeys::W,IE_Pressed);
            Origin = Here;
            Next();
            break;
        case 4:
            if (Elapsed-Dt<.44f) break;
            Key(EKeys::D,IE_Released);
            Key(EKeys::W,IE_Released);
            if (FVector::Dist2D(Here,Origin)>12 || Player->Tilt()>-46 ||
                FRotator::NormalizeAxis(Player->Heading()-161.f)<23)
                { Fail(TEXT("W/D orbit while stationary")); return; }
            // New click. A and S must not interrupt a long route.
            ClickWorld(FVector(-120,-750,0));
            Key(EKeys::A,IE_Pressed);
            Key(EKeys::S,IE_Pressed);
            Next();
            break;
        case 5:
            if (IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            // Release on the return heading. Under load the two key holds
            // can have different numbers of completed controller ticks.
            if(Elapsed<1.f && (FRotator::NormalizeAxis(Player->Heading()-161.f)>5.f ||
                FVector::Dist2D(Here,Origin)<90)) break;
            Key(EKeys::A,IE_Released);
            Key(EKeys::S,IE_Released);
            if (Path.IsEmpty() || FVector::Dist2D(Here,Origin)<90 || Player->Tilt()<-43 ||
                FMath::Abs(FRotator::NormalizeAxis(Player->Heading()-161.f))>12)
                { Fail(TEXT("A/S camera or interrupted click")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour WASD camera and uninterrupted click passed"));
            ClickWorld(Guide()->GetActorLocation());
            Next();
            break;
        case 6:
            if (IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if (!InDialogue()) break;
            if (!Guide()->CanTalkTo(Player) || FrameTimes.IsEmpty()) { Fail(TEXT("interaction range")); return; }
            Next();
            break;
        case 7:
            if (Elapsed<(Film?5.8f:.5f)) break;
            if(!Guide() || !Guide()->HasOutfit() || Guide()->Vendor || Line().IsEmpty() ||
                Line().ToString()!=(bNightLine?SunwellCast::At(0).Night:SunwellCast::At(0).Day).ToString())
                { Fail(TEXT("original guide or opening line")); return; }
            if (bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketGuide.png"),true,false);
            Next();
            break;
        case 8:
            if (Elapsed<.6f) break;
            {
                // Probe both sides of the responsive Farewell boundary.
                const FIntPoint Size=Viewport->GetSizeXY();
                const double S=FMath::Max(.45,FMath::Min(Size.X/1360.,Size.Y/765.));
                auto* UI=CastChecked<AMarketHUD>(GetHUD());
                const FVector2D Edge=UI->FarewellEdge()-FVector2D(6*S,0);
                if(!UI->LocalPixel(Edge).Equals(Edge,.5) || !UI->OverClose(Edge.X,Edge.Y) ||
                    UI->OverClose(Edge.X+12*S,Edge.Y))
                    { Fail(TEXT("viewport and dialogue hit boxes")); return; }
                TestCursor=Edge;
                UE_LOG(LogTemp,Display,TEXT("PristonTour button edge and outside passed %dx%d"),Size.X,Size.Y);
            }
            Key(EKeys::LeftMouseButton,IE_Pressed);
            Next();
            break;
        case 9:
            if (IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if (InDialogue()) { Fail(TEXT("closing dialogue")); return; }
#if UE_BUILD_DEVELOPMENT
            if(FParse::Param(FCommandLine::Get(),TEXT("LaneWalk")) || FParse::Param(FCommandLine::Get(),TEXT("OrchardWalk")))
            {
                const bool Orchard=FParse::Param(FCommandLine::Get(),TEXT("OrchardWalk"));
                Player->Orbit((Orchard?180.:-90.)-Player->Heading(),-37.-Player->Tilt());
                GoTo(Orchard?FVector(-MarketRoutes::LakeLane(1,3600),3600,0):MarketPlaces::Threshold(MarketPlaces::Inn),false);
                if(Path.IsEmpty()) { Fail(TEXT("district route")); return; }
                Stage=Orchard?162:160;
                Elapsed=0;
                break;
            }
#endif
            if(FParse::Param(FCommandLine::Get(),TEXT("PearWalk")))
            {
                Stage=150;
                Elapsed=0;
                break;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("GraphicsWalk")))
            {
                if(Elapsed<.45f) break;
                Origin=Here;
                TestCursor=CastChecked<AMarketHUD>(GetHUD())->GraphicsCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                Stage=54;
                Elapsed=0;
                break;
            }
            if (bCapture && FParse::Param(FCommandLine::Get(),TEXT("TownViews")))
            {
                Player->Orbit(90-Player->Heading(),-52-Player->Tilt());
                Player->Zoom(4);
                Next();
                break;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("PointerWalk")))
            {
                if(Elapsed<.4f) break;
                Player->SetActorLocation(FVector(-1550,-125,94),false,nullptr,ETeleportType::TeleportPhysics);
                Player->Orbit(-Player->Heading(),-52-Player->Tilt());
                Stage=44;
                Elapsed=0;
                break;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("MillWalk")))
            {
                if(Elapsed<.45f) break;
                Player->Orbit(-Player->Heading(),-42-Player->Tilt());
                TestCursor=CastChecked<AMarketHUD>(GetHUD())->MillCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                Stage=49;
                Elapsed=0;
                break;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("HudWalk")))
            {
                Stage=130;
                Elapsed=0;
                break;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("OutfitWalk")))
            {
                Stage=100;
                Elapsed=0;
                break;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("ResidentsWalk")))
            {
                Stage=37;
                Elapsed=0;
                break;
            }
            if(FParse::Param(FCommandLine::Get(),TEXT("PortalWalk")))
            {
                if(Elapsed<.4f) break;
                const auto* UI=CastChecked<AMarketHUD>(GetHUD());
                if(!UI->OverPortal(UI->PortalCenter())) { Fail(TEXT("portal link")); return; }
                // Reproduce the default heading, facing away from the seal.
                Player->Orbit(6-Player->Heading(),-37-Player->Tilt());
                TestCursor=UI->PortalCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                Key(EKeys::M,IE_Pressed);
                Stage=30;
                Elapsed=0;
                break;
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("CollegeWalk")) || FParse::Param(FCommandLine::Get(),TEXT("WaylightWalk")))
            {
                if(Elapsed<.35f) break;
                Player->Orbit(-90-Player->Heading(),-33-Player->Tilt());
                TestCursor=CastChecked<AMarketHUD>(GetHUD())->CollegeCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                Stage=29;
                Elapsed=0;
                break;
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("BankWalk")))
            {
                if(Elapsed<.35f) break;
                Player->Orbit(180-Player->Heading(),-34-Player->Tilt());
                TestCursor=CastChecked<AMarketHUD>(GetHUD())->BankCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                Stage=25;
                Elapsed=0;
                break;
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("GateWalk")))
            {
                if (Elapsed<.35f) break;
                Player->Orbit(180-Player->Heading(),-37-Player->Tilt());
                GoTo(FVector(-4490,0,0),false);
                Stage=19;
                Elapsed=0;
                break;
            }
            if (FParse::Param(FCommandLine::Get(),TEXT("LakeWalk")))
            {
                // Let Enhanced Input process the release of Close and draw
                // the restored route button before pressing it.
                if (Elapsed<.35f) break;
                Player->Orbit(90-Player->Heading(),-42-Player->Tilt());
                TestCursor=CastChecked<AMarketHUD>(GetHUD())->RouteCenter();
                Key(EKeys::LeftMouseButton,IE_Pressed);
                Stage=16;
                Elapsed=0;
            }
            else Stage=15;
            break;
#if UE_BUILD_DEVELOPMENT
        case 160:
        case 162:
        {
            if(Elapsed<.5f || !Path.IsEmpty()) break;
            const FVector Goal=Stage==160?MarketPlaces::Threshold(MarketPlaces::Inn):FVector(-MarketRoutes::LakeLane(1,3600),3600,0);
            if(FVector::Dist2D(Here,Goal)>110) { Fail(TEXT("district arrival")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour district stage=%d arrived in %.2fs"),Stage,Elapsed);
            if(bCapture) FScreenshotRequest::RequestScreenshot(Stage==160?TEXT("LaneEnd.png"):TEXT("OrchardEnd.png"),true,false);
            Player->Orbit(180,0);
            GoTo(MarketRoutes::Market,false);
            if(Path.IsEmpty()) { Fail(TEXT("district return")); return; }
            Next();
            break;
        }
        case 161:
        case 163:
            if(Elapsed<.5f || !Path.IsEmpty()) break;
            if(FVector::Dist2D(Here,MarketRoutes::Market)>110) { Fail(TEXT("market return")); return; }
            Stage=15;
            Elapsed=0;
            break;
#endif
        case 10:
            if (Elapsed<.35f) break;
            ClickWorld(AMarketSquare::PotteryOrigin());
            Next();
            break;
        case 11:
        {
            if (IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if (!Path.IsEmpty() || Elapsed<.5f) break;
            TActorIterator<AMarketSquare> Square(GetWorld());
            if (!Square || Square->ShopRoof->IsVisible() || FVector::Dist2D(Here,AMarketSquare::PotteryOrigin())>65)
                { Fail(TEXT("enter pottery and uncover roof")); return; }
            const auto& RoofParts=Square->ShopRoof->GetAttachChildren();
            if (RoofParts.Num()!=1 || RoofParts[0]->IsVisible())
                { Fail(TEXT("pottery tiles must lift with sign")); return; }
            FScreenshotRequest::RequestScreenshot(TEXT("MarketInside.png"),true,false);
            Next();
            break;
        }
        case 12:
            if(Elapsed<.8f) break;
            Player->Orbit(180,0);
            Next();
            break;
        case 13:
            if (Elapsed<.4f) break;
            ClickWorld(FVector(300,1530,0));
            Next();
            break;
        case 14:
        {
            if (IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if (!Path.IsEmpty() || Elapsed<.5f) break;
            TActorIterator<AMarketSquare> Square(GetWorld());
            if (!Square || !Square->ShopRoof->IsVisible() || Square->ShopRoof->GetAttachChildren().Num()!=1 ||
                !Square->ShopRoof->GetAttachChildren()[0]->IsVisible())
                { Fail(TEXT("pottery roof did not return")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour entered and exited pottery, both roof checks passed"));
            Next();
            break;
        }
        case 16:
        case 18:
        {
            if (IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if (Elapsed<.5f || !Path.IsEmpty()) break;
            const bool bLake=Stage==16;
            const FVector Target=bLake ? MarketRoutes::Landing : MarketRoutes::Market;
            if(FVector::Dist2D(Here,Target)>65) { Fail(TEXT("walk between market and lake")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour arrived at %s in %.1f seconds"),bLake?TEXT("pier"):TEXT("market"),Elapsed);
            if(bCapture && bLake) FScreenshotRequest::RequestScreenshot(TEXT("MarketLanding.png"),true,false);
            if (bLake) Next();
            else
            {
                Stage=15;
                Elapsed=0;
            }
            break;
        }
        case 17:
            if (Elapsed<1.f) break;
            if(FParse::Param(FCommandLine::Get(),TEXT("FishWatch")))
            {
                TActorIterator<AMarketSquare> Town(GetWorld());
                if(!Town || Elapsed>6.f) { Fail(TEXT("lake trout timing")); return; }
                const float Time=Town->TroutTime();
                if(FishPhase==0)
                {
                    const FVector Eye(830,8510,48);
                    auto* Camera=GetWorld()->SpawnActor<ACameraActor>(Eye,(FVector(830,8930,-94)-Eye).Rotation());
                    Camera->GetCameraComponent()->SetFieldOfView(49);
                    SetViewTarget(Camera);
                    GetHUD()->bShowHUD=false;
                    Town->WatchTrout();
                    ++FishPhase;
                }
                else if(FishPhase==1 && Time>.42)
                {
                    if(bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketLeap.png"),true,false);
                    ++FishPhase;
                }
                else if(FishPhase==2 && Time>1.18)
                {
                    if(bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketSplash.png"),true,false);
                    ++FishPhase;
                }
                else if(FishPhase==3 && Time<0)
                {
                    GetHUD()->bShowHUD=true;
                    SetViewTarget(Player);
                    ++FishPhase;
                }
                if(FishPhase<4) break;
            }
            Player->Orbit(180,0);
            TestCursor=CastChecked<AMarketHUD>(GetHUD())->RouteCenter();
            Key(EKeys::LeftMouseButton,IE_Pressed);
            Next();
            break;
        case 44:
            if(Elapsed<.55f) break;
            Origin=Here;
            ClickWorld(FVector(-1040,206,0));
            Next();
            break;
        case 45:
            // Input is dispatched after AdvanceTour. Measure from the first
            // held sample rather than including the previous frame's delta.
            if(!SteerFrames)
            {
                if(!bSteering)
                {
                    if(Elapsed>.65f) { Fail(TEXT("held input did not start")); return; }
                    break;
                }
                Elapsed=0;
            }
            if(Elapsed<.33f)
            {
                // Sweep the OS-independent test cursor continuously over
                // an open lane. Count distinct simulated steering samples.
                if(Path.IsEmpty() || !bSteering) { Fail(TEXT("lost held route")); return; }
                if(!LastSteerAim.Equals(Path.Last(),.1)) ++SteerUpdates;
                LastSteerAim=Path.Last();
                ++SteerFrames;
                FVector2D Point;
                if(!ProjectWorldLocationToScreen(FVector(-1040,206-260*(Elapsed-.28),0),Point))
                    { Fail(TEXT("pointer sweep")); return; }
                TestCursor=Point;
                break;
            }
            if(!SteerFrames || SteerUpdates*5<SteerFrames*4) { Fail(TEXT("stale steering samples")); return; }
            if(!bSteering || Path.IsEmpty() || Here.Y<Origin.Y+32) { Fail(TEXT("hold ground")); return; }
            if(bCapture && Elapsed-Dt<.33f)
            {
                FScreenshotRequest::RequestScreenshot(TEXT("MarketSteer.png"),true,false);
                break;
            }
            {
                FVector2D NextPixel;
                if(!ProjectWorldLocationToScreen(FVector(-1120,-435,0),NextPixel)) { Fail(TEXT("steer projection")); return; }
                TestCursor=NextPixel;
            }
            Origin=Here;
            Next();
            break;
        case 46:
            if(Elapsed<.43f) break;
            if(!bSteering || Path.IsEmpty() || Here.Y>Origin.Y-50) { Fail(TEXT("change direction")); return; }
            TestCursor=CastChecked<AMarketHUD>(GetHUD())->MillCenter();
            Next();
            break;
        case 47:
            if(Elapsed<.21f) break;
            if(!Path.IsEmpty() || InDialogue() || !bSteering) { Fail(TEXT("steer over UI")); return; }
            {
                // The road behind the player can project under the action bar
                // on taller displays. In that case aim across the same clear
                // lane. Only a pixel outside the HUD qualifies as ground.
                const auto* HUD=CastChecked<AMarketHUD>(GetHUD());
                int32 PixelWidth=0, PixelHeight=0;
                GetViewportSize(PixelWidth,PixelHeight);
                FVector2D Ground;
                auto VisibleRoad=[&](FVector Aim)
                {
                    return ProjectWorldLocationToScreen(Aim,Ground) &&
                        Ground.X>=0 && Ground.Y>=0 && Ground.X<PixelWidth && Ground.Y<PixelHeight &&
                        !HUD->OverControl(HUD->LocalPixel(Ground));
                };
                if(!VisibleRoad(FVector(-1540,-180,0)) && !VisibleRoad(FVector(-1240,190,0)))
                    { Fail(TEXT("resume projection")); return; }
                UE_LOG(LogTemp,Display,TEXT("PristonTour resume pixel %s"),*Ground.ToString());
                Origin=Here;
                TestCursor=Ground;
            }
            Next();
            break;
        case 48:
            if(Elapsed<.28f) break;
            if(IsInputKeyDown(EKeys::LeftMouseButton))
            {
                if(!bSteering || Path.IsEmpty() || FVector::Dist2D(Origin,Here)<8.)
                    { Fail(TEXT("resume steering")); return; }
                Key(EKeys::LeftMouseButton,IE_Released);
                Origin=Here;
                break;
            }
            if(Elapsed<.6f) break;
            if(!Path.IsEmpty() || bSteering || FVector::Dist2D(Origin,Here)>20)
                { Fail(TEXT("release steering")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour steering targets=%d frames=%d release_cm=%.1f"),
                SteerUpdates,SteerFrames,FVector::Dist2D(Origin,Here));
            UE_LOG(LogTemp,Display,TEXT("PristonTour held ground, turn, UI exclusion, resume and release passed"));
            Stage=15;
            break;
        case 49:
        case 50:
        case 51:
        {
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if(Elapsed<.5f || !Path.IsEmpty() || Player->GetVelocity().Size2D()>2) break;
            const FVector West(1650,MarketRoutes::MillBridge,0);
            const FVector Goal=Stage==50 ? West:MarketRoutes::Mill;
            TActorIterator<AMarketSquare> Town(GetWorld());
            if(!Town || !Town->MillWheel || FVector::Dist2D(Goal,Here)>55)
                { Fail(TEXT("mill arrival")); return; }
            if(Stage==51)
            {
                UE_LOG(LogTemp,Display,TEXT("PristonTour mill route and both directions over the arch passed"));
                Stage=15;
                break;
            }
            GoTo(Stage==49?West:MarketRoutes::Mill,false);
            if(Path.IsEmpty() || Path.Num()>12) { Fail(TEXT("mill bridge detour")); return; }
            Next();
            break;
        }
        case 37:
        {
            // Start on the public approach, then simulate clicks to travel
            // the last few metres, talk, replay and leave.
            if(Elapsed<.45f) break;
            auto People=SunwellCast::All();
            if(Visiting>=People.Num())
            {
                Player->SetActorLocation(MarketRoutes::Market+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
                Stage=43;
                Elapsed=0;
                break;
            }
            const auto& Person=People[Visiting];
            ATownGuide* Current=nullptr;
            for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
                if(It->Role()==Person.Role) Current=*It;
            if(!Current) { Fail(TEXT("missing live resident")); return; }
            const FVector Where=Current->GetNavAgentLocation();
            FVector Start=Where+FVector(535,0,0).RotateAngleAxis(Person.Yaw,FVector::UpVector);
            if(Person.Role==SunwellCast::ERole::Tobin) Start=FVector(830,7240,0);
            const double Yaw=(Where-Start).Rotation().Yaw;
            Player->SetActorLocation(Start+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
            Player->Orbit(Yaw-Player->Heading(),-42-Player->Tilt());
            Player->Zoom((Player->Distance()-1230)/95.f);
            if(bCapture || Film)
            {
                const FVector Focus=Where+FVector(0,0,123);
                const FVector Eye=Focus+FVector(245,0,23).RotateAngleAxis(Person.Yaw+16,FVector::UpVector);
                auto* Camera=GetWorld()->SpawnActor<ACameraActor>(Eye,(Focus-Eye).Rotation());
                Camera->GetCameraComponent()->SetFieldOfView(51);
                SetViewTarget(Camera);
                GetHUD()->bShowHUD=false;
                Stage=52;
                Elapsed=0;
                break;
            }
            Next();
            break;
        }
        case 52:
            if(Elapsed<(Film?2.4f:.68f)) break;
            if(bCapture) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Market%sWork.png"),SunwellCast::All()[Visiting].Id),true,false);
            Next();
            break;
        case 53:
            if(Elapsed<.42f) break;
            SetViewTarget(Player);
            GetHUD()->bShowHUD=true;
            Stage=38;
            Elapsed=0;
            break;
        case 38:
        {
            if(Elapsed<1.2f) break;
            ATownGuide* Person=nullptr;
            for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
                if(It->ResidentIndex==Visiting) Person=*It;
            if(!Person) { Fail(TEXT("missing town resident")); return; }
            const auto& Who=SunwellCast::All()[Visiting];
            if(!Person->HasOutfit() || !Person->HasTool())
                { Fail(TEXT("resident rig or work prop missing")); return; }
            if(FParse::Param(FCommandLine::Get(),TEXT("RequireWardrobe")) && Person->Vendor!=(Who.Preset!=0))
                { Fail(TEXT("local outfit or idle missing")); return; }
            if(FParse::Param(FCommandLine::Get(),TEXT("BaseCast")) && Person->Vendor)
                { Fail(TEXT("unexpected local outfit in base package")); return; }
            const auto* Body=Cast<UResidentMesh>(Person->GetMesh());
            if(Person->HasOutfit() && (!Body || Body->Poses<3 || (Person->Routine.bMoving ? Body->Gait<.1f : Body->Weight<.9f)))
                { Fail(TEXT("working pose")); return; }
            if(bCapture) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Market%sStreet.png"),Who.Id),true,false);
            if(Visiting%2)
            {
                const auto* UI=CastChecked<AMarketHUD>(GetHUD());
                TestCursor=UI->ResidentLabelCentre(Person);
                if(!TestCursor.IsSet() || UI->PersonAt(UI->LocalPixel(*TestCursor))!=Person)
                {
                    UE_LOG(LogTemp,Error,TEXT("Missing or mismatched nameplate for %s"),Who.Id);
                    Fail(TEXT("resident name tag"));
                    return;
                }
                Key(EKeys::LeftMouseButton,IE_Pressed);
            }
            else if(Who.Service==SunwellCast::EService::Potions)
                ClickWorld(MarketArt::Apothecary::SignPose().GetLocation());
            else ClickWorld(Person->GetActorLocation());
            Next();
            break;
        }
        case 39:
        {
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if(!InDialogue())
            {
                if(Elapsed>4) { Fail(TEXT("resident approach")); return; }
                break;
            }
            const auto& Who=SunwellCast::All()[Visiting];
            if(Guide()->ResidentIndex!=Visiting || !Guide()->CanTalkTo(Player) ||
               !Line().EqualTo(bNightLine ? Who.Night:Who.Day) || !SunwellCast::Voice(Who,bNightLine) ||
               ReadingKey!=(bNightLine?TEXT("Night"):TEXT("Day")))
                { Fail(TEXT("resident line or voice")); return; }
            if(CheckPlayback && !IsValid(Speech))
                { Fail(TEXT("resident voice playback")); return; }
            Next();
            break;
        }
        case 40:
        {
            if(Elapsed<(Film?6.f:.84f)) break;
            const auto& Who=SunwellCast::All()[Visiting];
            if(Guide()->HasOutfit() && CastChecked<UResidentMesh>(Guide()->GetMesh())->Weight>.02f)
                { Fail(TEXT("work during conversation")); return; }
            if(bCapture) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Market%s.png"),Who.Id),true,false);
            TestCursor=CastChecked<AMarketHUD>(GetHUD())->ReplayCenter();
            Key(EKeys::LeftMouseButton,IE_Pressed);
            Next();
            break;
        }
        case 41:
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if(Elapsed<.35f) break;
            if(!InDialogue() || (CheckPlayback && !ReadingAloud()))
                { Fail(TEXT("resident replay")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour resident=%s outfit=%d night=%d replay passed"),
                SunwellCast::All()[Visiting].Id,Guide()->HasOutfit(),bNightLine);
            Key(EKeys::Escape,IE_Pressed);
            Next();
            break;
        case 42:
            if(IsInputKeyDown(EKeys::Escape)) Key(EKeys::Escape,IE_Released);
            if(Elapsed<.4f) break;
            if(InDialogue() || Speech || GetViewTarget()!=Player)
                { Fail(TEXT("conversation cleanup")); return; }
            ++Visiting;
            Stage=37;
            Elapsed=0;
            break;
        case 43:
            if(Elapsed<2.6f) break;
            for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
            {
                const auto& R=It->Routine;
                if(R.bTalking || R.bHeld || (R.bMoving && (R.Path.IsEmpty() || R.Stalled>2.25f)) ||
                    (!R.bMoving && FMath::Abs(FRotator::NormalizeAxis(It->GetActorRotation().Yaw-R.Facing))>1))
                    { Fail(TEXT("resident did not resume assignment")); return; }
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour residents resumed their assignments"));
            Stage=15;
            Elapsed=0;
            break;
        case 30:
        {
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if(IsInputKeyDown(EKeys::M)) Key(EKeys::M,IE_Released);
            if(Elapsed<.45f) break;
            TActorIterator<AMarketSquare> Town(GetWorld());
            if(!Town || !Town->PortalPaint || Town->MusicEnabled() || Path.IsEmpty())
                { Fail(TEXT("music mute, portal material or route")); return; }
            Key(EKeys::M,IE_Pressed);
            Next();
            break;
        }
        case 31:
        {
            if(IsInputKeyDown(EKeys::M)) Key(EKeys::M,IE_Released);
            if(!Path.IsEmpty() || Elapsed<1.f || Player->GetVelocity().Size2D()>2) break;
            TActorIterator<AMarketSquare> Town(GetWorld());
            if(!Town || !Town->MusicEnabled() || !MarketPortal::Near(Here) || Room ||
               FMath::Abs(Player->Heading()-MarketPortal::Yaw)>3 ||
               FVector::Dist2D(Here,MarketPortal::Landing())>58)
                { Fail(TEXT("music or portal landing")); return; }
            if(bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketPortalApproach.png"),true,false);
            UE_LOG(LogTemp,Display,TEXT("PristonTour portal reached and music off/on passed"));
            Next();
            break;
        }
        case 32:
        {
            if(Elapsed<.55f) break;
            const FVector Eye=MarketPortal::Local(-517,-200,721);
            const FVector Focus=MarketPortal::Local(0,0,3);
            auto* Camera=GetWorld()->SpawnActor<ACameraActor>(Eye,(Focus-Eye).Rotation());
            Camera->GetCameraComponent()->SetFieldOfView(61);
            GetHUD()->bShowHUD=false;
            SetViewTarget(Camera);
            Next();
            break;
        }
        case 33:
            if(Elapsed<1.1f) break;
            if(TActorIterator<AMarketSquare>(GetWorld())->SealProgress()<1.25f)
                { Fail(TEXT("seal illumination")); return; }
            if(bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketStarwater.png"),true,false);
            Next();
            break;
        case 34:
        {
            if(Elapsed<1.6f) break;
            if(bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketStarwaterLater.png"),true,false);
            FHitResult Floor;
            const FVector A=MarketPortal::Local(-325,0,92),B=MarketPortal::Local(325,0,92);
            if(!GetWorld()->LineTraceSingleByChannel(Floor,Here,Here-FVector(0,0,162),ECC_Visibility) ||
               !MarketPortal::OnSeal(Floor.ImpactPoint) ||
               GetWorld()->LineTraceTestByChannel(A,B,ECC_Pawn,FCollisionQueryParams(NAME_None,false,Player)))
                { Fail(TEXT("portal floor or passage")); return; }
            GoTo(MarketPortal::Local(-712,0,0),false);
            Next();
            break;
        }
        case 35:
            if(Elapsed<1.2f || !Path.IsEmpty()) break;
            if(MarketPortal::Near(Here) || TActorIterator<AMarketSquare>(GetWorld())->SealProgress()>.01f)
                { Fail(TEXT("leave portal or fade")); return; }
            if(bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketResting.png"),true,false);
            ClickWorld(MarketPortal::Local(32,-33,0));
            Next();
            break;
        case 36:
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            {
                const float Progress=TActorIterator<AMarketSquare>(GetWorld())->SealProgress();
                if(bCapture && Progress>=.45f && Progress-Dt<.45f)
                    FScreenshotRequest::RequestScreenshot(TEXT("MarketIgnition.png"),true,false);
                if(Elapsed<1.1f || !Path.IsEmpty()) break;
                if(Progress<.15f) { Fail(TEXT("seal retrigger")); return; }
            }
            if(Room || FVector::Dist2D(Here,MarketPortal::Landing())>58)
                { Fail(TEXT("click on portal")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour floor portal click returned to centre"));
            GetHUD()->bShowHUD=true;
            SetViewTarget(Player);
            Stage=15;
            Elapsed=0;
            break;
        case 29:
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if(Elapsed<.5f || !Path.IsEmpty()) break;
            if(FVector::Dist2D(Here,CivicSquare::University.Landing())>61)
                { Fail(TEXT("campus walk")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour arrived at university in %.1f seconds"),Elapsed);
            if(bCapture) FScreenshotRequest::RequestScreenshot(TEXT("MarketScholar.png"),true,false);
            Stage=FParse::Param(FCommandLine::Get(),TEXT("WaylightWalk")) ? 70 : 15;
            if(Stage==70) Player->Orbit(63-Player->Heading(),-49-Player->Tilt());
            Elapsed=0;
            break;
        case 25:
        case 26:
        {
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if(Elapsed<.5f || !Path.IsEmpty()) break;
            const bool bBank=Stage==25;
            const auto& Site=CivicSquare::Offices[bBank?0:1];
            if(FVector::Dist2D(Here,Site.Landing())>61) { Fail(Site.Name); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour arrived at %s in %.1f seconds"),Site.Name,Elapsed);
            if(bCapture) FScreenshotRequest::RequestScreenshot(bBank ? TEXT("MarketArrival.png"):TEXT("MarketChamber.png"),true,false);
            if(bBank) { Stage=27; Elapsed=0; }
            else { Stage=15; Elapsed=0; }
            break;
        }
        case 27:
            if(Elapsed<.6f) break;
            Player->Orbit(180,0);
            Next();
            break;
        case 28:
            if(Elapsed<.8f) break;
            ClickWorld(CivicSquare::Offices[1].Landing()+FVector(224,0,143));
            Stage=26;
            Elapsed=0;
            break;
        case 19:
        case 22:
        {
            if (!Path.IsEmpty() || Elapsed<.75f) break;
            TActorIterator<AMarketSquare> Town(GetWorld());
            const double X=MarketRoutes::GateX;
            if(!Town || Town->GatePosition()>.01f ||
                !GetWorld()->LineTraceTestByChannel(FVector(X-190,41,105),FVector(X+190,41,105),ECC_Pawn))
                { Fail(TEXT("closed gate collision")); return; }
            ClickWorld(FVector(X,46,83));
            Next();
            break;
        }
        case 20:
        case 23:
        {
            if (IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            TActorIterator<AMarketSquare> Town(GetWorld());
            const double X=MarketRoutes::GateX;
            if(Elapsed>.24f && Path.IsEmpty()) { Fail(TEXT("gate click")); return; }
            if(FMath::Abs(Here.X-X)>235) break;
            if(!Town || Town->GatePosition()<.99f ||
                GetWorld()->LineTraceTestByChannel(FVector(X-190,61,105),FVector(X+190,61,105),ECC_Pawn))
                { Fail(TEXT("door did not clear passage")); return; }
            if(bCapture) FScreenshotRequest::RequestScreenshot(Stage==20 ? TEXT("MarketOpen.png"):TEXT("MarketReturn.png"),true,false);
            Next();
            break;
        }
        case 21:
        case 24:
        {
            if(!Path.IsEmpty()) break;
            const bool bOut=Stage==21;
            if (FMath::Abs(Here.X-MarketRoutes::GateX-(bOut?-758:758))>61)
                { Fail(TEXT("incomplete gate crossing")); return; }
            TActorIterator<AMarketSquare> Town(GetWorld());
            if (!Town || Town->GatePosition()>.01f) break;
            UE_LOG(LogTemp,Display,TEXT("PristonTour gate crossed and reclosed on %s side at %.1f"),bOut?TEXT("orchard"):TEXT("market"),Here.X);
            if(bOut)
            {
                Player->Orbit(180,0);
                Next();
            }
            else { Stage=15; Elapsed=0; }
            break;
        }
        case 54:
        case 55:
        case 56:
        case 57:
        {
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            // Let temporal AA accumulate a fresh history after changing scale.
            if(++GraphicsFrames<14 || Elapsed-Dt<.65f) break;
            if(!GraphicsOpen() || bGroundDown || !Path.IsEmpty()) { Fail(TEXT("graphics click leaked")); return; }
            const int32 Choice=Stage-55;
            if(Choice>=0)
            {
                if(Graphics!=Choice || !PristonGraphics::Matches(Choice) || !bGraphicsSaved ||
                    PristonGraphics::Load(true)!=Choice) { Fail(TEXT("graphics apply or reload")); return; }
                if(bCapture && TestCursor.IsSet())
                {
                    TestCursor.Reset();
                    FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("MarketGraphics%s.png"),
                        PristonGraphics::Profiles[Choice].Name),true,false);
                    break;
                }
            }
            if(Stage<57)
            {
                TestCursor=CastChecked<AMarketHUD>(GetHUD())->ProfileCenter(Choice+1);
                Key(EKeys::LeftMouseButton,IE_Pressed);
            }
            else Key(EKeys::Escape,IE_Pressed);
            GraphicsFrames=0;
            Next();
            break;
        }
        case 58:
            if(IsInputKeyDown(EKeys::Escape)) Key(EKeys::Escape,IE_Released);
            if(Elapsed<.25f) break;
            if(GraphicsOpen()) { Fail(TEXT("graphics Escape")); return; }
            Key(EKeys::G,IE_Pressed);
            Next();
            break;
        case 59:
            if(IsInputKeyDown(EKeys::G)) Key(EKeys::G,IE_Released);
            if(Elapsed<.25f) break;
            if(!GraphicsOpen()) { Fail(TEXT("graphics shortcut")); return; }
            TestCursor=FVector2D(3,3);
            Key(EKeys::LeftMouseButton,IE_Pressed);
            Next();
            break;
        case 60:
            if(IsInputKeyDown(EKeys::LeftMouseButton)) Key(EKeys::LeftMouseButton,IE_Released);
            if(Elapsed<.3f) break;
            if(GraphicsOpen() || bGroundDown || !Path.IsEmpty() || FVector::Dist2D(Here,Origin)>2)
                { Fail(TEXT("graphics dismissal moved player")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour Low Medium High apply, reload, shortcut and dismissal passed"));
            Stage=15;
            break;
        case 15:
            if(FParse::Param(FCommandLine::Get(),TEXT("SoundCheck")) &&
               !FParse::Param(FCommandLine::Get(),TEXT("NoSound")))
            {
                TActorIterator<AMarketSquare> Town(GetWorld());
                if(!Town || Town->StreamSeconds()<2.) { Fail(TEXT("mixer did not consume sound")); return; }
                UE_LOG(LogTemp,Display,TEXT("PristonTour stereo stream consumed %.3f seconds"),Town->StreamSeconds());
            }
            if(SunwellSurvey::Timing()) SunwellSurvey::Report();
            auto Report=[](const TCHAR* Label,TArray<float>& Samples)
            {
                if(Samples.IsEmpty()) return;
                Samples.Sort();
                double Sum=0;
                int32 Over=0;
                for(float Ms:Samples) { Sum+=Ms; Over+=Ms>16.667f; }
                int32 N=Samples.Num();
                UE_LOG(LogTemp,Display,TEXT("Resident timing %s frames=%d fps=%.2f mean=%.2f median=%.2f p95=%.2f p99=%.2f max=%.2f above16=%d"),
                    Label,N,N*1000./Sum,Sum/N,Samples[N/2],Samples[int(N*.95)],Samples[int(N*.99)],Samples.Last(),Over);
            };
            Report(TEXT("portrait"),PortraitTimes);
            Report(TEXT("approach"),StreetTimes);
            FrameTimes.Sort();
            double Total=0;
            for (float Ms:FrameTimes) Total+=Ms;
            int32 W=0,H=0;
            GetViewportSize(W,H);
            UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d frames=%d mean_ms=%.2f p95_ms=%.2f fps=%.1f captures=%d"),
                W,H,FrameTimes.Num(),Total/FrameTimes.Num(),FrameTimes[FMath::FloorToInt(.95*FrameTimes.Num())],
                FrameTimes.Num()*1000./Total,bCapture?1:0);
            UE_LOG(LogTemp,Display,TEXT("Market sample median=%.3f p99=%.3f max=%.3f above16=%d"),
                FrameTimes[FrameTimes.Num()/2],FrameTimes[FMath::FloorToInt(.99*FrameTimes.Num())],
                FrameTimes.Last(),FrameTimes.FilterByPredicate([](float Ms){return Ms>16.667f;}).Num());
            bTour=false;
            FPlatformMisc::RequestExit(false);
            break;
    }
#endif
}

// -ValeWalk carries its phase across two normal level changes in the game instance.
void AMarketController::AdvanceValeTour(float Dt)
{
#if !UE_BUILD_SHIPPING
    using namespace Windbell;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    // A manual playtest stays manual after travelling back to town.
    if(Hunt->TravelTest==-1) { bTour=false; return; }
    auto* Player=Cast<ATraveler>(GetPawn());
    auto* UI=Cast<AMarketHUD>(GetHUD());
    Elapsed+=Dt;
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("PristonTour FAIL Windbell step %d: %s"),Stage,Why);
        bTour=false;
        FPlatformMisc::RequestExitWithStatus(false,1);
    };
    if(Elapsed>(bInVale && FParse::Param(FCommandLine::Get(),TEXT("ValeReel"))?210.f:95.f)) { Fail(TEXT("timed out")); return; }
    if(!Player || !UI || Elapsed<.5f) return;
    if(FParse::Param(FCommandLine::Get(),TEXT("ClassVale")))
    {
        int TravelLook=2;
        FParse::Value(FCommandLine::Get(),TEXT("TravelLook="),TravelLook);
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six};
        if(TravelLook<0 || TravelLook>=UE_ARRAY_COUNT(Keys)) { Fail(TEXT("look index")); return; }
        if(!bInVale && !Hunt->TravelTest && !Stage && PlayerLook()!=TravelLook)
        {
            OpenClasses();
            ClassKey(Keys[TravelLook]);
            ClassKey(EKeys::Enter);
        }
        if(PlayerLook()!=TravelLook) { Fail(TEXT("look did not survive level travel")); return; }
    }
    auto Next=[&](int Index){Stage=Index; Elapsed=0;};
    auto StepsKey=[&](EInputEvent Event)
    {
        Super::InputKey(FInputKeyEventArgs(GetWorld()->GetGameViewport()->Viewport,FInputDeviceId::CreateFromInternalId(0),
            EKeys::K,Event,Event==IE_Released?0.f:1.f,false,FPlatformTime::Cycles64()));
    };
    auto Press=[&](FVector2D Pixel)
    {
        TestCursor=Pixel;
        CapturePointerInput(IE_Pressed);
        Click();
        ReleaseGround();
        TestCursor.Reset();
    };
    auto Shot=[&](const TCHAR* Label)
    {
        if(bCapture) FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Vale%s.png"),Label),true,false);
    };
    if(!Stage && (Elapsed<3 || UNavigationSystemV1::IsNavigationBeingBuiltOrLocked(GetWorld()))) return;
    if(bInVale && FParse::Param(FCommandLine::Get(),TEXT("FXStarChecks")))
    {
        if(!VFXSurvey::CheckStars(*Hunt,*Player)) { Fail(TEXT("Starfall lock or damage")); return; }
        int W,H;
        GetViewportSize(W,H);
        UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d Starfall lock, cooldown, contact, loss at 30 and 60"),W,H);
        bTour=false;
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(bInVale && VFXSurvey::Visit(*this,Dt,true)) return;
#if UE_BUILD_DEVELOPMENT
#include "FieldStudy.inl"
#endif
    if(bInVale && FParse::Param(FCommandLine::Get(),TEXT("PlayerMobility")))
    {
        StudyMobility(Dt);
        return;
    }
    if(bInVale && FParse::Param(FCommandLine::Get(),TEXT("PlayerInterrupt")))
    {
        InterruptPlayers();
        return;
    }
    if(bInVale && FParse::Param(FCommandLine::Get(),TEXT("PlayerStudy")))
    {
        StudyPlayers(Dt);
        return;
    }
    if(bInVale && bCapture && FParse::Param(FCommandLine::Get(),TEXT("ValeSurvey")))
    {
        int W,H;
        GetViewportSize(W,H);
        if(!Stage)
        {
            const double Area=ReachableSquareMetres(GetWorld(),Player->GetNavAgentLocation());
            if(Area<150000) { Fail(TEXT("survey footprint")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour Windbell survey %.1f m2"),Area);
            // North (-Y on the field plan) up. Include the ridges at any aspect ratio.
            const double HeightAbove=FMath::Max(31000.,23200.*W/H)/FMath::Tan(UE_DOUBLE_PI/6.)+2000;
            auto* Camera=GetWorld()->SpawnActor<ACameraActor>(FVector(0,0,HeightAbove),FRotator(-90,-90,0));
            auto* Lens=Camera->GetCameraComponent();
            Lens->SetFieldOfView(60);
            Lens->bConstrainAspectRatio=false;
            Lens->bOverrideAspectRatioAxisConstraint=true;
            Lens->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
            SetViewTarget(Camera);
            UI->bShowHUD=false;
            Next(1);
            return;
        }
        if(Stage==1)
        {
            if(Elapsed<1.5f) return;
            Shot(TEXT("Survey"));
            Next(2);
            return;
        }
        UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d Windbell survey"),W,H);
        bTour=false;
        FPlatformMisc::RequestExit(false);
        return;
    }
    if(bInVale && FParse::Param(FCommandLine::Get(),TEXT("ValeReel")))
    {
        if(FParse::Param(FCommandLine::Get(),TEXT("KnavePractice")))
        {
            if(!HasKnaveMotion() || !Hunt->Available(0)) { Fail(TEXT("missing Knave")); return; }
            if(!Stage)
            {
                Cancel();
                const FVector Start=Sites()[0].P+FVector(531,0,0);
                Player->SetActorLocationAndRotation(FVector(Start.X,Start.Y,Height(Start.X,Start.Y)+99),
                    FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
                Player->Orbit(180-Player->Heading(),-26-Player->Tilt());
                Player->Zoom((Player->Distance()-550.f)/95.f);
                Next(1);
                return;
            }
            if(Stage==1)
            {
                if(Hunt->Alert!=INDEX_NONE || Hunt->HP!=Life(1)) { Fail(TEXT("unsafe Knave start")); return; }
                Hunt->Notify(TEXT("Pear Rows    ·    Click the Clover Knave to fight"));
                Hunt->NoticeLeft=9;
                if(bCapture) { Next(2); return; }
                Hunt->TravelTest=-1;
                bTour=false;
                return;
            }
            if(Stage==2) { Shot(TEXT("KnavePractice")); Next(3); return; }
            int W,H;
            GetViewportSize(W,H);
            UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d manual Knave start"),W,H);
            bTour=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("FoxPractice")) && FParse::Param(FCommandLine::Get(),TEXT("FoxReel")))
        {
            // Same five opponents as the recording. Hand over outside their aggro radius.
            if(Hunt->Packs[2].Size!=PackLimit) { Fail(TEXT("use -ValeSeed=44 for pack practice")); return; }
            if(!Stage)
            {
                Cancel();
                const FVector Start=Clearings[2].Centre()+FVector(1160,0,0);
                Player->SetActorLocationAndRotation(FVector(Start.X,Start.Y,Height(Start.X,Start.Y)+99),
                    FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
                Player->Orbit(180-Player->Heading(),-36-Player->Tilt());
                Player->Zoom((Player->Distance()-755.f)/95.f);
                Next(1);
                return;
            }
            if(Stage==1)
            {
                if(Hunt->Alert!=INDEX_NONE || Hunt->HP!=Life(1)) { Fail(TEXT("unsafe practice start")); return; }
                Hunt->Notify(TEXT("Click a warden to approach    ·    Press Q when the pack closes in"));
                Hunt->NoticeLeft=15;
                if(bCapture) { Next(2); return; }
                Hunt->TravelTest=-1;
                bTour=false;
                return;
            }
            if(Stage==2) { Shot(TEXT("StarfallPractice")); Next(3); return; }
            int W,H;
            GetViewportSize(W,H);
            UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d manual Starfall start, five wardens"),W,H);
            bTour=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
        AdvanceHuntReel();
        return;
    }
#if UE_BUILD_DEVELOPMENT
    // A first complete hunt, then normal cart and bell crossings with the same bag.
    static int CompletedTrips=0;
    static const int Trips=[] { int Count=1; FParse::Value(FCommandLine::Get(),TEXT("ReturnTrips="),Count); return FMath::Clamp(Count,1,20); }();
    if(CompletedTrips && bInVale)
    {
        if(Elapsed<6) return;
        if(FVector::Dist2D(Player->GetActorLocation(),Bell)>500 || Hunt->Models.Num()!=Sites().Num())
            { Fail(TEXT("repeat arrival")); return; }
        Hunt->TravelTest=2;
        Press(UI->TravelCenter());
        if(!bChangingMap) Fail(TEXT("repeat departure"));
        return;
    }
#endif
    const bool TestThief=FParse::Param(FCommandLine::Get(),TEXT("BellThiefWalk"));
    const bool RosterTest=FParse::Param(FCommandLine::Get(),TEXT("MonsterWalk"));
    const bool Regular=InRoster(1) && InRoster(3);
    auto* Wallet=GetGameInstance()->GetSubsystem<UWaylightSession>();
    const FVector Here=Player->GetActorLocation();
    if(!bInVale)
    {
        if(Hunt->TravelTest==2)
        {
            const bool Rewards=TestThief?
                Hunt->Wins==1 && Hunt->Bag[BellThief]==1 && !Hunt->Bag[3] && Hunt->XP==Reward(3) && Hunt->GoldEarned==2:
                Regular?Hunt->Wins==2 && Hunt->Bag[3]==1 && Hunt->Bag[1]==1 && Hunt->Bag[Sweetleaf]==1 &&
                    Hunt->XP==Reward(1)+Reward(3) && Hunt->GoldEarned==3:
                !Hunt->Wins && Hunt->Bag[Sweetleaf]==1 && !Hunt->GoldEarned;
            if(FParse::Param(FCommandLine::Get(),TEXT("PearTravel")))
            {
                auto& Day=*GetGameInstance()->GetSubsystem<UResidentDay>();
                TSet<FString> CastIds;
                for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
                {
                    const FString Name=SunwellCast::At(It->ResidentIndex).Id;
                    if(CastIds.Contains(Name)) { Fail(TEXT("duplicated resident on return")); return; }
                    CastIds.Add(Name);
                }
                if(CastIds.Num()!=12 || Day.Transfers!=1 || !Day.AtInn() || Day.Busy())
                    { Fail(TEXT("pear travel reconciliation")); return; }
                UE_LOG(LogTemp,Display,TEXT("Pear travel one offscreen handoff and twelve residents on return"));
            }
            if(Wallet->Coins()!=Hunt->InitialCoins+Hunt->GoldEarned)
            { Fail(TEXT("wallet after travel")); return; }
            if(FVector::Dist2D(Here,Cart)>500 || !Rewards || !Guide())
            { Fail(TEXT("return location, cast or rewards")); return; }
#if UE_BUILD_DEVELOPMENT
            if(Trips>1)
            {
                if(Elapsed<6) return;
                ++CompletedTrips;
                UE_LOG(LogTemp,Display,TEXT("PerfTrip %d XP=%d coins=%d"),CompletedTrips,Hunt->XP,Wallet->Coins());
                if(CompletedTrips<Trips)
                {
                    Hunt->TravelTest=1;
                    Press(UI->TravelCenter());
                    if(!bChangingMap) Fail(TEXT("repeat town departure"));
                    return;
                }
            }
#endif
            int W,H;
            GetViewportSize(W,H);
            UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d Windbell round trip, XP=%d drops=%d herbs=%d gold=%d"),
                W,H,Hunt->XP,Hunt->Bag[1]+Hunt->Bag[3]+Hunt->Bag[BellThief],Hunt->Bag[Sweetleaf],Hunt->GoldEarned);
            bTour=false;
            FPlatformMisc::RequestExit(false);
            return;
        }
        if(!Stage)
        {
            Press(UI->TravelCenter());
            if(Path.IsEmpty()) { Fail(TEXT("town route")); return; }
            if(!FParse::Param(FCommandLine::Get(),TEXT("ValeRoad")))
            {
                Cancel();
                Player->SetActorLocation(Cart+FVector(140,0,100));
            }
            Next(1);
        }
        else if(Path.IsEmpty())
        {
            if(FVector::Dist2D(Here,Cart)>500) { Fail(TEXT("cart landing")); return; }
            if(FParse::Param(FCommandLine::Get(),TEXT("PearTravel")))
            {
                auto& Day=*GetGameInstance()->GetSubsystem<UResidentDay>();
                auto& Clock=*GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
                if(!Day.Busy() && !Day.Transfers)
                {
                    if(Clock.Hour<17.9) Clock.NextLight();
                    return;
                }
                if(!Day.bRouteProved || Day.StageNow!=EErrand::Carry) return;
                UE_LOG(LogTemp,Display,TEXT("Pear travel left during carry with validated path"));
            }
            Hunt->TravelTest=1;
            Press(UI->TravelCenter());
            if(!bChangingMap) Fail(TEXT("depart town"));
        }
        return;
    }
    if(!Stage)
    {
        FBox Bounds(ForceInit);
        const double Area=ReachableSquareMetres(GetWorld(),Player->GetNavAgentLocation(),&Bounds);
        UE_LOG(LogTemp,Display,TEXT("PristonTour Windbell %.1f m2, spans %s m, %d sites"),
            Area,*(Bounds.GetSize()/100.).ToString(),Sites().Num());
        if(Area<150000 || Bounds.GetSize().X<48000 || Bounds.GetSize().Y<34000 ||
           Sites().Num()!=71+PackLimit*UE_ARRAY_COUNT(Clearings)+int(HasBellThief()) ||
           Hunt->Models.Num()!=Sites().Num() || FVector::Dist2D(Here,Bell)>200)
        { Fail(TEXT("footprint or population")); return; }
        if(FParse::Param(FCommandLine::Get(),TEXT("SoundCheck")) && !FSunwellSound::CheckVale())
        { Fail(TEXT("field music and wildlife")); return; }
        auto PathOK=[&](FVector From,FVector To,double Limit)
        {
            auto* Route=UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(),From,To,Player);
            return Route && Route->IsValid() && !Route->IsPartial() && Route->GetPathLength()<Limit;
        };
        int I=0;
        for(const auto& Lap:Laps())
        {
            for(int J=0;J<Lap.Kinds.Num();++J)
            {
                const FSite& Site=Sites()[I+J];
                if(!PathOK(Site.P,Sites()[I+(J+1)%Lap.Kinds.Num()].P,6400))
                { UE_LOG(LogTemp,Warning,TEXT("Broken lap at %d"),I+J); Fail(TEXT("lap")); return; }
            }
            I+=Lap.Kinds.Num();
        }
        for(const auto& Site:Sites())
        {
            if(Safe(Site.P) || !PathOK(Bell,Site.P,72000))
            { UE_LOG(LogTemp,Warning,TEXT("Bad site %s"),*Site.P.ToString()); Fail(TEXT("unreachable site")); return; }
        }
        for(const auto& Place:Clearings)
            if(!PathOK(Bell,Place.Edge(),72000) || !PathOK(Place.Edge(),Place.Centre(),1800))
            { Fail(TEXT("clearing approach")); return; }
        for(TActorIterator<AMarketSquare> Scene(GetWorld());Scene;++Scene)
        {
            TInlineComponentArray<UPointLightComponent*> Fires(*Scene);
            if(Fires.RemoveAll([](const UPointLightComponent* P)
                { return P->ComponentHasTag(TEXT("Priston.Bounce")) && P->Intensity>0 &&
                    FVector::Dist2D(P->GetComponentLocation(),FVector(24420,735,0))<220 && !P->CastShadows; })!=1)
                { Fail(TEXT("missing East Bell fill")); return; }
            if(Fires.Num()!=UE_ARRAY_COUNT(Camps)) { Fail(TEXT("extra field lights")); return; }
            for(const auto& Camp:Camps)
                if(!Fires.ContainsByPredicate([&](auto* L){ return FVector::Dist2D(L->GetComponentLocation(),FVector(Camp,0))<5 && L->Intensity>0; }))
                { Fail(TEXT("unlit fire")); return; }
        }
        for(int Y:{-9600,0,9800})
        for(int S:{-1,1})
            if(!PathOK(FVector(Brook(Y)-S*940,Y,0),FVector(Brook(Y)+S*940,Y,0),2400))
            { Fail(TEXT("brook crossing")); return; }
        int LastHP=0,LastHit=0,LastXP=0;
        for(int Map=1;Map<=HuntingMaps;++Map)
        {
            if(Map>1 && (Rank(Map,1)>=Rank(Map-1,Rare-1) || Rank(Map,1)!=Rank(Map-1,4)))
            { Fail(TEXT("rank overlap")); return; }
            // Project the same 66 ordinary sites at each offset. Equal counts let us compare sums.
            int HP=0,Damage=0,XP=0;
            for(const auto& Site:Sites())
            {
                if(Site.Kind>=Rare || Site.Pack!=INDEX_NONE) continue;
                const int R=Rank(Map,Site.Kind);
                HP+=Health(R);
                Damage+=Windbell::Hit(R);
                XP+=Reward(R);
            }
            if(HP<=LastHP || Damage<=LastHit || XP<=LastXP)
            { Fail(TEXT("average encounter progression")); return; }
            LastHP=HP;
            LastHit=Damage;
            LastXP=XP;
        }
        int Monsters=0,Plants=0;
        Hunt->InitialCoins=Wallet->Coins();
        for(int J=0;J<Sites().Num();++J)
        {
            const auto& Site=Sites()[J];
            const bool Ready=InRoster(Site.Kind);
            if(Hunt->Models[J].IsValid()!=Ready || (Site.Pack==INDEX_NONE && Hunt->Available(J)!=Ready))
            { Fail(TEXT("inactive spawn or missing model")); return; }
            if(!Hunt->Available(J)) continue;
            if(Site.Plant()) ++Plants;
            else ++Monsters;
        }
        for(const auto& Pack:Hunt->Packs)
        {
            if(!InRoster(Sites()[Pack.First].Kind))
            {
                if(Pack.Alive || Pack.Size || Pack.Alert) { Fail(TEXT("inactive pack")); return; }
                continue;
            }
            if(Pack.Size<3 || Pack.Size>5 || Pack.Alert) { Fail(TEXT("pack size or spawn")); return; }
            for(int J=0;J<PackLimit;++J)
                if(Hunt->Available(Pack.First+J)!=(J<Pack.Size)) { Fail(TEXT("dormant monster")); return; }
        }
        UE_LOG(LogTemp,Display,TEXT("PristonTour roster monsters=%d plants=%d packs=%d/%d/%d"),Monsters,Plants,
            Hunt->Packs[0].Size,Hunt->Packs[1].Size,Hunt->Packs[2].Size);
        if(Plants!=4) { Fail(TEXT("gathering sites")); return; }
        if(HasPacks())
        {
            Press(UI->LapCenter(Laps().Num()));
            if(Path.IsEmpty() || !Hunt->Available(FollowSite)) { Fail(TEXT("scout pack")); return; }
            Cancel();
        }
        Hunt->NoticeLeft=0;
        if(RosterTest)
        {
            for(int K=1;K<=Rare;++K) if(!InRoster(K)) { Fail(TEXT("missing local monster")); return; }
            Next(60);
            return;
        }
        if(TestThief)
        {
            if(!HasBellThief()) { Fail(TEXT("missing Bell Thief")); return; }
            Press(UI->LapCenter(0));
            if(!Hunt->Available(FollowSite) || Path.IsEmpty()) { Fail(TEXT("orchard approach")); return; }
            Next(50);
            return;
        }
        if(!Regular) { Next(5); return; }
        Shot(TEXT("Bell"));
        StepsKey(IE_Pressed);
        Next(1);
    }
    else if(Stage==1)
    {
        StepsKey(IE_Released);
        if(Hunt->Footsteps) { Fail(TEXT("mute footsteps")); return; }
        const FVector Den=Sites()[0].P;
        Press(UI->LapCenter(0));
        if(FollowSite!=0 || Path.IsEmpty()) { Fail(TEXT("Pear Rows button")); return; }
        if(!FParse::Param(FCommandLine::Get(),TEXT("ValeRoad")))
        {
            Cancel();
            Player->SetActorLocation(Den+FVector(775,0,100));
        }
        Next(2);
    }
    else if(Stage==2 && FVector::Dist2D(Here,Sites()[0].P)<850)
    {
        Cancel();
        Player->Orbit(180-Player->Heading(),-4);
        Player->Zoom(5);
        StepsKey(IE_Pressed);
        Next(3);
    }
    else if(Stage==3)
    {
        StepsKey(IE_Released);
        if(!Hunt->Footsteps) { Fail(TEXT("restore footsteps")); return; }
        Hunt->NoticeLeft=0;
        FVector2D Pixel;
        if(!ProjectWorldLocationToScreen(Hunt->Position(0)+FVector(0,0,44),Pixel))
        { Fail(TEXT("knave projection")); return; }
        Shot(TEXT("Knave"));
        Press(Pixel);
        if(Hunt->Target!=0) { Fail(TEXT("knave click")); return; }
        Next(4);
    }
    else if(Stage==4 && Hunt->Wins==1)
    {
        if(Hunt->Available(0) || Hunt->Bag[1]!=1 || Hunt->XP!=Reward(1) || Hunt->Casts!=3 || Hunt->Hits!=3)
        { Fail(TEXT("reward or cooldown")); return; }
        Shot(TEXT("Reward"));
        Next(5);
    }
    else if(Stage==5)
    {
        Player->SetActorLocation(Sites()[67].P+FVector(420,0,100));
        Next(6);
    }
    else if(Stage==6)
    {
        ChooseSite(67);
        Next(7);
    }
    else if(Stage==7 && Hunt->Bag[Sweetleaf]==1)
    {
        ToggleFieldGuide();
        Next(8);
    }
    else if(Stage==8)
    {
        if(!bBook) { Fail(TEXT("field guide")); return; }
        Shot(TEXT("Guide"));
        Next(9);
    }
    else if(Stage==9)
    {
        Back();
        if(bBook) { Fail(TEXT("closing guide")); return; }
        Hunt->NoticeLeft=0;
        Next(Regular?(bCapture?10:44):40);
    }
    else if(Stage>=10 && Stage<40)
    {
        const int Index=(Stage-10)/2;
        const int Views[]={10,1,3,22,24,35,48,45,62,66,-1,-2,-3,-4};
        const TCHAR* Names[]={TEXT("CloverKnave"),TEXT("OrchardGuard"),TEXT("Thornshot"),TEXT("BriarWatch"),TEXT("BrookSeer"),TEXT("ReedHexer"),
            TEXT("BellscarOrc"),TEXT("ScaleWarden"),TEXT("Ridge"),TEXT("ValeWyrm"),TEXT("Bridge"),TEXT("Reeds"),TEXT("Orchard"),TEXT("Camp")};
        static_assert(UE_ARRAY_COUNT(Views)==UE_ARRAY_COUNT(Names));
        if(Index>=UE_ARRAY_COUNT(Views))
        {
            SetViewTarget(Player);
            if(Portrait) { Portrait->Destroy(); Portrait=nullptr; }
            Next(44);
            return;
        }
        const int Den=Views[Index];
        auto FrameWildlife=[&](FVector Centre,double Facing)
        {
            const double Size=Den==-4?180.:Sites()[Den].Species().Size;
            const FVector Eye=Centre+FRotator(0,Facing+26,0).Vector()*(2.26*Size)+FVector(0,0,.74*Size);
            Portrait->SetActorLocationAndRotation(Eye,(Centre+FVector(0,0,.50*Size)-Eye).Rotation());
        };
        if(Stage%2==0)
        {
            const FVector Spot=Den>=0?Sites()[Den].P:Den==-1?FVector(-5000,0,0):
                Den==-2?FVector(-7200,9800,0):Den==-4?FVector(Camps[0],0):FVector(16800,-7100,Height(16800,-7100));
            const double Yaw=Den>=0?IdleYaw(Den)+180.:177.;
            const FVector Pos=Spot-FRotator(0,Yaw,0).Vector()*(Den>=0?700.:Den==-4?420.:1450.);
            Player->SetActorLocation(FVector(Pos.X,Pos.Y,Height(Pos.X,Pos.Y)+100));
            if(Den>=0 || Den==-4)
            {
                if(!Portrait) Portrait=GetWorld()->SpawnActor<ACameraActor>();
                Portrait->GetCameraComponent()->bConstrainAspectRatio=false;
                Portrait->GetCameraComponent()->FieldOfView=52;
                FrameWildlife(Spot,Yaw-180.);
                SetViewTarget(Portrait);
            }
            else SetViewTarget(Player);
            Player->Orbit(Yaw-Player->Heading(),(Den>=0?-33.:-38.)-Player->Tilt());
            Player->Zoom((Player->Distance()-(Den>=0?600.f:1980.f))/95.f);
            Next(Stage+1);
        }
        else
        {
            if(Den>=0) FrameWildlife(Hunt->Position(Den),Hunt->Animals[Den].Yaw);
            if(Elapsed>.92f && (Den<0 || Hunt->Animals[Den].Speed<2 || Elapsed>3))
            { Shot(Names[Index]); Next(Stage+1); }
        }
    }
    else if(Stage==44)
    {
        Cancel();
        Player->SetActorLocation(Clearings[0].Edge()+FVector(0,0,100));
        Player->Orbit(180-Player->Heading(),-41.-Player->Tilt());
        Player->Zoom((Player->Distance()-710.f)/95.f);
        Next(45);
    }
    else if(Stage==45 && Elapsed>1.2)
    {
        if(Hunt->Alert!=INDEX_NONE) { Fail(TEXT("unsafe scouting edge")); return; }
        Shot(TEXT("Clearing"));
        Next(49);
    }
    else if(Stage==49)
    {
        Player->SetActorLocation(Clearings[0].Centre()+FVector(575,0,100));
        Next(46);
    }
    else if(Stage==46 && ((Elapsed>2.1 && Hunt->Strike>.05 && Hunt->Strike<.145) || Elapsed>3))
    {
        if(Hunt->Alert!=0) { Fail(TEXT("pack detection")); return; }
        Shot(TEXT("Pack"));
        // The Cleric fires Bellbolts only at a selected enemy. Other classes
        // automatically defend against the nearest member of the pack.
        if(PlayerLook()==PristonClasses::Cleric)
        {
            const int First=Hunt->Packs[0].First;
            ChooseSite(First);
            if(Hunt->Target!=First) { Fail(TEXT("Cleric pack selection")); return; }
        }
        Next(47);
    }
    else if(Stage==47 && Hunt->Wins==2)
    {
        const auto& Group=Hunt->Packs[0];
        int Attackers=0;
        for(int J=0;J<Group.Size;++J) if(Hunt->Animals[Group.First+J].Attacked) ++Attackers;
        UE_LOG(LogTemp,Display,TEXT("PristonTour pack=%d attacked=%d alive=%d hp=%d"),Group.Size,Attackers,Group.Alive,Hunt->HP);
        if(Attackers!=Group.Size) { Fail(TEXT("too few attackers")); return; }
        if(Hunt->HP>Life(1)-3*Group.Size || Hunt->Bag[3]!=1 || Group.Alive!=Group.Size-1 ||
           Hunt->XP!=Reward(1)+Reward(3))
        { Fail(TEXT("group attacks or reward")); return; }
        GoTo(Clearings[0].Edge()+FVector(440,0,0),false);
        if(Path.IsEmpty()) { Fail(TEXT("escape route")); return; }
        Next(48);
    }
    else if(Stage==48 && Path.IsEmpty())
    {
        if(Hunt->Alert!=INDEX_NONE || Hunt->Target!=INDEX_NONE || Hunt->Wins!=2)
        { Fail(TEXT("pack leash")); return; }
        if(FParse::Param(FCommandLine::Get(),TEXT("SoundCheck")) &&
           !FParse::Param(FCommandLine::Get(),TEXT("NoSound")))
        {
            TActorIterator<AMarketSquare> Scene(GetWorld());
            if(!Scene || Scene->StreamSeconds()<2.) { Fail(TEXT("field stream")); return; }
            UE_LOG(LogTemp,Display,TEXT("PristonTour Windbell audio consumed %.2f seconds"),Scene->StreamSeconds());
        }
        Next(40);
    }
    else if(Stage>=50 && Stage<=56)
    {
        const int Den=Sites().Num()-1;
        const auto& Thief=Hunt->Animals[Den];
        if(Stage==50 && Path.IsEmpty())
        {
            Cancel();
            Shot(TEXT("PearRows"));
            Next(51);
        }
        else if(Stage==51)
        {
            Portrait=GetWorld()->SpawnActor<ACameraActor>();
            Portrait->GetCameraComponent()->bConstrainAspectRatio=false;
            Portrait->GetCameraComponent()->FieldOfView=47;
            SetViewTarget(Portrait);
            UI->bShowHUD=false;
            Next(52);
        }
        else if(Stage==52)
        {
            const FVector Eye=Thief.Feet+FRotator(0,Thief.Yaw+23,0).Vector()*304+FVector(0,0,91);
            Portrait->SetActorLocationAndRotation(Eye,(Thief.Feet+FVector(0,0,61)-Eye).Rotation());
            if(Elapsed<1.6f || Thief.Speed>1) return;
            Shot(TEXT("BellThief"));
            Next(53);
        }
        else if(Stage==53)
        {
            UI->bShowHUD=true;
            SetViewTarget(Player);
            Portrait->Destroy();
            Portrait=nullptr;
            Player->Orbit((Thief.Feet-Here).Rotation().Yaw-Player->Heading(),-32.-Player->Tilt());
            Player->Zoom((Player->Distance()-680.f)/95.f);
            Next(54);
        }
        else if(Stage==54 && Elapsed>1.4f)
        {
            FVector2D Pixel;
            if(!ProjectWorldLocationToScreen(Thief.Feet+FVector(0,0,75),Pixel))
            { Fail(TEXT("goblin projection")); return; }
            Press(Pixel);
            if(Hunt->Target!=Den) { Fail(TEXT("goblin selection")); return; }
            Next(55);
        }
        else if(Stage==55 && Hunt->Bites)
        {
            Shot(TEXT("ThiefSwipe"));
            Next(56);
        }
        else if(Stage==56 && Hunt->Wins && !Thief.Fall)
        {
            UE_LOG(LogTemp,Display,TEXT("PristonTour Bell Thief hits=%u counters=%u HP=%d bells=%d"),
                Hunt->Hits,Hunt->Bites,Hunt->HP,Hunt->Bag[BellThief]);
            // A slow screenshot can let a third swipe land before the fifth bolt.
            if(Hunt->Hits!=5 || (Hunt->Bites!=2 && Hunt->Bites!=3) || Hunt->HP!=Life(1)-int(Hunt->Bites)*Windbell::Hit(3) ||
               Hunt->Available(Den) || Hunt->Models[Den]->IsVisible() || Hunt->Bag[BellThief]!=1 || Hunt->Bag[3])
            { Fail(TEXT("goblin damage, drop or cooldown")); return; }
            ToggleFieldGuide();
            Shot(TEXT("BellGuide"));
            Next(57);
        }
    }
    else if(Stage>=60 && Stage<60+4*Rare)
    {
        // Each species fights once, with a fresh health pool and appropriate level.
        // Keep actual bag and wallet totals so duplicate rewards fail the walk.
        const int K=1+(Stage-60)/4;
        const int Den=Sites().IndexOfByPredicate([&](const FSite& S){return S.Kind==K && S.Pack==INDEX_NONE;});
        if(Den==INDEX_NONE) { Fail(TEXT("missing solo den")); return; }
        const auto& Site=Sites()[Den];
        const auto& A=Hunt->Animals[Den];
        const int TestLevel=FMath::Max(1,K-3);
        const bool Caster=Site.Species().Caster;
        if(Stage%4==0)
        {
            Cancel();
            Hunt->NoticeLeft=0;
            Hunt->Level=TestLevel;
            Hunt->XP=0;
            Hunt->HP=Life(TestLevel);
            Hunt->Casts=Hunt->Hits=Hunt->Bites=Hunt->Launches=0;
            const FVector Start=Site.P+FVector(K==Rare?815:705,0,0);
            Player->SetActorLocation(FVector(Start.X,Start.Y,Height(Start.X,Start.Y)+99));
            Player->Orbit(180.-Player->Heading(),-30.-Player->Tilt());
            Player->Zoom((Player->Distance()-(K==Rare?1040.f:755.f))/95.f);
            Next(Stage+1);
        }
        else if(Stage%4==1 && Elapsed>1)
        {
            ChooseSite(Den);
            if(Hunt->Target!=Den) { Fail(TEXT("monster selection")); return; }
            Next(Stage+1);
        }
        else if(Stage%4==2 && (Caster?A.Missile>0 && A.Missile<.29f:A.Contact>0))
        {
            Shot(Site.Species().Model);
            Next(Stage+1);
        }
        else if(Stage%4==3 && Hunt->Bag[K] && !A.Fall)
        {
            int Total=0;
            for(int N=1;N<=K;++N) Total+=Roster[N-1].Coins;
            UE_LOG(LogTemp,Display,TEXT("PristonTour win %s hits=%u counters=%u launches=%u XP=%d gold=%d"),
                Site.Name(),Hunt->Hits,Hunt->Bites,Hunt->Launches,Hunt->XP,Hunt->GoldEarned);
            if(Hunt->Bag[K]!=1 || Hunt->Wins!=K || Hunt->XP!=Reward(K) || !Hunt->Bites ||
                !Hunt->Hits || (Hunt->Launches>0)!=Caster || Hunt->Available(Den) || Hunt->Models[Den]->IsVisible() ||
                Hunt->GoldEarned!=Total || Wallet->Coins()!=Hunt->InitialCoins+Total)
            { Fail(TEXT("attack, gold, XP or respawn")); return; }
            if(K==Rare) ToggleFieldGuide();
            Next(Stage+1);
        }
    }
    else if(Stage==60+4*Rare) { Shot(TEXT("MonsterGuide")); Next(Stage+1); }
    else if(Stage==61+4*Rare)
    {
        int W,H;
        GetViewportSize(W,H);
        UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d roster wins=%d gold=%d"),W,H,Hunt->Wins,Hunt->GoldEarned);
        bTour=false;
        FPlatformMisc::RequestExit(false);
    }
    else if(Stage==57) { Back(); Next(40); }
    else if(Stage==40)
    {
        Player->SetActorLocation(Bell+FVector(-650,0,100));
        Next(41);
    }
    else if(Stage==41)
    {
        Press(UI->TravelCenter());
        if(Path.IsEmpty()) { Fail(TEXT("return path")); return; }
        Next(42);
    }
    else if(Stage==42 && Path.IsEmpty())
    {
        Hunt->TravelTest=2;
        Press(UI->TravelCenter());
        if(!bChangingMap) Fail(TEXT("depart vale"));
    }
#endif
}
