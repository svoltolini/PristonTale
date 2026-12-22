using UnrealBuildTool;

public class Priston : ModuleRules
{
    public Priston(ReadOnlyTargetRules target) : base(target)
    {
        PrivateDependencyModuleNames.AddRange(new[] { "RenderCore", "RHI", "Niagara", "SlateCore", "AudioExtensions" });
        if (target.Configuration != UnrealTargetConfiguration.Shipping)
            PrivateDependencyModuleNames.AddRange(new[] { "HTTP", "Json" });
        if (target.Configuration == UnrealTargetConfiguration.Development)
            PrivateDependencyModuleNames.Add("Renderer");
        // Keep anonymous namespaces and local aliases private to each translation unit.
        bUseUnity = false;
        if (target.bBuildEditor) PrivateDependencyModuleNames.AddRange(new[] { "UnrealEd", "NiagaraEditor" });
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[] {
            "Core", "CoreUObject", "Engine", "InputCore", "EnhancedInput",
            "NavigationSystem", "ProceduralMeshComponent"
        });
    }
}
