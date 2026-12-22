#include "Waylight.h"
#include "ContactEffects.h"
#include "MarketPlay.h"
#include "PristonAudio.h"
#include "MarketRoutes.h"
#include "SunwellCast.h"
#include "TownFigure.h"
#include "Engine/GameInstance.h"
#include "EngineUtils.h"

void AMarketController::CheckStreetView()
{
    auto* Player=Cast<ATraveler>(GetPawn());
    if(!Player || !Guide()) return;
    const auto& Person=SunwellCast::At(Guide()->ResidentIndex);
    if(Person.Service==SunwellCast::EService::None) return;
    // Keep an unobstructed orbit intact. When arriving from behind the
    // counter, check for space on the street before blending out of portrait.
    const FVector Pivot=Player->GetActorLocation()+FVector(0,0,45);
    FCollisionQueryParams Ignore(SCENE_QUERY_STAT(StreetView),false,Player);
    Ignore.AddIgnoredActor(Guide());
    auto Clear=[&](double Yaw,double Pitch)
    {
        return !GetWorld()->SweepTestByChannel(Pivot,Pivot-FRotator(Pitch,Yaw,0).Vector()*650.,
            FQuat::Identity,ECC_Camera,FCollisionShape::MakeSphere(28),Ignore);
    };
    if(Clear(Player->Heading(),Player->Tilt())) return;
    for(double Angle:{180.,135.,225.,90.,270.,0.})
    {
        const double Yaw=Person.Yaw+Angle;
        if(!Clear(Yaw,-52.)) continue;
        Player->Orbit(FRotator::NormalizeAxis(Yaw-Player->Heading()),-52-Player->Tilt());
        return;
    }
}

void AMarketController::ShowLessonNotice(const TCHAR* Message)
{
    NoticeText=Message;
    NoticeLeft=4.f;
}

void AMarketController::UpdateWaylight(float Dt)
{
    if(NoticeLeft>0 && (NoticeLeft-=Dt)<=0) NoticeText.Reset();
    if(Sparks.IsEmpty()) return;
    TrailLeft-=Dt;
    const bool Arrived=GetPawn() && FVector::DistSquared2D(GetPawn()->GetActorLocation(),Sparks.Last())<FMath::Square(130.);
    if(Arrived) GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Arrival);
    if(TrailLeft<=0 || !GetPawn() || Arrived) Sparks.Reset();
}

void AMarketController::UseWaylight(EWaylightAction Action)
{
    using E=EWaylightAction;
    using Service=SunwellCast::EService;
    if(!GetPawn() || Room || bGraphicsOpen) return;
    auto& Lesson=*GetGameInstance()->GetSubsystem<UWaylightSession>();
    if(InDialogue())
    {
        if(!Guide()->CanTalkTo(GetPawn())) return;
        const auto Trade=SunwellCast::At(Guide()->ResidentIndex).Service;
        // Keep deterministic tours on their simulation clock. Player clicks use
        // wall time so pausing or a long frame cannot swallow the next action.
        const double Time=bTour?GetWorld()->GetRealTimeSeconds():FPlatformTime::Seconds();
        if(Time<NextServiceClick) return;
        if(Trade==Service::Lesson && Action==E::Train && PlayerLook()==3)
        {
            Cancel();
            bUniversity=true;
            AtlasNavigate(EAtlasPage::Spells);
            return;
        }
        if(Trade==Service::Lesson && Action==E::Teach && (!Lesson.Learned() || Lesson.CanRest()))
        {
            const bool First=!Lesson.Learned();
            Lesson.Teach();
            GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(First?EPristonCue::Learn:EPristonCue::Restore);
            FContactEffects::Play(GetWorld(),First?EPristonVisualCue::Learn:EPristonVisualCue::Mana);
            ShowLessonNotice(First ? TEXT("Waylight learnt. Choose Practise to try it.") : TEXT("Mana restored. Try another route."));
        }
        else if(Trade==Service::Lesson && Action==E::Practise && Lesson.Learned())
        {
            Cancel();
            bPickingLight=true;
            GetGameInstance()->GetSubsystem<UPristonAudio>()->UI(TEXT("Open"));
        }
        else return;
        // The primary button can change under the pointer after a lesson.
        NextServiceClick=Time+.42;
        return;
    }

    NoticeText.Reset();
    if(Action==E::FindTeacher || Action==E::FindMerchant)
    {
        const Service Wanted=Action==E::FindTeacher ? Service::Lesson : Service::Potions;
        for(TActorIterator<ATownGuide> It(GetWorld());It;++It)
        {
            if(SunwellCast::At(It->ResidentIndex).Service!=Wanted) continue;
            Meet(*It);
            if(!InDialogue() && !bApproaching) ShowLessonNotice(TEXT("No clear route. Try from the street."));
            return;
        }
        return;
    }
    if(!Lesson.Learned()) return;
    if(Action==E::Drink)
    {
        bPickingLight=false;
        if(Lesson.Drink()) ShowLessonNotice(TEXT("Mana restored. Waylight is ready."));
        else
        {
            GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked,Lesson.Charged()?1:0);
            ShowLessonNotice(Lesson.Charged()?TEXT("Mana is full. You kept your draught."):TEXT("Your bag is empty."));
        }
        return;
    }
    if(Action==E::Choose)
    {
        bPickingLight=!bPickingLight;
        GetGameInstance()->GetSubsystem<UPristonAudio>()->UI(bPickingLight?TEXT("Open"):TEXT("Back"));
        return;
    }
    if(!bPickingLight || (Action!=E::Gate && Action!=E::Fountain)) return;
    bPickingLight=false;
    if(!Lesson.Charged())
    {
        GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked);
        ShowLessonNotice(Lesson.Bottles() ? TEXT("Out of mana. Drink a draught.") :
            Lesson.Coins() ? TEXT("Out of mana. Visit Silvan at the market.") : TEXT("Rest with Anselm to recover mana."));
        return;
    }
    const FVector Goal=Action==E::Gate ? FVector(MarketRoutes::GateX+440.,0,0) : MarketRoutes::Market;
    if(FVector::DistSquared2D(GetPawn()->GetActorLocation(),Goal)<FMath::Square(160.))
    {
        GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked);
        ShowLessonNotice(TEXT("You are already here. Mana kept."));
        return;
    }
    // Query Recast separately. The spell never takes ownership of movement.
    TArray<FVector> Points;
    if(!PlanRoute(Goal,Points))
    {
        GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Blocked);
        ShowLessonNotice(TEXT("No clear path. Mana kept."));
        return;
    }
    if(!Lesson.SpendMana()) return;
    GetGameInstance()->GetSubsystem<UPristonAudio>()->Effect(EPristonCue::Waylight);
    if(auto* Player=Cast<ATraveler>(GetPawn())) Player->CastSpell();
    Sparks.Reset();
    for(int32 I=1;I<Points.Num();++I)
    {
        const FVector A=Points[I-1], B=Points[I];
        const int32 Steps=FMath::CeilToInt(FVector::Dist2D(A,B)/80.);
        for(int32 Step=0;Step<Steps;++Step)
            Sparks.Add(FMath::Lerp(A,B,double(Step)/Steps));
    }
    Sparks.Add(Points.Last());
    TrailLeft=60.f;
    ShowLessonNotice(Action==E::Gate ? TEXT("Follow the sparks to Sun Gate.") : TEXT("Follow the sparks to the market fountain."));
}
