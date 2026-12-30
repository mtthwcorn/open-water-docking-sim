using UnrealBuildTool;
public class UnrealDockTarget : TargetRules {
 public UnrealDockTarget(TargetInfo Target) : base(Target) { Type=TargetType.Game; DefaultBuildSettings=BuildSettingsVersion.Latest; IncludeOrderVersion=EngineIncludeOrderVersion.Latest; ExtraModuleNames.Add("UnrealDock"); }
}
