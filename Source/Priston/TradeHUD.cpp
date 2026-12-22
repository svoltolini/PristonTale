#include "AtlasCanvas.h"
#include "MarketPlay.h"
#include "TownFigure.h"
#include "SunwellCast.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"

const AMarketHUD::FTradeButton* AMarketHUD::TradeAt(FVector2D Cursor) const
{
    for(const auto& Button:TradeButtons)
        if(Button.Bounds.IsInside(Cursor)) return &Button;
    return nullptr;
}

TOptional<FVector2D> AMarketHUD::TradeButton(ETradeAction Action,ETradeItem Item) const
{
    for(const auto& Button:TradeButtons)
        if(Button.Action==Action && Button.Item==Item) return Button.Bounds.GetCenter()+CanvasOrigin;
    return {};
}

void AMarketHUD::LoadIcons()
{
    if(!TradeIcons.Num())
    {
        for(int J=0;J<int(ETradeItem::Count);++J)
        {
            const TCHAR* Name=TradeInfo(ETradeItem(J)).Icon;
            TradeIcons.Add(LoadObject<UTexture2D>(nullptr,*FString::Printf(TEXT("/Game/Trade/T_%s.T_%s"),Name,Name)));
        }
    }
}

#include "PlayerClasses.h"
#include "Engine/TextureRenderTarget2D.h"

void FAtlasCanvas::Inventory()
{
    const float D=FMath::Min(W-48,1020+280*(T-1)),Height=FMath::Min(Y-38,640+112*(T-1));
    const float X=(W-D)*.5f,V=(Y-Height)*.5f,L=X+24,R=X+D-24;
    const float Top=V+80+Row,Bottom=V+Height-Row-21;
    const float Left=(D-68)*.46f,Right=R-L-Left-22,Z=L+Left+22;
    Rect(0,0,W,Y,Shade);
    Panel(X,V,D,Height);
    Glyph(0,L+17,V+35,16,Gold);
    Text(TEXT("Traveller’s bag"),L+50,V+35,1.95f*T,Ivory,D*.51f);
    Text(Coins(Bag.Coins()),R-147,V+35,Body,Gold,D*.27,1);
    Button(TEXT("Back"),R-124,V+9,124,50,O::Back);
    const TCHAR* Tabs[]={TEXT("Supplies"),TEXT("Equipment"),TEXT("Materials"),TEXT("Traveller")};
    const float TabWidth=(D-48)/4;
    for(int J=0;J<4;++J) Button(Tabs[J],L+TabWidth*J,V+66,TabWidth-5,Row,O::Tab,J,U.Tab==J);
    Rect(L,Bottom-10,R-L,1,Trim);
    const bool City=!P.Hall() && !P.InVale();
    if(City)
    {
        const TCHAR* Shops[]={TEXT("Find Reto"),TEXT("Find Lukas"),TEXT("Find Silvan")};
        for(int J=0;J<3;++J)
        {
            const auto Bounds=Button(Shops[J],L+(R-L)*J/3,Bottom,(R-L)/3-4,Row,O::Legacy,0,false,true,4);
            H.TradeButtons.Add({A(int(A::FindReto)+J),I::Count,Bounds});
        }
    }
    else Text(P.Hall()?TEXT("Return outside to visit the shops."):TEXT("Return to Sunwell at East Bell for supplies."),L,Bottom+Row*.5,Body,Muted,R-L);
    const float Space=Bottom-Top-22;
    Rect(L+Left+10,Top,1,Space,Trim);
    if(U.Tab==3)
    {
        H.PaintPortrait(P.GetPawn());
        const int Look=P.PlayerLook();
        const float Dp=FMath::Min(182.f,Space*.42f);
        const float Cx=L+Left*.5, Cy=Top+Dp*.5;
        if(H.ClassPortrait || H.Likeness)
            H.Disc(H.ClassPortrait?static_cast<UTexture*>(H.ClassPortrait.Get()):static_cast<UTexture*>(H.Likeness.Get()),FVector2D(Cx,Cy)*S,Dp*.36*S,{.5,.5},.5);
        H.Stamp((Cx-Dp*.5)*S,Top*S,Dp*S,Dp*S,499,154,146,146);
        Text(FString::FromInt(Hunt.Level),Cx,Top+Dp*.862,1.32f,Gold,40,.5);
        Text(Look<0?TEXT("Traveller"):PristonClasses::Looks[Look].Order,Cx,Top+Dp+25,Body,Gold,Left,.5);
        Text(FString::Printf(TEXT("Level %d    ·    %d / %d XP"),Hunt.Level,Hunt.XP,Windbell::Goal(Hunt.Level)),Cx,Top+Dp+30+28*T,Body,Ivory,Left,.5);
        Copy(TEXT("Your bag, level and lesson last until you quit."),L,Top+Dp+38+40*T,Left,Space-Dp-38-40*T,Muted);
        const FString Stats[]={
            FString::Printf(TEXT("HP %d / %d     Mana %d / %d"),Bag.Health(),Bag.MaxHealth(),Bag.ManaNow(),Bag.ManaLimit()),
            FString::Printf(TEXT("Stamina %d / 100"),Bag.Stamina()),
            Bag.Equipped(I::Boots)?TEXT("Feet   ·   Trail boots   +10% speed"):TEXT("Feet   ·   Base speed"),
            FString::Printf(TEXT("Waist   ·   %d of each potion"),Bag.Limit()),
            Bag.ManaLimit()>1?FString::Printf(TEXT("Cloak   ·   +%d maximum mana"),Bag.ManaLimit()-1):FString(TEXT("Cloak   ·   No clasp worn")),
            Bag.Learned()?TEXT("Waylight   ·   Costs 1 mana"):TEXT("Learn Waylight from Anselm"),
            FString::Printf(TEXT("%d %s   ·   %s earned"),Hunt.Wins,Hunt.Wins==1?TEXT("win"):TEXT("wins"),*Coins(Hunt.GoldEarned))};
        for(int J=0;J<7;++J) Text(Stats[J],Z,Top+(J+.5)*Space/7,Body,J==6?Gold:Ivory,Right);
        return;
    }
    const bool Goods=U.Tab==2;
    TArray<int,TInlineAllocator<20>> Items;
    if(Goods)
    {
        Items.Add(0);
        for(int K=1;K<=Windbell::Rush;++K)
            if(Hunt.Bag[K] || K>=Windbell::Sweetleaf) Items.Add(K);
    }
    else if(U.Tab==1) Items={int(I::Boots),int(I::Belt),int(Bag.Quantity(I::SunClasp)?I::SunClasp:I::Clasp)};
    else Items={int(I::Life),int(I::Mana),int(I::Endurance),int(I::Bread)};
    if(!Goods && !Items.Contains(int(P.ChosenItem))) P.ChosenItem=I(Items[0]);
    if(Goods && !Items.Contains(U.Material)) U.Material=0;
    auto Name=[](int K)->FString
    {
        if(!K) return TradeInfo(I::Sunstone).Name;
        return K>=Windbell::Sweetleaf?(K==Windbell::Sweetleaf?TEXT("Sweetleaf"):TEXT("Silver rush")):Windbell::Roster[K-1].Loot;
    };
    const int Shown=Goods?FMath::Clamp(int((Space-Row-6)/(Row+5)),1,Items.Num()):Items.Num();
    const float Pitch=FMath::Min(100.f,(Space-(Shown<Items.Num()?Row+4:0))/Shown);
    Pager(L,Top+Space-Row,Left,Items.Num(),Shown);
    for(int J=0;J<Shown;++J)
    {
        const int K=Items[U.Scroll+J];
        const I Item=Goods?I::Sunstone:I(K);
        const bool Chosen=Goods?U.Material==K:P.Selection()==Item;
        const int Count=Goods && K?Hunt.Bag[K]:Bag.Quantity(Item);
        const float B=Top+J*Pitch,Mid=B+Pitch*.5f-3,Tile=Pitch-8;
        const auto Bounds=Button(TEXT(""),L,B,Left,Pitch-6,Goods?O::Material:O::Legacy,K,Chosen);
        if(!Goods) H.TradeButtons.Add({A::Select,Item,Bounds});
        if(Goods && K) Glyph(100+K,L+Tile*.5+6,Mid,Tile*.25,Mint);
        else Icon(Item,L+6,B,Tile);
        Text(Goods?Name(K):FString(TradeInfo(Item).Name),L+Tile+12,Mid,Body,Chosen?Gold:Ivory,Left-Tile-94);
        Text(Bag.Equipped(Item)?TEXT("Worn"):FString::Printf(TEXT("×%d"),Count),L+Left-12,Mid,Body,Mint,69,1);
    }
    const I Item=Goods?I::Sunstone:P.Selection();
    const int K=U.Material;
    const float Tile=Space*.28f;
    if(Goods && K) Glyph(100+K,Z+Tile*.5,Top+Tile*.5,Tile*.32,Mint);
    else Icon(Item,Z,Top,Tile);
    Text(Goods?Name(K):FString(TradeInfo(Item).Name),Z+Tile+6,Top+Tile*.3,1.7*T,Gold,Right-Tile-8);
    const int Quantity=Goods && K?Hunt.Bag[K]:Bag.Quantity(Item);
    Text(Item<=I::Endurance?FString::Printf(TEXT("Carried   %d / %d"),Quantity,Bag.Limit()):
         FString::Printf(TEXT("%d in bag"),Quantity),Z+Tile+6,Top+Tile*.75,Body,Muted,Right-Tile-8);
    FString Benefit=TradeInfo(Item).Effect,Source=Item<=I::Endurance?TEXT("Silvan   ·   Apothecary"):TEXT("Reto   ·   Outfitter");
    if(Goods)
    {
        Source=K?TEXT("Windbell Vale"):TEXT("Starting material");
        if(K) Benefit=K>=Windbell::Sweetleaf?TEXT("Gather by clicking the plant."):FString::Printf(TEXT("Collected from %s"),Windbell::Roster[K-1].Name);
        if(!K && !Quantity) Benefit=TEXT("Used in the Sunwell clasp.");
    }
    else if(Bag.Gear(Item))
    {
        const bool Worn=Bag.Equipped(Item);
        if(Item==I::Boots) Benefit=Worn?TEXT("Travel speed   110% → 100%"):TEXT("Travel speed   100% → 110%");
        else if(Item==I::Belt) Benefit=Worn?TEXT("Potion limit   6 → 2 each"):TEXT("Potion limit   2 → 6 each");
        else Benefit=FString::Printf(TEXT("Maximum mana   %d → %d"),Bag.ManaLimit(),Worn?1:Item==I::SunClasp?3:2);
        if(Item==I::SunClasp) Source=TEXT("Lukas   ·   Forged clasp");
    }
    const float ActionY=Top+Space-Row;
    Text(Benefit,Z,Top+Space*.39,Body,Ivory,Right);
    Text(Source,Z,Top+Space*.54,Body,Muted,Right);
    if(!Goods)
    {
        const TCHAR* Why=Bag.ApplyBlock(Item);
        const bool Gear=Bag.Gear(Item);
        Text(Why?FString(Why):P.LessonNotice(),Z,Top+Space*.70,Body,Why?Warn:Mint,Right);
        const auto Bounds=Button(Gear?(Bag.Equipped(Item)?TEXT("Remove"):TEXT("Equip")):TEXT("Use"),Z,ActionY,Right,Row,O::Legacy,0,!Why,!Why,Why?11:8);
        if(!Why) H.TradeButtons.Add({A::Apply,Item,Bounds});
    }
    else Text(FString::Printf(TEXT("Hunt income   ·   %s"),*Coins(Hunt.GoldEarned)),Z,ActionY+Row*.5,Body,Mint,Right);
}
void FAtlasCanvas::Conversation()
{
    using Job=SunwellCast::EService;
    const auto& Who=SunwellCast::At(P.Guide()->ResidentIndex);
    const Job Service=Who.Service;
    const bool Shop=Service!=Job::None;
    const bool Smith=Service==Job::Smith,Lesson=Service==Job::Lesson,Apothecary=Service==Job::Potions;
    const float Wide=FMath::Min(W-52,950+350*(T-1));
    const float Left=(W-Wide)*.5+20;
    const float CaptionSize=1.45f*Opt.Captions*.01f;
    const float LineH=20*CaptionSize;
    const auto Lines=Wrap(P.Line().ToString(),Wide-48,CaptionSize);
    const int RoomFor=FMath::Max(1,int((Y*.33f-Row-72)/LineH));
    const int Shown=FMath::Min(RoomFor,Lines.Num());
    U.Caption=FMath::Clamp(U.Caption,0,Lines.Num()-Shown);
    const float Top=Y-Row-96-Shown*LineH;
    Panel(Left-20,Top,Wide,Y-Top-20);
    Text(Who.Name.ToString(),Left,Top+26,1.72*T,Gold,Wide*.42);
    Text(Who.Trade.ToString(),W-Left,Top+26,Body,Muted,Wide*.5,1);
    for(int J=0;J<Shown;++J)
        Text(Lines[U.Caption+J],W*.5,Top+48+(J+.5)*LineH,CaptionSize,Ivory,Wide-48,.5);
    const float Bottom=Y-Row-32,BW=FMath::Min(Wide*.31f,192*T);
    if(Shown<Lines.Num())
    {
        Button(TEXT("‹"),Left,Bottom,62,Row,O::Caption,-1,false,U.Caption>0);
        Button(TEXT("›"),W-Left-62,Bottom,62,Row,O::Caption,1,false,U.Caption+Shown<Lines.Num());
    }
    H.ReplayBounds=Button(TEXT("Hear again"),W*.5-BW-6,Bottom,BW,Row);
    const auto Bye=Button(TEXT("Farewell"),W*.5+6,Bottom,BW,Row);
    H.CloseMin=Bye.Min; H.CloseMax=Bye.Max;
    if(!Shop) return;

    // Keep the middle of the portrait clear. All counters share a left rail,
    // with the spoken line spanning the foot of the picture.
    const float D=FMath::Min(W*.414f,487+180*(T-1)),L=40,M=L+D-36;
    const float Height=FMath::Min(Top-36,Lesson?320+120*T:Smith?370+85*T:510+80*T);
    const float V=Top-Height-12;
    Panel(L-18,V,D,Height);
    Text(Lesson?TEXT("Waylight"):Smith?TEXT("The forge"):Apothecary?TEXT("Potions"):TEXT("Outfitter"),L,V+32,1.76*T,Gold,D*.52);
    Text(Coins(Bag.Coins()),M,V+32,Body,Mint,D*.34,1);
    Rect(L,V+61,M-L,1,Trim);
    const float Base=V+Height-16;
    auto Command=[&](FString Label,A Action,I Item,float X,float Y0,float Width,float Size,bool Enabled,bool Primary)
    {
        const FBox2D B=Button(Label,X,Y0,Width,Size,O::Legacy,0,Primary&&Enabled,Enabled);
        if(Enabled) H.TradeButtons.Add({Action,Item,B});
    };
    if(Lesson)
    {
        const bool Give=!Bag.Learned() || Bag.CanRest();
        const FString Desc=!Bag.Learned()?TEXT("Free lesson with one charge. Spend 1 mana to light a walking trail for one minute."):
            Bag.CanRest()?TEXT("No mana, coins or draughts left. Anselm can restore one mana for free."):
            FString::Printf(TEXT("Mana %d / %d   ·   A trail costs 1 mana. Anselm helps free when mana, coins and draughts run out."),Bag.ManaNow(),Bag.ManaLimit());
        Copy(Desc,L,V+74,M-L,Height-Row-152,Ivory);
        Text(P.LessonNotice(),L,Base-Row-31-(P.PlayerLook()==3?Row+5:0),Body,Mint,M-L);
        if(P.PlayerLook()==3)
            H.LessonButtons.Add({E::Train,Button(TEXT("Train spells   ·   Free"),L,Base-2*Row-5,M-L,Row)});
        H.LessonButtons.Add({Give?E::Teach:E::Practise,Button(!Bag.Learned()?TEXT("Learn Waylight"):Give?TEXT("Restore mana"):TEXT("Practise"),L,Base-Row,M-L,Row,O::Legacy,0,true)});
        return;
    }
    if(Smith)
    {
        const bool Review=P.PreviewingForge();
        const auto* Block=Bag.ForgeBlock();
        const float Segment=(Height-Row-106)/5;
        Icon(I::SunClasp,L,V+68,Segment*1.8);
        const float Start=L+Segment*1.9;
        Text(TEXT("Sunwell clasp"),Start,V+68+Segment*.5,Body,Gold,M-Start);
        Text(TEXT("+2 max mana worn   ·   +1 upgrade"),Start,V+68+Segment*1.4,Body,Ivory,M-Start);
        Text(FString::Printf(TEXT("Cloak clasp ×%d    +    Sunstone ×%d"),Bag.Quantity(I::Clasp),Bag.Quantity(I::Sunstone)),L,V+68+Segment*2.5,Body,Ivory,M-L);
        Text(Block?FString(Block):FString::Printf(TEXT("Cost %s    ·    %s left"),*Coins(Bag.ForgeCost),*Coins(Bag.Coins()-Bag.ForgeCost)),L,V+68+Segment*3.5,Body,Block?Warn:Gold,M-L);
        Text(!P.LessonNotice().IsEmpty()?P.LessonNotice():Bag.Equipped(I::Clasp)?FString(TEXT("Stays equipped after forging")):FString(TEXT("Craft one clasp for your bag")),L,V+68+Segment*4.5,Body,Mint,M-L);
        if(Review) Command(TEXT("Cancel"),A::CancelForge,I::Count,L,Base-Row,(M-L)*.43,Row,true,false);
        const float StartX=Review?L+(M-L)*.45:L;
        Command(Review?TEXT("Confirm forge"):TEXT("Review upgrade"),Review?A::Forge:A::Preview,I::Count,StartX,Base-Row,M-StartX,Row,!Block,true);
        return;
    }
    const I Stock[]={I::Boots,I::Belt,I::Clasp,I::Bread};
    const int Count=Apothecary?3:UE_ARRAY_COUNT(Stock);
    const float Pitch=(Height-129)/Count;
    FString Detail=P.LessonNotice();
    for(int J=0;J<Count;++J)
    {
        const I Item=Apothecary?I(J):Stock[J];
        const auto& Info=TradeInfo(Item);
        const float B=V+68+J*Pitch,Tile=FMath::Min(68.f,Pitch*.7f),Start=L+Tile+5;
        const float BuyW=(M-L)*.265f,BuyX=M-BuyW;
        const TCHAR* Block=Bag.PurchaseBlock(Item);
        const bool Sell=!Apothecary && Bag.CanSell(Item);
        const int First=U.Hits.Num();
        Icon(Item,L,B+(Pitch-Tile)*.5,Tile);
        const FString Qty=Apothecary?FString::Printf(TEXT("%d/%d"),Bag.Quantity(Item),Bag.Limit()):Bag.Equipped(Item)?FString(TEXT("Worn")):FString::Printf(TEXT("×%d"),Bag.Quantity(Item));
        Text(FString::Printf(TEXT("%s   %s"),Info.Name,*Qty),Start,B+Pitch*.27,Body,Ivory,BuyX-Start-7);
        Text(Info.Effect,Start,B+Pitch*.68,Body,Muted,BuyX-Start-7);
        const float BH=Sell?Pitch*.435f:Pitch*.74f;
        Command(Block?FString(Block):TEXT("Buy ")+Coins(Info.Cost),A::Buy,Item,BuyX,B+Pitch*(Sell?.044f:.1f),BuyW,BH,!Block,true);
        if(Sell) Command(TEXT("Sell +1"),A::Sell,Item,BuyX,B+Pitch*.51,BuyW,BH,true,false);
        Rect(L,B+Pitch-2,M-L,1,Teal);
        const bool RowHot=Box(L,B,M-L,Pitch-2).IsInside(Mouse);
        if(Detail.IsEmpty() && (RowHot || (U.Keyboard && U.Focus>=First && U.Focus<U.Hits.Num())))
        {
            if(Sell && (U.Hits.Last().Box.IsInside(Mouse) || (U.Keyboard && U.Focus==First+1)))
                Detail=TEXT("After sale   ·   ")+Coins(Bag.Coins()+1);
            else if(Bag.Equipped(Item)) Detail=TEXT("Remove worn items before selling.");
            else if(!Block) Detail=TEXT("After purchase   ·   ")+Coins(Bag.Coins()-Info.Cost);
            else Detail=Block;
        }
    }
    if(Detail.IsEmpty()) Detail=Apothecary?TEXT("Each bottle has its own carry limit."):TEXT("Sell unworn goods here for 1 coin.");
    Text(Detail,L,Base-12,Body,Mint,M-L);
}
