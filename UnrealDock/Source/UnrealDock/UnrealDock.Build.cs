using UnrealBuildTool;
public class UnrealDock : ModuleRules {
 public UnrealDock(ReadOnlyTargetRules Target) : base(Target) {
  PCHUsage=PCHUsageMode.UseExplicitOrSharedPCHs;
  PublicDependencyModuleNames.AddRange(new[]{"Core","CoreUObject","Engine","InputCore","HTTP","Json","JsonUtilities","ImageWrapper","RenderCore","RHI","ProceduralMeshComponent","Slate","SlateCore"});
  if(Target.Platform==UnrealTargetPlatform.Mac) PublicFrameworks.AddRange(new[]{"Vision","CoreGraphics","Foundation","ImageIO","AVFoundation","CoreMedia","CoreVideo","Accelerate"});
 }
}
