// Enter each scene at its opening range. Only player commands from here to
// the last defeat. Reward deltas and enemy health come from UWindbellHunt.
if(FParse::Param(FCommandLine::Get(),TEXT("BellBalance")))
{
    const bool Trained=FParse::Param(FCommandLine::Get(),TEXT("Trained"));
    const int Case=Stage/2;
    const bool Group=Case==1;
    const int Site=Case==0?0:Case==2?66:Hunt->Packs[2].First;
    if(Stage%2==0)
    {
        if(Elapsed<.65) return;
        Cancel();
        Hunt->ResetSolo();
        Hunt->Level=Case==0?1:7;
        Hunt->HP=Windbell::Life(Hunt->Level);
        B={}; B.Level=Hunt->Level; B.HP=Hunt->HP;
        B.Profile.Wand=Wand;
        B.Profile.Auto=!Trained;
        B.Profile.Skills[DivineRays].Practice=B.Profile.Skills[Sunlance].Practice=Trained?100:0;
        if(Group) B.Profile.Equip(Bellfall,1,7);
        Place(Group?Windbell::Clearings[2].Centre():Windbell::Sites()[Site].P+FVector(Case==2?280:360,0,0));
        S.HP=Hunt->HP; S.Wins=Hunt->Wins; S.XP=Hunt->XP;
        Next();
        return;
    }
    if(Elapsed>25 || FVector::Dist2D(Player->GetActorLocation(),Windbell::Bell)<1600)
    { Fail(TEXT("balance encounter")); return; }
    if(Hunt->Wins-S.Wins==(Group?5:1))
    {
        const int Award=Hunt->XP-S.XP;
        if(Award!=(Group?5*Windbell::Reward(7):Windbell::Reward(Case==2?9:1)) ||
            (Trained && B.Basics)) { Fail(TEXT("balance reward")); return; }
        UE_LOG(LogTemp,Display,TEXT("BELL_BALANCE trained=%d case=%d seconds=%.3f damage_taken=%d xp=%d xp_min=%.1f end_mp=%.2f actions=%d basics=%d"),
            int(Trained),Case,Elapsed,S.HP-Hunt->HP,Award,Award*60./Elapsed,B.MP,B.Starts,B.Basics);
        if(Case==2) Finish();
        else Next();
        return;
    }
    if(Elapsed<.15) return;
    if(!Group && Hunt->Target!=Site) ChooseSite(Site);
    if(!B.Contacts.Num() || B.BusyNow() || B.Queue.Id>=0) return;
    if(Case==0)
    {
        if(Trained && !B.Starts && FVector::Dist2D(B.Feet,Hunt->Position(Site))<=450)
            B.Request(DivineRays,B.Feet,true);
    }
    else if(Group)
    {
        if(Elapsed<1.48) return;
        if(!B.Starts) B.Request(Bellfall,B.Feet);
        else if(B.Profile.Skills[DivineRays].Ready<=B.Time) B.Request(DivineRays,B.Feet,Trained);
        else if(!Trained && Hunt->Target<0)
        {
            for(const auto& A:B.Contacts) if(A.HP>0) { ChooseSite(A.Id); break; }
        }
    }
    else if(B.Profile.Skills[Sunlance].Ready<=B.Time)
        B.Request(Sunlance,Hunt->Position(Site),Trained);
    return;
}
