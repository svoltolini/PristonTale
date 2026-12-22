#include "Windbell.h"
#include "MarketPlay.h"
#include "TownFigure.h"
#include "Mage.h"
#include "PristonAudio.h"
#include "PristonEffects.h"
#include "Components/MeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/GameInstance.h"
#include "NavigationSystem.h"
#include "ProceduralMeshComponent.h"
#include "Misc/PackageName.h"

bool UWindbellHunt::Sight(const ATraveler& Player,FVector Spot) const
{
    const FVector Eye=Player.GetActorLocation();
    FCollisionQueryParams Filter(SCENE_QUERY_STAT(BellSight),false,&Player);
    return !Player.GetWorld()->LineTraceTestByChannel(Eye,Spot+FVector(0,0,66),ECC_Visibility,Filter);
}

void UWindbellHunt::ResetSolo()
{
    if(Available(Solo))
    {
        auto& A=Animals[Solo];
        A.CancelMotion();
        A.Swings=0;
        A.HP=Windbell::Health(Windbell::HuntRank(Windbell::Sites()[Solo].Kind));
        A.Feet=Windbell::Sites()[Solo].P;
        A.Speed=0;
        A.Running=false;
    }
    if(Solo>=0) BellCast.Status.Remove(Solo);
    Solo=-1;
    Counter=EnemyHP=0;
}

void UWindbellHunt::ClericTick(ATraveler& Player,float Dt)
{
    using namespace Windbell;
    auto& B=BellCast;
    B.Level=Level; B.HP=HP;
    B.Feet=Player.GetActorLocation()-FVector(0,0,94);
    B.Safe=Safe(B.Feet);
#if UE_BUILD_DEVELOPMENT
    if(Projection)
    {
        const int Starts=B.Starts,ReleasedCount=B.Releases,Spark=B.SparkSerial;
        B.Advance(Dt);
        if(FParse::Param(FCommandLine::Get(),TEXT("WandBook")))
        {
            // A projection has no monster controller or wallet reward path.
            // Move only its practice markers. Actual dens keep their collision sweep below.
            for(auto& A:B.Contacts) if(!A.Push.IsNearlyZero())
            {
                const FVector From=A.Feet;
                A.Feet+=A.Push; A.Feet.Z=Height(A.Feet.X,A.Feet.Y); A.Push={};
                for(auto& E:B.Events) if(E.Time==B.Time && E.Victim==A.Id) E.Moved=A.Feet-From;
            }
            if(Spark!=B.SparkSerial)
            {
                auto* Wallet=GetGameInstance()->GetSubsystem<UWaylightSession>();
                const int Old=Wallet->Stamina();
                Wallet->RestoreSpark();
                for(auto& E:B.Events) if(E.Time==B.Time && E.Serial==B.SparkSerial && !E.Order)
                    E.SelfSpark=Wallet->Stamina()>Old;
            }
        }
        PresentBell(Player,Starts,ReleasedCount);
        return;
    }
#endif
    if(Available(Target) && Sites()[Target].Plant() && FVector::Dist2D(Position(Target),B.Feet)<=235)
        Collect(Target);
    if(Solo>=0 && (!Available(Solo) || Alert>=0 || B.Safe || FVector::Dist2D(Sites()[Solo].P,B.Feet)>1450 ||
        FVector::Dist2D(Position(Solo),B.Feet)>1020 || !Sight(Player,Position(Solo))))
    {
        if(Target==Solo) { ClearTarget(); B.Cancel(); }
        ResetSolo();
    }
    const bool Hostile=Available(Target) && !Sites()[Target].Plant();
    if(Alert<0 && !B.Safe && Hostile && Sites()[Target].Pack<0 && Solo<0 &&
        FVector::Dist2D(Position(Target),B.Feet)<=800 && Sight(Player,Position(Target)))
    {
        Solo=Target;
        auto& A=Animals[Solo];
        A.HP=Health(HuntRank(Sites()[Solo].Kind));
        Counter=Sites()[Solo].Species().Caster?1.36f:1.1f;
        Cue(Solo,ECue::Notice);
    }
    if(Solo>=0)
    {
        const auto& Site=Sites()[Solo];
        auto& A=Animals[Solo];
        const FVector Gap=B.Feet-A.Feet;
        const double D=FMath::Max(0.,Gap.Size2D()-Site.Range()*.8);
        const auto Step=(A.Move.Live || A.Connected<.24f)?FVector::ZeroVector:Gap.GetSafeNormal2D()*FMath::Min(D,Dt*306.*B.Speed(Solo));
        A.Feet+=Step;
        A.Feet.Z=Height(A.Feet.X,A.Feet.Y);
        A.Speed=Step.Size()/FMath::Max(.001f,Dt);
        A.Stride+=Step.Size()/110;
        A.Running=A.Speed>80;
        if(!A.Move.Live) A.Yaw=FMath::FixedTurn(A.Yaw,float(Gap.Rotation().Yaw),Dt*310.f);
        EnemyHP=A.HP;
    }
    const int NewDen=Alert>=0?1000+Alert:Solo;
    if(B.Den!=NewDen)
    {
        B.MarkUses=0;
        B.RelayUses=0;
        B.Status.Reset();
        B.Den=NewDen;
        for(auto& C:B.Pending) C.Den=-1;
        if(B.Lift.Id>=0 && B.Lift.Id!=SunBell::PilgrimsGrace) B.Cancel();
    }
    B.Selected=Hostile?Target:-1;
    B.Contacts.Reset();
    if(B.RelayUses) B.RelayVisible=Sight(Player,B.RelayPoint);
    auto Sample=[&](int I)
    {
        if(!Available(I) || !Models.IsValidIndex(I) || !Models[I].IsValid()) return;
        const auto& A=Animals[I];
        const auto& Site=Sites()[I];
        B.Contacts.Add({I,A.HP,Health(HuntRank(Site.Kind)),A.Feet,Site.Kind==Rare,
            Models[I]->IsVisible() && Sight(Player,A.Feet) && !Safe(A.Feet),A.Move.Breakable()});
        if(B.RelayUses) B.Contacts.Last().RelaySight=!Player.GetWorld()->LineTraceTestByChannel(
            B.RelayPoint+FVector(0,0,70),A.Feet+FVector(0,0,70),ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(RelaySight),false,&Player));
    };
    if(Solo>=0) Sample(Solo);
    if(Alert>=0) for(int J=0;J<Packs[Alert].Size;++J) Sample(Packs[Alert].First+J);
    B.ClearAim=B.Lift.Id<0 || SunBell::Info(B.Lift.Id).Shape!=SunBell::Ground ||
        (Sight(Player,B.Lift.Point) && !Safe(B.Lift.Point) && FMath::Abs(B.Lift.Point.Z-B.Feet.Z)<175);
    const int Starts=B.Starts,ReleasedCount=B.Releases,BeforeSpark=B.SparkSerial;
    B.Advance(Dt);
    if(B.SparkSerial!=BeforeSpark)
    {
        auto* Wallet=GetGameInstance()->GetSubsystem<UWaylightSession>();
        const int Old=Wallet->Stamina();
        Wallet->RestoreSpark();
        if(Wallet->Stamina()>Old) for(auto& E:B.Events)
            if(E.Serial==B.SparkSerial && E.Time==B.Time && !E.Order) E.SelfSpark=true;
    }
    HP=B.HP;
    for(const auto& T:B.Contacts)
    {
        auto& A=Animals[T.Id];
        if(const auto* S=B.Status.Find(T.Id); S && S->Silence>B.Time)
        {
            if(A.Move.Breakable())
            {
                auto Ring=A.Move;
                A.CancelMotion();
                Ring.Live=false; Ring.Broken=true; Ring.Fade=.27f;
                A.Move=Ring;
                Cue(T.Id,ECue::Stop);
            }
            float& Clock=Solo==T.Id?Counter:A.Bite;
            if(!A.Move.Live && Windbell::Sites()[T.Id].Ranged(FVector::Dist2D(B.Feet,A.Feet)))
                Clock=FMath::Max(Clock,float(S->Silence-B.Time+1.13));
        }
        if(!T.Push.IsNearlyZero() && T.HP>0)
        {
            const FVector Start=A.Feet;
            for(int J=1;J<=10;++J)
            {
                FVector Goal=T.Feet+T.Push*(.1*J);
                Goal.Z=Height(Goal.X,Goal.Y);
                if(Safe(Goal) || FMath::Abs(Goal.Z-A.Feet.Z)>24 || GetWorld()->SweepTestByChannel(
                    A.Feet+FVector(0,0,55),Goal+FVector(0,0,55),FQuat::Identity,ECC_Pawn,
                    FCollisionShape::MakeSphere(34),FCollisionQueryParams(SCENE_QUERY_STAT(BellPush),false,&Player))) break;
                A.Feet=Goal;
            }
            for(auto& E:B.Events)
                if(E.Time==B.Time && E.Victim==T.Id && (E.Id==SunBell::DawnOrbit || E.Id==SunBell::WinterCourt))
                    E.Moved=A.Feet-Start;
        }
        if(T.HP==A.HP) continue;
        A.HP=T.HP;
        A.Recoil=A.Reaction=.32f;
        if(T.Id==Target || T.Id==Solo) EnemyHP=T.HP;
        if(T.HP>0) Cue(T.Id,ECue::Flinch);
        else
        {
            const int PreviousLevel=Level;
            Collect(T.Id);
            if(Level>PreviousLevel)
            {
                B.Induction=B.Time;
                for(int Id=0;Id<SunBell::Count;++Id) if(SunBell::Info(Id).Level==Level)
                {
                    B.Unlock=Id;
                    B.UnlockUntil=B.Time+10;
                }
            }
            if(Solo==T.Id) ResetSolo();
            if(Target<0) B.AutoFire=false;
        }
    }
    PresentBell(Player,Starts,ReleasedCount);
}

void UWindbellHunt::PresentBell(ATraveler& Player,int Started,int ReleasedCount)
{
    auto& B=Caster();
    auto* Audio=GetGameInstance()->GetSubsystem<UPristonAudio>();
    using namespace SunBell;
    using Q=EPristonCue;
    const bool Charging=B.Lift.Id==DivineRays;
    if(Charging!=bRayCharging)
    {
        Audio->Effect(Charging?Q::RayGather:Q::RayStop);
        bRayCharging=Charging;
    }
    const bool StormWind=B.Lift.Id==HighTempest;
    if(StormWind!=bStormCharging)
    {
        Audio->Effect(StormWind?Q::StormGather:Q::StormBreak);
        bStormCharging=StormWind;
    }
    if(Started!=B.Starts && B.Pose.Id!=DivineRays && B.Pose.Id!=HighTempest)
    {
        if(B.Pose.Id==Bellbolt) { ++Casts; Sounds.Add(Q::Begin,3); }
        else Audio->Effect(Q::Intake);
    }
    if(ReleasedCount!=B.Releases)
    {
        if(B.GraceSerial==B.Pose.Serial) Audio->Effect(Q::Mend);
        if(B.NextBasic>B.Time && B.Pose.Id==Bellbolt) { ++Releases; Sounds.Add(Q::Release,3); }
    }
    TSet<int> Heard;
    for(const auto& E:B.Events)
    {
        if(E.Time!=B.Time) continue;
        if(E.Id==Bellbolt) { ++Hits; Sounds.Add(Q::Impact,3,E.To); }
        else if(!Heard.Contains(E.Serial))
        {
            int N=0; for(const auto& V:B.Events) if(V.Serial==E.Serial && V.Time==E.Time) ++N;
#if UE_BUILD_DEVELOPMENT
            if(FParse::Param(FCommandLine::Get(),TEXT("WandTrace")))
                UE_LOG(LogTemp,Display,TEXT("WAND_AUDIO t=%.6f id=%d serial=%d count=%d"),B.Time,E.Id,E.Serial,N);
#endif
            const bool Frost=E.Id==Frostwake || E.Id==WinterCourt || E.Id==WhiteSquall || E.Id==LongWinter;
            Audio->Effect(E.Id==DivineRays?Q::RayContact:E.Id==HighTempest?Q::StormClap:Frost?Q::Ice:E.Id==PilgrimsGrace?Q::Mend:
                E.Id==Bellfall || E.Id==StormRelay?Q::Toll:E.Id==Hush?Q::Clamp:E.Id==Sunbrand?Q::Brand:
                E.Id==DawnOrbit?Q::Orbit:E.Id==LastLight?Q::FinalRay:E.Id==NoondayRay?Q::Beam:Q::Lance,
                E.Id==HighTempest?N+16*E.Pulse+64*int(E.Charged):N);
        }
        Heard.Add(E.Serial);
    }
}

void UWindbellHunt::Lesson(ATraveler& Player,int Id)
{
    Exercise=Id;
    LessonStep=0;
    Practice={};
    auto& B=Practice;
    B.Preview=true; B.Level=Level; B.HP=Windbell::Life(Level)-15;
    B.Ally=40; B.AllyMax=80;
    B.Profile.Wand=BellCast.Profile.Wand;
    B.Den=0; B.Selected=0;
    B.Feet=Player.GetActorLocation()-FVector(0,0,94);
    for(int I=0;I<3;++I)
    {
        const double R=Id==SunBell::StormRelay && !I?590.:217.;
        const FVector At=B.Feet+Player.GetActorForwardVector().RotateAngleAxis(120*I,FVector::UpVector)*R;
        B.Contacts.Add({I,100000,100000,At,false,true,true});
    }
    if(!Magic.IsValid()) PrepareMagic(Player,Player.Paint);
    CastChecked<UMageMesh>(Player.GetMesh())->Combat=this;
}
void UWindbellHunt::LessonTick(ATraveler& Player,float Dt)
{
    auto& B=Practice;
    const int PriorHits=B.Hits;
    const double PriorExpiry=B.Expire;
    const int Before=B.Starts,ReleasedCount=B.Releases,Credits=B.Credits;
    B.Advance(Dt);
    PresentBell(Player,Before,ReleasedCount);
    if(LessonStep>=3) return;
    if(((Exercise==SunBell::PilgrimsGrace && B.Grace) || (Exercise==SunBell::Sunbrand && B.MarkUses) ||
        (Exercise==SunBell::StormRelay && B.RelayUses)) && !B.BusyNow() && !B.Pending.Num() && !B.Credits)
        B.Request(SunBell::DivineRays,B.Feet);
    if(B.Credits==Credits || (Exercise==SunBell::PilgrimsGrace && B.LastGrace!=B.GraceSerial) ||
        (Exercise==SunBell::Sunbrand && B.LastMark!=B.MarkSerial) ||
        (Exercise==SunBell::StormRelay && B.LastRelay!=B.RelaySerial)) return;
    if(Exercise!=SunBell::DivineRays) LessonStep=3;
    else
    {
        if(B.Hits-PriorHits!=3) return;
        if(LessonStep==2 && B.Time-PriorExpiry+12>1.12) LessonStep=1;
        ++LessonStep;
        auto& Study=B.Profile.Skills[Exercise];
        Study.Practice=100;
        Study.Ready=B.Busy;
    }
    if(LessonStep>=3) { B.StopInput(); BellCast.Profile.Graduate(Exercise); }
}

bool AMarketController::BellAim(FVector& Out) const
{
    FVector2D Mouse;
    if(!Pointer(Mouse)) return false;
    if(auto* UI=Cast<AMarketHUD>(GetHUD()))
    {
        const int I=UI->SiteAt(UI->LocalPixel(Mouse));
        auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
        if(Hunt->Available(I)) { Out=Hunt->Position(I); return true; }
        if(UI->OverControl(UI->LocalPixel(Mouse))) return false;
    }
    FHitResult Hit;
    if(!GetHitResultAtScreenPosition(Mouse,ECC_Visibility,false,Hit) || Hit.ImpactNormal.Z<.55) return false;
    Out=Hit.ImpactPoint;
    return true;
}
void AMarketController::Step(FVector At)
{
    auto& B=GetGameInstance()->GetSubsystem<UWindbellHunt>()->BellCast;
    if(B.Time<B.StepReady) { B.Reject(TEXT("Veil Step recovering")); return; }
    auto* Player=CastChecked<ATraveler>(GetPawn());
    const FCollisionQueryParams Filter(SCENE_QUERY_STAT(VeilGround),false,Player);
    const FVector From=Player->GetActorLocation(),Delta=(At-From).GetSafeNormal2D();
    FVector End=From;
    for(int J=1;J<=16;++J)
    {
        const auto Point=From+Delta*double(20*J);
        FHitResult Floor;
        const FVector Probe(Point.X,Point.Y,End.Z);
        if(!GetWorld()->LineTraceSingleByChannel(Floor,Probe,Probe-FVector(0,0,135),ECC_Visibility,Filter)
            || !Player->GetCharacterMovement()->IsWalkable(Floor) || FMath::Abs(Floor.ImpactPoint.Z+94-End.Z)>32)
        {
#if UE_BUILD_DEVELOPMENT
            if(bTour) UE_LOG(LogTemp,Display,TEXT("VEIL floor %d point=%s end=%s hit=%s"),J,*Probe.ToString(),*End.ToString(),*Floor.ToString());
#endif
            break;
        }
        const FVector Goal=Floor.ImpactPoint+FVector(0,0,94);
        FHitResult Obstacle;
        if(GetWorld()->SweepSingleByChannel(Obstacle,End,Goal,FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(35,72),Filter))
        {
#if UE_BUILD_DEVELOPMENT
            if(bTour) UE_LOG(LogTemp,Display,TEXT("VEIL wall %d %s"),J,*Obstacle.ToString());
#endif
            break;
        }
        End=Goal;
    }
    if(FVector::Dist2D(End,From)<12) { B.Reject(TEXT("Path blocked")); return; }
    if(!GetGameInstance()->GetSubsystem<UWaylightSession>()->SpendStep()) { B.Reject(TEXT("Need 25 stamina")); return; }
    ClearRoute(); ReleaseGround(); FollowSite=-1;
    Player->GetCharacterMovement()->StopMovementImmediately();
    B.Cancel();
    B.StepFrom=From; B.StepTo=End; B.StepEnd=B.Time+.32; B.StepReady=B.Time+4;
}
void AMarketController::UpdateCleric(float Dt)
{
    using namespace SunBell;
    auto* Hunt=GetGameInstance()->GetSubsystem<UWindbellHunt>();
    auto& B=Hunt->Caster();
    auto* Player=CastChecked<ATraveler>(GetPawn());
    if(Hunt->Exercise>=0)
    {
        Hunt->LessonTick(*Player,Dt);
        Hunt->DrawMagic(*Player);
        return;
    }
    if(!bInVale) { B.Advance(Dt); return; }
    if(B.StepEnd>B.Time)
    {
        const double P=FMath::Clamp(1-(B.StepEnd-B.Time-Dt)/.32,0.,1.);
        Player->SetActorLocation(FMath::Lerp(B.StepFrom,B.StepTo,FMath::SmoothStep(0.,1.,P)),true);
        if(P>=1 && FVector::Dist2D(Player->GetActorLocation(),B.StepTo)<12) B.WayUntil=B.StepEnd+3;
    }
    for(const auto& C:B.Pending) if(C.Id==NoondayRay)
    {
        FVector Aim;
        if(BellAim(Aim)) B.ChannelAim=Aim;
        Player->SetActorRotation((C.Point-C.From).Rotation());
        ClearRoute();
        Player->GetCharacterMovement()->StopMovementImmediately();
    }
    if(B.Aiming.Id>=0 && !BellAim(B.Aiming.Aim)) B.Aiming={};
    if(B.Held.Id==Sunlance && !bTour)
    {
        FVector Aim;
        if(!BellAim(Aim)) B.Held={};
    }
    if(B.Lift.Id>=0 || B.Queue.Id>=0 || B.Held.Id>=0)
    {
        const auto Id=B.Lift.Id>=0?B.Lift.Id:B.Queue.Id>=0?B.Queue.Id:B.Held.Id;
        const auto& D=Info(Id);
        if(D.Lift>=390 || Id==Bellbolt)
        {
            ClearRoute();
            ReleaseGround();
            Player->GetCharacterMovement()->StopMovementImmediately();
        }
        else Player->GetCharacterMovement()->MaxWalkSpeed*=.6f;
        if(D.Shape!=Radial && D.Shape!=Blessing)
        {
            const FVector Aim=B.Lift.Id>=0?B.Lift.Point:B.Queue.Id>=0?B.Queue.Aim:B.Held.Aim;
            Player->SetActorRotation((Aim-Player->GetActorLocation()).GetSafeNormal2D().Rotation());
        }
    }
}
