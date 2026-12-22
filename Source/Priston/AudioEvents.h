#pragma once
#include "CoreMinimal.h"

enum class EPristonCue : uint8
{
    Step, Neighbour, Work, Basket, Door, GateStart, GateStop, Wheel, Seal, East, Travel,
    Begin, Release, Impact, Cancel, Miss, Warning, Launch, Incoming, Paw, Fall, Pack, Retreat,
    Stars, Land, Scatter, Loot, Level, Gather, Defeat, Low, Tired, Learn, Restore, Waylight, Arrival,
    Equip, Remove, Drink, Bread, Buy, Sell, Forge, Review, Blocked, Route, Stop,
    Focus, Confirm, Back, Open, Close, Map, Zoom, Tab, Reject, Pause, Resume, Title, Bag,
    Bell, Splash, Mooring, Fabric, Crockery, Room, Notice, Recovered, Intake, Thunder, Lance, Ice, Toll, Mend, Clamp, Brand, Orbit, FinalRay, Beam, GroundMiss, Drive, RayGather, RayStop, RayContact, StormGather, StormBreak, StormClap
};
enum class EFooting : uint8 { Stone, Grass, Trail, Bank, Wood, Hall, Snow };
struct FPristonEvent
{
    EPristonCue Cue{};
    int Kind=0;
    float Pan=0,Gain=1;
    int Side=0;
    EFooting Floor=EFooting::Stone;
    float Wet=0;
    bool Boots=false;
};

// Kept by the encounter, read independently by the live mix and the film rigs.
// This is a game-thread journal. No actor or UObject crosses the audio boundary.
struct FEncounterJournal
{
    struct FEntry { EPristonCue Cue; int Kind; FVector Point; int Actor; float Scale; double Stamp; };
    static constexpr uint32 Capacity=128;
    FEntry Entries[Capacity]{};
    uint32 Written=0,Available=0;
    double Clock=0;
    // The encounter can advance several substeps before presentation. Age
    // the history on that clock so skipped simulation cannot play back as
    // a burst on the next update. One long game frame still keeps its cues.
    void Advance(float Seconds)
    {
        Clock+=FMath::Clamp(Seconds,0.f,.1f);
        while(Available && Clock-Entries[(Written-Available)%Capacity].Stamp>.25) --Available;
    }
    void Add(EPristonCue Cue,int Kind=0,FVector Point=FVector::ZeroVector,int Actor=-1,float Scale=1)
    {
        if(Available==Capacity)
        {
            UE_LOG(LogTemp,Warning,TEXT("MIX_JOURNAL overrun=1 serial=%u"),Written);
        }
        else ++Available;
        Entries[Written++%Capacity]={Cue,Kind,Point,Actor,Scale,Clock};
    }
    template<class F> void Read(uint32& Head,FVector Here,float Heading,F Emit) const
    {
        const FVector Right=FVector::RightVector.RotateAngleAxis(Heading,FVector::UpVector);
        if(Written-Head>Available)
        {
            UE_LOG(LogTemp,Display,TEXT("MIX_JOURNAL outside_history=%u recent=%u"),Written-Head-Available,Available);
            Head=Written-Available;
        }
        while(Head!=Written)
        {
            const auto& E=Entries[Head++%Capacity];
            const FVector Offset=E.Point-Here;
            const float Distance=Offset.Size2D();
            const float Pan=E.Point.IsZero()?0.f:.72f*float(Offset|Right)/FMath::Max(100.f,Distance);
            const bool Detail=E.Cue==EPristonCue::Paw || E.Cue==EPristonCue::Notice;
            const float Near=Detail?1-FMath::SmoothStep(250.f,1120.f,Distance):1.f;
            Emit(FPristonEvent{E.Cue,E.Kind,Pan,E.Scale*Near},E.Actor);
        }
    }
};
