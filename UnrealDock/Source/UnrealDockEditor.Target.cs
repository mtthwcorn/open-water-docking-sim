using UnrealBuildTool;
public class UnrealDockEditorTarget : TargetRules {
 public UnrealDockEditorTarget(TargetInfo Target) : base(Target) { Type=TargetType.Editor; DefaultBuildSettings=BuildSettingsVersion.Latest; IncludeOrderVersion=EngineIncludeOrderVersion.Latest; ExtraModuleNames.Add("UnrealDock"); }
}
