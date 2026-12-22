#include "SunwellSound.h"
#if !UE_BUILD_SHIPPING
#include "PristonAudio.h"
#include "PristonClimate.h"
#include "SunwellCast.h"
#include "MarketPlaces.h"
#include "Windbell.h"
#include "PristonRoofs.h"
#include "Sound/SoundWave.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace
{
using C=EPristonCue;
constexpr int Rate=FSunwellSound::Rate;

// Exercise exactly the same synthesis as the audio callback in a private
// development run. Output is pre-component signed 16-bit interleaved stereo.
bool PrintTake(const TCHAR* Name,int Seconds,int Stem,TFunctionRef<void(int,FSunwellMix&,FSunwellSound&)> Set,bool Menu=false)
{
    auto Source=MakeUnique<FSunwellSound>(14665);
    Source->Stem(Stem);
    TArray<int16> PCM;
    PCM.SetNumUninitialized(Rate*2*Seconds);
    int Nonzero=0,MaxGap=0,Gap=0,Jump=0,Peak=0;
    for(int J=0;J<Seconds*10;++J)
    {
        FSunwellMix Target;
        Set(J,Target,*Source);
        Source->Render(Target,PCM.GetData()+J*Rate/5,Rate/10,Menu);
    }
    for(int I=0;I<PCM.Num();I+=2)
    {
        const int Level=FMath::Max(FMath::Abs(int(PCM[I])),FMath::Abs(int(PCM[I+1])));
        Peak=FMath::Max(Peak,Level);
        if(Level>2) { ++Nonzero; Gap=0; } else MaxGap=FMath::Max(MaxGap,++Gap);
        if(I>0) Jump=FMath::Max(Jump,FMath::Abs(PCM[I]-PCM[I-2]));
    }
    UE_LOG(LogTemp,Display,TEXT("MIX_LAB %s seconds=%d peak=%d max_quiet_ms=%d jump=%d modes=%d dropped=%d"),
        Name,Seconds,Peak,MaxGap/24,Jump,Source->Foley.Peak,Source->Foley.Dropped+Source->DroppedNotes);
    return Nonzero>100 && Peak<29239 && !Source->DroppedNotes && !Source->Foley.Dropped &&
        FFileHelper::SaveArrayToFile(TArrayView<const uint8>(reinterpret_cast<const uint8*>(PCM.GetData()),PCM.Num()*2),
            *(FPaths::ProjectSavedDir()/(FString(TEXT("Priston-"))+Name+TEXT(".pcm"))));
}

// Development only. Compare target values against the same physical roof,
// water and fire positions as the running game, then print isolated audio.
bool CheckSoundSites()
{
    using M=FSunwellMix;
    auto* Sky=NewObject<UPristonCalendar>();
    Sky->Start(0.f,44,EPristonSeason::Spring,true);
    const FVector Brook(Windbell::Brook(0),0,0);
    const FVector Refuge(24420,735,100);
    auto Field=[&](FVector P,float Yaw=0.f)
    {
        return M::Vale(P,Yaw,*Sky,.54f,1.f,0,0);
    };
    auto Town=[&](FVector P,float Yaw=0.f,int Room=0)
    {
        return M::At(P,Yaw,*Sky,.54f,1.f,Room,PristonRoofs::Covered(P,false));
    };
    int Fair=0,Wet=0,Flakes=0,Days=0,Dark=0,Light=0,Twilight=0,Seasons=0;
    // Sample the automatic forecast every half hour. At season changes the
    // calendar schedules a clear interval, including in winter.
    for(int J=0;J<384;++J)
    {
        const M Square=Town(FVector(440,0,0)),Vale=Field(Brook);
        const bool Snow=Sky->Snow>0;
        const bool Rain=!Snow && Sky->Rain>0;
        if(Snow) ++Flakes; else if(Rain) ++Wet; else ++Fair;
        Days|=1<<int(Sky->SunwellDay());
        Seasons|=1<<int(Sky->Season());
        if(Square.Day==0) ++Dark;
        else if(Square.Day==1) ++Light;
        else ++Twilight;
        for(const M* Zone:{&Square,&Vale})
        {
            if((Zone->Left[M::Shower]>0)!=Rain || (Zone->Left[M::Flurry]>0)!=Snow ||
               (Zone->Right[M::Shower]>0)!=Rain || (Zone->Right[M::Flurry]>0)!=Snow)
            {
                UE_LOG(LogTemp,Error,TEXT("MIX_FORECAST sample=%d vale=%d rain=%.3f snow=%.3f drops=%.4f powder=%.4f"),
                    J,int(Zone->Wild),Sky->Rain,Sky->Snow,Zone->Left[M::Shower],Zone->Left[M::Flurry]);
                return false;
            }
            for(int B=0;B<M::Count;++B)
                if(!FMath::IsFinite(Zone->Left[B]) || !FMath::IsFinite(Zone->Right[B]) ||
                   Zone->Left[B]<0 || Zone->Right[B]<0) return false;
        }
        Sky->Advance(1.25f,1.f,true);
    }
    UE_LOG(LogTemp,Display,TEXT("MIX_CALENDAR samples=384 midnights=%lld days=%d seasons=%d daylight=%d dark=%d twilight=%d rain=%d snow=%d clear=%d"),
        (long long)Sky->SunwellDay(),Days,Seasons,Light,Dark,Twilight,Wet,Flakes,Fair);
    if(Sky->SunwellDay()!=8 || Days!=255 || Seasons!=15 || !Dark || !Light || !Twilight || !Flakes || !Wet || !Fair) return false;
    // Check the overlap policy even when this seed has no mixed front.
    Sky->Rain=.4f;
    Sky->Snow=.5f;
    for(const auto& Zone:{Town(FVector(440,0,0)),Field(Brook)})
        if(Zone.Left[M::Shower] || Zone.Right[M::Shower] || Zone.Left[M::Flurry]<=0 || Zone.Right[M::Flurry]<=0) return false;
    UE_LOG(LogTemp,Display,TEXT("MIX_FRONT snow_only=2"));
    Sky->Start(12,44,EPristonSeason::Spring,true);
    const auto Clear=Field(Refuge+FVector(0,460,0));
    int Covered=0,Open=0;
    for(int X=-440;X<=440;X+=20)
    for(int Y=-360;Y<=360;Y+=20)
    {
        const auto P=Refuge+FVector(X,Y,0);
        const bool Under=PristonRoofs::Covered(P,true);
        const auto Target=Field(P);
        if(Under) ++Covered; else ++Open;
        if((Target.Wet==0)!=Under || (Target.Left[M::Shelter]>0)!=Under ||
            (Target.Left[M::Shower]<Clear.Left[M::Shower]*.5f)!=Under) return false;
    }
    const auto Corner=Field(Refuge+FVector(315,260,0));
    const auto Outside=Field(Refuge+FVector(0,300,0));
    UE_LOG(LogTemp,Display,TEXT("MIX_CANOPY covered=%d outside=%d corner=%.5f clear=%.5f"),Covered,Open,Corner.Left[M::Shower],Outside.Left[M::Shower]);
    if(!Open || !Covered || Corner.Wet!=0 || Outside.Wet<=0) return false;
    for(int Room=1;Room<MarketPlaces::Count;++Room)
    {
        const M Hall=Town(MarketPlaces::Floor(Room),0,Room);
        if(Hall.Wet!=0 || Hall.Left[M::Hull] || Hall.Left[M::Mill] || Hall.Left[M::Portal] ||
           Hall.Left[M::Shore] || Hall.Left[M::River] || Hall.Left[M::Fountain] ||
           (Hall.Left[M::Fire]>0)!=(Room==MarketPlaces::Inn)) return false;
    }
    // Opposite bearings must swap the channels. Test both sides of the
    // listener with centimetre offsets and every five degrees of camera yaw.
    const auto Probe=[&](FVector Origin,int Bus,bool Vale)
    {
        const auto At=[&](double Y,float Yaw)
        {
            const auto Here=Origin+FVector(0,Y,0);
            return Vale?Field(Here,Yaw):Town(Here,Yaw);
        };
        const auto Centre=At(0,0),A=At(-1,0),B=At(1,0),West=At(-270,0);
        const float Jump=FMath::Abs(A.Left[Bus]-B.Left[Bus]);
        if(Centre.Left[Bus]<=0 || Centre.Left[Bus]!=Centre.Right[Bus] || Jump>.012f ||
           West.Right[Bus]<=West.Left[Bus]) return false;
        for(int K=0;K<360;K+=5)
        {
            const auto P=At(-270,K),Q=At(-270,K+180);
            if(!FMath::IsNearlyEqual(P.Left[Bus],Q.Right[Bus],.0001f) ||
               !FMath::IsNearlyEqual(P.Right[Bus],Q.Left[Bus],.0001f)) return false;
        }
        UE_LOG(LogTemp,Display,TEXT("MIX_ORBIT bus=%d x=%.1f y=%.1f headings=72 centre=%.4f jump=%.6f"),Bus,Origin.X,Origin.Y,Centre.Left[Bus],Jump);
        return true;
    };
    if(!Probe(FVector::ZeroVector,M::Fountain,false)) return false;
    for(const auto& Fire:Windbell::Camps)
        if(!Probe(FVector(Fire,0),M::Fire,true)) return false;
    const auto Left=Field(Brook-FVector(1,0,0),90),Right=Field(Brook+FVector(1,0,0),90);
    const float Crossing=FMath::Abs(Left.Left[M::River]-Right.Left[M::River]);
    if(Crossing>.01f || Left.Left[M::River]<=Left.Right[M::River] || Right.Left[M::River]>=Right.Right[M::River]) return false;
    UE_LOG(LogTemp,Display,TEXT("MIX_CROSSING jump=%.6f rooms=3"),Crossing);
    // First four seconds outside, then the exact same corner under the
    // canvas and back out. The final twelve seconds repeat in falling snow.
    if(!PrintTake(TEXT("Eaves"),24,0,[&](int J,M& Target,FSunwellSound&)
    {
        if(J==120) Sky->Start(12,44,EPristonSeason::Winter,true);
        Target=Field(Refuge+FVector(315,J%120>=40 && J%120<80?260:390,0));
        Target.SetMusicLevel(0);
    })) return false;
    if(!PrintTake(TEXT("Powder"),8,0,[&](int J,M& Target,FSunwellSound&)
    {
        const M Outdoor=J<40?Town(FVector(390,0,0)):Field(Brook);
        Target.Left[M::Flurry]=Outdoor.Left[M::Flurry];
        Target.Right[M::Flurry]=Outdoor.Right[M::Flurry];
    })) return false;
    Sky->Start(13,44,EPristonSeason::Spring,false);
    Sky->Rain=Sky->Wet=Sky->Snow=0;
    return PrintTake(TEXT("Camps"),24,0,[&](int J,M& Target,FSunwellSound&)
    {
        const int Local=J%80;
        const auto Pit=FVector(Windbell::Camps[J/80],0);
        const auto P=Pit+FVector(0,(Local-40)*38,0);
        const auto Scene=Field(P);
        Target.Left[M::Fire]=Scene.Left[M::Fire];
        Target.Right[M::Fire]=Scene.Right[M::Fire];
    });
}
}

bool FSunwellSound::Lab()
{
    if(!UPristonAudio::CheckBurst() || !CheckSoundSites()) return false;
    int Voices=0;
    for(const auto& Resident:SunwellCast::All())
        for(const TCHAR* Key:{TEXT("Day"),TEXT("Night"),TEXT("Context"),TEXT("Delivered")})
        {
            if(FCString::Strcmp(Key,TEXT("Delivered"))==0 && Resident.Role!=SunwellCast::ERole::Rowan) continue;
            auto* Wave=SunwellCast::Voice(Resident,FString(Key));
            if(!Wave || Wave->Duration<.3f) return false;
            UE_LOG(LogTemp,Display,TEXT("MIX_READING %s duration=%.3f"),*Wave->GetName(),Wave->Duration);
            ++Voices;
        }
    if(Voices!=37) return false;

    // Measure squared gain ratios with fixed random streams. Muting a bus
    // must also silence delayed taps and room tails.
    for(int Bus:{0,1,2,3,4,6})
    {
        double Result[3]{};
        for(int Level=0;Level<3;++Level)
        {
            auto Source=MakeUnique<FSunwellSound>(521);
            FSunwellMix Test;
            Test.Room=1;
            Test.Day=1;
            Test.Levels[Bus]=Level*.5f;
            if(Bus==1) Test.Left[FSunwellMix::Music]=Test.Right[FSunwellMix::Music]=.48f;
            else if(Bus==2) Test.Left[FSunwellMix::River]=Test.Right[FSunwellMix::River]=.37f;
            else Source->Dispatch({Bus==6?C::Confirm:Bus==4?C::Step:C::Forge});
            TArray<int16> PCM;
            PCM.SetNumUninitialized(Rate*2);
            Source->Render(Test,PCM.GetData(),Rate,Bus==6);
            for(int16 Sample:PCM) Result[Level]+=double(Sample)*Sample;
        }
        const double Ratio=FMath::Sqrt(Result[1]/FMath::Max(1.,Result[2]));
        UE_LOG(LogTemp,Display,TEXT("MIX_GAIN bus=%d silent=%.1f half=%.4f full=%.1f"),Bus,Result[0],Ratio,Result[2]);
        if(Result[0]!=0 || FMath::Abs(Ratio-.5)>.022 || Result[2]<=10000) return false;
    }
    // The pause-capable stream carries interface and bag sounds on
    // independent faders. Verify a muted bus cannot silence the other.
    for(C Cue:{C::Equip,C::Remove,C::Drink,C::Bread,C::Buy,C::Sell,C::Forge,
               C::Review,C::Blocked,C::Route,C::Stop,C::Tab,C::Confirm})
    {
        const bool Interface=Cue==C::Tab || Cue==C::Confirm;
        int Peak[5]{};
        for(int Pass=0;Pass<5;++Pass)
        {
            auto Source=MakeUnique<FSunwellSound>(681);
            FSunwellMix Controls;
            Controls.Levels[0]=Pass==0?0.f:1.f;
            Controls.Levels[3]=Pass==1?0.f:Pass==3?.5f:1.f;
            Controls.Levels[6]=Pass==2?0.f:Pass==3?.5f:1.f;
            Source->Dispatch({Cue});
            TArray<int16> PCM;
            PCM.SetNumUninitialized(Rate*2);
            Source->Render(Controls,PCM.GetData(),Rate,true);
            for(int16 V:PCM) Peak[Pass]=FMath::Max(Peak[Pass],FMath::Abs(int(V)));
        }
        UE_LOG(LogTemp,Display,TEXT("MIX_PAUSED cue=%d master_off=%d effects_off=%d interface_off=%d half=%d full=%d"),
            int(Cue),Peak[0],Peak[1],Peak[2],Peak[3],Peak[4]);
        if(Peak[0] || Peak[Interface?2:1] || Peak[Interface?1:2]!=Peak[4] || Peak[4]<50 ||
           FMath::Abs(2*Peak[3]-Peak[4])>1) return false;
    }
    auto* Season=NewObject<UPristonCalendar>();
    Season->Start(14,44,EPristonSeason::Spring,false);
    for(int Field=0;Field<=1;++Field) for(int Part=0;Part<=4;++Part)
    {
        const FString Name=FString::Printf(TEXT("%s-%d"),Field?TEXT("Reeds"):TEXT("Lanterns"),Part);
        if(!PrintTake(*Name,Part?54:600,Part,[&](int J,FSunwellMix& M,FSunwellSound&)
        {
            M.Wild=Field!=0;
            M.Levels[2]=0; // Exclude room details, birds and brush from the score exports.
            M.Day=J<2100?1.f:J<2800?1-(J-2100)/700.f:J<4300?0.f:FMath::Min(1.f,(J-4300)/560.f);
            M.Warm=J>=4300 && J<4820?.92f:0.f;
            M.Winter=J>=2900 && J<=4070?.96f:0;
            M.Room=!Field && ((J>266 && J<520) || (J>3520 && J<4550))?3:0;
            M.Safe=Field && J%1200<145;
            M.Pack=Field && J%1200>345 && J%1200<485;
            M.Danger=M.Pack?1.f:Field && J%1200>245 && J%1200<=345?.5f:0.f;
            M.Left[FSunwellMix::Music]=M.Right[FSunwellMix::Music]=.48f;
        })) return false;
    }
    if(!PrintTake(TEXT("Footing"),28,0,[](int I,FSunwellMix&,FSunwellSound& S)
    {
        if(I%4==0 && I%40<32)
            S.Dispatch({C::Step,I/40,I%8?.11f:-.11f,.86f,(I/4)%2,EFooting(I/40),I%40>=16?.86f:0.f,I%40>=16});
    })) return false;
    if(!PrintTake(TEXT("Combat"),30,0,[](int I,FSunwellMix&,FSunwellSound& S)
    {
        const int K=I/30+1;
        const float Pan=K%2?.49f:-.49f;
        const int Look=(K-1)%6;
        switch(I%30)
        {
        case 1:S.Dispatch({C::Paw,K,Pan});break;
        case 4:S.Dispatch({C::Warning,K,Pan});break;
        case 7:S.Dispatch({C::Begin,Look});break;
        case 9:S.Dispatch({C::Release,Look});break;
        case 11:S.Dispatch({C::Impact,Look,Pan});break;
        case 13:if(Windbell::Roster[K-1].Caster) S.Dispatch({C::Launch,K,Pan});break;
        case 17:S.Dispatch({C::Incoming,K,Pan});break;
        case 21:S.Dispatch({C::Fall,K,Pan});break;
        }
    })) return false;
    if(!PrintTake(TEXT("Services"),14,0,[](int I,FSunwellMix&,FSunwellSound& S)
    {
        constexpr C Actions[]={C::Door,C::Buy,C::Equip,C::Remove,C::Drink,C::Drink,C::Drink,C::Bread,
            C::Sell,C::Review,C::Forge,C::Learn,C::Waylight,C::Arrival};
        if(I%10==0) S.Dispatch({Actions[I/10],I/10>=4 && I/10<7?I/10-4:3});
    })) return false;
    if(!PrintTake(TEXT("Interface"),9,0,[](int I,FSunwellMix&,FSunwellSound& S)
    {
        if(I%7==0) S.Dispatch({C(int(C::Focus)+I/7)});
    },true)) return false;
    return PrintTake(TEXT("Weather"),32,0,[&](int J,FSunwellMix& M,FSunwellSound&)
    {
        Season->Rain=J<240?1:0;
        Season->Wet=Season->Rain;
        Season->Snow=J<240?0:1;
        M=FSunwellMix::At(J<160?FVector(300,2470,0):MarketPlaces::Floor(3),0,*Season,.54f,.42f,J>=160?3:0,J>=80);
        M.SetMusicLevel(0);
    });
}
#endif
