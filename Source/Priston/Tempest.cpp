#include "BellSilk.h"
#include "Windbell.h"
#include "Components/PointLightComponent.h"

// A single world-space cell. The spell clock owns its lifetime. Only recorded
// contacts can ground a leader. In-cloud lightning cannot select another victim.
void UBellSilk::DrawTempest(FVector Tip,int& Lit)
{
    using namespace SunBell;
    using Vec=FVector;
    using Ink=FLinearColor;
    const auto& B=Hunt->Caster();
    const bool Lift=B.Lift.Id==HighTempest;
    const auto* Zone=B.Zones.FindByPredicate([](const FState::FZone& A){return A.Id==HighTempest;});
    const auto* Contact=B.Events.FindByPredicate([](const FFeedback& A){return A.Id==HighTempest && A.Damage>0;});
    auto* Layer=StormLayer.Get();
    if(Lift || Zone) SpentAt=-100.;
    else if(Contact)
    {
        SpentAt=Contact->Time;
        SpentMark=Contact->Aim;
    }
    const double Since=B.Time-SpentAt;
    const bool Remnant=!Lift && !Zone && Since>=0. && Since<1.05;
    if(!Lift && !Zone && !Contact && !Remnant)
    {
        if(Layer && Layer->GetNumSections()) Layer->ClearAllMeshSections();
        return;
    }
    const auto Saturate=[](double X){return FMath::Clamp(X,0.,1.);};
    const auto Ease=[](double A,double C,double X){return FMath::SmoothStep(A,C,X);};
    const auto Dir=[](double T){return Vec(FMath::Cos(T),FMath::Sin(T),0.);};
    const Vec Z=Vec::UpVector;
    const Ink Pearl(.82,.93,1), Cobalt(.10,.24,1), Arc(.49,.66,1), Iris(.33,.095,1);
    const Vec Mark=Lift?B.Lift.Point:Zone?Zone->Point:SpentMark;
    const Vec Base=Ground(Mark,2.);
    const double Age=Lift?B.Time-B.Lift.Due:Zone?4.-(Zone->End-B.Time):Since;
    const bool Gathering=Lift || Age<0;
    const bool Strong=Zone?Zone->Full:Contact?Contact->Charged:false;
    const double Grow=Ease(-.59,-.035,Age);
    const double Dissolve=Zone?Ease(3.36,4.,Age):Lift?0.:Ease(.096,1.05,Since);
    const double Alive=Grow*(1.-Dissolve);
    const double Clock=Age+.60;
    const double Phase=FMath::Frac(FMath::Max(0.,Age));
    const double Build=Gathering?Grow:Age>3 || Remnant?0.:Ease(.55,.98,Phase);
    const double Impact=Contact?1.-Ease(.044,.41,B.Time-Contact->Time):0.;
    const double Flash=Quiet?.17*Impact:.94*Impact;
    const double Strength=Quiet?.56:1.;
    const double Radius=Info(HighTempest).Width;
    const double Roil=Clock*.56;
    const Vec Centre=Base+Z*(344+13*FMath::Sin(Clock*2.9)+Dissolve*99);
    const Vec Near=(Eye-Base).GetSafeNormal2D();
    const double Reach=.44+Grow*.56+.12*Dissolve;
    const Vec Wind=Vec(.82,-.57,0.);
    const double Pitch=FMath::Abs((Eye-Base).GetSafeNormal().Z);

    // Separate translucent layer. A feathered terrain-following penumbra and
    // back-to-front billows precede the emissive mesh and hostile indicators.
    if(Layer)
    {
        auto& Mesh=Cloud;
        Mesh.XYZ.Reset(); Mesh.Indices.Reset(); Mesh.Tex.Reset(); Mesh.Params.Reset();
        auto Vertex=[&](Vec P,FVector2D ST,Ink Data)
        {
            Mesh.XYZ.Add(P); Mesh.Tex.Add(ST); Mesh.Params.Add(Data);
        };
        auto Quad=[&](int A,int C,int D,int E){Mesh.Indices.Append({A,C,D,A,D,E});};
        const int Steps=Quiet?8:14;
        const double Shade=Alive*(Quiet?.27:.65)*(1.-.35*Flash);
        for(int Row=0;Row<=Steps;++Row) for(int Col=0;Col<=Steps;++Col)
        {
            const double U=2.*Col/Steps-1,V=2.*Row/Steps-1;
            Vertex(Ground(Mark+Vec(U,V,0)*Radius*1.39,3.2),FVector2D(U,V),Ink(Shade,0,0));
            if(Row && Col)
            {
                const int I=Mesh.XYZ.Num()-1;
                Quad(I-Steps-2,I-Steps-1,I,I-1);
            }
        }
        struct FBank { Vec Point; double Depth,Width,Height,Spin,Opacity,Glow,Seed; };
        TArray<FBank,TInlineAllocator<28>> Banks;
        const int N=Quiet?11:26;
        for(int J=0;J<N;++J)
        {
            const bool Outer=J<(Quiet?7:15);
            const double Seed=FMath::Frac(.17+J*.61803398875);
            const double A=J*2.39996+Roil*(Outer?.61:1.14);
            const Vec D=Dir(A);
            const double Facet=D|Near;
            const double R=(Outer?210.+48*FMath::Sin(3*A+J):75.+59*Seed)*Reach;
            const double Roll=FMath::Sin(J*1.53+Clock*1.9);
            const Vec P=Centre+D*R+Z*(Roll*30+(Outer?32:1)+FMath::Max(0.,Facet)*R*.38)+Wind*Dissolve*78;
            const double Depth=Vec::Dist(P,Eye);
            const double Width=(Outer?139.:151.)*(.68+.67*Seed)*Reach;
            const double Height=Width*(.51+Roll*.123);
            const double Reveal=1.-.91*Ease(.09,.87,Facet)*Ease(.51,.90,Pitch);
            const double Fade=Alive*Reveal*Ease(165.,345.,Depth)*(.91-.21*Dissolve);
            const double Scatter=.55+.43*FMath::Sin(J*6.8+Clock*5.);
            const double Glow=.08*Build+.048*FMath::Max(0.,Roll)+Flash*(.08+.88*Scatter);
            if(Fade>.012) Banks.Add({P,Depth,Width,Height,.18*Roll,Fade,Glow,.05+.94*Seed});
        }
        Banks.Sort([](const FBank& A,const FBank& D){return A.Depth>D.Depth;});
        for(const auto& Bank:Banks)
        {
            const int I=Mesh.XYZ.Num();
            const Vec X=(Right*FMath::Cos(Bank.Spin)+Up*FMath::Sin(Bank.Spin))*Bank.Width;
            const Vec Y=(Up*FMath::Cos(Bank.Spin)-Right*FMath::Sin(Bank.Spin))*Bank.Height;
            const Ink Attr(Bank.Opacity,Saturate(Bank.Glow),Bank.Seed);
            Vertex(Bank.Point-X-Y,{-1,-1},Attr); Vertex(Bank.Point+X-Y,{1,-1},Attr);
            Vertex(Bank.Point+X+Y,{1,1},Attr); Vertex(Bank.Point-X+Y,{-1,1},Attr);
            Quad(I,I+1,I+2,I+3);
        }
        Layer->CreateMeshSection_LinearColor(0,Mesh.XYZ,Mesh.Indices,{},Mesh.Tex,Mesh.Params,{},false,false);
    }
    if(Gathering)
    {
        if(!Quiet) for(int J=0;J<9;++J)
        {
            const double T=FMath::Frac(Clock*1.96+J*.231);
            const Vec D=Dir(J*2.4+T*3.9);
            const Vec P=Tip+D*(64*(1.-T))+Z*(35-50*T);
            Line(P,P+D*9+Z*6,3,Arc*(T*Grow*.62),.08);
        }
        Halo(Tip,17+33*Grow,Arc*(.42*Grow));
    }
    if(Zone)
    {
        FloorRing(Mark,Radius,Arc*((.21+.17*Flash)*Alive),Quiet?3.:4.3,8);
        if(Strong) FloorRing(Mark,125,Pearl*((.38+.38*Flash)*Alive),5.5,5,-Roil);
        if(!Quiet && Impact>0) FloorRing(Mark,Radius*(.22+.76*Ease(0.,.42,Phase)),Cobalt*(Impact*.51),8,7);
    }
    // Lit edges roll around the underside. The broken silhouette retains
    // the Cleric crown, with conducting spurs separated from the target arcs.
    const double Fringe=Alive*Strength*(.14+.32*Build+.80*Impact);
    for(int J=0;J<(Quiet?2:5);++J)
    {
        const double A=J*2.4+Roil;
        const Vec Along=Dir(A);
        const Vec Cross=Z^Along;
        const double Jump=FMath::Frac(J*.431+Clock*2.37);
        const double Surge=.18+.82*FMath::Sin(UE_PI*Jump);
        const int Cycle=FMath::FloorToInt(J*.431+Clock*2.37);
        const Vec Start=Centre+Along*(Reach*(68+J*17))-Cross*91+Z*9;
        const Vec Finish=Centre+Along*(Reach*(182+51*FMath::Sin(A*9)))+Cross*76-Z*(46+J*4);
        auto Rim=[&](double F)
        {
            const double Salt=Cycle*5.987+J*98.4;
            const double Height=21*FMath::Sin(Salt+F*12)+10*FMath::Sin(Salt-F*53+Clock*34);
            return FMath::Lerp(Start,Finish,F)+(Z*Height+Along*(16*FMath::Cos(41*F+Salt)))*FMath::Sin(F*UE_PI);
        };
        Vec Last=Rim(0.);
        for(int K=1;K<=14;++K)
        {
            const double U=K/14.;
            const Vec P=Rim(U);
            const double W=FMath::Sin(U*UE_PI)*Fringe*Surge;
            if(K==7 && !Quiet)
            {
                const Vec Joint=P+Z*12+Along*33;
                Line(P,Joint,2.8,Iris*(.66*W),.5);
                Line(Joint,Joint+Cross*25-Z*20,1.9,Arc*(.31*W),.09);
            }
            Line(Last,P,2.55,Arc*(.8*W));
            if(!Quiet) Line(Last,P,14,Iris*(.102*W));
            Last=P;
        }
    }
    if(!Quiet)
    {
        // Wind shears rain and loose spray toward the same side of the cell.
        for(int J=0;J<162;++J)
        {
            const double K=FMath::Frac(Clock*(1.6+.41*FMath::Frac(J*.279))+J*.616);
            const double R=Radius*FMath::Sqrt(FMath::Frac(.23+J*.75487766));
            const Vec A=Mark+Dir(J*2.398+Roil*.30)*(R*Reach)+Wind*((K-.54)*65);
            const Vec P=Ground(A,7.)+Z*((1.-K)*296);
            const double Glint=Alive*(.14+.19*Flash)*FMath::Sin(K*UE_PI);
            Line(P,P+(Z*35-Wind*7),1.94,Arc*Glint,.16);
        }
    }
    for(const auto& Event:B.Events)
    {
        if(Event.Id!=HighTempest || Event.Damage<=0 || Event.Victim<0) continue;
        const double T=B.Time-Event.Time;
        if(T<0 || T>.51) continue;
        const bool Inner=Event.Charged && Vec::Dist2D(Event.Aim,Event.To)<=125.;
        const double Wall=1.-Ease(.092,Quiet?.275:.378,T);
        const double Glow=1.-Ease(.074,.499,T);
        const double Heat=Strength*(Inner?1.27:1.);
        const Vec Foot=Event.To+Z*5;
        const int Seed=Event.Serial*113+Event.Pulse*233+Event.Victim*67;
        const Vec D=(Foot-Base).GetSafeNormal2D();
        const Vec OriginPoint=Base+Z*(355+22*FMath::Sin(double(Seed)))+D*134+Dir(Seed)*77;
        const Vec Hit=Foot+Z*((B.Preview || Hunt->Projection || !Windbell::Sites().IsValidIndex(Event.Victim))?
            90.:FMath::Clamp(double(Windbell::Sites()[Event.Victim].AimHeight())*1.19,62.,152.));
        // The discharge has coarse elbows and a finer travelling ripple.
        // Both ends are fixed. Sub-branches die in the air without impact cues.
        if(Wall>.001)
        {
            const int Seg=Quiet?15:32;
            const double Width=(Inner?7.6:6.1)*(.61+.39*Wall);
            Vec Last=Foot;
            Vec Prev=Right*Width;
            FRandomStream Noise(Seed);
            for(int J=1;J<=Seg;++J)
            {
                const double U=double(J)/Seg;
                const double V=Ease(.12,1.,U);
                const Vec Bend=Dir(U*11+Seed+T*3.9)*26+Dir(Seed*.67-U*26+T*8.)*12+
                    Dir(Noise.FRand()*6.28+T*17.)*10;
                const double Amp=FMath::Sin(UE_PI*U)*Ease(.03,.32,U);
                const Vec P=Foot+Z*((OriginPoint.Z-Foot.Z)*U)+(OriginPoint-Foot).GetSafeNormal2D()*(Vec::Dist2D(OriginPoint,Foot)*V)+Bend*Amp;
                const Vec Across=((P-Last)^(Eye-Last)).GetSafeNormal()*(Width*(.77+U*.41));
                if(J==1) Prev=Across;
                const double Gain=Wall*Heat;
                Strip(Last-Prev,Last+Prev,P+Across,P-Across,Pearl*(.92*Gain),false);
                if(!Quiet)
                {
                    Strip(Last-Prev*3.4,Last+Prev*3.4,P+Across*3.4,P-Across*3.4,Cobalt*(.19*Gain),false);
                    Strip(Last-Prev*8.,Last+Prev*8.,P+Across*8.,P-Across*8.,Iris*(.036*Gain),false);
                    if(J==15 || J==21 || J==26)
                    {
                        const double Fork=1.-Ease(.043,.14+J*.005,T);
                        Vec Q=P;
                        const Vec Step=Dir(J*.45+Seed)*14-Z*9;
                        for(int L=0;Fork>.005 && L<10;++L)
                        {
                            const Vec End=Q+Step+Dir(Seed+L*4.85+T*24)*12.;
                            Line(Q,End,4.2-.29*L,Arc*(Fork*(.82-.073*L)),.69);
                            Q=End;
                        }
                    }
                }
                Last=P; Prev=Across;
            }
            Halo(OriginPoint,97,Arc*(.57*Wall*Strength));
        }
        Halo(Hit,Inner?69:58,Pearl*(.54*Wall*Heat));
        Star(Hit,96,Cobalt*(Glow*Heat*.15));
        Star(Foot+Z*13,139,Iris*(.26*Heat*Glow),.39);
        for(int J=0;J<(Quiet?6:31);++J)
        {
            const double K=T/(.19+.28*FMath::Frac(J*.713+.12*Seed));
            if(K>=1.) continue;
            const Vec Out=Dir(J*2.4+Seed*.37);
            const Vec A=Ground(Foot+Out*(27+K*(57+45*FMath::Frac(J*.38))),6.)+Z*(4*K*(1-K)*(J%3?26:72));
            Line(A,A+(Out*19+Z*(21-45*K))*(1-K),3.7,(J%3?Arc:Pearl)*(.91*(1-K)),.14);
        }
        if(!Quiet && Lit<2 && Glow>0)
        {
            auto* Lamp=Lamps[Lit++].Get();
            if(Lamp) { Lamp->SetWorldLocation(Foot+Z*75); Lamp->SetIntensity(118000*Glow); }
        }
#if UE_BUILD_DEVELOPMENT
        if(T==0 && FParse::Param(FCommandLine::Get(),TEXT("WandTrace")))
            UE_LOG(LogTemp,Display,TEXT("TEMPEST_CONTACT t=%.6f serial=%d pulse=%d actor=%d inner=%d"),B.Time,Event.Serial,Event.Pulse,Event.Victim,int(Inner));
#endif
    }
}
