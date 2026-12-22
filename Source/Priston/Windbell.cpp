#include "Windbell.h"
#include "PristonPerf.h"
#include "ContactEffects.h"
#include "DenLayout.h"
#include "Misc/ScopeExit.h"
#include "Components/SkeletalMeshComponent.h"
#include "Waylight.h"
#include "Engine/GameInstance.h"
#include "TownFigure.h"
#include "Mage.h"
#include "ProceduralMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/PackageName.h"

namespace Windbell
{
bool HasKnaveMotion()
{
    static const bool Installed=FPackageName::DoesPackageExist(TEXT("/Game/Vale/Knave/SK_Knave")) &&
        FPackageName::DoesPackageExist(TEXT("/Game/Vale/Knave/A_KnaveMotion"));
    return Installed;
}

FString ModelPath(int Kind,const TCHAR* Prefix)
{
    if(Kind==CloverKnave && HasKnaveMotion())
        return FCString::Strcmp(Prefix,TEXT("SK"))==0 ? TEXT("/Game/Vale/Knave/SK_Knave") : TEXT("/Game/Vale/Knave/A_KnaveMotion");
    return FString::Printf(TEXT("/Game/Vale/%s/%s_%s"),Kind==BellThief?TEXT("BellThief"):TEXT("Monsters"),
        Prefix,Roster[Kind-1].Model);
}

bool InRoster(int Kind)
{
    if(Kind==Sweetleaf || Kind==Rush) return true;
    // All models are local derivatives. Missing imports leave quiet, unselectable dens.
    static const uint32 Installed=[]{
        uint32 Mask=0;
        for(int K=1;K<Sweetleaf;++K)
            if(FPackageName::DoesPackageExist(ModelPath(K,TEXT("SK"))) &&
               FPackageName::DoesPackageExist(ModelPath(K,TEXT("A")))) Mask|=1u<<K;
        return Mask;
    }();
    return Kind>0 && Kind<Sweetleaf && (Installed & (1u<<Kind));
}

bool HasBellThief() { return InRoster(BellThief); }

bool HasPacks()
{
    for(const auto& Clearing:Clearings) if(InRoster(Clearing.Kind)) return true;
    return false;
}

const TArray<FLap>& Laps()
{
    // Survey metres from the NW corner. Each vertex and following half-leg have one den.
    static const TArray<FLap> Paths=[]{
        TArray<FLap> Result;
        constexpr const TCHAR* Names[]={TEXT("Pear Rows"),TEXT("Clover Fold"),TEXT("Hazel Rise"),TEXT("Reed Bend"),TEXT("Bellscar")};
        for(const auto& Route:GuildRules::Circuits)
        {
            FLap Lap{Names[Result.Num()],{},{}};
            Lap.Kinds.Append(Route.Kinds,Route.Count);
            for(int I=0;I<Route.Count/2;++I) Lap.Points.Emplace(Route.Points[I][0],Route.Points[I][1]);
            Result.Add(MoveTemp(Lap));
        }
        return Result;
    }();
    return Paths;
}

double Brook(double Y)
{
    // The three decks sit on straight reaches, with a meander between them.
    return -6600.+1600.*FMath::SmoothStep(-8200.,-1600.,Y)
                 -2200.*FMath::SmoothStep(1700.,8300.,Y)+440.*FMath::Sin(Y*.0007)*
                  FMath::SmoothStep(11800.,16600.,FMath::Abs(Y));
}

double Height(double X,double Y)
{
    const double West=FMath::SmoothStep(0.,1.,(-X-7400.)/16500.);
    const double North=FMath::SmoothStep(0.,1.,(-Y-500.)/13100.);
    const double Knoll=FMath::PerlinNoise2D(FVector2D(X,Y)/5300.)*340+
                       FMath::PerlinNoise2D(FVector2D(X,Y)/1820.)*72;
    const double Approach=FMath::SmoothStep(0.,1.,(23400.-X)/4800.);
    const double Bank=FMath::SmoothStep(800.,6100.,FMath::Abs(X-Brook(Y)));
    return Bank*Approach*(West*1270.+North*530.-FMath::SmoothStep(4600.,13400.,Y)*185.+Knoll);
}

FVector FClearing::Centre() const
{
    const double X=(Survey.X-270)*100,Y=(Survey.Y-200)*100;
    return FVector(X,Y,Height(X,Y));
}

FVector FClearing::Edge() const
{
    FVector P=Centre()+FVector(1400,0,0);
    P.Z=Height(P.X,P.Y);
    return P;
}

const TArray<FSite>& Sites()
{
    static const TArray<FSite> All=[]{
        TArray<FSite> Out;
        auto Add=[&](FVector2D Point,int Kind,int Field=INDEX_NONE)
        {
            const double X=(Point.X-270)*100,Y=(Point.Y-200)*100;
            Out.Add({FVector(X,Y,Height(X,Y)),Kind,INDEX_NONE,Field});
        };
        for(int Field=0;Field<Laps().Num();++Field)
        {
            const FLap& Lap=Laps()[Field];
            check(Lap.Kinds.Num()==2*Lap.Points.Num());
            for(int I=0;I<Lap.Points.Num();++I)
            {
                Add(Lap.Points[I],Lap.Kinds[I*2],Field);
                Add((Lap.Points[I]+Lap.Points[(I+1)%Lap.Points.Num()])*.5,Lap.Kinds[I*2+1],Field);
            }
        }
        Add({79,56},Rare);
        Add({499,92},Sweetleaf);
        Add({462,323},Sweetleaf);
        Add({219,311},Rush);
        Add({180,282},Rush);
        // Reserve a fixed number of models. Only the rolled group is visible or targetable.
        for(int I=0;I<UE_ARRAY_COUNT(Clearings);++I)
        for(int J=0;J<PackLimit;++J)
        {
            auto P=Clearings[I].Centre()+FVector(365,0,0).RotateAngleAxis(137.51*J,FVector::UpVector);
            P.Z=Height(P.X,P.Y);
            Out.Add({P,Clearings[I].Kind,I});
        }
        // Off the first bend in Pear Rows. Keep all original den and pack indices stable.
        if(HasBellThief()) Add({466,165},BellThief,0);
        return Out;
    }();
    return All;
}
}

void UWindbellHunt::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    using namespace Windbell;
    Wildlife.GenerateNewSeed();
#if !UE_BUILD_SHIPPING
    int32 TestSeed;
    if(FParse::Param(FCommandLine::Get(),TEXT("PristonTour")) &&
        FParse::Value(FCommandLine::Get(),TEXT("ValeSeed="),TestSeed))
        Wildlife.Initialize(TestSeed);
#endif
    Cooldown.Init(0,Sites().Num());
    Animals.SetNum(Sites().Num());
    Packs.SetNum(UE_ARRAY_COUNT(Clearings));
    for(int I=0;I<Animals.Num();++I)
    {
        const auto& Site=Sites()[I];
        Animals[I].Feet=Site.P;
        Animals[I].Yaw=IdleYaw(I);
        if(!InRoster(Site.Kind)) Cooldown[I]=MAX_flt;
        if(Site.Pack!=INDEX_NONE && !Packs[Site.Pack].First) Packs[Site.Pack].First=I;
    }
    for(int P=0;P<Packs.Num();++P) Restock(P);
}

void UWindbellHunt::Restock(int Index)
{
    using namespace Windbell;
    auto& Pack=Packs[Index];
    if(!InRoster(Clearings[Index].Kind)) return;
    Pack.Size=Pack.Alive=Wildlife.RandRange(3,PackLimit);
    Pack.Rest=Pack.Breath=0;
    Pack.OpenSides=0;
    Pack.OpeningPoint=FVector::ZeroVector;
    Pack.Alert=false;
    for(int J=0;J<PackLimit;++J)
    {
        const int I=Pack.First+J;
        Cooldown[I]=J<Pack.Size?0.f:MAX_flt;
        Animals[I]=FAnimal{};
        Animals[I].Yaw=IdleYaw(I);
        Animals[I].HP=Health(Sites()[I].Kind);
        Animals[I].Feet=Sites()[I].P;
        Animals[I].Recoil=Animals[I].Bite=Animals[I].Fall=Animals[I].Missile=Animals[I].Contact=0;
        Animals[I].Casting=false;
    }
}

int UWindbellHunt::NearestPack(FVector From) const
{
    int Nearest=INDEX_NONE;
    double Best=MAX_dbl;
    for(int P=0;P<Packs.Num();++P)
    {
        const double Gap=FVector::DistSquared2D(From,Windbell::Clearings[P].Centre());
        if(Packs[P].Alive && Gap<Best) { Best=Gap; Nearest=P; }
    }
    return Nearest;
}

void UWindbellHunt::Notify(FString Message)
{
    Notice=MoveTemp(Message);
    NoticeLeft=4;
}

void UWindbellHunt::BeginBasic(ATraveler& Player)
{
    ++Casts;
    auto* Body=CastChecked<UMageMesh>(Player.GetMesh());
    BasicLook=FMath::Max(0,Body->CurrentLook());
    BasicTarget=Target;
    BasicAge=0;
    BasicConfirmed=Released=false;
    Body->BeginBasic();
    Sounds.Add(EPristonCue::Begin,BasicLook,{},Target);
}

void UWindbellHunt::ClearTarget()
{
    if(BasicTarget!=INDEX_NONE && !BasicConfirmed && BasicAge<CastTime)
    {
        Sounds.Add(Released?EPristonCue::Miss:EPristonCue::Cancel,BasicLook,{},BasicTarget);
        FContactEffects::Play(GetWorld(),Released?EPristonVisualCue::Miss:EPristonVisualCue::Interrupted);
    }
    if(EnemyHP>0 && Animals.IsValidIndex(Target) && Windbell::Sites()[Target].Pack==INDEX_NONE)
        Sounds.Add(EPristonCue::Retreat,0,Position(Target),Target);

    if(Solo!=Target && Animals.IsValidIndex(Target) && Windbell::Sites()[Target].Pack==INDEX_NONE)
    {
        Animals[Target].CancelMotion();
        Animals[Target].Swings=0;
    }
    BasicVisible=false;
    BasicTarget=INDEX_NONE;
    if(!BasicConfirmed) BasicAge=1;
    Target=INDEX_NONE;
    Strike=Counter=0;
    EnemyHP=0;
}

void UWindbellHunt::Collect(int I)
{
    using namespace Windbell;
    if(!Available(I)) return;
    const FSite& Site=Sites()[I];
    const int R=HuntRank(Site.Kind),OldLevel=Level;
    if(!Site.Plant())
    {
        ++Wins;
        if(Site.Refined()) LastKnaveWin=Wins;
        GoldEarned+=Site.Species().Coins;
        GetGameInstance()->GetSubsystem<UWaylightSession>()->CollectGold(Site.Species().Coins);
        XP+=Reward(R);
        while(Level<MaxLevel && XP>=Goal(Level))
        {
            XP-=Goal(Level);
            HP=Life(++Level);
        }
        if(Level==MaxLevel) XP=0;
    }
    if(Site.Plant()) Sounds.Add(EPristonCue::Gather,Site.Kind,Position(I),I);
    else
    {
        Sounds.Add(EPristonCue::Loot,Site.Refined()?1:0,Position(I),I);
        if(Level>OldLevel) Sounds.Add(EPristonCue::Level,Site.Refined()?1:0);
    }
    const int Count=++Bag[Site.Kind];
    if(Site.Plant()) FContactEffects::Play(GetWorld(),EPristonVisualCue::Herb,&Site.P);
    if(OldLevel!=Level) FContactEffects::Play(GetWorld(),EPristonVisualCue::Level);
    const FString Bonus=Site.Plant()?FString():FString::Printf(TEXT("+%d XP   +%d %s    "),Reward(R),Site.Species().Coins,Site.Species().Coins==1?TEXT("coin"):TEXT("coins"));
    const FString RankUp=OldLevel!=Level?FString::Printf(TEXT("    Level %d!"),Level):FString();
    Notify(FString::Printf(TEXT("%s+1 %s   (%d)%s"),*Bonus,Site.Drop(),Count,*RankUp));
    if(Site.Pack!=INDEX_NONE)
    {
        auto& Pack=Packs[Site.Pack];
        Cooldown[I]=MAX_flt;
        if(!--Pack.Alive) { Pack.Alert=false; Alert=INDEX_NONE; }
        Pack.Rest=GuildRules::PackRest;
    }
    else Cooldown[I]=Site.Plant()?GuildRules::HerbRest:Respawn(R);
    Animals[I].CancelMotion();
    if(!Site.Plant()) Cue(I,ECue::Fall);
    if(!Site.Plant()) Animals[I].Fall=Site.FallTime();
    else if(Models.IsValidIndex(I) && Models[I].IsValid()) Models[I]->SetVisibility(false,true);
    if(Target==I) ClearTarget();
}

bool UWindbellHunt::CanStrikeStar(int I,FVector Here) const
{
    return Alert!=INDEX_NONE && Available(I) && Windbell::Sites()[I].Pack==Alert &&
        Animals[I].HP>0 && FVector::DistSquared2D(Here,Position(I))<=FMath::Square(StarRadius);
}

int UWindbellHunt::NearbyEnemies(FVector Here) const
{
    if(Alert==INDEX_NONE || Windbell::Safe(Here)) return 0;
    const auto& Pack=Packs[Alert];
    int Count=0;
    for(int I=Pack.First; I<Pack.First+Pack.Size; ++I) Count+=CanStrikeStar(I,Here);
    return Count;
}

namespace
{
constexpr const TCHAR* StarDistanceHint=TEXT("Starfall    ·    Bring a pack within 4 m");
}
void UWindbellHunt::CastStarfall(ATraveler& Player)
{
    if(StarWait>0 || HP<=0 || !Windbell::InVale(Player.GetWorld()))
    { Sounds.Add(EPristonCue::Blocked,1); return; }
    const FVector Here=Player.GetActorLocation();
    if(!NearbyEnemies(Here))
    {
        Sounds.Add(EPristonCue::Blocked,2);
        Notify(Windbell::HasPacks()?StarDistanceHint:
            TEXT("Starfall    ·    No packs in the vale"));
        return;
    }
    // The previous blocked attempt may still be in the four-second queue.
    // Remove only that prompt. Preserve loot, recovery and warning messages.
    if(Notice==StarDistanceHint) NoticeLeft=0;
    Stars.Reset();
    const auto& Pack=Packs[Alert];
    for(int I=Pack.First; I<Pack.First+Pack.Size; ++I)
        if(CanStrikeStar(I,Here)) Stars.Add({I,Position(I)});
    StarAge=0;
    StarWait=StarCooldown;
    ++StarCasts;
    if(BasicVisible && !BasicConfirmed) Sounds.Add(EPristonCue::Cancel,BasicLook);
    Sounds.Add(EPristonCue::Stars);
    BasicAge=1;
    BasicVisible=BasicConfirmed=false;
    BasicTarget=INDEX_NONE;
    CastChecked<UMageMesh>(Player.GetMesh())->CastStarfall();
}

void UWindbellHunt::AdvanceStarfall(float Dt,FVector Here)
{
    using namespace Windbell;
    const bool Casting=ChargingStars();
    StarAge=FMath::Min(2.f,StarAge+Dt);
    StarWait=FMath::Max(0.f,StarWait-Dt);
    if(!Casting) return;
    // Lock the group at cast time. A target can leave range, but a new one cannot join mid-flight.
    const int Locked=Stars.Num();
    Stars.RemoveAll([&](const FStarTarget& Star){ return !CanStrikeStar(Star.Index,Here); });
    if(Stars.Num()!=Locked)
    {
        Sounds.Add(EPristonCue::Miss,0,{},-1,.53f);
        FContactEffects::Play(GetWorld(),EPristonVisualCue::Miss);
    }
    for(auto& Star:Stars)
    {
        const int I=Star.Index;
        const FVector Body=Models.IsValidIndex(I) && Models[I].IsValid()?Models[I]->GetComponentLocation():Position(I);
        Star.Point=Body+FVector(0,0,Sites()[I].AimHeight());
    }
    if(Stars.IsEmpty())
    {
        if(Locked) Notify(TEXT("Starfall   ·   Targets left range"));
        StarAge=2;
        return;
    }
    if(ChargingStars()) return;

    // Snapshot power once. A level gained on the first defeat cannot amplify the rest of this cast.
    const int Power=StarPower(Level),OldLevel=Level;
    int Defeated=0;
    for(auto& Star:Stars)
    {
        auto& A=Animals[Star.Index];
        Star.Damage=FMath::Min(A.HP,Power);
        A.HP-=Star.Damage;
        A.Bite+=1.45f;
        A.CancelMotion();
        if(A.HP) Cue(Star.Index,ECue::Stop);
        A.Recoil=A.Reaction=.53f;
        A.Contact=0;
        if(Target==Star.Index) EnemyHP=A.HP;
        if(!A.HP) { Collect(Star.Index); ++Defeated; }
    }
    ++StarImpacts;
    Sounds.Add(EPristonCue::Land);
    if(Defeated>1)
    {
        const auto& Site=Sites()[Stars[0].Index];
        const FString Gained=Level>OldLevel?FString::Printf(TEXT("    Level %d!"),Level):FString();
        Notify(FString::Printf(TEXT("+%d XP   +%d coins   +%d %s%s"),Reward(HuntRank(Site.Kind))*Defeated,Site.Species().Coins*Defeated,Defeated,Site.Drop(),*Gained));
    }
}

// The combat clock drives both the animation and the event stream.
void UWindbellHunt::Cue(int Index,Windbell::ECue Event)
{
    const auto& A=Animals[Index];
    const auto& Site=Windbell::Sites()[Index];
    const uint64 Id=++CueSerial;
    Cues[(Id-1)%CueLimit]={Id,Event,Site.Kind,Event==Windbell::ECue::Release?A.Origin:A.Feet};
    // The animation producer owns timing. Fan out the same event to the
    // listener and deterministic recorder without consuming the test cursor.
    using D=Windbell::ECue;
    using S=EPristonCue;
    switch(Event)
    {
    case D::Step: Sounds.Add(S::Paw,Site.Kind,A.Feet,Index,.79f); break;
    case D::Notice: Sounds.Add(Site.Pack<0?S::Notice:S::Pack,Site.Kind,A.Feet,Index,.58f); break;
    case D::Start: Sounds.Add(S::Warning,Site.Kind,A.Feet,Index,Site.Pack<0 || A.Move.Major?1.f:.53f); break;
    case D::Release: Sounds.Add(S::Launch,Site.Kind,A.Origin,Index,Site.Pack<0 || A.Move.Major?1.f:.58f); break;
    case D::Contact: Sounds.Add(S::Incoming,Site.Kind,A.Move.StrikePoint,Index,Site.Pack<0?1.f:.62f); break;
    case D::Flinch: Sounds.Add(S::Scatter,Site.Kind,A.Feet,Index,.38f); break;
    case D::Stop: Sounds.Add(S::Scatter,Site.Kind,A.Feet,Index,.25f); break;
    case D::Fall: Sounds.Add(S::Fall,Site.Kind,A.Feet,Index,Site.Pack<0?1.f:.52f); break;
    }
}

bool UWindbellHunt::TickHunt(float Dt,ATraveler& Player,bool Travelling,bool Paused)
{
    PRISTON_PERF_SCOPE(TickHunt);
    using namespace Windbell;
    const FVector Here=Player.GetActorLocation();
    const float Now=Player.GetWorld()->GetTimeSeconds();
    auto* Body=CastChecked<UMageMesh>(Player.GetMesh());
    Body->Combat=this;
    if(Paused) return false;
    const bool Cleric=Body->CurrentLook()==3;
    Sounds.Advance(Dt);
    BasicVisible=false;
    if(BasicConfirmed) BasicAge=FMath::Min(1.f,BasicAge+Dt);
    NoticeLeft-=Dt;
    ImpactAge=FMath::Min(1.f,ImpactAge+Dt);
    auto Contact=[&](int Index)
    {
        auto& A=Animals[Index];
        LastAttacker=Sites()[Index].Kind;
        A.Contact=.26f;
        Cue(Index,ECue::Contact);
        AttackFrom=A.Feet;
        ++Bites;
        Body->React();
        Recovery=GuildRules::RestDelay/1000.f;
    };
    for(int I=0;I<Cooldown.Num();++I)
    {
        auto& Animal=Animals[I];
        Animal.ShiftTime=FMath::Max(0.f,Animal.ShiftTime-Dt);
        Animal.Move.Fade=FMath::Max(0.f,Animal.Move.Fade-Dt);
        Animal.Contact=FMath::Max(0.f,Animal.Contact-Dt);
        Animal.Recoil=FMath::Max(0.f,Animal.Recoil-Dt);
        Animal.Fall=FMath::Max(0.f,Animal.Fall-Dt);
        Animal.Released=FMath::Min(2.f,Animal.Released+Dt);
        const float Prior=Animal.Connected;
        Animal.Connected=FMath::Min(2.f,Animal.Connected+Dt);
        if(Prior<.54f && !Animal.Move.Reposition.IsNearlyZero())
        {
            const auto Step=FMath::SmoothStep(.15f,.54f,Animal.Connected)-FMath::SmoothStep(.15f,.54f,Prior);
            Animal.Feet+=Animal.Move.Reposition*(Step*(Cleric?BellCast.Speed(I):1.));
            Animal.Feet.Z=Height(Animal.Feet.X,Animal.Feet.Y);
        }
        if(Sites()[I].Pack!=INDEX_NONE || Cooldown[I]<=0 || Cooldown[I]==MAX_flt) continue;
        Cooldown[I]-=Dt;
        if(Cooldown[I]<=0 && FVector::Dist2D(Here,Sites()[I].P)<GuildRules::KeepClear) Cooldown[I]=2;
    }
    Alert=INDEX_NONE;
    int Nearest=INDEX_NONE;
    double Best=MAX_dbl;
    for(int P=0;P<Packs.Num();++P)
    {
        auto& Pack=Packs[P];
        const double Range=FVector::Dist2D(Here,Clearings[P].Centre());
        if(Pack.Rest>0 && !Pack.Alert && (Pack.Rest-=Dt)<=0)
        {
            if(Range<GuildRules::PackClear) Pack.Rest=2;
            else Restock(P);
        }
        if(!Pack.Alive) continue;
        Pack.Breath=Pack.Alert?FMath::Max(0.f,Pack.Breath-Dt):0.f;
        const bool Before=Pack.Alert;
        const bool Chosen=Available(Target) && Sites()[Target].Pack==P;
        Pack.Alert=!Safe(Here) && Range<(Before?1600.:Chosen?1500.:1000.);
        if(Pack.Alert) Alert=P;
        if(!Pack.Alert) { Pack.OpenSides=0; Pack.OpeningPoint=FVector::ZeroVector; }
        if(Before && !Pack.Alert) Sounds.Add(EPristonCue::Retreat,
            Clearings[P].Kind,Clearings[P].Centre(),P);
        if(Before && !Pack.Alert && Chosen) ClearTarget();
        if(Range>6800 && !Before) continue;
        if(!Before && Pack.Alert)
        {
            // Find the shortest assignment at entry only. At most 5! choices.
            // Attack timers stay with the individual, independently of its lane.
            double Cost[PackLimit][PackLimit]{};
            int Slots[PackLimit]{};
            const double Radius=Roster[Clearings[P].Kind-1].Caster?302.:162.;
            for(int J=0;J<Pack.Size;++J) for(int L=0;L<Pack.Size;++L)
            {
                const FVector Seat=Here+FVector(Radius+9*(J%2),0,0).RotateAngleAxis(360.*L/Pack.Size+P*36.,FVector::UpVector);
                Cost[J][L]=Available(Pack.First+J)?FVector::DistSquared2D(Animals[Pack.First+J].Feet,Seat):0.;
            }
            double Total=MAX_dbl;
            auto Assign=[&](auto&& Self,int J,int Used,double Score)->void
            {
                if(Score>=Total) return;
                if(J==Pack.Size)
                {
                    Total=Score;
                    for(int L=0;L<J;++L) Pack.LaneIndex[L]=Slots[L];
                    return;
                }
                for(int L=0;L<Pack.Size;++L) if(!(Used&(1<<L)))
                {
                    Slots[J]=L;
                    Self(Self,J+1,Used|(1<<L),Score+Cost[J][L]);
                }
            };
            Assign(Assign,0,0,0.);
        }
        for(int J=0;J<Pack.Size;++J)
        {
            const int I=Pack.First+J;
            if(!Available(I)) continue;
            auto& A=Animals[I];
            const auto& Site=Sites()[I];
            if(!Before && Pack.Alert)
            {
                A.CancelMotion();
                A.Swings=0;
                A.Bite=(GuildRules::FirstPack+J*GuildRules::Stagger)/1000.f;
                if(J==0) Cue(I,ECue::Notice);
#if !UE_BUILD_SHIPPING
                A.Attacked=false;
#endif
            }
            if(!Pack.Alert)
            {
                A.HP=Health(Site.Kind);
                A.Bite=0;
                A.CancelMotion();
                if(Before) A.Recoil=0;
            }
            // Keep separate angles around the traveller. The entire chase stays on clear ground.
            const FVector Ring=FVector((Site.Species().Caster?302:162)+9*(J%2),0,0).RotateAngleAxis(360.*Pack.LaneIndex[J]/Pack.Size+P*36.,FVector::UpVector);
            const FVector Patrol=Site.P+FVector(93*FMath::Sin(.56*Now+I),92*FMath::Cos(.47*Now+I),0);
            const FVector Goal=Pack.Alert ? Here+Ring : Patrol;
            FVector Gap=(Goal-A.Feet)*FVector(1,1,0);
            // In a crowded approach ease toward the assigned side while far
            // out. Stop bending before the existing strike perimeter.
            const double FromPlayer=FVector::Dist2D(A.Feet,Here);
            if(Pack.Alert && J>0 && FromPlayer>Site.Range()+90)
            {
                const double Flank=FMath::SmoothStep(Site.Range()+90,Site.Range()+295,FromPlayer);
                Gap+=FVector::CrossProduct(FVector::UpVector,Gap.GetSafeNormal2D())*
                    (Flank*(J%2?1.:-1.)*(P==1?147.:105.));
            }
            const float Speed=Pack.Alert?305.f+J*9.f:Gap.Size()>180?198.f:62.f;
            // Leave committed feet planted. Presentation spacing stays separate
            // from the points used for contact, targeting and Starfall.
            const bool Planted=A.Move.Live || A.Connected<.23f;
            FVector Step=Planted?FVector::ZeroVector:Gap.GetClampedToMaxSize(Dt*Speed*(Cleric?BellCast.Speed(I):1.));
            if(Pack.Alert && !Step.IsNearlyZero() && (Safe(A.Feet+Step) || Player.GetWorld()->SweepTestByChannel(
                A.Feet+FVector(0,0,60),A.Feet+Step+FVector(0,0,60),FQuat::Identity,ECC_Pawn,
                FCollisionShape::MakeSphere(30),FCollisionQueryParams(SCENE_QUERY_STAT(PackStep),false,&Player))))
                Step=FVector::ZeroVector;
            A.Velocity=Step/FMath::Max(Dt,.001f);
            A.Feet+=Step;
            A.Feet.Z=Height(A.Feet.X,A.Feet.Y);
            A.Speed=Step.Size()/FMath::Max(.001f,Dt);
            const auto& Gait=Den::Bodies[Site.Kind-1];
            A.Running=Speed>175 && A.Speed>108;
            A.Stride=FMath::Fmod(A.Stride+float(Step.Size()/(Site.Species().Size*(A.Running?Gait.Run:Gait.Walk))),1.f);
            const double D=FVector::Dist2D(Here,A.Feet);
            const FVector Aim=Planted?A.Move.Axis:Pack.Alert && D<Site.Range() ? Here-A.Feet:Gap;
            if(Aim.Size2D()>1.) A.Yaw=FMath::FixedTurn(A.Yaw,float(Aim.Rotation().Yaw),Dt*410.f);
            if(!Pack.Alert) continue;
            if(D<Best) { Nearest=I; Best=D; }
            if(A.Move.Live || D<Site.Range())
            {
                if(ResolveThreat(I,Player,A.Bite,Dt))
                {
                    HP-=PackHit(Site.Kind);
                    Contact(I);
                }
            }
            else { A.CancelMotion(); A.Bite=FMath::Max(.99f,A.Bite-Dt); }
        }
    }
    Danger=FMath::FInterpTo(Danger,Alert!=INDEX_NONE?1.f:EnemyHP>0?.5f:0.f,Dt,2.f);
    auto Recover=[&]()
    {
        ClearTarget();
        Alert=INDEX_NONE;
        Stars.Reset();
        StarAge=2;
        for(auto& Pack:Packs)
        {
            Pack.Alert=false;
            for(int J=0;J<Pack.Size;++J)
            {
                const int I=Pack.First+J;
                auto& A=Animals[I];
                A.CancelMotion();
                A.Bite=0;
                if(Available(I)) A.HP=Health(Sites()[I].Kind);
            }
        }
        if(Cleric) { BellCast.ResetEncounter(); ResetSolo(); }
        Player.GetCharacterMovement()->StopMovementImmediately();
        Player.SetActorLocation(Bell+FVector(0,0,100),false,nullptr,ETeleportType::TeleportPhysics);
        HP=Life(Level);
        Body->Recover();
        Sounds.Add(EPristonCue::Defeat);
        FContactEffects::Play(GetWorld(),EPristonVisualCue::Recover);
        BasicAge=ImpactAge=1;
        Notify(TEXT("East Bell   ·   Full HP restored   ·   XP, coins and items kept"));
        return true;
    };
    if(HP<=0) return Recover();
    if(NoticeLeft>0 && Alert!=INDEX_NONE && Notice==StarDistanceHint && NearbyEnemies(Here)>0)
        NoticeLeft=0;
    AdvanceStarfall(Dt,Here);
    if(Alert==INDEX_NONE && !EnemyHP && Solo<0)
    {
        Recovery-=Dt;
        if(Recovery<=0 && HP<Life(Level))
        {
            HP=FMath::Min(HP+(Safe(Here)?GuildRules::Road:GuildRules::Field),Life(Level));
            if(HP==Life(Level)) Sounds.Add(EPristonCue::Recovered);
            Recovery=GuildRules::RestTick/1000.f;
        }
    }
    if(!Available(Target)) ClearTarget();
    if(!Cleric && !Travelling && Target==INDEX_NONE && Available(Nearest) && Best<Sites()[Nearest].Range()) Target=Nearest;
    // All presentation samples see this tick's final counters and outcomes.
    // This includes cancelled hits and the last frame before recovery.
    ON_SCOPE_EXIT { UpdateModels(Dt,Player.GetActorLocation(),Now); };
    if(Cleric)
    {
        ClericTick(Player,Dt);
        if(Solo>=0 && Available(Solo))
        {
            const auto& Site=Sites()[Solo];
            auto& A=Animals[Solo];
            if(A.Move.Live || (FVector::Dist2D(Here,A.Feet)<=Site.Range() && Sight(Player,A.Feet)))
            {
                if(ResolveThreat(Solo,Player,Counter,Dt))
                {
                    HP-=Hit(HuntRank(Site.Kind));
                    Contact(Solo);
                    if(HP<=0) return Recover();
                }
            }
            else { A.CancelMotion(); Counter=FMath::Max(.98f,Counter); }
        }
        return false;
    }
    if(!Available(Target)) return false;
    if(Safe(Here) || Alert>=0)
    {
        if(EnemyHP && Sites()[Target].Pack<0) ClearTarget();
        if(Safe(Here) || Target<0) return false;
    }
    const double GapToDen=FVector::Dist2D(Here,Position(Target));
    if(GapToDen>Sites()[Target].Range()+1.e-5)
    {
        if(EnemyHP && Sites()[Target].Pack<0)
        {
            if(GapToDen>Sites()[Target].Range()+335.) ClearTarget();
            else if(Animals[Target].Move.Live && ResolveThreat(Target,Player,Counter,Dt))
            {
                HP-=Hit(HuntRank(Sites()[Target].Kind));
                Contact(Target);
                if(HP<=0) return Recover();
            }
        }
        return false;
    }
    const FSite& Site=Sites()[Target];
    if(Site.Plant()) { Collect(Target); return false; }
    const bool Group=Site.Pack!=INDEX_NONE;
    auto& Animal=Animals[Target];
    // Starfall takes the place of the current basic cast. Resume once its last star lands.
    if(Group && ChargingStars())
    {
        EnemyHP=Animal.HP;
        Strike=CastTime+.13f;
        return false;
    }
    if(!EnemyHP)
    {
        EnemyHP=Group?Animal.HP:Health(HuntRank(Site.Kind));
        Counter=(Site.Species().Caster?GuildRules::FirstSpell:GuildRules::First)/1000.f;
        Strike=CastTime;
        BeginBasic(Player);
    }
    const float BeforeStrike=Strike;
    Strike-=Dt;
    if(Group) Counter-=Dt;
    if(BeforeStrike>CastTime && Strike<=CastTime)
    {
        BeginBasic(Player);
    }
    BasicVisible=BasicTarget==Target && Strike<=CastTime;
    if(BasicVisible)
    {
        BasicAge=CastTime-FMath::Max(0.f,Strike);
        if(!Released && Strike<=Flight)
        {
            Released=true;
            ++Releases;
            Sounds.Add(EPristonCue::Release,BasicLook,{},Target);
        }
    }
    if(Strike<=0)
    {
        ImpactAge=0;
        Impact=Models[Target]->GetComponentLocation()+FVector(0,0,Site.AimHeight());
        ++Hits;
        BasicVisible=false;
        BasicConfirmed=true;
        BasicAge=CastTime;
        HitLook=BasicLook;
        Sounds.Add(EPristonCue::Impact,HitLook,Impact,Target);
        EnemyHP=FMath::Max(0,EnemyHP-Strength(Level));
        Animal.HP=EnemyHP;
        Animal.Recoil=Animal.Reaction=.32f;
        if(EnemyHP) Cue(Target,ECue::Flinch);
        Strike=FMath::Max(.71f,Strike+GuildRules::Basic/1000.f);
        if(!EnemyHP) { Collect(Target); return false; }
    }
    if(!Group && ResolveThreat(Target,Player,Counter,Dt))
    {
        HP-=Hit(HuntRank(Site.Kind));
        Contact(Target);
        if(HP<=0) return Recover();
    }
    return false;
}
