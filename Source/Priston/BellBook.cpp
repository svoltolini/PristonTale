#include "AtlasCanvas.h"
#include "Mage.h"
#include "TownFigure.h"
#include "PristonAudio.h"
#include "ProceduralMeshComponent.h"

namespace
{
const FKey BellKeys[]={EKeys::Q,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven};
const FKey OtherKeys[]={EKeys::Z,EKeys::X,EKeys::Four,EKeys::Five,EKeys::Six};
const TCHAR* OtherLabels[]={TEXT("Z"),TEXT("X"),TEXT("4"),TEXT("5"),TEXT("6")};
const TCHAR* BellLabels[]={TEXT("Q"),TEXT("4"),TEXT("5"),TEXT("6"),TEXT("7")};
}
bool AMarketController::BellInput(FKey Key,EInputEvent Event)
{
    using namespace SunBell;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto& B=Hunt->Caster();
    const bool Lesson=Hunt->Exercise>=0,Down=Event==IE_Pressed;
    if(Lesson && Key==EKeys::Escape && Down)
    {
        Hunt->Exercise=-1;
        Hunt->ClearBellSilk();
        Hunt->Practice={};
        if(Hunt->Magic.IsValid()) Hunt->Magic->ClearAllMeshSections();
        AtlasNavigate(EAtlasPage::Spells);
        return true;
    }
    if(Down && Key==EKeys::H && !Lesson) { SpellCommand(40); return true; }
    if(!bInVale && !Lesson) return false;
    if(Down && Key==EKeys::Escape && (B.Aiming.Id>=0 || B.BusyNow() || Hunt->Solo>=0))
    {
        if(B.Aiming.Id>=0) B.Aiming={};
        else { B.Cancel(); Cancel(); Hunt->ResetSolo(); }
        return true;
    }
    const bool Alternate=B.Profile.AlternateKeys && !Lesson;
    if(Alternate && (Key==EKeys::Q || Key==EKeys::Seven)) return true;
    if(Key==(Alternate?EKeys::Y:EKeys::X) && !Lesson)
    {
        FVector At;
        if(Down && BellAim(At)) Step(At);
        return true;
    }
    if(Down && Key==EKeys::T && !Lesson) { SpellCommand(43); return true; }
    for(int I=0;I<5;++I)
    {
        if(Key!=(Alternate?OtherKeys[I]:BellKeys[I])) continue;
        const int Id=Lesson?Hunt->Exercise:B.Profile.Slots[I];
        if(Id<0 || Hunt->Level<Info(Id).Level) { B.Reject(TEXT("Slot locked")); return true; }
        if(Down && B.Aiming.Id>=0 && B.Aiming.Id!=Id) B.Aiming={};
        if(Event==IE_Released)
        {
            if(B.Aiming.Id==Id)
            {
                FVector Aim;
                B.Aiming={};
                if(BellAim(Aim)) B.Request(Id,Aim);
                else B.Reject(TEXT("Aim at open ground"));
            }
            if(B.Held.Id==Id) B.Held={};
            return true;
        }
        if(!Down) return true;
        FVector Aim=B.Feet;
        const auto& D=Info(Id);
        const bool Local=D.Shape==Radial || D.Shape==Blessing;
        if(Lesson)
        {
            if(Hunt->LessonStep<3) B.Request(Id,B.Contacts[0].Feet,true);
        }
        else if(Local) B.Request(Id,Aim,true);
        else if(D.Shape==Single)
        {
            FVector2D Screen;
            auto* UI=Cast<AMarketHUD>(GetHUD());
            const int Hovered=UI && Pointer(Screen)?UI->SiteAt(UI->LocalPixel(Screen)):-1;
            if(Hovered>=0 && B.Find(Hovered)) Hunt->Target=B.Selected=Hovered;
            if(auto* A=B.Find(B.Selected)) B.Request(Id,A->Feet);
            else B.Reject(TEXT("Select a foe in this fight"));
        }
        else if(BellAim(Aim))
        {
            if(Id==Sunlance && B.Profile.Skills[Id].Practice==100) B.Request(Id,Aim,true);
            else B.Aiming={Id,Aim};
        }
        else B.Reject(TEXT("Aim at open ground"));
        return true;
    }
    return Lesson && Key!=EKeys::P && Key!=EKeys::Pause && Key!=EKeys::MouseX && Key!=EKeys::MouseY;
}

void AMarketController::SpellCommand(int Code)
{
    using namespace SunBell;
    if(PlayerLook()!=3 || bChangingMap) return;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto& B=Hunt->BellCast;
    auto& Book=B.Profile;
    const int Level=Hunt->Level;
    if(Code==40)
    {
        bUniversity=false;
        AtlasNavigate(EAtlasPage::Spells);
        return;
    }
    if(Code==43)
    {
        Book.Auto=!Book.Auto;
        B.AutoFire=Book.Auto && Hunt->Target>=0;
        return;
    }
    if(Code>=50 && Code<55 && bInVale && Atlas.Page==EAtlasPage::World)
    {
        int Id=Book.Slots[Code-50];
        if(Id<0 || Info(Id).Level>Level) return;
        const auto Shape=Info(Id).Shape;
        FVector Pos=B.Feet;
        if(Shape!=Radial && Shape!=Blessing)
        {
            if(!Hunt->Available(Hunt->Target)) { B.Reject(TEXT("Use the spell key to aim")); return; }
            Pos=Hunt->Position(Hunt->Target);
            if(Shape==Ground) { B.Reject(TEXT("Use the spell key to mark ground")); return; }
        }
        B.Request(Id,Pos);
        return;
    }
    if(Atlas.Page!=EAtlasPage::Spells) return;
    if(Code>=0 && Code<Count) { PageSpell=Code; return; }
    if(Code==46 || Code==47)
    {
        PageSpell=FMath::Clamp(PageSpell+(Code==46?-5:5),0,Count-1);
        return;
    }
    if(!B.AtRest() || Hunt->Alert>=0 || Hunt->Solo>=0) return;
    if(Code>=60 && Code<=62 && Level>=100)
    {
        Book.Path=Code-60;
        B.Induction=B.Time;
    }
#if UE_BUILD_DEVELOPMENT
    if(Code>=70 && Code<=71 && !bInVale && !bUniversity)
    {
        int Next=1;
        for(int J=0;J<Count;++J)
        {
            const int Gate=Info(J).Level;
            if(Code==71 && Gate>Level) { Next=Gate; break; }
            if(Gate<Level) Next=Gate;
        }
        if(Code==71 && Level==100) return;
        Hunt->Level=B.Level=Next;
        Hunt->HP=B.HP=Windbell::Life(Next);
        Hunt->XP=0;
        if(Next<Level) Book.Refund();
        PageSpell=0;
        while(PageSpell<Count-1 && Info(PageSpell).Level<Next) ++PageSpell;
        if(Next==100) B.Induction=B.Time;
    }
#endif
    if(Code==48) Book.AlternateKeys=!Book.AlternateKeys;
    if(Code==42) Book.Improve(PageSpell,Level);
    if(Code==44 && !bInVale) Book.Refund();
    if(Code>=50 && Code<55) Book.Equip(PageSpell,Code-50,Level);
    if(Code==45 && bUniversity && !bInVale && Level>=Info(PageSpell).Level && Info(PageSpell).Kind<Passive)
    {
        AtlasBack();
        Hunt->Lesson(*CastChecked<ATraveler>(GetPawn()),PageSpell);
    }
}

void FAtlasCanvas::Spells()
{
    using namespace SunBell;
    const auto& B=Hunt.BellCast;
    const auto& Book=B.Profile;
    const int Id=P.PageSpell,Lv=Hunt.Level;
    const auto& D=Info(Id);
    const auto& Study=Book.Skills[Id];
    const bool Rest=B.AtRest() && Hunt.Alert<0 && Hunt.Solo<0;
    const bool Known=Lv>=D.Level,Active=D.Kind<Passive;
    const float X=W*.5f-569,V=Y*.5f-315,L=X+386,R=706;
    Rect(0,0,W,Y,Shade); Panel(X,V,1138,630);
    Text(P.bUniversity?TEXT("PRISTON UNIVERSITY    /    MASTER ANSELM"):TEXT("CLERIC    /    SUN BELL"),X+36,V+34,1.45,Gold,690);
    Button(TEXT("Close    Esc"),X+946,V+14,166,44,O::Back);
    Line(X+30,V+70,X+1108,V+70,Trim);
    const int First=Id/5*5;
    for(int J=First;J<First+5;++J)
    {
        const auto& Spell=Info(J);
        const auto& S0=Book.Skills[J];
        FString Label=FString::Printf(TEXT("%02d    %s"),Spell.Level,Spell.Name);
        if(Lv>=Spell.Level && Spell.Kind<Passive) Label+=FString::Printf(TEXT("    %d%%"),S0.Practice);
        Button(Label,X+26,V+94+(J-First)*58,325,51,O::Spell,J,J==Id);
    }
    Button(TEXT("‹"),X+26,V+391,80,45,O::Spell,46,false,First>0);
    Button(TEXT("›"),X+271,V+391,80,45,O::Spell,47,false,First+5<Count);
    Text(FString::Printf(TEXT("%d   /   4"),First/5+1),X+189,V+414,1.4,Gold,144,.5);
#if UE_BUILD_DEVELOPMENT
    if(!P.InVale() && !P.bUniversity)
    {
        Button(TEXT("−"),X+674,V+14,59,44,O::Spell,70,false,Rest && Lv>1);
        Text(FString::Printf(TEXT("Test level   %d"),Lv),X+803,V+36,1.2,Mint,137,.5);
        Button(TEXT("+"),X+875,V+14,59,44,O::Spell,71,false,Rest && Lv<100);
    }
#endif
    Text(TEXT("Equipped   ·   Varinha wand"),X+188,V+493,1.36,Mint,304,.5);
    Button(Book.Auto?TEXT("Bellbolt    ·    Automatic"):TEXT("Bellbolt    ·    Off"),X+26,V+530,325,51,O::Spell,43);
    Button(Book.AlternateKeys?TEXT("Keys   Z X 4 5 6   ·   Step Y"):TEXT("Keys   Q 4 5 6 7   ·   Step X"),X+26,V+586,325,34,O::Spell,48,false,Rest);
    Text(D.Name,L,V+116,2.55,Ivory,R-192);
    Text(Known?(Active?FString::Printf(TEXT("Rank %d / 5"),Study.Rank):FString(Id==TheGreatBell?TEXT("Capstone"):TEXT("Passive"))):FString::Printf(TEXT("Level %d"),D.Level),L+R,V+116,1.55,Known?Mint:Warn,186,1);
    Copy(D.Description,L,V+154,R,78,Ivory);
    if(!Active)
    {
        if(Id==TheGreatBell)
        {
            const TCHAR* Titles[]={TEXT("Thunder"),TEXT("Dawn"),TEXT("Winter")};
            const TCHAR* Details[]={TEXT("+60% power on a lone Divine Rays hit"),TEXT("8 MP on an empowered Sunlance hit"),TEXT("+1.5 s Chill duration")};
            for(int J=0;J<3;++J)
            {
                Button(Titles[J],L,V+250+J*70,194,56,O::Spell,60+J,Known && Book.Path==J,Rest && Known);
                Text(Details[J],L+216,V+277+J*70,1.31,Ivory,R-226);
            }
        }
        else Text(Known?TEXT("Always active    ·    No slot or mastery point required"):TEXT("Unlocks automatically at the listed level."),L,V+271,1.35,Mint,R);
        return;
    }
    FStudy Trained=Study; Trained.Practice=100;
    Text(FString::Printf(TEXT("Practice   %d%%      ·      %d MP      ·      %.3f s between casts"),Study.Practice,Study.Cost(Id),Study.Interval(Id)),L,V+246,1.39,Gold,R);
    Rect(L,V+270,R,6,Teal); Rect(L,V+270,R*Study.Practice*.01,6,Gold);
    Text(FString::Printf(TEXT("At 100%%    %d MP   /   %.3f s     ·     %d ms lift   /   %d ms recovery"),Trained.Cost(Id),Trained.Interval(Id),D.Lift,D.Action-D.Lift),L,V+301,1.26,Mint,R);
    Text(Study.Practice==100?TEXT("Fully trained"):Id<=Sunlance && Study.Practice<50?TEXT("At 50% a normal hit builds Resonance. At 100% hold the key."):
        D.Kind==Strike?TEXT("Each successful cast shortens the wait. At 100% there is no extra wait."):TEXT("Effective use shortens your cooldown."),L,V+336,1.22,Muted,R);
    Text(FString::Printf(TEXT("Mastery    %d available    ·    %s"),Book.Free(Lv),Id==PilgrimsGrace?TEXT("Each rank cuts 1 s"):Id==Hush?TEXT("Each rank cuts 0.75 s"):Id==Sunbrand?TEXT("+5% power per trigger per rank"):Id==StormRelay?TEXT("+1 s duration per rank"):TEXT("Each rank adds 5% damage")),L,V+381,1.32,Ivory,R);
    auto Trial=Book;
    Button(TEXT("Raise rank"),L,V+405,193,48,O::Spell,42,false,Rest && Trial.Improve(Id,Lv));
    Button(TEXT("Refund all"),L+201,V+405,174,48,O::Spell,44,false,Rest && !P.InVale());
    if(P.bUniversity) Button(Study.Lesson?TEXT("Replay practical"):TEXT("Practical    +10%"),L+383,V+405,R-383,48,O::Spell,45,true,Rest && Known && Active);
    Text(Rest?TEXT("Equip in a slot    ·    Select an occupied slot to swap"):TEXT("Finish the encounter to change equipment"),L,V+488,1.32,Rest?Ivory:Warn,R);
    for(int J=0;J<5;++J)
    {
        const int Spell=Book.Slots[J];
        const bool Open=Spell>=0 && Info(Spell).Level<=Lv;
        Button(Book.AlternateKeys?OtherLabels[J]:BellLabels[J],L+J*142,V+513,134,44,O::Spell,50+J,Id==Spell,Rest && Active && Known && (J==4)==(D.Kind==Ultimate));
        Text(Open?Info(Spell).Name:TEXT("Locked"),L+67+J*142,V+579,1.16,Open?Gold:Muted,133,.5);
    }
}
void FAtlasCanvas::BellBar()
{
    using namespace SunBell;
    const auto& B=Hunt.Caster();
    const bool Lesson=Hunt.Exercise>=0;
    const float V=Y-143,L=W*.5f-522;
    H.RibbonBounds=Box(L,V,1044,137);
    Panel(L,V,1044,135);
    auto Orb=[&](float X,int Value,int Max,C Dye0,const TCHAR* Label)
    {
        for(int I=-47;I<=47;++I)
        {
            const float Span=FMath::Sqrt(float(48*48-I*I));
            Rect(X-Span,V+66+I,2*Span,1.1f,I>47-94.f*Value/Max?Dye0:Deep);
        }
        for(int J=0;J<40;++J)
        {
            const float A=J*UE_TWO_PI/40,K=A+UE_TWO_PI/40;
            Line(X+50*FMath::Cos(A),V+66+50*FMath::Sin(A),X+50*FMath::Cos(K),V+66+50*FMath::Sin(K),Gold,2);
        }
        Text(Label,X,V+50,1.1,Ivory,84,.5);
        Text(FString::FromInt(Value),X,V+77,1.94,Ivory,86,.5);
    };
    Orb(L+66,Lesson?B.HP:Hunt.HP,Windbell::Life(Hunt.Level),C(.46,.024,.028),TEXT("HP"));
    Orb(L+977,int(B.MP+.000001),100,C(.015,.18,.53),TEXT("MP"));
    for(int I=0;I<5;++I)
    {
        const int Id=Lesson?(I==0?Hunt.Exercise:-1):B.Profile.Slots[I];
        const float X=L+135+I*122;
        const bool Known=Id>=0 && Info(Id).Level<=Hunt.Level;
        const auto& Skill=B.Profile.Skills[FMath::Max(0,Id)];
        const double Wait=FMath::Max(B.Busy,Skill.Ready)-B.Time;
        const bool Ready=Known && Wait<=.12 && B.MP>=Skill.Cost(Id);
        const auto Bounds=Button(Known?Info(Id).Name:I==4?TEXT("Ultimate"):TEXT("Locked"),X,V+39,116,49,O::Spell,50+I,Ready,Known);
        if(Known && B.Sun==3 && Info(Id).Kind!=Aid)
            Border(Bounds,Gold,Opt.Still?2.4f:2.4f+.8f*FMath::Sin(float(B.Time*4)));
        Text(!Lesson && B.Profile.AlternateKeys?OtherLabels[I]:BellLabels[I],X+58,V+24,1.22,Gold,102,.5);
        if(Known) Text(Wait>0?FString::Printf(TEXT("%.2f s"),Wait):FString::Printf(TEXT("%d MP"),Skill.Cost(Id)),X+58,V+108,1.24,Ready?Mint:Warn,109,.5);
    }
    Button(TEXT("Spells  H"),L+754,V+13,118,42,O::Spell,40);
    Button(B.Profile.Auto?TEXT("T   Auto"):TEXT("T   Manual"),L+754,V+59,118,40,O::Spell,43);
    const TCHAR* StepKey=B.Profile.AlternateKeys?TEXT("Y"):TEXT("X");
    Text(B.Time<B.StepReady?FString::Printf(TEXT("%s  %.1f"),StepKey,B.StepReady-B.Time):FString::Printf(TEXT("%s    Veil Step"),StepKey),L+813,V+111,1.08,Ivory,118,.5);
    Rect(L+754,V+123,1.18*Bag.Stamina(),4,Mint);
    for(int J=0;J<3;++J) Glyph(0,L+900,V+31+J*32,12,B.Sun>J?Gold:Trim);
    if(B.Sun && B.Expire-B.Time<3) Text(FString::FromInt(FMath::CeilToInt(B.Expire-B.Time)),L+900,V+117,1,Ivory,32,.5);
    FString Tip;
    if(Lesson) Tip=Hunt.LessonStep>=3?TEXT("Practical complete    ·    Esc to return"):Hunt.LessonStep==0?TEXT("Anselm    ·    Press Q to practise on the projections    ·    Esc to leave"):TEXT("Trained rhythm    ·    Hold Q for two connected downstrokes");
    else if(B.ReasonEnd>B.Time) Tip=B.Reason;
    else if(B.Aiming.Id>=0) Tip=TEXT("Release to cast    ·    Esc to cancel");
    else if(B.Grace) Tip=FString::Printf(TEXT("Pilgrim’s Grace    × %d"),B.Grace);
    else if(B.Time-B.SpiritAt<.8) Tip=TEXT("Clear Spirit    +4 MP");
    else if(B.SparkReady-B.Time>9) Tip=TEXT("Shared Spark    +8 stamina");
    else if(B.WayReady-B.Time>7) Tip=TEXT("Wayfarer    +1 Resonance");
    else if(B.MarkUses) Tip=FString::Printf(TEXT("Sunbrand    × %d"),B.MarkUses);
    else if(B.RelayUses) Tip=FString::Printf(TEXT("Storm Relay    × %d"),B.RelayUses);
    if(!Lesson && B.Contacts.ContainsByPredicate([&B](const auto& A0)
        { const auto* State=B.Status.Find(A0.Id); return State && B.Time-State->Crack<.7; }))
        Tip=TEXT("Stormglass    ·    Shatter");
    if(Hunt.Level>=100) Text(B.Profile.Path==0?TEXT("Thunder"):B.Profile.Path==1?TEXT("Dawn"):TEXT("Winter"),L+977,V+104,1.05,Gold,87,.5);
    if(!Lesson && B.Contacts.ContainsByPredicate([](const auto& A0){return A0.Interruptible;}))
        Tip=Hunt.Level>=14?TEXT("Enemy casting    ·    Hush can interrupt"):TEXT("Enemy casting");
    if(!Lesson && !B.Contacts.Num() && B.UnlockUntil>B.Time)
        Tip=FString::Printf(TEXT("Level %d    ·    %s    ·    H opens your spellbook"),Info(B.Unlock).Level,Info(B.Unlock).Name);
    if(Tip.Len())
    {
        Rect(W*.5-337,65,674,43,Ink);
        Text(Tip,W*.5,86,1.38,Gold,659,.5);
    }
}
