using System.IO;
using UnrealBuildTool;

public class Feather : ModuleRules
{
    public Feather(ReadOnlyTargetRules target) : base(target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        CppStandard = CppStandardVersion.Cpp20;
        bUseUnity = false;
        PublicDependencyModuleNames.AddRange(new[] { "Core", "CoreUObject", "Engine", "InputCore" });
        PrivateIncludePaths.Add(Path.Combine(ModuleDirectory, "Sim"));
    }
}
