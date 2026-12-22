#pragma once
#include "MarketPlay.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Windbell.h"

struct FAtlasCanvas
{
    using C=FLinearColor;
    using O=EAtlasOp;
    using Page=EAtlasPage;
    using I=ETradeItem;
    using A=ETradeAction;
    using E=EWaylightAction;
    AMarketHUD& H;
    AMarketController& P;
    FAtlasState& U;
    const FAtlasOptions& Opt;
    const UWaylightSession& Bag;
    const UWindbellHunt& Hunt;
    FVector2D Mouse;
    float S,W,Y,T,Body,Row;
    const C Ink{.005,.015,.022}, Deep{.009,.032,.041}, Muted{.57,.72,.73},
        Teal{.012,.063,.075}, Lit{.009,.097,.103}, Trim{.32,.204,.09}, Gold{1,.687,.265},
        Ivory{1,.96,.827}, Mint{.32,1,.80}, Warn{1,.48,.31}, Shade{.001,.004,.008,.53};
    FAtlasCanvas(AMarketHUD& HUD,AMarketController& PC,FVector2D Cursor,float Scale);
    FBox2D Box(float X,float V,float Width,float Height) const
    {
        return FBox2D(FVector2D(X,V)*S,FVector2D(X+Width,V+Height)*S);
    }
    void Rect(float X,float V,float Width,float Height,C Colour) const
    {
        if(Width>0 && Height>0) H.DrawRect(Colour,X*S,V*S,Width*S,Height*S);
    }
    void Line(float X,float V,float R,float B,C Colour,float Weight=1.5f) const
    {
        H.DrawStroke(X*S,V*S,R*S,B*S,Colour,S*Weight);
    }
    void Glyph(int Shape,float X,float V,float Radius,C Colour) const;
    void Panel(float X,float V,float Width,float Height) const;
    float Measure(const FString& Words,float Size) const;
    void Text(const FString& Words,float X,float V,float Size,C Colour,float Max,float Align=0) const;
    TArray<FString> Wrap(const FString& Words,float Max,float Size) const;
    void Copy(const FString& Words,float X,float V,float Max,float Height,C Colour) const;
    bool Register(FBox2D Bounds,O Action=O::Legacy,int Value=0,bool Enabled=true);
    FBox2D Button(const FString& Label,float X,float V,float Width,float Height,O Action=O::Legacy,
                  int Value=0,bool Selected=false,bool Enabled=true,int Symbol=-1);
    void Icon(I Item,float X,float V,float D) const;
    void Border(FBox2D Box,C Colour,float Width=2) const;
    void Pager(float X,float V,float Width,int Count,int Shown);
    void Inventory();
    void Conversation();
    void Book();
    void Menus();
    void Area();
    void Street();
    void Ribbon();
    void Spells();
    void BellBar();
    void Picker();
    void HuntLabels();
    static FString Coins(int N) { return FString::FromInt(N)+(N==1?TEXT(" coin"):TEXT(" coins")); }
};
