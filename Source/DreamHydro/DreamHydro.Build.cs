using UnrealBuildTool;

public class DreamHydro : ModuleRules
{
    public DreamHydro(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.Add("Core");
        RuntimeDependencies.Add("$(PluginDir)/DreamSource/Compute/...", StagedFileType.NonUFS);
        RuntimeDependencies.Add("$(PluginDir)/ThirdParty/WateryJS/LICENSE", StagedFileType.NonUFS);
    }
}
