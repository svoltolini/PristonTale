#pragma once

#include "CoreMinimal.h"
#include "GuildRules.h"
#include "PlayerClasses.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Waylight.generated.h"

enum class ETradeItem : uint8
{
    Life, Mana, Endurance, Boots, Belt, Clasp, SunClasp, Bread, Sunstone, Count
};
enum class ETradeAction : uint8
{
    None, Bag, Select, Apply, Buy, Sell, Preview, Forge, CancelForge, FindReto, FindLukas, FindSilvan
};
struct FTradeInfo
{
    const TCHAR *Name, *Icon, *Effect;
    int Cost;
};
const FTradeInfo& TradeInfo(ETradeItem Item);

// One single-player inventory across level changes. Equipment stays in
// the bag, with at most one copy per slot. The clasp can be reforged once.
UCLASS()
class PRISTON_API UWaylightSession : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    bool Entered=false;
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    int32 PlayerLook=PristonClasses::Cleric;
    bool Learned() const { return bLearned; }
    bool Charged() const { return Mana>0; }
    int Coins() const { return Copper; }
    void CollectGold(int Amount) { if(Amount>0 && Amount<=MAX_int32-Copper) Copper+=Amount; }
    int Bottles() const { return Quantity(ETradeItem::Mana); }
    int ManaNow() const { return Mana; }
    int ManaLimit() const;
    int Health() const;
    int MaxHealth() const;
    bool SpendStep() { if(Reserve<25) return false; Reserve-=25; return true; }
    void RestoreSpark() { Reserve=FMath::Min(100.f,Reserve+8); }
    int Stamina() const { return FMath::CeilToInt(Reserve); }
    int Limit() const { return Equipped(ETradeItem::Belt)?GuildRules::Belt:GuildRules::Pouch; }
    bool CanRest() const { return bLearned && !Mana && !Copper && !Bottles(); }
    void Teach()
    {
        if(!bLearned || CanRest()) Mana=1;
        bLearned=true;
    }
    bool Buy() { return Purchase(ETradeItem::Mana); }
    bool Drink() { return Apply(ETradeItem::Mana); }
    bool SpendMana()
    {
        if(!Mana) return false;
        --Mana;
        return true;
    }
    int Quantity(ETradeItem Item) const { return Item<ETradeItem::Count?Stock[int(Item)]:0; }
    bool Equipped(ETradeItem Item) const { return Item<ETradeItem::Count && Worn[int(Item)]; }
    static bool Gear(ETradeItem Item) { return Item>=ETradeItem::Boots && Item<=ETradeItem::SunClasp; }
    const TCHAR* PurchaseBlock(ETradeItem Item) const;
    const TCHAR* ApplyBlock(ETradeItem Item) const;
    const TCHAR* ForgeBlock() const;
    bool Purchase(ETradeItem Item);
    bool CanSell(ETradeItem Item) const;
    bool Sell(ETradeItem Item);
    bool Apply(ETradeItem Item);
    bool Forge();
    float UpdatePace(float Dt,bool Sprint,bool Moving);
    static constexpr int ForgeCost=GuildRules::Forge;
private:
    bool bLearned=false, bWinded=false;
    int Copper=GuildRules::Standalone, Mana=0;
    float Reserve=GuildRules::Reserve;
    int Stock[int(ETradeItem::Count)]{1,0,1,0,0,0,0,0,1};
    bool Worn[int(ETradeItem::Count)]{};
};

enum class EWaylightAction : uint8
{
    None, Teach, Practise, Drink, Choose, Fountain, Gate, FindTeacher, FindMerchant, Train
};
