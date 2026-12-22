// Called by the Development Cleric driver in Windbell. The same live resolver
// advances these durable targets. They do not award XP, drops or gold.
const auto Flag=[](const TCHAR* Name){return FParse::Param(FCommandLine::Get(),Name);};
const bool MeasureWand=Flag(TEXT("WandPerf")), RayCases=Flag(TEXT("WandLab"));
if(MeasureWand || RayCases)
{
    if(Stage==199) { Finish(); return; }
    if(!Stage)
    {
        if(MeasureWand && (Film || FApp::UseFixedTimeStep() || S.W!=2560 || S.H!=1440)) { Fail(TEXT("real time benchmark")); return; }
        Place(Windbell::Sites()[0].P+FVector(566,0,0));
        Player->SetActorRotation(FRotator(0,180,0));
        Player->Zoom((Player->Distance()-870.f)/95.f);
        bRoutes=false;
        Hunt->Projection=true;
        Hunt->Level=7; Hunt->HP=Windbell::Life(7);
        Stage=120; Elapsed=0; S.Mode=0;
        return;
    }
    if(Stage==120)
    {
        const int K=S.Mode;
        const int Count=MeasureWand?(K==0?1:K==1?5:6):FMath::Min(K+1,6);
        const bool Stack=MeasureWand?K==2:K==6;
        B={}; B.Level=7; B.HP=Hunt->HP; B.Profile.Auto=false;
        B.Den=999; B.Selected=500; B.Feet=Player->GetActorLocation()-FVector(0,0,94);
        B.Profile.Skills[0].Practice=100;
        S.Last=0; S.Prior=-1; S.Counted=0;
        const double View=MeasureWand?145.:K==0?0.:K==1?180.:K==2?72.:K==3?-52.:145.;
        Player->Orbit(View-Player->Heading(),(K==3?-63.:-38.)-Player->Tilt());
        for(int I=0;I<Count;++I)
        {
            FVector P=B.Feet+FVector(190.,0,0).RotateAngleAxis(360.*I/Count,FVector::UpVector);
            if(Stack) P=B.Feet+FVector(-165.,(I%2)*3.,0);
            P.Z=Windbell::Height(P.X,P.Y);
            B.Contacts.Add({500+I,100000,100000,P});
        }
        if(!MeasureWand && (K==4 || K==6)) { B.Sun=3; B.Expire=12; }
        UE_LOG(LogTemp,Display,TEXT("RAY_SETUP scene=%d targets=%d frame=%d"),K,Count,S.Frames);
        Stage=121; Elapsed=0;
        return;
    }
    if(Film) S.Record(B);
    if(Stage==121 && Elapsed>.29)
    {
        if(B.Safe || !B.Request(DivineRays,B.Feet,MeasureWand)) { Fail(TEXT("ray fixture location")); return; }
        Stage=122+S.Mode; Elapsed=0;
    }
    if(Stage<122) return;
    if(!MeasureWand && Elapsed>.393 && B.Lift.Id==DivineRays)
    {
        if(S.Mode==7) B.Cancel();
        if(S.Mode==8) for(auto& A:B.Contacts) A.Visible=false;
    }
    if(S.Counted!=B.Hits)
    {
        UE_LOG(LogTemp,Display,TEXT("RAY_RESOLVE scene=%d hits=%d starts=%d t=%.5f frame=%d"),S.Mode,B.Hits,B.Starts,Elapsed,S.Frames);
        S.Counted=B.Hits;
    }
    if(MeasureWand && Elapsed>4.5)
    {
        const double Stamp=FPlatformTime::Seconds();
        if(S.Prior>0) UE_LOG(LogTemp,Display,TEXT("RAY_COST %d %.5f %.5f"),S.Mode,Elapsed,(Stamp-S.Prior)*1000);
        S.Prior=Stamp;
    }
    if(Elapsed<(MeasureWand?15.3:1.07)) return;
    const int Expected=MeasureWand?(S.Mode==0?1:S.Mode==1?5:6):S.Mode>6?0:B.Contacts.Num();
    if(B.Hits!=Expected*B.Releases || B.Hits<Expected || (S.Mode>6 && (B.Releases || B.MP!=100)) ||
       (MeasureWand && B.Releases<16) || (!MeasureWand && !B.Events.IsEmpty() && Elapsed>1.12)) { Fail(TEXT("ray resolution count")); return; }
    UE_LOG(LogTemp,Display,TEXT("RAY_PASS scene=%d expected=%d releases=%d hits=%d spent=%d"),S.Mode,Expected,B.Releases,B.Hits,B.Spends);
    if(++S.Mode==(MeasureWand?3:9)) { Stage=199; return; }
    Stage=120; Elapsed=0;
    return;
}
