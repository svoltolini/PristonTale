// Development spell gallery in the playable Vale. Use the normal action clock,
// pending pulse list and landing tests on durable practice targets.
if(Flag(TEXT("WandBook")))
{
    struct FTrial { int Id,Variant; double Length; };
    static constexpr FTrial Tests[]={
        {DivineRays,0,1.21},{DivineRays,1,1.21},{Sunlance,0,1.16},{Sunlance,1,1.16},
        {PilgrimsGrace,0,3.18},{Frostwake,0,1.49},{Frostwake,1,1.68},{Bellfall,0,1.87},{Bellfall,1,2.28},
        {ClearSpirit,0,2.61},{Hush,0,1.35},{Sunbrand,0,3.08},{Stormglass,0,1.98},
        {WinterCourt,0,4.81},{WinterCourt,1,4.81},{StormRelay,0,2.07},
        {NoondayRay,0,2.11},{NoondayRay,1,2.11},{Wayfarer,0,1.91},
        {DawnOrbit,0,2.48},{DawnOrbit,1,2.48},{WhiteSquall,0,3.91},{WhiteSquall,1,3.91},
        {SharedSpark,1,1.42},{HighTempest,0,4.96},{HighTempest,1,4.96},{LastLight,0,1.78},
        {LastLight,1,1.78},{LongWinter,0,3.18},{LongWinter,1,3.18},
        {TheGreatBell,0,1.35},{TheGreatBell,1,1.35},{TheGreatBell,2,1.67},
        {NoondayRay,3,1.81},{Hush,3,1.1},{Sunbrand,3,8.8},{PilgrimsGrace,3,6.8},{StormRelay,3,8.9}
    };
    if(Stage==199){ Finish(); return; }
    const bool StormStudy=Flag(TEXT("TempestStudy"));
    if(Stage==0)
    {
        if(StormStudy) S.Mode=24;
        Hunt->Projection=true;
        Player->Zoom((Player->Distance()-854.f)/95.f);
        Player->Orbit((StormStudy && Flag(TEXT("WandFront"))?-56:124)-Player->Heading(),
            (StormStudy && Flag(TEXT("WandBack"))?-62:-46)-Player->Tilt());
        bRoutes=false; Stage=150; Elapsed=0;
        return;
    }
    const auto& Test=Tests[S.Mode];
    const int Id=Test.Id;
    const bool Full=Test.Variant==1,Expiry=Test.Variant==3;
    if(Stage==150)
    {
        Hunt->ClearBellSilk();
        Place(Windbell::Sites()[0].P+FVector(566.,-210.,0.));
        Player->SetActorRotation(FRotator(0,180,0));
        B={};
        B.Level=Hunt->Level=Info(Id).Level;
        B.HP=Hunt->HP=Windbell::Life(B.Level)-(Id==PilgrimsGrace?24:0);
        B.Den=999; B.Profile.Auto=false; B.MP=62;
        B.Feet=Player->GetActorLocation()-FVector(0,0,94);
        B.Selected=500; B.Ally=50; B.AllyMax=100; B.AllyStamina=38;
        if(Id==SharedSpark) GetGameInstance()->GetSubsystem<UWaylightSession>()->SpendStep();
        if(Full) { B.Sun=3; B.Expire=12; }
        if(Id==TheGreatBell) B.Profile.Path=Test.Variant;
        if(Info(Id).Kind<Passive && !B.Profile.Equip(Id,Info(Id).Kind==Ultimate?4:0,B.Level))
            { Fail(TEXT("gallery slot")); return; }
        const int Count=Id==TheGreatBell || Id==LastLight || Id==ClearSpirit || Id==Hush || Id==Wayfarer ||
            Id==SharedSpark || Id==Sunbrand || Id==PilgrimsGrace || Id==Stormglass || Expiry?1:Id==Sunlance || Id==NoondayRay?2:3;
        for(int I=0;I<Count;++I)
        {
            const double Range=Id==StormRelay?(I==0?237:516+I*49):
                Id==Sunlance || Id==NoondayRay ? 213+I*202:235;
            const double Y=Id==Wayfarer?320:Count==3 ? (I==1?-105:I==2?107:0):0;
            FVector P=B.Feet+FVector(-Range,Y,0);
            P.Z=Windbell::Height(P.X,P.Y);
            B.Contacts.Add({500+I,Id==LastLight && Full?21000:100000,100000,P,false,true,!Expiry});
        }
        S.Last=0; S.Counted=0; S.Prior=-1;
        UE_LOG(LogTemp,Display,TEXT("BOOK_SCENE scene=%d id=%d variant=%d frame=%d name=%s"),S.Mode,Id,Test.Variant,S.Frames,Info(Id).Name);
        Stage=151; Elapsed=0;
        return;
    }
    if(Film) S.Record(B);
    if(Stage==151 && Elapsed>.24)
    {
        int Action=Id;
        if(Id==TheGreatBell) Action=Test.Variant==0?DivineRays:Full?Sunlance:Frostwake;
        if(Id==SharedSpark) Action=Sunlance;
        if(Id==Stormglass) Action=Frostwake;
        const FVector Aim=Id==StormRelay?B.Contacts.Last().Feet:B.Contacts[0].Feet;
        if(Id==Wayfarer) Step(B.Feet+FVector(0,320,0));
        else if(Id==ClearSpirit) B.Profile.Auto=B.AutoFire=true;
        else if(!B.Request(Action,Aim)) { Fail(TEXT("gallery request")); return; }
        Stage=152; Elapsed=0;
        return;
    }
    if(Stage==151) return;
    if(Id==NoondayRay)
    {
        TestCursor.Reset();
        Cursor(B.Contacts.Last().Feet);
        if(Expiry && B.Hits==2 && !B.Pending.IsEmpty()) B.Cancel();
    }
    if(Id==ClearSpirit && B.Basics>=3) B.AutoFire=false;
    if(Stage==152 && Elapsed>.57 && !Expiry)
    {
        if(Id==Wayfarer || Id==Stormglass || Id==StormRelay)
        {
            if(!B.Request(DivineRays,B.Feet)) { Fail(TEXT("followup")); return; }
        }
        if(Id==PilgrimsGrace) B.Profile.Auto=B.AutoFire=true;
        if(Id==Sunbrand)
        {
            B.Profile.Skills[DivineRays].Practice=100;
            if(!B.Request(DivineRays,B.Feet,true)) { Fail(TEXT("brand followup")); return; }
        }
        Stage=153;
    }
    if(B.Basics==3) B.AutoFire=false;
    if(Elapsed<Test.Length) return;
    bool Pass=B.Starts>0 && B.Credits>0;
    if(Id==ClearSpirit) Pass=B.Basics==3 && B.Hits==3 && B.SpiritAt>0;
    if(Id==Wayfarer) Pass=B.WayReady>0 && B.Sun==1;
    if(Id==Stormglass) Pass=B.Status.FindRef(500).Crack>0;
    if(Id==SharedSpark) Pass=B.SparkSerial>0 && B.AllyStamina==46;
    if(Id==TheGreatBell) Pass=B.Hits==1 && B.Profile.Path==Test.Variant;
    if(Id==StormRelay) Pass=Expiry?!B.RelayUses && !B.Credits:B.LastRelay!=0 && B.RelayUses==1 && B.Hits==3;
    if(Id==Hush) Pass=Expiry?!B.Credits && !B.Releases:B.Status.FindRef(500).Silence>B.Time;
    if(Id==Sunbrand) Pass=!B.MarkUses && (Expiry?!B.Hits:B.Hits==3 && B.LastMark!=0);
    if(Id==PilgrimsGrace) Pass=!B.Grace && (Expiry?!B.Credits:B.LastGrace!=0);
    if(Id==NoondayRay) Pass=B.Hits==(Expiry?2:10);
    if(Id==HighTempest || Id==WinterCourt) Pass=B.Hits==12;
    if(Id==LongWinter) Pass=B.Hits==6;
    if(Id==Bellfall || Id==WhiteSquall) Pass=B.Hits==B.Contacts.Num()*(Full?2:1);
    if(Id==DawnOrbit) Pass=B.Hits==9;
    UE_LOG(LogTemp,Display,TEXT("BOOK_RESULT scene=%d id=%d variant=%d hits=%d credits=%d basics=%d spent=%d end=%d pass=%d reason=%s"),
        S.Mode,Id,Test.Variant,B.Hits,B.Credits,B.Basics,B.Spends,S.Frames,int(Pass),*B.Reason);
    if(!Pass) ++S.XP;
    TestCursor.Reset();
    if(++S.Mode==UE_ARRAY_COUNT(Tests) || (StormStudy && S.Mode==26))
    {
        if(S.XP) { Fail(TEXT("gallery outcome")); return; }
        Stage=199;
    }
    else Stage=150;
    Elapsed=0;
    return;
}
