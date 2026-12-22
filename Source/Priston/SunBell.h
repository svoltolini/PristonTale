#pragma once
#include "CoreMinimal.h"

// Session state. No world pointers or renderer dependencies. Distances in cm,
// deadlines in seconds on the unpaused simulation clock.
namespace SunBell
{
enum ESpell : int
{
    None=-1, DivineRays, Sunlance, PilgrimsGrace, Frostwake, Bellfall,
    ClearSpirit, Hush, Sunbrand,
    Stormglass, WinterCourt, StormRelay, NoondayRay,
    Wayfarer, DawnOrbit, WhiteSquall, SharedSpark,
    HighTempest, LastLight, LongWinter, TheGreatBell,
    Count, Bellbolt=30
};
enum EShape { Radial, Line, Blessing, Cone, Ground, Single };
enum EKind { Strike, Aid, Ultimate, Passive, Capstone, Basic };
struct FInfo
{
    const TCHAR *Name,*Description;
    int Level,MP,Lift,Action,Lock;
    EShape Shape;
    EKind Kind;
    int Reach,Width;
};
const FInfo& Info(int Id);
struct FStudy
{
    int Practice=0,Rank=1;
    bool Lesson=false;
    double Ready=0;
    int Cost(int Id) const;
    double Interval(int Id) const;
};
struct FProfile
{
    FStudy Skills[Count];
    int Slots[5]={0,1,2,3,HighTempest};
    bool AlternateKeys=false;
    int Path=0; // Thunder, Dawn, Winter
    bool Wand=true,Auto=true;
    int Free(int Level) const;
    bool Improve(int Id,int Level);
    void Refund();
    bool Equip(int Id,int Slot,int Level);
    bool Graduate(int Id);
    void Serialize(FArchive& Ar);
};
struct FContact
{
    int Id=-1,HP=0,MaxHP=0;
    FVector Feet{};
    bool Immune=false,Visible=true,Interruptible=false,RelaySight=true;
    FVector Push{};
};
struct FStatus
{
    double Silence=0,GlassReady=0,Crack=-5;
    double Chill=0,Slow=0,Root=0,Protected=0;
};
struct FCast
{
    int Id=None,Target=-1,Power=0,Rank=1,Practice=0,Serial=0,Pulse=0,Den=-1;
    double Start=0,Due=0;
    FVector Point{},From{};
    bool Charged=false,Connected=false,Branded=false;
};
struct FFeedback
{
    int Id,Serial,Victim,Damage;
    FVector From,To;
    double Time;
    bool Charged;
    // Renderer facts only. Never reconstructed from later health, aim or buffs.
    int Pulse=0,Order=0;
    FVector Aim{},Moved{};
    bool LowLife=false,Thunder=false,Dawn=false,Winter=false,Relay=false,Way=false;
    bool Shattered=false,SelfSpark=false,AllySpark=false,Spirit=false,HealedAlly=false;
};
struct FRequest
{
    int Id=None;
    FVector Aim{};
};
struct FState
{
    struct FZone
    {
        int Id,Den;
        FVector From,Point;
        double End;
        bool Full;
    };
    TArray<FZone> Zones;
    FVector RelayPoint{},ChannelAim{};
    int RelayDen=-1,RelayUses=0,RelaySerial=0,LastRelay=0;
    double RelayEnd=0;
    bool RelayVisible=false;
    FProfile Profile;
    double Time=0,MP=100,CombatUntil=0,Expire=0,Busy=0,NextBasic=0,StepReady=0,StepEnd=0;
    int Level=1,HP=80,Ally=0,AllyMax=0,Selected=-1,Den=-1,Sun=0,Reserved=0;
    int Starts=0,Releases=0,Grants=0,Spends=0,Hits=0,Basics=0,Credits=0;
    int Spirit=0,Mark=-1,MarkUses=0,MarkRank=1,MarkSerial=0,LastMark=0;
    double WayUntil=0,WayReady=0,SparkReady=0,UltimateReady=0,Induction=-5;
    int SparkSerial=0,AllyStamina=100;
    double MarkEnd=0,SpiritAt=-5;
    int Grace=0,GraceSerial=0,LastGrace=0;
    double GraceEnd=0,LastHeal=-1;
    bool AutoFire=false,Preview=false,Safe=false,ClearAim=true;
    int Unlock=0;
    double UnlockUntil=0;
    FVector Feet{},StepFrom{},StepTo{};
    TArray<FContact> Contacts;
    TMap<int,FStatus> Status;
    FCast Lift,Pose;
    FRequest Queue,Held,Aiming;
    TArray<FCast> Pending;
    TArray<FFeedback> Events;
    FString Reason;
    double ReasonEnd=0;
    bool InZone(const FZone& Z,FVector Point) const;
    bool BusyNow() const { return Lift.Id!=None || Time+.000001<Busy || Time<StepEnd; }
    bool AtRest() const { return !BusyNow() && Pending.IsEmpty() && Den<0; }
    void Cancel();
    void ResetEncounter();
    void StopInput() { Queue=Held=Aiming={}; AutoFire=false; }
    bool Reject(const TCHAR* Why);
    bool Request(int Id,FVector Aim,bool Repeat=false);
    void Advance(double Delta);
    double Speed(int Id) const;
    FContact* Find(int Id);
    TArray<int> Targets(const FCast& Cast) const;
    void Credit(int Id);
    void Start(FRequest Spell,double At);
    void Release(FCast Cast);
    void Pulse(FCast& Cast);
    void Resolve();
};
}
