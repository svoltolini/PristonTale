#include "SunBell.h"
#include "GuildRules.h"

namespace SunBell
{
const FInfo& Info(int Id)
{
    static constexpr FInfo Book[]={
        {TEXT("Divine Rays"),TEXT("Strike six foes around you within 4.5 m. A full sun strengthens every ray."),1,12,520,900,3200,Radial,Strike,450,0},
        {TEXT("Sunlance"),TEXT("Pierce two foes in an 8 m line. A full sun adds 110% power to the first hit."),2,16,390,690,4000,Line,Strike,800,45},
        {TEXT("Pilgrim’s Grace"),TEXT("For 6 s, your next three attacks each heal 3% of maximum HP. Keeps your sun."),3,18,220,400,18000,Blessing,Aid,0,0},
        {TEXT("Frostwake"),TEXT("Slow a 5 m fan by 35% for 2.5 s. A full sun roots for 0.8 s or hurts immune foes."),5,18,310,490,8000,Cone,Strike,500,40},
        {TEXT("Bellfall"),TEXT("Aim within 7 m. After 0.45 s a bell strikes a 3.25 m circle. A full sun adds an echo."),7,26,500,800,10000,Ground,Strike,700,325},
        {TEXT("Clear Spirit"),TEXT("Every third Bellbolt or normal core spell that hits returns 4 extra combat MP."),10,0,0,0,0,Blessing,Passive,0,0},
        {TEXT("Hush"),TEXT("Interrupt a casting foe within 7 m. Silence its spell for 1.5 s. Watch for the warning."),14,10,120,300,12000,Single,Aid,700,0},
        {TEXT("Sunbrand"),TEXT("Mark a foe within 7 m for 8 s. The next three direct spells each add 50% power."),18,12,210,390,12000,Single,Aid,700,0},
        {TEXT("Stormglass"),TEXT("Lightning on your Chilled targets adds 35% power. Each foe can shatter once per 3 s."),20,0,0,0,0,Blessing,Passive,0,0},
        {TEXT("Winter Court"),TEXT("Four frost pulses in a 3 m court. Slow by 25%. A full sun adds 70% power and pulls on placement."),25,24,420,720,14000,Ground,Strike,700,300},
        {TEXT("Storm Relay"),TEXT("Place a bell for 8 s. Twice, extend Divine Rays to two foes within 2.5 m of the bell. Six total."),30,16,230,410,14000,Ground,Aid,700,250},
        {TEXT("Noonday Ray"),TEXT("Guide a beam for 1.2 s. Five pulses pierce two foes. A full sun adds 100% power to the final hit."),35,24,240,1620,9000,Line,Strike,800,50},
        {TEXT("Wayfarer"),TEXT("After a completed step, hit within 3 s with a basic or normal core spell for an extra segment. Once per 8 s."),40,0,0,0,0,Blessing,Passive,0,0},
        {TEXT("Dawn Orbit"),TEXT("Three rings follow you for 1.6 s. A full sun pushes foes up to 1.5 m on the last ring or damages immune foes."),50,22,250,430,12000,Radial,Strike,300,0},
        {TEXT("White Squall"),TEXT("Send frost down an 8 m strip. Slow by 30% for 3 s. A full sun sends a second wave back after 0.9 s."),60,28,510,810,16000,Line,Strike,800,125},
        {TEXT("Shared Spark"),TEXT("An empowered hit returns 8 stamina to you and one nearby ally. Once per 10 s."),65,0,0,0,0,Blessing,Passive,0,0},
        {TEXT("High Tempest"),TEXT("Four thunderclaps in a 3.5 m storm. A full sun strengthens the inner 1.25 m of each pulse."),70,38,600,900,45000,Ground,Ultimate,700,350},
        {TEXT("Last Light"),TEXT("After 0.4 s strike one foe within 8 m for 500% power. Stronger below 30% health and with a full sun."),80,36,650,950,40000,Single,Ultimate,800,0},
        {TEXT("Long Winter"),TEXT("Freeze a 3.5 m circle for 1.5 s. Shatter it after 2 s. A full sun adds damage to Chilled targets."),90,36,540,840,45000,Ground,Ultimate,700,350},
        {TEXT("The Great Bell"),TEXT("Choose one engraving at rest. Thunder strengthens a lone ray. Dawn refunds mana. Winter extends Chill."),100,0,0,0,0,Blessing,Capstone,0,0},
        {TEXT("Bellbolt"),TEXT("Free attack within 7 m. Restores 4 MP and one sun segment."),1,0,190,720,0,Single,Basic,700,0}
    };
    static_assert(UE_ARRAY_COUNT(Book)==Count+1);
    check(Id==Bellbolt || (Id>=0 && Id<Count));
    return Book[Id==Bellbolt?Count:Id];
}

int FStudy::Cost(int Id) const
{
    const int Base=Info(Id).MP;
    return Id==DivineRays || Id==Sunlance ? 1+((Base-1)*(100-Practice)+99)/100 : Base;
}
double FStudy::Interval(int Id) const
{
    const auto& D=Info(Id);
    int Lock=D.Lock;
    if(Id==Hush) Lock-=750*(Rank-1);
    if(Id==PilgrimsGrace) Lock-=1000*(Rank-1);
    if(D.Kind==Strike)
        return (D.Action+FMath::Max(0,D.Lift+Lock-D.Action)*(100-Practice)*.01)*.001;
    return (D.Lift+Lock*(1-Practice*(D.Kind==Ultimate?.001:.002)))*.001;
}
int FProfile::Free(int Level) const
{
    int Points=Level/4;
    for(const auto& Skill:Skills) Points-=Skill.Rank-1;
    return Points;
}
bool FProfile::Improve(int Id,int Level)
{
    static constexpr int Gates[]={0,4,12,24,40};
    if(Id<0 || Id>=Count || Info(Id).Kind>=Passive || Level<Info(Id).Level || Free(Level)<1) return false;
    auto& R=Skills[Id].Rank;
    if(R>=5 || Level<Gates[R]) return false;
    ++R;
    return true;
}
void FProfile::Refund() { for(auto& Skill:Skills) Skill.Rank=1; }
bool FProfile::Equip(int Id,int Slot,int Level)
{
    static constexpr int Unlock[]={1,2,3,5,70};
    if(Id<0 || Id>=Count || Slot<0 || Slot>=5 || Level<Unlock[Slot] || Info(Id).Level>Level || Info(Id).Kind>=Passive ||
        (Slot==4)!=(Info(Id).Kind==Ultimate)) return false;
    for(int& Old:Slots) if(Old==Id) { Swap(Old,Slots[Slot]); return true; }
    Slots[Slot]=Id;
    return true;
}
bool FProfile::Graduate(int Id)
{
    if(Id<0 || Id>=Count || Info(Id).Kind>=Passive || Skills[Id].Lesson) return false;
    Skills[Id].Lesson=true;
    Skills[Id].Practice=FMath::Min(100,Skills[Id].Practice+10);
    return true;
}
void FProfile::Serialize(FArchive& Ar)
{
    int32 Version=1,Rows=Count;
    Ar<<Version<<Rows;
    if(Version!=1 || Rows!=Count) { Ar.SetError(); return; }
    // Version 1 stored the retired grip in this position. Consume the same bytes.
    bool LegacyWand=true;
    Ar<<LegacyWand<<Auto<<Path<<AlternateKeys;
    if(Ar.IsLoading()) Wand=true;
    if(Path<0 || Path>2) Ar.SetError();
    for(int& I:Slots) { Ar<<I; if(I<None || I>=Count) Ar.SetError(); }
    for(auto& S:Skills)
    {
        Ar<<S.Practice<<S.Rank<<S.Lesson;
        if(S.Practice<0 || S.Practice>100 || S.Rank<1 || S.Rank>5) Ar.SetError();
    }
}

FContact* FState::Find(int Id)
{
    return Contacts.FindByPredicate([Id](const FContact& A){return A.Id==Id;});
}
double FState::Speed(int Id) const
{
    const auto* S=Status.Find(Id);
    double Rate=!S?1.:S->Root>Time?0.:S->Slow>Time?.65:1.;
    const auto* A=Contacts.FindByPredicate([Id](const FContact& T){ return T.Id==Id; });
    if(A && !A->Immune)
        for(const auto& Z:Zones) if(InZone(Z,A->Feet))
        {
            if(Z.Id==WinterCourt) Rate=FMath::Min(Rate,.75);
            if(Z.Id==WhiteSquall) Rate=FMath::Min(Rate,.70);
        }
    return Rate;
}
bool FState::InZone(const FZone& Z,FVector Point) const
{
    if(Z.End<=Time || Z.Den!=Den) return false;
    if(Z.Id==WhiteSquall)
    {
        const FVector Dir=(Z.Point-Z.From).GetSafeNormal2D();
        const double X=(Point-Z.From)|Dir;
        return X>=0 && X<=800 && FVector::Dist2D(Z.From+Dir*X,Point)<=125;
    }
    return FVector::Dist2D(Z.Point,Point)<=Info(Z.Id).Width;
}
void FState::Cancel()
{
    StopInput();
    for(int I=Pending.Num()-1;I>=0;--I)
    {
        auto& C=Pending[I];
        if(C.Id!=NoondayRay) continue;
        if(C.Serial==Reserved) Reserved=0;
        Pending.RemoveAt(I);
        Busy=FMath::Min(Busy,Time+.18);
        Reject(TEXT("Channel interrupted"));
    }
    if(Lift.Id!=None) { Lift={}; Busy=Time; Reject(TEXT("Interrupted")); }
    Pose={};
}
void FState::ResetEncounter()
{
    Cancel();
    RelayUses=0; Zones.Reset();
    Events.Reset(); Pending.Reset(); Status.Reset(); Contacts.Reset();
    Selected=Den=-1;
    Mark=-1; MarkUses=Spirit=0;
    Grace=Reserved=Sun=0;
    StepEnd=WayUntil=0;
}
bool FState::Reject(const TCHAR* Why)
{
    Reason=Why; ReasonEnd=Time+1.45;
    return false;
}
void FState::Credit(int Id)
{
    if(Id==Bellbolt) return;
    ++Credits;
    if(!Preview) Profile.Skills[Id].Practice=FMath::Min(100,Profile.Skills[Id].Practice+1);
}
TArray<int> FState::Targets(const FCast& C) const
{
    const auto& D=Info(C.Id);
    TArray<int> Out;
    if(Safe || C.Den<0 || C.Den!=Den || D.Shape==Blessing) return Out;
    const FVector Dir=(C.Point-C.From).GetSafeNormal2D();
    struct FChoice { int Id; double Distance; };
    TArray<FChoice,TInlineAllocator<8>> Choices;
    for(const auto& A:Contacts)
    {
        if(A.HP<=0 || !A.Visible || FMath::Abs(A.Feet.Z-Feet.Z)>175) continue;
        const FVector Delta=A.Feet-C.From;
        const double R=Delta.Size2D(),X=Delta|Dir;
        switch(D.Shape)
        {
        case Radial: if(R>D.Reach) continue; break;
        case Single: if(A.Id!=C.Target || (C.Id!=Bellbolt && R>D.Reach)) continue; break;
        case Line: if(X<0 || X>D.Reach || Dir.IsNearlyZero() || (Delta-Dir*X).Size2D()>D.Width) continue; break;
        case Cone: if(R>D.Reach || X<R*FMath::Cos(FMath::DegreesToRadians(double(D.Width)))) continue; break;
        case Ground: if(FVector::Dist2D(C.Point,A.Feet)>D.Width) continue; break;
        default: continue;
        }
        Choices.Add({A.Id,C.Id==DivineRays && A.Id==C.Target?-1.:D.Shape==Line?X:R});
    }
    Choices.Sort([](const FChoice& A,const FChoice& B){return A.Distance==B.Distance?A.Id<B.Id:A.Distance<B.Distance;});
    for(const auto& A:Choices)
    {
        Out.AddUnique(A.Id);
        if(Out.Num()==(C.Id==DivineRays?6:D.Shape==Line && C.Id!=WhiteSquall?2:5)) break;
    }
    if(C.Id==DivineRays && Out.Num()<6 && RelayUses && Time<RelayEnd && RelayVisible &&
        RelayDen==Den && FVector::Dist2D(Feet,RelayPoint)<=700)
    {
        Choices.Reset();
        for(const auto& A:Contacts)
        {
            const double Distance=FVector::Dist2D(RelayPoint,A.Feet);
            if(A.HP>0 && A.Visible && A.RelaySight && !Out.Contains(A.Id) && Distance<=250 && FMath::Abs(A.Feet.Z-Feet.Z)<=175)
                Choices.Add({A.Id,Distance});
        }
        Choices.Sort([](const FChoice& A,const FChoice& B){return A.Distance==B.Distance?A.Id<B.Id:A.Distance<B.Distance;});
        for(int I=0;I<FMath::Min(2,Choices.Num()) && Out.Num()<6;++I) Out.AddUnique(Choices[I].Id);
    }
    return Out;
}
bool FState::Request(int Id,FVector Aim,bool Repeat)
{
    if(Id<0 || Id>=Count || Info(Id).Kind>=Passive || Level<Info(Id).Level) return Reject(TEXT("Spell locked"));
    if(Time<StepEnd) return Reject(TEXT("Finish Veil Step"));
    const auto& Skill=Profile.Skills[Id];
    if(Info(Id).Kind==Ultimate && UltimateReady>Time+.12) return Reject(TEXT("Ultimate recovering"));
    if(FMath::Max(Busy,Skill.Ready)>Time+.120001) return Reject(TEXT("Still recovering"));
    Queue={Id,Aim};
    Held=Repeat && Skill.Practice==100 && (Id==DivineRays || Id==Sunlance)?Queue:FRequest{};
    return true;
}
void FState::Start(FRequest Spell,double At)
{
    const int Id=Spell.Id;
    const auto& D=Info(Id);
    if(Safe && D.Shape!=Blessing) { Held={}; Reject(TEXT("Leave the safe road")); return; }
    if(Id!=Bellbolt && MP+1e-6<Profile.Skills[Id].Cost(Id)) { Held={}; Reject(TEXT("Not enough combat MP")); return; }
    if(D.Shape==Ground && FVector::Dist2D(Feet,Spell.Aim)>D.Reach)
    { Held={}; Reject(TEXT("Beyond casting range")); return; }
    FCast C;
    C.Id=Id; C.Target=Selected; C.Den=Den; C.Point=Spell.Aim; C.From=Feet; C.Start=At; C.Due=At+D.Lift*.001;
    if(D.Shape==Single && (C.Target<0 || !Find(C.Target))) { Reject(TEXT("Select a foe")); return; }
    if(Id==Hush && (!Find(Selected) || !Find(Selected)->Interruptible))
    { Reject(TEXT("Wait for a spell warning")); return; }
    if(D.Shape!=Blessing && D.Shape!=Ground && Targets(C).IsEmpty())
    { Held={}; Reject(TEXT("No foe in reach")); return; }
    C.Serial=++Starts;
    Lift=Pose=C;
    Busy=At+(Id==Bellbolt?.19:D.Action*.001);
    ReasonEnd=0;
}
void FState::Release(FCast C)
{
    const auto& D=Info(C.Id);
    C.From=Feet;
    C.Power=Windbell::Strength(Level);
    if(C.Id==DivineRays) C.Target=Selected;
    auto* A=Find(C.Target);
    if((D.Shape!=Blessing && (Safe || C.Den!=Den || Den<0)) ||
        (D.Shape==Ground && !ClearAim) ||
        (D.Shape==Ground && FVector::Dist2D(Feet,C.Point)>D.Reach) ||
        (D.Shape==Single && (!A || A->HP<=0 || !A->Visible || FVector::Dist2D(A->Feet,Feet)>D.Reach)) ||
        (C.Id==Hush && (!A || !A->Interruptible)) ||
        ((C.Id==DivineRays || D.Shape==Line || D.Shape==Cone || C.Id==DawnOrbit) && Targets(C).IsEmpty()))
    { Cancel(); Busy=Time; Reject(TEXT("Lost target or sight")); return; }
    if(C.Id==Bellbolt)
    {
        NextBasic=C.Start+.72;
        ++Basics;
        C.Due=C.Start+.42;
    }
    else
    {
        auto& Skill=Profile.Skills[C.Id];
        C.Rank=Skill.Rank; C.Practice=Skill.Practice;
        Skill.Ready=C.Start+Skill.Interval(C.Id);
        MP=FMath::Max(0.,MP-Skill.Cost(C.Id));
        if(D.Kind==Ultimate)
        {
            UltimateReady=Skill.Ready;
            for(int J=HighTempest;J<=LongWinter;++J) Profile.Skills[J].Ready=UltimateReady;
        }
        if((D.Kind==Strike || D.Kind==Ultimate) && Sun==3 && !Reserved) { C.Charged=true; Reserved=C.Serial; }
    }
    ++Releases;
    CombatUntil=Time+3;
    if(C.Id==Hush)
    {
        A->Interruptible=false;
        Status.FindOrAdd(A->Id).Silence=Time+1.5;
        Events.Add({Hush,C.Serial,A->Id,0,Feet,A->Feet,Time,false});
        Credit(Hush);
        return;
    }
    if(C.Id==Sunbrand)
    {
        Mark=A->Id; MarkUses=3; MarkRank=C.Rank; MarkSerial=C.Serial; MarkEnd=C.Due+8;
        Events.Add({Sunbrand,C.Serial,A->Id,0,Feet,A->Feet,Time,false});
        return;
    }
    if(C.Id==PilgrimsGrace) { Grace=3; GraceEnd=C.Due+6; GraceSerial=C.Serial; return; }
    if(C.Id==StormRelay)
    {
        RelayPoint=C.Point; RelayUses=2; RelayDen=Den; RelaySerial=C.Serial;
        RelayEnd=C.Due+8+C.Rank-1; RelayVisible=true;
        Events.Add({C.Id,C.Serial,-1,0,Feet,C.Point,Time,false});
        return;
    }
    if(C.Id==NoondayRay) ChannelAim=C.Point;
    if(C.Id==LastLight) C.Due+=.4;
    if(C.Id==WinterCourt || C.Id==WhiteSquall || C.Id==DawnOrbit || C.Id==HighTempest || C.Id==LongWinter)
    {
        Zones.RemoveAll([&](const auto& Z){return Z.Id==C.Id;});
        if((C.Id==WinterCourt || C.Id==DawnOrbit) && Reserved && Pending.ContainsByPredicate([&](const FCast& Old){return Old.Serial==Reserved && Old.Id==C.Id;})) Reserved=0;
        if(C.Id==WinterCourt || C.Id==DawnOrbit) Pending.RemoveAll([&](const FCast& Old){return Old.Id==C.Id;});
        Zones.Add({C.Id,Den,C.From,C.Point,C.Due+(C.Id==WhiteSquall?3.:C.Id==DawnOrbit?1.65:C.Id==LongWinter?2.:4.),C.Charged});
    }
    if(C.Id==Bellfall) C.Due+=.45;
    Pending.Add(C);
}
void FState::Pulse(FCast& C)
{
    if(C.Id==DawnOrbit) C.From=Feet;
    auto Victims=Targets(C);
    if(C.Id==DivineRays && Victims.ContainsByPredicate([&](int I){return FVector::Dist2D(Find(I)->Feet,C.From)>450;}))
    {
        --RelayUses;
        if(RelaySerial!=LastRelay) { Credit(StormRelay); LastRelay=RelaySerial; }
    }
    for(int K=0;K<Victims.Num();++K)
    {
        auto& A=*Find(Victims[K]);
        auto& S=Status.FindOrAdd(A.Id);
        const bool Full=C.Charged;
        int Scale=100;
        switch(C.Id)
        {
        case DivineRays: Scale=K?(Full?120:85):(Full?200:150); break;
        case Sunlance: Scale=K?80:(Full?340:230); break;
        case DawnOrbit:
            Scale=65;
            if(Full && C.Pulse==2)
            {
                if(A.Immune) Scale+=60;
                else A.Push=(A.Feet-Feet).GetSafeNormal2D()*150;
            }
            break;
        case WhiteSquall: Scale=C.Pulse?105:170; break;
        case HighTempest: Scale=115+(Full && FVector::Dist2D(A.Feet,C.Point)<=125?45:0); break;
        case LastLight: Scale=500+(A.HP*10<A.MaxHP*3?125:0)+(Full?175:0); break;
        case LongWinter:
            Scale=C.Pulse?260+(Full && S.Chill>Time?100:0):160;
            if(!C.Pulse && !A.Immune && S.Protected<=Time) { S.Root=Time+1.5; S.Protected=S.Root+4; }
            break;
        case Frostwake:
            Scale=90+(Full && A.Immune?45:0);
            if(!A.Immune)
            {
                S.Slow=Time+2.5;
                if(Full && S.Protected<=Time) { S.Root=Time+.8; S.Protected=S.Root+4; }
            }
            break;
        case WinterCourt:
            Scale=40;
            if(!C.Pulse && Full)
            {
                Scale+=70;
                if(!A.Immune) A.Push=((C.Point-A.Feet)*FVector(1,1,0)).GetClampedToMaxSize(100);
            }
            break;
        case NoondayRay: Scale=65+(Full && C.Pulse==4 && K==0?100:0); break;
        case Bellfall: Scale=C.Pulse?100:220; break;
        default: break;
        }
        int Extra=0;
        if(C.Id==Frostwake || C.Id==WinterCourt || C.Id==WhiteSquall || C.Id==LongWinter)
            S.Chill=Time+(Level>=100 && Profile.Path==2?4.5:3.);
        if(C.Id==DivineRays && Victims.Num()==1 && Level>=100 && Profile.Path==0) Extra+=60;
        bool Shattered=false;
        if(Level>=20 && (C.Id==DivineRays || C.Id==HighTempest) && S.Chill>Time && S.GlassReady<=Time)
        {
            Extra+=35;
            S.GlassReady=Time+3;
            S.Crack=Time; Shattered=true;
        }
        if(C.Id!=Bellbolt && !C.Pulse && !C.Branded && Mark==A.Id && MarkUses && Time<MarkEnd)
        {
            C.Branded=true;
            --MarkUses;
            Extra+=50+5*(MarkRank-1);
            if(LastMark!=MarkSerial) { Credit(Sunbrand); LastMark=MarkSerial; }
        }
        const int Damage=FMath::Min(A.HP,FMath::Max(1,C.Power*(Scale*(100+5*(C.Rank-1))+100*Extra)/10000));
        const bool Low=A.HP*10<A.MaxHP*3;
        A.HP-=Damage;
        ++Hits;
        Events.Add({C.Id,C.Serial,A.Id,Damage,C.Id==Bellfall?C.Point:C.From,A.Feet,Time,Full});
        FFeedback& Hit=Events.Last();
        Hit.Shattered=Shattered;
        Hit.Pulse=C.Pulse; Hit.Order=K; Hit.Aim=C.Point;
        Hit.LowLife=C.Id==LastLight && Low;
        Hit.Thunder=C.Id==DivineRays && Victims.Num()==1 && Level>=100 && Profile.Path==0;
        Hit.Winter=Level>=100 && Profile.Path==2 &&
            (C.Id==Frostwake || C.Id==WinterCourt || C.Id==WhiteSquall || C.Id==LongWinter);
        Hit.Relay=C.Id==DivineRays && FVector::Dist2D(C.From,A.Feet)>450 && LastRelay==RelaySerial;
        CombatUntil=Time+3;
        if(C.Connected) continue;
        C.Connected=true;
        Credit(C.Id);
        if(Full)
        {
            ++Spends; Reserved=Sun=0;
            if(Level>=65 && Time>=SparkReady)
            {
                SparkReady=Time+10; SparkSerial=C.Serial;
                Hit.AllySpark=Ally>0 && AllyStamina<100;
                if(Ally>0) AllyStamina=FMath::Min(100,AllyStamina+8);
            }
            if(Level>=100 && Profile.Path==1 && C.Id==Sunlance)
            {
                Hit.Dawn=MP<100;
                MP=FMath::Min(100.,MP+8);
            }
        }
        else if(!Reserved && Sun<3 && (C.Id==Bellbolt || ((C.Id==DivineRays || C.Id==Sunlance) && C.Practice>=50)))
        { ++Sun; ++Grants; }
        const bool Core=C.Id==Bellbolt || (!Full && (C.Id==DivineRays || C.Id==Sunlance));
        if(Core && Level>=40 && WayUntil>=Time && WayReady<=Time && Sun<3 && !Reserved)
        {
            Hit.Way=true;
            ++Sun; ++Grants; WayUntil=0; WayReady=Time+8;
        }
        if(Core && Level>=10 && ++Spirit==3)
        {
            Hit.Spirit=MP<100;
            Spirit=0; SpiritAt=Time;
            MP=FMath::Min(100.,MP+4);
        }
        if(C.Id==Bellbolt) MP=FMath::Min(100.,MP+4);
        if(Grace && GraceEnd>Time && Time-LastHeal>=.5)
        {
            --Grace;
            auto Heal=[](int& Life,int Cap)
            {
                if(Life<=0 || Life>=Cap) return 0;
                const int N=FMath::Min(Cap-Life,FMath::Max(1,Cap*3/100));
                Life+=N; return N;
            };
            const int Self=Heal(HP,Windbell::Life(Level));
            const int Other=Heal(Ally,AllyMax);
            if(Self+Other)
            {
                LastHeal=Time;
                if(LastGrace!=GraceSerial) { LastGrace=GraceSerial; Credit(PilgrimsGrace); }
                Events.Add({PilgrimsGrace,GraceSerial,-1,-Self, A.Feet,Feet,Time,false});
                Events.Last().HealedAlly=Other>0;
            }
        }
    }
    if(!Victims.Num() && C.Id==Bellfall)
        Events.Add({C.Id,C.Serial,-1,0,C.Point,C.Point,Time,C.Charged});
    if(!Victims.IsEmpty() && !Reserved) Expire=Time+12;
}
void FState::Resolve()
{
    for(int I=0;I<Pending.Num();)
    {
        auto& C=Pending[I];
        if(C.Due>Time+.000001) { ++I; continue; }
        Pulse(C);
        if(C.Id==DawnOrbit && C.Pulse<2) { ++C.Pulse; C.Due+=.8; continue; }
        if(C.Id==WhiteSquall && C.Charged && !C.Pulse) { ++C.Pulse; C.Due+=.9; continue; }
        if(C.Id==LongWinter && !C.Pulse) { ++C.Pulse; C.Due+=2; continue; }
        if((C.Id==WinterCourt || C.Id==HighTempest) && C.Pulse<3) { ++C.Pulse; C.Due+=1; continue; }
        if(C.Id==NoondayRay && C.Pulse<4) { ++C.Pulse; C.Due+=.3; continue; }
        if(C.Id==Bellfall && C.Charged && !C.Pulse) { ++C.Pulse; C.Due+=.5; continue; }
        if(Reserved==C.Serial) { Reserved=0; if(Time>=Expire) Sun=0; }
        Pending.RemoveAt(I);
    }
}
void FState::Advance(double Delta)
{
    const double Previous=Time;
    Time+=Delta;
    MP=FMath::Min(100.,MP+Delta*(Den>=0 || Time<CombatUntil?2.:12.));
    if(Time>=RelayEnd) RelayUses=0;
    Zones.RemoveAll([this](const auto& Z){return Z.End<=Time || Z.Den!=Den;});
    for(auto& C:Pending) if(C.Id==NoondayRay && !ChannelAim.Equals(C.From))
    {
        const double Angle=FMath::FixedTurn((C.Point-C.From).Rotation().Yaw,(ChannelAim-C.From).Rotation().Yaw,Delta*60);
        C.Point=C.From+FRotator(0,Angle,0).Vector()*800;
    }
    Events.RemoveAll([this](const auto& Event){return Time-Event.Time>.55;});
    if(Time>=Expire && !Reserved) Sun=0;
    if(Time>=MarkEnd) MarkUses=0;
    if(Time>=GraceEnd) Grace=0;
    Resolve();
    if(Lift.Id!=None && Lift.Due<=Time+.000001)
    {
        auto C=Lift;
        Lift={};
        Release(C);
        Resolve();
    }
    if(BusyNow() || Aiming.Id>=0) return;
    if(Queue.Id>=0 || Held.Id>=0)
    {
        const auto Input=Queue.Id>=0?Queue:Held;
        const double Ready=FMath::Max(Busy,Profile.Skills[Input.Id].Ready);
        if(Time+.000001>=Ready) { Queue={}; Start(Input,FMath::Max(Previous,Ready)); }
        return;
    }
    if(!AutoFire || !Profile.Auto || Safe || Selected<0 || Time+.000001<NextBasic) return;
    const auto* A=Find(Selected);
    if(A && A->HP>0 && A->Visible && FVector::Dist2D(Feet,A->Feet)<=700)
        Start({Bellbolt,A->Feet},FMath::Max(Previous,FMath::Max(Busy,NextBasic)));
}
}
