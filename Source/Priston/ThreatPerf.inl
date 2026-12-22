// Non-shipping. Keep the real camera, player controller, HUD and pack AI.
// Refill training health and MP between ticks, never touch the wallet.
if(FParse::Param(FCommandLine::Get(),TEXT("ThreatPerf")))
{
    static double Start=0,LastSample=0;
    // Keep log and terminal I/O out of the measured interval.
    struct FTimingRow
    {
        double Total,Game,Render,GPU;
        int Releases,Alive,Pack;
    };
    static TArray<FTimingRow> Rows;
    static int InitialReleases=0;
    static uint64 Since=0;
    const double Now=FPlatformTime::Seconds();
    auto& B=Hunt->BellCast;
    auto& Group=Hunt->Packs[2];
    if(!Start)
    {
        if(Group.Size!=5 || !CastChecked<UMageMesh>(Player->GetMesh())->SelectLook(3))
        { Fail(TEXT("profile needs five wardens and Cleric")); return; }
        Cancel();
        Hunt->Level=7;
        Hunt->Target=Group.First;
        B.Profile.Skills[SunBell::DivineRays].Practice=100;
        B.Profile.Auto=B.AutoFire=false;
        const FVector C=Clearings[2].Centre()+FVector(280,0,0);
        Player->GetCharacterMovement()->StopMovementImmediately();
        Player->SetActorLocationAndRotation(FVector(C.X,C.Y,Height(C.X,C.Y)+96),FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
        Player->Orbit(160-Player->Heading(),-39-Player->Tilt());
        Player->Zoom((Player->Distance()-860)/95.);
        Rows.Reserve(16384);
        Start=LastSample=Now;
    }
    Hunt->HP=Life(Hunt->Level);
    B.MP=100;
    for(int I=Group.First;I<Group.First+Group.Size;I++) Hunt->Animals[I].HP=Health(7);
    if(B.Contacts.Num()==5 && B.Held.Id<0 && B.Queue.Id<0)
        B.Request(SunBell::DivineRays,B.Feet,true);
    if(Now-Start<10)
    {
        Since=Hunt->ThreatSerial;
        InitialReleases=B.Releases;
    }
    else
    {
        Rows.Add(FTimingRow{(Now-LastSample)*1000,FPlatformTime::ToMilliseconds(GGameThreadTime),
            FPlatformTime::ToMilliseconds(GRenderThreadTime),FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()),
            B.Releases,Group.Alive,Hunt->Alert});
        if(Now-Start>=70.)
        {
            UE_LOG(LogTemp,Display,TEXT("ThreatWindow end buffered=%d"),Rows.Num());
            for(const auto& Row:Rows)
                UE_LOG(LogTemp,Display,TEXT("ThreatFrame %.4f %.4f %.4f %.4f %d %d %d"),
                    Row.Total,Row.Game,Row.Render,Row.GPU,Row.Releases,Row.Alive,Row.Pack);
            int W,H;GetViewportSize(W,H);
            if(Group.Alive!=5 || Hunt->Wins || Hunt->GoldEarned || B.Releases-InitialReleases<15 || Hunt->ThreatSerial-Since<20 || Hunt->Alert!=2)
            {
                UE_LOG(LogTemp,Warning,TEXT("ThreatPerf failed enemies=%d casts=%d threats=%llu look=%d"),Group.Alive,B.Releases,Hunt->ThreatSerial,PlayerLook());
                Fail(TEXT("inactive practice"));return;
            }
            UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d threat profile seconds=%.3f frames=%d rays=%d threats=%llu wins=%d plain=%d"),
                W,H,Now-Start-10,Rows.Num(),B.Releases-InitialReleases,Hunt->ThreatSerial-Since,Hunt->Wins,int(FParse::Param(FCommandLine::Get(),TEXT("BellPlain"))));
            bTour=false; FPlatformMisc::RequestExit(false);
        }
    }
    LastSample=Now;
    return;
}
