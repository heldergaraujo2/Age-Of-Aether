using UnrealBuildTool;
public class Astrarium : ModuleRules {
 public Astrarium(ReadOnlyTargetRules Target) : base(Target) {
  PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
  PublicDependencyModuleNames.AddRange(new string[]{"Core","CoreUObject","Engine","InputCore","ProceduralMeshComponent"});
  PrivateDependencyModuleNames.Add("Projects");
  RuntimeDependencies.Add("$(PluginDir)/Resources/Chamber.bin",StagedFileType.UFS);
 }
}
