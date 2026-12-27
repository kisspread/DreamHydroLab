using System.IO;
using UnrealBuildTool;

public class DreamHydroLab : ModuleRules
{
    public DreamHydroLab(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "DreamHydro" });
        PrivateDependencyModuleNames.AddRange(new[] {
            "DreamComputeShader", "DreamGUI", "Niagara",
            "ProceduralMeshComponent", "InputCore", "RenderCore", "RHI", "Projects"
        });
        RuntimeDependencies.Add("$(PluginDir)/Resources/Wind.bin", StagedFileType.NonUFS);

        // Map services are optional. No linkage against the map/editor plugins.
        string MapSdk = Path.GetFullPath(Path.Combine(PluginDirectory, "..", "DreamGeology", "SDK"));
        string RiverHeader = Path.Combine(MapSdk, "DreamMapRiver.h");
        string RiverApi = File.Exists(RiverHeader) ? File.ReadAllText(RiverHeader) : "";
        bool HasMap = RiverApi.Contains("class IAcousticProvider") && RiverApi.Contains("float Inflow");
        PrivateDefinitions.Add("HYDROLAB_WITH_MAP=" + (HasMap ? "1" : "0"));
        if (File.Exists(RiverHeader)) ExternalDependencies.Add(RiverHeader);
        if (HasMap)
        {
            PrivateIncludePaths.Add(MapSdk);
            if (Target.bBuildEditor) PrivateDependencyModuleNames.Add("UnrealEd");
        }

        // Only the optional lab adapter knows about the sound plugin.
        string FieldHeader = Path.Combine(EngineDirectory, "Plugins", "Marketplace", "DreamSFX",
            "Source", "DreamSFXRuntime", "Public", "DreamSFXField.h");
        bool HasSoundField = File.Exists(FieldHeader);
        PrivateDefinitions.Add("HYDROLAB_WITH_SFX=" + (HasSoundField ? "1" : "0"));
        if (HasSoundField) PrivateDependencyModuleNames.AddRange(new[] { "DreamSFXRuntime", "DreamSFXCore" });

        // The upstream release branch predates the environment interface.
        string Interface = Path.Combine(EngineDirectory, "Plugins", "Marketplace", "DreamDynamicWorld",
            "Source", "DreamDynamicWorldInterface", "DreamDynamicWorldInterface.Build.cs");
        bool HasInterface = File.Exists(Interface);
        PrivateDefinitions.Add("HYDROLAB_WITH_DDW=" + (HasInterface ? "1" : "0"));
        if (HasInterface) PrivateDependencyModuleNames.Add("DreamDynamicWorldInterface");
    }
}
