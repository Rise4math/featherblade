using UnrealBuildTool;

public class FoldedFeatherEditorTarget : TargetRules
{
    public FoldedFeatherEditorTarget(TargetInfo target) : base(target)
    {
        Type = TargetType.Editor;
        DefaultBuildSettings = BuildSettingsVersion.V5;
        IncludeOrderVersion = EngineIncludeOrderVersion.Unreal5_6;
        ExtraModuleNames.AddRange(new[] { "Feather", "FeatherEditor" });
    }
}
