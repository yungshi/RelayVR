using UnrealBuildTool;

public class Frostline : ModuleRules
{
    public Frostline(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[] { "Core", "CoreUObject", "Engine", "InputCore", "HeadMountedDisplay" });
        PrivateDependencyModuleNames.AddRange(new string[] { "MeshDescription", "StaticMeshDescription", "Slate", "SlateCore", "UMG", "RHI", "RenderCore", "XRBase",
            "OpenXRHMD", "NavigationSystem", "Json", "Niagara", "Projects", "EnhancedInput" });
        AddEngineThirdPartyPrivateStaticDependencies(Target, "OpenXR");
        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.Add("UnrealEd");
            PrivateDefinitions.Add("FL_EDITOR_OWNER=\"" + System.Environment.UserName.Replace("\"","") + "\"");
            PrivateDefinitions.Add("FL_EDITOR_HOST=\"" + System.Environment.MachineName.Replace("\"","") + "\"");
        }
    }
}

