if(FParse::Param(FCommandLine::Get(),TEXT("ThreatChecks")))
{
    int Checks=0,Errors=0;
    auto Verify=[&](bool Ok,int Kind,const TCHAR* Name)
    {
        ++Checks;
        if(!Ok) { ++Errors; UE_LOG(LogTemp,Warning,TEXT("THREAT_FAIL kind=%d check=%s"),Kind,Name); }
    };
    auto Place=[&](FVector P)
    {
        P.Z=Height(P.X,P.Y)+95;
        Player->GetCharacterMovement()->StopMovementImmediately();
        Player->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
    };
    const bool Trio=FParse::Param(FCommandLine::Get(),TEXT("Trio"));
    auto* Skin=CastChecked<UMageMesh>(Player->GetMesh());
    auto Tick=[&](float Dt){Hunt->TickHunt(Dt,*Player,true,false);};
    for(int K:{3,7,9,5,6,1,2,10,4,8})
    {
        if(Trio && K!=3 && K!=7 && K!=9) continue;
        const int I=Sites().IndexOfByPredicate([K](const FSite& S){return S.Kind==K && S.Pack<0;});
        auto& A=Hunt->Animals[I];
        const auto& Site=Sites()[I];
        auto Reset=[&](bool Cleric)
        {
            Hunt->ClearTarget(); Hunt->ResetSolo(); Hunt->BellCast={};
            Hunt->Level=14; Hunt->HP=Life(14);
            auto& B=Hunt->BellCast;B.Profile.Auto=B.AutoFire=false;
            A.Move={};A.CancelMotion();A.Swings=0; A.Feet=Site.P;A.Yaw=0;
            A.HP=Health(HuntRank(K));
            Place(A.Feet+FVector(.85*Site.Range(),0,0));
            Hunt->Target=I;
            Hunt->Strike=90;
            Hunt->EnemyHP=A.HP;
            if(Cleric) Hunt->Solo=I;
            Hunt->Counter=Site.Species().Caster?1.36f:1.10f;
            Tick(.01f);
        };
        for(int Hz:{30,60,120,0,-1})
        for(int Trial=0;Trial<6;++Trial)
        {
            Reset(false);
            const uint32 Prior=Hunt->Bites,Miss=Hunt->Avoided;
            const int Initial=Hunt->HP;
            const float Dt=Hz>0?1.f/Hz:1.f/60;
            for(int Step=0;Step<170 && !A.Move.Live;++Step) Tick(Dt);
            const FThreat Locked=A.Move;
            Verify(Locked.Live && Locked.Major,K,TEXT("commit"));
            if(!Locked.Live) continue;
            const FVector Here=Player->GetActorLocation();
            Hunt->TickHunt(.85f,*Player,true,true);
            Verify(A.Move.Id==Locked.Id && A.Move.Left==Locked.Left,K,TEXT("paused"));
            const bool Stop=Trial==3;
            if(Stop) Hunt->ClearTarget();
            if(Trial==1 || Trial==2 || Trial==5)
            {
                const double Offset=K==6?Locked.Split*.5:K==9?256:212;
                Place(Here+Locked.Side()*Offset);
            }
            if(Trial==4)
            {
                Place(A.Feet-Locked.Axis*Site.Range()*.6);
            }
            if(Trial==5)
            {
                Place(Bell);
                Tick(Dt);
            }
            for(int Step=0;Step<180 && A.Move.Live;++Step)
            {
                Verify(A.Move.Mark.Equals(Locked.Mark,.001) && A.Move.AimPoint.Equals(Locked.AimPoint,.001) && A.Move.Axis.Equals(Locked.Axis,.001) && A.Move.Id==Locked.Id,K,TEXT("aim drift"));
                if(Trial==2 && A.Move.Left<.41f) Place(Here);
                constexpr float Variable[]={.009f,.024f,.013f,.042f,.017f,.008f,.014f};
                Tick(!Hz && A.Move.Left<.37f?.53f:Hz<0?Variable[Step%7]:Dt);
            }
            const bool Hit=Trial==0 || Trial==2;
            Verify(!A.Move.Live && !A.Missile,K,TEXT("end"));
            Verify(Hunt->Bites-Prior==uint32(Hit) && Initial-Hunt->HP==(Hit?Windbell::Hit(HuntRank(K)):0),K,TEXT("damage"));
            Verify(Hunt->Avoided-Miss==uint32(!Hit && !Stop && Trial!=5),K,TEXT("miss"));
            UE_LOG(LogTemp,Display,TEXT("THREAT_TEST kind=%d hz=%d trial=%d damage=%d hits=%u misses=%u"),K,Hz,Trial,Initial-Hunt->HP,Hunt->Bites-Prior,Hunt->Avoided-Miss);
            if(!Trial)
            {
                FVector Edge=Locked.At(Locked.Reach);
                FVector Outside=Edge+Locked.Axis*.15;
                if(Locked.Shape==EFootprint::Disc)
                {
                    Edge=Locked.Mark+Locked.Side()*Locked.Width;
                    Outside=Edge+Locked.Side()*.15;
                }
                Verify(Locked.Contains(Edge) && !Locked.Contains(Outside),K,TEXT("edge"));
                if(Locked.Moving())
                {
                    auto Shot=Locked;
                    Shot.Left=Shot.Flight;
                    Shot.Last=Shot.At(Shot.Reach*.96,-Shot.Width*1.25);
                    FVector P;
                    Verify(Shot.Crossed(Shot.At(Shot.Start,Shot.Width*1.25),0,P),K,TEXT("swept crossing"));
                    if(K==6)
                    {
                        Shot.Last=Shot.At(Shot.Reach,Shot.Split);
                        Verify(Shot.Crossed(Shot.Last,0,P),K,TEXT("second crest"));
                        Shot.Last=Shot.At(Shot.Reach,Shot.Split*.5);
                        Verify(!Shot.Crossed(Shot.Last,0,P),K,TEXT("safe gap"));
                    }
                }
            }
        }
        if(K==7)
        {
            Reset(false);
            int LastSide=0, Rushes=0, Swipes=0;
            uint64 Id=0;
            for(int N=0;N<270;++N)
            {
                Tick(1.f/60);
                if(!A.Move.Live || A.Move.Id==Id) continue;
                Id=A.Move.Id;
                if(!A.Move.Major) { ++Swipes; continue; }
                Verify(A.Move.Shoulder!=LastSide,K,TEXT("alternate lead"));
                LastSide=A.Move.Shoulder;
                ++Rushes;
            }
            Verify(Rushes==2 && Swipes==2,K,TEXT("rush replaces swipe"));
        }
        // Temporary collision surface in this disposable development world.
        // No map or actor assets are changed. Insert after aim locks.
        Reset(false);
        for(int N=0;N<140 && !A.Move.Live;++N) Tick(1.f/60);
        const uint32 Bites=Hunt->Bites;
        auto* Obstacle=GetWorld()->SpawnActor<AActor>();
        auto* Cover=NewObject<UBoxComponent>(Obstacle,NAME_None,RF_Transient);
        Obstacle->SetRootComponent(Cover);
        Cover->SetCanEverAffectNavigation(false);
        Cover->SetBoxExtent(FVector(4,340,155));
        Cover->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Cover->SetCollisionResponseToAllChannels(ECR_Ignore);
        Cover->SetCollisionResponseToChannel(ECC_Visibility,ECR_Block);
        Cover->RegisterComponent();
        Cover->SetWorldLocationAndRotation((A.Feet+Player->GetActorLocation())*.5,A.Move.Axis.Rotation());
        Verify(!Hunt->Sight(*Player,A.Feet),K,TEXT("test cover"));
        for(int N=0;N<84 && A.Move.Live;++N) Tick(1.f/60);
        Verify(Hunt->Bites==Bites && !A.Move.Live && !A.Move.Hit,K,TEXT("cover"));
        Cover->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Obstacle->Destroy();
        Reset(false);
        for(int N=0;N<40 && !A.Move.Live;++N) Tick(1.f/30);
        Verify(A.Move.Live,K,TEXT("dodge setup"));
        const int OldHP=--Hunt->EnemyHP;
        const FVector Goal=Player->GetActorLocation()+A.Move.Side()*148-FVector(0,0,95);
        GroundClick(Goal); ReleaseGround();
        Verify(Hunt->Target==I && Hunt->EnemyHP==OldHP && !Path.IsEmpty(),K,TEXT("ground sidestep"));
        Cancel(); Tick(.36f);
        Verify(!A.Move.Live && Hunt->Target<0 && !Hunt->EnemyHP,K,TEXT("deliberate escape"));
        Verify(Skin->SelectLook(3),K,TEXT("cleric look"));
        for(int Pass=0;Pass<2;++Pass)
        {
            Reset(true);
            auto& B=Hunt->BellCast;
            for(int J=0;J<140 && !A.Move.Live;++J) Tick(1.f/60);
            Verify(A.Move.Live,K,TEXT("cleric commit"));
            const bool Eligible=A.Move.Breakable();
            Verify(Eligible==Site.Species().Caster,K,TEXT("spell vs physical"));
            if(Pass && Eligible)
                for(int J=0;J<90 && !A.Move.Fired;++J) Tick(1.f/60);
            const int Prior=B.Releases;
            const uint32 Hits=Hunt->Bites;
            B.Request(SunBell::Hush,A.Feet);
            for(int J=0;J<15;++J) Tick(1.f/60);
            if(!Pass && Eligible)
                Verify(B.Releases==Prior+1 && !A.Move.Live && !A.Missile && !A.Warned && Hits==Hunt->Bites,K,TEXT("Hush window"));
            else
                Verify(B.Releases==Prior && (!Eligible || A.Move.Live || Hunt->Bites>Hits),K,TEXT("late or physical Hush"));
            UE_LOG(LogTemp,Display,TEXT("THREAT_HUSH kind=%d pass=%d eligible=%d released=%d"),K,Pass,int(Eligible),B.Releases-Prior);
        }
        Reset(true);
        for(int N=0;N<140 && !A.Move.Live;++N) Tick(1.f/60);
        const auto Kept=Hunt->EnemyHP;
        GroundClick(Player->GetActorLocation()+A.Move.Side()*122-FVector(0,0,94));
        ReleaseGround();
        Verify(Hunt->Target==I && Hunt->Solo==I && Hunt->EnemyHP==Kept && !Path.IsEmpty(),K,TEXT("cleric sidestep"));
        ClearRoute();
        auto& B=Hunt->BellCast;
        if(K==7 || K==Rare)
        {
            Reset(true);
            Place(A.Feet+FVector(205,0,0));
            Tick(.01f);
            B.Sun=3; B.Expire=B.Time+12;
            const int Before=A.HP;
            Verify(B.Request(SunBell::Frostwake,A.Feet),K,TEXT("control input"));
            for(int N=0;N<26;++N) Tick(1.f/60);
            Verify(A.HP>0 && A.HP<Before && B.Spends==1,K,TEXT("charged Frostwake"));
            Verify(B.Speed(I)==(K==Rare?1.:0.),K,TEXT("root or immunity"));
            for(int N=0;N<58;++N) Tick(1.f/60);
            Verify(FMath::Abs(B.Speed(I)-(K==Rare?1.:.65))<.001,K,TEXT("slow or immunity"));
            Reset(true);
            // Bellbolt is driven by focus and automatic fire, outside the skill book.
            B.Profile.Auto=B.AutoFire=true;
            Tick(1.f/60);
            Verify(B.Lift.Id==SunBell::Bellbolt,K,TEXT("Cleric basic input"));
            for(int N=0;N<34;++N) Tick(1.f/60);
            Verify(B.Basics==1 && A.HP<Before && A.HP>0,K,TEXT("single Cleric basic"));
        }
        Hunt->ClearTarget(); Hunt->ResetSolo(); Hunt->BellCast={};
        Verify(Skin->SelectLook(0),K,TEXT("mage look"));
    }
    Verify(!Hunt->Wins && !Hunt->GoldEarned,0,TEXT("unpaid"));
    int Width,HeightPx; GetViewportSize(Width,HeightPx);
    if(Errors) {Fail(*FString::Printf(TEXT("threat checks %d/%d"),Errors,Checks));return;}
    UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d threat checks=%d"),Width,HeightPx,Checks);
    bTour=false;FPlatformMisc::RequestExit(false); return;
}
