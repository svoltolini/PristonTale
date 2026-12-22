// Development only. Each simulation owns a fresh traveller and one stable den.
// Reuse the field resolver, including action, contact and proficiency deadlines.
static bool BellProof(bool Wand)
{
    using namespace SunBell;
    auto New=[Wand](int Level)
    {
        FState B;
        B.Level=Level; B.MP=90; B.Den=0; B.Selected=1;
        B.HP=Windbell::Life(Level); B.Profile.Auto=false; B.Profile.Wand=Wand;
        B.Contacts.Add({1,100000,100000,FVector(200,0,0),false,true,true});
        return B;
    };
    auto Run=[](FState& B,int Frames)
    {
        for(int I=0;I<Frames;++I) B.Advance(1./100);
    };
    auto Use=[&](FState& B,int Id,int Frames)
    {
        const int Before=B.Starts;
        if(!B.Request(Id,B.Contacts[0].Feet)) return false;
        Run(B,Frames);
        return B.Starts==Before+1;
    };
    int Strikes=0,Actives=0;
    for(int Id=0;Id<Count;++Id)
    {
        const auto& D=Info(Id);
        auto B=New(D.Level-1);
        auto Require=[&](bool Pass,const TCHAR* What)
        {
            if(!Pass) UE_LOG(LogTemp,Error,TEXT("BELL_FAIL id=%d %s hits=%d credits=%d MP=%.3f time=%.3f"),Id,What,B.Hits,B.Credits,B.MP,B.Time);
            return Pass;
        };
        if(B.Request(Id,{}) || B.Profile.Equip(Id,D.Kind==Ultimate?4:0,B.Level)) return false;
        B=New(D.Level);
        if(D.Kind<Passive)
        {
            ++Actives;
            if(!B.Profile.Equip(Id,D.Kind==Ultimate?4:0,D.Level)) return false;
            FProfile Study=B.Profile;
            for(int R=2;R<=5;++R) if(!Study.Improve(Id,100) || Study.Skills[Id].Rank!=R) return false;
            if(Study.Improve(Id,100) || !Study.Graduate(Id) || Study.Graduate(Id)) return false;
            Study.Refund();
            if(Study.Free(100)!=25 || Study.Skills[Id].Practice!=10) return false;
            FStudy Card;
            const double Original=Card.Interval(Id);
            for(int J=0;J<=100;++J)
            {
                Card.Practice=J;
                if(Card.Interval(Id)>Original+.00001 || Card.Interval(Id)+.00001<D.Action*.001) return false;
            }
            if(D.Kind==Strike)
            {
                ++Strikes;
                auto Repeat=New(D.Level);
                Repeat.Profile.Skills[Id].Practice=100;
                if(!Use(Repeat,Id,(D.Action-100)/10) || !Repeat.Request(Id,Repeat.Contacts[0].Feet)) return false;
                Run(Repeat,11);
                if(!Require(Repeat.Starts==2 && FMath::Abs(Repeat.Pose.Start-D.Action*.001)<.00001,TEXT("continuous strike"))) return false;
            }
            else if(Card.Interval(Id)<=D.Action*.001) return false;
            B.Sun=3; B.Expire=12;
            if(Id==PilgrimsGrace) { B.HP-=9; B.Ally=42; B.AllyMax=100; }
            if(Id==StormRelay) B.Contacts[0].Feet.X=590;
            if(Id==LastLight) B.Contacts[0].HP=20000;
            if(Id==DawnOrbit) B.Contacts[0].Immune=true;
            if(!Require(Use(B,Id,410),TEXT("cast"))) return false;
            if(Id==Sunbrand || Id==StormRelay || Id==PilgrimsGrace)
            {
                if(B.Profile.Skills[Id].Practice || B.Sun!=3 || !Use(B,DivineRays,100)) return false;
            }
            const int Pulses=Id==NoondayRay?5:Id==WinterCourt || Id==HighTempest?4:Id==DawnOrbit?3:
                Id==WhiteSquall || Id==LongWinter || Id==Bellfall?2:Id==Hush?0:1;
            if(!Require(B.Profile.Skills[Id].Practice==1 && B.Hits==Pulses,TEXT("effective result"))) return false;
            if(Id==Hush && (B.Find(1)->Interruptible || B.Status.FindChecked(1).Silence<1.61)) return false;
            if(Id==PilgrimsGrace && (B.Ally!=45 || B.Grace!=2)) return false;
            if(Id==StormRelay && B.RelayUses!=1) return false;
            if(Id==Sunbrand && B.MarkUses!=2) return false;
            if(Id==LastLight && 20000-B.Find(1)->HP!=8*Windbell::Strength(80)) return false;
            if(D.Kind==Ultimate && (B.Spends!=1 || B.Request(Id==LastLight?LongWinter:LastLight,{}))) return false;
        }
        else
        {
            if(B.Request(Id,{}) || B.Profile.Improve(Id,100)) return false;
            switch(Id)
            {
            case ClearSpirit:
                B.MP=10; B.AutoFire=B.Profile.Auto=true; Run(B,190);
                if(B.Basics!=3 || B.Spirit || B.SpiritAt<1.85 || FMath::Abs(B.MP-29.8)>.001) return false;
                break;
            case Stormglass:
                B.Contacts[0].Immune=true;
                if(!Use(B,Frostwake,50) || !Use(B,DivineRays,100) || B.Status.FindChecked(1).Crack<1 ||
                    B.Status.FindChecked(1).Root || B.Status.FindChecked(1).Slow) return false;
                break;
            case Wayfarer:
                B.WayUntil=3;
                if(!Use(B,DivineRays,100) || B.Sun!=1 || B.WayReady<8) return false;
                break;
            case SharedSpark:
                B.Sun=3; B.Expire=12; B.Ally=10; B.AllyStamina=25;
                if(!Use(B,NoondayRay,170) || !B.SparkSerial || B.AllyStamina!=33) return false;
                break;
            case TheGreatBell:
                if(!Use(B,DivineRays,100) || 100000-B.Find(1)->HP!=Windbell::Strength(100)*210/100) return false;
                B=New(100); B.Profile.Path=1; B.Sun=3; B.Expire=12;
                if(!Use(B,Sunlance,100) || FMath::Abs(B.MP-84)>.01) return false;
                B=New(100); B.Profile.Path=2;
                if(!Use(B,Frostwake,50) || FMath::Abs(B.Status.FindChecked(1).Chill-4.81)>.01) return false;
                break;
            default: return false;
            }
        }
        UE_LOG(LogTemp,Display,TEXT("BELL_UNLOCK wand=%d level=%d id=%d name=%s hits=%d practice=%d PASS"),int(Wand),D.Level,Id,D.Name,B.Hits,B.Profile.Skills[Id].Practice);
    }
    auto B=New(100);
    if(!Use(B,NoondayRay,58)) return false;
    B.Cancel(); Run(B,150);
    if(B.Hits!=2 || B.Profile.Skills[NoondayRay].Ready<B.Time || B.Profile.Skills[NoondayRay].Practice!=1) return false;
    B=New(7); B.Sun=3; B.Expire=12;
    Use(B,Bellfall,100);
    B.Contacts[0].Feet.X=600; Run(B,60);
    if(B.Hits!=1 || B.Spends!=1) return false;
    B=New(7); B.Sun=3; B.Expire=12;
    Use(B,Bellfall,60); B.Den=-1; Run(B,120);
    if(B.Hits || B.Sun!=3 || B.Credits) return false;
    B=New(2); B.AutoFire=B.Profile.Auto=true; Run(B,23);
    B.Contacts[0].HP=0; B.Cancel(); Run(B,60);
    if(B.Hits || B.Sun) return false;
    B=New(3); B.Ally=B.AllyMax=100;
    Use(B,PilgrimsGrace,50); Use(B,DivineRays,100);
    if(B.Profile.Skills[PilgrimsGrace].Practice) return false;
    B=New(14); B.Contacts[0].Interruptible=false;
    Use(B,Hush,20);
    if(B.Credits || B.Releases) return false;
    B=New(5); B.Profile.Skills[Frostwake].Practice=100;
    B.Sun=3; B.Expire=12; Use(B,Frostwake,50);
    const double End=B.Status.FindChecked(1).Root;
    B.Sun=3; Use(B,Frostwake,50);
    if(B.Status.FindChecked(1).Root!=End) return false;
    B=New(30); B.Contacts[0].Feet.X=575; Use(B,StormRelay,50);
    B.Contacts[0].RelaySight=false; Use(B,DivineRays,100);
    if(B.Hits || B.Credits || B.RelayUses!=2) return false;
    B=New(100); Use(B,HighTempest,100);
    if(!B.Profile.Equip(LastLight,4,100) || B.Request(LastLight,B.Contacts[0].Feet)) return false;
    UE_LOG(LogTemp,Display,TEXT("BELL_GUARDS interrupts miss expiry immune lockout delayed practice ranks refund strikes=%d actives=%d"),Strikes,Actives);
    return Strikes==8 && Actives==15;
}
