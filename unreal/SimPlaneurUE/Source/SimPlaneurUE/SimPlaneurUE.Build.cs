using UnrealBuildTool;

public class SimPlaneurUE : ModuleRules
{
    public SimPlaneurUE(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core", "CoreUObject", "Engine", "InputCore", "PhysicsCore",
            "Json", "HTTP", "RenderCore",
            "ProceduralMeshComponent", "MeshDescription", "StaticMeshDescription", "Slate", "SlateCore"
        });

        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            PublicSystemLibraries.AddRange(new[] { "dinput8.lib", "dxguid.lib", "bcrypt.lib" });
        }
    }
}
