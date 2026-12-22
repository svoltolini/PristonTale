#include "AtlasCanvas.h"
#include "MarketPlay.h"
#include "Windbell.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Canvas.h"
#include "Engine/GameInstance.h"
#include "Components/MeshComponent.h"

int AMarketHUD::LapAt(FVector2D P) const
{
    return LapBounds.IndexOfByPredicate([P](const FBox2D& Box){return Box.IsInside(P);});
}

int AMarketHUD::SiteAt(FVector2D P) const
{
    for(const auto& Tag:SiteTags) if(Tag.Label.bIsValid && Tag.Label.IsInside(P)) return Tag.Index;
    for(const auto& Tag:SiteTags) if(Tag.Body.IsInside(P)) return Tag.Index;
    return INDEX_NONE;
}

void FAtlasCanvas::Book()
{
    using namespace Windbell;
    const float Width=FMath::Min(W-50,1100+220*(T-1)),X=(W-Width)*.5,V=(Y-700)*.5;
    Rect(0,0,W,Y,Shade); Panel(X,V,Width,700);
    const float L=X+26,R=X+Width-26,D=(Width-82)*.38f,Z=L+D+32;
    Glyph(7,L+18,V+45,17,Gold);
    Text(TEXT("Windbell   ·   Field guide"),L+58,V+45,1.9*T,Gold,Width-280);
    Button(TEXT("Close   B"),R-178,V+15,178,57,O::Back);
    Rect(L,V+86,R-L,1,Trim);
    TArray<int,TInlineAllocator<20>> Kinds;
    for(int J=1;J<Sweetleaf;++J) if(InRoster(J)) Kinds.Add(J);
    Kinds.Sort([](int A0,int B0){return Windbell::HuntRank(A0)<Windbell::HuntRank(B0);});
    if(!Kinds.Contains(U.Creature)) U.Creature=Kinds.Num()?Kinds[0]:0;
    if(!Kinds.Num()) Copy(TEXT("The fields are quiet. Gather Sweetleaf and Silver rush beside the trails."),L,V+141,R-L,230,Ivory);
    else
    {
        const int Shown=FMath::Min(int((398-Row)/(Row+4)),Kinds.Num());
        Pager(L,V+505-Row,D,Kinds.Num(),Shown);
        for(int J=0;J<Shown;++J)
        {
            const int K=Kinds[J+U.Scroll];
            Button(Roster[K-1].Name,L,V+104+J*(Row+4),D,Row,O::Creature,K,K==U.Creature,true,100+K);
        }
        const auto& Entry=Roster[U.Creature-1];
        const int Rank=HuntRank(U.Creature);
        const C Dye=C::FromSRGBColor(FColor(Entry.Tint>>16,Entry.Tint>>8,Entry.Tint));
        Glyph(100+U.Creature,Z+34,V+152,30,Dye);
        Text(Entry.Name,Z+93,V+148,1.97*T,Ivory,R-Z-98);
        Text(Entry.Caster?TEXT("Ranged and close attacks"):TEXT("Close attacks"),Z,V+223,Body,Muted,R-Z);
        Text(FString::Printf(TEXT("Solo    ·    %d HP    ·    %d per hit"),Health(Rank),Hit(Rank)),Z,V+283,Body,Ivory,R-Z);
        Text(FString::Printf(TEXT("Win    ·    %d XP    ·    %s"),Reward(Rank),*Coins(Entry.Coins)),Z,V+345,Body,Gold,R-Z);
        Text(FString::Printf(TEXT("%s    × %d in bag"),Entry.Loot,Hunt.Bag[U.Creature]),Z,V+404,Body,Mint,R-Z);
        Text(Tells[U.Creature-1].Hint,Z,V+504,Body*.88f,Mint,R-Z);
        int Active=0,Seconds=MAX_int32;
        for(int J=0;J<Sites().Num();++J)
        {
            if(Sites()[J].Kind!=U.Creature || Sites()[J].Pack>=0) continue;
            if(Hunt.Available(J)) ++Active;
            else if(Hunt.Cooldown.IsValidIndex(J) && Hunt.Cooldown[J]<1.e5f) Seconds=FMath::Min(Seconds,FMath::CeilToInt(Hunt.Cooldown[J]));
        }
        Text(Seconds==MAX_int32?FString::Printf(TEXT("Active solo dens   ·   %d"),Active):
            FString::Printf(TEXT("%d active   ·   Returns in %d s if clear"),Active,Seconds),Z,V+467,Body,Muted,R-Z);
    }
    Rect(L,V+528,R-L,1,Trim);
    Text(FString::Printf(TEXT("Sweetleaf   × %d      Silver rush   × %d"),Hunt.Bag[Sweetleaf],Hunt.Bag[Rush]),L,V+576,Body,Mint,R-L);
    Text(FString::Printf(TEXT("%d %s    ·    %s earned from hunts"),Hunt.Wins,Hunt.Wins==1?TEXT("win"):TEXT("wins"),*Coins(Hunt.GoldEarned)),L,V+644,Body,Ivory,(R-L)*.67);
    Text(TEXT("Purse   ·   ")+Coins(Bag.Coins()),R,V+644,Body,Gold,(R-L)*.31,1);
}

void FAtlasCanvas::HuntLabels()
{
    using namespace Windbell;
    const FVector Here=P.GetPawn()->GetActorLocation();
    const int Target=Hunt.Target;
    const bool Alert=Hunt.Packs.IsValidIndex(Hunt.Alert);
    const float Base=Y-(T>1.45?188:150)-Row-6;
    const float Top=Base-Row-6;
    FString Hint;
    if(Alert)
    {
        const auto& Pack=Hunt.Packs[Hunt.Alert];
        const int InReach=P.PlayerLook()==3?Hunt.BellCast.Contacts.Num():Hunt.NearbyEnemies(Here);
        const FString Action=Hunt.ChargingStars()?FString::Printf(TEXT("Starfall   × %d"),Hunt.Stars.Num()):
            FString::Printf(TEXT("%d in range"),InReach);
        Hint=FString::Printf(TEXT("%s × %d   ·   %s   ·   Run away to escape"),Sites()[Pack.First].Name(),Pack.Alive,*Action);
    }
    else if(Hunt.Available(Target))
    {
        const auto& Site=Sites()[Target];
        Hint=Hunt.EnemyHP?FString::Printf(TEXT("%s   ·   %d / %d HP   ·   Esc to retreat"),Site.Name(),Hunt.EnemyHP,Health(HuntRank(Site.Kind))):
            FString::Printf(TEXT("%s %s   ·   Esc to cancel"),Site.Plant()?TEXT("Gathering"):TEXT("Approaching"),Site.Name());
    }
    else if(const int J=Hunt.NearestPack(Here); J>=0 && FVector::Dist2D(Here,Clearings[J].Centre())<2140)
        Hint=TEXT("Pack ahead   ·   They defend the clearing together");
    else if(Safe(Here)) Hint=Bag.Health()<Bag.MaxHealth()?TEXT("Safe road   ·   Recovering HP"):TEXT("Safe road   ·   East Bell leads home");
    else if(Opt.Tips && U.ShowTip && Hunt.NoticeLeft<=0) Hint=TEXT("Click a creature to hunt or a herb to gather");
    int Actor=Target;
    if(Alert)
    {
        const auto& Group=Hunt.Packs[Hunt.Alert];
        for(int I=Group.First;I<Group.First+Group.Size;++I)
            if(Hunt.Animals[I].Move.Live && Hunt.Animals[I].Move.Major) { Actor=I; break; }
    }
    if(Hunt.Available(Actor) && !Sites()[Actor].Plant())
    {
        const auto& Site=Sites()[Actor];
        const auto& Enemy=Hunt.Animals[Actor];
        const auto& Tactic=Enemy.Move;
        if(Tactic.Live || Tactic.Fade>0)
        {
            const TCHAR* Verb=Tactic.Broken?TEXT("Interrupted"):!Tactic.Live?(Tactic.Hit?TEXT("Recovering"):TEXT("Missed")):
                Site.Kind==BellThief && Tactic.Major && Tactic.Left>.51f?TEXT("Feint"):
                Tactic.Major?Tells[Site.Kind-1].Name:Tactic.Spell?TEXT("Shot"):TEXT("Swipe");
            const auto& Caster=Hunt.BellCast;
            const auto& Hush=SunBell::Info(SunBell::Hush);
            const auto& Skill=Caster.Profile.Skills[SunBell::Hush];
            const double Delay=FMath::Max3(0.,Caster.Busy-Caster.Time,Skill.Ready-Caster.Time);
            const bool CanBreak=Tactic.Breakable() && P.PlayerLook()==3 && Actor==Target &&
                Caster.Selected==Actor && Caster.Level>=Hush.Level && !Caster.Safe &&
                Caster.MP+1.e-6>=Skill.Cost(SunBell::Hush) && Caster.Time>=Caster.StepEnd &&
                Delay<=.120001 && Delay+.001*Hush.Lift<Tactic.Left-Tactic.Flight &&
                Caster.Contacts.ContainsByPredicate([&](const auto& Contact)
                {
                    return Contact.Id==Actor && Contact.Visible && Contact.Interruptible &&
                        FVector::Dist2D(Caster.Feet,Contact.Feet)<=Hush.Reach;
                });
            Hint=FString::Printf(TEXT("%s   ·   %d HP   ·   %s%s"),Site.Name(),Site.Pack<0?Hunt.EnemyHP:Enemy.HP,Verb,CanBreak?TEXT("   × Hush"):TEXT(""));
        }
    }
    auto Banner=[&](const FString& Label,float Y0,C Colour)
    {
        if(Label.IsEmpty()) return;
        const float D=FMath::Min(Measure(Label,Body)+38,W-76);
        Rect((W-D)*.5,Y0,D,Row,Ink);
        Text(Label,W*.5,Y0+Row*.5,Body,Colour,D-26,.5);
    };
    if(Bag.Health()*4<=Bag.MaxHealth()) Hint=TEXT("Low HP   ·   ")+Hint;
    const bool Fighting=Hunt.Available(Actor) && !Sites()[Actor].Plant() &&
        (Hunt.Animals[Actor].Move.Live || Hunt.Animals[Actor].Move.Fade>0);
    // The Cleric owns y=65..108 for casting and spell feedback.
    const bool ClericBar=P.PlayerLook()==3;
    const float ActionTop=ClericBar?115.f:80.f;
    Banner(Hint,Fighting?ActionTop:Base,Alert || Bag.Health()*4<=Bag.MaxHealth()?Warn:Gold);
    if(Hunt.NoticeLeft>0 && P.LessonNotice().IsEmpty() && U.RoomUntil<FPlatformTime::Seconds() &&
        P.MusicNotice()<=H.GetWorld()->GetTimeSeconds() && !H.OverRibbon(Mouse)) Banner(Hunt.Notice,Top,Mint);

    TArray<FBox2D,TInlineAllocator<32>> Occupied;
    if(Fighting)
    {
        const float D=FMath::Min(Measure(Hint,Body)+38,W-76);
        Occupied.Add(Box((W-D)*.5,ActionTop,D,Row));
        if(ClericBar) Occupied.Add(Box(W*.5-337,65,674,43));
        // Keep the player and the offered escape path legible in a crowd.
        auto Reserve=[&](FVector Point)
        {
            Point.Z=Windbell::Height(Point.X,Point.Y)+6;
            const auto At=H.Project(Point);
            if(At.Z>0) Occupied.Add(Box(At.X/S-47,At.Y/S-21,94,42));
        };
        Reserve(Here);
        if(Alert && Hunt.Packs[Hunt.Alert].OpenSides) Reserve(Hunt.Packs[Hunt.Alert].OpeningPoint);
    }
    auto Clear=[&](FBox2D Box)
    {
        if(Box.Min.X<5 || Box.Max.X>(W-5)*S || Box.Min.Y<5 || Box.Max.Y>Top*S ||
           Box.Intersect(H.ClockBounds) || (Box.Max.X>(W-245)*S && Box.Min.Y<415*S)) return false;
        for(const auto& Hit:U.Hits) if(Hit.Box.Intersect(Box)) return false;
        for(const auto& Other:Occupied) if(Other.Intersect(Box)) return false;
        return true;
    };
    const float Since=Hunt.StarAge-UWindbellHunt::StarTime;
    if(Since>=0 && Since<.93f)
        for(const auto& Star:Hunt.Stars)
        {
            if(!Star.Damage) continue;
            const auto At=H.Project(Star.Point+FVector(0,0,118+(Opt.Still?0:Since*47)));
            if(At.Z<=0) continue;
            for(int J=0;J<4;++J)
            {
                const auto B=Box(At.X/S-38*T,At.Y/S-J*35*T,76*T,34*T);
                if(!Clear(B)) continue;
                Occupied.Add(B);
                const FVector2D Mid=B.GetCenter()/S;
                Rect(Mid.X-38*T,Mid.Y-17*T,76*T,34*T,Ink);
                Text(FString::Printf(TEXT("−%d"),Star.Damage),Mid.X,Mid.Y,Body,Mint,68*T,.5);
                break;
            }
        }
    TArray<int,TInlineAllocator<48>> Visible;
    for(int J=0;J<Sites().Num();++J)
        if(Hunt.Available(J) && FVector::DistSquared2D(Here,Hunt.Position(J))<FMath::Square(4250.)) Visible.Add(J);
    Visible.Sort([&](int A0,int B0)
    {
        if(A0==B0) return false;
        if(A0==Target || B0==Target) return A0==Target;
        return FVector::DistSquared2D(Here,Hunt.Position(A0))<FVector::DistSquared2D(Here,Hunt.Position(B0));
    });
    for(int Index:Visible)
    {
        const auto& Site=Sites()[Index];
        const bool Member=Alert && Site.Pack==Hunt.Alert, Selected=Target==Index;
        const FVector Place=!Site.Plant() && Hunt.Models.IsValidIndex(Index) && Hunt.Models[Index].IsValid()?
            Hunt.Models[Index]->GetComponentLocation():Hunt.Position(Index);
        const auto Feet=H.Project(Place), Head=H.Project(Place+FVector(0,0,Site.Plant()?112:Site.Species().Size+13));
        if(Feet.Z<=0 || Head.Z<=0 || Head.Y>=Top*S || Feet.Y<10) continue;
        const float Pad=FMath::Max(13.f*S,float(Feet.Y-Head.Y)*(Site.Kind==Rare?.60f:.35f));
        const FBox2D BodyBox(FVector2D(Feet.X-Pad,Head.Y),FVector2D(Feet.X+Pad,FMath::Min(Feet.Y+8*S,double(Top*S))));
        const bool Hot=BodyBox.IsInside(Mouse);
        const int Full=Site.Plant()?1:Health(HuntRank(Site.Kind));
        const int Now=Selected && Hunt.EnemyHP?Hunt.EnemyHP:Member?Hunt.Animals[Index].HP:Full;
        const FString Words=Selected && !Site.Plant()?FString::Printf(TEXT("%s   %d/%d"),Site.Name(),Now,Full):FString(Site.Name());
        const float D=Measure(Words,Body)+22;
        const float X=Head.X/S-D*.5;
        float B=Head.Y/S-Row-6;
        bool Show=!(Fighting && Actor==Index) && (Hot || Selected || Site.Plant() || Box(X,B,D,Row).IsInside(Mouse));
        auto Label=Box(X,B,D,Row);
        if(Show && !Clear(Label)) { B-=Row+2; Label=Box(X,B,D,Row); Show=Clear(Label); }
        H.SiteTags.Add({Index,Show?Label:FBox2D(ForceInit),BodyBox});
        if(Show)
        {
            Occupied.Add(Label);
            Rect(X,B,D,Row,Ink);
            Text(Words,X+D*.5,B+Row*.44,Body,Site.Plant()?Mint:Selected?Gold:Ivory,D-16,.5);
        }
        if(!Site.Plant() && (Member || Show || FVector::Dist2D(Here,Place)<1450))
        {
            const float Len=Show?D:70,L=Head.X/S-Len*.5,Y0=Show?B+Row-6:Head.Y/S-10;
            if(!Show && !Clear(Box(L,Y0,Len,9))) continue;
            if(!Show) Occupied.Add(Box(L,Y0,Len,9));
            if(Site.Kind==Rare && (Show || (Fighting && Actor==Index)))
            {
                Rect(L-3,Y0-2,Len+6,12,Gold);
                for(float Edge:{L-5,L+Len}) Rect(Edge,Y0-5,5,18,Gold);
            }
            Rect(L,Y0,Len,9,Ink);
            Rect(L+1,Y0+1,(Len-2)*Now/Full,6,C(.91,.13,.06));
            if(Member && Hunt.CanStrikeStar(Index,Here)) Rect(L,Y0+7,Len,2,Mint);
        }
    }
}
