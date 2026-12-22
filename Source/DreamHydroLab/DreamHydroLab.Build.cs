using System.IO;
using UnrealBuildTool;

public class DreamHydroLab : ModuleRules
{
    public DreamHydroLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine" });
        PrivateDependencyModuleNames.AddRange(new[] {
            "DreamHydro", "DreamComputeShader", "DreamGUI", "Niagara",
            "ProceduralMeshComponent", "InputCore", "RenderCore", "RHI", "Projects"
        });
        RuntimeDependencies.Add("$(ProjectDir)/DreamSource/Compute/Shared/Wind.bin", StagedFileType.NonUFS);

        // The upstream release branch predates the environment interface.
        string Interface = Path.Combine(EngineDirectory, "Plugins", "Marketplace", "DreamDynamicWorld",
            "Source", "DreamDynamicWorldInterface", "DreamDynamicWorldInterface.Build.cs");
        bool HasInterface = File.Exists(Interface);
        PrivateDefinitions.Add("HYDROLAB_WITH_DDW=" + (HasInterface ? "1" : "0"));
        if (HasInterface) PrivateDependencyModuleNames.Add("DreamDynamicWorldInterface");
    }
}
