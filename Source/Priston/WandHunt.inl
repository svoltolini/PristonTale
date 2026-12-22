// Development only. Reset the den between scenes, then let the live pack
// pursue, attack, take damage, flinch and fall through the normal hunt path.
if(Flag(TEXT("WandHunt")))
{
    struct FShot { int Id,Path; double Hold; };
    static constexpr FShot HuntShots[]={
        {DivineRays,0,1.2},{Sunlance,0,1.1},{PilgrimsGrace,0,2.1},{Frostwake,0,1.45},{Bellfall,0,2.1},
        {ClearSpirit,0,2.8},{Hush,0,1.1},{Sunbrand,0,2.1},{Stormglass,0,1.92},
        {WinterCourt,0,4.76},{StormRelay,0,1.81},{NoondayRay,0,2.1},{Wayfarer,0,2.},
        {DawnOrbit,0,2.4},{WhiteSquall,0,2.5},{SharedSpark,0,1.58},{HighTempest,0,4.84},
        {LastLight,0,1.91},{LongWinter,0,3.21},{TheGreatBell,0,1.5},{TheGreatBell,1,1.5},{TheGreatBell,2,1.5}
    };
    if(Stage==199) { Finish(); return; }
    const FShot& Trial=HuntShots[S.Mode];
    const int Id=Trial.Id;
    const bool Solo=Id==TheGreatBell;
    const int Pack=Id==Hush?1:2;
    const FVector Centre=Windbell::Clearings[Pack].Centre();
    if(Stage==0 || Stage==100)
    {
        Hunt->ClearBellSilk(); Hunt->ClearTarget(); Hunt->ResetSolo();
        bRoutes=false; TestCursor.Reset();
        Hunt->Level=FMath::Max(7,Info(Id).Level); Hunt->HP=Windbell::Life(Hunt->Level)-(Id==PilgrimsGrace?27:0);
        B={}; B.Level=Hunt->Level; B.HP=Hunt->HP; B.Profile.Auto=false; B.Profile.Path=Trial.Path;
        B.Profile.Skills[DivineRays].Practice=100;
        if(Info(Id).Kind<Passive) B.Profile.Equip(Id,Info(Id).Kind==Ultimate?4:0,B.Level);
        if(Id==SharedSpark) GetGameInstance()->GetSubsystem<UWaylightSession>()->SpendStep();
        if((Info(Id).Kind==Strike || Info(Id).Kind==Ultimate || Id==SharedSpark || (Solo && Trial.Path==1)) && Id!=DivineRays)
        { B.Sun=3; B.Expire=12; }
        if(Solo)
        {
            const int Site=Trial.Path;
            Place(Windbell::Sites()[Site].P+FVector(322,0,0));
        }
        else
        {
            Hunt->Restock(Pack);
            Place(Centre+(Id==StormRelay?FVector(935,0,0):FVector::ZeroVector));
        }
        Player->Zoom((Player->Distance()-(Id==HighTempest || Id==LongWinter?1020.f:827.f))/95.f);
        Player->Orbit((Id==StormRelay?175:145)-Player->Heading(),-45-Player->Tilt());
        S.Last=0; S.Counted=0; S.Wins=Hunt->Wins;
        Stage=101; Elapsed=0;
        return;
    }
    if(Stage==101)
    {
        if(Elapsed>7.) { Fail(TEXT("live den setup")); return; }
        if(Solo && Elapsed>.12 && Hunt->Target!=Trial.Path) ChooseSite(Trial.Path);
        if(B.Contacts.IsEmpty() || Elapsed<(Id==StormRelay?.12:Solo?.6:Id==Hush?.35:1.5)) return;
        const auto* Victim=B.Contacts.FindByPredicate([&](const FContact& A)
        { return A.Visible && A.HP>0 && (Id!=Hush || A.Interruptible); });
        if(!Victim) return;
        // A Warden can finish its skid and cross a narrow fixed line during
        // a cast. The showcase waits for the same foe to plant.
        // Keep a control for investigating misses with the original input.
        if(!Solo && (Info(Id).Shape==SunBell::Line || Id==SharedSpark))
        {
            const auto& Foe=Hunt->Animals[Victim->Id];
            const bool Moving=Foe.Speed>1 || Foe.Connected<.3f ||
                (Foe.Move.Live && Foe.Move.Left<Info(Id==SharedSpark?Sunlance:Id).Lift*.001);
            if(Flag(TEXT("WandTrace")))
            {
                const FVector Delta=Victim->Feet-B.Feet;
                UE_LOG(LogTemp,Display,TEXT("HUNT_LINE scene=%d elapsed=%.4f target=%d dx=%.3f dy=%.3f speed=%.2f waiting=%d"),
                    S.Mode,Elapsed,Victim->Id,Delta.X,Delta.Y,Foe.Speed,int(Moving));
            }
            if(Moving && !Flag(TEXT("WandEarlyLine"))) return;
        }
        Hunt->Target=Victim->Id;
        const FVector Aim=Victim->Feet;
        int Action=Id;
        if(Id==Stormglass) Action=Frostwake;
        if(Id==SharedSpark) Action=Sunlance;
        if(Solo) Action=Trial.Path==0?DivineRays:Trial.Path==1?Sunlance:Frostwake;
        if(Id==ClearSpirit) B.AutoFire=B.Profile.Auto=true;
        else if(Id==Wayfarer) Step(B.Feet+FVector(0,320,0));
        // Place the relay along the southern flank of the approach. Its
        // centre must catch a runner still outside the direct ray radius.
        else if(!B.Request(Action,Id==StormRelay?Centre+FVector(332,-225,0):
            Info(Action).Shape==Ground && Id!=WinterCourt?B.Feet:Aim))
        { Fail(TEXT("field cast")); return; }
        UE_LOG(LogTemp,Display,TEXT("HUNT_CAST scene=%d id=%d path=%d first=%d name=%s"),S.Mode,Id,Trial.Path,S.Frames,Info(Id).Name);
        Elapsed=0;Stage=102;
    }
    if(Film) S.Record(B);
    if(Id==NoondayRay && !B.Contacts.IsEmpty()) Cursor(B.Contacts[0].Feet);
    if(Stage==102 && Elapsed>(Id==StormRelay?.42:.58))
    {
        if(Id==PilgrimsGrace || Id==Stormglass || Id==Wayfarer || Id==Sunbrand || Id==StormRelay)
            B.Request(DivineRays,B.Feet);
        Stage=103;
    }
    if(Id==ClearSpirit && B.Basics>=3) B.AutoFire=false;
    for(const auto& E:B.Events)
    {
        if((Id==Stormglass && E.Shattered) || (Id==SharedSpark && E.SelfSpark) ||
           (Solo && (E.Thunder || E.Winter || E.Dawn))) S.Counted=1;
    }
    if(Elapsed<Trial.Hold) return;
    const bool Trigger=Id==Stormglass || Solo || Id==SharedSpark?S.Counted>0:
        Id==Wayfarer?B.WayReady>0:Id==Hush?B.Credits>0:Id==StormRelay?B.LastRelay>0:
        Id==Sunbrand?B.LastMark>0:Id==ClearSpirit?B.SpiritAt>0:Id==PilgrimsGrace?B.LastGrace>0:
        B.Hits>0;
    UE_LOG(LogTemp,Display,TEXT("HUNT_END scene=%d id=%d path=%d frame=%d hits=%d credits=%d trigger=%d wins=%d hp=%d reason=%s"),
        S.Mode,Id,Trial.Path,S.Frames,B.Hits,B.Credits,int(Trigger),Hunt->Wins-S.Wins,Hunt->HP,*B.Reason);
    if(!Trigger) { Fail(TEXT("required field trigger")); return; }
    ++S.Mode;
    Stage=S.Mode==UE_ARRAY_COUNT(HuntShots)?199:100;
    return;
}
