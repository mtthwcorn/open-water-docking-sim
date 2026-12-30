#pragma once
#include "CoreMinimal.h"
namespace DockMarkers { struct Reference; }
struct FDockHandle {
 bool Visible=false;
 FVector2D Center=FVector2D::ZeroVector;
 FVector2D Corners[4];
 FVector2D Axis=FVector2D(1,0);
 FVector2D Dots[3];
 float Length=0, Width=0, Confidence=0, Area=0;
};
struct FDockDetection { bool Valid=false; FDockHandle Handles[2]; FDockHandle Anchors[2]; bool HasAnchors=false; float Score=0; FString Message; };
FDockDetection DetectDockHandles(const TArray<uint8>& BGRA,int32 W,int32 H,const FDockDetection& Previous);
FDockDetection DetectDockDots(const TArray<uint8>& BGRA,int32 W,int32 H,const FDockDetection& Previous);
FDockHandle SelectDockDots(const TArray<uint8>& BGRA,int32 W,int32 H,FVector2D Point);
FDockDetection DetectDockMarkers(const TArray<uint8>& BGRA,int32 W,int32 H,const FDockDetection& Previous,const TSharedPtr<DockMarkers::Reference,ESPMode::ThreadSafe>& Reference);
