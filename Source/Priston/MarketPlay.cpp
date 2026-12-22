#include "MarketPlay.h"
#include "PristonPerf.h"
#include "PristonAudio.h"
#include "GuildClient.h"
#include "MarketRoutes.h"
#include "Windbell.h"
#include "Engine/GameInstance.h"
#include "SunwellCast.h"
#include "Sound/SoundWave.h"
#include "Components/AudioComponent.h"
#include "Components/PointLightComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Kismet/GameplayStatics.h"
#include "MarketPortal.h"
#include "MarketSquare.h"
#include "MarketPlaces.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CivicSquare.h"
#include "PristonClimate.h"
#include "Engine/GameInstance.h"
#include "TownFigure.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "NavigationPath.h"
#include "NavigationSystem.h"

AMarketMode::AMarketMode()
{
    DefaultPawnClass = ATraveler::StaticClass();
    PlayerControllerClass = AMarketController::StaticClass();
    HUDClass = AMarketHUD::StaticClass();
}

AMarketController::AMarketController()
{
    bShowMouseCursor = true;
    DefaultMouseCursor = EMouseCursor::Default;
}

void AMarketController::BeginPlay()
{
    Super::BeginPlay();
    if (!IsLocalController()) return;
    bInVale=Windbell::InVale(GetWorld());
    // Let the OS composite the pointer independently of the Metal frame.
    // The 32 point needle has two points of transparent padding at the tip.
    if(auto* Viewport=GetWorld()->GetGameViewport())
    {
        const FVector2D Hotspot(2./31.,2./31.);
        bNativeCursor=Viewport->SetHardwareCursor(EMouseCursor::Default,TEXT("Cursors/Needle"),Hotspot)
            && Viewport->SetHardwareCursor(EMouseCursor::Hand,TEXT("Cursors/Amber"),Hotspot);
        UE_LOG(LogTemp,Display,TEXT("Priston compass cursor native=%d"),int(bNativeCursor));
    }
    FInputModeGameAndUI Mode;
    Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
    Mode.SetHideCursorDuringCapture(false);
    SetInputMode(Mode);
    for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
        if(It->ResidentIndex==0) { LocalGuide=*It; break; }
#if !UE_BUILD_SHIPPING
    bCapture = FParse::Param(FCommandLine::Get(), TEXT("MarketShots"));
    bTour = FParse::Param(FCommandLine::Get(), TEXT("PristonTour"));
    if (bTour && FParse::Param(FCommandLine::Get(),TEXT("MarketCycle"))) LightingStage = 0;
    if (bTour && FParse::Param(FCommandLine::Get(),TEXT("SeasonCycle"))) SeasonStage = 0;
    if (bTour && bCapture && (FParse::Param(FCommandLine::Get(),TEXT("TownViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("LakeViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("CourtViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("RiverViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("LaneViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("MageViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("AlpineViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("DetailViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("CollegeViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("CivicViews")) ||
        FParse::Param(FCommandLine::Get(),TEXT("GateViews")))) TownView = 0;
#endif
    if(GetWorld()->WorldType==EWorldType::PIE) PreviousQuality=Scalability::GetQualityLevels();
    if(!bTour) Graphics=PristonGraphics::Load(false);
    else
    {
        FString Preset;
        FParse::Value(FCommandLine::Get(),TEXT("GraphicsPreset="),Preset);
        Graphics=PristonGraphics::Index(Preset);
    }
    PristonGraphics::Apply(Graphics);
#if !UE_BUILD_SHIPPING
    if(!bTour && (Guild=FGuildClient::Open()).IsValid()) return;
#endif
    AtlasStart();
#if UE_BUILD_DEVELOPMENT
    PristonPerf::Start();
#endif
}

void AMarketController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    if(PreviousQuality.IsSet()) Scalability::SetQualityLevels(PreviousQuality.GetValue());
    Super::EndPlay(EndPlayReason);
}

bool AMarketController::InputKey(const FInputKeyEventArgs& Params)
{
    // Only the optional benchmark owns its input stream. Normal play always uses the viewport.
    if (bTour && Params.Key != EKeys::Escape) return true;
#if !UE_BUILD_SHIPPING
    if(Guild)
    {
        if(Params.Event==IE_Pressed) Guild->Key(Params.Key);
        return true;
    }
#endif
    if(!bChangingMap && PlayerLook()==3 && !ClassesOpen() && !InDialogue() && !bPickingLight &&
       Atlas.Page==EAtlasPage::World && BellInput(Params.Key,Params.Event)) return true;
    if(AtlasInput(Params)) return true;
    if(ClassesOpen() && Params.Event!=IE_Released)
    {
        if(Params.Event==IE_Pressed || (Params.Event==IE_Repeat && (Params.Key==EKeys::Left || Params.Key==EKeys::Right)))
            ClassKey(Params.Key);
        return true;
    }
    if(Params.Key==EKeys::C && Params.Event==IE_Pressed) { OpenClasses(); return true; }
    if(Params.Key==EKeys::LeftMouseButton) CapturePointerInput(Params.Event);
    return Super::InputKey(Params);
}

void AMarketController::CapturePointerInput(EInputEvent Event)
{
    // Don't steer for an extra frame while waiting for Completed.
    if(Event==IE_Released && bSteering) ReleaseGround();
    if(Event!=IE_Pressed && Event!=IE_DoubleClick) return;
    // The camera can orbit between the press and Enhanced Input dispatch.
    // Preserve the original pick (including a miss) for this click only.
    PressHit.Reset();
    PressPixel.Reset();
    FVector2D Pixel;
    if(!Pointer(Pixel)) return;
    PressPixel=Pixel;
    if(!InDialogue() && !bGraphicsOpen && !bBag)
    {
        FHitResult Hit;
        GetHitResultAtScreenPosition(Pixel,ECC_Visibility,false,Hit);
        PressHit=Hit;
    }
}

void AMarketController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!IsLocalController()) return;
    UEnhancedInputComponent* Input = CastChecked<UEnhancedInputComponent>(InputComponent);
    Controls = NewObject<UInputMappingContext>(this);
    auto Map = [this](FKey Key, EInputActionValueType Type = EInputActionValueType::Boolean)
    {
        UInputAction* Action = NewObject<UInputAction>(Controls);
        Action->ValueType = Type;
        Controls->MapKey(Action, Key);
        return Action;
    };
    Input->BindAction(Map(EKeys::W), ETriggerEvent::Triggered, this, &AMarketController::OrbitKey, FVector2D(1,0));
    Input->BindAction(Map(EKeys::S), ETriggerEvent::Triggered, this, &AMarketController::OrbitKey, FVector2D(-1,0));
    Input->BindAction(Map(EKeys::D), ETriggerEvent::Triggered, this, &AMarketController::OrbitKey, FVector2D(0,1));
    Input->BindAction(Map(EKeys::A), ETriggerEvent::Triggered, this, &AMarketController::OrbitKey, FVector2D(0,-1));
    for(auto Key:{EKeys::I,EKeys::V})
        Input->BindAction(Map(Key),ETriggerEvent::Started,this,&AMarketController::ToggleBag);
    Input->BindAction(Map(EKeys::One),ETriggerEvent::Started,this,&AMarketController::QuickUse,ETradeItem::Life);
    Input->BindAction(Map(EKeys::Two),ETriggerEvent::Started,this,&AMarketController::QuickUse,ETradeItem::Mana);
    Input->BindAction(Map(EKeys::Three),ETriggerEvent::Started,this,&AMarketController::QuickUse,ETradeItem::Endurance);
    Input->BindAction(Map(EKeys::Q),ETriggerEvent::Started,this,&AMarketController::PrimarySkill);
    Input->BindAction(Map(EKeys::E),ETriggerEvent::Started,this,&AMarketController::ToggleSprint);
    Input->BindAction(Map(EKeys::Tab),ETriggerEvent::Started,this,&AMarketController::ToggleMap);
    Input->BindAction(Map(EKeys::L),ETriggerEvent::Started,this,&AMarketController::ToggleRoutes);
    auto* Select=Map(EKeys::LeftMouseButton);
    Input->BindAction(Select,ETriggerEvent::Started,this,&AMarketController::Click);
    Input->BindAction(Select,ETriggerEvent::Completed,this,&AMarketController::ReleaseGround);
    Input->BindAction(Select,ETriggerEvent::Canceled,this,&AMarketController::ReleaseGround);
    Input->BindAction(Map(EKeys::K),ETriggerEvent::Started,this,&AMarketController::ToggleSteps);
    Input->BindAction(Map(EKeys::M),ETriggerEvent::Started,this,&AMarketController::ToggleMusic);
    Input->BindAction(Map(EKeys::G),ETriggerEvent::Started,this,&AMarketController::ToggleGraphics);
    Input->BindAction(Map(EKeys::Escape), ETriggerEvent::Started, this, &AMarketController::Back);
    Input->BindAction(Map(EKeys::B), ETriggerEvent::Started, this, &AMarketController::ToggleFieldGuide);
#if !UE_BUILD_SHIPPING
    Input->BindAction(Map(EKeys::R), ETriggerEvent::Started, this, &AMarketController::PreviewRain);
    Input->BindAction(Map(EKeys::F), ETriggerEvent::Started, this, &AMarketController::PreviewSeason);
    Input->BindAction(Map(EKeys::N), ETriggerEvent::Started, this, &AMarketController::PreviewLighting);
#endif
    auto* OrbitButton = Map(EKeys::RightMouseButton);
    Input->BindAction(OrbitButton,ETriggerEvent::Started,this,&AMarketController::SetOrbit,true);
    Input->BindAction(OrbitButton,ETriggerEvent::Completed,this,&AMarketController::SetOrbit,false);
    Input->BindAction(OrbitButton,ETriggerEvent::Canceled,this,&AMarketController::SetOrbit,false);
    Input->BindAction(Map(EKeys::MouseX,EInputActionValueType::Axis1D),
        ETriggerEvent::Triggered,this,&AMarketController::Look,FVector2D(1,0));
    Input->BindAction(Map(EKeys::MouseY,EInputActionValueType::Axis1D),
        ETriggerEvent::Triggered,this,&AMarketController::Look,FVector2D(0,1));
    Input->BindAction(Map(EKeys::MouseWheelAxis, EInputActionValueType::Axis1D),
        ETriggerEvent::Triggered, this, &AMarketController::Wheel);
    if (auto* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
        Subsystem->AddMappingContext(Controls, 0);
}

void AMarketController::PreviewRain()
{
    GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar()->ToggleShower();
}

void AMarketController::PreviewSeason()
{
    GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar()->NextSeason();
}

void AMarketController::PreviewLighting()
{
    GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar()->NextLight();
}

void AMarketController::OrbitKey(FVector2D Axis) { CameraKeys += Axis; }
void AMarketController::Look(const FInputActionValue& Value, FVector2D Axis)
{
    OrbitDelta += Axis*Value.Get<float>();
}

void AMarketController::Wheel(const FInputActionValue& Value)
{
    if (auto* Player = Cast<ATraveler>(GetPawn())) Player->Zoom(Value.Get<float>());
}

void AMarketController::UseStarfall()
{
    if(!bInVale || bBook || bGraphicsOpen || bBag || bChangingMap || InDialogue()) return;
    if(auto* Player=Cast<ATraveler>(GetPawn()))
        GetGameInstance()->GetSubsystem<UWindbellHunt>()->CastStarfall(*Player);
}

void AMarketController::ToggleSteps()
{
    if(!bInVale) return;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    Hunt->Footsteps=!Hunt->Footsteps;
    GetGameInstance()->GetSubsystem<UPristonAudio>()->UI(TEXT("Tab"));
    Hunt->Notify(Hunt->Footsteps?TEXT("Footsteps on"):TEXT("Footsteps off"));
}

void AMarketController::ToggleMusic()
{
    for(TActorIterator<AMarketSquare> Town(GetWorld());Town;++Town)
    {
        Town->ToggleMusic();
        GetGameInstance()->GetSubsystem<UWindbellHunt>()->Muted=!Town->MusicEnabled();
    }
    GetGameInstance()->GetSubsystem<UPristonAudio>()->UI(TEXT("Tab"));
    MusicNoticeUntil=GetWorld()->GetTimeSeconds()+2.;
}

void AMarketController::ClearRoute()
{
    if(Requested.IsValid()) Requested->Routine.bHeld=false;
    Requested.Reset();
    Path.Reset();
    Waypoint=0;
    bApproaching=bFramePortal=false;
}

void AMarketController::Back()
{
    AtlasBack();
}

void AMarketController::ToggleFieldGuide()
{
    if(!bInVale || bGraphicsOpen || bBag) return;
    if(bBook) AtlasBack();
    else AtlasNavigate(EAtlasPage::Guide);
}

void AMarketController::ToggleGraphics()
{
    if(bGraphicsOpen) AtlasBack();
    else AtlasNavigate(EAtlasPage::Options);
}

void AMarketController::Cancel()
{
    bDodgeRoute=false;
    bBag=false;
    bForgePreview=false;
    bPickingLight=false;
    NoticeText.Reset();
    FollowSite=INDEX_NONE;
    bFaceSite=false;
    if(bInVale)
    {
        auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
        if(PlayerLook()==3) Hunt->BellCast.Cancel();
        const float Retained=Hunt->Counter;
        Hunt->ClearTarget();
        if(Hunt->Solo>=0) Hunt->Counter=Retained;
    }
    ReleaseGround();
    MarkerTime=-10;
    if(bTalking && Guide())
    {
        Guide()->StopReading();
        Guide()->Routine.bTalking=false;
        Guide()->Routine.Farewell=.64f;
    }
    if(IsValid(Speech)) Speech->Stop();
    Speech=nullptr;
    if(bTalking && Portrait && GetPawn())
    {
        CheckStreetView();
        HiddenActors.Remove(GetPawn());
        if(KeyLight) KeyLight->SetVisibility(false);
        if(RimLight) RimLight->SetVisibility(false);
        SetViewTargetWithBlend(GetPawn(),Atlas.Options.Still?0.f:.23f,VTBlend_Cubic);
    }
    ClearRoute();
    bTalking=false;
}

void AMarketController::Visit(int NextRoom)
{
    auto* Player=Cast<ATraveler>(GetPawn());
    TActorIterator<AMarketSquare> Town(GetWorld());
    if(!Player || !Town || (!NextRoom && !Room)) return;
    if(NextRoom && (Room || NextRoom!=MarketPlaces::Nearby(Player->GetActorLocation()))) return;
    const FVector Landing=NextRoom ? MarketPlaces::Entry(NextRoom) : MarketPlaces::Threshold(Room);
    Cancel();
    DragRemaining=OrbitSpeed=FVector2D::ZeroVector;
    Player->GetCharacterMovement()->StopMovementImmediately();
    Player->SetActorLocation(Landing+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
    Player->SetHallView(NextRoom!=0);
    GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Door,NextRoom?NextRoom:-Room);
    Room=NextRoom;
    Atlas.Trip=Room?MarketPlaces::Name(Room):TEXT("Sunwell");
    Atlas.RoomUntil=FPlatformTime::Seconds()+.65;
    Atlas.Reset();
    Sparks.Reset();
    Town->SetRoom(Room);
}

EMouseCursor::Type AMarketController::GetMouseCursor() const
{
    const auto* UI=Cast<AMarketHUD>(GetHUD());
    if(!UI || !UI->bShowHUD) return Super::GetMouseCursor();
    if(!bNativeCursor) return EMouseCursor::None;
    FVector2D Pixel;
    if(!Pointer(Pixel)) return EMouseCursor::Default;
    const FVector2D P=UI->LocalPixel(Pixel);
    const bool Hover=InDialogue() ? UI->OverReplay(P) || UI->OverClose(P.X,P.Y) ||
        UI->LessonAt(P)!=EWaylightAction::None || UI->TradeAt(P) : UI->OverControl(P);
    return Hover ? EMouseCursor::Hand : EMouseCursor::Default;
}

bool AMarketController::Pointer(FVector2D& Screen) const
{
    if(bTour || Atlas.Check)
    {
        if(!TestCursor.IsSet()) return false;
        Screen=TestCursor.GetValue();
        return true;
    }
    float X,Y;
    int32 Width,Height;
    GetViewportSize(Width,Height);
    // FSceneViewport already maps Slate points to physical viewport pixels.
    if(!GetMousePosition(X,Y) || X<0 || Y<0 || X>=Width || Y>=Height) return false;
    Screen=FVector2D(X,Y);
    return true;
}

void AMarketController::FlushPressedKeys()
{
    PressHit.Reset();
    PressPixel.Reset();
    ReleaseGround();
    DragRemaining=OrbitDelta=FVector2D::ZeroVector;
    bOrbit=Atlas.Dragging=Atlas.Shift=Atlas.Captured=false;
    OrbitSpeed=CameraKeys=FVector2D::ZeroVector;
    if(GetGameInstance()) if(auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>()) Hunt->Caster().StopInput();
    Super::FlushPressedKeys();
}

void AMarketController::CrossBoundary()
{
    if(!GetPawn() || Room || bChangingMap) return;
    const FVector Landing=bInVale?Windbell::Bell:Windbell::Cart;
    if(FVector::Dist2D(GetPawn()->GetActorLocation(),Landing)>500)
    {
        GoTo(Landing,false);
        return;
    }
    Cancel();
    bChangingMap=true;
    GetGameInstance()->GetSubsystem<UPristonAudio>()->TravelPending=true;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    Hunt->ResetSolo();
    for(auto& A:Hunt->Animals) A.CancelMotion();
    Hunt->BellCast.ResetEncounter();
    Hunt->Models.Reset();
    Hunt->Returning=bInVale;
    Atlas.Trip=bInVale?TEXT("Sunwell   ·   West cart"):TEXT("Windbell Vale   ·   East Bell");
    Atlas.Invalidate();
    Atlas.TravelAt=FPlatformTime::Seconds();
}

void AMarketController::ChooseSite(int Index)
{
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    if(!Hunt->Available(Index) || !GetPawn()) return;
    if(Hunt->Target==Index && Hunt->EnemyHP>0 && Windbell::Sites()[Index].Pack<0)
    {
        if(PlayerLook()==3) Hunt->BellCast.AutoFire=true;
        const double Reach=PlayerLook()==3?700.:Windbell::Sites()[Index].Range();
        bDodgeRoute=false;
        if(FVector::Dist2D(Hunt->Position(Index),GetPawn()->GetActorLocation())>Reach)
            FindRoute(Hunt->Position(Index));
        return;
    }
    if(Hunt->Target==Index && PlayerLook()!=3) return;
    if(PlayerLook()==3 && Hunt->Solo>=0 && Hunt->Solo!=Index)
    { Hunt->Notify(TEXT("Leave this den or press Esc first")); return; }
    Cancel();
    const FVector P=Hunt->Position(Index);
    const bool InReach=PlayerLook()==3 && !Windbell::Sites()[Index].Plant() &&
        !Windbell::Safe(GetPawn()->GetActorLocation()) && FVector::Dist2D(P,GetPawn()->GetActorLocation())<=700 &&
        Hunt->Sight(*CastChecked<ATraveler>(GetPawn()),P);
    if(InReach || FVector::Dist2D(P,GetPawn()->GetActorLocation())<FMath::Min(220.,Windbell::Sites()[Index].Range()) || FindRoute(P))
    {
        GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Route);
        Hunt->Target=Index;
        if(PlayerLook()==3 && !Windbell::Sites()[Index].Plant()) Hunt->BellCast.AutoFire=true;
        bFaceSite=true;
    }
    else { GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked); Hunt->Notify(TEXT("Move closer to the trail")); }
}

void AMarketController::PrimarySkill()
{
    if(ClassesOpen() || bBook || InDialogue() || bBag || bGraphicsOpen || !GetPawn()) return;
    if(bInVale) { if(PlayerLook()==3) SpellCommand(50); else UseStarfall(); return; }
    if(Room)
    {
        GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked);
        ShowLessonNotice(TEXT("Step outside to use Waylight."));
        return;
    }
    const auto* Bag=GetGameInstance()->GetSubsystem<UWaylightSession>();
    UseWaylight(Bag->Learned()?EWaylightAction::Choose:EWaylightAction::FindTeacher);
}

void AMarketController::ToggleSprint()
{
    if(!ClassesOpen() && !bBook && !InDialogue() && !bBag && !bGraphicsOpen) bSprint=!bSprint;
}

void AMarketController::ToggleMap()
{
    if(!ClassesOpen() && !bBook && !InDialogue() && !bBag && !bGraphicsOpen && !Room) { bWideMap=!bWideMap; GetGameInstance()->GetSubsystem<UPristonAudio>()->UI(TEXT("Map")); }
}

void AMarketController::ToggleRoutes()
{
    if(!ClassesOpen() && !bBook && !InDialogue() && !bBag && !bGraphicsOpen)
    {
        bRoutes=!bRoutes;
        AtlasCue(TEXT("Tab"));
        Atlas.Options.Routes=bRoutes;
        Atlas.Options.Save(bTour);
    }
}

void AMarketController::Click()
{
    FVector2D Screen;
    if(PressPixel.IsSet()) Screen=PressPixel.GetValue();
    else if(!Pointer(Screen)) return;
    PressPixel.Reset();
    const TOptional<FHitResult> Selection=MoveTemp(PressHit);
    PressHit.Reset();
    if(!GetPawn()) return;
    const auto* UI=Cast<AMarketHUD>(GetHUD());
    const FVector2D Cursor=UI ? UI->LocalPixel(Screen):Screen;
    if(ClassesOpen()) return;
    const int HitIndex=Atlas.Index(Cursor);
    if(HitIndex>=0)
    {
        const auto Entry=Atlas.Hits[HitIndex];
        if(Entry.Op!=EAtlasOp::Legacy || !Entry.Enabled) { AtlasActivate(Entry); return; }
    }
    if(bBook) return;
    if(bPickingLight && (!UI || UI->LessonAt(Cursor)==EWaylightAction::None)) return;
    if(UI && UI->ClassAt(Cursor)==EKeys::C) { OpenClasses(); return; }
    if(bGraphicsOpen)
    {
        const int32 Choice=UI ? UI->ProfileAt(Cursor) : INDEX_NONE;
        if(Choice==INDEX_NONE) { if(!Atlas.Panel.IsInside(Cursor)) AtlasBack(); }
        else
        {
            Graphics=Choice;
            PristonGraphics::Apply(Graphics);
            bGraphicsSaved=PristonGraphics::Save(Graphics,bTour);
        }
        return;
    }
    if(UI)
        if(const auto* Button=UI->TradeAt(Cursor))
        {
            Trade(Button->Action,Button->Item);
            return;
        }
    if(bBag) return;
    if(UI && UI->LessonAt(Cursor)!=EWaylightAction::None)
    {
        UseWaylight(UI->LessonAt(Cursor));
        return;
    }
    if (InDialogue())
    {
        if(UI && UI->OverClose(Cursor.X,Cursor.Y)) { GetGameInstance()->GetSubsystem<UPristonAudio>()->UI(TEXT("Close")); Cancel(); }
        else if(UI && UI->OverReplay(Cursor)) { AtlasCue(TEXT("Confirm")); ReadLine(); }
        return;
    }
    if(UI && UI->OverMap(Cursor)) { ToggleMap(); return; }
    if(UI && UI->OverClock(Cursor)) { ToggleRoutes(); return; }
    if(UI && UI->OverSprint(Cursor)) { ToggleSprint(); return; }
    if(UI && UI->OverGraphics(Cursor))
    {
        ToggleGraphics();
        return;
    }
    if(bChangingMap) return;
    if(UI && UI->OverBook(Cursor)) { ToggleFieldGuide(); return; }
    if(UI && UI->OverTravel(Cursor)) { CrossBoundary(); return; }
    if(bInVale)
    {
        if(!UI) return;
        if(UI->OverStarfall(Cursor)) { UseStarfall(); return; }
        if(UI->OverRibbon(Cursor)) return;
        const int Lap=UI->LapAt(Cursor);
        if(Lap!=INDEX_NONE)
        {
            if(Lap==Windbell::Laps().Num())
            {
                auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
                const int P=Hunt->NearestPack(GetPawn()->GetActorLocation());
                if(P==INDEX_NONE) Hunt->Notify(TEXT("The clearings are quiet"));
                else
                {
                    GoTo(Windbell::Clearings[P].Edge(),false);
                    const auto& Pack=Hunt->Packs[P];
                    for(int J=0;J<Pack.Size;++J)
                        if(Hunt->Available(Pack.First+J)) { FollowSite=Pack.First+J; break; }
                    bFaceSite=true;
                    Hunt->Notify(TEXT("Approaching the clearing    ·    Packs defend their den"));
                }
                return;
            }
            Cancel();
            auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
            double Best=1.e12;
            const auto& Sites=Windbell::Sites();
            int Entrance=INDEX_NONE;
            for(int Index=0;Index<Sites.Num();++Index)
            {
                if(Sites[Index].Field!=Lap) continue;
                if(Entrance==INDEX_NONE) Entrance=Index;
                if(!Hunt->Available(Index)) continue;
                const double Gap=FVector::DistSquared2D(GetPawn()->GetActorLocation(),Sites[Index].P);
                if(Gap<Best) { FollowSite=Index; Best=Gap; }
            }
            if(FollowSite!=INDEX_NONE)
            {
                bFaceSite=true;
                if(Best>FMath::Square(690.) && !FindRoute(Windbell::Sites()[FollowSite].P))
                {
                    Cancel();
                    Hunt->Notify(TEXT("Move closer to the trail"));
                }
            }
            else if(Entrance!=INDEX_NONE)
            {
                // Empty fields are still destinations for exploring and gathering.
                GoTo(Sites[Entrance].P,false);
                Hunt->Notify(FString::Printf(TEXT("%s    ·    No active hunts"),Windbell::Laps()[Lap].Name));
            }
            return;
        }
        const int Site=UI->SiteAt(Cursor);
        if(Site!=INDEX_NONE) { ChooseSite(Site); return; }
        if(Selection.IsSet() && Selection->bBlockingHit && Selection->ImpactNormal.Z>.65)
            GroundClick(Selection->ImpactPoint);
        return;
    }
    if(UI && UI->OverRibbon(Cursor)) return;
    if(UI && !Room && UI->OverMill(Cursor))
    {
        GoTo(MarketRoutes::Mill,false);
        return;
    }
    if(UI && !Room && UI->OverPortal(Cursor))
    {
        GoTo(MarketPortal::Landing(),false);
        bFramePortal=!Path.IsEmpty();
        return;
    }
    if(UI && UI->OverHall(Cursor))
    {
        if(Room) Visit(0);
        else if(const int Door=MarketPlaces::Nearby(GetPawn()->GetActorLocation())) Visit(Door);
        else GoTo(MarketPlaces::Threshold(MarketPlaces::Inn),false);
        return;
    }
    if (UI && UI->OverCollege(Cursor))
    {
        GoTo(CivicSquare::University.Landing(),false);
        return;
    }
    if (UI && UI->OverBank(Cursor))
    {
        GoTo(CivicSquare::Bank().Landing(),false);
        return;
    }
    if (UI && UI->OverRoute(Cursor))
    {
        GoTo(UI->RouteTarget(),false);
        return;
    }
    if(ATownGuide* Person=UI ? UI->PersonAt(Cursor) : nullptr)
    {
        Meet(Person);
        return;
    }
    FHitResult Hit;
    if(Selection.IsSet())
    {
        Hit=Selection.GetValue();
        if(!Hit.bBlockingHit) return;
    }
    else if(!GetHitResultAtScreenPosition(Screen,ECC_Visibility,false,Hit)) return;
    if(Room)
    {
        if(Hit.ImpactNormal.Z>.65) GroundClick(Hit.ImpactPoint);
        return;
    }
    if(MarketPortal::OnSeal(Hit.ImpactPoint))
    {
        GoTo(MarketPortal::Landing(),false);
        return;
    }
    if(Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(MarketPlaces::InnTag))
    {
        GoTo(MarketPlaces::Threshold(MarketPlaces::Inn),false);
        return;
    }
    if (Hit.GetComponent())
        for (const auto& Office:CivicSquare::Offices)
            if (Hit.GetComponent()->ComponentHasTag(Office.Id))
            {
                GoTo(Office.Landing(),false);
                return;
            }
    if (Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(CivicSquare::University.Id))
    {
        GoTo(CivicSquare::University.Landing(),false);
    }
    else if (Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(MarketRoutes::GateDoor))
    {
        const int Side=GetPawn()->GetActorLocation().X>MarketRoutes::GateX ? -1 : 1;
        GoTo(FVector(MarketRoutes::GateX+Side*758,0,0),false);
    }
    else if (ATownGuide* Person = Cast<ATownGuide>(Hit.GetActor()))
    {
        Meet(Person);
    }
    else if (Hit.ImpactNormal.Z > .65)
    {
        GroundClick(Hit.ImpactPoint);
    }
}

void AMarketController::Meet(ATownGuide* Person)
{
    if(!IsValid(Person) || !GetPawn() || Room || bInVale) return;
    Cancel();
    LocalGuide=Person;
    APawn* Player=GetPawn();
    if(Person->CanTalkTo(Player)) { Speak(); return; }
    if(!ResidentRoute(Person,Path))
    {
        GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked);
        ShowLessonNotice(TEXT("No clear approach. Try another street."));
        return;
    }
    Requested=Person;
    ApproachStall=0; ApproachProgress=Player->GetActorLocation();
    Waypoint=1;
    bApproaching=true;
    GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Route);
    Person->Routine.bHeld=true;
}

bool AMarketController::ResidentRoute(ATownGuide* Person,TArray<FVector>& Points) const
{
    APawn* Player=GetPawn();
    if(!IsValid(Person) || !Player || Room || bInVale) return false;
    if(Person->CanTalkTo(Player)) return true;
    // Reserve a reachable spot on the street, not the capsule centre or the
    // far side of a wall. Hold only after accepting a complete player path.
    const FVector Feet=Person->GetNavAgentLocation();
    const FVector Side=(Player->GetActorLocation()-Feet).GetSafeNormal2D();
    for(double Angle:{0.,45.,-45.,90.,-90.,135.,-135.,180.})
    {
        const FVector Goal=Feet+Side.RotateAngleAxis(Angle,FVector::UpVector)*124.;
        TArray<FVector> Candidate;
        if(!PlanRoute(Goal,Candidate) || !Person->ClearApproach(Candidate.Last(),Player) ||
           FVector::Dist2D(Candidate.Last(),Feet)<83) continue;
        Points=MoveTemp(Candidate);
        return true;
    }
    return false;
}

void AMarketController::GoTo(FVector Target, bool bMeet)
{
    Cancel();
    APawn* Player = GetPawn();
    if (!Player) return;
    if (bMeet && Guide() && Guide()->CanTalkTo(Player))
    {
        Speak();
        return;
    }
    if(FindRoute(Target)) { bApproaching=bMeet; GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Route); }
    else GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked);
}

bool AMarketController::FindRoute(const FVector& Target)
{
    if(!PlanRoute(Target,Path)) return false;
    Waypoint=1;
    return true;
}

bool AMarketController::PlanRoute(const FVector& Target,TArray<FVector>& Points) const
{
    PRISTON_PERF_SCOPE(PlanRoute);
    APawn* Player=GetPawn();
    if(!Player) return false;
    auto* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    FNavLocation Destination;
    if (!Nav || !Nav->ProjectPointToNavigation(Target,Destination,FVector(95,95,200))) return false;
    const FVector Start = Player->GetNavAgentLocation();
    UNavigationPath* Result = Nav->FindPathToLocationSynchronously(GetWorld(),Start,Destination.Location,Player);
    if (!Result || !Result->IsValid() || Result->IsPartial() || Result->PathPoints.Num()<2) return false;
    Points = Result->PathPoints;
    return true;
}

void AMarketController::GroundClick(const FVector& Target)
{
    bool Retain=false;
    if(bInVale && GetPawn())
    {
        auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
        const int I=Hunt->Target;
        if(Hunt->Available(I) && Hunt->EnemyHP>0 && Windbell::Sites()[I].Pack<0 &&
            !Windbell::Safe(Target) && FVector::Dist2D(Target,GetPawn()->GetActorLocation())<=335. &&
            FVector::Dist2D(Target,Hunt->Position(I))<=Windbell::Sites()[I].Range()+335.)
        {
            TArray<FVector> Route;
            if(PlanRoute(Target,Route))
            {
                if(PlayerLook()==3) Hunt->BellCast.Cancel();
                bFaceSite=false;
                FollowSite=INDEX_NONE;
                ClearRoute();
                Path=MoveTemp(Route); Waypoint=1; bDodgeRoute=Retain=true;
            }
        }
    }
    if(!Retain) GoTo(Target,false);
    bGroundDown=true;
    GroundPressedAt=GetWorld()->GetTimeSeconds();
    LostGround=RepathIn=0;
    if(Path.Num())
    {
        MarkerPoint=Path.Last();
        MarkerTime=GetWorld()->GetTimeSeconds();
    }
}

void AMarketController::ReleaseGround()
{
    // Let CharacterMovement brake over the last few centimetres.
    if(bSteering) ClearRoute();
    bSteering=bGroundDown=false;
}

void AMarketController::FollowPointer(float Dt)
{
    if(!bGroundDown || bTalking) return;
    if(!IsInputKeyDown(EKeys::LeftMouseButton)) { ReleaseGround(); return; }
    // The frame that precedes a click can be long, especially during
    // loading or a screenshot. Only count time since the press.
    if(GetWorld()->GetTimeSeconds()-GroundPressedAt<.22) return;
    bSteering=true;
    // A held press steers only. Never dispatch another click, start a
    // conversation, or enter a building as the cursor travels over it.
    FVector2D Screen;
    const auto* UI=Cast<AMarketHUD>(GetHUD());
    if(!Pointer(Screen) || (UI && UI->OverControl(UI->LocalPixel(Screen))))
    {
        ClearRoute();
        RepathIn=0;
        return;
    }
    RepathIn=FMath::Max(0.f,RepathIn-Dt);
    FHitResult Hit;
    if(!GetHitResultAtScreenPosition(Screen,ECC_Visibility,false,Hit) ||
        Hit.ImpactNormal.Z<.65 || Cast<ATownGuide>(Hit.GetActor()))
    {
        // One frame on a lamp or stair riser shouldn't break a stride.
        LostGround+=Dt;
        if(LostGround>.06f) ClearRoute();
        return;
    }
    LostGround=0;
    const FVector Start=GetPawn()->GetNavAgentLocation();
    if(FVector::DistSquared2D(Hit.ImpactPoint,Start)<FMath::Square(40.))
    {
        ClearRoute();
        return;
    }

    // Update a clear line across walkable ground every frame. Reserve full
    // path searches for actual obstructions, including the canal and fountain.
    auto* Nav=FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
    FNavLocation End;
    FVector Block;
    if(Nav && Nav->ProjectPointToNavigation(Hit.ImpactPoint,End,FVector(48,48,110)) &&
        !UNavigationSystemV1::NavigationRaycast(this,Start,End.Location,Block,{},this))
    {
        Path.Reset(2);
        Path.Add(Start);
        Path.Add(End.Location);
        Waypoint=1;
        RepathIn=0;
        return;
    }
    if(RepathIn>0 || (!Path.IsEmpty() && FVector::DistSquared2D(Hit.ImpactPoint,Path.Last())<FMath::Square(12.))) return;
    RepathIn=.05f;
    if(!FindRoute(Hit.ImpactPoint)) ClearRoute();
}

void AMarketController::UpdateTravel(float Dt)
{
    auto* Player = Cast<ATraveler>(GetPawn());
    if (!Player) return;
    bool Run=!(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift));
#if !UE_BUILD_SHIPPING
    if(bTourWalk) Run=false;
#endif
    Player->SetRunning(Run);
    Player->GetCharacterMovement()->MaxWalkSpeed*=GetGameInstance()->GetSubsystem<UWaylightSession>()->UpdatePace(
        Dt,Run && Sprinting(),Player->GetVelocity().SizeSquared2D()>25);
    if(bSprint && !GetGameInstance()->GetSubsystem<UWaylightSession>()->Stamina()) bSprint=false;
    if(bBag) return;
    if(bTalking && (!Guide() || !Guide()->CanTalkTo(Player))) Cancel();
    if(bTalking) return;
    // Camera input is independent of navigation, including approaches to an NPC.
    const FVector2D TargetSpeed(CameraKeys.Y*95.,-CameraKeys.X*41.);
    OrbitSpeed += (TargetSpeed-OrbitSpeed)*(1.-FMath::Exp(-16.*Dt));
    if (OrbitSpeed.SizeSquared() < .01) OrbitSpeed = FVector2D::ZeroVector;
    // Consume the complete drag, including the tail after button-up.
    if(bOrbit) DragRemaining+=OrbitDelta*FVector2D(.32,.20);
    const FVector2D Drag=DragRemaining*(1.-FMath::Exp(-42.*Dt));
    DragRemaining-=Drag;
    const FVector2D Turn=OrbitSpeed*Dt+Drag;
    if (!Turn.IsNearlyZero()) Player->Orbit(Turn.X,Turn.Y);
    FollowPointer(Dt);
    if(PlayerLook()==3) UpdateCleric(Dt);
    if(bInVale)
    {
        auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
        if(!Turn.IsNearlyZero() || bOrbit) bFaceSite=false;
        const int Focus=FollowSite!=INDEX_NONE?FollowSite:Hunt->Target;
        if(Hunt->Available(Focus))
        {
            const FVector Gap=Hunt->Position(Focus)-Player->GetActorLocation();
            if(bFaceSite && Gap.Size2D()<3900)
            {
                // Frame the monster beside the Mage as they close. Manual orbit still takes over.
                const bool FrameHunt=Focus==Hunt->Target && !Windbell::Sites()[Focus].Plant() && Hunt->Alert==INDEX_NONE;
                const double Offset=FrameHunt?72.*(1.-FMath::SmoothStep(425.,870.,Gap.Size2D())):0.;
                const double Yaw=FRotator::NormalizeAxis(Gap.Rotation().Yaw+Offset-Player->Heading());
                Player->Orbit(FMath::Clamp(Yaw*(1.-FMath::Exp(-7.*Dt)),-170.*Dt,170.*Dt),0);
                if(FMath::Abs(Yaw)<1. && Path.IsEmpty()) bFaceSite=false;
            }
            if(Focus==FollowSite && Gap.Size2D()<690) ClearRoute();
        }
        if(Path.IsEmpty()) bDodgeRoute=false;
        if(bDodgeRoute && bSteering && !Path.IsEmpty() && FVector::Dist2D(Path.Last(),Player->GetActorLocation())>335.)
        { Hunt->ClearTarget(); bDodgeRoute=false; }
        if(!bDodgeRoute && Hunt->Available(Hunt->Target))
        {
            const FVector Spot=Hunt->Position(Hunt->Target);
            const bool Ranged=PlayerLook()==3 && !Windbell::Sites()[Hunt->Target].Plant();
            if(FVector::Dist2D(Spot,Player->GetActorLocation())<=(Ranged?700.:Windbell::Sites()[Hunt->Target].Range())
                && (!Ranged || (!Windbell::Safe(Player->GetActorLocation()) && Hunt->Sight(*Player,Spot) && Hunt->BellCast.AutoFire && !Hunt->BellCast.BusyNow())))
            {
                ClearRoute();
                const auto Face=(Spot-Player->GetActorLocation()).GetSafeNormal2D().Rotation();
                Player->SetActorRotation(FMath::RInterpConstantTo(Player->GetActorRotation(),Face,Dt,810.f));
            }
        }
        if(Hunt->TickHunt(Dt,*Player,!Path.IsEmpty() || bGroundDown,bGraphicsOpen || bBook || bBag))
            Cancel();
        Hunt->DrawMagic(*Player);
    }
    // Ease over the compass on a HUD trip until the first manual orbit.
    if(!Turn.IsNearlyZero() || bOrbit) bFramePortal=false;
    if(bFramePortal && FVector::Dist2D(Player->GetActorLocation(),MarketPortal::Landing())<2200)
    {
        const double Yaw=FRotator::NormalizeAxis(MarketPortal::Yaw-Player->Heading());
        const double Tilt=-57.-Player->Tilt();
        const double Ease=1.-FMath::Exp(-3.2*Dt);
        Player->Orbit(FMath::Clamp(Yaw*Ease,-105.*Dt,105.*Dt),Tilt*Ease);
    }

    if(bApproaching && (!Requested.IsValid() || Requested.Get()!=Guide())) { ClearRoute(); return; }
    if(bApproaching)
    {
        if(FVector::Dist2D(Player->GetActorLocation(),ApproachProgress)>20)
        {
            ApproachStall=0;
            ApproachProgress=Player->GetActorLocation();
        }
        if((ApproachStall+=Dt)>3.5f) { ClearRoute(); return; }
    }
    if (bApproaching && Guide() && Guide()->CanTalkTo(Player))
    {
        Cancel();
        Speak();
        return;
    }

    while (Path.IsValidIndex(Waypoint))
    {
        const FVector Gap = Path[Waypoint]-Player->GetActorLocation();
        if (Gap.Size2D()>20)
        {
            Player->AddMovementInput(Gap.GetSafeNormal2D());
            return;
        }
        ++Waypoint;
    }
    if (Path.Num()) ClearRoute();
}

void AMarketController::PlayerTick(float Dt)
{
    Super::PlayerTick(Dt);
#if !UE_BUILD_SHIPPING
    if(Guild) { Guild->Tick(*this,Dt); return; }
#endif
    if (!IsLocalController()) return;
#if UE_BUILD_DEVELOPMENT
    if(bChangingMap) PristonPerf::Observe(*this,Stage,RoomPhase,int(Atlas.Page),true);
#endif
    if(bChangingMap)
    {
        if(Atlas.Loading)
        {
            if(FPlatformTime::Seconds()-Atlas.TravelAt>5)
            {
                bChangingMap=Atlas.Loading=false;
                GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked);
                ShowLessonNotice(TEXT("Travel failed. Try again at the crossing."));
            }
        }
        else if(Atlas.TravelAt<0 || FPlatformTime::Seconds()-Atlas.TravelAt>.25)
        {
            Atlas.Loading=true;
            Atlas.TravelAt=FPlatformTime::Seconds();
            UGameplayStatics::OpenLevel(this,bInVale?FName(TEXT("/Game/Maps/MarketSquare")):FName(TEXT("/Game/Maps/WindbellVale")));
        }
        return;
    }
    if(bArriving)
    {
        auto* Traveller=Cast<ATraveler>(GetPawn());
        if(!Traveller) return;
        bArriving=false;
        auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
        if(bInVale) Traveller->Orbit(180-Traveller->Heading(),0);
        else if(Hunt->Returning)
        {
            Traveller->SetActorLocation(Windbell::Cart+FVector(300,0,100),false,nullptr,ETeleportType::TeleportPhysics);
            Traveller->SetActorRotation(FRotator::ZeroRotator);
            Hunt->Returning=false;
        }
    }
    if (bTour)
    {
#if !UE_BUILD_SHIPPING
        #if UE_BUILD_DEVELOPMENT
        if(FParse::Param(FCommandLine::Get(),TEXT("ClericTour"))) ClericTour(Dt);
        else
#endif
        if(FParse::Param(FCommandLine::Get(),TEXT("ClassWalk"))) AdvanceClassTour(Dt);
        else
#endif
        if(bInVale || FParse::Param(FCommandLine::Get(),TEXT("ValeWalk"))) AdvanceValeTour(Dt);
        else AdvanceTour(Dt);
    }
#if UE_BUILD_DEVELOPMENT
    const int TestPhase=LightingStage!=INDEX_NONE?100+LightingStage:SeasonStage!=INDEX_NONE?200+SeasonStage:RoomPhase;
    PristonPerf::Observe(*this,Stage,TestPhase,int(Atlas.Page),bChangingMap);
#endif
    if(Atlas.OwnPause || bChangingMap) return;
    if(ClassesOpen()) FrameClass();
    else
    {
        UpdateTravel(Dt);
        UpdateWaylight(Dt);
    }
#if !UE_BUILD_SHIPPING
    if(bTour && FParse::Param(FCommandLine::Get(),TEXT("PlayerBench"))) SamplePlayers();
    if(bTour && PlayerStudy) RecordPlayerFrame(Dt);
#endif
    CameraKeys = FVector2D::ZeroVector;
    OrbitDelta = FVector2D::ZeroVector;
}

bool AMarketController::ReadingAloud() const
{
    return IsValid(Speech) && Speech->IsPlaying();
}

void AMarketController::ReadLine()
{
    if(!InDialogue()) return;
    if(IsValid(Speech)) Speech->Stop();
    Speech=nullptr;
    const auto& Who=SunwellCast::At(Guide()->ResidentIndex);
    Guide()->StopReading();
#if !UE_BUILD_SHIPPING
    if(FParse::Param(FCommandLine::Get(),TEXT("SilentResidents"))) return;
#endif
    if(auto* Sound=SunwellCast::Voice(Who,ReadingKey))
    {
        auto& Audio=*GetGameInstance()->GetSubsystem<UPristonAudio>();
        struct FTrim { const TCHAR* Id; float Gain; };
        static const FTrim Trims[]={
#include "VoiceTrim.inl"
        };
        const FString Take=FString(Who.Id)+TEXT("_")+ReadingKey;
        float Base=.34f;
        for(const auto& Trim:Trims) if(Take==Trim.Id) { Base=Trim.Gain; break; }
        if(Audio.VoiceLevel()<=0) { Guide()->StartReading(ReadingKey,Sound->Duration); return; }
        Speech=UGameplayStatics::SpawnSound2D(this,Sound,Base*Audio.VoiceLevel());
        Audio.BindSpeech(Speech,Base);
#if !UE_BUILD_SHIPPING
        if(FParse::Param(FCommandLine::Get(),TEXT("AudioTrace")))
            UE_LOG(LogTemp,Display,TEXT("MIX_LINE id=%s base=%.4f duration=%.3f playing=%d"),*Take,Base,Sound->Duration,IsValid(Speech));
#endif
        if(IsValid(Speech)) Guide()->StartReading(ReadingKey,Sound->Duration);
    }
}

void AMarketController::Speak()
{
    auto* Player=Cast<ATraveler>(GetPawn());
    auto* Person=Guide();
    if(!Person || !Person->CanTalkTo(Player)) return;
    Player->GetCharacterMovement()->StopMovementImmediately();
    OrbitSpeed=FVector2D::ZeroVector;
    bTalking=true;
    auto* Climate=GetGameInstance()->GetSubsystem<UPristonClimate>();
    bNightLine=Climate->GetCalendar()->SolarAltitude()<.04f;
    const auto& Who=SunwellCast::At(Person->ResidentIndex);
    Person->Routine.bTalking=true;
    Person->Routine.Farewell=0;
    auto& Day=*GetGameInstance()->GetSubsystem<UResidentDay>();
    const auto* Bag=GetGameInstance()->GetSubsystem<UWaylightSession>();
    using Job=SunwellCast::ERole;
    const bool Again=Day.Met.Contains(Who.Role);
    bool Context=false;
    switch(Who.Role)
    {
        case Job::Mira: case Job::Aldren: Context=Again; break;
        case Job::Rowan: Context=Day.AtInn() || Person->HoldingBasket(); break;
        case Job::Elsbet: Context=Day.Pie(); break;
        case Job::Oswin: Context=Again && Day.Met.Contains(Job::Mira); break;
        case Job::Matthias: Context=Again && Day.Met.Contains(Job::Tobin); break;
        case Job::Tobin: Context=Person->Routine.Chime>0 || (Again && Day.Met.Contains(Job::Matthias)); break;
        case Job::Anselm: Context=Bag->Learned(); break;
        case Job::Silvan: Context=Again && Bag->Bottles()>0; break;
        case Job::Reto: Context=Bag->Equipped(ETradeItem::Belt); break;
        case Job::Lukas: Context=Bag->Quantity(ETradeItem::SunClasp)>0; break;
        case Job::Ulrich: Context=Again && Day.bStorm; break;
    }
    Day.Met.Add(Who.Role);
    ReadingKey=Context?(Who.Role==Job::Rowan && Day.AtInn()?TEXT("Delivered"):TEXT("Context")):
        (bNightLine?TEXT("Night"):TEXT("Day"));
    DialogueText=Context?SunwellCast::Context(Who.Role,Day.AtInn()):(bNightLine?Who.Night:Who.Day);
    const FVector Facing=(Player->GetActorLocation()-Person->GetActorLocation()).GetSafeNormal2D();
    Player->SetActorRotation((-Facing).Rotation());
    // Leave the spring arm and zoom intact. Try both sides of the
    // speaker, falling back to the street view in tight corners.
    const bool Detailed=Person->HasOutfit();
    const FVector Focus=Person->FacePoint();
    FCollisionQueryParams Params;
    Params.AddIgnoredActor(Player);
    Params.AddIgnoredActor(Person);
    for(double Angle : {18.,-18.,0.})
    {
        const FVector Eye=Focus+Facing.RotateAngleAxis(Angle,FVector::UpVector)*(Detailed?263.:520.)
            +FVector(0,0,Detailed?22:128);
        if(GetWorld()->SweepTestByChannel(Focus,Eye,FQuat::Identity,ECC_Camera,
            FCollisionShape::MakeSphere(16),Params)) continue;
        if(!Portrait) Portrait=GetWorld()->SpawnActor<ACameraActor>();
        if(!Portrait) break;
        Portrait->GetCameraComponent()->SetConstraintAspectRatio(false);
        Portrait->GetCameraComponent()->SetFieldOfView(Detailed?46:56);
        Portrait->SetActorLocationAndRotation(Eye,(Focus-Eye).Rotation());
        HiddenActors.AddUnique(Player);
        {
            // Simulate soft light reflected from the paving and lanterns.
            // Channel 1 confines it to the cast, including under broad hats.
            auto Bounce=[&](TObjectPtr<UPointLightComponent>& Lamp,double Side,double Height,
                            float Lux,FColor Tint)
            {
                if(!Lamp)
                {
                    Lamp=NewObject<UPointLightComponent>(Portrait,NAME_None,RF_Transient);
                    Lamp->SetMobility(EComponentMobility::Movable);
                    Lamp->SetUseInverseSquaredFalloff(false);
                    Lamp->SetLightFalloffExponent(2);
                    Lamp->SetCastShadows(false);
                    Lamp->SetLightingChannels(false,true,false);
                    Lamp->SetSpecularScale(.27f);
                    Lamp->SetAttenuationRadius(355);
                    Lamp->RegisterComponent();
                }
                Lamp->SetWorldLocation(Focus+Facing.RotateAngleAxis(Side,FVector::UpVector)*141+
                                       FVector(0,0,Height));
                Lamp->SetIntensity(Lux);
                Lamp->SetLightColor(FLinearColor::FromSRGBColor(Tint));
                Lamp->SetVisibility(true);
            };
            const float Fabric=Person->Vendor?1.f:Detailed?.87f:.47f;
            Bounce(KeyLight,-11,50,Fabric*(bNightLine?68700:71900),
                   bNightLine?FColor(255,191,137):FColor(255,234,206));
            Bounce(RimLight,95,59,Fabric*(bNightLine?38500:42800),
                   bNightLine?FColor(127,172,255):FColor(203,226,255));
        }
        // At covered counters the street camera can start behind a valance.
        // Test the blend path as well as the final line of sight, allowing
        // for cloth and stock that extend beyond the stall's solid core.
        bool Blocked=false;
        const bool CoveredStall=Who.Service==SunwellCast::EService::Potions ||
            Who.Service==SunwellCast::EService::Outfitter;
        if(!bInVale && CoveredStall && PlayerCameraManager)
        {
            const FVector Street=PlayerCameraManager->GetCameraLocation();
            const auto Margin=FCollisionShape::MakeSphere(54.f);
            Blocked=GetWorld()->SweepTestByChannel(Street,Eye,FQuat::Identity,ECC_Camera,Margin,Params)
                || GetWorld()->SweepTestByChannel(Street,Focus,FQuat::Identity,ECC_Camera,Margin,Params);
        }
        if(Blocked || Atlas.Options.Still) SetViewTarget(Portrait);
        else SetViewTargetWithBlend(Portrait,.31f,VTBlend_Cubic);
        break;
    }
    ReadLine();
}
