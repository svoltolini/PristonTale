#include "MarketPlay.h"
#include "PlayerClasses.h"
#include "Misc/PackageName.h"
#include "CanvasItem.h"
#include "GameFramework/Character.h"
#include "Components/SkeletalMeshComponent.h"
#include "TimerManager.h"
#include "TextureResource.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#if __has_include("Windbell.h")
#include "Windbell.h"
#endif

bool AMarketHUD::HasHudArt() const
{
    if(ClassPortrait)
        return Metalwork && Chart && PaintedPawn.IsValid() && ClassPortrait->GetResource() &&
            ClassPortrait->GetSizeX()==512 && ClassPortrait->GetSizeY()==512;
    if(!Metalwork || !Chart || !Likeness || !Likeness->GetResource() || !PaintedPawn.IsValid()) return false;
#if !UE_BUILD_SHIPPING
    // Only the automated HUD walk calls this. A valid texture handle alone
    // does not prove that the portrait contains a face instead of a clear.
    TArray<FColor> Pixels;
    auto* Image=Likeness->GameThread_GetRenderTargetResource();
    if(!Image || !Image->ReadPixels(Pixels)) return false;
    int Pigment=0;
    for(const auto& P:Pixels)
        if(FMath::Max3(P.R,P.G,P.B)-FMath::Min3(P.R,P.G,P.B)>20) ++Pigment;
    return Pigment>Pixels.Num()/100;
#else
    return true;
#endif
}

void AMarketHUD::Stamp(float X,float Y,float Width,float Height,float U,float V,float UW,float VH,FLinearColor Tint)
{
    // The illustrator's grid is half the size of the Retina texture.
    if(Metalwork && Width>0 && Height>0)
        DrawTexture(Metalwork,X,Y,Width,Height,U/1024,V/512,UW/1024,VH/512,Tint,BLEND_Translucent);
}

void AMarketHUD::Disc(UTexture* Picture,FVector2D Centre,float Radius,FVector2D UV,float Extent)
{
    if(!Picture || !Picture->GetResource()) return;
    TArray<FCanvasUVTri> Fan;
    constexpr int Sides=64;
    Fan.Reserve(Sides);
    FVector2D A(1,0);
    for(int I=1;I<=Sides;++I)
    {
        const double Theta=2*UE_DOUBLE_PI*I/Sides;
        const FVector2D B(FMath::Cos(Theta),FMath::Sin(Theta));
        auto& T=Fan.AddDefaulted_GetRef();
        T.V0_Pos=Centre;
        T.V1_Pos=Centre+A*Radius;
        T.V2_Pos=Centre+B*Radius;
        T.V0_UV=UV;
        T.V1_UV=UV+A*Extent;
        T.V2_UV=UV+B*Extent;
        T.V0_Color=T.V1_Color=T.V2_Color=FLinearColor::White;
        if(Picture==Likeness)
        {
            auto Glaze=[](FVector2D P)
            {
                const float Light=.69f-.18f*P.X-.21f*P.Y;
                return FLinearColor(Light,Light*.97f,Light*.93f);
            };
            T.V1_Color=Glaze(A);
            T.V2_Color=Glaze(B);
        }
        A=B;
    }
    FCanvasTriangleItem Triangles(Fan,Picture->GetResource());
    Triangles.BlendMode=SE_BLEND_Opaque;
    Canvas->DrawItem(Triangles);
}

void AMarketHUD::PaintPortrait(APawn* Traveller)
{
    if(!Traveller || Traveller==PaintedPawn.Get()) return;
    // The player rigs ship with portraits rendered from their neutral pose.
    // They remain centred even if the player confirms a class and moves away.
    const auto* Controller=Cast<AMarketController>(PlayerOwner);
    const int Look=Controller ? Controller->PlayerLook() : INDEX_NONE;
    if(Look!=INDEX_NONE && !PortraitWarmup)
    {
        const FString Name=PristonClasses::Looks[Look].Asset;
        const FString Leaf=TEXT("T_")+Name+TEXT("_Portrait");
        const FString Path=TEXT("/Game/Characters/Players/")+Name+TEXT("/")+Leaf;
        if(FPackageName::DoesPackageExist(Path))
        {
            ClassPortrait=LoadObject<UTexture2D>(nullptr,*(Path+TEXT(".")+Leaf));
            if(ClassPortrait) { PaintedPawn=Traveller; return; }
        }
    }
    ClassPortrait=nullptr;
    // Let the mesh finish its first pose and material streaming before the
    // one-shot capture. A startup frame may still use grey fallback shaders.
    if(PortraitWarmup==0)
        if(auto* Model=Traveller->FindComponentByClass<USkeletalMeshComponent>())
            if(Model->GetSkeletalMeshAsset()) Model->PrestreamTextures(2.f,true);
    if(++PortraitWarmup<32) return;
    PortraitWarmup=0;
    PaintedPawn=Traveller;
    if(PortraitLens) PortraitLens->DestroyComponent();
    Likeness=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
    Likeness->ClearColor=FLinearColor(.022,.068,.084);
    Likeness->InitCustomFormat(384,384,PF_B8G8R8A8,false);
    Likeness->UpdateResourceImmediate(true);
    // One exposure per possession or class change. No second world view running each frame.
    auto* Lens=NewObject<USceneCaptureComponent2D>(Traveller,NAME_None,RF_Transient);
    PortraitLens=Lens;
    Lens->bCaptureEveryFrame=false;
    Lens->bCaptureOnMovement=false;
    Lens->TextureTarget=Likeness;
    // A painted miniature stays legible by torchlight. Capture albedo alone
    // so outdoor exposure, fog and specular flashes do not enter the frame.
    Lens->CaptureSource=ESceneCaptureSource::SCS_BaseColor;
    Lens->PrimitiveRenderMode=ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Lens->ShowOnlyActors.Add(Traveller);
    Lens->ShowFlags.SetMotionBlur(false);
    const auto* Character=Cast<ACharacter>(Traveller);
    const bool Rigged=Character && Character->GetMesh() && Character->GetMesh()->GetSkeletalMeshAsset();
    Lens->FOVAngle=Rigged?25.f:47.f;
    const FVector Focus=Traveller->GetActorLocation()+FVector(0,0,Rigged?68:53);
    const FVector Offset=Traveller->GetActorForwardVector().RotateAngleAxis(18,FVector::UpVector)*123+FVector(0,0,9);
    Lens->SetWorldLocationAndRotation(Focus+Offset,(-Offset).Rotation());
    Lens->RegisterComponent();
    // DrawHUD runs after scene submission. Request the exposure in the next
    // world tick when the pawn's first pose is available.
    GetWorldTimerManager().SetTimerForNextTick(Lens,&USceneCaptureComponent2D::CaptureScene);
}

#include "AtlasCanvas.h"
#include "MarketPortal.h"
#include "MarketSquare.h"

void FAtlasCanvas::Ribbon()
{
    if(P.PlayerLook()==3 && (P.InVale() || Hunt.Exercise>=0)) { BellBar(); return; }
    const bool Field=P.InVale(),Big=T>1.45;
    const float Height=Big?180:142,Width=FMath::Min(W-30,1028+220*(T-1)),X=(W-Width)*.5f,B=Y-Height-8;
    const float Size=Big?157:141,V=B+Height*.5;
    const float Left=X+Size-13, Pools=Big?376:287,Start=Left+Pools+20;
    const float Pitch=(X+Width-Start-12)/7;
    H.RibbonBounds=Box(X,B+4,Width,Height-4);
    // A single setting joins the original portrait bezel to seven enamel keys.
    Panel(X+60,B+9,Width-60,Height-14);
    Rect(Left,B+14,Width-Size,2,Trim);
    Rect(Left,B+Height-12,Width-Size,1,Trim);
    H.PaintPortrait(P.GetPawn());
    const float CX=X+Size*.5,CY=V;
    auto* Photo=H.ClassPortrait?static_cast<UTexture*>(H.ClassPortrait.Get()):static_cast<UTexture*>(H.Likeness.Get());
    if(Photo) H.Disc(Photo,FVector2D(CX,CY)*S,Size*.36*S,FVector2D(.5,.5),.5);
    else H.Stamp((CX-44)*S,(CY-44)*S,88*S,88*S,10,428,72,72);
    H.Stamp(X*S,(CY-Size*.5)*S,Size*S,Size*S,499,154,146,146);
    Text(FString::FromInt(Hunt.Level),CX,CY+Size*.36,Body,Gold,Size*.184,.5);
    const float LineH=(Height-48)/3;
    const int Now[]={Bag.Health(),Bag.ManaNow(),Bag.Stamina()};
    const int Cap[]={Bag.MaxHealth(),Bag.ManaLimit(),100};
    const TCHAR* Names[]={TEXT("HP"),P.PlayerLook()==3?TEXT("Waylight"):TEXT("Mana"),TEXT("Stamina")};
    if(P.PlayerLook()==3) Button(TEXT("Spells  H"),X+Width+4,B+48,114,Row,O::Spell,40);
    FString Tip;
    if(Box(X,B,Start-X,Height).IsInside(Mouse))
        Tip=FString::Printf(TEXT("Level %d   ·   %d / %d XP   ·   %s   ·   I for equipment"),Hunt.Level,Hunt.XP,Windbell::Goal(Hunt.Level),*Coins(Bag.Coins()));
    for(int J=0;J<3;++J)
    {
        const float Top=B+19+J*LineH,Mid=Top+LineH*.46;
        const float Ratio=FMath::Clamp(float(Now[J])/Cap[J],0.f,1.f);
        Rect(Left,Top,Pools,LineH-3,Teal);
        H.Stamp(Left*S,Top*S,Pools*Ratio*S,(LineH-3)*S,676,158+25*J,300*Ratio,19);
        Rect(Left,Top,Pools,LineH-7,Ink.CopyWithNewOpacity(Opt.Contrast?.96:.76));
        if(J==0 && Ratio<=.25f) Glyph(5,Left+14,Mid,10,Warn);
        Text(Names[J],Left+(J==0 && Ratio<=.25f?34:10),Mid,Body,Ivory,Pools*.43f);
        const FString Value=J==1 && !Bag.Learned()?TEXT("Unlearnt"):FString::Printf(TEXT("%d / %d"),Now[J],Cap[J]);
        Text(Value,Left+Pools-9,Mid,Body,J==0 && Ratio<=.25f?Warn:Ivory,Pools*.49f,1);
    }
    const int Goal=Windbell::Goal(Hunt.Level);
    Rect(Left,B+Height-25,Pools,9,Teal);
    H.Stamp(Left*S,(B+Height-25)*S,Pools*Hunt.XP/Goal*S,9*S,676,233,300.f*Hunt.XP/Goal,19);
    const auto Portrait=Box(X+10,B+18,Size-32,Height-35);
    if(Register(Portrait,O::Bag,3)) Tip=TEXT("Traveller   ·   ")+Coins(Bag.Coins())+FString::Printf(TEXT("   ·   %d / %d XP"),Hunt.XP,Goal);
    const TCHAR* Keys[]={TEXT("1"),TEXT("2"),TEXT("3"),TEXT("Q"),TEXT("E"),TEXT("I"),TEXT("G")};
    for(int J=0;J<7;++J)
    {
        const float L=Start+J*Pitch,Mid=L+(Pitch-6)*.5,Top=B+20,D=FMath::Min(Pitch-6,Big?74.f:60.f);
        const float MidY=V+(Big?8:5);
        const auto Bounds=Box(L,Top,Pitch-6,Height-35);
        const bool Active=J==4?P.Sprinting():J==3 && (P.ChoosingWaylight() || (Field && Hunt.NearbyEnemies(P.GetPawn()->GetActorLocation())>0 && Hunt.StarWait<=0));
        Rect(L,Top,Pitch-6,Height-35,Active?Lit:Deep);
        if(Active || J==3) Border(Bounds,Active?Mint:Trim);
        const bool Hot=Register(Bounds);
        Text(Keys[J],Mid,Top+12*T,Body,Active?Mint:Gold,Pitch-12,.5);
        FString Footer;
        if(J<3)
        {
            const I Item=I(J);
            const auto* Block=Bag.ApplyBlock(Item);
            const int Count=Bag.Quantity(Item);
            if(Item==I::Mana && Count && Bag.Learned() && !Field && !P.Hall()) H.LessonButtons.Add({E::Drink,Bounds});
            else H.TradeButtons.Add({A::Apply,Item,Bounds});
            Icon(Item,Mid-D*.5,MidY-D*.5,D);
            if(Block) Rect(L+2,MidY-D*.45,Pitch-10,D*.9,Ink.CopyWithNewOpacity(Count?.20:.58));
            Footer=FString::Printf(TEXT("%d / %d"),Count,Bag.Limit());
            if(Hot) Tip=FString::Printf(TEXT("%s   ·   %s"),TradeInfo(Item).Name,Block?Block:TradeInfo(Item).Effect);
        }
        else
        {
            H.Stamp((Mid-D*.43)*S,(MidY-D*.43)*S,D*.86*S,D*.86*S,10+90*(J==3 && Field?4:J-3),428,72,72);
            if(J==3)
            {
                if(Field)
                {
                    H.StarButton=Bounds;
                    const int Targets=Hunt.NearbyEnemies(P.GetPawn()->GetActorLocation());
                    Footer=Hunt.StarWait>0?FString::Printf(TEXT("%.1f s"),Hunt.StarWait):TEXT("Starfall");
                    if(Hunt.StarWait>0)
                        Rect(L+2,MidY-D*.43,Pitch-10,D*.86*Hunt.StarWait/Hunt.StarCooldown,Ink.CopyWithNewOpacity(.74));
                    if(Hot) Tip=FString::Printf(TEXT("Starfall   ·   %d in range   ·   Active pack within %.0f m"),Targets,Hunt.StarRadius/100);
                }
                else
                {
                    Footer=Bag.Learned()?TEXT("Waylight"):TEXT("Anselm");
                    if(!P.Hall()) H.LessonButtons.Add({Bag.Learned()?E::Choose:E::FindTeacher,Bounds});
                    if(Hot) Tip=P.Hall()?TEXT("Step outside for Waylight"):Bag.Learned()?TEXT("Waylight   ·   Mark a trail for 1 mana"):TEXT("Walk to Anselm for a free lesson");
                }
            }
            if(J==4)
            {
                H.SprintBounds=Bounds;
                Footer=Bag.Stamina()==0?TEXT("Rest"):P.Sprinting()?TEXT("On"):TEXT("Sprint");
                if(Hot) Tip=TEXT("E toggles sprint   ·   Hold Space to sprint   ·   Rest to recover");
            }
            if(J==5)
            {
                H.TradeButtons.Add({A::Bag,I::Count,Bounds});
                Footer=Coins(Bag.Coins());
                if(Hot) Tip=TEXT("Bag   ·   Supplies, equipment and materials");
            }
            if(J==6)
            {
                H.GraphicsButton=Bounds;
                Footer=TEXT("Options");
                if(Hot) Tip=TEXT("Graphics and settings   ·   P to pause");
            }
        }
        Text(Footer,Mid,B+Height-17-11*T,Body,Active?Mint:Ivory,Pitch-10,.5);
    }
    const bool Offer=!Field && !P.Hall() && Bag.Learned() && !Bag.Charged() && !Bag.Bottles();
    float Above=B-Row-6;
    if(P.ChoosingWaylight() || Offer)
    {
        const float D=260*T;
        if(P.ChoosingWaylight())
        {
            H.LessonButtons.Add({E::Fountain,Button(TEXT("Fountain   ·   1 mana"),W*.5-D-3,Above,D,Row)});
            H.LessonButtons.Add({E::Gate,Button(TEXT("Sun Gate   ·   1 mana"),W*.5+3,Above,D,Row)});
        }
        else H.LessonButtons.Add({Bag.CanRest()?E::FindTeacher:E::FindMerchant,Button(Bag.CanRest()?TEXT("Rest with Anselm"):TEXT("Find Silvan"),W*.5-D*.5,Above,D,Row)});
        Above-=Row+5;
    }
    if(!P.LessonNotice().IsEmpty()) Tip=P.LessonNotice();
    if(P.MusicNotice()>H.GetWorld()->GetTimeSeconds()) Tip=Hunt.Muted?TEXT("Music off"):TEXT("Music on");
    if(U.RoomUntil>FPlatformTime::Seconds()) Tip=U.Trip;
    const bool Teaching=Tip.IsEmpty() && Opt.Tips && U.ShowTip && !P.ChoosingWaylight() && !Offer && !Field && !P.Hall() && H.GetWorld()->TimeSeconds<24;
    if(Teaching)
    {
        const float Time=H.GetWorld()->TimeSeconds;
        Tip=Time<6?TEXT("Click to move or hold to steer"):Time<12?TEXT("Right drag to orbit   ·   Scroll to zoom"):
            Time<18?TEXT("Click a name to speak   ·   I opens your bag"):TEXT("L for routes   ·   J for the map   ·   F1 for help");
    }
    if(!Field && !P.Hall() && MarketPortal::Near(P.GetPawn()->GetActorLocation()) && Tip.IsEmpty()) Tip=TEXT("Starwater   ·   No cities linked");
    if(!Tip.IsEmpty())
    {
        const float Length=FMath::Min(W-(Teaching?2*Row+24:70),Measure(Tip,Body)+40);
        const float L=(W-Length)*.5;
        const float Top=Field?Above-Row-6:Above;
        Rect(L,Top,Length,Row,Ink);
        Text(Tip,W*.5,Top+Row*.5,Body,Ivory,Length-24,.5);
        if(Teaching) Button(TEXT("×"),L+Length+3,Top,Row,Row,O::Tip);
    }
}
