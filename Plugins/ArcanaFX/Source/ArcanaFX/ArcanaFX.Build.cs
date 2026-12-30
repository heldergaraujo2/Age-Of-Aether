using UnrealBuildTool;
public class ArcanaFX : ModuleRules
{
    public ArcanaFX(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core","CoreUObject","Engine","ProceduralMeshComponent" });
    }
}
