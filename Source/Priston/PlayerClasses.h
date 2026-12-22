#pragma once

#include "CoreMinimal.h"

namespace PristonClasses
{
struct FLook
{
    const TCHAR* Asset;
    const TCHAR* Title;
    const TCHAR* Order;
    uint32 Colour;
};

// Keep the six shortcut slots stable. Mage.glb is imported as CourtMage.
inline constexpr FLook Looks[]={
    {TEXT("CourtMage"),   TEXT("Mage"),      TEXT("Court astronomer"), 0x51c7ae},
    {TEXT("Knight"),      TEXT("Knight"),    TEXT("Guard of the West Gate"), 0x8ab3e0},
    {TEXT("Archer"),      TEXT("Archer"),    TEXT("Keeper of the pinewood"), 0xa4c584},
    {TEXT("Cleric"),      TEXT("Cleric"),    TEXT("Votary of the Sun Bell"), 0xd4a0c6},
    {TEXT("Orc"),         TEXT("Orc"),       TEXT("Warden of the high pass"), 0xe5bc73},
    {TEXT("Berserker"),   TEXT("Berserker"), TEXT("Exile of the red hills"), 0xe38a6b}
};
inline constexpr int Count=UE_ARRAY_COUNT(Looks);
inline constexpr int Mage=0, Cleric=3;
}
