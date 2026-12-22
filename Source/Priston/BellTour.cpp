#include "MarketPlay.h"
#if UE_BUILD_DEVELOPMENT
#include "Windbell.h"
#include "Mage.h"
#include "TownFigure.h"
#include "SunwellCast.h"
#include "CivicSquare.h"
#include "Engine/GameInstance.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Serialization/MemoryReader.h"
#include "Serialization/MemoryWriter.h"
#include "UnrealClient.h"
#include "PristonFoley.h"

#include "BellProof.inl"

namespace
{
bool CheckBell()
{
    using namespace SunBell;
    auto Fixture=[](int N)
    {
        FState B;
        B.Level=7; B.HP=128; B.Den=1;
        for(int I=0;I<N;++I)
            B.Contacts.Add({I,5000,5000,FVector(170+I*25.,0,0).RotateAngleAxis(60*I,FVector::UpVector)});
        return B;
    };
    for(int N=0;N<=7;++N)
    {
        auto B=Fixture(N);
        B.Selected=N-1;
        B.Request(DivineRays,{});
        B.Advance(.01);
        B.Advance(.50);
        if(B.Hits || B.MP!=100) return false;
        B.Advance(.01);
        if(B.Hits!=FMath::Min(N,6) || B.Credits!=int(N>0) || B.MP!=(N?88:100)) return false;
        if(N && (B.Events[0].Victim!=N-1 || B.Events[0].Damage!=43)) return false;
        if(N>=4 && B.Find(3)->HP==5000) return false;
    }
    auto B=Fixture(3);
    B.Profile.Skills[0].Practice=99;
    B.Contacts[0].Visible=false; B.Contacts[1].Feet.Z=260;
    B.Request(0,{}); B.Advance(.02); B.Cancel(); B.Advance(.7);
    if(B.Credits || B.MP!=100) return false;
    B.Request(0,{}); B.Advance(.02); B.Contacts[2].HP=0; B.Advance(.55);
    if(B.Hits || B.MP!=100) return false;
    B.Contacts[2].HP=5000;
    B.Safe=true; B.Request(0,{}); B.Advance(.1);
    if(B.BusyNow()) return false;
    B.Safe=false; B.Request(0,{}); B.Advance(.01); B.Advance(.51);
    if(B.Hits!=1 || B.Credits!=1 || B.Profile.Skills[0].Practice!=100 || B.MP!=98) return false;
    if(!B.Profile.Improve(0,4) || B.Profile.Improve(1,4) || !B.Profile.Equip(4,1,7)) return false;
    B.Profile.Refund();
    TArray<uint8> Bytes;
    FMemoryWriter W(Bytes); B.Profile.Serialize(W);
    FMemoryReader R(Bytes); FProfile Copy; Copy.Serialize(R);
    if(R.IsError() || Copy.Slots[1]!=4 || Copy.Skills[0].Practice!=100 || Copy.Skills[0].Rank!=1) return false;
    for(bool Original:{false,true})
    {
        FProfile Source=Copy;
        Source.Auto=false; Source.Path=2; Source.AlternateKeys=true;
        Source.Skills[1].Rank=3; Source.Skills[1].Lesson=true;
        TArray<uint8> Old;
        FMemoryWriter Writer(Old);
        Source.Serialize(Writer);
        Writer.Seek(2*sizeof(int32)); Writer<<Original;
        FMemoryReader Reader(Old);
        FProfile Restored;
        Restored.Wand=false;
        Restored.Serialize(Reader);
        if(!Restored.Wand || Reader.IsError() || Reader.Tell()!=Old.Num()) return false;
        Writer.Seek(2*sizeof(int32)); bool Expected=true; Writer<<Expected;
        TArray<uint8> New;
        FMemoryWriter Saved(New);
        Restored.Serialize(Saved);
        if(Old!=New || Restored.Equip(ClearSpirit,1,100) || Restored.Equip(HighTempest,1,100)) return false;
        UE_LOG(LogTemp,Display,TEXT("WAND_IMPORT original=%d bytes=%d all fields preserved"),int(Original),New.Num());
    }
    for(int P=0;P<=100;++P)
    {
        FStudy S; S.Practice=P;
        if(!FMath::IsNearlyEqual(S.Interval(0),3.72-.0282*P,1e-6) || S.Cost(0)!=FMath::CeilToInt((1200-11*P)/100.)) return false;
    }
    for(int Level:{1,2,3,4,5,7})
    for(int Id=0;Id<=Bellfall;++Id)
    {
        auto C=Fixture(1);
        C.Level=Level; C.HP=Windbell::Life(Level)-10; C.Ally=10; C.AllyMax=100;
        C.Sun=3; C.Expire=12;
        if(C.Request(Id,C.Contacts[0].Feet)!=(Level>=Info(Id).Level)) return false;
        if(Level<Info(Id).Level) continue;
        for(int J=0;J<180;++J)
        {
            if(Id==PilgrimsGrace && J==45) C.Request(0,{});
            C.Advance(1./60);
        }
        const int Scale=Id==DivineRays?200:Id==Sunlance?340:Id==Frostwake?90:Id==Bellfall?220:200;
        const int ExpectedDamage=Windbell::Strength(Level)*Scale/100+(Id==Bellfall?Windbell::Strength(Level):0);
        if(5000-C.Contacts[0].HP!=ExpectedDamage || C.Spends!=1) return false;
        if(C.Profile.Skills[Id].Practice!=1 || (Id==PilgrimsGrace && C.Ally!=13) ||
           (Id==Frostwake && !C.Status.FindChecked(0).Protected) || (Id==Bellfall && C.Hits!=2)) return false;
        UE_LOG(LogTemp,Display,TEXT("BELL_CASE level=%d id=%d damage=%d hit=%d credit=1"),Level,Id,5000-C.Contacts[0].HP,C.Hits);
    }
    for(int Hz:{30,60,120}) for(int Mode=0;Mode<3;++Mode)
    {
        auto C=Fixture(1);
        C.Level=2; C.HP=Windbell::Life(C.Level);
        C.Contacts[0].HP=C.Contacts[0].MaxHP=100000;
        C.MP=10; C.Profile.Auto=false;
        C.Profile.Skills[0].Practice=C.Profile.Skills[1].Practice=100;
        double Min=10,Gap=0,Prior=-1,Expected=0;
        for(int F=0;F<60*Hz;++F)
        {
            if(!F || (Mode==2 && C.Busy-C.Time<=.12 && C.Queue.Id<0))
                if(!C.Request(Mode==2?C.Starts%2:Mode,C.Contacts[0].Feet,Mode!=2)) return false;
            const int N=C.Starts;
            C.Advance(1./Hz);
            if(N!=C.Starts)
            {
                if(Prior>=0) Gap=FMath::Max(Gap,C.Time-Prior-Expected);
                Prior=C.Time; Expected=Info(C.Pose.Id).Action*.001;
            }
            Min=FMath::Min(Min,C.MP);
        }
        UE_LOG(LogTemp,Display,TEXT("BELL_LOOP hz=%d rotation=%d start=10 end=%.3f min=%.3f casts=%d hits=%d grants=%d spends=%d excess_ms=%.3f basics=%d"),
            Hz,Mode,C.MP,Min,C.Starts,C.Hits,C.Grants,C.Spends,Gap*1000,C.Basics);
        if(C.Hits!=(Mode==0?67:Mode==1?87:75) || C.Hits!=C.Credits || C.Basics || C.MP<10 || C.Spends<16 || Gap>1./Hz+.00001) return false;
        C.StopInput(); C.Advance(1);
        const int N=C.Starts; C.Advance(1);
        if(C.Starts!=N) return false;
    }
    return true;
}
}

struct FBellRun
{
    int HP=0,XP=0,Wins=0;
    int W=0,H=0,Frames=0,Written=0,Fps=0;
    double Last=0,Minimum=10,Prior=-1,Expected=0,Worst=0;
    int Mode=0,Counted=0;
    FPristonFoley Foley;
    bool bRayCharging=false,bStormCharging=false;
    TUniquePtr<FArchive> Video,Audio;
    TWeakObjectPtr<UWindbellHunt> Session;
    void Frame(int32 X,int32 Y,const TArray<FColor>& Pixels)
    {
        if(X!=W || Y!=H) return;
        Video->Serialize(const_cast<FColor*>(Pixels.GetData()),int64(X)*Y*4);
        if(!Session.IsValid()) return;
        const auto& B=Session->Caster();
        // Read post-update impacts from the same game frame as the pixels.
        // Render only effects. The film never includes music or microphone audio.
        using namespace SunBell;
        using Q=EPristonCue;
        const bool Charging=B.Lift.Id==DivineRays;
        if(Charging!=bRayCharging)
        {
            Foley.Play({Charging?Q::RayGather:Q::RayStop});
            bRayCharging=Charging;
            UE_LOG(LogTemp,Display,TEXT("CHARGE_MIX frame=%d on=%d"),Written,int(Charging));
        }
        const bool StormWind=B.Lift.Id==HighTempest;
        if(StormWind!=bStormCharging)
        {
            Foley.Play({StormWind?Q::StormGather:Q::StormBreak});
            bStormCharging=StormWind;
        }
        TSet<int> Heard;
        for(const auto& E:B.Events) if(E.Time>Last && !Heard.Contains(E.Serial))
        {
            Heard.Add(E.Serial);
            int N=0;
            for(const auto& A:B.Events) if(A.Serial==E.Serial && A.Time==E.Time) ++N;
            const bool Frost=E.Id==Frostwake || E.Id==WinterCourt || E.Id==WhiteSquall || E.Id==LongWinter;
            const auto Cue=E.Id==DivineRays?Q::RayContact:E.Id==HighTempest?Q::StormClap:Frost?Q::Ice:E.Id==PilgrimsGrace?Q::Mend:
                E.Id==Bellfall || E.Id==StormRelay?Q::Toll:E.Id==Hush?Q::Clamp:E.Id==Sunbrand?Q::Brand:
                E.Id==DawnOrbit?Q::Orbit:E.Id==LastLight?Q::FinalRay:E.Id==NoondayRay?Q::Beam:E.Id==Bellbolt?Q::Impact:Q::Lance;
            Foley.Play({Cue,E.Id==Bellbolt?3:E.Id==HighTempest?N+16*E.Pulse+64*int(E.Charged):N});
            UE_LOG(LogTemp,Display,TEXT("WAND_MIX frame=%d id=%d serial=%d victims=%d"),Written,E.Id,E.Serial,N);
        }
        if(B.Pose.Id>=0 && B.Pose.Id!=DivineRays && B.Pose.Id!=HighTempest && B.Pose.Start>=Last && B.Time>Last) Foley.Play({EPristonCue::Intake});
        Last=B.Time;
        for(int I=0;I<24000/Fps;++I)
        {
            float Mix[FPristonFoley::Buses][2]{};
            Foley.Sample(Mix);
            for(float Sample:Mix[FPristonFoley::Action])
            {
                int16 Value=int16(FMath::Clamp(Sample,-1.f,1.f)*30000);
                Audio->Serialize(&Value,2);
            }
        }
        ++Written;
    }
    void Record(const SunBell::FState&)
    {
        ++Frames;
        FScreenshotRequest::RequestScreenshot(false);
    }
};

void AMarketController::ClericTour(float Dt)
{
    using namespace SunBell;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto* Player=CastChecked<ATraveler>(GetPawn());
    auto* Body=CastChecked<UMageMesh>(Player->GetMesh());
    auto& B=Hunt->BellCast;
    auto* UI=CastChecked<AMarketHUD>(GetHUD());
    constexpr bool Wand=true;
    const bool Levels=FParse::Param(FCommandLine::Get(),TEXT("BellLevels"));
    const bool Film=FParse::Param(FCommandLine::Get(),TEXT("BellFilm"));
    const bool Loop=FParse::Param(FCommandLine::Get(),TEXT("BellSustain"));
    auto Fail=[&](const TCHAR* Why)
    {
        UE_LOG(LogTemp,Error,TEXT("PristonTour FAIL Cleric %d %s den=%d hp=%d hits=%d target=%d reason=%s"),Stage,Why,B.Den,Hunt->HP,B.Hits,Hunt->Target,*B.Reason);
        bTour=false; FPlatformMisc::RequestExitWithStatus(false,1);
    };
    auto Next=[&]{ UE_LOG(LogTemp,Display,TEXT("BELL_STAGE %d t=%.3f hp=%d mp=%.1f wins=%d hits=%d sun=%d xp=%d"),
        Stage,Elapsed,Hunt->HP,B.MP,Hunt->Wins,B.Hits,B.Sun,Hunt->XP); ++Stage; Elapsed=0; };
    auto Shot=[&](const TCHAR* Name){ if(bCapture && !Film) FScreenshotRequest::RequestScreenshot(FString(Name)+TEXT(".png"),true,false); };
    auto Place=[&](FVector P)
    {
        ClearRoute();
        Player->GetCharacterMovement()->StopMovementImmediately();
        Player->SetActorLocation(FVector(P.X,P.Y,Windbell::Height(P.X,P.Y)+96),false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto Cursor=[&](FVector P){ FVector2D Pixel; if(ProjectWorldLocationToScreen(P,Pixel)) TestCursor=Pixel; };
    auto Key=[&](FKey K){BellInput(K,IE_Pressed); BellInput(K,IE_Released);};
    Elapsed+=Dt;
    if(Elapsed>170) { Fail(TEXT("timeout")); return; }
    if(!Stage && Elapsed<1.2) return;
    if(!bInVale)
    {
        switch(Stage)
        {
        case 0:
            if(!BellProof(Wand)) { Fail(TEXT("unlock suite")); return; }
            if(!CheckBell()) { Fail(TEXT("rules")); return; }
            OpenClasses(); ClassKey(EKeys::Four); ClassKey(EKeys::Enter);
            if(PlayerLook()!=3) { Fail(TEXT("class")); return; }
            SpellCommand(40);
            SpellCommand(41); // A stale input from the previous spellbook must do nothing.
            if(!Body->GetSkeletalMeshAsset() || Body->GetSkeletalMeshAsset()->GetName()!=TEXT("SK_Varinha"))
                { Fail(TEXT("wand rig")); return; }
            if(B.Profile.Wand!=Wand || !Body->DoesSocketExist(TEXT("focus_tip"))) { Fail(TEXT("focus")); return; }
            if(Levels)
            {
                const auto Court=CivicSquare::University.Landing();
                Player->SetActorLocation(Court+FVector(0,0,94),false,nullptr,ETeleportType::TeleportPhysics);
                Player->Orbit(-90-Player->Heading(),-39-Player->Tilt());
                Player->Zoom((Player->Distance()-770.f)/95.f);
                bRoutes=false;
                bUniversity=true;
                for(int J=0;J<Count-1;++J)
                {
                    bUniversity=false;
                    SpellCommand(71);
                    bUniversity=true;
                }
                if(Hunt->Level!=100) { Fail(TEXT("presets")); return; }
                PageSpell=0; Stage=50; Elapsed=0; break;
            }
            Next(); break;
        case 50:
        {
            if(Elapsed<.25) return;
            const auto& D=Info(PageSpell);
            if(bCapture && Elapsed-Dt<.25) FScreenshotRequest::RequestScreenshot(
                FString::Printf(TEXT("Spell%02d.png"),D.Level),true,false);
            if(Elapsed<.38) return;
            if(D.Kind>=Passive)
            {
                if(PageSpell==TheGreatBell)
                {
                    for(int I=0;I<3;++I) { SpellCommand(60+I); if(B.Profile.Path!=I) { Fail(TEXT("engraving")); return; } }
                    int W,H; GetViewportSize(W,H);
                    UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d all 20 unlocks and 15 practicals wand=%d"),W,H,int(Wand));
                    bTour=false; FPlatformMisc::RequestExit(false); return;
                }
                ++PageSpell; Elapsed=0; return;
            }
            SpellCommand(45);
            if(Hunt->Exercise!=PageSpell) { Fail(TEXT("start practical")); return; }
            Stage=51; Elapsed=0; break;
        }
        case 51:
        {
            if(Elapsed<.25) return;
            auto& Practice=Hunt->Practice;
            const auto& D=Info(PageSpell);
            if(!Practice.Starts || (PageSpell==DivineRays && Hunt->LessonStep==1 && !Practice.BusyNow()))
                BellInput(EKeys::Q,IE_Pressed);
            if(bCapture && Elapsed>=.25+D.Lift*.001+.055 && Elapsed-Dt<.25+D.Lift*.001+.055)
                FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Practical%02d.png"),D.Level),true,false);
            if(Elapsed>7) { Fail(D.Name); return; }
            if(Hunt->LessonStep<3 || Practice.BusyNow() || !Practice.Pending.IsEmpty() || Elapsed<1) return;
            if(Hunt->Wins || Hunt->XP || B.Profile.Skills[PageSpell].Practice!=10) { Fail(TEXT("exercise credit")); return; }
            UE_LOG(LogTemp,Display,TEXT("BELL_PRACTICAL %d %s wand=%d starts=%d hits=%d"),D.Level,D.Name,int(Wand),Practice.Starts,Practice.Hits);
            Key(EKeys::Escape);
            ++PageSpell; Stage=50; Elapsed=0; break;
        }
        case 1:
            if(Elapsed<.6) return;
            if(Elapsed<.8) { if(Elapsed<.64) Shot(TEXT("BellBook")); return; }
            AtlasBack();
            if(Film || Loop || FParse::Param(FCommandLine::Get(),TEXT("BellQuick")))
            { Player->SetActorLocation(Windbell::Cart+FVector(200,0,96)); CrossBoundary(); return; }
            GoTo(CivicSquare::University.Landing(),false); Next(); break;
        case 2:
            if(!InDialogue())
            {
                if(!Path.IsEmpty() || bApproaching) return;
                if(FVector::Dist2D(Player->GetActorLocation(),CivicSquare::University.Landing())>550)
                {
                    GoTo(CivicSquare::University.Landing(),false);
                    return;
                }
                for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
                    if(SunwellCast::At(It->ResidentIndex).Service==SunwellCast::EService::Lesson) { Meet(*It); return; }
                Fail(TEXT("Anselm")); return;
            }
            if(!UI->LessonButton(EWaylightAction::Train).IsSet()) return;
            Shot(TEXT("BellAnselm"));
            Stage=20; Elapsed=0; break;
        case 20:
            if(Elapsed<.6) return;
            B.MP=0; TestCursor=UI->LessonButton(EWaylightAction::Train); Click(); Stage=3; Elapsed=0; break;
        case 3: case 5:
            if(Elapsed<.4) return;
            if(Atlas.Page!=EAtlasPage::Spells || !bUniversity) { Fail(TEXT("training")); return; }
            B.MP=0; SpellCommand(45); Next(); break;
        case 4: case 6:
            if(Elapsed<.6) return;
            if(Hunt->Practice.Starts==0) Key(EKeys::Q);
            if(Hunt->LessonStep==1 && !Hunt->Practice.BusyNow()) BellInput(EKeys::Q,IE_Pressed);
            if(Hunt->Practice.Hits>=3 && Hunt->Practice.Hits<6 && Elapsed<1.16) Shot(TEXT("BellPractical"));
            if(Hunt->LessonStep<3) return;
            if(B.MP || Hunt->Practice.Hits<9 || B.Profile.Skills[0].Practice!=10 || Hunt->Wins ||
                GetGameInstance()->GetSubsystem<UWaylightSession>()->Learned()) { Fail(TEXT("lesson isolation")); return; }
            Key(EKeys::Escape); Next(); break;
        case 7:
            AtlasBack(); GoTo(Windbell::Cart,false); Next(); break;
        case 8:
            if(FVector::Dist2D(Player->GetActorLocation(),Windbell::Cart)<455) CrossBoundary();
            else if(Path.IsEmpty()) GoTo(Windbell::Cart,false);
            break;
        }
        return;
    }
    if(!BellRun)
    {
        BellRun=MakeShared<FBellRun>();
        GetViewportSize(BellRun->W,BellRun->H);
        if(PlayerLook()!=3 || B.Profile.Wand!=Wand || !PristonGraphics::Matches(Graphics)) { Fail(TEXT("travel")); return; }
        UE_LOG(LogTemp,Display,TEXT("BELL_VIEW %dx%d focus=%s preset=%d scale=%d"),BellRun->W,BellRun->H,
            TEXT("wand"),Graphics,PristonGraphics::Profiles[Graphics].Scale);
        if(Film)
        {
            BellRun->Session=Hunt;
            BellRun->Fps=FMath::RoundToInt(1.f/Dt);
            const auto Base=FPaths::ProjectSavedDir()/TEXT("Cleric");
            BellRun->Video.Reset(IFileManager::Get().CreateFileWriter(*(Base+TEXT(".bgra"))));
            BellRun->Audio.Reset(IFileManager::Get().CreateFileWriter(*(Base+TEXT(".pcm"))));
            if(!BellRun->Audio || !BellRun->Video) { Fail(TEXT("film")); return; }
            UGameViewportClient::OnScreenshotCaptured().AddSP(BellRun.ToSharedRef(),&FBellRun::Frame);
        }
    }
    auto& S=*BellRun;
    auto Finish=[&]
    {
        if(Film)
        {
            UGameViewportClient::OnScreenshotCaptured().RemoveAll(&S);
            S.Video.Reset(); S.Audio.Reset();
            if(S.Frames!=S.Written) { Fail(TEXT("readback")); return; }
        }
        UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d Cleric wand=%d hits=%d wins=%d frames=%d"),S.W,S.H,int(Wand),B.Hits,Hunt->Wins,S.Written);
        bTour=false; FPlatformMisc::RequestExit(false);
    };
#include "WandLab.inl"
#include "WandBook.inl"
#include "WandHunt.inl"
#include "BellBalance.inl"
    if(Film && Stage>0 && Stage<10) S.Record(B);
    if(Stage==11)
    {
        if(S.Counted!=B.Starts)
        {
            if(S.Prior>=0) S.Worst=FMath::Max(S.Worst,B.Time-S.Prior-S.Expected);
            S.Prior=B.Time;
            S.Expected=Info(B.Pose.Id).Action*.001;
            S.Counted=B.Starts;
        }
        S.Minimum=FMath::Min(S.Minimum,B.MP);
        if(B.Time>=60.-1e-5)
        {
            UE_LOG(LogTemp,Display,TEXT("BELL_SUSTAIN wand=%d mode=%d seconds=%.5f level=%d start=10 end=%.3f min=%.3f starts=%d hits=%d grants=%d spends=%d gap_ms=%.3f basics=%d rewards=%d"),
                int(Wand),S.Mode,B.Time,Hunt->Level,B.MP,S.Minimum,B.Starts,B.Hits,B.Grants,B.Spends,S.Worst*1000,B.Basics,Hunt->Wins-1);
            if(B.Hits!=(S.Mode==0?67:S.Mode==1?87:75) || B.MP<10 || B.Basics || B.Grants<48 || B.Spends<16 || S.Worst>Dt+.00001 ||
               B.Hits!=B.Credits || Hunt->Wins!=1 || Hunt->XP!=9) { Fail(TEXT("sustain")); return; }
            B.StopInput();
            if(FParse::Param(FCommandLine::Get(),TEXT("WandMinute"))) { Finish(); return; }
            if(++S.Mode==3) { Finish(); return; }
            Stage=10;
        }
        else
        {
            if(S.Mode==2 && B.Busy-B.Time<=.12 && B.Queue.Id<0)
                B.Request(B.Starts%2,B.Contacts[0].Feet);
            if(Film && (B.Time<4.5 || FParse::Param(FCommandLine::Get(),TEXT("WandMinute")))) S.Record(B);
            if(B.Time>2.36 && B.Time<2.4) Shot(TEXT("BellRhythm"));
            return;
        }
    }
    switch(Stage)
    {
    case 0:
        Place(Windbell::Sites()[0].P+FVector(565,0,0));
        Player->Zoom((Player->Distance()-980.f)/95.f);
        Player->Orbit(180-Player->Heading(),-32-Player->Tilt());
        bRoutes=false;
        Hunt->Level=Loop?2:1; Hunt->HP=Windbell::Life(Hunt->Level);
        if(Loop)
        {
            B.Profile.Skills[0].Practice=B.Profile.Skills[1].Practice=100;
            B.Profile.Auto=false;
        }
        Next(); break;
    case 1:
        if(Elapsed<.5) return;
        ChooseSite(0);
        if(Hunt->Target!=0)
        {
            if(Elapsed>5) Fail(TEXT("Pear Rows target"));
            return;
        }
        Next(); break;
    case 2:
        if(Elapsed>8) { Fail(TEXT("Pear Rows stalled")); return; }
        if(Loop)
        {
            if(Hunt->Solo<0 && !Hunt->Wins) return;
            if(B.Starts==0 && B.Queue.Id<0)
            {
                if(FVector::Dist2D(B.Feet,Hunt->Position(0))>435) return;
                BellInput(EKeys::Q,IE_Pressed);
            }
            if(Hunt->Wins<1) return;
            if(B.Basics || B.Hits!=2) { Fail(TEXT("trained kill")); return; }
            if(Elapsed<4) return;
            if(B.Held.Id>=0 || B.Starts!=2) { Fail(TEXT("repeat stop")); return; }
            Stage=10; break;
        }
        if(!Hunt->Wins) return;
        if(B.Sun!=3 || B.Basics!=3 || Hunt->XP!=9) { Fail(TEXT("Pear Rows")); return; }
        Shot(TEXT("BellPear"));
        Hunt->Level=2; Hunt->HP=Windbell::Life(2);
        B.Profile.Auto=false; Place(Windbell::Sites()[3].P+FVector(370,0,0));
        ChooseSite(3); Next(); break;
    case 3:
        if(Elapsed<.61) return;
        if(Hunt->Solo!=3)
        {
            if(Elapsed>4) { Fail(TEXT("Thornshot engagement")); return; }
            ChooseSite(3);
            return;
        }
        Cursor(Hunt->Position(3)+FVector(0,0,56));
        Key(EKeys::Four);
        if(B.Queue.Id!=Sunlance) { Fail(TEXT("Thornshot aim")); return; }
        Next(); break;
    case 4:
        if(B.Spends<1)
        {
            if(Elapsed>2) Fail(TEXT("Sunlance miss"));
            return;
        }
        if(B.Profile.Skills[1].Practice!=1) { Fail(TEXT("lance")); return; }
        if(Hunt->Wins!=2 || Hunt->XP!=27) { Fail(TEXT("Thornshot execute")); return; }
        if(Elapsed<1) return;
        Hunt->Level=7; Hunt->HP=Windbell::Life(7)-15;
        B.Profile.Equip(Bellfall,1,7);
        Place(Windbell::Clearings[2].Centre());
        Player->Zoom((Player->Distance()-750.f)/95.f);
        { const double View=Flag(TEXT("WandFront"))?Player->GetActorRotation().Yaw+180.:Flag(TEXT("WandBack"))?Player->GetActorRotation().Yaw:145.;
        Player->Orbit(View-Player->Heading(),-42-Player->Tilt()); }
        bRoutes=false;
        Next(); break;
    case 5:
        if(Elapsed<1.45 || Hunt->Alert!=2) return;
        if(Hunt->Packs[2].Size!=5) { Fail(TEXT("use -ValeSeed=44")); return; }
        Key(EKeys::Five); Next(); break;
    case 6:
        if(Elapsed<.65) return;
        Key(EKeys::Q); Next(); break;
    case 7:
        if(Elapsed>.32 && Elapsed<.36) Shot(TEXT("BellLift"));
        if(Elapsed>.55 && Elapsed<.59) Shot(TEXT("BellStrike"));
        if(Elapsed<1.05) return;
        if(!B.Profile.Skills[2].Practice || !B.Profile.Skills[0].Practice || !B.Contacts.Num()) { Fail(TEXT("pack and Grace")); return; }
        Cursor(B.Contacts[0].Feet+FVector(0,0,60)); Key(EKeys::Six); Next(); break;
    case 8:
        if(Elapsed<.65) return;
        if(!B.Profile.Skills[3].Practice) { Fail(TEXT("frost")); return; }
        Step(B.Feet+FVector(0,350,0)); Next(); break;
    case 9:
        if(Elapsed<.58) return;
        if(B.StepReady<=B.Time || FVector::Dist2D(B.StepFrom,Player->GetActorLocation())<220) { Fail(TEXT("step")); return; }
        Cursor(Windbell::Clearings[2].Centre()); Key(EKeys::Four); Next(); break;
    case 10:
        if(Loop)
        {
            Hunt->Projection=true;
            S.Prior=-1; S.Minimum=10; S.Counted=0; S.Worst=0; S.Last=0;
            B={}; B.Level=2; B.HP=Hunt->HP; B.MP=10; B.Den=999;
            B.Profile.Wand=Wand;
            B.Profile.Auto=false;
            B.Profile.Skills[0].Practice=B.Profile.Skills[1].Practice=100;
            B.Feet=Player->GetActorLocation()-FVector(0,0,94);
            const FVector P=B.Feet+Player->GetActorForwardVector()*300;
            B.Contacts.Add({500,100000,100000,P});
            if(!B.Request(S.Mode==1?1:0,P,S.Mode!=2)) { Fail(TEXT("start sustain")); return; }
            Next();
            break;
        }
        if(Film && Elapsed<2) S.Record(B);
        if(Elapsed>1 && Elapsed<1.04) Shot(TEXT("BellDrop"));
        if(Elapsed<2.1) return;
        if(!Loop && !B.Profile.Skills[4].Practice) { Fail(TEXT("drop")); return; }
        Finish(); break;
    }
}
#endif
