#include "AtlasCanvas.h"
#include "PristonPerf.h"
#include "MarketPlay.h"
#include "GuildClient.h"
#include "MarketRoutes.h"
#include "Windbell.h"
#include "SunwellCast.h"
#include "MarketPortal.h"
#include "MarketSquare.h"
#include "EngineUtils.h"
#include "MarketPlaces.h"
#include "CivicSquare.h"
#include "TownFigure.h"
#include "PristonClimate.h"
#include "Engine/GameInstance.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "BatchedElements.h"
#include "CanvasTypes.h"
#include "SceneView.h"
#include "GlobalRenderResources.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "AtlasStats.h"
#include "UnrealClient.h"

// Orthographic HUD strokes use the same square ends and opaque colour as
// AHUD::DrawLine. Submit the outline as ordinary canvas triangles so the RHI
// can reuse a rasterizer state across frames, even for separate line batches.
void AMarketHUD::DrawStroke(float X, float Y, float EndX, float EndY, FLinearColor Ink, float Width)
{
    if (Width == 0 || !Canvas || !Canvas->Canvas)
    {
        DrawLine(X, Y, EndX, EndY, Ink, Width);
        return;
    }

    FCanvas& Target = *Canvas->Canvas;
    FBatchedElements* Batch = Target.GetBatchedElements(FCanvas::ET_Triangle, nullptr, GWhiteTexture, SE_BLEND_AlphaBlend);
    const FHitProxyId Hit = Target.GetHitProxyId();
    Ink.A = 1;
    const auto Corner = [&](double U, double V)
    {
        return Batch->AddVertex(FVector4(U,V,0,1), FVector2D::ZeroVector, Ink, Hit);
    };

    // Sweep an axis-aligned square along the segment. Use the same diagonal
    // through the two extreme corners for horizontal and vertical strokes.
    const double Half = 0.5 * FMath::Abs(Width);
    const double DX = EndX >= X ? Half : -Half;
    const double DY = EndY > Y ? Half : -Half;
    const int32 Start = Corner(X-DX,Y-DY);
    const int32 Bottom = Corner(X+DX,Y-DY);
    const int32 Right = Corner(EndX+DX,EndY-DY);
    const int32 End = Corner(EndX+DX,EndY+DY);
    const int32 Top = Corner(EndX-DX,EndY+DY);
    const int32 Left = Corner(X-DX,Y+DY);
    Batch->AddTriangle(Start,Bottom,Right,GWhiteTexture,SE_BLEND_AlphaBlend);
    Batch->AddTriangle(Start,End,Right,GWhiteTexture,SE_BLEND_AlphaBlend);
    Batch->AddTriangle(Start,Top,End,GWhiteTexture,SE_BLEND_AlphaBlend);
    Batch->AddTriangle(Start,Left,Top,GWhiteTexture,SE_BLEND_AlphaBlend);
}

ATownGuide* AMarketHUD::PersonAt(FVector2D Cursor) const
{
    for(const auto& Tag:NameTags)
        if(Tag.Rect.IsInside(Cursor)) return Tag.Owner.Get();
    return nullptr;
}

bool AMarketHUD::OverClose(float X, float Y) const
{
    return X>=CloseMin.X && Y>=CloseMin.Y && X<=CloseMax.X && Y<=CloseMax.Y;
}

void AMarketHUD::DrawHUD()
{
    PRISTON_PERF_SCOPE(DrawHUD);
#if !UE_BUILD_SHIPPING
    static const bool Profile=FParse::Param(FCommandLine::Get(),TEXT("AtlasStats"));
    const double Start=Profile?FPlatformTime::Seconds():0;
#endif
    Super::DrawHUD();
    auto* Controller = Cast<AMarketController>(PlayerOwner);
    if (!Controller || !Canvas) return;

    // Canvas draws relative to the picture. Screen traces still start
    // at the top left of the full viewport, even during a camera blend.
    CanvasOrigin=Canvas->SceneView ? FVector2D(Canvas->SceneView->UnscaledViewRect.Min):FVector2D::ZeroVector;
    FVector2D Screen;
    const bool bPointer=Controller->Pointer(Screen);
    const FVector2D Cursor=bPointer ? LocalPixel(Screen):FVector2D(-1,-1);
    const float W=Canvas->SizeX, H=Canvas->SizeY;
    auto& U=Controller->Atlas;
    using Page=EAtlasPage;
    const int Context=U.Page!=Page::World?20+int(U.Page):Controller->ClassesOpen()?1:Controller->InDialogue()?4:Controller->ChoosingWaylight()?6:0;
    if(Context!=U.Context)
    {
        U.Reset(); U.Context=Context; U.Focus=U.LastFocus; U.LastFocus=0;
    }
    const float Scale=FMath::Max(.35f,FMath::Min(W/1360.f,H/765.f));
    const float S=Context==0?FMath::Min(Scale*U.Options.Scale*.01f,FMath::Min(W/1200,H/688)):Scale;
    U.Size=FIntPoint(W,H);
    if(bPointer && (Cursor-U.LastPointer).SizeSquared()>4) { U.Keyboard=false; U.LastPointer=Cursor; }
    U.Hits.Reset(); U.Panel.Init(); U.Map.Init();
    LessonButtons.Reset(); TradeButtons.Reset(); ClassButtons.Reset();
    NameTags.Reset(); SiteTags.Reset(); LapBounds.Reset();
    ReplayBounds.Init(); CloseMin=CloseMax=FVector2D(-100,-100);
    GraphicsButton.Init();
    for(auto& Bounds:ProfileBounds) Bounds.Init();
    ClockBounds.Init(); SprintBounds.Init(); RibbonBounds.Init(); MapRadius=0;
    MillBounds.Init(); PortalBounds.Init(); HallBounds.Init(); RouteBounds.Init();
    BankBounds.Init(); CampusBounds.Init(); TravelBounds.Init(); BookBounds.Init(); StarButton.Init();
    if(!Metalwork) Metalwork=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Trade/T_Astrolabe.T_Astrolabe"));
    LoadIcons();
    if(!U.Started || (U.People.IsEmpty() && !Controller->InVale() && GetWorld()->TimeSeconds<1))
    {
        U.People.Reset();
        for(TActorIterator<ATownGuide> It(GetWorld());It;++It) U.People.Add(*It);
        U.Started=true;
    }
    FAtlasCanvas View(*this,*Controller,Cursor,S);
#if !UE_BUILD_SHIPPING
    if(Controller->Guild) { Controller->Guild->Draw(View); return; }
#endif
    // The new world draws once before PlayerTick relocates the pawn to
    // the cart. Keep the crossing card up until that placement has run.
    const bool Joining=Controller->bArriving && (Controller->InVale() || View.Hunt.Returning);
    if(Controller->bChangingMap || Joining)
    {
        View.Rect(0,0,View.W,View.Y,View.Ink);
        View.Glyph(0,View.W*.5,View.Y*.5-60,36,View.Gold);
        View.Text(U.Trip,View.W*.5,View.Y*.5+30,2*View.T,View.Ivory,View.W-60,.5);
        if(!Joining && !U.Loading) U.TravelAt=-1;
#if !UE_BUILD_SHIPPING
        // CheckAtlas runs below this early return. Capture this actual
        // Canvas submission too, even if it falls between sampler ticks.
        if(U.Check && !FScreenshotRequest::IsScreenshotRequested())
        {
            static const bool Film=FParse::Param(FCommandLine::Get(),TEXT("AtlasFilm"));
            static const bool Shots=FParse::Param(FCommandLine::Get(),TEXT("MarketShots"));
            if(Film) FScreenshotRequest::RequestScreenshot(false);
            else if(Shots)
            {
                const FString Leg=Joining?TEXT("Entering"):TEXT("Leaving");
                const FString Region=Controller->InVale()?TEXT("Vale"):TEXT("Town");
                FScreenshotRequest::RequestScreenshot(FString(TEXT("Atlas"))+Leg+Region+TEXT(".png"),false,false);
            }
        }
#endif
        return;
    }
    if(U.Page==Page::Spells) View.Spells();
    else if(U.Page==Page::Bag) View.Inventory();
    else if(U.Page==Page::Guide) View.Book();
    else if(U.Page==Page::Chart) View.Area();
    else if(U.Page!=Page::World) View.Menus();
    else if(Controller->ClassesOpen()) View.Picker();
    else if(Controller->InDialogue()) View.Conversation();
    else if(Controller->GetPawn()) View.Street();
    if(U.Page==Page::World && Controller->ChoosingWaylight())
    {
        U.Hits.RemoveAll([this](const FAtlasHit& Hit)
        {
            const auto Action=LessonAt(Hit.Box.GetCenter());
            return Action!=EWaylightAction::Fountain && Action!=EWaylightAction::Gate && Action!=EWaylightAction::Choose;
        });
        if(U.Keyboard && U.Hits.IsValidIndex(U.Focus)) View.Border(U.Hits[U.Focus].Box,View.Mint,2.6);
    }
    if(!U.Hits.IsValidIndex(U.Focus)) U.Focus=0;
#if !UE_BUILD_SHIPPING
    // Optional observer for normal window tests. Input, cursor and pause
    // are entirely native. Save only transitions in the game viewport.
    static const bool Observe=FParse::Param(FCommandLine::Get(),TEXT("AtlasObserve"));
    if(Observe && !Controller->bTour && !U.Check)
    {
        static int ScreenKey=-1,Shot=0;
        static double Due=0;
        const int State=Context*1000000+U.Section*100000+U.Tab*10000+int(W);
        if(ScreenKey!=State) { ScreenKey=State; Due=FPlatformTime::Seconds()+.35; }
        if(Due>0 && FPlatformTime::Seconds()>Due && !FScreenshotRequest::IsScreenshotRequested())
        {
            UE_LOG(LogTemp,Display,TEXT("AtlasObserve shot=%d page=%d focus=%d paused=%d size=%dx%d text=%d"),
                Shot,Context,U.Focus,int(Controller->IsPaused()),int(W),int(H),U.Options.Text);
            FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Window%03d.png"),Shot++),false,false);
            Due=0;
        }
    }
    if(Profile)
    {
        static FAtlasStats Stats;
        const int Sample=Controller->InVale() && !Context
            ? View.Hunt.Alert>=0?102:View.Hunt.EnemyHP>0?101:100
            : Context+(Controller->InVale()?100:0);
        Stats.Frame(Start,Sample,U.Size,Controller->GraphicsChoice());
    }
    if(U.Check) Controller->CheckAtlas(*this);
#endif
    if(bPointer && Controller->DrawCursorOnCanvas())
        DrawPointer(Cursor,S,OverControl(Cursor),Controller->IsInputKeyDown(EKeys::LeftMouseButton));
}

int32 AMarketHUD::ProfileAt(FVector2D P) const
{
    for(int32 I=0;I<PristonGraphics::Count;++I)
        if(ProfileBounds[I].bIsValid && ProfileBounds[I].IsInside(P)) return I;
    return INDEX_NONE;
}

bool AMarketHUD::OverControl(FVector2D P) const
{
    if(const auto* PC=Cast<AMarketController>(PlayerOwner); PC && PC->Atlas.Index(P)!=INDEX_NONE) return true;
    if(ClassAt(P).IsValid()) return true;
    if(const auto* OwnerPC=Cast<AMarketController>(PlayerOwner); OwnerPC && OwnerPC->ClassesOpen()) return false;
    if(TradeAt(P) || OverGraphics(P) || OverRibbon(P) || OverMap(P) || OverClock(P)) return true;
    const auto* Controller=Cast<AMarketController>(PlayerOwner);
    if(Controller && Controller->BagOpen()) return false;
    if(Controller && Controller->GraphicsOpen()) return ProfileAt(P)!=INDEX_NONE;
    return LessonAt(P)!=EWaylightAction::None || OverRoute(P) || OverCollege(P) || OverBank(P) || OverMill(P) || OverPortal(P) || OverHall(P) || PersonAt(P) ||
           OverTravel(P) || OverBook(P) || OverStarfall(P) || LapAt(P)!=INDEX_NONE || SiteAt(P)!=INDEX_NONE;
}

// An ivory compass needle with a bronze setting and a cut lake-glass stone.
// The tip is the sole hotspot. Pressing folds the tail in towards it.
void AMarketHUD::DrawPointer(FVector2D Tip,float Scale,bool Highlight,bool Pressed)
{
    const float S=FMath::Max(.84f,Scale)*(Pressed?.88f:1.f);
    const FLinearColor Edge(.025,.012,.008), Brass(.73,.37,.08), Pearl(1,.93,.69);
    const FLinearColor Glass=Highlight ? FLinearColor(1,.72,.12):FLinearColor(.015,.72,.76);
    auto P=[&](float X,float Y){return Tip+FVector2D(X,Y)*S;};
    auto Tri=[&](FVector2D A,FVector2D B,FVector2D C,FLinearColor Colour)
    {
        FCanvasTriangleItem Part(A,B,C,GWhiteTexture);
        Part.SetColor(Colour);
        Canvas->DrawItem(Part);
    };
    Tri(Tip,P(5,29),P(13,17),Edge);
    Tri(Tip,P(13,19),P(25,14),Edge);
    Tri(P(2,3),P(6,25),P(11,15),Brass);
    Tri(P(2,3),P(11,16),P(21,14),Pearl);
    Tri(P(3,5),P(8,19),P(11,15),Highlight?Glass:Pearl);
    Tri(P(3,5),P(11,15),P(17,14),Brass);
    Tri(P(9,17),P(13,23),P(18,12),Edge);
    Tri(P(9,17),P(16,13),P(19,20),Edge);
    Tri(P(10,16),P(14,22),P(21,27),Edge);
    Tri(P(12,16),P(19,20),P(21,27),Edge);
    Tri(P(13,17),P(18,20),P(20,25),Brass);
    Tri(P(10,16),P(15,13),P(18,18),Glass);
    Tri(P(10,16),P(18,18),P(13,21),Glass*.45f);
    Tri(P(10,16),P(15,13),P(13,16),Pearl);
}

void AMarketHUD::DrawDestination(const AMarketController& Controller,float S)
{
    const double Age=Controller.MarkerAge();
    if(Controller.Route().IsEmpty() && Age>=.66) return;
    const FLinearColor Gold(1,.68,.19), Glass(.15,1,.98), Edge(.02,.04,.05,.83);
    auto Point=[&](FVector Centre,double Radius,double Angle)
    {
        return Project(Centre+FVector(0,0,7)+FVector(Radius,0,0).RotateAngleAxis(Angle,FVector::UpVector));
    };
    struct FMarkStroke { FVector A,B; FLinearColor Tint; float Width; };
    TArray<FMarkStroke,TInlineAllocator<96>> Marks;
    auto Stroke=[&](FVector A,FVector B,FLinearColor Tint,float Width)
    {
        if(A.Z<=0 || B.Z<=0) return;
        Marks.Add({A,B,Tint,Width});
    };
    if(!Controller.Atlas.Options.Still && Age>=0 && Age<.66)
    {
        const double T=Age/.66, R=14.+72.*(1.-FMath::Square(1.-T));
        const FVector Centre=Controller.Marker();
        const auto Glow=Glass.CopyWithNewOpacity(1.-T*T);
        for(int I=0;I<48;++I)
            Stroke(Point(Centre,R,I*7.5),Point(Centre,R,(I+1)*7.5),Glow,2.3f-T);
    }
    if(!Controller.Route().IsEmpty())
    {
        const FVector Goal=Controller.Route().Last();
        const double R=Controller.Atlas.Options.Still?30.:30.+2.*FMath::Sin(GetWorld()->GetTimeSeconds()*4.5);
        for(int K=0;K<4;++K)
        {
            const double A=K*90.;
            const FVector Tip=Point(Goal,R-11,A);
            for(int Side:{-1,1}) Stroke(Tip,Point(Goal,R+11,A+Side*15),Gold,2.f);
            for(int I=0;I<8;++I)
                Stroke(Point(Goal,R,A+15+I*7.5),Point(Goal,R,A+22.5+I*7.5),Controller.Steering()?Glass:Gold,1.5f);
        }
    }
    // Draw the complete outline first so adjacent segments meet cleanly.
    for(const auto& M:Marks)
        DrawStroke(M.A.X,M.A.Y,M.B.X,M.B.Y,Edge.CopyWithNewOpacity(M.Tint.A*.72f),S*(M.Width+1.7f));
    for(const auto& M:Marks)
        DrawStroke(M.A.X,M.A.Y,M.B.X,M.B.Y,M.Tint,S*M.Width);
}

void FAtlasCanvas::Street()
{
    const FVector Here=P.GetPawn()->GetActorLocation();
    const bool Vale=P.InVale(),Room=P.Hall()!=0,College=CivicSquare::OnCampus(Here),Civic=CivicSquare::Contains(Here);
    const bool Open=P.RoutesOpen() && !Room;
    const float Margin=20,ClockW=258+86*(T-1),ClockH=59+38*(T-1);
    const float LinkHeight=FMath::Min(Row,Open?(Y-ClockH-(T>1.45?235:185))/9-2:55.f);
    const float Right=W-234;
    const auto* Clock=P.GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
    const int Minute=FMath::FloorToInt(Clock->Hour*60);
    const TCHAR* Seasons[]={TEXT("Spring"),TEXT("Summer"),TEXT("Autumn"),TEXT("Winter")};
    const TCHAR* Ward=Vale?TEXT("Windbell Vale"):Room?MarketPlaces::Name(P.Hall()):College?TEXT("University"):Civic?TEXT("Civic Square"):
        MarketPortal::InCourt(Here)?TEXT("Starwater Court"):Here.Y>5850?TEXT("Lake Sunwell"):
        Here.Y<-5950?TEXT("Upper River"):Here.X>5950?TEXT("Linden Hill"):Here.X<-5950?TEXT("Orchard Ward"):TEXT("Sunwell Market");
    if(!Room && !Vale) H.DrawTrail(P,S);
    H.DrawDestination(P,S);
    H.ClockBounds=Box(Margin,Margin,ClockW,ClockH);
    Panel(Margin,Margin,ClockW,ClockH);
    // Use the dial portion of the existing enamel watch.
    const float D=FMath::Min(ClockH-4,78.f),CX=Margin+6+D*.5,CY=Margin+ClockH*.5;
    H.Stamp((CX-D*.5)*S,(CY-D*.5)*S,D*S,D*S,12,170,48,48);
    auto Hand=[&](double Turn,float R,float Weight,C Tint)
    {
        Line(CX,CY,CX+FMath::Sin(UE_TWO_PI*Turn)*D*R,CY-FMath::Cos(UE_TWO_PI*Turn)*D*R,Tint,Weight);
    };
    Hand(Clock->Hour/12.,.17,2.3,Gold); Hand(Clock->Hour,.24,1.4,Ivory);
    Text(Ward,Margin+D+15,Margin+ClockH*.29,Body,Gold,ClockW-D-25);
    Text(FString::Printf(TEXT("%s %d   ·   %02d:%02d"),Seasons[int(Clock->Season())],Clock->DayOfSeason(),Minute/60,Minute%60),
         Margin+D+15,Margin+ClockH*.72,Body,Ivory,ClockW-D-25);
    float V=Margin+ClockH+7;
    if(!Room)
    {
        const float Pitch=(ClockW-4)*.5;
        Button(Open?TEXT("Hide  L"):TEXT("Routes  L"),Margin,V,Pitch,LinkHeight,O::Legacy,0,Open);
        H.ClockBounds.Max.Y=(V+LinkHeight)*S;
        H.ClassButtons.Add({EKeys::C,Button(P.PlayerLook()>=0?TEXT("Class  C"):TEXT("Bag  I"),Margin+Pitch+4,V,Pitch,LinkHeight,P.PlayerLook()>=0?O::Classes:O::Bag)});
        V+=LinkHeight+5;
    }
    auto Link=[&](FBox2D& Bounds,const TCHAR* Label,int Icon=4,bool Primary=false)
    {
        Bounds=Button(Label,Margin,V,ClockW,LinkHeight-2,O::Legacy,0,Primary,true,Icon);
        V+=LinkHeight+2;
    };
    if(Vale)
    {
        const bool Near=FVector::Dist2D(Here,Windbell::Bell)<=500;
        Link(H.TravelBounds,Near?TEXT("Return to Sunwell"):TEXT("Walk to East Bell"),4,Near);
        if(Open)
        {
            for(const auto& Lap:Windbell::Laps()) Link(H.LapBounds.AddDefaulted_GetRef(),Lap.Name,1);
            if(Windbell::HasPacks()) Link(H.LapBounds.AddDefaulted_GetRef(),TEXT("Scout a pack"),5);
        }
    }
    else if(Room) Link(H.HallBounds,TEXT("Return outside"),1,true);
    else
    {
        const int Door=MarketPlaces::Nearby(Here);
        if(Door) Link(H.HallBounds,MarketPlaces::Prompt(Door),1,true);
        const bool Cart=FVector::Dist2D(Here,Windbell::Cart)<=500;
        if(Cart) Link(H.TravelBounds,TEXT("Enter Windbell Vale"),4,true);
        if(Open)
        {
            const bool Return=Here.Y>5850 || College;
            H.Destination=Return?MarketRoutes::Market:MarketRoutes::Landing;
            Link(H.RouteBounds,Return?TEXT("Market fountain"):TEXT("Lake Sunwell"));
            if(!Civic) Link(H.BankBounds,TEXT("National Bank"),1);
            if(!College) Link(H.CampusBounds,TEXT("University"),1);
            if(!Door) Link(H.HallBounds,TEXT("Sun & Bell"),1);
            if(!MarketPortal::Near(Here)) Link(H.PortalBounds,TEXT("Starwater Court"));
            if(FVector::Dist2D(Here,MarketRoutes::Mill)>1050) Link(H.MillBounds,TEXT("Sun Mill"));
            Button(TEXT("Sun Gate"),Margin,V,ClockW,LinkHeight-2,O::Gate,0,false,true,4);
            V+=LinkHeight+2;
            if(!Cart) Link(H.TravelBounds,TEXT("Windbell cart"));
        }
    }
    H.DrawMap(P,Mouse,S);
    const float MapY=Room?Margin:265;
    Button(TEXT("Map  J"),Right,MapY,124,LinkHeight,O::Chart,0,false,true,9);
    Button(TEXT("P"),Right+129,MapY,85,LinkHeight,O::Pause,0,false,true,10);
    if(Vale) H.BookBounds=Button(TEXT("Guide  B"),Right,MapY+LinkHeight+5,214,LinkHeight,O::Guide,0,false,true,7);
    if(!P.Route().IsEmpty() && !P.Steering())
    {
        double Remaining=0;
        FVector Last=Here;
        for(int J=P.RouteIndex();J<P.Route().Num();++J) { Remaining+=FVector::Dist2D(Last,P.Route()[J]); Last=P.Route()[J]; }
        Button(FString::Printf(TEXT("%.0f m   ·   Cancel   Esc"),Remaining/100),W*.5-176,Margin,352,Row,O::Stop);
    }
    if(!Vale && !Room)
    {
        for(auto It:U.People)
        {
            if(!It.IsValid()) continue;
            const FVector At=It->GetActorLocation();
            if(FVector::DistSquared2D(Here,At)>FMath::Square(2350.)) continue;
            const auto Pt=H.Project(At+FVector(0,0,It->HasOutfit()?124:153));
            if(Pt.Z<=0 || Pt.Y<44*S || Pt.Y>(Y-195)*S || !P.LineOfSightTo(It.Get())) continue;
            const auto& Who=SunwellCast::At(It->ResidentIndex);
            const auto Name=It->DisplayName.ToString();
            const float DX=Measure(Name,Body)+28,DY=26*T+6,Left=Pt.X/S-DX*.5;
            float Top=Pt.Y/S-DY-9;
            if(Left<4 || Left+DX>W-4) continue;
            if(Left<Margin+ClockW+6 && Top<V) continue;
            if(Left+DX>Right && Top<320) continue;
            // Include the sun pointer in the visible and clickable label.
            // Its centre is the projected point above the resident's head.
            auto Bounds=Box(Left,Top,DX,DY+16);
            if(H.NameTags.ContainsByPredicate([&](const auto& Tag){return Bounds.Intersect(Tag.Rect);})) continue;
            if(U.Hits.ContainsByPredicate([&](const auto& Hit){return Bounds.Intersect(Hit.Box);})) continue;
            H.NameTags.Add({It,Bounds});
            const bool Hot=Bounds.IsInside(Mouse);
            Rect(Left,Top,DX,DY,Hot?Teal:Opt.Contrast?C::Black:Ink.CopyWithNewOpacity(.89));
            Text(Name,Left+DX*.5,Top+DY*.5,Body,Hot?Gold:Ivory,DX-8,.5);
            Glyph(0,Left+DX*.5,Top+DY+9,7,Who.Service!=SunwellCast::EService::None?Mint:Gold);
            if(Hot)
            {
                const auto Trade=Who.Trade.ToString();
                const float Info=Measure(Trade,Body)+24;
                const float L=FMath::Clamp(float(Pt.X/S-Info*.5),8.f,W-Info-8);
                Rect(L,Top-DY,Info,DY,Ink); Text(Trade,L+12,Top-DY*.5,Body,Gold,Info-24);
            }
        }
    }
    if(Vale) HuntLabels();
    Ribbon();
}
