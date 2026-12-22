// Non-shipping, disposable rehearsal. Use real navigation, player movement,
// animations, HUD and encounter timing. Park the player's next basic so the
// camera can hold through a miss. The production reward path is untouched.
if(FParse::Param(FCommandLine::Get(),TEXT("ThreatFilm")))
{
    static const int Order[]={3,7,9,5,6,1,2,10,4,8};
    const bool Groups=FParse::Param(FCommandLine::Get(),TEXT("ThreatGroups"));
    const bool Priest=FParse::Param(FCommandLine::Get(),TEXT("AsCleric"));
    const bool Trio=FParse::Param(FCommandLine::Get(),TEXT("Trio"));
    const bool All=FParse::Param(FCommandLine::Get(),TEXT("Each"));
    const bool Wait=FParse::Param(FCommandLine::Get(),TEXT("HoldStill"));
    const bool Return=FParse::Param(FCommandLine::Get(),TEXT("TurnBack"));
    const int Rate=FApp::GetFixedDeltaTime()<.022?60:30;
    const int Mod=All || Groups?1:3;
    static int StageFrame=0;
    static FVector TrialOrigin;
    static int Initial=0;
    static bool Moved=false,TurnedBack=false;
    if(!HuntReel)
    {
        HuntReel=MakeShared<FHuntReel>();
        auto& Shot=*HuntReel;
        GetViewportSize(Shot.W,Shot.H);
        Shot.Frame=0;
        const FString Output=FPaths::ProjectSavedDir()/TEXT("Threats");
        Shot.Video.Reset(IFileManager::Get().CreateFileWriter(*(Output+TEXT(".bgra"))));
        Shot.Audio.Reset(IFileManager::Get().CreateFileWriter(*(Output+TEXT(".pcm"))));
        if(!Shot.Video || !Shot.Audio) {Fail(TEXT("rehearsal capture"));return;}
        UGameViewportClient::OnScreenshotCaptured().AddSP(HuntReel.ToSharedRef(),&FHuntReel::Receive);
        GetHUD()->bShowHUD=true;
        if(Priest)
        {
            if(!CastChecked<UMageMesh>(Player->GetMesh())->SelectLook(3)) {Fail(TEXT("rehearsal class"));return;}
            Hunt->BellCast.Profile.Auto=false;
            Hunt->BellCast.Profile.Skills[SunBell::DivineRays].Practice=100;
            Hunt->Level=Groups?1:14;
        }
    }
    auto& Shot=*HuntReel;
    if(Shot.Failed || Shot.Video->IsError() || Shot.Audio->IsError()) {Fail(TEXT("rehearsal readback"));return;}
    if(Shot.Scene>=(Trio || Groups?3:10)*Mod)
    {
        if(Shot.Requested!=Shot.Written) return;
        UGameViewportClient::OnScreenshotCaptured().RemoveAll(&Shot);
        if(Hunt->Wins || Hunt->GoldEarned || !Shot.Video->Close() || !Shot.Audio->Close()) {Fail(TEXT("rehearsal payout"));return;}
        UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d combat frames=%d casts=0 rehearsal rate=%d avoided=%u hits=%u wins=%d"),
            Shot.W,Shot.H,Shot.Written,Rate,Hunt->Avoided,Hunt->Bites,Hunt->Wins);
        bTour=false;
        FPlatformMisc::RequestExit(false);
        return;
    }
    const int K=Groups?Clearings[Shot.Scene].Kind:Order[Shot.Scene/Mod], Test=All?(Wait?0:Return?2:1):Shot.Scene%Mod;
    const int I=Groups?Hunt->Packs[Shot.Scene].First:Sites().IndexOfByPredicate([K](const FSite& S){return S.Pack<0 && S.Kind==K;});
    if(!Hunt->Available(I)) {Fail(TEXT("missing rehearsal subject"));return;}
    auto& A=Hunt->Animals[I];
    const auto& T=A.Move;
    if(StageFrame==0)
    {
        Cancel();
        Hunt->ResetSolo(); Hunt->BellCast.ResetEncounter();
        if(Priest)
        {
            Hunt->BellCast=SunBell::FState{};
            Hunt->BellCast.Profile.Auto=false;
            Hunt->BellCast.Profile.Skills[SunBell::DivineRays].Practice=100;
        }
        Moved=TurnedBack=false;
        Hunt->HP=Life(Hunt->Level);Hunt->NoticeLeft=0;
        Initial=Hunt->HP;
        A.Feet=Sites()[I].P;
        A.Yaw=0;A.Swings=0;A.CancelMotion();
        TrialOrigin=Groups?Clearings[Shot.Scene].Centre()+FVector(930,0,0):A.Feet+FVector(Sites()[I].Range()*.87,0,0);
        TrialOrigin.Z=Height(TrialOrigin.X,TrialOrigin.Y)+99;
        Player->GetCharacterMovement()->StopMovementImmediately();
        Player->SetActorLocationAndRotation(TrialOrigin,FRotator(0,180,0),false,nullptr,ETeleportType::TeleportPhysics);
        Player->Orbit(151-Player->Heading(),-39-Player->Tilt());
        Player->Zoom((Player->Distance()-(Groups?1090:K==9?1050:K==1?604:805))/95.f);
        Hunt->Target=I;Hunt->EnemyHP=A.HP=Health(HuntRank(K));
        Hunt->Strike=90;
        Hunt->Counter=(Sites()[I].Species().Caster?1.36f:1.1f)+.55f;
    }
    const float At=float(StageFrame)/Rate;
    if(Groups)
    {
        auto& Pack=Hunt->Packs[Shot.Scene];
        Hunt->Strike=90;
        auto& B=Hunt->BellCast;
        if(Priest)
        {
            B.MP=100;
            for(int J=Pack.First;J<Pack.First+Pack.Size;++J) Hunt->Animals[J].HP=Health(K);
            if(B.Contacts.Num() && At>.95f && At<4.8f && B.Held.Id<0 && B.Queue.Id<0)
                B.Request(SunBell::DivineRays,B.Feet,true);
            if(At>4.8f) B.StopInput();
        }
        Hunt->HP=Life(Hunt->Level);
        if(Pack.Alert && !Moved && Pack.OpenSides && At>1.12f)
        {
            GroundClick(Pack.OpeningPoint-FVector(0,0,94));ReleaseGround();
            UE_LOG(LogTemp,Display,TEXT("THREAT_PATH pack=%d tick=%d nav=%d exits=%d"),Shot.Scene,Shot.Frame,Path.Num(),Pack.OpenSides);
            Moved=true;
        }
        if(!TurnedBack && At>5.1f)
        {
            const FVector Away=Clearings[Shot.Scene].Centre()+FVector(1900,0,0);
            GoTo(FVector(Away.X,Away.Y,Height(Away.X,Away.Y)),false);
            TurnedBack=true;
        }
        if(!(StageFrame%Rate))
        {
            int Warnings=0;
            for(int J=Pack.First;J<Pack.First+Pack.Size;++J)
            {
                const auto& M=Hunt->Animals[J].Move;
                Warnings+=int(M.Live && M.Major);
            }
            UE_LOG(LogTemp,Display,TEXT("THREAT_GROUP p=%d size=%d major=%d alert=%d rays=%d hits=%d"),Shot.Scene,Pack.Size,Warnings,int(Pack.Alert),B.Releases,B.Hits);
            if(Warnings>1) {Fail(TEXT("overlapping major warnings"));return;}
        }
    }
    else if(T.Live && !Moved && Test && T.Lead-T.Left>(Test==2?.04f:.25f))
    {
        if(Priest && T.Breakable() && K!=3)
        {
            Hunt->BellCast.Request(SunBell::Hush,T.Base);
        }
        else if(Priest && K==3)
        {
            Step(Player->GetActorLocation()+T.Side()*320);
        }
        else
        {
        const FVector Route=(K==1 || K==4 || K==10)?T.Axis*(Test==2?89.:203.):
            K==6?T.Side()*T.Split*.56:T.Side()*(Test==2?91.:K==9?286.:196.);
        FVector Goal=TrialOrigin+Route; Goal.Z=Height(Goal.X,Goal.Y);
        GroundClick(Goal); ReleaseGround();
        }
        Moved=true;
        UE_LOG(LogTemp,Display,TEXT("THREAT_CLICK kind=%d trial=%d nav=%d tick=%d"),K,Test,Path.Num(),Shot.Frame);
    }
    if(Moved && Test==2 && !TurnedBack && T.Live && T.Left<.39f)
    {
        GroundClick(TrialOrigin-FVector(0,0,94));ReleaseGround(); TurnedBack=true;
    }
    if(StageFrame%FMath::Max(1,Rate/10)==0 || A.Connected==0 || A.Released==0)
        UE_LOG(LogTemp,Display,TEXT("THREAT_FRAME kind=%d trial=%d tick=%d id=%llu left=%.4f side=%.2f dist=%.2f target=%d fired=%d impact=%d hit=%d hp=%d"),
            K,Test,Shot.Frame,T.Id,T.Left,T.Across(Player->GetActorLocation()),FVector::Dist2D(A.Feet,Player->GetActorLocation()),int(Hunt->Target==I),
            int(T.Fired),int(A.Connected==0),int(T.Hit),Hunt->HP);
    const auto* Cal=GetGameInstance()->GetSubsystem<UPristonClimate>()->GetCalendar();
    const FVector Here=Player->GetActorLocation();
    const float Yaw=Player->Heading();
    auto Mix=FSunwellMix::Vale(Here,Yaw,*Cal,.54f,0,Hunt->Danger,Player->GetVelocity().Size2D());
    Mix.SetMusicLevel(0.f);
    const auto* Walker=CastChecked<UMageMesh>(Player->GetMesh());
    Shot.Sound.FootContact(Walker->Footfalls,Walker->ContactSide,Hunt->Footsteps?Walker->ContactStrength:0.f);
    Shot.Sound.HuntCues(*Hunt,Here,Yaw);
    int16 Samples[2*FSunwellSound::Rate/30];
    Shot.Sound.Render(Mix,Samples,FSunwellSound::Rate/Rate);
    Shot.Audio->Serialize(Samples,4*FSunwellSound::Rate/Rate);
    ++Shot.Frame; ++Shot.Requested;
    FScreenshotRequest::RequestScreenshot(false);
    ++StageFrame;
    if(At>=(Groups?8.92f:2.58f))
    {
        UE_LOG(LogTemp,Display,TEXT("THREAT_END kind=%d trial=%d frame=%d damage=%d retained=%d enemy=%d"),K,Test,
            Shot.Frame,Initial-Hunt->HP,int(Hunt->Target==I),Hunt->EnemyHP);
        ++Shot.Scene;
        StageFrame=0;
    }
    return;
}
