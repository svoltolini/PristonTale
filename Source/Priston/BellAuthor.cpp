// Editor-only authoring for the wand's fork ribbon. Invoked by Scripts/cleric_light.py.
#if WITH_EDITOR
#include "CoreMinimal.h"
#include "NiagaraSystemFactoryNew.h"
#include "NiagaraEditorUtilities.h"
#include "NiagaraSystem.h"
#include "NiagaraEmitter.h"
#include "NiagaraScript.h"
#include "NiagaraRibbonRendererProperties.h"
#include "Materials/Material.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "UObject/SavePackage.h"
#include "Misc/PackageName.h"

namespace
{
void BuildSunThread()
{
    const FString Folder=TEXT("/Game/Characters/Players/SunBell/");
    auto* Material=LoadObject<UMaterial>(nullptr,*(Folder+TEXT("M_SunThread.M_SunThread")));
    auto* Template=LoadObject<UNiagaraEmitter>(nullptr,TEXT("/Niagara/DefaultAssets/Templates/Emitters/StaticBeam.StaticBeam"));
    const FString Path=Folder+TEXT("NS_SunThread");
    if(!Template || !Material || FPackageName::DoesPackageExist(Path))
    {
        UE_LOG(LogTemp,Error,TEXT("SunThread needs a new destination, material and beam source"));
        return;
    }
    auto* Package=CreatePackage(*Path);
    auto* FX=NewObject<UNiagaraSystem>(Package,TEXT("NS_SunThread"),RF_Public|RF_Standalone|RF_Transactional);
    UNiagaraSystemFactoryNew::InitializeSystem(FX,true);
    FNiagaraEditorUtilities::AddEmitterToSystem(*FX,*Template,Template->GetExposedVersion().VersionGuid,true);
    if(FX->GetEmitterHandles().Num()!=1) return;
    auto* Data=FX->GetEmitterHandles()[0].GetInstance().GetEmitterData();
    Data->RemoveParent();
    Data->bLocalSpace=true;
    const FNiagaraVariable Ink(FNiagaraTypeDefinition::GetUMaterialDef(),TEXT("User.Filament"));
    FX->GetExposedParameters().AddParameter(Ink);
    int Ribbons=0;
    for(auto* Renderer:Data->GetRenderers())
        if(auto* Ribbon=Cast<UNiagaraRibbonRendererProperties>(Renderer))
        {
            Ribbon->Material=Material;
            Ribbon->MaterialUserParamBinding.Parameter=Ink;
            Ribbon->TessellationMode=ENiagaraRibbonTessellationMode::Disabled;
            ++Ribbons;
        }
    TArray<UNiagaraScript*> Scripts;
    Data->GetScripts(Scripts,false);
    for(auto* Script:Scripts)
    {
        if(!Script) continue;
        auto& Store=Script->RapidIterationParameters;
        TArray<FNiagaraVariable> Inputs;
        Store.GetParameters(Inputs);
        for(const auto& P:Inputs)
        {
            const FString Name=P.GetName().ToString();
            if(!Name.Contains(TEXT("Constants."))) continue;
            const uint8* Raw=Store.GetParameterData(P);
            float Words[4]={};
            if(Raw) FMemory::Memcpy(Words,Raw,FMath::Min<int32>(P.GetSizeInBytes(),sizeof(Words)));
            UE_LOG(LogTemp,Display,TEXT("BEAM_DEFAULT %s %d %g %g %g"),*Name,int(P.GetSizeInBytes()),Words[0],Words[1],Words[2]);
            if(Name.EndsWith(TEXT(".Spawn Count")) && P.GetSizeInBytes()==4)
            {
                const int32 Count=42;
                Store.SetParameterData(reinterpret_cast<const uint8*>(&Count),P);
            }
            if(Name.EndsWith(TEXT(".Beam End")) && P.GetSizeInBytes()==12)
            {
                const FVector3f End(0,0,290);
                Store.SetParameterData(reinterpret_cast<const uint8*>(&End),P);
            }
        }
    }
    FX->SetFixedBounds(FBox(FVector(-400,-400,-140),FVector(400,400,780)));
    FX->PostEditChange();
    FX->RequestCompile(true);
    FX->WaitForCompilationComplete(true,false);
    FAssetRegistryModule::AssetCreated(FX);
    FX->MarkPackageDirty();
    FSavePackageArgs Save;
    Save.TopLevelFlags=RF_Public|RF_Standalone;
    const FString Dest=FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension());
    if(Ribbons==1 && UPackage::SavePackage(Package,FX,*Dest,Save)) UE_LOG(LogTemp,Display,TEXT("SUN_THREAD_SAVED"));
}
FAutoConsoleCommand SunBuilder(TEXT("priston.BuildSunThread"),TEXT("Bake the local wand fork ribbon"),FConsoleCommandDelegate::CreateStatic(BuildSunThread));
}
#endif
