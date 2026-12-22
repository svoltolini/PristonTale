#pragma once

#include "CoreMinimal.h"
#include "Engine/World.h"
#include "GuildRules.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "AudioEvents.h"
#include "SunBell.h"
#include "WindbellThreat.h"
#include "Windbell.generated.h"

namespace MarketArt { struct FFacets; }
class UProceduralMeshComponent;
class UMeshComponent;

namespace Windbell
{
// One rank always means the same strength and reward, even across a border.
// Towns have no index. Map 1 has ranks 1..8 plus its rare, map 2 has 4..11 etc.
// The slot specifies the regional model, its approximate height in centimetres,
// the colour of its crest and the payout per win. Rank sets HP, hit and XP.
struct FSpecies
{
    const TCHAR *Name, *Loot, *Model;
    int Size, Coins;
    uint32 Tint;
    bool Caster;
};
inline constexpr FSpecies Roster[]={
    {TEXT("Clover Knave"),  TEXT("Clover knot"), TEXT("CloverKnave"),  106,GuildRules::Beasts[0].Coins,0x99ea52,false},
    {TEXT("Orchard Guard"), TEXT("Pear seal"),   TEXT("OrchardGuard"), 122,GuildRules::Beasts[1].Coins,0x4cda88,false},
    {TEXT("Thornshot"),     TEXT("Briar seed"),  TEXT("Thornshot"),    126,GuildRules::Beasts[2].Coins,0xff932f,true},
    {TEXT("Briar Watch"),   TEXT("Thorn ring"),  TEXT("BriarWatch"),   151,GuildRules::Beasts[3].Coins,0xb478ff,false},
    {TEXT("Reed Hexer"),    TEXT("Reed mask"),   TEXT("ReedHexer"),    131,GuildRules::Beasts[4].Coins,0x2fffe0,true},
    {TEXT("Brook Seer"),    TEXT("Brook glass"), TEXT("BrookSeer"),    159,GuildRules::Beasts[5].Coins,0x45baff,true},
    {TEXT("Scale Warden"),  TEXT("Ember scale"), TEXT("ScaleWarden"),  174,GuildRules::Beasts[6].Coins,0xff7127,false},
    {TEXT("Bellscar Orc"),  TEXT("Iron crest"),  TEXT("BellscarOrc"),  218,GuildRules::Beasts[7].Coins,0xff451b,false},
    {TEXT("Vale Wyrm"),     TEXT("Wyrm heart"),  TEXT("ValeWyrm"),     305,GuildRules::Beasts[8].Coins,0xff5224,true},
    {TEXT("Bell Thief"),    TEXT("Brass bell"),  TEXT("BellThief"),    124,GuildRules::Beasts[9].Coins,0xffce65,false}
};
inline constexpr int CloverKnave=1, Rare=9, BellThief=10;
inline constexpr float KnaveFall=2.15f;
bool HasKnaveMotion();
inline constexpr int Sweetleaf=UE_ARRAY_COUNT(Roster)+1, Rush=Sweetleaf+1;
// A second species can share a combat rank without sharing its drop or bag slot.

inline constexpr double IdleYaw(int Site) { return Site==0 ? 35. : Site==10 ? -35. : Site*137.5; }
inline const FVector Cart(-17500,0,0), Bell(24000,0,0);
inline bool InVale(const UWorld* World) { return World && World->GetMapName().EndsWith(TEXT("WindbellVale")); }
inline bool Safe(FVector P)
{
    return FVector::Dist2D(P,Bell)<2000 || FMath::Square(P.X-FMath::Clamp(P.X,-13600.,24000.))+P.Y*P.Y<=800*800;
}

struct FSite
{
    FVector P;
    int Kind;
    int Pack=INDEX_NONE;
    int Field=INDEX_NONE;
    bool Plant() const { return Kind>=Sweetleaf; }
    const FSpecies& Species() const { check(!Plant()); return Roster[Kind-1]; }
    double AimHeight() const { return Plant()?45.:Species().Size*(Kind==Rare?.49:.61); }
    bool Refined() const { return Kind==CloverKnave && HasKnaveMotion(); }
    float FallTime() const { return Refined()?KnaveFall:Kind==BellThief?.9f:1.f; }
    double Range() const
    {
        if(Refined()) return 157.;
        return Plant() || !Species().Caster?235.:Kind==Rare?540.:425.;
    }
    bool Ranged(double Distance) const { return !Plant() && Species().Caster && Distance>245.; }
    const TCHAR* Name() const { return Kind==Sweetleaf?TEXT("Sweetleaf"):Kind==Rush?TEXT("Silver rush"):Roster[Kind-1].Name; }
    const TCHAR* Drop() const { return Plant()?Name():Roster[Kind-1].Loot; }
};
struct FLap
{
    const TCHAR* Name;
    TArray<FVector2D> Points;
    TArray<int> Kinds;
};
inline constexpr int PackLimit=5;
struct FClearing
{
    FVector2D Survey;
    int Kind;
    FVector Centre() const;
    FVector Edge() const;
};
inline const FClearing Clearings[]={{{295,105},3},{{289,298},6},{{101,260},7}};
inline const FVector2D Camps[]={{23100,-685},{-3470,680},{-12800,-720}};
struct FPack
{
    int First=0, Size=0, Alive=0;
    float Rest=0,Breath=0;
    bool Alert=false;
    FVector OpeningPoint=FVector::ZeroVector;
    int OpenSides=0;
    int LaneIndex[PackLimit]={0,1,2,3,4};
};
struct FStarTarget
{
    int Index;
    FVector Point;
    int Damage=0;
};
enum class ECue : uint8 { Step,Notice,Start,Release,Contact,Flinch,Stop,Fall };
struct FCue
{
    uint64 Id=0;
    ECue Event=ECue::Step;
    int Kind=0;
    FVector At=FVector::ZeroVector;
};
struct FAnimal
{
    FVector Feet=FVector::ZeroVector;
    FVector Velocity=FVector::ZeroVector, Lane=FVector::ZeroVector;
    int HP=0;
#if !UE_BUILD_SHIPPING
    bool Attacked=false;
#endif
    float Recoil=0, Contact=0, Bite=0,Stride=0,Yaw=0,Speed=0, Fall=0;
    // Cosmetic clocks never consume Wildlife or decide range, damage or rewards.
    float ShiftTime=0, Released=2, Connected=2, Reaction=.32f;
    bool LastRanged=false, Warned=false, Casting=false, Running=false;
    FThreat Move;
    int Swings=0;
    void CancelMotion()
    {
        Move=FThreat{};
        ShiftTime=0;
        Warned=Casting=false;
        Released=Connected=2;
        Contact=Missile=0;
    }
    float Missile=0;
    FVector Origin=FVector::ZeroVector;
};
const TArray<FLap>& Laps();
const TArray<FSite>& Sites();
bool HasBellThief();
FString ModelPath(int Kind,const TCHAR* Prefix);
bool InRoster(int Kind);
bool HasPacks();
double Height(double X,double Y);
double Brook(double Y);
bool OnTrack(FVector P);
void Populate(AActor& Owner,UMaterialInterface* Paint);
}

// The local hunt follows the traveller between levels. No live world references survive travel.
UCLASS()
class PRISTON_API UWindbellHunt : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    FEncounterJournal Sounds;
    SunBell::FState BellCast,Practice;
    int Solo=-1,Exercise=-1,LessonStep=0;
    bool Projection=false;
    SunBell::FState& Caster() { return Exercise>=0?Practice:BellCast; }
    const SunBell::FState& Caster() const { return Exercise>=0?Practice:BellCast; }
    void ClericTick(class ATraveler& Player,float Dt);
    void ResetSolo();
    TWeakObjectPtr<class UBellSilk> Silk;
    void ClearBellSilk();
    void DrawBell(MarketArt::FFacets& M,const ATraveler& Player);
    bool bRayCharging=false,bStormCharging=false;
    void PresentBell(ATraveler& Player,int Started,int ReleasedCount);
    void Lesson(ATraveler& Player,int Id);
    void LessonTick(ATraveler& Player,float Dt);
    bool Sight(const ATraveler& Player,FVector Spot) const;
    void ClearTarget();
    bool TickHunt(float Dt,class ATraveler& Player,bool Travelling,bool Paused);
    void Restock(int Index);
    void UpdateModels(float Dt,const FVector& Here,float Now);
    void PrepareMagic(AActor& Owner,UMaterialInterface* Paint);
    void DrawMagic(const ATraveler& Player);
    static constexpr float CastTime=GuildRules::Cast*.001f, Flight=.23f;
    TWeakObjectPtr<UProceduralMeshComponent> Magic;
    TSharedPtr<MarketArt::FFacets> CueMesh;
    FVector Impact=FVector::ZeroVector, AttackFrom=FVector::ZeroVector;
    float ImpactAge=1;
    uint32 Casts=0, Hits=0, Bites=0;
    // Presentation mirrors Strike. Only TickHunt can confirm damage.
    void BeginBasic(ATraveler& Player);
    int BasicLook=0, BasicTarget=INDEX_NONE, HitLook=0;
    uint32 Releases=0;
    float BasicAge=1;
    bool BasicVisible=false, BasicConfirmed=false, Released=false;
    // Starfall is a starter skill. Only members of the active pack are eligible.
    static constexpr float StarRadius=GuildRules::Radius, StarTime=GuildRules::Star/1000.f, StarCooldown=GuildRules::Cooldown/1000.f;
    static constexpr int StarPower(int Rank) { return Windbell::StarDamage(Rank); }
    bool CanStrikeStar(int I,FVector Here) const;
    int NearbyEnemies(FVector Here) const;
    void CastStarfall(ATraveler& Player);
    void AdvanceStarfall(float Dt,FVector Here);
    bool ChargingStars() const { return StarAge<StarTime; }
    TArray<Windbell::FStarTarget,TInlineAllocator<Windbell::PackLimit>> Stars;
    float StarAge=2, StarWait=0;
    uint32 StarCasts=0, StarImpacts=0;
    void Collect(int I);
    int NearestPack(FVector From) const;
    int Alert=INDEX_NONE;
    float Danger=0;
    TArray<Windbell::FPack> Packs;
    TArray<Windbell::FAnimal> Animals;
    FRandomStream Wildlife;
    FVector Position(int I) const { return Animals[I].Feet; }
    void Notify(FString Message);
    bool Available(int I) const { return Cooldown.IsValidIndex(I) && Cooldown[I]<=0; }
    TArray<float> Cooldown;
    TArray<TWeakObjectPtr<UMeshComponent>> Models;
    int Level=1, XP=0, HP=Windbell::Life(1), Wins=0, Target=INDEX_NONE, EnemyHP=0;
    int Bag[Windbell::Rush+1]{};
    int GoldEarned=0, LastAttacker=0, LastCaster=0, LastKnaveWin=INDEX_NONE;
    uint32 Launches=0;
    static constexpr float TravelTime=.43f;
    void Cue(int Index,Windbell::ECue Event);
    static constexpr int CueLimit=64;
    Windbell::FCue Cues[CueLimit];
    uint64 CueSerial=0, CueFloor=0;
    uint64 ThreatSerial=0;
    uint32 Avoided=0;
    bool ResolveThreat(int I,const ATraveler& Player,float& Clock,float Dt);
    float Strike=0, Counter=0, NoticeLeft=0, Recovery=0;
    FString Notice;
    bool Returning=false, Muted=false, Footsteps=true;
#if !UE_BUILD_SHIPPING
    int TravelTest=0, InitialCoins=0;
#endif
};
