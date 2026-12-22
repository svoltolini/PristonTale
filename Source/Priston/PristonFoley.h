#pragma once
#include "AudioEvents.h"

// Damped modes, curved pitch envelopes and band-limited friction.
// Each channel retains its own early reflections up to the final fader.
struct FPristonFoley
{
    enum EBus { World, Action, Feet, Menu, Buses };
    struct FMode
    {
        int Delay=0,Age=0,Length=0;
        float Phase=0,Step=0,Bend=0,Bright=0,Body=0,Skin=0,Resonance=0;
        float Left=0,Right=0,Attack=0,Damping=0,Envelope=0;
        float Low=0,Texture=0,Filter=.25f;
        EBus Bus=Action;
        uint8 Priority=0;
        // Non-tonal air, electric snap and rolling pressure envelopes.
        uint8 Air=0;
        float BrightEnd=0.f;
    };
    FMode Modes[128]{};
    float Tails[Buses][2]{};
    int Active=0,Peak=0,Stolen=0,Dropped=0,Grouped=0,Consumed=0;
    int LootHold=0,Alert=0;
    FRandomStream Variation{4871};
    void Play(FPristonEvent E);
    void Sample(float (&Layers)[Buses][2]);
};
