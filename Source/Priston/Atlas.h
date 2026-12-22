#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

class ATownGuide;

// These are presentation choices only. Currency, gear, XP and encounters
// always come directly from the game-instance subsystems.
struct FAtlasOptions
{
    int Text=100, Captions=100, Scale=100;
    bool Contrast=false, Still=false, Tips=true, Routes=false;
    bool Saved=true;
    void Load(bool Test);
    void Save(bool Test);
};

enum class EAtlasPage : uint8 { World, Title, Pause, Options, Help, Quit, Chart, Display, Bag, Guide, Spells };
enum class EAtlasOp : uint8
{
    Legacy, Spell, Back, Play, Pause, Help, Quit, Exit, Options, Section, Option, Reset, Display, Keep,
    Bag, Chart, Guide, Classes, Tab, Material, Creature, Scroll, Tip, Stop, Marker, Pin, Filter, Zoom,
    Centre, Walk, Gate, Ignore, Caption, Previous, Next
};
struct FAtlasHit
{
    EAtlasOp Op;
    int Value;
    FBox2D Box;
    bool Enabled;
};
struct FAtlasPlace
{
    FString Title,Detail;
    FVector Point;
    int Category;
    TWeakObjectPtr<ATownGuide> Person;
};
struct FAtlasState
{
    FAtlasOptions Options;
    EAtlasPage Page=EAtlasPage::World;
    TArray<EAtlasPage> History;
    TArray<int> ReturnFocus;
    bool Check=false;
    FKey Release;
    bool Shift=false, Captured=false, OwnPause=false, Loading=false;
    int Section=0, Focus=0, Context=-1, Tab=0, Material=0, Creature=0, Scroll=0, MaxScroll=0, Caption=0;
    bool Keyboard=true, Dragging=false, Dragged=false, Exiting=false, ShowTip=true, Started=false;
    FIntPoint Size{}, PreviousSize{};
    FVector2D DragStart{}, Pan{}, Anchor{}, LastPointer{};
    float Zoom=1, MapPixels=0;
    double RevertTime=0, TravelAt=0, RoomUntil=0, RetryAfter=0;
    int PreviousMode=0, Filter=0, Pin=0, LastFocus=0;
    FString Trip;
    FBox2D Panel{ForceInit}, Map{ForceInit};
    TArray<FAtlasHit> Hits;
    TArray<FAtlasPlace> Places;
    TArray<FVector> Preview;
    double Metres=0;
    TArray<TWeakObjectPtr<ATownGuide>> People;
    TWeakObjectPtr<class ACameraActor> Welcome;
    int Index(FVector2D Pixel) const
    {
        for(int J=Hits.Num()-1;J>=0;--J) if(Hits[J].Box.IsInside(Pixel)) return J;
        return INDEX_NONE;
    }
    void Invalidate()
    {
        Hits.Reset(); Panel.Init(); Map.Init(); Dragging=false;
    }
    void Reset()
    {
        Invalidate(); Focus=Scroll=MaxScroll=Caption=0; Keyboard=true;
    }
};
