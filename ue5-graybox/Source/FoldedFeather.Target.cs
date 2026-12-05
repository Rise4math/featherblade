using UnrealBuildTool;

public class FoldedFeatherTarget : TargetRules
{
    public FoldedFeatherTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Game;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.Add("Feather");
    }
}
