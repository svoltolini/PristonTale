#include "GuildClient.h"
#if !UE_BUILD_SHIPPING
#include "AtlasCanvas.h"
#include "Mage.h"
#include "TownFigure.h"
#include "PlayerClasses.h"
#include "Kismet/GameplayStatics.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Serialization/JsonSerializer.h"
#include "UnrealClient.h"
#include "Misc/FileHelper.h"
#include "Components/MeshComponent.h"

namespace
{
int GuildIndex(int Site) { return Site<71?Site:71+5*(Site-71); }
FString GuildDestination(int Site)
{
    const int I=GuildIndex(Site);
    if(!Windbell::Sites().IsValidIndex(I)) return TEXT("Unavailable");
    auto& S=Windbell::Sites()[I];
    const TCHAR* Place=S.Pack>=0?TEXT("Clearing"):S.Field>=0?Windbell::Laps()[S.Field].Name:TEXT("Vale");
    return FString::Printf(TEXT("%02d   %s   /   %s"),Site+1,Place,S.Name());
}
}

TSharedPtr<FGuildClient> FGuildClient::Open()
{
    FString File;
    if(!FParse::Value(FCommandLine::Get(),TEXT("GuildProfile="),File)) return {};
    auto Client=MakeShared<FGuildClient>();
    FString Data;
    if(!FFileHelper::LoadFileToString(Data,*File) ||
       !Data.TrimStartAndEnd().Split(TEXT(" "),&Client->Profile,&Client->Token))
    {
        Client->Message=TEXT("Profile unavailable. Check the local launcher.");
        return Client;
    }
    int Port=18391;
    FParse::Value(FCommandLine::Get(),TEXT("GuildPort="),Port);
    Client->Endpoint=FString::Printf(TEXT("http://127.0.0.1:%d/play"),FMath::Clamp(Port,1024,65535));
    return Client;
}

void FGuildClient::Send()
{
    if(Pending.IsEmpty())
    {
        if(Queued.IsEmpty()) Pending=TEXT("{\"op\":\"view\"}");
        else Pending=MoveTemp(Queued);
    }
    auto Request=FHttpModule::Get().CreateRequest();
    Request->SetURL(Endpoint);
    Request->SetVerb(TEXT("POST"));
    Request->SetHeader(TEXT("Content-Type"),TEXT("application/json"));
    Request->SetHeader(TEXT("Authorization"),TEXT("Bearer ")+Token);
    Request->SetContentAsString(Pending);
    Request->SetTimeout(3.f);
    Request->OnProcessRequestComplete().BindSP(AsShared(),
        &FGuildClient::Receive);
    Waiting=true;
    if(!Request->ProcessRequest()) { Waiting=false; Disconnected=true; Poll=1; }
}

void FGuildClient::Receive(FHttpRequestPtr Request,FHttpResponsePtr Response,bool Success)
{
    Waiting=false;
    Disconnected=true;
    Poll=1;
    if(!Success || !Response || Response->GetResponseCode()!=200) return;
    TSharedPtr<FJsonObject> Data;
    if(!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Response->GetContentAsString()),Data) || !Data) return;
    State=Data;
    Disconnected=false;
    Poll=.20;
    Pending.Empty();
    const FString Result=State->GetStringField(TEXT("result"));
    if(!Result.IsEmpty())
    {
        Message=Result;
        UE_LOG(LogTemp,Display,TEXT("Guild %s reply %s seq=%.0f"),*Profile,*Message,State->GetNumberField(TEXT("seq")));
    }
}

void FGuildClient::Key(FKey K)
{
    if(K==EKeys::Right || K==EKeys::Left) { Site=(Site+(K==EKeys::Right?1:74))%75; return; }
    if(K==EKeys::Up || K==EKeys::Down) { Good=(Good+(K==EKeys::Down?1:20))%21; return; }
    if(K==EKeys::Equals || K==EKeys::Hyphen) { Price=FMath::Clamp(Price+(K==EKeys::Equals?1:-1),2,999); return; }
    if(K==EKeys::G) { Site=67; return; }
    if(K==EKeys::F) { Site=71; return; }
    if(K==EKeys::R) { Site=0; return; }
    if(!State || !Queued.IsEmpty() || Disconnected) return;
    FString Op;
    int Arg=Good;
    if(K==EKeys::T || K==EKeys::E) { Op=K==EKeys::T?TEXT("go"):TEXT("sprint"); Arg=Site; }
    if(K==EKeys::H) { Op=TEXT("go"); Arg=-1; }
    if(K==EKeys::A) Op=TEXT("act");
    if(K==EKeys::Q) Op=TEXT("star");
    if(K==EKeys::Y) Op=TEXT("aid");
    if(K==EKeys::P) Op=TEXT("party");
    if(K==EKeys::C) Op=TEXT("look");
    if(K==EKeys::B) Op=TEXT("buy");
    if(K==EKeys::S) Op=TEXT("sell");
    if(K==EKeys::U) Op=TEXT("use");
    if(K==EKeys::K) Op=TEXT("craft");
    if(K==EKeys::J) Op=TEXT("forge");
    if(K==EKeys::W) Op=TEXT("lesson");
    if(K==EKeys::D) Op=TEXT("waylight");
    if(K==EKeys::O) Op=TEXT("errand");
    if(K==EKeys::L) Op=TEXT("list");
    if(K==EKeys::X || K==EKeys::M)
    {
        Op=K==EKeys::X?TEXT("cancel"):TEXT("take");
        Arg=int(State->GetNumberField(K==EKeys::X?TEXT("own"):TEXT("ask")));
    }
    if(Op.IsEmpty()) return;
    if((Op==TEXT("act") || Op==TEXT("star")) && State->GetNumberField(TEXT("site"))>=0)
    {
        int I=GuildIndex(int(State->GetNumberField(TEXT("site"))));
        if(!Windbell::Sites().IsValidIndex(I) || !Windbell::InRoster(Windbell::Sites()[I].Kind))
        { Message=TEXT("Model unavailable"); return; }
    }
    Queued=FString::Printf(TEXT("{\"op\":\"%s\",\"arg\":%d,\"price\":%d,\"seq\":%.0f,\"key\":\"%s\"}"),
        *Op,Arg,Price,State->GetNumberField(TEXT("seq"))+1,*FGuid::NewGuid().ToString(EGuidFormats::Digits));
    Poll=0;
}

void FGuildClient::Tick(AMarketController& Owner,float Delta)
{
    if(Loading || Endpoint.IsEmpty()) return;
    if(!Waiting && ((Poll-=Delta)<=0 || !Queued.IsEmpty())) Send();
    auto* Player=Cast<ATraveler>(Owner.GetPawn());
    if(!State || !Player) return;
    int At=int(State->GetNumberField(TEXT("site")));
    if(Owner.InVale()!=(At!=-1))
    {
        Loading=true;
        UGameplayStatics::OpenLevel(&Owner,At==-1?FName(TEXT("/Game/Maps/MarketSquare")):FName(TEXT("/Game/Maps/WindbellVale")));
        return;
    }
    // Older local test sessions stored the Court Mage as an alternate at slot 6.
    const int SavedStyle=int(State->GetNumberField(TEXT("look")));
    const int Style=SavedStyle==6 ? PristonClasses::Mage : SavedStyle;
    auto* Body=Cast<UMageMesh>(Player->GetMesh());
    if(Style!=Look && Body)
    {
        Look=Style;
        if(Body->CurrentLook()!=Look) Body->SelectLook(Look);
    }
    if(Owner.InVale())
    {
        auto& Hunt=*Owner.GetGameInstance()->GetSubsystem<UWindbellHunt>();
        const int Index=GuildIndex(At);
        if(Placed!=At)
        {
            FVector Point=Windbell::Bell;
            if(Windbell::Sites().IsValidIndex(Index))
            {
                const auto& Den=Windbell::Sites()[Index];
                Point=Den.P-FVector(150,0,0);
                if(Den.Pack>=0) Point=Windbell::Clearings[Den.Pack].Centre();
            }
            Player->SetActorLocation(Point+FVector(0,0,105),false,nullptr,ETeleportType::TeleportPhysics);
            Player->SetActorRotation(FRotator::ZeroRotator);
            Placed=At;
        }
        const int Mask=int(State->GetNumberField(TEXT("alive")));
        for(int I=0;I<Hunt.Cooldown.Num();++I)
        {
            const int Offset=I-Index;
            Hunt.Cooldown[I]=(Offset>=0 && Offset<5 && (Mask&(1<<Offset)))?0.f:MAX_flt;
        }
        for(auto& Pack:Hunt.Packs)
        {
            Pack.Size=Windbell::PackLimit;
            Pack.Alive=Pack.First==Index && Mask?1:0;
        }
        Hunt.UpdateModels(Delta,Player->GetActorLocation(),Owner.GetWorld()->GetTimeSeconds());
        if(Body && State->GetBoolField(TEXT("fighting")) && (InputAt-=Delta)<=0)
        {
            Body->BeginBasic();
            InputAt=GuildRules::Basic/1000.f;
        }
    }
    // Scripted inputs for disposable packaged runs use the same key handler.
    static FString Keys;
    static bool Started=false,Shot=false;
    static double Due=0;
    if(!Started)
    {
        Started=true;
        FParse::Value(FCommandLine::Get(),TEXT("GuildWalk="),Keys);
    }
    if(!Keys.IsEmpty() && !Waiting && Queued.IsEmpty() && Pending.IsEmpty() &&
       State->GetNumberField(TEXT("eta"))==0 && !State->GetBoolField(TEXT("fighting")) &&
       FPlatformTime::Seconds()>Due)
    {
        const FString Letter=Keys.Left(1);
        if(Letter==TEXT("Z"))
        {
            UE_LOG(LogTemp,Display,TEXT("GuildWalk END %s %s"),*Profile,*State->GetStringField(TEXT("stats")));
            FPlatformMisc::RequestExit(false);
        }
        else if(Letter==TEXT("I"))
        {
            FScreenshotRequest::RequestScreenshot(TEXT("Guild.png"),false,false);
            Shot=true;
        }
        else Key(FKey(FName(*Letter)));
        Keys.RightChopInline(1);
        Due=FPlatformTime::Seconds()+(Shot?1.:.4);
        Shot=false;
    }
}

void FGuildClient::Draw(FAtlasCanvas& V)
{
    static int Width=0;
    if(Width!=V.U.Size.X)
    {
        Width=V.U.Size.X;
        UE_LOG(LogTemp,Display,TEXT("Guild viewport %dx%d"),Width,V.U.Size.Y);
    }
    const float X=V.W-398;
    V.Panel(22,20,570,117);
    V.Text(TEXT("W I N D B E L L     /     LOCAL PARTY     ·     ")+Profile,42,35,1.25,V.Gold,531);
    V.Text(Disconnected?TEXT("Reconnecting to local server"):State?State->GetStringField(TEXT("stats")):TEXT("Joining the guild…"),42,68,1.46,V.Ivory,531);
    V.Text(State?State->GetStringField(TEXT("vitals")):Message,42,102,1.19,V.Mint,531);
    if(!State) return;
    V.Panel(X,20,376,560);
    auto Label=[&](FString Line,float Y,FLinearColor Colour,float Scale=1.17f)
    { V.Text(Line,X+20,Y,Scale,Colour,336); };
    Label(TEXT("TRAVELLER     /     Up & Down"),39,V.Gold);
    Label(State->GetArrayField(TEXT("bag"))[Good]->AsString(),74,V.Ivory,1.6);
    if(Good<9) V.Icon(ETradeItem(Good),X+26,111,32);
    Label(State->GetStringField(TEXT("gear")),151,V.Mint);
    Label(TEXT("B   Buy       S   Sell       U   Equip / use"),187,V.Ivory);
    Label(TEXT("J   Forge clasp       K   Brew from loot"),216,V.Ivory);
    Label(TEXT("W   Anselm       D   Waylight       O   Errand"),245,V.Ivory);
    V.Line(X+20,283,X+356,283,V.Trim);
    Label(TEXT("SUNWELL EXCHANGE"),302,V.Gold);
    Label(State->GetStringField(TEXT("market")),336,V.Mint);
    Label(FString::Printf(TEXT("L   List for %d      – / +   Price"),Price),373,V.Ivory);
    Label(TEXT("M   Buy first offer     X   Cancel mine"),402,V.Ivory);
    V.Line(X+20,440,X+356,440,V.Trim);
    Label(TEXT("P   Party / solo          C   Outfit"),460,V.Ivory);
    Label(TEXT("Y   Aid ally with a life potion"),489,V.Ivory);
    Label(State->GetStringField(TEXT("peers")),530,V.Muted);
    const float Y=V.Y-158;
    V.Panel(22,Y,V.W-44,138);
    V.Text(State->GetStringField(TEXT("scene")),43,Y+15,1.5,V.Gold,V.W-90);
    V.Text(TEXT("Left / Right    ")+GuildDestination(Site)+TEXT("      T   Travel     E   Sprint     H   Sunwell     R   Pear Rows     G   Herb     F   Pack"),
           43,Y+48,1.21,V.Ivory,V.W-90);
    V.Text(TEXT("A   Hunt / gather     Q   Starfall      ·      ")+Message,43,Y+86,1.32,V.Mint,V.W-90);
}
#endif
