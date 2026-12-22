// Shared transient mesh. Sample the analytic Vale floor under each short edge.
static void PaintThreat(FFacets& M,const UWindbellHunt& Hunt,int Index,bool Quiet)
{
    using namespace Windbell;
    const auto& A=Hunt.Animals[Index];
    const auto& T=A.Move;
    if(!T.Live && T.Fade<=0) return;
    const auto& Site=Sites()[Index];
    const int K=Site.Kind;
    const V Up=V::UpVector, X=T.Axis,Y=T.Side();
    const C Ink=Dye(0x270e22),Core=Dye(0xffe9a8), Tint=Dye(Site.Species().Tint);
    const C Rim=K==9?Dye(0xff6214):K==6?Dye(0x1193fc):K==4?Dye(0xb557ff):Tint;
    const double U=T.Live?FMath::Clamp(1.-T.Left/T.Lead,0.,1.):1.;
    const double Age=T.Live?0.:FMath::Max(0.,.54-T.Fade);
    auto Ground=[](V P,double H=6.){ P.Z=Height(P.X,P.Y)+H;return P; };
    const auto* Model=Hunt.Models.IsValidIndex(Index)?Cast<USkeletalMeshComponent>(Hunt.Models[Index].Get()):nullptr;
    auto Socket=[&](const TCHAR* Name)
    {
        const FName N(Name);
        return Model && Model->GetBoneIndex(N)>=0?Model->GetSocketLocation(N):A.Feet+Up*Site.AimHeight();
    };
    const V Hand=Socket(Den::Bodies[K-1].Anchor);
    if(T.Broken)
    {
        const double F=T.Fade/.27;
        for(int J=0;J<7;++J)
        {
            const V P=FMath::Lerp(Hand,Ground(T.Mark)+X.RotateAngleAxis(J*51+F*105,Up)*65,F);
            M.Gem(P,V(3,3,5)*F,Rim,4);
        }
        return;
    }
    auto Edge=[&](V P,V Q,int J)
    {
        P=Ground(P);Q=Ground(Q);
        // Two upward faces per segment. There is no need to submit the
        // underside and four end faces of each raised ribbon.
        const V Side=Up^(Q-P).GetSafeNormal2D();
        const V Outer=Side*(T.Major?4.9:3.2);
        const V Inner=Side*(T.Major?3.0:1.7);
        M.Quad(P-Outer,Q-Outer,Q+Outer,P+Outer,Ink);
        P+=Up*1.55; Q=FMath::Lerp(P,Q+Up*1.55,.86);
        M.Quad(P-Inner,Q-Inner,Q+Inner,P+Inner,(J%4==0 && U>.45)?Core:Rim);
    };
    auto Line=[&](V P,V Q)
    {
        int N=FMath::Max(1,FMath::CeilToInt(V::Dist2D(P,Q)/44.));
        for(int J=0;J<N;++J) Edge(FMath::Lerp(P,Q,J/double(N)),FMath::Lerp(P,Q,(J+1.)/N),J);
    };
    const bool Feint=K==10 && T.Major && T.Left>.51f;
    if(Feint)
    {
        const V BellPoint=Socket(TEXT("Chime"));
        M.Gem(BellPoint,V(4,4,5),Core,4);
        for(int J=1;J<=4;++J)
            M.Gem(BellPoint-X*(5*J)+Up*(J*J),V(3.-J*.5),Rim,4);
    }
    if(T.Live && !Feint)
    {
        if(T.Shape==EFootprint::Arc || T.Shape==EFootprint::Disc)
        {
            const bool Disc=T.Shape==EFootprint::Disc;
            const double Angle=Disc?180:T.HalfAngle;
            const int Count=Disc?28:T.Major?16:8;
            auto RimAt=[&](double J)
            {
                return (Disc?T.Mark:T.Base)+X.RotateAngleAxis(Angle*(J*2/Count-1),Up)*(Disc?T.Width:T.Reach);
            };
            for(int J=0;J<Count;++J)
            {
                const V P=RimAt(J);
                Edge(P,RimAt(J+1),J);
                if(K==5 && Disc)
                {
                    if((J%(Count/2))<U*(Count/2-1))
                    {
                        auto Inner=[&](V V0){return Ground(FMath::Lerp(T.Mark,V0,.85),11);};
                        M.Beam(Inner(P),Inner(RimAt(J+1)),4.5,Rim);
                    }
                    if(J%4==0) M.Beam(Ground(P),Ground(P)+(P-T.Mark).GetSafeNormal2D()*5+Up*(19*U),2.6,Core);
                }
                if(K==4 && T.Major && J<U*Count)
                {
                    const V Root=Ground(P);
                    M.Beam(Root,Root+X*(7+J%5)+Up*(7+J%4*4),3.6,Rim);
                }
                if(K==10 && T.Major)
                {
                    const double F=1.-FMath::Abs(2.*J/Count-1.);
                    M.Beam(Ground(P),Ground(FMath::Lerp(P,T.Base,F*.11)),3.7,Core);
                }
                if(K==8 && J%3==0 && !Quiet)
                {
                    V Crack=Ground(P,8);
                    M.Beam(Crack,Crack-(Crack-T.Mark).GetSafeNormal2D()*(42*U)+Y*(J%4),3,Ink);
                }
            }
            if(K==1 || K==8)
                for(int J=0;J<6;++J)
                {
                    const V P=Ground(T.Mark+X.RotateAngleAxis(60*J+U*93,Up)*((1-U)*T.Width*.72));
                    M.Gem(P+Up*FMath::Sin(U*UE_DOUBLE_PI)*18,V(3,3,6),Rim,4);
                }
            if(!Disc) { Line(T.Base,RimAt(0)); Line(T.Base,RimAt(Count)); }
        }
        else
        {
            const double Back=T.Moving()?T.Front(T.Left):0.;
            for(int L=0;L<(T.Shape==EFootprint::Twin?2:1);++L)
            {
                if(T.Cover&(1<<L)) continue;
                const double Offset=L*T.Split;
                for(int S:{-1,1}) Line(T.At(Back,Offset+S*T.Width),T.At(T.Reach,Offset+S*T.Width));
                Line(T.At(T.Reach,Offset-T.Width),T.At(T.Reach,Offset+T.Width));
                if(T.Shape==EFootprint::Rush) Line(T.At(0,-T.Width),T.At(0,T.Width));
                for(int J=1;J<=3;++J)
                {
                    const V P=Ground(T.At(Back+(T.Reach-Back)*(.2*J+.14*U),Offset));
                    for(int S:{-1,1}) M.Beam(P,P-X*13+Y*(S*9),1.6,Rim);
                }
            }
        }
    }
    if(T.Live && K==5 && T.Spell)
    {
        for(int S:{-1,1})
        {
            const V Eye=Hand+X*17+Y*(S*7)+Up*5;
            M.Gem(Eye,V(3,4,6)*(.5+U),Rim,5);
            M.Gem(Eye+X*3,V(2.7),Core,4);
        }
    }
    if(T.Shape==EFootprint::Twin && T.Live)
    {
        for(int L=0;L<2;++L)
        {
            if(T.Cover&(1<<L)) continue;
            const double Offset=L*T.Split;
            const V StartPoint=Ground(T.At(T.Start,Offset),28);
            if(!T.Fired)
            {
                V Prev=Hand;
                for(int J=1;J<=9;++J)
                {
                    const double Q=J/9.;
                    const V P=FMath::Lerp(Hand,StartPoint,Q)+(X*17+Up*22)*FMath::Sin(3.14*Q);
                    M.Beam(Prev,P,2.8,Rim);
                    if((J+int(19*U))%4==0) M.Gem(P,V(4.),Dye(0x8feffe),4);
                    Prev=P;
                }
                continue;
            }
            for(int J=-5;J<=5;++J)
            {
                const double F=1-J*J*.031;
                const V P=Ground(T.At(T.Front(T.Left),Offset+J*7.35));
                const V Top=P+Up*(F*(32+8*FMath::Sin(33*U+J*.73)));
                M.Beam(P-X*18,Top,10,Rim);
                M.Beam(Top,Top+X*10-Up*3,6,Dye(0x89eaff));
                if(!Quiet && !(J%2)) M.Gem(Top-X*12+Up*6,V(3.7),Dye(0x78efff),4);
            }
        }
    }
    if(T.Spell && T.Shape==EFootprint::Line && T.Fired && !T.Cover && (T.Live || (!T.Hit && Age<.14)))
    {
        const double Front=T.Live?T.Front(T.Left):FMath::Min(T.Reach+Age*720.,Site.Range()+105.);
        auto Path=[&](double D)
        {
            const double Alpha=FMath::Clamp((D-T.Start)/FMath::Max(1.,T.Reach-T.Start),0.,1.);
            const V Tip=Ground(T.At(D),100.);
            return FMath::Lerp(A.Origin,Tip,FMath::SmoothStep(0.,.21,Alpha));
        };
        const V Tip=Path(Front);
        M.Beam(Tip-X*26,Tip,4.8,Rim); M.Gem(Tip,V(5.2),Core,5);
        for(int S:{-1,1}) M.Beam(Tip-X*17,Tip-X*30+Y*(S*8)+Up*4,2.2,Rim);
        if(!Quiet) for(int J=1;J<=6;++J) M.Gem(Path(FMath::Max(T.Start,Front-12*J)),V(3.6-J*.48),Rim,4);
    }
    if(T.Live && !T.Fired && T.Spell && K==3)
    {
        const double Gather=FMath::SmoothStep(0.,.6,U);
        for(int J=-1;J<=1;++J)
        {
            const V Seed=Hand+X*(26+15*J)+Up*(J*28*(1-Gather)+8)+Y*(34*FMath::Sin(J*2.1+U*6)*(1-Gather));
            M.Gem(Seed,V(7.5),Rim,5);
            M.Beam(Seed,Seed+X*9,2.7,Core);
        }
    }
    if(T.Major && K==7 && T.Live)
    {
        const double Side=T.Shoulder;
        const V P=Socket(TEXT("Chest"))+Y*(Side*29)+Up*9;
        for(int J=0;J<4;++J)
            if(U>J*.14) M.Gem(P+X*(J*8-11)-Up*(J*3),V(8,8,10),J==3?Core:Rim,4);
    }
    // Share each cross section with the next. The axes follow the local
    // direction of travel. Four vertices carry a hot top and a darker belly.
    auto Section=[&](V Centre,V Wide,V Tall,C Top,C Side,C Low,bool Join)
    {
        const int32 N=M.Points.Num();
        const V W=Wide.GetSafeNormal(),H=Tall.GetSafeNormal();
        M.Vertex(Centre+Wide,W,Side);
        M.Vertex(Centre+Tall,H,Top);
        M.Vertex(Centre-Wide,-W,Side);
        M.Vertex(Centre-Tall,-H,Low);
        if(Join) for(int J=0;J<4;++J)
        {
            const int32 A0=N+J,B0=N+((J+1)&3);
            M.Indices.Append({A0-4,B0,B0-4,A0-4,A0,B0});
        }
    };
    if(T.Major && K==9)
    {
        const V Jaw=Hand+X*31;
        const double Glow=T.Live?U:FMath::Max(0.,1.-Age*3);
        if(Glow>.01)
        {
            const V Root=Socket(TEXT("Neck"))-Up*14;
            for(int J=0;J<6;++J)
            {
                const V P=FMath::Lerp(Root,Jaw,J*.2)-Up*7;
                M.Gem(P,V(12.+9*Glow)*Glow,Rim,5);
                M.Gem(P+X*9-Up*9,V(8+4*Glow)*Glow,Core,5);
            }
        }
        if(T.Fired && (T.Live || Age<.25))
        {
            // Advect the flame down the locked fan. As the pressure dies the
            // rear of the flame leaves the jaw and follows the glowing front.
            const double Z=T.Live?FMath::Clamp(1.-T.Left/T.Flight,0.,1.):1.;
            const double Dying=FMath::Clamp(Age/.25,0.,1.);
            const double Time=T.Flight*Z+Age;
            const double Lift=FMath::SmoothStep(0.,1.,Dying);
            const int Count=Quiet?5:9,Steps=Quiet?7:12;
            const C Coal=Dye(0x6a160b),Red=Dye(0xd6350d),Brass=Dye(0xff9618),Heat=Dye(0xffd362);
            for(int J=0;J<Count && Z>.005 && Lift<.998;++J)
            {
                const double Span=2.*J/(Count-1)-1., EdgeAmount=FMath::Abs(Span);
                const V Ray=X.RotateAngleAxis((T.HalfAngle-1.5)*Span,Up);
                const V Normal=Up^Ray;
                const V End=Ground(T.Base+Ray*T.Reach,12.);
                const double Wave=6.7*Span+J*.69;
                const double Length=1.-EdgeAmount*(.025+.036*(1+FMath::Sin(Wave+Time*18)));
                for(int L=0;L<=Steps;++L)
                {
                    const double S=L/double(Steps);
                    const double Q=Z*Length*FMath::Lerp(Lift,1.,S);
                    const double Curl=FMath::Sin(14*Q-Time*22+Wave);
                    const double Crest=FMath::Sin(22*Q-Time*33+J*4.3);
                    const double Arch=FMath::Sin(Q*UE_DOUBLE_PI);
                    const V P=FMath::Lerp(Jaw,End,Q)+Normal*(9*Curl*Arch)+Up*(
                        Arch*(11+14*Curl+5*Crest)+Lift*(12+22*Q)+Q*Q*(9+7*Crest));
                    const double Taper=1.-FMath::SmoothStep(.76,1.,S);
                    const double R=.26+(1.-Lift)*Taper*(1.+.18*Crest);
                    const double W=.15+R*(5.+Q*(Quiet?39.:23.));
                    const double H=.15+R*(7.+Q*(19.+10.*Curl))*(1.-.34*EdgeAmount);
                    const double Warm=FMath::Clamp(1.-.68*EdgeAmount-.32*S+.13*Curl-Lift,0.,1.);
                    const C Hot=FMath::Lerp(Red,Heat,float(Warm));
                    const C Mid=FMath::Lerp(Red,Brass,float(Warm*Warm));
                    Section(P,Normal*W,Up*H,Hot,Mid,FMath::Lerp(Coal,Red,float(Warm)),L>0);
                    if(!Quiet && L>2 && L<Steps-1 && (L+J*3)%5==0)
                    {
                        const V Root=P+Up*(H*.54);
                        const V Tip=Root+(Up*(16+9*Curl)+Ray*(20+6*Crest))*R;
                        const V Bend=FMath::Lerp(Root,Tip,.55)+Normal*(Curl*6);
                        M.Face(Root-Normal*W*.35,Root+Normal*W*.35,Bend,Hot);
                        M.Face(Root+Normal*W*.35,Tip,Bend,Mid);
                    }
                }
            }
            if(!Quiet) for(int J=0;J<16;++J)
            {
                const double P=FMath::Frac(.618*J+Time*2.6);
                const V Ray=X.RotateAngleAxis(16*FMath::Sin(3.83*J),Up);
                const V Spot=FMath::Lerp(Jaw,Ground(T.Base+Ray*T.Reach,18),P*Z)
                    +Up*(FMath::Sin(P*UE_DOUBLE_PI)*(37+9*(J%5))+31*Lift);
                M.Beam(Spot,Spot+(Ray*11+Up*(2+J%4))*(1.-Lift),1.7*(1.-Lift),Heat);
            }
        }
    }
    if(!T.Live)
    {
        const double F=FMath::Clamp(Age/.54,0.,1.);
        const V P=Ground(T.StrikePoint);
        if(K==5 && T.Spell && Age<.40)
        {
            // A single upward impulse, then the crown folds radially and
            // drains. The droplet tips separate from the darker inner sheets.
            const double Splash=FMath::Clamp(Age/.40,0.,1.);
            const C Deep=Dye(0x07565c),Sea=Dye(0x12b3ab),Foam=Dye(0x9affdc);
            const int Count=Quiet?8:15;
            for(int J=0;J<Count;++J)
            {
                const V D=X.RotateAngleAxis(360.*J/Count,Up),Tangent=Up^D;
                const V Foot=Ground(T.Mark+D*(30+Splash*48));
                const double Phase=FMath::Clamp(Splash*(.96+.06*(J%4)),0.,1.);
                const double Head=(.08+4*Phase*(1.-Phase))*(60+17*(J%5))*(1.-Phase*.55);
                const double Stretch=11.+(J%3)*5.+18*Phase;
                if(Phase>=.99) continue;
                for(int L=0;L<=5;++L)
                {
                    const double U0=L*.2;
                    const V P0=Foot+D*(Stretch*U0*U0-10.*U0)+Up*(Head*U0)
                        +Tangent*(U0*U0*(J%2?8:-7));
                    const double R=(.06+(1.-Phase)*(1.-U0*.94));
                    const C Wash=FMath::Lerp(Sea,Foam,float(U0*U0));
                    Section(P0,Tangent*(19*R),-D*(7*R),Wash,FMath::Lerp(Deep,Sea,float(U0)),Sea,L>0);
                    if(!Quiet && L==5)
                        M.Gem(P0+D*8+Up*(Phase*(1.-Phase)*55),V(3,3,5)*(1.-Phase),Foam,4);
                }
            }
        }
        if(K==3 && T.Spell && !T.Hit && !Quiet)
        {
            // The two halves stay at the missed endpoint. Spin up grass in
            // their wake without producing a second contact flash.
            for(int S:{-1,1})
            {
                const V Husk=P+Y*(S*(4+8*F))+Up*(44*F*(1-F));
                M.Gem(Husk,V(8,4,4)*(1.-F),S==1?Dye(0xbf6314):Dye(0x8f4215),4);
                for(int J=1;J<=3;++J)
                {
                    const V Blade=P+Y*(S*J*8);
                    M.Face(Blade-X*2,Blade+X*2,Blade+Up*(18+J*4)+Y*(S*16*F),Dye(0x607622));
                }
            }
        }
        if(K==8 && T.Major && !Quiet && F<.82)
        {
            for(int J=0;J<9;++J)
            {
                const V Ray=X.RotateAngleAxis(J*40,Up);
                const double G=F/.82;
                const V Near=Ground(T.Mark+Ray*21),End=Ground(T.Mark+Ray*(74+(J%3)*7));
                const V Bend=FMath::Lerp(Near,End,.62)+(Up^Ray)*(J%2?8:-7);
                M.Beam(Near,Bend,4*(1-G),Ink);
                M.Beam(Bend,End,3*(1-G),Dye(0x8c401f));
                const V Shard=End+Ray*(12*G)+Up*(G*(1-G)*(80+32*(J%4)));
                M.Gem(Shard,V(5,5,9)*(1-G),J%2?Dye(0xbc5927):Dye(0x672e18),4);
            }
        }
        if(K==1 && !T.Hit && F<.91)
        {
            M.Gem(P,V(13,11,2),Ink,6);
            for(int J=-1;J<=1;++J) M.Gem(P+X*13+Y*(J*8),V(4.),Ink,4);
        }
        if(K==7) for(int S:{-1,1})
            M.Beam(P-X*74+Y*(S*15),P+Y*(S*15),2*(1-F),Dye(0x4c2a22));
        for(int J=0;J<(Quiet?3:9);++J)
        {
            const V Ray=X.RotateAngleAxis(J*137.,Up);
            const V Q=P+Ray*(5+F*(31+8*(J%5)))+Up*(F*(1-F)*(94+J*13));
            if((K==2 || K==1) && J%2)
            {
                const V Length=Ray*((10+J%4)*(1.-F)), Vein=(Up^Ray)*(5*(1.-F));
                const V End=Q+Length+Up*(6*(1-F));
                const V Mid=FMath::Lerp(Q,End,.56);
                M.Face(Q,Mid-Vein,End,Rim);
                M.Face(End,Mid+Vein+Up*1.5,Q,Dye(0x5b9828));
            }
            else M.Beam(Q,Q+Ray*(8*(1-F))+Up*3,2.6*(1-F),K==2?Dye(0xb27746):J%2?Rim:Ink);
        }
        if(T.Hit && Age<.13) M.Gem(P+Up*84,V(10,10,17)*(1-Age/.13),Core,5);
    }
}
