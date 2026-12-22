#include "AtlasCanvas.h"
#if __has_include("PristonAudio.h")
#include "PristonAudio.h"
#endif
#include "GameFramework/GameUserSettings.h"
#include "Engine/GameViewportClient.h"
#include "CanvasItem.h"
#include "UnrealClient.h"
#include "GlobalRenderResources.h"

void FAtlasCanvas::Menus()
{
    const bool Title=U.Page==Page::Title;
    const bool Full=U.Page==Page::Options || U.Page==Page::Help;
    Rect(0,0,W,Y,Title?C(.002,.009,.019,.18):Shade);
    if(Title || U.Page==Page::Pause)
    {
        const bool Free=!P.InDialogue() && !P.ClassesOpen() && !P.BagOpen() && !P.FieldGuideOpen() && !P.ChoosingWaylight();
        const bool Class=Free && P.PlayerLook()>=0 && Hunt.Alert<0 && Hunt.EnemyHP==0 && !Hunt.ChargingStars();
        const float Width=FMath::Min(W*.51f,414+164*(T-1));
        const float X=FMath::Max(48.f,W*.075f);
        const float Step=FMath::Min(Row+15,Title?86.f:70.f);
        const int N=4+(!Title && Free?2:0)+int(!Title && Free && P.InVale())+int(!Title && Class);
        const float Rise=Title?190:90,Height=Rise+Step*N+35,Top=(Y-Height)*.5f;
        if(Title)
        {
            // A light fall-off over the current town, with no extra camera or movie.
            const float Cut=X+Width*.57f;
            Rect(0,0,Cut,Y,Ink.CopyWithNewOpacity(.94f));
            TArray<FCanvasUVTri> Fade;
            Fade.Reserve(24);
            for(int J=0;J<12;++J)
            {
                const float StepX=(X+Width+170-Cut)/12;
                const float L=(Cut+J*StepX)*S,R=(Cut+(J+1)*StepX)*S;
                const C A0=Ink.CopyWithNewOpacity(.94f*(1-FMath::SmoothStep(0.f,12.f,float(J))));
                const C A1=Ink.CopyWithNewOpacity(.94f*(1-FMath::SmoothStep(0.f,12.f,float(J+1))));
                const FVector2D TL(L,0),BL(L,Y*S),TR(R,0),BR(R,Y*S);
                auto& A=Fade.AddDefaulted_GetRef();
                A.V0_Pos=TL; A.V1_Pos=BL; A.V2_Pos=TR;
                A.V0_Color=A.V1_Color=A0; A.V2_Color=A1;
                auto& B=Fade.AddDefaulted_GetRef();
                B.V0_Pos=BL; B.V1_Pos=BR; B.V2_Pos=TR;
                B.V0_Color=A0; B.V1_Color=B.V2_Color=A1;
            }
            FCanvasTriangleItem Wash(Fade,GWhiteTexture);
            Wash.BlendMode=SE_BLEND_Translucent;
            H.Canvas->DrawItem(Wash);
            const float Mid=X+Width*.5f;
            for(int D:{-1,1})
            {
                Line(Mid+D*45,Top+44,Mid+D*Width*.43,Top+44,Gold,1);
                Line(Mid+D*66,Top+49,Mid+D*Width*.34,Top+49,Trim,1);
            }
            for(int J=0;J<16;++J)
            {
                const auto D=FVector2D(0,-1).GetRotated(22.5*J);
                const float R=J%2?32:39;
                Line(Mid+D.X*28,Top+44+D.Y*28,Mid+D.X*R,Top+44+D.Y*R,J%2?Trim:Gold,1.5);
                const auto Q=D.GetRotated(22.5);
                Line(Mid+D.X*25,Top+44+D.Y*25,Mid+Q.X*25,Top+44+Q.Y*25,Trim,1.2);
            }
            Glyph(0,Mid,Top+44,19,Gold);
            Text(TEXT("P R I S T O N"),Mid,Top+112,3.95f,Ivory,Width-5,.5);
            Text(TEXT("S U N W E L L"),Mid,Top+156,1.36*T,Gold,Width-30,.5);
        }
        else
        {
            Panel(X-20,Top,Width+40,Height);
            Glyph(10,X+22,Top+44,18,Gold);
            Text(TEXT("Paused"),X+68,Top+44,2.03*T,Ivory,Width-75);
        }
        float V=Top+Rise;
        auto Entry=[&](const TCHAR* Label,O Op,int Symbol)
        {
            Button(Label,X,V,Width,Step-7,Op,0,Op==O::Play,true,Symbol);
            V+=Step;
        };
        Entry(Title?TEXT("Play"):TEXT("Resume"),O::Play,0);
        if(!Title && Free)
        {
            Entry(TEXT("Area map"),O::Chart,9);
            Entry(TEXT("Traveller’s bag"),O::Bag,12);
            if(P.InVale()) Entry(TEXT("Field guide"),O::Guide,7);
            if(Class) Entry(TEXT("Classes"),O::Classes,2);
        }
        Entry(TEXT("Settings"),O::Options,13);
        Entry(TEXT("Controls & help"),O::Help,7);
        Entry(TEXT("Quit"),O::Quit,1);
        return;
    }
    if(!Full)
    {
        const bool Quit=U.Page==Page::Quit;
        const float D=FMath::Min(810+250*(T-1),W-60),X=(W-D)*.5,V=Y*.5-200;
        Panel(X,V,D,400);
        Text(Quit?TEXT("Leave Priston?"):TEXT("Keep this display?"),X+32,V+57,2*T,Gold,D-64);
        const int Left=Quit?0:FMath::Max(1,FMath::CeilToInt(U.RevertTime-FPlatformTime::Seconds()));
        Copy(Quit?FString(TEXT("Quitting clears your bag, coins, class, lesson and hunt progress. The calendar and settings stay on this device.")):
            FString::Printf(TEXT("Returning to your previous display in %d %s."),Left,Left==1?TEXT("second"):TEXT("seconds")),X+32,V+110,D-64,164,Ivory);
        Button(Quit?TEXT("Stay"):TEXT("Revert"),X+32,V+300,D*.5-37,78,O::Back,0,true);
        Button(Quit?TEXT("Quit game"):TEXT("Keep"),X+D*.5+5,V+300,D*.5-37,78,Quit?O::Exit:O::Keep);
        return;
    }

    const float Width=FMath::Min(W-60,984+280*(T-1)),Height=FMath::Min(Y-42,633+95*(T-1));
    const float X=(W-Width)*.5,V=(Y-Height)*.5,L=X+26,R=X+Width-26,A=R-L;
    U.Panel=Box(X,V,Width,Height);
    Panel(X,V,Width,Height);
    const bool Help=U.Page==Page::Help;
    Text(Help?TEXT("Controls & help"):TEXT("Settings"),L,V+44,1.95f*T,Gold,A*.66);
    Button(TEXT("Back"),R-175,V+14,175,58,O::Back);
    const float Top=V+100+Row,Base=V+Height-24;
    const TCHAR* Topics[]={TEXT("Travel"),TEXT("Town"),TEXT("Hunting"),TEXT("Menus")};
    const TCHAR* Settings[]={TEXT("Graphics"),TEXT("Audio"),TEXT("Interface"),TEXT("Access")};
    for(int J=0;J<4;++J)
        Button(Help?Topics[J]:Settings[J],L+J*A*.25,V+82,A*.25-5,Row,O::Section,J,J==U.Section);
    if(Help)
    {
        static const TCHAR* Guide[][6][2]={
          {{TEXT("Click ground"),TEXT("Follow a path. Hold to steer, release to stop.")},{TEXT("Right drag"),TEXT("Orbit and tilt. A / D turn, W / S tilt.")},
           {TEXT("Scroll"),TEXT("Zoom with a wheel or trackpad.")},{TEXT("Shift"),TEXT("Hold to walk. Release to run.")},
           {TEXT("E / Space"),TEXT("Toggle sprint or hold Space. Rest to refill stamina.")},{TEXT("L / Tab"),TEXT("Show routes or change compass range.")}},
          {{TEXT("Click a name"),TEXT("Approach and speak. Hear again repeats the greeting.")},{TEXT("I / V"),TEXT("Use supplies or equip gear. Find shops from the bag.")},
           {TEXT("Q"),TEXT("Find Anselm. After the lesson, mark a path for 1 mana.")},{TEXT("1 / 2 / 3"),TEXT("Use life, mana or vigour. Mana needs the lesson.")},
           {TEXT("C"),TEXT("Try 1–6. Space previews. Enter saves your class.")},{TEXT("Windbell"),TEXT("Walk to the west cart. Choose Enter to cross.")}},
          {{TEXT("B"),TEXT("Check the field guide, drops and hunt earnings.")},{TEXT("Click"),TEXT("Select a creature to hunt or a plant to gather.")},
           {TEXT("Q"),TEXT("Starfall hits up to five active pack members within 4 m.")},{TEXT("Escape"),TEXT("Leave a solo fight. Run out of a pack clearing to escape.")},
           {TEXT("Bell Road"),TEXT("Heal between fights. East Bell leads back to town.")},{TEXT("M / K"),TEXT("Toggle music or Vale footsteps.")}},
          {{TEXT("P / Esc"),TEXT("Pause or go back. Esc cancels a route before pausing.")},{TEXT("Tab / Enter"),TEXT("Move focus and activate. Shift + Tab goes back.")},
           {TEXT("J"),TEXT("Area map. Drag or use W A S D. Scroll or + / − to zoom.")},{TEXT("Home"),TEXT("Centre the map on you. Pick a pin, then Walk.")},
           {TEXT("G"),TEXT("Graphics, sound and access. Use arrows to adjust.")},{TEXT("F1"),TEXT("Open help. Quitting clears this play session.")}}};
        const float Pitch=(Base-Top)/6;
        for(int J=0;J<6;++J)
        {
            const auto& Pair=Guide[U.Section][J];
            const float Y0=Top+Pitch*J;
            if(!(J%2)) Rect(L,Y0,A,Pitch,Deep);
            Text(Pair[0],L+14,Y0+Pitch*.5,Body,Gold,A*.235);
            Copy(Pair[1],L+A*.263,Y0+6,A*.72,Pitch-7,Ivory);
        }
        return;
    }
    const float Pitch=(Base-Row-Top-20)/4;
    bool Saved=Opt.Saved && P.GraphicsSaved();
    if(U.Section==1)
    {
        auto Control=[&](int Key,int J,const FString& Name,const FString& Value)
        {
            const float Step=Pitch*.97f,X0=L+(J%2)*A*.5f,Y0=Top+(J/2)*Step;
            Button(TEXT(""),X0,Y0,A*.5f-5,Step-6,O::Option,Key);
            Text(Name,X0+14,Y0+Step*.46,Body,Ivory,A*.29);
            Text(TEXT("‹ ")+Value+TEXT(" ›"),X0+A*.5-18,Y0+Step*.46,Body,Gold,A*.16,1);
        };
#if __has_include("PristonAudio.h")
        auto* Audio=P.GetGameInstance()->GetSubsystem<UPristonAudio>();
        Saved&=Audio->Saved;
        const TCHAR* Mix[]={TEXT("Master"),TEXT("Music"),TEXT("Environment"),TEXT("Effects"),TEXT("Footsteps"),TEXT("Dialogue"),TEXT("Interface")};
        for(int J=0;J<UPristonAudio::Count;++J)
        {
            const bool MutedNow=(J==UPristonAudio::Music && Hunt.Muted) || (P.InVale() && J==UPristonAudio::Footsteps && !Hunt.Footsteps);
            const FString Name=FString(Mix[J])+(MutedNow?J==UPristonAudio::Music?TEXT(" · M off"):TEXT(" · K off"):TEXT(""));
            Control(20+J,J,Name,FString::Printf(TEXT("%d%%"),FMath::RoundToInt(Audio->GetLevel(J)*100.f)));
        }
        Control(27,7,TEXT("Quiet dynamics"),Audio->ReducedDynamics?TEXT("On"):TEXT("Off"));
#else
        Control(0,0,TEXT("Music   ·   M"),Hunt.Muted?TEXT("Off"):TEXT("On"));
        if(P.InVale()) Control(3,1,TEXT("Footsteps   ·   K"),Hunt.Footsteps?TEXT("On"):TEXT("Off"));
#endif
    }
    else if(U.Section==0)
    {
        for(int J=0;J<PristonGraphics::Count;++J)
        {
            const auto& Preset=PristonGraphics::Profiles[J];
            const float B=Top+Pitch*J;
            const bool Current=P.GraphicsChoice()==J;
            H.ProfileBounds[J]=Button(TEXT(""),L,B,A,Pitch-7,O::Legacy,0,Current);
            if(Current) Glyph(8,L+30,B+Pitch*.45,13,Mint);
            Text(Preset.Name,L+60,B+Pitch*.45,Body,Gold,A*.2);
            Text(Preset.Description,L+A*.275,B+Pitch*.45,Body,Ivory,A*.54);
            Text(FString::Printf(TEXT("%d%%"),Preset.Scale),R-20,B+Pitch*.45,Body,Mint,A*.15,1);
        }
        const auto* Client=H.GetWorld()->GetGameViewport();
        if(!P.bTour && H.GetWorld()->WorldType==EWorldType::Game && Client && Client->Viewport &&
            GEngine->GetGameUserSettings() && FPlatformProperties::SupportsWindowedMode())
            Button(Client->Viewport->GetWindowMode()==EWindowMode::Windowed?TEXT("Switch to full screen"):TEXT("Switch to window"),L,Top+3*Pitch,A,Pitch-7,O::Display);
    }
    else
    {
        const TCHAR* Names[]={TEXT("Music"),TEXT("Effects & ambience"),TEXT("Speech"),TEXT("Vale footsteps"),TEXT("Text size"),
            TEXT("Subtitle size"),TEXT("HUD size"),TEXT("High contrast"),TEXT("Reduced motion"),TEXT("Tips"),TEXT("Show routes")};
        const int Values[]={0,0,0,0,Opt.Text,Opt.Captions,Opt.Scale,Opt.Contrast,Opt.Still,Opt.Tips,Opt.Routes};
        const int First=U.Section==2?4:7;
        for(int J=First;J<(First==4?7:First+4);++J)
        {
            const float Y0=Top+(J-First)*Pitch;
            const FString Value=(J==3 || J>=7)?(Values[J]?TEXT("On"):TEXT("Off")):FString::Printf(TEXT("%d%%"),Values[J]);
            Button(TEXT(""),L,Y0,A,Pitch-7,O::Option,J);
            Text(Names[J],L+24,Y0+Pitch*.45,Body,Ivory,A*.63);
            Text(TEXT("‹    ")+Value+TEXT("    ›"),R-22,Y0+Pitch*.45,Body,Gold,A*.3,1);
        }
    }
    Button(TEXT("Reset defaults"),L,Base-Row,A*.37,Row,O::Reset);
    Text(Saved?TEXT("Applied on this device"):TEXT("Couldn’t save · active until quit"),R,Base-Row*.5,Body,Saved?Muted:Warn,A*.59,1);
}
