#include "MarketPlay.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "MarketRoutes.h"
#include "MarketPlaces.h"
#include "Kismet/KismetSystemLibrary.h"
#include "MarketSquare.h"
#include "Windbell.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "TownFigure.h"
#include "EngineUtils.h"
#include "Containers/Ticker.h"
#include "UnrealClient.h"

void AMarketController::AtlasStart()
{
    auto& Session=*GetGameInstance()->GetSubsystem<UWaylightSession>();
    auto& U=Atlas;
    for(TActorIterator<ATownGuide> It(GetWorld());It;++It) U.People.Add(*It);
    if(!bTour) U.Options.Load(false);
    else U.Options.Routes=true; // existing route walks start expanded and exercise L
#if !UE_BUILD_SHIPPING
    U.Check=!bTour && FParse::Param(FCommandLine::Get(),TEXT("AtlasCheck"));
    int Test;
    if(FParse::Value(FCommandLine::Get(),TEXT("AtlasText="),Test))
        U.Options.Text=U.Options.Captions=FMath::Clamp(Test,100,200);
#endif
    bRoutes=U.Options.Routes;
    if(!bTour && !Session.Entered && GetWorld()->WorldType==EWorldType::Game && !FParse::Param(FCommandLine::Get(),TEXT("QuickPlay")))
        U.Page=EAtlasPage::Title;
    else Session.Entered=true;
    if(U.Page==EAtlasPage::Title)
    {
        // The spring arm has not had its first simulation tick yet.
        const FVector Eye(-1640,145,715),Aim(90,-492,475);
        U.Welcome=GetWorld()->SpawnActor<ACameraActor>(Eye,(Aim-Eye).Rotation());
        if(auto* Camera=U.Welcome.Get())
        {
            bAutoManageActiveCameraTarget=false;
            Camera->GetCameraComponent()->bConstrainAspectRatio=false;
            Camera->GetCameraComponent()->FieldOfView=78;
            SetViewTarget(Camera);
            if(PlayerCameraManager) PlayerCameraManager->UpdateCamera(0.f);
        }
        AtlasCue(TEXT("Title"));
    }
    if(bInVale || GetGameInstance()->GetSubsystem<UWindbellHunt>()->Returning)
    {
        U.Trip=bInVale?TEXT("Windbell Vale   ·   East Bell"):TEXT("Sunwell   ·   West cart");
        U.RoomUntil=FPlatformTime::Seconds()+1.3;
    }
    AtlasSync();
}

void AMarketController::AtlasSync()
{
    auto& U=Atlas;
    using Page=EAtlasPage;
    bGraphicsOpen=U.Page==Page::Options;
    bBag=U.Page==Page::Bag;
    bBook=U.Page==Page::Guide;
    const bool Pause=!bTour && U.Page!=Page::World;
    if(Pause!=U.OwnPause && SetPause(Pause)) U.OwnPause=Pause;
    U.Invalidate();
    ReleaseGround();
    PressPixel.Reset(); PressHit.Reset();
    DragRemaining=OrbitDelta=CameraKeys=OrbitSpeed=FVector2D::ZeroVector;
    bOrbit=false;
}

void AMarketController::AtlasNavigate(EAtlasPage Page)
{
    if(Atlas.Page==Page || bChangingMap) return;
    if(PlayerLook()==3) GetGameInstance()->GetSubsystem<UWindbellHunt>()->Caster().StopInput();
    auto& U=Atlas;
    U.ReturnFocus.Add(FMath::Max(0,U.Focus));
    U.History.Add(U.Page);
    U.Page=Page;
    U.Section=0;
    U.Reset();
    AtlasCue(Page==EAtlasPage::Chart?TEXT("Map"):Page==EAtlasPage::Bag?TEXT("Bag"):Page==EAtlasPage::Pause?TEXT("Pause"):TEXT("Open"));
    if(Page==EAtlasPage::Chart) AtlasPlaces();
    if(Page==EAtlasPage::Bag) U.Tab=UWaylightSession::Gear(ChosenItem)?1:0;
    AtlasSync();
}

void AMarketController::AtlasBack()
{
    using Page=EAtlasPage;
    auto& U=Atlas;
    if(U.Page==Page::Title) return;
    if(U.Page!=Page::World)
    {
        const bool Revert=U.Page==Page::Display && U.RevertTime>0;
        U.RevertTime=0;
        if(U.Page==Page::Chart) { U.Places.Reset(); U.Preview.Reset(); }
        AtlasCue(U.Page==Page::Pause?TEXT("Resume"):U.Page==Page::Bag?TEXT("Close"):TEXT("Back"));
        U.Page=U.History.IsEmpty()?Page::World:U.History.Pop();
        U.Reset();
        U.LastFocus=U.ReturnFocus.IsEmpty()?0:U.ReturnFocus.Pop();
        AtlasSync();
        if(Revert)
        {
            if(auto* Settings=GEngine->GetGameUserSettings())
            {
                Settings->SetScreenResolution(U.PreviousSize);
                Settings->SetFullscreenMode(EWindowMode::Type(U.PreviousMode));
                Settings->ApplyResolutionSettings(false);
            }
        }
        return;
    }
    if(ClassesOpen()) ClassKey(EKeys::Escape);
    else if(bForgePreview) Trade(ETradeAction::CancelForge,ETradeItem::Count);
    else if(bPickingLight) { bPickingLight=false; AtlasCue(TEXT("Back")); }
    else
    {
        const auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
        if(InDialogue() || Path.Num() || bSteering || bApproaching || (bInVale && (Hunt->Target>=0 || Hunt->Alert>=0 || FollowSite>=0)))
        {
            const bool Chase=bInVale && Hunt->Alert>=0;
            AtlasCue(InDialogue()?TEXT("Close"):TEXT("Back"));
            Cancel();
            if(Chase) GetGameInstance()->GetSubsystem<UWindbellHunt>()->Notify(TEXT("Run out of the clearing to escape"));
        }
        else AtlasNavigate(Page::Pause);
    }
    U.Reset();
}

void AMarketController::AtlasActivate(FAtlasHit Hit)
{
    if(!Hit.Enabled) { AtlasCue(TEXT("Reject")); return; }
    using O=EAtlasOp;
    using Page=EAtlasPage;
    auto& U=Atlas;
    const int N=Hit.Value;
    switch(Hit.Op)
    {
    case O::Spell: SpellCommand(N); break;
    case O::Legacy:
        if(auto* UI=Cast<AMarketHUD>(GetHUD()))
        {
            PressPixel=Hit.Box.GetCenter()-UI->LocalPixel(FVector2D::ZeroVector);
            PressHit.Reset();
            Click();
        }
        break;
    case O::Play:
        AtlasCue(U.Page==Page::Pause?TEXT("Resume"):TEXT("Confirm"));
        if(U.Welcome.IsValid())
        {
            bAutoManageActiveCameraTarget=true;
            SetViewTarget(GetPawn());
            U.Welcome->Destroy();
            U.Welcome.Reset();
        }
        GetGameInstance()->GetSubsystem<UWaylightSession>()->Entered=true;
        U.History.Reset(); U.ReturnFocus.Reset(); U.Page=Page::World;
        AtlasSync();
        break;
    case O::Back: AtlasBack(); break;
    case O::Pause: AtlasNavigate(Page::Pause); break;
    case O::Help: AtlasNavigate(Page::Help); break;
    case O::Quit: AtlasNavigate(Page::Quit); break;
    case O::Options: AtlasNavigate(Page::Options); break;
    case O::Exit:
        if(!U.Exiting && U.Page==Page::Quit)
        {
            U.Exiting=true;
            UKismetSystemLibrary::QuitGame(this,this,EQuitPreference::Quit,false);
        }
        break;
    case O::Section: U.Section=N; AtlasCue(TEXT("Tab")); break;
    case O::Option: AtlasOptions(N); break;
    case O::Reset: AtlasOptions(-1); break;
    case O::Display:
    {
        auto* Settings=GEngine->GetGameUserSettings();
        auto* Client=GetWorld()->GetGameViewport();
        if(!Settings || !Client || !Client->Viewport || U.Page!=Page::Options) break;
        // Command-line windowing and manual resizing can differ from the
        // last confirmed settings. Restore the actual viewport on cancellation.
        U.PreviousMode=int(Client->Viewport->GetWindowMode());
        U.PreviousSize=Client->Viewport->GetSizeXY();
        const bool ToFullScreen=U.PreviousMode==int(EWindowMode::Windowed);
        Settings->SetScreenResolution(ToFullScreen?U.PreviousSize:FIntPoint(1280,720));
        Settings->SetFullscreenMode(ToFullScreen?EWindowMode::WindowedFullscreen:EWindowMode::Windowed);
        AtlasNavigate(Page::Display);
        U.RevertTime=FPlatformTime::Seconds()+12.;
        // Ticks while gameplay is paused, outside PostRender. A resize can
        // synchronously rebuild the viewport and invalidate the current Canvas.
        FTSTicker::GetCoreTicker().AddTicker(TEXT("PristonDisplayRevert"),0.f,
            [Weak=TWeakObjectPtr<AMarketController>(this),Deadline=U.RevertTime](float)
            {
                AMarketController* TargetController=Weak.Get();
                if(!TargetController || TargetController->Atlas.RevertTime!=Deadline || TargetController->Atlas.Page!=EAtlasPage::Display) return false;
                if(FPlatformTime::Seconds()<Deadline) return true;
                TargetController->AtlasBack();
                return false;
            });
        Settings->ApplyResolutionSettings(false);
        break;
    }
    case O::Keep:
        if(U.Page==Page::Display)
        {
            auto* Settings=GEngine->GetGameUserSettings();
            Settings->ConfirmVideoMode();
            Settings->SaveSettings();
            U.RevertTime=0;
            AtlasBack();
        }
        break;
    case O::Bag: AtlasNavigate(Page::Bag); if(N==3) U.Tab=3; break;
    case O::Guide: AtlasNavigate(Page::Guide); break;
    case O::Classes: if(U.Page==Page::Pause) AtlasBack(); OpenClasses(); break;
    case O::Chart: AtlasNavigate(Page::Chart); break;
    case O::Marker:
    case O::Pin:
        if(U.Places.IsValidIndex(N))
        {
            AtlasCue(TEXT("Focus"));
            U.Pin=N;
            if(Hit.Op==O::Marker)
            {
                U.Scroll=FMath::Min(N,U.MaxScroll);
                U.Focus=FMath::Max(0,U.Hits.IndexOfByPredicate([](const FAtlasHit& Row)
                    { return Row.Op==O::Pin; })+N-U.Scroll);
            }
            const FVector Target=U.Places[N].Point;
            const FVector2D Centre(Target.Y,-Target.X);
            const FVector2D Offset=Centre-U.Pan;
            if(FMath::Max(FMath::Abs(Offset.X),FMath::Abs(Offset.Y))>(bInVale?26500:18700)/U.Zoom)
                U.Pan=Centre;
            AtlasPreview();
        }
        break;
    case O::Filter: U.Filter=N; U.Scroll=0; AtlasPlaces(); break;
    case O::Zoom: AtlasZoom(N); break;
    case O::Centre:
        if(GetPawn())
        {
            const auto Here=Room?MarketPlaces::Threshold(Room):GetPawn()->GetActorLocation();
            U.Pan=FVector2D(Here.Y,-Here.X);
        }
        break;
    case O::Walk: AtlasWalk(); break;
    case O::Stop: AtlasCue(TEXT("Back")); Cancel(); break;
    case O::Gate: GoTo(FVector(MarketRoutes::GateX+(GetPawn()->GetActorLocation().X>MarketRoutes::GateX?-758:758),0,0),false); break;
    case O::Tip: U.ShowTip=false; break;
    case O::Tab: AtlasCue(TEXT("Tab")); U.Tab=N; U.Scroll=0; NoticeText.Reset(); break;
    case O::Material: U.Material=N; break;
    case O::Creature: U.Creature=N; break;
    case O::Caption: U.Caption+=N; break;
    case O::Scroll: U.Scroll=FMath::Clamp(U.Scroll+N,0,U.MaxScroll); break;
    default: break;
    }
    U.Invalidate();
}

bool AMarketController::AtlasInput(const FInputKeyEventArgs& Params)
{
    using Page=EAtlasPage;
    using Op=EAtlasOp;
    const auto Key=Params.Key;
    const bool Down=Params.Event==IE_Pressed,Up=Params.Event==IE_Released;
    auto& U=Atlas;
    const bool Mouse=Key==EKeys::LeftMouseButton;
#if !UE_BUILD_SHIPPING
    if(Down && FParse::Param(FCommandLine::Get(),TEXT("AtlasObserve")))
    {
        FVector2D Point(-1,-1);
        const bool Located=Pointer(Point);
        UE_LOG(LogTemp,Display,TEXT("AtlasInput key=%s page=%d viewport=%dx%d pointer=%d %.0f %.0f hit=%d"),
            *Key.ToString(),int(U.Page),U.Size.X,U.Size.Y,int(Located),Point.X,Point.Y,U.Index(Point));
    }
#endif
    if(Key==EKeys::LeftShift || Key==EKeys::RightShift) U.Shift=!Up;
    if(Mouse && Up)
    {
        U.Dragging=false;
        if(U.Captured) { U.Captured=false; return true; }
    }
    if(bChangingMap || U.Exiting) return true;
    if(Up) return false;
    if(Down && (Key==EKeys::P || Key==EKeys::Pause))
    {
        if(U.Page==Page::Pause) AtlasBack();
        else if(U.Page==Page::World) AtlasNavigate(Page::Pause);
        return true;
    }
    const bool Block=U.Page!=Page::World || InDialogue() || bPickingLight;
    const bool Chart=U.Page==Page::Chart;
    if(!Block && ClassesOpen()) return false;
    if(Down && Key==EKeys::Escape) { AtlasBack(); return true; }
    if(Down && ((!Block && (Key==EKeys::J || Key==EKeys::F1)) || (Chart && Key==EKeys::J) ||
        (U.Page==Page::Help && Key==EKeys::F1)))
    {
        if(Block) AtlasBack();
        else AtlasNavigate(Key==EKeys::J?Page::Chart:Page::Help);
        return true;
    }
    if(Down && ((bBag && (Key==EKeys::I || Key==EKeys::V)) || (bBook && Key==EKeys::B) ||
        (bGraphicsOpen && Key==EKeys::G) || (bPickingLight && Key==EKeys::Q)))
    { AtlasBack(); return true; }
    if(Down && U.Page==Page::Options && U.Section==1 && (Key==EKeys::M || Key==EKeys::K))
    {
        if(Key==EKeys::M) ToggleMusic();
        else ToggleSteps();
        return true;
    }
    if(Chart && (Down || Params.Event==IE_Repeat))
    {
        if(Key==EKeys::Home) { AtlasActivate({Op::Centre,0,FBox2D(ForceInit),true}); return true; }
        if(Key==EKeys::Equals || Key==EKeys::Add) { AtlasZoom(1); return true; }
        if(Key==EKeys::Hyphen || Key==EKeys::Subtract) { AtlasZoom(-1); return true; }
        if(Key==EKeys::A || Key==EKeys::D || Key==EKeys::W || Key==EKeys::S)
        {
            U.Pan+=FVector2D(int(Key==EKeys::D)-int(Key==EKeys::A),int(Key==EKeys::S)-int(Key==EKeys::W))*(3600/U.Zoom);
            AtlasZoom(0);
            return true;
        }
    }
    if(Params.Event==IE_DoubleClick && (Block || Mouse)) return true;
    if(Mouse && Down)
    {
        U.Keyboard=false;
        FVector2D Pixel;
        const auto* UI=Cast<AMarketHUD>(GetHUD());
        if(!UI || !Pointer(Pixel)) return Block;
        const FVector2D Local=UI->LocalPixel(Pixel);
        int X,Y; GetViewportSize(X,Y);
        if(U.Size!=FIntPoint(X,Y)) return true;
        const int J=U.Index(Local);
        if(bPickingLight && U.Page==Page::World && J==INDEX_NONE) return true;
        if(U.Hits.IsValidIndex(J))
        {
            U.Captured=true;
            U.Focus=J;
            const auto Hit=U.Hits[J];
            if(Hit.Op==Op::Option && Local.X<Hit.Box.GetCenter().X)
                { AtlasOptions(Hit.Value,-1); U.Invalidate(); }
            else AtlasActivate(Hit);
            return true;
        }
        if(Chart && U.Map.IsInside(Local)) { U.Captured=U.Dragging=true; U.DragStart=Local; U.Anchor=U.Pan; }
        if(bGraphicsOpen && !U.Panel.IsInside(Local)) AtlasBack();
        return Block;
    }
    if(!Block) return false;
    if(Key==EKeys::MouseX || Key==EKeys::MouseY) return true;
    if(!Down) return true;
    if(Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown || Key==EKeys::PageUp || Key==EKeys::PageDown)
    {
        const int Step=(Key==EKeys::MouseScrollUp || Key==EKeys::PageUp)?-1:1;
        FVector2D Pixel;
        const auto* UI=Cast<AMarketHUD>(GetHUD());
        const bool Wheel=Key==EKeys::MouseScrollUp || Key==EKeys::MouseScrollDown;
        if(Chart && Wheel && UI && Pointer(Pixel) && U.Map.IsInside(UI->LocalPixel(Pixel))) AtlasZoom(-Step);
        else if(InDialogue()) U.Caption+=Step;
        else U.Scroll=FMath::Clamp(U.Scroll+Step,0,U.MaxScroll);
        U.Invalidate();
        return true;
    }
    if(U.Hits.IsEmpty()) return true;
    if(Key==EKeys::Enter)
    {
        U.Keyboard=true;
        if(U.Hits.IsValidIndex(U.Focus)) AtlasActivate(U.Hits[U.Focus]);
        return true;
    }
    if(Key==EKeys::Tab || Key==EKeys::Up || Key==EKeys::Down || Key==EKeys::Left || Key==EKeys::Right)
    {
        U.Keyboard=true;
        const bool Backwards=Key==EKeys::Up || Key==EKeys::Left || (Key==EKeys::Tab && U.Shift);
        if((Key==EKeys::Left || Key==EKeys::Right) && U.Hits.IsValidIndex(U.Focus) && U.Hits[U.Focus].Op==Op::Option)
            AtlasOptions(U.Hits[U.Focus].Value,Backwards?-1:1);
        else
        {
            for(int J=0;J<U.Hits.Num();++J)
            {
                U.Focus=(U.Focus+U.Hits.Num()+(Backwards?-1:1))%U.Hits.Num();
                if(U.Hits[U.Focus].Op!=Op::Marker) break;
            }
            AtlasCue(TEXT("Focus"));
        }
    }
    return true;
}
