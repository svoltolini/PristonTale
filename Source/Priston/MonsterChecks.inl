// Development tour only. Exercise the real subsystem and installed assets in
// a disposable session. No camera, input or battle overrides in normal play.
if(FParse::Param(FCommandLine::Get(),TEXT("DenChecks")))
{
    int Failures=0,Checks=0;
    auto Expect=[&](bool Result,const TCHAR* Label,int Index)
    {
        ++Checks;
        if(!Result)
        {
            ++Failures;
            UE_LOG(LogTemp,Warning,TEXT("DenFail %s site=%d"),Label,Index);
        }
    };
    auto Place=[&](FVector P)
    {
        P.Z=Height(P.X,P.Y)+99;
        Player->SetActorLocation(P,false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto Tick=[&](float Seconds) { return Hunt->TickHunt(Seconds,*Player,true,false); };
    auto Reset=[&]()
    {
        Hunt->ClearTarget();
        Place(Bell);
        Hunt->HP=Life(Hunt->Level);
        Tick(.02f);
    };
    auto* Body=Cast<UMageMesh>(Player->GetMesh());
    for(int Look:{0,1,2,3,4,5,0})
    {
        const bool Valid=Body && Body->SelectLook(Look) && Body->CurrentLook()==Look;
        UE_LOG(LogTemp,Display,TEXT("DenLook index=%d active=%d"),Look,int(Valid));
        Expect(Valid,TEXT("player look"),Look);
        if(Valid && Look!=3)
        {
            Reset();
            Place(Hunt->Animals[0].Feet+FVector(122,0,0));
            Hunt->Target=0;
            const auto Prior=Hunt->Hits;
            for(int Frame=0;Frame<31;++Frame) Tick(1.f/60);
            Expect(Hunt->Hits==Prior+1 && Hunt->BasicConfirmed && Hunt->HitLook==Look,TEXT("basic attack"),Look);
            Reset();
        }
    }
    for(int K=1;K<=BellThief;++K)
    {
        const int I=Sites().IndexOfByPredicate([K](const FSite& V){ return V.Kind==K && V.Pack==INDEX_NONE; });
        if(!Hunt->Available(I)) { Fail(TEXT("missing solo")); return; }
        auto* Model=Cast<UDenMesh>(Hunt->Models[I].Get());
        if(!Model) { Fail(TEXT("missing v2 mesh")); return; }
        auto* Clip=LoadObject<UAnimSequence>(nullptr,*ModelPath(K,TEXT("A")));
        auto* Asset=Model->GetSkeletalMeshAsset();
        const auto& Site=Sites()[I];
        auto& A=Hunt->Animals[I];
        const int Anchor=Model->GetBoneIndex(Den::Bodies[K-1].Anchor);
        UE_LOG(LogTemp,Display,TEXT("DenArt %s site=%d lod=%d slots=%d bones=%d anchor=%d sequence=%.3f bytes=%llu mesh=%llu"),
            Site.Name(),I,Asset->GetLODNum(),Model->GetNumMaterials(),Model->GetNumBones(),Anchor,Clip->GetPlayLength(),
            uint64(Clip->GetResourceSizeBytes(EResourceSizeMode::EstimatedTotal)),uint64(Asset->GetResourceSizeBytes(EResourceSizeMode::EstimatedTotal)));
        Expect(Anchor>=0 && Asset->GetLODNum()==3 && Model->GetNumMaterials()==2,TEXT("installed rig"),I);
        const bool Dual=Site.Species().Caster;
        const float First=Dual?1.36f:1.1f;
        const int Damage=Hit(HuntRank(K));
        auto Start=[&](double Distance)
        {
            Reset();
            Hunt->Target=I;
            Hunt->EnemyHP=Health(HuntRank(K));
            Hunt->Strike=90;
            Hunt->Counter=First;
            Place(A.Feet+FVector(Distance,0,0));
        };
        for(int Hz:{30,60,120,0})
        {
            const float Step=1.f/(Hz?Hz:60);
            const int Trials=Dual?9:4;
            for(int Trial=0;Trial<Trials;++Trial)
            {
                const double Range=Site.Range();
                const double D[]={100.,Range,Range+.2,Range-.5,244.,245.,246.,246.,246.};
                Start(D[Trial]);
                const auto Bites=Hunt->Bites,Launches=Hunt->Launches;
                const int HP=Hunt->HP;
                const bool Legal=Trial!=2;
                const bool Ranged=Legal && Site.Ranged(D[Trial]);
                float Age=0,Release=-1,Contact=-1;
                int Action=-1;
                bool Stalled=false;
                while(Age<First+.64f)
                {
                    const bool Stall=!Hz && !Stalled && Age>.81f;
                    if(Stall) Stalled=true;
                    const float Dt=Stall?.63f:Step;
                    if((Trial==7 && Age>.61f) || (Trial==8 && A.Missile>0))
                    {
                        // Change distance without also stepping out of the lane
                        // once a flanker has moved. ThreatChecks tests lateral motion.
                        const auto Forward=A.Move.Live?A.Move.Axis:(Player->GetActorLocation()-A.Feet).GetSafeNormal2D();
                        Place(A.Feet+Forward*244.);
                    }
                    const float Old=Hunt->Counter;
                    Hunt->TickHunt(.15f,*Player,true,true);
                    Expect(Old==Hunt->Counter,TEXT("paused counter"),I);
                    Age+=Dt;
                    Tick(Dt);
                    if(Release<0 && Hunt->Launches!=Launches)
                    {
                        Release=Age;
                        Expect(Model->ActionStart()==Den::Cast.Start && FMath::Abs(Model->ActionFrame()-Den::Impact)<.01f,TEXT("release frame"),I);
                    }
                    if(Contact<0 && Hunt->Bites!=Bites)
                    {
                        Contact=Age;
                        Action=Model->ActionStart();
                        const bool Pose=K==1?(Action==234 || Action==271):Action==Den::Strike.Start || Action==Den::Shift.Start;
                        Expect(Ranged || (Pose && FMath::Abs(Model->ActionFrame()-(K==1?18:Den::Impact))<.01f),TEXT("contact frame"),I);
                        Expect((Old<=Dt+.0001f || Ranged) && FMath::IsNearlyEqual(Hunt->Counter-FMath::Max(0.f,Old-Dt),Dual?1.75f:1.15f),TEXT("cadence"),I);
                    }
                }
                const bool Match=(Hunt->Launches-Launches==uint32(Ranged) && Hunt->Bites-Bites==uint32(Legal) &&
                    HP-Hunt->HP==(Legal?Damage:0) && (!Legal || (Contact>=First-((Trial==7 || Trial==8)?.035f:.0001f) && Contact<=First+(Hz?Step:.63f)+.0001f)));
                Expect(Match,TEXT("single impact"),I);
                UE_LOG(LogTemp,Display,TEXT("DenTest kind=%d hz=%d trial=%d distance=%.1f release=%.4f impact=%.4f action=%d damage=%d ok=%d"),
                    K,Hz,Trial,D[Trial],Release,Contact,Action,HP-Hunt->HP,int(Match));
            }
        }
        Start(Site.Range()-1);
        Tick(First-.31f);
        const uint32 BeforeCancel=Hunt->Bites;
        Hunt->ClearTarget();
        Tick(.44f);
        Expect(!A.Missile && !A.Warned && Hunt->Bites==BeforeCancel,TEXT("cancel"),I);
        Start(114);
        Hunt->HP=1;
        Hunt->Counter=.01f;
        Expect(Tick(.03f) && Safe(Player->GetActorLocation()) && !A.Missile,TEXT("recover"),I);
        Start(Site.Range()-1);
        const int Wins=Hunt->Wins,Gold=Hunt->GoldEarned,Drops=Hunt->Bag[K];
        Hunt->EnemyHP=1;
        Hunt->Strike=Hunt->Counter=.01f;
        const uint32 Prior=Hunt->Bites;
        Tick(.03f);
        Hunt->Collect(I);
        Expect(Hunt->Wins==Wins+1 && Hunt->GoldEarned==Gold+Site.Species().Coins && Hunt->Bag[K]==Drops+1 &&
            Hunt->Bites==Prior && !A.Missile && A.Fall>0,TEXT("one reward on interruption"),I);
        const float Rest=Hunt->Cooldown[I];
        Place(Site.P+FVector(1199,0,0));
        Tick(Rest+.01f);
        Expect(!Hunt->Available(I),TEXT("hold respawn"),I);
        Place(Site.P+FVector(1201,0,0));
        Tick(2.01f);
        Expect(Hunt->Available(I) && A.Fall==0 && !A.Missile,TEXT("release respawn"),I);
        UE_LOG(LogTemp,Display,TEXT("DenSolo kind=%d rest=%.1f gold=%d drops=%d wins=%d"),K,Rest,Hunt->GoldEarned,Hunt->Bag[K],Hunt->Wins);
    }
    for(int P=0;P<Hunt->Packs.Num();++P)
    {
        auto& Pack=Hunt->Packs[P];
        const FVector Centre=Clearings[P].Centre();
        const int First=Pack.First;
        for(int Count=3;Count<=5;++Count)
        {
            Reset();
            for(int Try=0;Try<100 && Pack.Size!=Count;++Try) Hunt->Restock(P);
            Expect(Pack.Size==Count,TEXT("group roll"),P);
            Place(Centre+FVector(890,0,0));
            const int K=Clearings[P].Kind;
            const uint32 Initial=Hunt->Bites;
            double Closest=MAX_dbl,Settled=MAX_dbl,Visual=MAX_dbl;
            float FirstHit=0;
            bool Running=false;
            int Peak=0,WithRoute=0;
            for(int N=1;N<=270;++N)
            {
                Tick(1.f/60);
                int Majors=0;
                for(int J=0;J<Count;++J)
                {
                    const auto& Action=Hunt->Animals[First+J].Move;
                    if(Action.Live && Action.Major) ++Majors;
                    if(Action.Live) Expect(!Action.Contains(Pack.OpeningPoint),TEXT("clear lane"),First+J);
                }
                Peak=FMath::Max(Peak,Majors);
                WithRoute+=int(Majors>0 && Pack.OpenSides);
                if(!FirstHit && Initial!=Hunt->Bites) FirstHit=N/60.f;
                for(int J=0;J<Count;++J)
                {
                    const auto& A=Hunt->Animals[First+J];
                    Running|=A.Running;
                    for(int L=0;L<J;++L)
                    {
                        const double Gap=FVector::Dist2D(A.Feet,Hunt->Animals[First+L].Feet);
                        const auto& B=Hunt->Animals[First+L];
                        Closest=FMath::Min(Closest,Gap);
                        Visual=FMath::Min(Visual,FVector::Dist2D(A.Feet+A.Lane,B.Feet+B.Lane));
                        if(N>250) Settled=FMath::Min(Settled,Gap);
                    }
                }
            }
            Expect(Peak==1 && WithRoute>0,TEXT("one warning with exit"),P);
            UE_LOG(LogTemp,Display,TEXT("DenRoute p=%d count=%d peak=%d clear=%d"),P,Count,Peak,WithRoute);
            Expect(Running && Pack.Alert && FirstHit>0 && Settled>90,TEXT("pursuit"),P);
            for(int J=0;J<Count;++J) Hunt->Animals[First+J].Bite=.005f;
            const auto Before=Hunt->Bites;
            const int HP=Hunt->HP;
            const auto Serial=Hunt->CueSerial;
            Tick(.01f);
            int Contacts=0;
            for(uint64 Id=Serial;Id<Hunt->CueSerial;++Id) Contacts+=Hunt->Cues[Id%Hunt->CueLimit].Event==ECue::Contact;
            Expect(Contacts==Count && int(Hunt->Bites-Before)==Count && HP-Hunt->HP==Count*FMath::DivideAndRoundUp(Hit(K),3),TEXT("simultaneous"),P);
            ChooseSite(First); Tick(.02f);
            ChooseSite(First+1); Tick(.02f);
            Expect(Hunt->Target==First+1 && Pack.Alert,TEXT("focus swap"),P);
            Hunt->Collect(First);
            const int Remaining=Pack.Alive;
            Cancel();
            Place(Centre+FVector(1601,0,0)); Tick(.04f);
            Expect(!Pack.Alert && !Hunt->Animals[First+1].Missile && Hunt->Animals[First+1].HP==Health(K),TEXT("escape"),P);
            Place(Centre); Tick(.04f);
            Expect(Pack.Alert && Pack.Alive==Remaining && !Hunt->Available(First),TEXT("re-entry"),P);
            Place(Centre+FVector(2199,0,0)); Tick(.04f);
            Hunt->HP=Life(Hunt->Level);
            for(int N=0;N<106;++N) Tick(1);
            Expect(!Hunt->Available(First),TEXT("pack hold"),P);
            Place(Centre+FVector(2201,0,0)); Tick(2.1f);
            Expect(Hunt->Available(First) && Pack.Alive==Pack.Size && !Pack.Alert,TEXT("pack restock"),P);
            UE_LOG(LogTemp,Display,TEXT("DenPack p=%d count=%d first=%.3f nearest=%.1f visual=%.1f settled=%.1f simultaneous=%d left=%d respawn=%d"),
                P,Count,FirstHit,Closest,Visual,Settled,Contacts,Remaining,Pack.Size);
        }
    }
    int W,H;
    GetViewportSize(W,H);
    if(Failures) { Fail(*FString::Printf(TEXT("den checks %d of %d"),Failures,Checks)); return; }
    UE_LOG(LogTemp,Display,TEXT("PristonTour PASS %dx%d den checks=%d"),W,H,Checks);
    bTour=false;
    FPlatformMisc::RequestExit(false);
    return;
}
