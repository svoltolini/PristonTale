#include "PristonFoley.h"
#include "SunwellMusic.h"

namespace
{
constexpr int Hz=FSunwellMusic::Rate;
using C=EPristonCue;
struct FSign { float Root,Grain,Glide,Length,Upper; };
constexpr FSign Animals[]={
    {342,.47f,-170,.13f,1.42f}, {154,.19f,-39,.22f,2.68f}, {585,.59f,217,.12f,2.18f},
    {183,.79f,-91,.28f,1.21f}, {362,.36f,192,.36f,1.5f}, {484,.12f,77,.31f,2.03f},
    {130,.63f,-52,.23f,3.27f}, {106,.48f,-39,.42f,1.58f}, {79,.66f,-24,.72f,2.49f},
    {297,.44f,-116,.16f,1.34f}
};
}

void FPristonFoley::Play(FPristonEvent E)
{
    ++Consumed;
    if(E.Gain<=0) return;
    const int K=E.Kind;
    const float P=FMath::Clamp(E.Pan,-.88f,.88f);
    const float V=Variation.FRandRange(.94f,1.05f);
    EBus Bus=Action;
    uint8 Priority=2;
    float Offset=0;
    // Short wind/noise component, bouncing body resonance, inharmonic upper mode.
    auto Sound=[&](float Pitch,float Length,float Level,float Grain=0.f,float Sweep=0.f,
                   float Delay=0.f,float Attack=.003f,float Shade=.45f)
    {
        int I=Active;
        if(Active>=int(UE_ARRAY_COUNT(Modes)))
        {
            for(int J=0;J<Active;++J)
                if(Modes[J].Priority<Priority && (I==Active || Modes[J].Envelope<Modes[I].Envelope)) I=J;
            if(I==Active) { ++Dropped; return; }
            auto& Old=Modes[I];
            Tails[Old.Bus][0]+=Old.Resonance*Old.Left;
            Tails[Old.Bus][1]+=Old.Resonance*Old.Right;
            ++Stolen;
        }
        else Peak=FMath::Max(Peak,++Active);
        FMode& M=Modes[I];
        M={};
        M.Bus=Bus;
        M.Priority=Priority;
        M.Delay=int((Delay+Offset)*Hz);
        M.Length=int(Length*Hz);
        M.Attack=1.f/(Attack*Hz);
        M.Step=Pitch*UE_TWO_PI/Hz;
        M.Bend=Sweep*UE_TWO_PI/Hz;
        M.Damping=FMath::Exp(-4.2f/M.Length);
        M.Envelope=1;
        M.Skin=Grain;
        M.Bright=Shade;
        M.Filter=FMath::Clamp((Pitch*.0011f+.13f)*(.37f+Shade),.06f,.85f);
        M.Left=Level*E.Gain*V*FMath::Sqrt(1-P);
        M.Right=Level*E.Gain*V*FMath::Sqrt(1+P);
    };
    auto Rub=[&](float T,float Volume,float Colour,float Delay=0.f)
    {
        Sound(100,T,Volume,1,0,Delay,.009f,Colour);
    };
    auto Ring=[&](float Key,float Level,float Delay,float T)
    {
        Sound(Key,T,Level,.035f,0,Delay);
        Sound(Key*2.07f,T*.49f,Level*.39f,0,0,Delay);
        Sound(Key*3.36f,T*.32f,Level*.17f,0,0,Delay);
    };
    auto Tap=[&](float Key,float Level,float Delay=0.f)
    {
        Sound(Key*V,.13f,Level,.23f,-Key*.19f,Delay);
        Sound(Key*2.71f*V,.072f,Level*.44f,.46f,0,Delay);
    };
    const auto& A=Animals[FMath::Clamp(K-1,0,9)];
    switch(E.Cue)
    {
    case C::Step: case C::Neighbour:
    {
        const bool Self=E.Cue==C::Step;
        Bus=Self?Feet:World;
        if(Self) E.Gain*=2.36f;
        Priority=Self?2:0;
        const int Look=Self?FMath::Clamp(K,0,5):0;
        constexpr float Weights[]={.89f,1.03f,.76f,.91f,1.2f,1.06f};
        constexpr float Cloth[]={.68f,.28f,.61f,.35f,.21f,.54f};
        constexpr float Keys[]={172,112,134,109,207,154,86};
        constexpr float Scuff[]={.54f,.68f,.38f,.34f,.27f,.41f,.75f};
        const int Surface=int(E.Floor);
        const float Mass=Weights[Look]*(E.Boots?1.09f:1.f);
        const float Key=Keys[Surface]*V*(E.Side?1.035f:.966f)/Mass;
        const bool Snow=E.Floor==EFooting::Snow;
        // Heel first, then a separate, irregular toe load. Let loose surfaces settle.
        const float Shift=Variation.FRandRange(.034f,.072f)/Mass;
        const float Loose=Variation.FRandRange(.73f,1.16f);
        const float Heel=Snow?.012f:.032f;
        Sound(Key,.109f*Loose,Heel*Mass,.39f,-Key*.29f,0,.0025f,.21f);
        Sound(Key*.59f,.174f,Heel*.69f*Mass,.17f,-Key*.17f,.008f,.009f,.12f);
        Sound(Key*1.12f,.097f,Heel*.43f,.53f,-Key*.26f,Shift,.004f,.19f);
        if(E.Floor==EFooting::Trail || Snow || E.Floor==EFooting::Bank)
            for(int J=0;J<(Snow?5:3);++J)
            {
                const float Grain=Variation.FRandRange(384.f,1316.f);
                Sound(Grain,.024f*Loose,.006f,.66f,-Grain*.32f,Shift*Variation.FRandRange(.26f,1.86f),.001f,.53f);
            }
        Rub((Snow?.29f:.14f)*Loose,Snow?.029f:.013f,Scuff[Surface],.011f);
        if(E.Floor==EFooting::Wood) Sound(321*V,.28f,.015f,.11f,-12,.008f);
        if(E.Floor==EFooting::Grass || Snow) Rub(.18f,.016f,.71f,.045f);
        if(E.Floor==EFooting::Stone || E.Floor==EFooting::Hall) Tap(Key*2.35f,E.Boots?.014f:.009f,.021f);
        if(E.Wet>.06f && !Snow)
        {
            Rub(.17f*Loose,.015f*E.Wet,.64f,.009f);
            Sound(530*V,.085f,.012f*E.Wet,.31f,380,.028f);
        }
        Rub(.23f*Loose,.008f,Cloth[Look],Shift+.022f);
        if(E.Boots) Tap(561,.0045f,.062f);
        break;
    }
    case C::Paw:
        Bus=World; Priority=0;
        Sound(A.Root*.64f*V,.09f+A.Length*.18f,.024f,A.Grain,-33);
        Rub(A.Length*.53f,.018f,A.Grain,.024f);
        if(K==7 || K==2) Tap(K==7?492:198,.011f,.042f);
        if(K==9) Rub(.41f,.031f,.17f);
        break;
    case C::Drive:
        Priority=3;
        Rub(K==7?.22f:K==4?.3f:.16f,K==8?.065f:.031f,K==7?.66f:.32f);
        if(K==10) Tap(528,.022f,.04f);
        if(K==8) Sound(88,.14f,.04f,.73f,-31.f,.06f);
        break;
    case C::GroundMiss:
        // Dry ricochet, damp splash, sliding shield or a spent exhale.
        Priority=2;
        Rub(K==9?.46f:K==7?.25f:.12f,.036f,K==5 || K==6?.28f:.78f);
        if(K==3 || K==4) Tap(621,.018f,.048f);
        if(K==7 || K==8) Rub(.19f,.022f,.61f,.063f);
        if(K==10) Ring(981,.014f,.19f,.37f);
        break;
    case C::Notice: case C::Warning: case C::Launch: case C::Incoming: case C::Fall: case C::Scatter:
    {
        const bool Fall=E.Cue==C::Fall, Warn=E.Cue==C::Warning || E.Cue==C::Notice;
        const bool Release=E.Cue==C::Launch, Incoming=E.Cue==C::Incoming;
        Priority=Warn||Incoming?4:3;
        Alert=Hz*3/4;
        const float Body=A.Root*V*(Fall?.74f:Release?1.36f:Warn?1.12f:1.f);
        const float Time=A.Length*(Fall?1.65f:Warn?1.22f:.95f);
        const float Level=Warn?.040f:Incoming?.051f:.032f;
        Sound(Body,Time,Level*.89f,.18f+A.Grain*.49f,Fall?-Body*.38f:A.Glide*.69f,.0f,Warn?.021f:.003f);
        if(!Incoming && K!=10 && E.Cue!=C::Scatter)
        {
            // A resonant throat and a short intake precede the rougher release.
            const float Throat=Body*Variation.FRandRange(.47f,.57f);
            Sound(Throat,Time*1.32f,Level*.78f,.15f+ A.Grain*.33f,-Throat*.24f,.016f,.023f,.19f);
            Sound(Body*A.Upper,Time*.84f,Level*.47f,.4f,A.Glide*.29f,.031f,.027f,.35f);
        }
        Rub(Time*1.25f,Level*.83f,A.Grain,Release?.024f:0);
        if(Incoming)
        {
            Tap(142,.037f);
            constexpr float Partial[]={736,453,1290,534,964,1514,711,331,202,986};
            Sound(Partial[FMath::Clamp(K-1,0,9)],.055f,.034f,.27f,K==10?0:-87);
        }
        if(Fall && K!=1) Tap(K>=7 && K<=9?81:121,.049f,K==10?.47f:.54f);
        if(Release) Sound(Body*1.55f,.39f,.021f,.28f,-Body,.048f,.045f);
        switch(K)
        {
        case 1:
            Sound(Body*1.42f,.126f,.018f,.41f,-210,.067f);
            if(Fall) { Tap(104,.063f,.53f); Tap(77,.078f,.79f); }
            break;
        case 2: Tap(Body*2.68f,.024f,.052f); break;
        case 3: Rub(.127f,.042f,.89f); Sound(935,.145f,.021f,.14f,-264,.055f); break;
        case 4: for(int J=0;J<3;++J) Rub(.11f,.026f,.57f,J*.055f); break;
        case 5: Sound(Body*1.5f,.32f,.025f,.16f,Warn?166:-199,.046f,.054f); break;
        case 6: for(int J=0;J<3;++J) Sound(Body*(1+J*.5f),.21f,.019f,0,115,J*.051f); break;
        case 7: Rub(.22f,.033f,.82f); Tap(Body*3.27f,.026f,.067f); break;
        case 8: Sound(Body*1.58f,.27f,.043f,.23f,-47,.097f); Tap(155,.021f,.177f); break;
        case 9: Sound(Body*2.49f,.62f,.039f,.18f,Warn?86:-89,.058f,.064f); Rub(.71f,.052f,.23f); break;
        case 10:
            if(Incoming) { Ring(986,.036f,.015f,.64f); Ring(981,.015f,.19f,.42f); }
            else Tap(441,.012f,.039f);
            break;
        }
        break;
    }
    case C::Begin: case C::Release: case C::Impact:
    {
        const int Row=FMath::Clamp(K,0,5);
        constexpr float Notes[]={367,175,494,330,98,132};
        constexpr float Lift[]={733,282,780,523,121,195};
        constexpr float Body[]={218,156,252,197,103,127};
        constexpr float Ringing[]={1174,934,478,659,231,392};
        constexpr float Length[]={.31f,.18f,.089f,.38f,.29f,.112f};
        constexpr float Grit[]={.08f,.28f,.52f,.06f,.46f,.61f};
        const float T=Length[Row],G=Grit[Row];
        Alert=Hz/2;
        // Glass accent for the Court Mage.
        if(Row==0)
        {
            Sound(E.Cue==C::Begin?614:1286,.218f,.021f,.18f,-93,.009f,.024f);
            Rub(.25f,.016f,.72f);
        }
        if(E.Cue==C::Begin)
        {
            Sound(Notes[Row],.185f,.034f,G,Row==0?106:Row==3?29:-32,0,.043f);
            Rub(.17f,.026f,Row==0?.64f:.33f);
        }
        else if(E.Cue==C::Release)
        {
            Sound(Lift[Row],T,.038f,G,Row==0?176:Row==2?-310:-61);
            Rub(Row==2?.09f:.165f,.036f,.22f+G);
            if(Row==3 || !Row) Sound(Lift[Row]*1.5f,T,.014f,.04f,42,.039f);
            if(Row==5) Rub(.124f,.024f,.77f,.064f);
        }
        else
        {
            Priority=4;
            Tap(Body[Row],Row==4?.082f:.063f);
            Sound(Ringing[Row],T,.028f,G,-17,.005f);
            Rub(.125f,.027f,.47f);
            if(Row==3 || !Row) Sound(Ringing[Row]*1.5f,T,.012f,0,0,.015f);
        }
        break;
    }
    case C::Cancel: case C::Miss: Rub(.22f,.037f,.41f); Sound(276,.18f,.016f,.65f,-116); break;
    case C::Pack: Rub(.56f,.065f,.23f); Tap(137,.046f); break;
    case C::Retreat: Rub(.41f,.045f,.49f); Sound(220,.38f,.028f,.27f,-83); break;
    case C::Intake: Rub(.35f,.038f,.58f); break;
    case C::RayStop:
        // Let a cancelled ionisation hiss settle in 9 ms. Never queue a hit.
        for(int I=0;I<Active;++I) if(Modes[I].Air==1)
            Modes[I].Length=FMath::Min(Modes[I].Length,Modes[I].Age+Hz/110);
        break;
    case C::StormBreak:
        for(int I=0;I<Active;++I) if(Modes[I].Air==5)
            Modes[I].Length=FMath::Min(Modes[I].Length,Modes[I].Age+Hz/70);
        break;
    case C::StormClap: case C::StormGather:
    case C::RayGather: case C::RayContact:
    {
        // One bounded stereo event per discharge. The victim count adds width
        // and pressure, never an extra crack. Cutoffs are per-sample low passes.
        const bool Lift=E.Cue==C::RayGather;
        Priority=Lift?2:3;
        const float Weight=FMath::Clamp((K-1)*.2f,0.f,1.f);
        auto Air=[&](uint8 Shape,float At,float Time,float Level,float Side,float Start,float Finish,float Bottom)
        {
            if(Active>=int(UE_ARRAY_COUNT(Modes))) return;
            Sound(100,Time,Level,1,0,At,.002f,Start);
            FMode& Layer=Modes[Active-1];
            Layer.Air=Shape;
            Layer.Skin=Variation.FRandRange(.81f,1.21f);
            Layer.BrightEnd=Finish;
            Layer.Filter=Bottom;
            Layer.Left*=FMath::Sqrt(1.f-Side);
            Layer.Right*=FMath::Sqrt(1.f+Side);
        };
        if(E.Cue==C::StormGather)
        {
            Air(5,0,.61f,.25f, .53f,.046f,.29f,.021f);
            Air(5,0,.61f,.25f,-.53f,.046f,.26f,.019f);
            Air(5,0,.61f,.52f,0,.017f,.043f,.008f);
        }
        else if(E.Cue==C::StormClap)
        {
            // One pressure front per confirmed pulse. The broad band carries
            // on small speakers, while the slow band rolls under the next arc.
            const int Pulse=(K>>4)&3;
            const float W=FMath::Min(1.f,(K&15)*.19f);
            const float Finish=Pulse==3?1.f:0.f;
            const float Weighting=.95f+.12f*W+.09f*Finish+.05f*float(K>=64);
            const float Bank=(Pulse%2?-.69f:.69f);
            const float Space=Variation.FRandRange(.81f,1.20f);
            Air(2,0,.187f,.23f,0,.86f,.13f,.071f);
            Air(2,.013f,.215f,.25f,-Bank,.42f,.12f,.037f);
            Air(2,.044f*Space,.23f,.21f,Bank,.33f,.11f,.026f);
            Air(4,.036f,.29f,.14f,-Bank,.78f,.42f,.19f);
            Air(3,.005f,.47f,1.37f*Weighting,0,.074f,.021f,.014f);
            Air(6,.018f,.83f,2.23f*Weighting,0,.028f,.016f,.007f);
            Air(6,.091f*Space,1.08f,1.49f,-Bank,.022f,.013f,.0055f);
            Air(6,.153f*Space,1.16f+.19f*Finish,1.38f,Bank,.032f,.009f,.006f);
            Air(6,.245f*Space,.82f,.55f,Bank,.057f,.024f,.017f);
            Air(6,.386f*Space,.86f+.16f*Finish,.91f,-Bank,.033f,.011f,.007f);
        }
        else if(Lift)
        {
            Air(1,0,.49f,.046f,-.18f,.13f,.86f,.085f);
            Air(1,0,.441f,.061f, .29f,.042f,.36f,.018f);
        }
        else
        {
            // Direct air tear, lower compression, split reflection and residual
            // fizz. The distant roll recedes before a second trained release.
            const float Side=(.35f+.35f*Weight)*(Variation.FRand()>.5f?1.f:-1.f);
            const float Distance=Variation.FRandRange(.77f,1.22f);
            Air(2,0,.154f,.21f,0,.91f,.25f,.059f);
            Air(2,.011f*Distance,.198f,.21f,-Side,.39f,.12f,.023f);
            Air(2,.033f*Distance,.177f,.18f,Side,.52f,.09f,.038f);
            Air(3,.009f,.469f,1.27f+.21f*Weight,0,.059f,.019f,.012f);
            Air(3,.076f*Distance,.585f,.98f,-Side,.062f,.022f,.009f);
            Air(3,.147f*Distance,.586f,1.03f,Side,.051f,.018f,.007f);
            Air(3,.213f*Distance,.40f,.39f,-Side,.091f,.032f,.023f);
            Air(4,.023f*Distance,.349f,.137f,-Side,.91f,.45f,.255f);
            Air(4,.069f*Distance,.285f,.103f,Side,.77f,.43f,.112f);
        }
        break;
    }
    case C::Thunder:
        Priority=4;
        Tap(97,.115f); Rub(.31f,.092f,.68f);
        Sound(147,.30f,.078f,.15f,-104);
        for(int J=0;J<FMath::Min(6,K);++J) Rub(.051f,.021f,.87f,.021f*J);
        break;
    case C::Ice: Rub(.23f,.063f,.87f); Tap(2160,.05f); Tap(3187,.022f,.04f); break;
    case C::Lance: Rub(.19f,.058f,.52f); Sound(620,.18f,.043f,.53f,-470); break;
    case C::Toll: Tap(123,.09f); Sound(242,.44f,.055f,.14f,-46); Rub(.28f,.051f,.68f); break;
    case C::Clamp: Rub(.07f,.07f,.82f); Tap(418,.065f,.018f); break;
    case C::Brand: Rub(.13f,.033f,.59f); Tap(915,.037f); break;
    case C::Orbit: Rub(.32f,.054f,.35f); Sound(286,.23f,.029f,.58f,98); break;
    case C::FinalRay: Rub(.36f,.081f,.73f); Tap(139,.095f); Sound(419,.33f,.033f,.39f,-142); break;
    case C::Beam: Rub(.26f,.038f,.77f); Sound(751,.2f,.022f,.53f,-236); break;
    case C::Mend: Rub(.31f,.034f,.32f); Tap(902,.022f); break;
    case C::Stars:
        Priority=4; Alert=Hz;
        Rub(.62f,.037f,.32f);
        for(float Spark:{1271.f,1818.f,968.f,2191.f,1529.f})
        {
            Sound(Spark,.39f,.019f,.32f,-.68f*Spark,0,.014f);
            Offset+=Variation.FRandRange(.036f,.086f);
        }
        break;
    case C::Land:
        Priority=4; Alert=Hz;
        Sound(168,.29f,.109f,.25f,-103); Sound(294,.51f,.048f); Sound(880,.55f,.021f,0,-8,.04f); Rub(.26f,.085f,.51f);
        break;
    case C::Loot:
        if(LootHold>0) { ++Grouped; break; }
        LootHold=Hz/5;
        Offset=K==1?.88f:.17f;
        Sound(1175,.27f,.031f); Sound(1568,.34f,.024f,0,-3,.105f); break;
    case C::Gather: Rub(.29f,.046f,K==11?.62f:.35f); Tap(K==11?584:853,.023f,.092f); break;
    case C::Level: case C::Learn: case C::Restore: case C::Waylight: case C::Arrival: case C::Defeat:
    {
        const bool Up=E.Cue==C::Level, Lost=E.Cue==C::Defeat;
        const float Root=Up?293.66f:Lost?146.83f:E.Cue==C::Restore?392:E.Cue==C::Arrival?440:329.63f;
        Offset=Up?(K==1?1.19f:.46f):0;
        Sound(Root,.84f,.047f,.04f,Lost?-43:0);
        if(Lost) Offset+=.61f;
        Sound(Root*1.5f,.67f,.031f,.04f,E.Cue==C::Waylight?198:0,.108f);
        if(Up || Lost || E.Cue==C::Learn) Ring(Root*2,.033f,.31f,1.15f);
        break;
    }
    case C::Recovered:
        Rub(.47f,.023f,.29f); Sound(262,.31f,.016f,.37f,57,.045f,.052f); break;
    case C::Tired: case C::Low: Rub(.53f,.041f,.18f); Sound(E.Cue==C::Low?127:172,.31f,.026f,.35f,-32); break;
    case C::Equip: case C::Remove: Rub(.17f,.038f,.33f); Tap(360+K*43,.032f,E.Cue==C::Equip?.07f:0); break;
    case C::Drink:
        Tap(640+K*105,.024f);
        for(int J=0;J<3;++J) Sound(262+K*97+J*54,.124f,.025f,.18f,115,.085f+J*.074f);
        break;
    case C::Bread: Rub(.18f,.046f,.78f); Rub(.12f,.038f,.67f,.089f); break;
    case C::Buy: case C::Sell: Tap(858,.027f); Tap(E.Cue==C::Buy?1145:642,.024f,.067f); break;
    case C::Review: Rub(.17f,.034f,.43f); Tap(348,.019f,.055f); break;
    case C::Forge: Tap(194,.067f); Ring(587,.045f,.026f,.88f); Sound(881,.74f,.02f,.03f,0,.158f); break;
    case C::Blocked: Tap(174+K*22,.028f); Sound(247,.12f,.022f,.21f,-64,.066f); break;
    case C::Route: Tap(465,.021f); break;
    case C::Stop: Rub(.12f,.022f,.34f); break;
    case C::Door: Tap(283,.038f); Rub(.39f,.048f,.22f); Tap(K>0?141:108,.042f,.178f); if(FMath::Abs(K)==3) Ring(784,.014f,.066f,.36f); break;
    case C::Seal: Sound(293.66f,.88f,.039f,.015f,K?58:-87); Sound(440,.51f,.027f,.04f,0,.079f); break;
    case C::Travel: Rub(.43f,.064f,.24f); Tap(148,.04f); Tap(238,.023f,.098f); if(K) Ring(392,.033f,.148f,1.1f); break;
    case C::East: Ring(392,.038f,0,1.42f); Sound(196,1.35f,.026f); break;
    case C::GateStart: case C::GateStop: case C::Wheel: case C::Mooring:
        Bus=World;
        if(E.Cue==C::GateStop) { Tap(92,.093f); Rub(.32f,.048f,.22f); }
        else if(E.Cue==C::GateStart) { Tap(139,.058f); Sound(206,.68f,.034f,.53f,K?82:-67); }
        else if(E.Cue==C::Wheel) { Tap(141,.043f); Sound(219,.49f,.018f,.48f,56,.04f); Rub(.54f,.047f,.35f); }
        else { Sound(247*V,.66f,.018f,.53f,-54,0,.058f); Tap(152,.019f,.31f); }
        break;
    case C::Work: case C::Basket: case C::Crockery: case C::Fabric: case C::Room:
        Bus=World; Priority=0;
        if(E.Cue==C::Basket) { Rub(.43f,.041f,.37f); Tap(K?148:212,.028f,.108f); }
        else if(E.Cue==C::Crockery) { Ring(692*V,.012f,0,.33f); Tap(348,.012f,.078f); }
        else if(E.Cue==C::Room)
        {
            if(K==1) { Tap(374,.012f); Sound(109,.62f,.013f,.24f,-32,.042f); Tap(611,.009f,.13f); }
            else { Rub(.14f,.013f,.76f); Rub(.32f,.017f,.53f,.079f); Tap(183,.007f,.364f); }
        }
        else if(E.Cue==C::Fabric) Rub(.48f,.021f,.47f);
        else switch(K)
        {
        case 1: case 11: Tap(K==1?213:163,.018f); Rub(.18f,.021f,.51f); break;
        case 2: case 6: Ring(K==2?711:1298,.017f,0,.32f); break;
        case 3: case 8: Tap(K==3?531:375,.022f); Sound(K==3?880:1234,.245f,.009f); break;
        case 4: case 10: Rub(.31f,.026f,.27f); Sound(192,.163f,.012f,.61f,62); break;
        default: Rub(K==5?.27f:.18f,.024f,K==5?.77f:K==9?.61f:.36f); break;
        }
        break;
    default:
        Bus=Menu;
        switch(E.Cue)
        {
        case C::Title: Sound(146.83f,1.3f,.056f,.035f); Sound(440,.78f,.033f,0,0,.22f); break;
        case C::Focus: case C::Zoom: Tap(E.Cue==C::Focus?624:428,.012f); break;
        case C::Map: case C::Bag: Rub(.27f,.036f,E.Cue==C::Map?.64f:.32f); Tap(322,.016f,.047f); break;
        case C::Reject: Tap(238,.023f); Tap(184,.018f,.055f); break;
        case C::Pause: case C::Resume: Sound(E.Cue==C::Pause?294:392,.26f,.03f,.14f); break;
        case C::Back: case C::Close: Tap(E.Cue==C::Back?339:283,.023f); Rub(.106f,.018f,.33f); break;
        case C::Confirm: Sound(784,.158f,.023f,.13f); Tap(523,.015f); break;
        default: Tap(E.Cue==C::Tab?494:587,.023f); break;
        }
    }
}

void FPristonFoley::Sample(float (&Layers)[Buses][2])
{
    if(LootHold>0) --LootHold;
    if(Alert>0) --Alert;
    for(int I=Active-1;I>=0;--I)
    {
        FMode& M=Modes[I];
        if(M.Delay>0) { --M.Delay; continue; }
        const float N=Variation.FRandRange(-1,1);
        if(M.Air)
        {
            const float U=float(M.Age)/M.Length;
            const float Cut=FMath::Lerp(M.Bright,M.BrightEnd,U);
            M.Body+=Cut*(N-M.Body);
            M.Low+=Cut*(M.Body-M.Low);
            M.Texture+=M.Filter*(M.Low-M.Texture);
            float Shape=1.f;
            const float Sec=float(M.Age)/Hz;
            const float Out=FMath::Min(1.f,float(M.Length-M.Age)/192.f);
            if(M.Air==1)
            {
                Shape=FMath::SmoothStep(.01f,.66f,U)*(1.f-FMath::SmoothStep(.78f,1.f,U));
                Shape*=.66f+.27f*FMath::Sin((59.f+143.f*U)*Sec*M.Skin);
                Shape+=.33f*Shape*FMath::Sin(Sec*659.f*M.Skin);
            }
            else if(M.Air==5)
            {
                Shape=FMath::SmoothStep(0.f,.74f,U)*(1.f-.76f*FMath::SmoothStep(.8f,1.f,U));
                Shape*=.78f+.14f*FMath::Sin(Sec*37.f*M.Skin);
            }
            else if(M.Air==6)
            {
                const float Roll=Sec*M.Skin;
                Shape=FMath::Min(Sec/.041f,1.f)*(1.f-U)*(1.f-.31f*U);
                Shape*=.75f+.19f*FMath::Sin(21.f*Roll)+.12f*FMath::Sin(51.f*Roll);
            }
            else if(M.Air==2)
                Shape=FMath::Min(Sec/.0019f,1.f)*M.Envelope;
            else if(M.Air==3)
            {
                const float K=1.f-U;
                Shape=FMath::Min(Sec/.019f,1.f)*K*(.85f-.38f*U)*(.81f+.19f*FMath::Sin(Sec*57.f*M.Skin+M.Left*8.f));
            }
            else
            {
                const float T=Sec*M.Skin;
                const float Texture=FMath::Sin(T*453.f)+FMath::Sin(T*153.f)+FMath::Sin(T*814.f);
                Shape=(1.f-U)*(1.f-U)*(.09f+FMath::Max(0.f,Texture-.36f)*.82f);
            }
            M.Resonance=(M.Low-M.Texture)*Shape*Out;
            Layers[M.Bus][0]+=M.Resonance*M.Left;
            Layers[M.Bus][1]+=M.Resonance*M.Right;
            M.Envelope*=M.Damping;
            if(++M.Age>=M.Length) M=Modes[--Active];
            continue;
        }
        M.Body+=M.Bright*(N-M.Body);
        M.Low+=M.Filter*(M.Body-M.Low);
        M.Texture+=.071f*(M.Low-M.Texture);
        M.Phase+=M.Step+M.Bend*(1-M.Envelope);
        if(M.Phase>UE_TWO_PI) M.Phase-=UE_TWO_PI;
        const float S=FMath::Sin(M.Phase);
        const float Pulse=M.Envelope*FMath::Min(1.f,M.Age*M.Attack)*FMath::Min(1.f,(M.Length-M.Age)*.002f);
        M.Resonance=Pulse*((1-M.Skin)*(S+.19f*FMath::Sin(2.017f*M.Phase))+M.Skin*(.57f*M.Body+1.21f*M.Low+.38f*M.Texture+.043f*N));
        Layers[M.Bus][0]+=M.Resonance*M.Left;
        Layers[M.Bus][1]+=M.Resonance*M.Right;
        M.Envelope*=M.Damping;
        if(++M.Age>=M.Length) M=Modes[--Active];
    }
    if(Stolen) for(int J=0;J<Buses;++J) for(int E=0;E<2;++E)
    {
        Layers[J][E]+=Tails[J][E];
        Tails[J][E]*=.987f;
    }
}
